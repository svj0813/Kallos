#pragma once
#include <JuceHeader.h>
#include <BinaryData.h>
#include "../DSP/PresetBank.h"
#include "KallosTheme.h"
#include <array>
#include <vector>

//==============================================================================
class FlexPackBrowserComponent : public juce::Component,
                                 private juce::ListBoxModel
{
public:
    std::function<void (int)> onPresetSelected;

    FlexPackBrowserComponent();

    void refreshPresets (const std::vector<HaloPreset>& newPresets, int selectedIdx);
    void setSelectedPresetIndex (int idx);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    int getNumRows() override;
    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;

    std::array<juce::Image, 6> artworks;
    std::vector<HaloPreset> presets;
    int selectedIndex = 0;
    juce::ListBox presetListBox;
};
