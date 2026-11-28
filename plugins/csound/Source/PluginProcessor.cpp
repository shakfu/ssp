#include "PluginProcessor.h"

#include "tree-sitter-csound-highlights.h"

extern "C" const TSLanguage* tree_sitter_csound(void);

PluginProcessor::PluginProcessor()
    : ScriptProcessor(std::make_unique<csnd::CsoundEngine>(), "/media/BOOT/csound",
                      { 7773, "CSND_KEYBOARD", ".csd", ";", tree_sitter_csound, CSOUND_HIGHLIGHTS }) {
    noteInput(true);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new PluginProcessor();
}
