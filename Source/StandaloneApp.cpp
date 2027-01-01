#include <JuceHeader.h>
#include "PluginProcessor.h"

#if JUCE_MODULE_AVAILABLE_juce_audio_plugin_client
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

// ==============================================================================
// Custom standalone JUCE application.
//
// JUCE's default StandaloneFilterApp::createPluginHolder() passes nullptr for
// preferredSetupOptions, so AudioDeviceManager::initialise() opens the device at
// its own default buffer size (often small on Linux PipeWire/ALSA and mobile,
// which starves the audio thread). We override juce_CreateApplication() to pass
// a preferred setup that requests a 512-sample buffer at startup, while still
// honouring any previously-saved device state on subsequent launches.
// ==============================================================================

// Default standalone audio device buffer size at startup (samples).
static constexpr int kDefaultStandaloneBufferSize = 1024;

namespace
{

class KallosStandaloneApp : public juce::JUCEApplication
{
public:
    KallosStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = JucePlugin_Name;
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
#if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
#else
        options.folderName          = "";
#endif
        appProperties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override              { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override           { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override              { return true; }
    void anotherInstanceStarted (const juce::String&) override    {}

    juce::StandaloneFilterWindow* createWindow()
    {
        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
        {
            jassertfalse;
            return nullptr;
        }
        return new juce::StandaloneFilterWindow (getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
            createPluginHolder());
    }

    std::unique_ptr<juce::StandalonePluginHolder> createPluginHolder()
    {
#if (JUCE_ANDROID || JUCE_IOS) && ! JUCE_DONT_AUTO_OPEN_MIDI_DEVICES_ON_MOBILE
        constexpr bool autoOpenMidiDevices = true;
#else
        constexpr bool autoOpenMidiDevices = false;
#endif

#if defined (JucePlugin_PreferredChannelConfigurations)
        constexpr juce::StandalonePluginHolder::PluginInOuts channels[] { JucePlugin_PreferredChannelConfigurations };
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig (channels, juce::numElementsInArray (channels));
#else
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig;
#endif

        // Request a 512-sample device buffer at startup so PipeWire/ALSA and
        // mobile backends don't open with a tiny buffer that starves the audio
        // thread. Only the buffer size is overridden; sample rate and channel
        // layout fall back to the device defaults (or previously-saved state).
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> synthOnlyChannels { { 0, 2 } };

        juce::AudioDeviceManager::AudioDeviceSetup setup;
        setup.sampleRate = 48000.0;
        setup.bufferSize = kDefaultStandaloneBufferSize;
        setup.useDefaultInputChannels = false;
        setup.inputChannels.clear();
        setup.useDefaultOutputChannels = true;

        auto holder = std::make_unique<juce::StandalonePluginHolder> (appProperties.getUserSettings(),
                                                                      false,
                                                                      juce::String{},
                                                                      &setup,
                                                                      synthOnlyChannels,
                                                                      autoOpenMidiDevices);

        if (auto* currentType = holder->deviceManager.getCurrentDeviceTypeObject())
        {
            currentType->scanForDevices();
            const auto outNames = currentType->getDeviceNames (false);
            const int pwIdx = outNames.indexOf ("PipeWire Sound Server");
            const int defaultIdx = pwIdx >= 0 ? pwIdx : juce::jmax (0, currentType->getDefaultDeviceIndex (false));
            auto currentSetup = holder->deviceManager.getAudioDeviceSetup();
            if (outNames.size() > 0)
            {
                currentSetup.outputDeviceName = outNames[defaultIdx];
                currentSetup.inputDeviceName.clear();
                currentSetup.sampleRate = 48000.0;
                currentSetup.bufferSize = kDefaultStandaloneBufferSize;
                currentSetup.useDefaultInputChannels = false;
                currentSetup.inputChannels.clear();
                currentSetup.useDefaultOutputChannels = false;
                currentSetup.outputChannels.clear();
                currentSetup.outputChannels.setRange (0, 2, true);
                holder->deviceManager.setAudioDeviceSetup (currentSetup, true);
            }
        }
        holder->getMuteInputValue().setValue (true);
        return holder;
    }

    void initialise (const juce::String&) override
    {
        mainWindow = juce::rawToUniquePtr (createWindow());

        if (mainWindow != nullptr)
        {
#if JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE
            juce::Desktop::getInstance().setKioskModeComponent (mainWindow.get(), false);
#endif
            mainWindow->setVisible (true);
        }
        else
        {
            pluginHolder = createPluginHolder();
        }
    }

    void shutdown() override
    {
        pluginHolder = nullptr;
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (pluginHolder != nullptr)
            pluginHolder->savePluginState();
        if (mainWindow != nullptr)
            mainWindow->pluginHolder->savePluginState();
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay (100, []()
            {
                if (auto app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
        else
        {
            quit();
        }
    }

protected:
    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;

private:
    std::unique_ptr<juce::StandalonePluginHolder> pluginHolder;
};

} // namespace

juce::JUCEApplicationBase* juce_CreateApplication()
{
    return new KallosStandaloneApp();
}
