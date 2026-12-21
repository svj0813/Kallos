#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "DSP/PresetBank.h"
#include "DSP/SetlistManager.h"
#include <array>
#include <initializer_list>
#include "UI/HaloTheme.h"
#include "UI/HaloLookAndFeel.h"
#include "UI/MidiLearnableSlider.h"
#include "UI/StageView.h"
#include "UI/EngineView.h"

#if JUCE_DEBUG
 #include <melatonin_inspector/melatonin_inspector.h>
#endif

//==============================================================================
class PluginEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    PluginEditor (HaloEngineAudioProcessor&);
    ~PluginEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    void timerCallback() override;
    void setActiveTab (int tabIndex);
    void refreshPresetList (int selectIndex);
    void loadPresetIndex (int newIndex);
    void triggerSavePresetDialog();
    void triggerAddSetlistSlotDialog();
    void showMidiLearnMenuForParam (juce::Component* target, const juce::String& paramID, const juce::String& displayName);
    void rebuildChassisCache();
    void updateSetlistDisplay();

    HaloEngineAudioProcessor& audioProcessor;
    BoutiqueLookAndFeel customLookAndFeel;
    HaloSetlistManager setlistManager;

    // GPU compositing for the editor (60 Hz timer drives repaints; no continuous repaint).
    juce::OpenGLContext openGLContext;

#if JUCE_DEBUG
    melatonin::Inspector inspector { *this };
    juce::TextButton inspectButton { "INSPECT" };
#endif

    juce::Image chassisImage;

    int currentTab = 0;
    int currentPresetIdx = 0;

    // Header Navigation & Preset Bar
    juce::TextButton stageTabButton { "STAGE" };
    juce::TextButton synthTabButton { "ENGINE" };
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
