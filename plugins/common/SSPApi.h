
#include "../../ssp-sdk/Percussa.h"

// Each plugin's Source/SSPApi.cpp includes this once and calls SSP_PLUGIN_EXPORTS (below).


#include "SSPApiProcessor.h"

void SSP_defaultDescriptor(Percussa::SSP::PluginDescriptor* desc) {
    std::vector<std::string> inNames;
    std::vector<std::string> outNames;
    auto busProps = PluginProcessor::getBusesProperties();

    for (auto layout : busProps.inputLayouts) { inNames.push_back(layout.busName.toStdString()); }
    for (auto layout : busProps.outputLayouts) { outNames.push_back(layout.busName.toStdString()); }

    desc->name = JucePlugin_Name;
    desc->descriptiveName = JucePlugin_Desc;
    desc->manufacturerName = JucePlugin_Manufacturer;
    desc->version = SSP_VERSION_STRING;
    desc->uid = (int)JucePlugin_VSTUniqueID;
    desc->inputChannelNames = inNames;
    desc->outputChannelNames = outNames;
    desc->colour = Colours::green.getARGB();
}


Percussa::SSP::PluginDescriptor* SSP_createDescriptor() {
    auto desc = new Percussa::SSP::PluginDescriptor;
    SSP_defaultDescriptor(desc);
    return desc;
}


extern "C" __attribute__((visibility("default"))) void getApiVersion(unsigned& major, unsigned& minor) {
    major = Percussa::SSP::API_MAJOR_VERSION;
    minor = Percussa::SSP::API_MINOR_VERSION;
}

#define CAT_MODULATION "Modulation"
#define CAT_FX "FX"
#define CAT_OSCILLATOR "Oscillator"
#define CAT_UTILITY "Utility"
#define CAT_MIDI "Midi"

// Synthor's four entry points for PluginProcessor, e.g. SSP_PLUGIN_EXPORTS(Colour(240, 160, 40), CAT_FX, CAT_MIDI).
// The extended descriptor sets supportCompactUI_, so rack can host the plugin.
#define SSP_PLUGIN_EXPORTS(COLOUR, ...)                                                                              \
    extern "C" __attribute__((visibility("default"))) Percussa::SSP::PluginDescriptor* createDescriptor() {         \
        auto desc = new Percussa::SSP::PluginDescriptor;                                                             \
        SSP_defaultDescriptor(desc);                                                                                 \
        desc->colour = (COLOUR).getARGB();                                                                           \
        return desc;                                                                                                 \
    }                                                                                                                \
    extern "C" __attribute__((visibility("default"))) Percussa::SSP::PluginInterface* createInstance() {            \
        SSP_DEBUG_JUCE_INITIALISER                                                                                   \
        return new SSP_PluginInterface(new PluginProcessor());                                                       \
    }                                                                                                                \
    extern "C" __attribute__((visibility("default"))) bool apiExtensions() { return true; }                         \
    extern "C" __attribute__((visibility("default"))) Percussa::SSP::PluginDescriptor* createExtendedDescriptor() { \
        auto desc = new SSPExtendedApi::PluginDescriptor;                                                            \
        SSP_defaultDescriptor(desc);                                                                                 \
        desc->colour = (COLOUR).getARGB();                                                                           \
        desc->supportCompactUI_ = true;                                                                              \
        desc->categories_ = {__VA_ARGS__};                                                                           \
        return desc;                                                                                                 \
    }

// a debug build loaded through this API has no MessageManager; this creates one for the call
#ifdef JUCE_DEBUG
#define SSP_DEBUG_JUCE_INITIALISER ScopedJuceInitialiser_GUI juceInitialiser_;
#else
#define SSP_DEBUG_JUCE_INITIALISER
#endif


#if 0
// now using ScopedJuceInitialiser_GUI juceInitialiser_;


// MessageManager for JUCE
// JUCE requires a message manager if we load via this api, otherwise you get assertions in debug
// in release you do not get this !
// this is a utility class for use by plugins that need it, so crated in their SSPApi.cpp
class MsgThead : public juce::Thread {
public:
    MsgThead();
    void run() override;
};
struct MsgThreadManager {
    MsgThreadManager();
    MsgThead msgThread_;
};
MsgThead::MsgThead() : Thread(String(JucePlugin_Name) + String(": MsgThread")) {}
void MsgThead::run() {
    if (MessageManager::getInstance()->isThisTheMessageThread()) {
        MessageManager::getInstance()->runDispatchLoop();
    }
}
MsgThreadManager::MsgThreadManager() {
    if (MessageManager::getInstanceWithoutCreating() == nullptr) {
//            std::cerr << "create Message manager in " << JucePlugin_Name << std::endl;
        MessageManager::getInstance();
        msgThread_.startThread();
    }
}
static MsgThreadManager* msgThreadManager = nullptr;

#endif