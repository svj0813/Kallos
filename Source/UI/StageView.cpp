#include "StageView.h"

StageView::StageView (HaloEngineAudioProcessor& proc, HaloSetlistManager& setlistMgr)
    : audioProcessor (proc),
      setlistManager (setlistMgr),
      morphPad (proc)
{
    addAndMakeVisible (morphPad);
    addAndMakeVisible (packBrowser);
    packBrowser.onPresetSelected = [this] (int rowIdx)
    {
        if (onPresetSelected)
            onPresetSelected (rowIdx);
    };

    prevSongButton.getProperties().set ("haloStyle", "mini");
    nextSongButton.getProperties().set ("haloStyle", "mini");
    addSongButton.getProperties().set ("haloStyle", "mini");
    removeSongButton.getProperties().set ("haloStyle", "mini");

    addAndMakeVisible (prevSongButton);
    addAndMakeVisible (nextSongButton);
    addAndMakeVisible (addSongButton);
    addAndMakeVisible (removeSongButton);
    addSongButton.setColour (juce::TextButton::textColourOffId, HaloPalette::amberGold);
    removeSongButton.setColour (juce::TextButton::textColourOffId, HaloPalette::mutedText);
    prevSongButton.setColour (juce::TextButton::textColourOffId, HaloPalette::mutedText);
    nextSongButton.setColour (juce::TextButton::textColourOffId, HaloPalette::mutedText);

    prevSongButton.onClick = [this] { if (onPrevSong) onPrevSong(); };
    nextSongButton.onClick = [this] { if (onNextSong) onNextSong(); };
    addSongButton.onClick    = [this] { if (onPinSong) onPinSong(); };
    removeSongButton.onClick = [this] { if (onDeleteSong) onDeleteSong(); };

    auto configureKnob = [this] (juce::Slider& slider, juce::Label& label, const juce::String& text,
                                 juce::Colour accent, bool isPrimaryMacro = false)
    {
        // Set colours before the textbox is created so the OLED readout picks the right illumination.
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.setColour (juce::Slider::textBoxTextColourId, HaloPalette::boneWhite);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.getProperties().set ("isPrimaryMacro", isPrimaryMacro);

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 46, 13);
        addAndMakeVisible (slider);

        label.setText (text, juce::dontSendNotification);
        label.setFont (HaloType::silkscreen (isPrimaryMacro ? 10.2f : 9.8f));
        label.setColour (juce::Label::textColourId, HaloPalette::mutedText);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);
    };

    // 8 Flagship Macro Knobs
    configureKnob (droneLevelSlider,  droneLevelLabel,  "DRONE",   HaloPalette::amberGold, true);
    configureKnob (timbreMacroSlider, timbreMacroLabel, "TIMBRE",  HaloPalette::boneWhite, true);
    configureKnob (shimmerSlider,     shimmerLabel,     "SHIMMER", HaloPalette::amberGold, true);
    configureKnob (spaceMixSlider,    spaceMixLabel,    "SPACE",   HaloPalette::boneWhite, true);

    configureKnob (spaceWarpSlider,   spaceWarpLabel,   "SIZE",    HaloPalette::boneWhite, false);
    configureKnob (spaceModSlider,    spaceModLabel,    "CHORUS",  HaloPalette::boneWhite, false);
    configureKnob (spaceDampSlider,   spaceDampLabel,   "DAMP",    HaloPalette::mutedText, false);
    configureKnob (airMacroSlider,    airMacroLabel,    "AIR",     HaloPalette::amberGold, false);

    droneLevelAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "DRONE_LEVEL",  droneLevelSlider);
    timbreMacroAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "MORPH_X",      timbreMacroSlider);
    shimmerAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SHIMMER_AMT",  shimmerSlider);
    spaceMixAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "AMBIENCE_MIX", spaceMixSlider);

    spaceWarpAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SPACE_WARP",   spaceWarpSlider);
    spaceModAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SPACE_MOD",    spaceModSlider);
    spaceDampAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SPACE_DAMP",   spaceDampSlider);
    airMacroAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "AIR_NOISE",    airMacroSlider);

    auto wireLearn = [this] (MidiLearnableSlider& slider, const char* paramID, const char* name)
    {
        slider.onRightClick = [this, &slider, paramID, name]
        {
            if (onMidiLearnRequest)
                onMidiLearnRequest (slider, juce::String (paramID), juce::String (name));
        };
    };

    wireLearn (droneLevelSlider,  "DRONE_LEVEL",  "DRONE");
    wireLearn (timbreMacroSlider, "MORPH_X",      "TIMBRE (MORPH X)");
    wireLearn (shimmerSlider,     "SHIMMER_AMT",  "SHIMMER");
    wireLearn (spaceMixSlider,    "AMBIENCE_MIX", "SPACE");
    wireLearn (spaceWarpSlider,   "SPACE_WARP",   "SIZE");
    wireLearn (spaceModSlider,    "SPACE_MOD",    "CHORUS");
    wireLearn (spaceDampSlider,   "SPACE_DAMP",   "DAMP");
    wireLearn (airMacroSlider,    "AIR_NOISE",    "AIR");

    // --------------------------------------------------------------------------
    // Ambient Arp / Chord Engine (compact footer controls)
    // --------------------------------------------------------------------------
    arpLabel.setText ("ARP / CHORD", juce::dontSendNotification);
    arpLabel.setFont (HaloType::mono (6.8f, true, 0.03f));
    arpLabel.setColour (juce::Label::textColourId, HaloPalette::mutedText);
    arpLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (arpLabel);

    auto setupBox = [this] (juce::ComboBox& box)
    {
        box.getProperties().set ("haloStyle", "arp");
        box.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (box);
    };

    arpModeBox.addItemList ({ "OFF", "CHORD", "UP", "DOWN", "U/D", "CASCADE" }, 1);
    arpRateBox.addItemList ({ "1/4", "1/8", "1/8D", "1/16" }, 1);
    arpVoicingBox.addItemList ({ "OCT", "5TH", "SUS2" }, 1);
    setupBox (arpModeBox);
    setupBox (arpRateBox);
    setupBox (arpVoicingBox);

    arpModeBox.setTooltip ("Arp/Chord mode (scale-locked to KEY)");
    arpRateBox.setTooltip ("Arp rate (host-synced; 120 BPM fallback)");
    arpVoicingBox.setTooltip ("Chord/arp voicing");
    arpStrumSlider.setTooltip ("Strum / humanize spread (ms)");

    arpStrumSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    arpStrumSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 28, 18);
    arpStrumSlider.setColour (juce::Slider::trackColourId, HaloPalette::amberGold);
    arpStrumSlider.setColour (juce::Slider::thumbColourId, HaloPalette::amberGold);
    arpStrumSlider.setColour (juce::Slider::textBoxTextColourId, HaloPalette::mutedText);
    arpStrumSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    arpStrumSlider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (arpStrumSlider);

    arpStrumLabel.setText ("STRM", juce::dontSendNotification);
    arpStrumLabel.setFont (HaloType::silkscreen (7.2f));
    arpStrumLabel.setColour (juce::Label::textColourId, HaloPalette::dimText);
    arpStrumLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (arpStrumLabel);

    arpModeAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "ARP_MODE", arpModeBox);
    arpRateAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "ARP_RATE", arpRateBox);
    arpVoicingAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "ARP_VOICING", arpVoicingBox);
    arpStrumAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "ARP_STRUM_MS", arpStrumSlider);
}

void StageView::resized()
{
    // Component is positioned by PluginEditor to y=58 in the main window.
    // Internal layout uses coordinates relative to this component.
    morphPad.setBounds    (0, 0, 620, 372);
    packBrowser.setBounds (632, 0, 296, 372);

    const int stripX = 0;
    const int stripY = 386; // macro strip top inside this component (maps to window y=444)
    const int colW   = getWidth() / 8; // 116px per macro at 928 width
    const int kW     = 84;
    const int kH     = 68;
    const int kOff   = (colW - kW) / 2;

    auto placeKnob = [] (juce::Slider& s, juce::Label& l, int x, int y, int w, int h)
    {
        l.setBounds (x, y, w, 13);
        s.setBounds (x, y + 13, w, h);
    };

    placeKnob (droneLevelSlider,  droneLevelLabel,  stripX + colW * 0 + kOff, stripY, kW, kH);
    placeKnob (timbreMacroSlider, timbreMacroLabel, stripX + colW * 1 + kOff, stripY, kW, kH);
    placeKnob (shimmerSlider,     shimmerLabel,     stripX + colW * 2 + kOff, stripY, kW, kH);
    placeKnob (spaceMixSlider,    spaceMixLabel,    stripX + colW * 3 + kOff, stripY, kW, kH);
    placeKnob (spaceWarpSlider,   spaceWarpLabel,   stripX + colW * 4 + kOff, stripY, kW, kH);
    placeKnob (spaceModSlider,    spaceModLabel,    stripX + colW * 5 + kOff, stripY, kW, kH);
    placeKnob (spaceDampSlider,   spaceDampLabel,   stripX + colW * 6 + kOff, stripY, kW, kH);
    placeKnob (airMacroSlider,    airMacroLabel,    stripX + colW * 7 + kOff, stripY, kW, kH);

    // Setlist controls live in the footer bottom row (window coords y=577..603).
    // The StageView spans the full content area, so we position them relative to it.
    // Window offset for this component is y=58, so window y=577 => local y=519.
    prevSongButton.setBounds   (8,   519, 62, 25);
    nextSongButton.setBounds   (72,  519, 62, 25);

    // Compact ARP / CHORD pill dock: lives between transport and setlist LCD,
    // clear of KEY/OCT/DRONE/SWELL above and pinned patch controls at right.
    arpLabel.setBounds         (142, 520, 52, 22);
    arpModeBox.setBounds       (196, 520, 96, 22);
    arpRateBox.setBounds       (296, 520, 44, 22);
    arpVoicingBox.setBounds    (344, 520, 60, 22);
    arpStrumLabel.setBounds    (408, 520, 22, 22);
    arpStrumSlider.setBounds   (432, 520, 50, 22);

    addSongButton.setBounds    (744, 519, 86, 25);
    removeSongButton.setBounds (836, 519, 82, 25);
}

void StageView::paint (juce::Graphics& g)
{
    const float W = static_cast<float> (getWidth());

    // Macro strip bay (window y=438 => local y=380, h=94)
    juce::Rectangle<float> macroStrip (0.0f, 380.0f, W, 94.0f);
    HaloUi::drawRecessedBay (g, macroStrip, 4.0f, false);
    HaloUi::drawHexScrew (g, macroStrip.getX() + 8.0f, macroStrip.getY() + 8.0f, 2.5f);
    HaloUi::drawHexScrew (g, macroStrip.getRight() - 8.0f, macroStrip.getY() + 8.0f, 2.5f);
    HaloUi::drawHexScrew (g, macroStrip.getX() + 8.0f, macroStrip.getBottom() - 8.0f, 2.5f);
    HaloUi::drawHexScrew (g, macroStrip.getRight() - 8.0f, macroStrip.getBottom() - 8.0f, 2.5f);

    const float colW = macroStrip.getWidth() / 8.0f;
    for (int c = 1; c < 8; ++c)
        HaloUi::drawEtchedVerticalSeam (g, macroStrip.getX() + static_cast<float> (c) * colW,
                                         macroStrip.getY() + 12.0f, macroStrip.getBottom() - 12.0f);

    // Performance & Setlist Footer bay (window y=540 => local y=482, h=70)
    juce::Rectangle<float> footerRect (0.0f, 482.0f, W, 70.0f);
    HaloUi::drawRecessedBay (g, footerRect, 4.0f, false);
    HaloUi::drawHexScrew (g, footerRect.getX() + 6.0f, footerRect.getY() + 6.0f, 2.3f);
    HaloUi::drawHexScrew (g, footerRect.getRight() - 6.0f, footerRect.getY() + 6.0f, 2.3f);
    HaloUi::drawHexScrew (g, footerRect.getX() + 6.0f, footerRect.getBottom() - 6.0f, 2.3f);
    HaloUi::drawHexScrew (g, footerRect.getRight() - 6.0f, footerRect.getBottom() - 6.0f, 2.3f);
    HaloUi::drawEtchedHorizontalSeam (g, 516.0f, footerRect.getX() + 8.0f, footerRect.getRight() - 8.0f);

    g.setFont (HaloType::silkscreen (9.0f));
    g.setColour (HaloPalette::boneWhite.withAlpha (0.82f));
    g.drawText ("KEY", 14, 487, 30, 26, juce::Justification::left);
    g.drawText ("OCT", 498, 487, 28, 26, juce::Justification::left);

    // Machined recesses under each of the 8 macro encoders.
    const int knobColW = getWidth() / 8;
    const int knobW = 84;
    const int knobOffset = (knobColW - knobW) / 2;
    for (int c = 0; c < 8; ++c)
    {
        auto well = juce::Rectangle<float> (static_cast<float> (c * knobColW + knobOffset - 5), 397.0f,
                                             static_cast<float> (knobW + 10), 74.0f);
        g.setColour (juce::Colours::black.withAlpha (0.58f));
        g.fillRoundedRectangle (well.expanded (1.0f), 5.0f);
        juce::ColourGradient wg (juce::Colour (0xff0B0D10), well.getX(), well.getY(),
                                 juce::Colour (0xff15181D), well.getX(), well.getBottom(), false);
        g.setGradientFill (wg);
        g.fillRoundedRectangle (well, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRect (well.getX() + 3.0f, well.getY() + 0.7f, well.getWidth() - 6.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawRoundedRectangle (well.reduced (0.5f), 4.0f, 1.0f);
    }

    // ARP / CHORD pill dock: brushed bezel, recessed face, amber status pip.
    {
        auto pill = juce::Rectangle<float> (138.0f, 517.0f, 348.0f, 29.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (pill.translated (0.0f, 1.5f), 7.0f);
        juce::ColourGradient pg (juce::Colour (0xff2B3038), pill.getX(), pill.getY(),
                                 juce::Colour (0xff12151A), pill.getX(), pill.getBottom(), false);
        g.setGradientFill (pg);
        g.fillRoundedRectangle (pill, 7.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRect (pill.getX() + 5.0f, pill.getY() + 0.7f, pill.getWidth() - 10.0f, 1.0f);
        g.setColour (juce::Colour (0xff080A0D));
        g.drawRoundedRectangle (pill.reduced (0.5f), 7.0f, 1.0f);
        HaloUi::drawJewel (g, pill.getCentreX(), pill.getBottom() + 0.5f, 2.0f, true);
    }

    // Setlist LCD now sits clear of the ARP dock.
    auto setlistWell = juce::Rectangle<float> (494.0f, 519.0f, 242.0f, 25.0f);
    HaloUi::drawOledWell (g, setlistWell, 2.5f);

    if (hasSong)
    {
        g.setFont (HaloType::mono (8.4f, true, 0.02f));
        g.setColour (HaloPalette::boneWhite);
        g.drawText (songBadgeText, setlistWell.reduced (4.0f, 1.0f), juce::Justification::centred, true);
    }
    else
    {
        g.setFont (HaloType::mono (7.8f, false, 0.03f));
        g.setColour (HaloPalette::dimText);
        g.drawText ("SETLIST EMPTY // PIN PATCH", setlistWell.reduced (4.0f, 1.0f),
                    juce::Justification::centred, true);
    }
}

void StageView::tick (float audioLevel, float modWheel, float expression)
{
    morphPad.tickAnimation (audioLevel, modWheel, expression);
}

void StageView::refreshPresets (const std::vector<HaloPreset>& presets, int selectedIdx)
{
    packBrowser.refreshPresets (presets, selectedIdx);
}

void StageView::setSelectedPresetIndex (int idx)
{
    packBrowser.setSelectedPresetIndex (idx);
}

void StageView::setSongInfo (const juce::String& title, int currentIndex, int totalCount,
                             int keyIndex, int octaveIndex)
{
    hasSong = totalCount > 0 && currentIndex >= 0;
    if (hasSong)
        songBadgeText = formatSongBadge (title, currentIndex, totalCount, keyIndex, octaveIndex);
    else
        songBadgeText.clear();
    repaint();
}

juce::String StageView::formatSongBadge (const juce::String& title, int currentIndex, int totalCount,
                                         int keyIndex, int octaveIndex)
{
    const std::array<juce::String, 12> noteNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const std::array<juce::String, 3> octNames   { "I", "II", "III" };
    return "SETLIST [" + juce::String (currentIndex + 1) + "/" + juce::String (totalCount) + "]   "
         + title + "   /   KEY "
         + noteNames[static_cast<size_t> (juce::jlimit (0, 11, keyIndex))] + " ("
         + octNames[static_cast<size_t> (juce::jlimit (0, 2, octaveIndex))] + ")";
}
