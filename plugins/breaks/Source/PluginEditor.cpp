#include "PluginEditor.h"

PluginEditor::PluginEditor(PluginProcessor& p)
    : EngineEditor(p, p.pages(), p.buttons(), PluginProcessor::CARD_DIR), processor_(p) {}

void PluginEditor::loaded(const String& file, const String& dir) {
    processor_.loadCard(file.isNotEmpty() ? file : dir);
}

void PluginEditor::step(int dir) {
    processor_.brks().stepBank(dir);
}

String PluginEditor::browseFrom() {
    String card = processor_.brks().folder();
    return card.isNotEmpty() && File(card).isDirectory() ? card : String(PluginProcessor::CARD_DIR);
}

void PluginEditor::drawStatus(Graphics& g, Rectangle<int> area) {
    static constexpr int lineH = 30;
    static const char* const triggers[] = { "kick", "snare", "hihat", "random" };  // TRIGGER_MODE_
    auto& e = processor_.brks();
    auto s = e.status();
    String card = e.folder();
    String message = String::fromUTF8(e.message().c_str());
    g.setColour(Colours::white);
    g.drawText(card.isEmpty() ? String("no card: Load a sample manager folder") : File(card).getFileName(),
               area.removeFromTop(lineH), Justification::left);
    if (message != "Ready") {
        g.setColour(Colours::orange);
        g.drawFittedText(message, area.removeFromTop(lineH * 2), Justification::topLeft, 2, 1.0f);
    }
    if (!s.loaded) return;
    g.setColour(Colours::white);
    // with Amen CV patched, the slice it last chose, which plays from the next beat, in orange as the marks are
    auto line = area.removeFromTop(lineH);
    String where = "bank " + String(s.bank + 1) + "  sample " + String(s.slot + 1) + "  slice " + String(s.slice + 1) +
                   (s.slices ? "/" + String(s.slices) : String());
    g.drawText(where, line, Justification::left);
    if (s.amenSlice >= 0) {
        g.setColour(Colours::orange);
        g.drawText("CV slice " + String(s.amenSlice + 1), line, Justification::right);
        g.setColour(Colours::white);
    }
    g.drawText(String(s.tempo) + " bpm  " + (s.stopped ? "stopped" : "playing"), area.removeFromTop(lineH),
               Justification::left);
    g.setColour(Colours::grey);
    g.drawText("trig " + String(triggers[s.triggerMode & 3]) + "  clock " + PluginProcessor::CLOCK_NAMES[std::min(s.division, 6u)],
               area.removeFromTop(lineH), Justification::left);
    // the Grimoire's effects (effectN-on, break_fx_toggle) and the firmware's (FX_ in definitions.h)
    static const char* const slots[16] = { "distort", "loss", "crush", "filter", "stretch", "delay", "comb", "repeat",
                                           "reverb", "pan", "pitch-", "pitch+", "reverse", "retrig", "retrig+",
                                           "tape stop" };
    static const char* const fx[16] = { "saturate", "loss", "distort", "crush", "stretch", "delay", "comb", "repeat",
                                        "gate", "reverb", "pan", "scratch", "filter", "pitch", "reverse", "tape stop" };
    auto names = [](uint16_t bits, const char* const* n) {
        StringArray a;
        for (int i = 0; i < 16; i++)
            if (bits & (1u << i)) a.add(n[i]);
        return a.isEmpty() ? String("-") : a.joinIntoString(" ");
    };
    g.drawFittedText("grimoire " + String(s.rune + 1) + ": " + names(s.allowed, slots), area.removeFromTop(lineH * 2),
                     Justification::topLeft, 2, 1.0f);
    g.drawFittedText("playing: " + names(s.effects, fx), area.removeFromTop(lineH * 2), Justification::topLeft, 2,
                     1.0f);
}
