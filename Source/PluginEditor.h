#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "DSP/PresetBank.h"
#include "DSP/SetlistManager.h"
#include <array>
#include <functional>
#include <initializer_list>
#include <memory>
#include <vector>
#include "UI/KallosTheme.h"
#include "UI/KallosLookAndFeel.h"
#include "UI/MidiLearnableSlider.h"
#include "UI/StageView.h"
#include "UI/EngineView.h"

#if JUCE_DEBUG
 #include <melatonin_inspector/melatonin_inspector.h>
#endif

//==============================================================================
/** WebBrowserComponent with hooks for first-paint telemetry and dev-server fallback. */
class HaloWebView : public juce::WebBrowserComponent
{
public:
    using WebBrowserComponent::WebBrowserComponent;

    std::function<void (const juce::String&)> onPageLoaded;
    std::function<bool (const juce::String&)> onLoadError;

    void pageFinishedLoading (const juce::String& url) override
    {
        juce::WebBrowserComponent::pageFinishedLoading (url);
        if (onPageLoaded)
            onPageLoaded (url);
    }

    bool pageLoadHadNetworkError (const juce::String& errorInfo) override
    {
        // Returning false suppresses the built-in browser error page.
        if (onLoadError && onLoadError (errorInfo))
            return false;
        return juce::WebBrowserComponent::pageLoadHadNetworkError (errorInfo);
    }
};

//==============================================================================
class PluginEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    PluginEditor (KallosAudioProcessor&);
    ~PluginEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    void timerCallback() override;
    void setActiveTab (int tabIndex);
    void refreshPresetList (int selectIndex);
    void loadPresetIndex (int newIndex);
    void activateInitPreset();
    void triggerSavePresetDialog();
    void triggerAddSetlistSlotDialog();
    void triggerSetlistSlot (int index);
    void addCurrentPresetToSetlist (const juce::String& title);
    void removeSetlistSlot (int index);
    void reorderSetlistSlot (int from, int to);
    void showMidiLearnMenuForParam (juce::Component* target, const juce::String& paramID, const juce::String& displayName);
    void rebuildChassisCache();
    void updateSetlistDisplay();
    juce::WebBrowserComponent::Options makeWebOptions();
    void attachWebParameters();
    void emitWebTelemetry();
    void rebuildWebPresetListJson();
    void rebuildWebSetlistJson();
    void rebuildWebMidiJson();

    KallosAudioProcessor& audioProcessor;
    BoutiqueLookAndFeel customLookAndFeel;
    HaloSetlistManager setlistManager;

    // GPU compositing for the editor (60 Hz timer drives repaints; no continuous repaint).
    juce::OpenGLContext openGLContext;

#if JUCE_DEBUG
    melatonin::Inspector inspector { *this };
    juce::TextButton inspectButton { "INSPECT" };
#endif

    juce::Image chassisImage;

    int currentTab = 2;
    int currentPresetIdx = 0;

    // Header Navigation & Preset Bar
    juce::TextButton stageTabButton { "STAGE" };
    juce::TextButton synthTabButton { "ENGINE" };
    juce::TextButton webTabButton   { "WEB" };
    juce::TextButton prevPresetButton { "<" };
    juce::TextButton nextPresetButton { ">" };
    juce::ComboBox   presetSelector;
    juce::TextButton initPresetButton { "INIT" };
    juce::TextButton savePresetButton { "SAVE" };
    juce::TextButton audioMidiButton { "AUDIO / MIDI" };
    MidiLearnableSlider masterVolSlider;
    juce::Label         masterVolLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterVolAtt;

    // Global Performance Root Key + Octave + Drone / Swell
    std::array<juce::TextButton, 12> globalKeyButtons;
    std::array<juce::TextButton, 3>  octaveButtons;
    juce::TextButton dronePowerButton  { "DRONE" };
    juce::TextButton prayerMacroButton { "SWELL" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dronePowerAtt, prayerMacroAtt;

    // TAB 0: STAGE VIEW
    StageView stageView;

    // TAB 1: ENGINE VIEW
    EngineView engineView;

    // Shared keyboard (visible only on ENGINE tab)
    juce::MidiKeyboardComponent midiKeyboard;

    //==========================================================================
    // JUCE 9 WebView bridge. Relay names are stable web-facing IDs; each is
    // attached below to an existing APVTS parameter. No DSP/preset IDs change.
    juce::WebSliderRelay webDroneRelay      { "DRONE" };       // DRONE_LEVEL
    juce::WebSliderRelay webTimbreRelay     { "TIMBRE" };      // FILTER_ENV_AMT
    juce::WebSliderRelay webShimmerRelay    { "SHIMMER" };     // SHIMMER_AMT
    juce::WebSliderRelay webSpaceRelay      { "SPACE" };       // AMBIENCE_MIX
    juce::WebSliderRelay webSizeRelay       { "SIZE" };        // AMBIENCE_DECAY
    juce::WebSliderRelay webChorusRelay     { "CHORUS" };      // SYNTH_DETUNE
    juce::WebSliderRelay webDampRelay       { "DAMP" };        // SPACE_DAMP
    juce::WebSliderRelay webAirRelay        { "AIR" };         // AIR_NOISE
    juce::WebSliderRelay webMasterGainRelay { "MASTER_GAIN" }; // MASTER_VOL
    juce::WebSliderRelay webMorphXRelay     { "MORPH_X" };
    juce::WebSliderRelay webMorphYRelay     { "MORPH_Y" };
    juce::WebSliderRelay webOscAPosRelay    { "OSC_A_POS" };
    juce::WebSliderRelay webArpStrumRelay   { "ARP_STRUM_MS" };
    juce::WebSliderRelay webDroneOctaveRelay { "DRONE_OCTAVE" }; // AudioParameterInt (0..2)

    juce::WebComboBoxRelay webArpModeRelay    { "ARP_MODE" };
    juce::WebComboBoxRelay webArpRateRelay    { "ARP_RATE" };
    juce::WebComboBoxRelay webArpVoicingRelay { "ARP_VOICING" };
    juce::WebComboBoxRelay webDroneKeyRelay   { "DRONE_KEY" };

    juce::WebToggleButtonRelay webDroneActiveRelay { "DRONE_ACTIVE" }; // DRONE_ON
    juce::WebToggleButtonRelay webSwellActiveRelay { "SWELL_ACTIVE" }; // PRAYER_MACRO

    bool usingDevServer = false;
    bool webPageLoaded = false;
    bool webInitMode = false;
    int  webTelemetryTick = 0;
    juce::String webPresetListJson;
    juce::String webSetlistJson;
    juce::String webMidiJson;

    HaloWebView webView { makeWebOptions() };

    std::vector<std::unique_ptr<juce::WebSliderParameterAttachment>> webSliderAttachments;
    std::vector<std::unique_ptr<juce::WebComboBoxParameterAttachment>> webComboAttachments;
    std::vector<std::unique_ptr<juce::WebToggleButtonParameterAttachment>> webToggleAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
