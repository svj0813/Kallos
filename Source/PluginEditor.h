#pragma once
#include <JuceHeader.h>
#include <BinaryData.h>
#include "PluginProcessor.h"
#include "DSP/PresetBank.h"
#include "DSP/SetlistManager.h"
#include <array>
#include <deque>
#include <vector>
#include <initializer_list>
#include "UI/HaloTheme.h"
#include "UI/HaloLookAndFeel.h"
#include "UI/MorphPad.h"

//==============================================================================
class MidiLearnableSlider : public juce::Slider
{
public:
    std::function<void()> onRightClick;

    void setMidiLearnState (int newBoundCC, bool newIsLearning)
    {
        if (boundCC != newBoundCC || isLearning != newIsLearning)
        {
            boundCC = newBoundCC;
            isLearning = newIsLearning;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onRightClick)
                onRightClick();
            return;
        }
        juce::Slider::mouseDown (e);
    }

    void paint (juce::Graphics& g) override
    {
        juce::Slider::paint (g);

        if (isLearning)
        {
            auto b = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (HaloPalette::amberGold);
            g.drawRoundedRectangle (b, 3.0f, 1.2f);

            auto badge = juce::Rectangle<float> (b.getRight() - 32.0f, b.getY() + 1.0f, 31.0f, 11.0f);
            g.setColour (HaloPalette::amberGold);
            g.fillRoundedRectangle (badge, 1.5f);
            g.setColour (HaloPalette::obsidian);
            g.setFont (HaloType::mono (7.2f, true));
            g.drawText ("LRN", badge, juce::Justification::centred);
        }
        else if (boundCC >= 0)
        {
            auto b = getLocalBounds().toFloat();
            auto badge = juce::Rectangle<float> (b.getRight() - 32.0f, b.getY() + 1.0f, 31.0f, 11.0f);
            g.setColour (HaloPalette::oled);
            g.fillRoundedRectangle (badge, 1.5f);
            g.setColour (HaloPalette::hairline);
            g.drawRoundedRectangle (badge, 1.5f, 0.8f);
            g.setColour (HaloPalette::amberGold);
            g.setFont (HaloType::mono (7.2f, true));
            g.drawText ("CC" + juce::String (boundCC), badge, juce::Justification::centred);
        }
    }

private:
    int  boundCC = -1;
    bool isLearning = false;
};

//==============================================================================
class WavetablePreviewComponent : public juce::Component
{
public:
    WavetablePreviewComponent (const WavetableBank& bankRef, juce::Colour accentCol)
        : bank (bankRef), accent (accentCol) {}

    void updateState (int newTable, float newPos, float newWarp, int newWarpMode)
    {
        if (tableIdx != newTable || std::abs (wtPos - newPos) > 0.002f
            || std::abs (warpAmt - newWarp) > 0.002f || warpMode != newWarpMode)
        {
            tableIdx = newTable;
            wtPos = newPos;
            warpAmt = newWarp;
            warpMode = newWarpMode;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto well = b.reduced (1.0f);
        HaloUi::drawOledWell (g, well, 3.0f);

        // Fine precision scope grid (10% opacity)
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (well, 3.0f);
            g.reduceClipRegion (clip);

            const float gridX = well.getX() + 5.0f;
            const float gridW = well.getWidth() - 10.0f;
            const float gridY = well.getY() + 4.0f;
            const float gridH = well.getHeight() - 8.0f;
            g.setColour (HaloPalette::boneWhite.withAlpha (0.10f));
            for (int i = 1; i < 8; ++i)
                g.fillRect (gridX + gridW * static_cast<float> (i) / 8.0f, gridY, 0.7f, gridH);
            for (int i = 1; i < 4; ++i)
                g.fillRect (gridX, gridY + gridH * static_cast<float> (i) / 4.0f, gridW, 0.7f);

            g.setColour (HaloPalette::boneWhite.withAlpha (0.16f));
            g.fillRect (gridX, well.getCentreY(), gridW, 0.8f);

            for (int layer = 2; layer >= 1; --layer)
            {
                float ghostPos = juce::jlimit (0.0f, 1.0f, wtPos + layer * 0.08f);
                juce::Path ghostPath;
                const int pts = 64;
                for (int i = 0; i < pts; ++i)
                {
                    float normX = static_cast<float> (i) / static_cast<float> (pts - 1);
                    float sample = bank.getPreviewSample (tableIdx, ghostPos, normX);
                    float px = gridX + normX * gridW;
                    float py = well.getCentreY() - sample * (well.getHeight() * 0.34f) - layer * 2.0f;
                    if (i == 0) ghostPath.startNewSubPath (px, py);
                    else ghostPath.lineTo (px, py);
                }
                g.setColour (accent.withAlpha (0.14f / static_cast<float> (layer)));
                g.strokePath (ghostPath, juce::PathStrokeType (1.0f));
            }

            juce::Path wavePath;
            const int steps = 96;
            for (int i = 0; i < steps; ++i)
            {
                double p = static_cast<double> (i) / static_cast<double> (steps - 1);
                double warpedP = p;
                if (warpAmt > 0.001f && warpMode == 1)
                {
                    double pivot = 0.5 - warpAmt * 0.42;
                    warpedP = (p < pivot) ? (0.5 * (p / pivot)) : (0.5 + 0.5 * ((p - pivot) / (1.0 - pivot)));
                }
                else if (warpAmt > 0.001f && warpMode == 2)
                {
                    double synced = p * (1.0 + warpAmt * 2.5);
                    warpedP = synced - std::floor (synced);
                }

                float sample = bank.getPreviewSample (tableIdx, wtPos, static_cast<float> (warpedP));
                float px = gridX + static_cast<float> (p) * gridW;
                float py = well.getCentreY() - sample * (well.getHeight() * 0.38f);
                if (i == 0) wavePath.startNewSubPath (px, py);
                else wavePath.lineTo (px, py);
            }

            g.setColour (accent.withAlpha (0.16f));
            g.strokePath (wavePath, juce::PathStrokeType (3.0f));
            g.setColour (accent);
            g.strokePath (wavePath, juce::PathStrokeType (1.35f));
        }
    }

private:
    const WavetableBank& bank;
    juce::Colour accent;
    int tableIdx = 0;
    float wtPos = 0.5f;
    float warpAmt = 0.0f;
    int warpMode = 0;
};

//==============================================================================
// FLEX-Style Sound Pack Artwork & Clickable Preset Browser Card
//==============================================================================
class FlexPackBrowserComponent : public juce::Component,
                                 private juce::ListBoxModel
{
public:
    std::function<void (int)> onPresetSelected;

    FlexPackBrowserComponent()
    {
        artworks[0] = juce::ImageCache::getFromMemory (BinaryData::art_crystal_halo_png,     BinaryData::art_crystal_halo_pngSize);
        artworks[1] = juce::ImageCache::getFromMemory (BinaryData::art_cathedral_choir_png,  BinaryData::art_cathedral_choir_pngSize);
        artworks[2] = juce::ImageCache::getFromMemory (BinaryData::art_supersaw_horizon_png, BinaryData::art_supersaw_horizon_pngSize);
        artworks[3] = juce::ImageCache::getFromMemory (BinaryData::art_bowed_cello_png,      BinaryData::art_bowed_cello_pngSize);
        artworks[4] = juce::ImageCache::getFromMemory (BinaryData::art_celestial_harp_png,   BinaryData::art_celestial_harp_pngSize);
        artworks[5] = juce::ImageCache::getFromMemory (BinaryData::art_velvet_sanctuary_png, BinaryData::art_velvet_sanctuary_pngSize);

        presetListBox.setModel (this);
        presetListBox.setRowHeight (25);
        presetListBox.setColour (juce::ListBox::backgroundColourId, HaloPalette::oled);
        presetListBox.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        presetListBox.setOutlineThickness (0);
        addAndMakeVisible (presetListBox);
    }

    void refreshPresets (const std::vector<HaloPreset>& newPresets, int selectedIdx)
    {
        presets = newPresets;
        selectedIndex = presets.empty() ? -1 : juce::jlimit (0, static_cast<int> (presets.size()) - 1, selectedIdx);
        presetListBox.updateContent();
        if (selectedIndex >= 0)
            presetListBox.selectRow (selectedIndex, true, false);
        repaint();
    }

    void setSelectedPresetIndex (int idx)
    {
        if (presets.empty())
            return;
        selectedIndex = juce::jlimit (0, static_cast<int> (presets.size()) - 1, idx);
        presetListBox.selectRow (selectedIndex, true, false);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        HaloUi::drawRecessedBay (g, b.reduced (1.0f), 4.0f, false);

        // Recessed cover artwork window
        auto artRect = juce::Rectangle<float> (7.0f, 7.0f, b.getWidth() - 14.0f, 128.0f);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRoundedRectangle (artRect.expanded (1.0f), 3.5f);

        const int artIdx = (selectedIndex >= 0) ? (selectedIndex % 6) : 0;
        const auto& artImg = artworks[static_cast<size_t> (artIdx)];

        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (artRect, 2.5f);
            g.reduceClipRegion (clip);

            if (artImg.isValid())
                g.drawImage (artImg, artRect, juce::RectanglePlacement::fillDestination);

            // Dark editorial scrim over artwork bottom
            juce::ColourGradient scrim (juce::Colour (0x00101215), artRect.getX(), artRect.getY() + 40.0f,
                                         juce::Colour (0xF20B0C0E), artRect.getX(), artRect.getBottom(), false);
            g.setGradientFill (scrim);
            g.fillRect (artRect);

            g.setFont (HaloType::sans (8.0f, true, 0.16f));
            g.setColour (HaloPalette::amberGold);
            g.drawText ("HALO  //  SCORING COLLECTION", 18, 84, getWidth() - 36, 12, juce::Justification::left);

            juce::String activeName = (selectedIndex >= 0 && selectedIndex < static_cast<int> (presets.size()))
                                        ? presets[static_cast<size_t> (selectedIndex)].name
                                        : "INIT // RAW SAW";
            g.setFont (HaloType::sans (13.0f, true, 0.02f));
            g.setColour (HaloPalette::boneWhite);
            g.drawText (activeName, 18, 98, getWidth() - 36, 18, juce::Justification::left, true);

            g.setFont (HaloType::sans (8.0f, false, 0.12f));
            g.setColour (HaloPalette::mutedText);
            g.drawText ("DUAL WAVETABLE  /  FDN SHIMMER CLOUD", 18, 118, getWidth() - 36, 12, juce::Justification::left);

            // Inset glass catch-light
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (artRect.getX() + 2.0f, artRect.getBottom() - 1.0f, artRect.getWidth() - 4.0f, 1.0f);
        }
        g.setColour (juce::Colour (0xff060708));
        g.drawRoundedRectangle (artRect, 2.5f, 1.0f);

        // Hairline & Browser Header
        HaloUi::drawEtchedHorizontalSeam (g, 143.0f, 8.0f, static_cast<float> (getWidth() - 8));

        g.setFont (HaloType::sans (8.8f, true, 0.14f));
        g.setColour (HaloPalette::mutedText);
        g.drawText ("PRESET LIBRARY", 12, 149, 140, 14, juce::Justification::left);

        g.setFont (HaloType::mono (7.8f, true, 0.03f));
        g.setColour (HaloPalette::dimText);
        g.drawText (juce::String (presets.size()) + " PATCHES", getWidth() - 102, 149, 90, 14, juce::Justification::right);

        // Corner screws at bottom of bay
        HaloUi::drawHexScrew (g, 12.0f, static_cast<float> (getHeight() - 11.0f), 3.2f);
        HaloUi::drawHexScrew (g, static_cast<float> (getWidth() - 12), static_cast<float> (getHeight() - 11.0f), 3.2f);
    }

    void resized() override
    {
        presetListBox.setBounds (7, 168, getWidth() - 14, getHeight() - 192);
    }

private:
    int getNumRows() override { return static_cast<int> (presets.size()); }

    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override
    {
        if (rowNumber < 0 || rowNumber >= static_cast<int> (presets.size()))
            return;

        auto r = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height));
        if (rowIsSelected)
        {
            juce::ColourGradient sel (juce::Colour (0xff25201A), r.getX(), r.getY(),
                                       juce::Colour (0xff151412), r.getX(), r.getBottom(), false);
            g.setGradientFill (sel);
            g.fillRect (r);
            g.setColour (HaloPalette::amberGold);
            g.fillRect (0.0f, 2.0f, 2.2f, static_cast<float> (height - 4));
            g.setColour (HaloPalette::amberGold.withAlpha (0.20f));
            g.fillRect (2.2f, 0.0f, static_cast<float> (width) - 2.2f, 1.0f);
        }
        else
        {
            g.setColour (juce::Colour (0xff0E1013).withAlpha ((rowNumber % 2 == 0) ? 0.35f : 0.0f));
            g.fillRect (r);
        }

        g.setColour (HaloPalette::hairline.withAlpha (0.35f));
        g.fillRect (6.0f, static_cast<float> (height - 1), static_cast<float> (width - 12), 1.0f);

        const auto& preset = presets[static_cast<size_t> (rowNumber)];
        g.setFont (HaloType::sans (10.0f, rowIsSelected, 0.02f));
        g.setColour (rowIsSelected ? HaloPalette::boneWhite : HaloPalette::mutedText);
        g.drawText (preset.name, 12, 0, width - 64, height, juce::Justification::centredLeft, true);

        g.setFont (HaloType::mono (7.4f, true, 0.05f));
        g.setColour (rowIsSelected ? HaloPalette::amberGold : HaloPalette::dimText);
        g.drawText (preset.bank, width - 58, 0, 46, height, juce::Justification::centredRight);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < static_cast<int> (presets.size()))
        {
            selectedIndex = row;
            if (onPresetSelected)
                onPresetSelected (row);
            repaint();
        }
    }

    std::array<juce::Image, 6> artworks;
    std::vector<HaloPreset> presets;
    int selectedIndex = 0;
    juce::ListBox presetListBox;
};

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

    HaloEngineAudioProcessor& audioProcessor;
    BoutiqueLookAndFeel customLookAndFeel;
    HaloSetlistManager setlistManager;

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

    // TAB 0: 3-Zone STAGE VIEW
    MorphPadComponent        morphPad;
    FlexPackBrowserComponent packBrowser;

    juce::TextButton prevSongButton   { "< PREV" };
    juce::TextButton nextSongButton   { "NEXT >" };
    juce::TextButton addSongButton    { "+ PIN" };
    juce::TextButton removeSongButton { "DEL" };

    MidiLearnableSlider droneLevelSlider, timbreMacroSlider, shimmerSlider, spaceMixSlider;
    MidiLearnableSlider spaceWarpSlider,  spaceModSlider,    spaceDampSlider, airMacroSlider;
    juce::Label         droneLevelLabel,  timbreMacroLabel,  shimmerLabel,  spaceMixLabel;
    juce::Label         spaceWarpLabel,   spaceModLabel,     spaceDampLabel, airMacroLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> droneLevelAtt, timbreMacroAtt, shimmerAtt, spaceMixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spaceWarpAtt,  spaceModAtt,    spaceDampAtt, airMacroAtt;

    // TAB 1: SYNTH ENGINE
    WavetablePreviewComponent oscAPreview;
    WavetablePreviewComponent oscBPreview;

    juce::ComboBox oscATableBox, oscAWarpModeBox;
    juce::Slider   oscAPosSlider, oscAWarpSlider, oscALevelSlider;
    juce::Label    oscAPosLabel, oscAWarpLabel, oscALevelLabel;

    juce::ComboBox oscBTableBox;
    juce::Slider   oscBPosSlider, oscBOctSlider, oscBLevelSlider, airNoiseSlider;
    juce::Label    oscBPosLabel, oscBOctLabel, oscBLevelLabel, airNoiseLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oscATableAtt, oscAWarpModeAtt, oscBTableAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   oscAPosAtt, oscAWarpAtt, oscALevelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   oscBPosAtt, oscBOctAtt, oscBLevelAtt, airNoiseAtt;

    juce::ComboBox filterModeBox, lfo1ShapeBox, lfo2ShapeBox;
    juce::Slider   filterResSlider, filterEnvSlider, driveSlider;
    juce::Slider   lfo1RateSlider, lfo1WtSlider, lfo2RateSlider, lfo2CutSlider;
    juce::Label    filterResLabel, filterEnvLabel, driveLabel;
    juce::Label    lfo1RateLabel, lfo1WtLabel, lfo2RateLabel, lfo2CutLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterModeAtt, lfo1ShapeAtt, lfo2ShapeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   filterResAtt, filterEnvAtt, driveAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   lfo1RateAtt, lfo1WtAtt, lfo2RateAtt, lfo2CutAtt;

    std::array<juce::Slider, 6> voiceFaders;
    std::array<juce::Label, 6>  voiceLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> voiceAtts;

    juce::Slider detuneSlider, widthSlider, glideSlider, attackSlider, releaseSlider;
    juce::Label  detuneLabel, widthLabel, glideLabel, attackLabel, releaseLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> detuneAtt, widthAtt, glideAtt, attackAtt, releaseAtt;

    juce::MidiKeyboardComponent midiKeyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
