// Host test of BaseProcessor::handleMidi's dispatch to midiMessageInput and midiNoteInput, of MIDI
// automation restored from a preset, and of CV mappings; built and run by ../test_base_midi.py.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "ssp/BaseProcessor.h"
#include "../Check.h"


using juce::MidiMessage;

static juce::AudioProcessorValueTreeState::ParameterLayout oneParameter() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("a", 1), "a", 0.0f, 1.0f, 0.0f));
    return layout;
}

struct Probe : ssp::BaseProcessor {
    Probe() : BaseProcessor(BusesProperties(), oneParameter()) {}
    using BaseProcessor::midiFromXml;

    const juce::String getName() const override { return "probe"; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }

    void midiMessageInput(const MidiMessage& m) override { messages.push_back(m); }
    void midiNoteInput(unsigned note, unsigned velocity) override { notes.push_back({ note, velocity }); }

    void send(const MidiMessage& m) {
        messages.clear();
        notes.clear();
        handleIncomingMidiMessage(nullptr, m);
    }

    std::vector<MidiMessage> messages;
    std::vector<std::pair<unsigned, unsigned>> notes;
};

static bool passed(Probe& p, const MidiMessage& m) {
    p.send(m);
    return p.messages.size() == 1 && p.messages[0].getRawDataSize() == m.getRawDataSize() &&
           std::memcmp(p.messages[0].getRawData(), m.getRawData(), size_t(m.getRawDataSize())) == 0;
}


// two jacks, a float and a bool parameter, for CV mappings
static juce::AudioProcessorValueTreeState::ParameterLayout cvParameters() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<ssp::BaseFloatParameter>("level", "Level", 0.0f, 10.0f, 3.0f));
    layout.add(std::make_unique<ssp::BaseBoolParameter>("mute", "Mute", false));
    return layout;
}

struct CvProbe : ssp::BaseProcessor {
    static BusesProperties jacks() {
        BusesProperties props;
        props.addBus(true, "In", juce::AudioChannelSet::mono());
        addCvJacks(props, 1);
        return props;
    }
    CvProbe() : BaseProcessor(jacks(), cvParameters()) {}
    using BaseProcessor::midiFromXml;
    using BaseProcessor::midiToXml;

    const juce::String getName() const override { return "cv probe"; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }

    // one block with `volts` on CV 1, and `inVolts` on In
    void block(float volts, float inVolts = 0.0f) {
        std::vector<float> in(16, inVolts * 0.2f), cv(16, volts * 0.2f);
        const float* ins[2] = { in.data(), cv.data() };
        applyCv(ins, 2, 16);
    }
    float level() { return ssp::value(*static_cast<juce::RangedAudioParameter*>(getParameters()[0])); }
    void send(const MidiMessage& m) { handleIncomingMidiMessage(nullptr, m); }
    // the control moved with Learn on, as an encoder moves it
    void touch(int idx) { getParameters()[idx]->setValueNotifyingHost(getParameters()[idx]->getValue()); }
};

static void testCvMappings() {
    CvProbe p;
    CHECK(p.getBus(true, 1)->getName() == "CV 1");
    // Learn: touch Level, patch CV 1
    p.midiLearn(true);
    p.touch(0);
    p.onInputChanged(1, true);
    p.midiLearn(false);
    auto& am = p.midiAutomation();
    CHECK(am.size() == 1 && am.count(0) == 1);
    CHECK(am[0].midi_.type_ == ssp::BaseProcessor::MidiAutomation::Midi::T_CV && am[0].midi_.num_ == 1);

    // add: 1 V is a fifth of the range, 2 on top of the knob's 3; the knob itself does not move
    p.block(1.0f);
    NEAR(p.level(), 5.0f, 1e-5);
    NEAR(p.getParameters()[0]->getValue(), 0.3f, 1e-6);
    p.block(-10.0f);  // held at the bottom
    NEAR(p.level(), 0.0f, 1e-5);
    // replace: the CV alone, 5 V the whole range
    am[0].replace_ = true;
    p.block(2.5f);
    NEAR(p.level(), 5.0f, 1e-5);
    // depth and offset scale it, as a MIDI mapping's
    am[0].scale_ = 0.5f;
    am[0].offset_ = 0.1f;
    p.block(5.0f);
    NEAR(p.level(), 6.0f, 1e-5);
    // unpatched: the knob alone
    p.onInputChanged(1, false);
    p.block(5.0f);
    NEAR(p.level(), 3.0f, 1e-5);
    p.onInputChanged(1, true);
    p.block(5.0f);
    NEAR(p.level(), 6.0f, 1e-5);

    // a preset keeps it, replace included
    juce::XmlElement xml("MIDI");
    p.midiToXml(&xml);
    CvProbe q;
    q.midiFromXml(&xml);
    auto& qa = q.midiAutomation();
    CHECK(qa.size() == 1 && qa[0].midi_.type_ == ssp::BaseProcessor::MidiAutomation::Midi::T_CV);
    CHECK(qa[0].replace_ && qa[0].midi_.num_ == 1);
    NEAR(qa[0].scale_, 0.5f, 1e-6);
    // and loading another clears the CV it held
    juce::XmlElement empty("MIDI");
    p.midiFromXml(&empty);
    CHECK(p.midiAutomation().empty());
    NEAR(p.level(), 3.0f, 1e-5);

    // CC messages do not reach a CV mapping; a bool parameter takes none
    q.onInputChanged(1, true);
    q.block(5.0f);
    q.send(MidiMessage::controllerEvent(1, 1, 127));
    NEAR(q.level(), 6.0f, 1e-5);
    q.midiLearn(true);
    q.touch(1);
    q.onInputChanged(0, true);
    q.midiLearn(false);
    CHECK(q.midiAutomation().count(1) == 0);
}


// Learn with the cable already in: the first generic CV jack to move by 0.2 V after a control is armed
static void testLearnFromPatchedJack() {
    CvProbe p;
    p.onInputChanged(0, true);  // In and CV 1 patched before Learn
    p.onInputChanged(1, true);
    p.midiLearn(true);
    p.touch(0);
    p.block(1.0f, 1.0f);  // where they are as Level arms
    p.block(1.1f, 4.0f);  // In moves a lot, but it is not a CV jack; CV 1 moves 0.1 V
    p.serviceLearn();
    CHECK(p.midiAutomation().empty());
    p.block(1.5f);  // CV 1 moves 0.5 V
    p.serviceLearn();
    auto& am = p.midiAutomation();
    CHECK(am.size() == 1 && am.count(0) == 1 && am[0].midi_.num_ == 1);
    // nothing armed now: more movement maps nothing more
    p.block(4.0f);
    p.serviceLearn();
    CHECK(am.size() == 1);
}


// three float parameters, for MIDI mappings and the CC automap
static juce::AudioProcessorValueTreeState::ParameterLayout threeParameters() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const char* id : { "a", "b", "c" })
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(id, 1), id, 0.0f, 1.0f, 0.0f));
    return layout;
}

struct MapProbe : ssp::BaseProcessor {
    explicit MapProbe(bool autoMap = true, std::vector<juce::String> order = {})
        : BaseProcessor(BusesProperties(), threeParameters()), autoMap_(autoMap), order_(std::move(order)) {}
    using BaseProcessor::midiFromXml;
    using BaseProcessor::midiToXml;
    std::vector<juce::String> autoCcOrder() const override { return order_; }

    const juce::String getName() const override { return "map probe"; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    bool autoMapCc() const override { return autoMap_; }

    void send(const MidiMessage& m) { handleIncomingMidiMessage(nullptr, m); }
    float at(int idx) { return getParameters()[idx]->getValue(); }
    void touch(int idx) { getParameters()[idx]->setValueNotifyingHost(getParameters()[idx]->getValue()); }
    void zero() {
        for (auto* p : getParameters()) p->setValueNotifyingHost(0.0f);
    }

    bool autoMap_;
    std::vector<juce::String> order_;
};

static void testAutoMap() {
    using M = ssp::BaseProcessor::MidiAutomation::Midi;
    // unmapped: CC 14, 15, 16 move parameters 0, 1, 2, on any channel; CC 17 has no parameter, CC 1 is no auto CC
    MapProbe p;
    CHECK(p.autoCcParam(14) == 0 && p.autoCcParam(16) == 2 && p.autoCcParam(17) == -1 && p.autoCcParam(1) == -1);
    p.send(MidiMessage::controllerEvent(1, 14, 127));
    p.send(MidiMessage::controllerEvent(9, 15, 127));
    p.send(MidiMessage::controllerEvent(16, 16, 127));
    CHECK(p.at(0) == 1.0f && p.at(1) == 1.0f && p.at(2) == 1.0f);
    p.zero();
    p.send(MidiMessage::controllerEvent(1, 17, 127));
    p.send(MidiMessage::controllerEvent(1, 1, 127));
    CHECK(p.at(0) == 0.0f && p.at(1) == 0.0f && p.at(2) == 0.0f);

    // a mapping takes its parameter and its CC from the automap: CC 15 to parameter 0 leaves parameter 1
    auto xml = juce::parseXML(R"(<MIDI><Automation>
        <P_0 paramId="0" midi.channel="1" midi.num="15" midi.type="0"/>
        </Automation></MIDI>)");
    p.midiFromXml(xml.get());
    p.send(MidiMessage::controllerEvent(1, 14, 127));
    CHECK(p.at(0) == 0.0f);
    p.send(MidiMessage::controllerEvent(1, 15, 127));
    CHECK(p.at(0) == 1.0f && p.at(1) == 0.0f);

    // the mapping's channel: CC 15 on channel 2 drives no mapping, so it falls to the automap
    p.zero();
    p.send(MidiMessage::controllerEvent(2, 15, 127));
    CHECK(p.at(0) == 0.0f && p.at(1) == 1.0f);

    // channel 0 in a preset: any channel
    auto any = juce::parseXML(R"(<MIDI><Automation>
        <P_2 paramId="2" midi.channel="0" midi.num="20" midi.type="0"/>
        </Automation></MIDI>)");
    p.midiFromXml(any.get());
    p.send(MidiMessage::controllerEvent(7, 20, 127));
    CHECK(p.at(2) == 1.0f);

    // Learn on, nothing armed: an auto CC neither moves a parameter nor arms one
    p.zero();
    p.midiLearn(true);
    p.send(MidiMessage::controllerEvent(1, 14, 127));
    CHECK(p.at(0) == 0.0f && p.learnParam() == -1);
    p.midiLearn(false);

    // a plugin whose engine reads CCs has no automap
    MapProbe off(false);
    off.send(MidiMessage::controllerEvent(1, 14, 127));
    CHECK(off.at(0) == 0.0f && off.autoCcParam(14) == -1);

    // autoCcOrder: c, then a, take CC 14 and 15; b takes none
    MapProbe ordered(true, { "c", "a" });
    CHECK(ordered.autoCcParam(14) == 2 && ordered.autoCcParam(15) == 0 && ordered.autoCcParam(16) == -1);
    ordered.send(MidiMessage::controllerEvent(1, 14, 127));
    CHECK(ordered.at(2) == 1.0f && ordered.at(0) == 0.0f);

    // SSP_CC_TABLE: the table in the state, for docs/cc-map.md; a preset has none
    juce::XmlElement plain("MIDI");
    ordered.midiToXml(&plain);
    CHECK(plain.getChildByName("AutoCC") == nullptr);
    setenv("SSP_CC_TABLE", "1", 1);
    juce::XmlElement table("MIDI");
    ordered.midiToXml(&table);
    unsetenv("SSP_CC_TABLE");
    auto cc = table.getChildByName("AutoCC");
    CHECK(cc != nullptr && cc->getIntAttribute("controls") == 3 && cc->getNumChildElements() == 2);
    CHECK(cc && cc->getChildElement(0)->getIntAttribute("cc") == 14 &&
          cc->getChildElement(0)->getStringAttribute("name") == "c");

    // Learn takes a note: velocity drives the parameter, note off zeroes it, on the learned channel only
    MapProbe n;
    n.midiLearn(true);
    n.touch(1);
    n.send(MidiMessage::noteOn(3, 60, juce::uint8(64)));
    n.midiLearn(false);
    auto& am = n.midiAutomation();
    CHECK(am.count(1) == 1 && am[1].midi_.type_ == M::T_NOTE && am[1].midi_.num_ == 60 && am[1].midi_.channel_ == 3);
    n.send(MidiMessage::noteOn(3, 60, juce::uint8(127)));
    CHECK(n.at(1) == 1.0f);
    n.send(MidiMessage::noteOff(3, 60));
    CHECK(n.at(1) == 0.0f);
    n.send(MidiMessage::noteOn(4, 60, juce::uint8(127)));
    CHECK(n.at(1) == 0.0f);

    // Learn takes channel pressure, which then drives the parameter
    n.midiLearn(true);
    n.touch(2);
    n.send(MidiMessage::channelPressureChange(3, 10));
    n.midiLearn(false);
    CHECK(am.count(2) == 1 && am[2].midi_.type_ == M::T_PRESSURE);
    n.send(MidiMessage::channelPressureChange(3, 127));
    CHECK(n.at(2) == 1.0f);
    n.send(MidiMessage::channelPressureChange(3, 0));
    CHECK(n.at(2) == 0.0f);
}

int main() {
    juce::ScopedJuceInitialiser_GUI juce;
    Probe p;

    // omni: every channel message type except notes, which wait for noteInput
    CHECK(passed(p, MidiMessage::pitchWheel(1, 0x2345)));
    CHECK(passed(p, MidiMessage::controllerEvent(1, 1, 64)));
    CHECK(passed(p, MidiMessage::controllerEvent(16, 64, 127)));
    CHECK(passed(p, MidiMessage::channelPressureChange(3, 90)));
    CHECK(passed(p, MidiMessage::aftertouchChange(3, 60, 90)));
    CHECK(passed(p, MidiMessage::programChange(5, 31)));

    p.send(MidiMessage::noteOn(1, 60, juce::uint8(100)));
    CHECK(p.messages.empty());
    CHECK(p.notes.empty());

    // noteInput: notes reach both hooks
    p.noteInput(true);
    CHECK(passed(p, MidiMessage::noteOn(1, 60, juce::uint8(100))));
    CHECK(p.notes.size() == 1 && p.notes[0].first == 60 && p.notes[0].second == 100);
    CHECK(passed(p, MidiMessage::noteOff(1, 60)));
    CHECK(p.notes.size() == 1 && p.notes[0].second == 0);

    // system messages carry no channel
    p.send(MidiMessage::midiClock());
    CHECK(p.messages.empty());
    p.send(MidiMessage::midiStart());
    CHECK(p.messages.empty());
    const juce::uint8 sysex[] = { 0x43, 0x00, 0x09 };
    p.send(MidiMessage::createSysExMessage(sysex, int(sizeof sysex)));
    CHECK(p.messages.empty());

    // a channel: others are dropped, for both hooks
    p.midiChannel(2);
    CHECK(passed(p, MidiMessage::pitchWheel(2, 0)));
    p.send(MidiMessage::pitchWheel(3, 0));
    CHECK(p.messages.empty());
    p.send(MidiMessage::noteOn(3, 60, juce::uint8(100)));
    CHECK(p.messages.empty());
    CHECK(p.notes.empty());
    CHECK(passed(p, MidiMessage::noteOn(2, 60, juce::uint8(100))));

    // automation from a preset: an index past the parameters is dropped; CC 7 drives parameter 0,
    // re-entering the automation lock through audioProcessorParameterChanged
    auto xml = juce::parseXML(R"(<MIDI><Automation>
        <P_0 paramId="0" midi.channel="2" midi.num="7" midi.type="0"/>
        <P_5 paramId="5" midi.channel="2" midi.num="8" midi.type="0"/>
        </Automation></MIDI>)");
    p.midiFromXml(xml.get());
    CHECK(p.midiAutomation().size() == 1 && p.midiAutomation().count(0) == 1);
    p.send(MidiMessage::controllerEvent(2, 7, 127));
    CHECK(p.getParameters()[0]->getValue() == 1.0f);

    testCvMappings();
    testLearnFromPatchedJack();
    testAutoMap();

    if (failures) std::fprintf(stderr, "%d failures\n", failures);
    return failures ? 1 : 0;
}
