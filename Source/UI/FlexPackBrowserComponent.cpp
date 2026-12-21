#include "FlexPackBrowserComponent.h"

FlexPackBrowserComponent::FlexPackBrowserComponent()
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

void FlexPackBrowserComponent::refreshPresets (const std::vector<HaloPreset>& newPresets, int selectedIdx)
{
    presets = newPresets;
    selectedIndex = presets.empty() ? -1 : juce::jlimit (0, static_cast<int> (presets.size()) - 1, selectedIdx);
    presetListBox.updateContent();
    if (selectedIndex >= 0)
        presetListBox.selectRow (selectedIndex, true, false);
    repaint();
}

void FlexPackBrowserComponent::setSelectedPresetIndex (int idx)
{
    if (presets.empty())
        return;
    selectedIndex = juce::jlimit (0, static_cast<int> (presets.size()) - 1, idx);
    presetListBox.selectRow (selectedIndex, true, false);
    repaint();
}

void FlexPackBrowserComponent::paint (juce::Graphics& g)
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

        // Deeper editorial scrim for flagship card typography.
        juce::ColourGradient scrim (juce::Colour (0x00101215), artRect.getX(), artRect.getY() + 46.0f,
                                     juce::Colour (0xFA08090B), artRect.getX(), artRect.getBottom(), false);
        g.setGradientFill (scrim);
        g.fillRect (artRect);

        g.setFont (HaloType::sans (7.6f, true, 0.20f));
        g.setColour (HaloPalette::amberGold.withAlpha (0.92f));
        g.drawText ("KALLOS  //  SCORING COLLECTION", 18, 82, 166, 12, juce::Justification::left);

        const bool hasPreset = selectedIndex >= 0 && selectedIndex < static_cast<int> (presets.size());
        const HaloPreset* active = hasPreset ? &presets[static_cast<size_t> (selectedIndex)] : nullptr;
        juce::String activeName = hasPreset ? active->name : juce::String ("INIT // RAW SAW");

        juce::String numberTag = "00";
        juce::String title = activeName;
        if (const int sep = activeName.indexOf ("//"); sep >= 0)
        {
            numberTag = activeName.substring (0, sep).trim();
            title = activeName.substring (sep + 2).trim();
        }

        g.setFont (HaloType::mono (8.6f, true, 0.04f));
        g.setColour (HaloPalette::amberGold);
        g.drawText (numberTag, 18, 96, 28, 14, juce::Justification::centredLeft);

        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRect (48.0f, 99.0f, 1.0f, 10.0f);

        g.setFont (HaloType::sans (14.2f, true, 0.01f));
        g.setColour (juce::Colours::white);
        g.drawText (title, 54, 94, getWidth() - 72, 20, juce::Justification::left, true);

        g.setFont (HaloType::mono (7.6f, true, 0.04f));
        g.setColour (HaloPalette::mutedText.withAlpha (0.92f));
        g.drawText (hasPreset ? active->pack : juce::String ("FACTORY"),
                    artRect.getRight() - 92.0f, 82.0f, 78.0f, 12.0f, juce::Justification::right);

        g.setFont (HaloType::sans (8.2f, false, 0.10f));
        g.setColour (HaloPalette::boneWhite.withAlpha (0.78f));
        g.drawText (hasPreset ? active->subtitle : juce::String ("WARM GLASS PAD / FDN CLOUD"),
                    18, 118, getWidth() - 36, 12, juce::Justification::left, true);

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

void FlexPackBrowserComponent::resized()
{
    presetListBox.setBounds (7, 168, getWidth() - 14, getHeight() - 192);
}

int FlexPackBrowserComponent::getNumRows() { return static_cast<int> (presets.size()); }

void FlexPackBrowserComponent::paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected)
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

void FlexPackBrowserComponent::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < static_cast<int> (presets.size()))
    {
        selectedIndex = row;
        if (onPresetSelected)
            onPresetSelected (row);
        repaint();
    }
}
