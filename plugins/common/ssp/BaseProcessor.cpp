#include "BaseProcessor.h"

#include <assert.h>
#include <cstdlib>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

#include "Log.h"

namespace ssp {

#ifdef __APPLE__
static constexpr bool defIOState = true;
#else
// linux etc
static constexpr bool defIOState = false;
#endif

// The CCs the MIDI spec leaves undefined, taken in autoCcOrder(), or else parameter, order
static constexpr int AUTO_CC[] = { 14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,
                                   29,  30,  31,  102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113,
                                   114, 115, 116, 117, 118, 119, 85,  86,  87,  88,  89,  90,  3,   9 };

static constexpr int MIDI_CHECK_FREQ = 5;
static constexpr int MIDI_CHECK_SLEEP_MS = 100;


BaseProcessor::BaseProcessor(const juce::AudioProcessor::BusesProperties& ioLayouts,
                             juce::AudioProcessorValueTreeState::ParameterLayout pl)
    : AudioProcessor(ioLayouts), apvts(*this, nullptr, "state", std::move(pl)) {
    addListener(this);
    for (int b = 0; b < getBusCount(true) && b < int(numIn); b++)
        cvJack_[b] = getBus(true, b)->getName().startsWith("CV ");  // each bus is one mono jack
}

BaseProcessor::~BaseProcessor() {
    midiCheckCounter_ = 10000;  // ensure we don't accidentally reconnect

    // joined, not detached: the host can unload this library once the destructor returns
    asyncActive_ = false;
    if (asyncThread_ != nullptr && asyncThread_->joinable()) asyncThread_->join();

    if (midiInDevice_) { midiInDevice_->stop(); }
    if (midiOutDevice_) { midiOutDevice_->stopBackgroundThread(); }
    removeListener(this);
}

void BaseProcessor::createAsyncThreadIfNeeded() {
    if (asyncThread_ != nullptr) return;
    auto asyncLambada = [this] { onAsyncThread(); };
    asyncThread_ = std::make_unique<std::thread>(asyncLambada);
}


void BaseProcessor::prepareToPlay(double newSampleRate, int estimatedSamplesPerBlock) {
    ;
}

// static double lastAudioBufTs = 0; //TEST
void BaseProcessor::processBlock(juce::AudioSampleBuffer&, juce::MidiBuffer&) {
    // lastAudioBufTs_ = juce::Time::getMillisecondCounterHiRes();
    ;
}

void BaseProcessor::releaseResources() {
    std::lock_guard<std::mutex> lock(midiDeviceChangeLock);
    if (midiInDevice_) {
        midiInDevice_->stop();
        midiInDevice_ = nullptr;
    }
    if (midiOutDevice_) {
        midiOutDevice_->stopBackgroundThread();
        midiOutDevice_ = nullptr;
    }
}


void BaseProcessor::addBaseParameters(juce::AudioProcessorValueTreeState::ParameterLayout& params) {
}

void BaseProcessor::init() {
    for (unsigned i = 0; i < numOut; i++) { onOutputChanged(i, defIOState); }
    for (unsigned i = 0; i < numIn; i++) { onInputChanged(i, defIOState); }
}


void BaseProcessor::MidiAutomation::store(juce::XmlElement* xml) {
    xml->setAttribute("paramId", paramIdx_);
    xml->setAttribute("scale", scale_);
    xml->setAttribute("offset", offset_);
    xml->setAttribute("midi.channel", midi_.channel_);
    xml->setAttribute("midi.num", midi_.num_);
    xml->setAttribute("midi.type", midi_.type_);
    if (replace_) xml->setAttribute("cv.replace", true);
}

void BaseProcessor::MidiAutomation::recall(juce::XmlElement* xml) {
    paramIdx_ = xml->getIntAttribute("paramId", -1);
    scale_ = xml->getDoubleAttribute("scale", 1.0f);
    offset_ = xml->getDoubleAttribute("offset", 0.0f);
    midi_.channel_ = xml->getIntAttribute("midi.channel", 0);
    midi_.num_ = xml->getIntAttribute("midi.num", -1);
    midi_.type_ = static_cast<Midi::Type>(xml->getIntAttribute("midi.type", Midi::T_MAX));
    replace_ = xml->getBoolAttribute("cv.replace", false);
}

static const char* MIDI_TAG_IN_DEV = "MIDI_IN";
static const char* MIDI_TAG_OUT_DEV = "MIDI_OUT";
static const char* MIDI_TAG_CHANNEL = "MIDI_CH";
static const char* MIDI_TAG_NOTE_INPUT = "MIDI_NOTE_IN";

void BaseProcessor::midiFromXml(juce::XmlElement* xml) {
    auto midiin = xml->getStringAttribute(MIDI_TAG_IN_DEV).toStdString();
    auto midiout = xml->getStringAttribute(MIDI_TAG_OUT_DEV).toStdString();
    setMidiInDevice(midiin);
    setMidiOutDevice(midiout);

    midiChannel_ = xml->getIntAttribute(MIDI_TAG_CHANNEL, 0);
    noteInput_ = xml->getBoolAttribute(MIDI_TAG_NOTE_INPUT, false);

    std::lock_guard<std::recursive_mutex> lock(midiAutomationLock_);
    for (auto& a : midiAutomation_) clearCv(a.first);
    midiAutomation_.clear();
    auto amXml = xml->getChildByName("Automation");
    if (amXml) {
        int nparams = getParameters().size();
        for (int idx = 0; idx < amXml->getNumChildElements(); idx++) {
            auto pxml = amXml->getChildElement(idx);
            if (pxml) {
                MidiAutomation am;
                am.recall(pxml);
                // the editors look the parameter up by index
                if (am.valid() && am.paramIdx_ < nparams) { midiAutomation_[am.paramIdx_] = am; }
            }
        }
    }
}

void BaseProcessor::midiToXml(juce::XmlElement* xml) {
    xml->setAttribute(MIDI_TAG_IN_DEV, midiInDeviceId_);
    xml->setAttribute(MIDI_TAG_OUT_DEV, midiOutDeviceId_);
    xml->setAttribute(MIDI_TAG_CHANNEL, midiChannel_);
    xml->setAttribute(MIDI_TAG_NOTE_INPUT, noteInput_);

    auto amXml = xml->createNewChildElement("Automation");
    std::lock_guard<std::recursive_mutex> lock(midiAutomationLock_);
    // for docs/cc-map.md, read by test_engine_plugins.py; never in a preset
    if (std::getenv("SSP_CC_TABLE") != nullptr) {
        auto ccXml = xml->createNewChildElement("AutoCC");
        ccXml->setAttribute("controls", getParameters().size());
        auto& params = autoCcParams();
        for (size_t k = 0; k < params.size(); k++) {
            auto c = ccXml->createNewChildElement("CC");
            c->setAttribute("cc", AUTO_CC[k]);
            c->setAttribute("name", getParameters()[params[k]]->getName(64));
        }
    }
    for (auto& ap : midiAutomation_) {
        auto& a = ap.second;
        if (a.paramIdx_ != -1) {
            auto pxml = amXml->createNewChildElement("P_" + juce::String(a.paramIdx_));
            a.store(pxml);
        }
    }
}

#if __APPLE__

static const char* TEST_TAG_INPUT = "INPUT_";
static const char* TEST_TAG_OUTPUT = "OUTPUT_";


void BaseProcessor::testFromXml(juce::XmlElement* xml) {
    for (unsigned i = 0; i < numIn; i++) {
        bool v = xml->getBoolAttribute(std::string(TEST_TAG_INPUT) + std::to_string(i), false);
        onInputChanged(i, v);
    }
    for (unsigned i = 0; i < numOut; i++) {
        bool v = xml->getBoolAttribute(std::string(TEST_TAG_OUTPUT) + std::to_string(i), false);
        onOutputChanged(i, v);
    }
}


void BaseProcessor::testToXml(juce::XmlElement* xml) {
    for (unsigned i = 0; i < numIn; i++) {
        xml->setAttribute((std::string(TEST_TAG_INPUT) + std::to_string(i)).c_str(), (int)isInputEnabled(i));
    }
    for (unsigned i = 0; i < numOut; i++) {
        xml->setAttribute((std::string(TEST_TAG_OUTPUT) + std::to_string(i)).c_str(), (int)isOutputEnabled(i));
    }
}

#endif


void BaseProcessor::customFromXml(juce::XmlElement* xml) {
}

void BaseProcessor::customToXml(juce::XmlElement* xml) {
}

static const char* VST_XML_TAG = "VST";
static const char* MIDI_XML_TAG = "MIDI";
static const char* TEST_XML_TAG = "TEST";
static const char* CUSTOM_XML_TAG = "CUSTOM";


void BaseProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xmlVst = std::make_unique<juce::XmlElement>(VST_XML_TAG);

    // first save state tree
    std::unique_ptr<juce::XmlElement> xmlState(state.createXml());

    // clean this xml by removing SSP parameters (encoders and alike)
    std::unique_ptr<juce::XmlElement> cleanStateXml = std::make_unique<juce::XmlElement>(xmlState->getTagName());
    for (int i = 0; i < xmlState->getNumChildElements(); i++) {
        juce::XmlElement* p = xmlState->getChildElement(i);
        juce::XmlElement* ne = new juce::XmlElement(*p);
        cleanStateXml->addChildElement(ne);
    }


    std::unique_ptr<juce::XmlElement> xmlMidi = std::make_unique<juce::XmlElement>(MIDI_XML_TAG);
    std::unique_ptr<juce::XmlElement> xmlCustom = std::make_unique<juce::XmlElement>(CUSTOM_XML_TAG);


    midiToXml(xmlMidi.get());
    customToXml(xmlCustom.get());
#ifdef __APPLE__
    std::unique_ptr<juce::XmlElement> xmlTest = std::make_unique<juce::XmlElement>(TEST_XML_TAG);
    testToXml(xmlTest.get());
    if (xmlTest) xmlVst->addChildElement(xmlTest.release());
#endif

    if (xmlState) xmlVst->addChildElement(cleanStateXml.release());
    if (xmlMidi) xmlVst->addChildElement(xmlMidi.release());
    if (xmlCustom) xmlVst->addChildElement(xmlCustom.release());
    copyXmlToBinary(*xmlVst, destData);
}


void BaseProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml.get() != nullptr) {
        if (xml->hasTagName(apvts.state.getType())) {
            // backwards compat
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
        } else if (xml->hasTagName(VST_XML_TAG)) {
#ifdef __APPLE__
            auto xmlTest = xml->getChildByName(TEST_XML_TAG);
            if (xmlTest != nullptr) testFromXml(xmlTest);
#endif
            auto xmlState = xml->getChildByName(apvts.state.getType());  // STATE
            if (xmlState != nullptr) apvts.replaceState(juce::ValueTree::fromXml(*xmlState));

            auto xmlMidi = xml->getChildByName(MIDI_XML_TAG);
            if (xmlMidi != nullptr) midiFromXml(xmlMidi);

            auto xmlCustom = xml->getChildByName(CUSTOM_XML_TAG);
            if (xmlCustom != nullptr) customFromXml(xmlCustom);
        }
    }
}


void BaseProcessor::onInputChanged(unsigned i, bool b) {
    if (i < numIn) inputEnabled[i] = b;
    // Learn: patching a jack maps it to the control last moved
    if (b && midiLearn_) learnJack(int(i));
}

void BaseProcessor::serviceLearn() {
    int i = learnJack_.exchange(-1);
    if (i >= 0 && midiLearn_) learnJack(i);
}

void BaseProcessor::learnJack(int i) {
    if (i < 0 || i >= getTotalNumInputChannels()) return;
    std::lock_guard<std::recursive_mutex> lock(midiAutomationLock_);
    int idx = lastLearn_.paramIdx_;
    if (idx < 0 || idx >= getParameters().size() || !dynamic_cast<BaseFloatParameter*>(getParameters()[idx])) return;
    MidiAutomation a;
    a.paramIdx_ = idx;
    a.midi_.type_ = MidiAutomation::Midi::T_CV;
    a.midi_.num_ = i;
    midiAutomation_[idx] = a;
    lastLearn_.reset();
}

void BaseProcessor::applyCv(const float* const* in, int channels, int n) {
    if (n <= 0) return;
    // Learn on a jack already patched: the first generic CV jack to move from where it was as the control armed
    if (midiLearn_ && lastLearn_.paramIdx_ >= 0 && learnJack_.load(std::memory_order_relaxed) < 0) {
        int gen = learnGen_.load(std::memory_order_relaxed);
        bool fresh = gen != seenLearnGen_;
        seenLearnGen_ = gen;
        for (int i = 0; i < channels && i < int(numIn); i++) {
            float v = in[i][n - 1];
            if (fresh || !cvJack_[i] || !inputEnabled[i]) {
                learnRef_[i] = v;
            } else if (std::fabs(v - learnRef_[i]) > LEARN_MOVE) {
                learnJack_.store(i, std::memory_order_relaxed);
                break;
            }
        }
    }
    std::unique_lock<std::recursive_mutex> lock(midiAutomationLock_, std::try_to_lock);
    if (!lock.owns_lock()) return;  // the last block's CV holds
    auto& params = getParameters();
    for (auto& [idx, a] : midiAutomation_) {
        if (a.midi_.type_ != MidiAutomation::Midi::T_CV || idx >= params.size()) continue;
        auto* p = dynamic_cast<BaseFloatParameter*>(params[idx]);
        if (p == nullptr) continue;
        int jack = a.midi_.num_;
        if (jack < 0 || jack >= channels || !isInputEnabled(unsigned(jack))) {
            p->clearCv();
            continue;
        }
        p->setCv(in[jack][n - 1] * a.scale_ + a.offset_, a.replace_);
    }
}

void BaseProcessor::clearCv(int idx) {
    auto& params = getParameters();
    if (idx < 0 || idx >= params.size()) return;
    if (auto* p = dynamic_cast<BaseFloatParameter*>(params[idx])) p->clearCv();
}

void BaseProcessor::addCvJacks(BusesProperties& props, int n) {
    for (int k = 1; k <= n; k++) props.addBus(true, "CV " + juce::String(k), juce::AudioChannelSet::mono());
}

void BaseProcessor::onOutputChanged(unsigned i, bool b) {
    if (i < numOut) outputEnabled[i] = b;
}

inline bool isInternalMidi(const juce::String& name) {
    return name.contains("Juce") || name.contains("Midi Through Port");
}

bool BaseProcessor::isMidiInputDeviceIdValid(const std::string& id) {
    auto devs = juce::MidiInput::getAvailableDevices();
    for (int i = 0; i < devs.size(); i++) {
        if (devs[i].identifier.toStdString() == id)  return true;
    }
    return false;
}

bool BaseProcessor::isMidiOutputDeviceIdValid(const std::string& id) {
    auto devs = juce::MidiOutput::getAvailableDevices();
    for (int i = 0; i < devs.size(); i++) {
        if (devs[i].identifier.toStdString() == id)  return true;
    }
    return false;
}

void BaseProcessor::setMidiInDevice(const std::string& id) {
    // user function, so we wait until we reconnect thread is done.
    std::lock_guard<std::mutex> lock(midiDeviceChangeLock);
    connectMidiInDevice(id);
    createAsyncThreadIfNeeded();
}

void BaseProcessor::setMidiOutDevice(const std::string& id) {
    // user function, so we wait until we reconnect thread is done.
    std::lock_guard<std::mutex> lock(midiDeviceChangeLock);
    connectMidiOutDevice(id);
    createAsyncThreadIfNeeded();
}


void BaseProcessor::onAsyncThread() {
#ifdef __APPLE__
    ssp::log("BaseProcessor::onAsyncThread created");
#else
    // place aync thread on UI thread
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(0, &cpuset);
    int rc = pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset);
    if (rc == 0) {
        ssp::log("BaseProcessor::onAsyncThread created on UI core");
    } else {
        ssp::log("BaseProcessor::onAsyncThread created, failed to push to UI core");
    }
#endif

    while (asyncActive_) {
        midiCheckCounter_ -= 1;
        if (midiCheckCounter_ <= 0) {
#ifdef __APPLE__
            juce::MessageManager::callAsync([this] { checkMidiDevices(); });
#else
            checkMidiDevices();
#endif
            midiCheckCounter_ = MIDI_CHECK_FREQ;
        };
        std::this_thread::sleep_for(std::chrono::milliseconds(MIDI_CHECK_SLEEP_MS));
    }
    ssp::log("BaseProcessor::onAsyncThread destroyed");
}


void BaseProcessor::checkMidiDevices() {
    // if we cannot grab lock, just backoff until later!
    std::unique_lock<std::mutex> lock(midiDeviceChangeLock, std::try_to_lock);
    if (!lock.owns_lock()) return;

    if (!midiInDeviceId_.empty()) {
        if (midiInDevice_ != nullptr) {
            // we are connnected, still ok?
            if (!isMidiInputDeviceIdValid(midiInDeviceId_)) {
                midiInDevice_->stop();
                midiInDevice_.reset();
                midiInStatusChange(false);
                ssp::log("midi in disconnected : " + midiInDeviceId_);
            }  // else still connected
        } else {
            // we are disconncted, reconnect?
            connectMidiInDevice(midiInDeviceId_);
        }
    }

    if (!midiOutDeviceId_.empty()) {
        if (midiOutDevice_ != nullptr) {
            // we are connnected, still ok?
            if (!isMidiOutputDeviceIdValid(midiOutDeviceId_)) {
                midiOutDevice_->stopBackgroundThread();
                midiOutDevice_.reset();
                midiOutStatusChange(false);
                ssp::log("midi out disconnected : " + midiOutDeviceId_);
            }  // else still connected
        } else {
            // we are disconncted, reconnect?
            connectMidiOutDevice(midiOutDeviceId_);
        }
    }
}


void BaseProcessor::connectMidiInDevice(const std::string& id) {
    if (id == midiInDeviceId_ && midiInDevice_ != nullptr) return;

    if (midiInDevice_) {
        midiInDevice_->stop();
        midiInDevice_ = nullptr;
    }

    // std::string name = getMidiInputDeviceId(id);
    // if (!id.empty() && !isInternalMidi(name)) { 
    // lets assume front end filter internal midi devices, so we dont have to look up name
    if (!id.empty()) {
        midiInDeviceId_ = id;
        midiInDevice_ = juce::MidiInput::openDevice(midiInDeviceId_, this);
        if (midiInDevice_ && midiInDevice_->getIdentifier().toStdString() == midiInDeviceId_) {
            midiInDevice_->start();
            // Logger::writeToLog(getName() + ": MIDI IN OPEN -> " + id);
            ssp::log("midi in connected : " + midiInDeviceId_);
            midiInStatusChange(true);
            return;
        } else {
            ssp::log("midi in failed to connect : " + midiInDeviceId_);
            // Logger::writeToLog(getName() + ": MIDI IN FAILED -> " + id);
        }
    } else {
        midiInDevice_ = nullptr;
        midiInDeviceId_ = "";
    }
}


void BaseProcessor::connectMidiOutDevice(const std::string& id) {
    if (id == midiOutDeviceId_ && midiOutDevice_ != nullptr) return;

    if (midiOutDevice_) {
        midiOutDevice_->stopBackgroundThread();
        midiOutDevice_ = nullptr;
    }

    // std::string name = getMidiOutputDeviceId(name);
    // if (!id.empty() && !isInternalMidi(name)) { 
    // lets assume front end filter internal midi devices, so we dont have to look up name
    if (!id.empty()) {
        midiOutDeviceId_ = id;
        createAsyncThreadIfNeeded();
        midiOutDevice_ = juce::MidiOutput::openDevice(midiOutDeviceId_);
        if (midiOutDevice_ && midiOutDevice_->getIdentifier().toStdString() == midiOutDeviceId_) {
            midiOutDevice_->startBackgroundThread();
            // Logger::writeToLog(getName() + ": MIDI OUT OPEN -> " + id);
            ssp::log("midi out connected : " + midiOutDeviceId_);
            midiOutStatusChange(true);
            return;
        } else {
            ssp::log("midi out failed to connect : " + midiOutDeviceId_);
        }
    } else {
        midiOutDevice_ = nullptr;
        midiOutDeviceId_ = "";
    }
}

bool BaseProcessor::sendMidiMessagesNow(const juce::MidiBuffer& midimsgs) {
    std::lock_guard<std::mutex> lock(midiDeviceChangeLock);
    if (!midiOutDevice_) return false;
    midiOutDevice_->sendBlockOfMessagesNow(midimsgs);
    return true;
}


// MIDI input thread or a preset save, under midiAutomationLock_: autoCcOrder() resolved to indices, once
const std::vector<int>& BaseProcessor::autoCcParams() {
    if (autoCcReady_) return autoCcParams_;
    autoCcReady_ = true;
    if (!autoMapCc()) return autoCcParams_;
    auto& params = getParameters();
    auto order = autoCcOrder();
    constexpr int n = int(sizeof AUTO_CC / sizeof AUTO_CC[0]);
    if (order.empty()) {
        for (int i = 0; i < params.size() && i < n; i++) autoCcParams_.push_back(i);
        return autoCcParams_;
    }
    for (auto& id : order) {
        if (int(autoCcParams_.size()) == n) break;
        int i = 0;
        while (i < params.size() && !(dynamic_cast<juce::AudioProcessorParameterWithID*>(params[i]) &&
                                      static_cast<juce::AudioProcessorParameterWithID*>(params[i])->paramID == id))
            i++;
        jassert(i < params.size());  // autoCcOrder() names a parameter the plugin lacks
        if (i < params.size()) autoCcParams_.push_back(i);
    }
    return autoCcParams_;
}

int BaseProcessor::autoCcParam(int cc) {
    std::lock_guard<std::recursive_mutex> lock(midiAutomationLock_);
    auto& params = autoCcParams();
    for (size_t k = 0; k < params.size(); k++)
        if (AUTO_CC[k] == cc) return params[k];
    return -1;
}

void BaseProcessor::automateParam(int idx, const MidiAutomation& a, const juce::MidiMessage& msg) {
    auto& plist = getParameters();
    if (idx < plist.size()) {
        auto p = plist[idx];

        float val = p->getValue();
        if (msg.isController()) {
            val = float(msg.getControllerValue()) / 127.0f;
        } else if (msg.isChannelPressure()) {
            val = float(msg.getChannelPressureValue()) / 127.0f;
        } else if (msg.isNoteOn()) {
            val = msg.getFloatVelocity();
        } else if (msg.isNoteOff()) {
            val = 0.0f;
        }

        val = (val * a.scale_) + a.offset_;

        if (p->getValue() != val) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(val);
            p->endChangeGesture();
        }
    }
}

void BaseProcessor::handleMidi(const juce::MidiMessage& msg) {
    int ch = msg.getChannel();  // 0 for system messages
    if (ch > 0 && (midiChannel_ == 0 || ch == midiChannel_) && (noteInput_ || !msg.isNoteOnOrOff())) {
        midiMessageInput(msg);
    }

    if (msg.isController() || msg.isNoteOnOrOff() || msg.isChannelPressure()) {
        if (midiChannel_ == 0 || msg.getChannel() == midiChannel_) {
            using M = MidiAutomation::Midi;
            std::lock_guard<std::recursive_mutex> lock(midiAutomationLock_);
            if (midiLearn_ && lastLearn_.paramIdx_ >= 0 && !msg.isNoteOff()) {
                auto& m = lastLearn_.midi_;
                if (msg.isController()) {
                    m.type_ = M::T_CC;
                    m.num_ = msg.getControllerNumber();
                } else if (msg.isNoteOn()) {
                    m.type_ = M::T_NOTE;
                    m.num_ = msg.getNoteNumber();
                } else {
                    m.type_ = M::T_PRESSURE;
                    m.num_ = 0;
                }
                m.channel_ = msg.getChannel();

                clearCv(lastLearn_.paramIdx_);  // a CV mapping it replaces
                midiAutomation_[lastLearn_.paramIdx_] = lastLearn_;
                lastLearn_.reset();
            }

            bool mappedCc = false;
            for (auto& ap : midiAutomation_) {
                auto& a = ap.second;
                // channel 0: any, as a hand-written preset may hold
                if (a.midi_.channel_ != 0 && a.midi_.channel_ != msg.getChannel()) continue;
                bool hit = false;
                switch (a.midi_.type_) {
                    case M::T_CC:
                        hit = msg.isController() && msg.getControllerNumber() == a.midi_.num_;
                        mappedCc = mappedCc || hit;
                        break;
                    case M::T_NOTE: hit = msg.isNoteOnOrOff() && msg.getNoteNumber() == a.midi_.num_; break;
                    case M::T_PRESSURE: hit = msg.isChannelPressure(); break;
                    default: break;
                }
                if (hit) automateParam(a.paramIdx_, a, msg);
            }

            // not while Learn is on: moving a parameter would arm it
            if (msg.isController() && !mappedCc && !midiLearn_ && autoMapCc()) {
                int idx = autoCcParam(msg.getControllerNumber());
                if (idx >= 0 && midiAutomation_.count(idx) == 0) automateParam(idx, MidiAutomation(), msg);
            }

            if (noteInput_ && msg.isNoteOnOrOff()) {
                if (msg.isNoteOn()) {
                    midiNoteInput(msg.getNoteNumber(), msg.getVelocity());
                } else {
                    midiNoteInput(msg.getNoteNumber(), 0);
                }
            }
        }
    } else if (msg.isMidiClock()) {
        if (midiClockInput_) onMidiClock(msg.getTimeStamp());
    } else if (msg.isMidiStart()) {
        if (midiTransportInput_) onMidiStart(msg.getTimeStamp());
    } else if (msg.isMidiContinue()) {
        if (midiTransportInput_) onMidiContinue(msg.getTimeStamp());
    } else if (msg.isMidiStop()) {
        if (midiTransportInput_) onMidiStop(msg.getTimeStamp());
    }
}


// testing only, to look at timing data
// void BaseProcessor::onMidiClock(double ts) {
//     static double lastTs= 0;
//     static double lastClockTs = 0;
//     static int midiClockCount =0;

//     double tsMs = ts * 1000.0f;
//     if(midiClockCount==24){
//         if(lastAudioBufTs>0) {
//             {
//             double bpm = 60000.f / (tsMs  - lastClockTs);
//             ssp:log("clock interval = " +std::to_string(tsMs  - lastAudioBufTs)
//                     + " / " + std::to_string(tsMs  - lastClockTs)
//                     + " / " + std::to_string(tsMs - lastTs)
//                     + " / " + std::to_string(bpm));
//             lastClockTs = tsMs;
//             midiClockCount = 0;
//             }
//         }
//     }
//     lastTs = tsMs;
//     midiClockCount++;
// }


void BaseProcessor::handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) {
    //    Logger::writeToLog("MidiCallback -> " + message.getDescription());
    handleMidi(message);
}


void BaseProcessor::midiLearn(bool b) {
    if (midiLearn_ != b) {
        midiLearn_ = b;
        if (midiLearn_) { lastLearn_.reset(); }
    }
}

void BaseProcessor::audioProcessorParameterChanged(AudioProcessor* processor, int parameterIndex, float v) {
    assert(processor == this);
    if (midiLearn_) {
        lastLearn_.paramIdx_ = parameterIndex;
        learnGen_.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    juce::MidiMessage msg;
    {
        std::lock_guard<std::recursive_mutex> lock(midiAutomationLock_);
        auto ai = midiAutomation_.find(parameterIndex);
        if (ai == midiAutomation_.end()) return;
        auto& a = ai->second;
        int valout = ((v - a.offset_) / a.scale_) * 127;
        valout = std::min(127, std::max(0, valout));
        switch (a.midi_.type_) {
            case MidiAutomation::Midi::T_CC:
                msg = juce::MidiMessage::controllerEvent(a.midi_.channel_, a.midi_.num_, juce::uint8(valout));
                break;
            case MidiAutomation::Midi::T_NOTE:
                msg = valout > 0 ? juce::MidiMessage::noteOn(a.midi_.channel_, a.midi_.num_, juce::uint8(valout))
                                 : juce::MidiMessage::noteOff(a.midi_.channel_, a.midi_.num_);
                break;
            case MidiAutomation::Midi::T_PRESSURE:
                msg = juce::MidiMessage::channelPressureChange(a.midi_.channel_, juce::uint8(valout));
                break;
            default: return;
        }
    }

    // try: a device change holds the lock while it stops the MIDI input thread, which may be the caller
    std::unique_lock<std::mutex> lock(midiDeviceChangeLock, std::try_to_lock);
    if (lock.owns_lock() && midiOutDevice_) midiOutDevice_->sendMessageNow(msg);
}

}  // namespace ssp
