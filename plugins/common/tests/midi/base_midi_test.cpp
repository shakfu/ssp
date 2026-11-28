// Host test of BaseProcessor::handleMidi's dispatch to midiMessageInput and midiNoteInput, of MIDI
// automation restored from a preset, and of CV mappings; built and run by ../test_base_midi.py.

#include <cstdio>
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

    if (failures) std::fprintf(stderr, "%d failures\n", failures);
    return failures ? 1 : 0;
}
