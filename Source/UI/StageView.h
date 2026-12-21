#pragma once
#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "../DSP/SetlistManager.h"
#include "HaloTheme.h"
#include "MidiLearnableSlider.h"
#include "MorphPad.h"
#include "FlexPackBrowserComponent.h"
#include <array>
#include <initializer_list>
#include <vector>

//==============================================================================
class StageView : public juce::Component
{
public:
    StageView (HaloEngineAudioProcessor& proc, HaloSetlistManager& setlistMgr);

    void resized() override;
    void paint (juce::Graphics& g) override;

    void tick (float audioLevel, float modWheel, float expression);
    void refreshPresets (const std::vector<HaloPreset>& presets, int selectedIdx);
    void setSelectedPresetIndex (int idx);
    void setSongInfo (const juce::String& title, int currentIndex, int totalCount,
                      int keyIndex, int octaveIndex);

    std::function<void (int)> onPresetSelected;
    std::function<void()> onPrevSong;
    std::function<void()> onNextSong;
    std::function<void()> onPinSong;
    std::function<void()> onDeleteSong;
    std::function<void (MidiLearnableSlider&, const juce::String&, const juce::String&)> onMidiLearnRequest;

    // Exposed for editor timer MIDI-learn state sync.
    MidiLearnableSlider droneLevelSlider, timbreMacroSlider, shimmerSlider, spaceMixSlider;
    MidiLearnableSlider spaceWarpSlider,  spaceModSlider,    spaceDampSlider, airMacroSlider;

private:
    static juce::String formatSongBadge (const juce::String& title, int currentIndex, int totalCount,
                                         int keyIndex, int octaveIndex);

    HaloEngineAudioProcessor& audioProcessor;
    HaloSetlistManager& setlistManager;

    MorphPadComponent        morphPad;
    FlexPackBrowserComponent packBrowser;

    juce::TextButton prevSongButton   { "< PREV" };
    juce::TextButton nextSongButton   { "NEXT >" };
    juce::TextButton addSongButton    { "+ PIN" };
    juce::TextButton removeSongButton { "DEL" };

    juce::Label         droneLevelLabel,  timbreMacroLabel,  shimmerLabel,  spaceMixLabel;
    juce::Label         spaceWarpLabel,   spaceModLabel,     spaceDampLabel, airMacroLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> droneLevelAtt, timbreMacroAtt, shimmerAtt, spaceMixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spaceWarpAtt,  spaceModAtt,    spaceDampAtt, airMacroAtt;

    // Ambient Arp / Chord Engine (compact footer controls)
    juce::Label arpLabel;
    juce::ComboBox arpModeBox, arpRateBox, arpVoicingBox;
    juce::Slider arpStrumSlider;
    juce::Label arpStrumLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> arpModeAtt, arpRateAtt, arpVoicingAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> arpStrumAtt;

    juce::String songBadgeText;
    bool hasSong = false;
};
