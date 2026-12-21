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
    prevSongButton.setBounds   (8,   519, 74, 25);
    nextSongButton.setBounds   (86,  519, 74, 25);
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
    g.setColour (HaloPalette::mutedText);
    g.drawText ("KEY", 14, 487, 30, 26, juce::Justification::left);
    g.drawText ("OCT", 498, 487, 28, 26, juce::Justification::left);

    // Setlist LCD display (window 188,577,564,25 => local 172,519,564,25)
    auto setlistWell = juce::Rectangle<float> (172.0f, 519.0f, 564.0f, 25.0f);
    HaloUi::drawOledWell (g, setlistWell, 2.5f);

    if (hasSong)
    {
        g.setFont (HaloType::mono (9.4f, true, 0.03f));
        g.setColour (HaloPalette::boneWhite);
        g.drawText (songBadgeText, setlistWell, juce::Justification::centred, true);
    }
    else
    {
        g.setFont (HaloType::mono (9.0f, false, 0.05f));
        g.setColour (HaloPalette::dimText);
        g.drawText ("SETLIST EMPTY  //  PIN A PATCH TO BEGIN", setlistWell, juce::Justification::centred);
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
