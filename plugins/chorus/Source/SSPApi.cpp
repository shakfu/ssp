#include "PluginProcessor.h"
#include "SSPApi.h"

AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new PluginProcessor();
}

SSP_PLUGIN_EXPORTS(PluginProcessor::colour(), CAT_FX)
