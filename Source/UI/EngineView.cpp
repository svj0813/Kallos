#include "EngineView.h"

EngineView::EngineView (HaloEngineAudioProcessor& proc)
    : audioProcessor (proc),
      oscAPreview (proc.wavetableBank, HaloPalette::boneWhite),
      oscBPreview (proc.wavetableBank, HaloPalette::amberGold)
{
    addAndMakeVisible (oscAPreview);
    addAndMakeVisible (oscBPreview);

    juce::StringArray wtNames   { "01 // ANALOG SAW-TRI", "02 // VOCAL CHOIR", "03 // GLASS BELL", "04 // PWM ENSEMBLE", "05 // BOWED STRINGS" };
    juce::StringArray warpModes { "WARP: OFF", "PHASE BEND", "HARD SYNC", "FM (B -> A)" };

    for (int i = 0; i < wtNames.size(); ++i)
    {
        oscATableBox.addItem (wtNames[i], i + 1);
        oscBTableBox.addItem (wtNames[i], i + 1);
    }
    for (int i = 0; i < warpModes.size(); ++i)
        oscAWarpModeBox.addItem (warpModes[i], i + 1);

    addAndMakeVisible (oscATableBox);
    addAndMakeVisible (oscAWarpModeBox);
    addAndMakeVisible (oscBTableBox);

    oscATableAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "OSC_A_TABLE",     oscATableBox);
    oscAWarpModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "OSC_A_WARP_MODE", oscAWarpModeBox);
    oscBTableAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "OSC_B_TABLE",     oscBTableBox);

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

    configureKnob (oscAPosSlider,   oscAPosLabel,   "WT POS",    HaloPalette::boneWhite);
    configureKnob (oscAWarpSlider,  oscAWarpLabel,  "WARP AMT",  HaloPalette::boneWhite);
    configureKnob (oscALevelSlider, oscALevelLabel, "OSC A LVL", HaloPalette::amberGold);

    configureKnob (oscBPosSlider,   oscBPosLabel,   "WT POS",    HaloPalette::boneWhite);
    configureKnob (oscBOctSlider,   oscBOctLabel,   "OCTAVE",    HaloPalette::boneWhite);
    configureKnob (oscBLevelSlider, oscBLevelLabel, "OSC B LVL", HaloPalette::amberGold);
    configureKnob (airNoiseSlider,  airNoiseLabel,  "AIR BREATH",HaloPalette::amberGold);

    oscAPosAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "OSC_A_POS",   oscAPosSlider);
    oscAWarpAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "OSC_A_WARP",  oscAWarpSlider);
    oscALevelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "OSC_A_LEVEL", oscALevelSlider);

    oscBPosAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "OSC_B_POS",   oscBPosSlider);
    oscBOctAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "OSC_B_OCT",   oscBOctSlider);
    oscBLevelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "OSC_B_LEVEL", oscBLevelSlider);
    airNoiseAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "AIR_NOISE",   airNoiseSlider);

    juce::StringArray fModes  { "LP 24dB LADDER", "LP 12dB OB-6", "BP FORMANT", "NOTCH PHASER" };
    juce::StringArray lShapes { "SINE", "TRIANGLE", "WANDER" };

    for (int i = 0; i < fModes.size(); ++i)
        filterModeBox.addItem (fModes[i], i + 1);
    for (int i = 0; i < lShapes.size(); ++i)
    {
        lfo1ShapeBox.addItem (lShapes[i], i + 1);
        lfo2ShapeBox.addItem (lShapes[i], i + 1);
    }

    addAndMakeVisible (filterModeBox);
    addAndMakeVisible (lfo1ShapeBox);
    addAndMakeVisible (lfo2ShapeBox);

    filterModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "FILTER_MODE", filterModeBox);
    lfo1ShapeAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "LFO1_SHAPE",  lfo1ShapeBox);
    lfo2ShapeAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (audioProcessor.apvts, "LFO2_SHAPE",  lfo2ShapeBox);

    configureKnob (filterResSlider, filterResLabel, "RESONANCE",   HaloPalette::boneWhite);
    configureKnob (filterEnvSlider, filterEnvLabel, "ENV2 -> CUT", HaloPalette::boneWhite);
    configureKnob (driveSlider,     driveLabel,     "SATURATION",  HaloPalette::amberGold);

    configureKnob (lfo1RateSlider,  lfo1RateLabel,  "LFO1 RATE",   HaloPalette::boneWhite);
    configureKnob (lfo1WtSlider,    lfo1WtLabel,    "LFO1 -> WT",  HaloPalette::amberGold);
    configureKnob (lfo2RateSlider,  lfo2RateLabel,  "LFO2 RATE",   HaloPalette::boneWhite);
    configureKnob (lfo2CutSlider,   lfo2CutLabel,   "LFO2 -> CUT", HaloPalette::amberGold);

    filterResAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SYNTH_RES",      filterResSlider);
    filterEnvAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "FILTER_ENV_AMT", filterEnvSlider);
    driveAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SYNTH_DRIVE",    driveSlider);

    lfo1RateAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "LFO1_RATE",      lfo1RateSlider);
    lfo1WtAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "LFO1_WT_AMT",    lfo1WtSlider);
    lfo2RateAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "LFO2_RATE",      lfo2RateSlider);
    lfo2CutAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "LFO2_CUT_AMT",   lfo2CutSlider);

    const std::array<juce::String, 6> voiceParamIDs { "VOICE_SUB", "VOICE_ROOT", "VOICE_FIFTH", "VOICE_OCT", "VOICE_NINTH", "VOICE_HIGH" };
    const std::array<juce::String, 6> voiceNames    { "SUB", "ROOT", "5TH", "OCT", "9TH", "HI 5" };
    const std::array<juce::Colour, 6> voiceColors   {
        HaloPalette::mutedText, HaloPalette::boneWhite, HaloPalette::boneWhite,
        HaloPalette::amberGold, HaloPalette::amberGold, HaloPalette::amberSoft
    };

    for (size_t i = 0; i < 6; ++i)
    {
        auto& fader = voiceFaders[i];
        fader.setColour (juce::Slider::thumbColourId, voiceColors[i]);
        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (fader);

        auto& lbl = voiceLabels[i];
        lbl.setText (voiceNames[i], juce::dontSendNotification);
        lbl.setFont (HaloType::silkscreen (9.5f));
        lbl.setColour (juce::Label::textColourId, HaloPalette::mutedText);
        lbl.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (lbl);

        voiceAtts[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            audioProcessor.apvts, voiceParamIDs[i], fader);
    }

    configureKnob (detuneSlider,  detuneLabel,  "UNISON",  HaloPalette::boneWhite);
    configureKnob (widthSlider,   widthLabel,   "WIDTH",   HaloPalette::boneWhite);
    configureKnob (glideSlider,   glideLabel,   "GLIDE",   HaloPalette::mutedText);
    configureKnob (attackSlider,  attackLabel,  "ATTACK",  HaloPalette::boneWhite);
    configureKnob (releaseSlider, releaseLabel, "RELEASE", HaloPalette::amberGold);

    detuneAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SYNTH_DETUNE",  detuneSlider);
    widthAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SYNTH_WIDTH",   widthSlider);
    glideAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SYNTH_GLIDE",   glideSlider);
    attackAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SYNTH_ATTACK",  attackSlider);
    releaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "SYNTH_RELEASE", releaseSlider);
}

void EngineView::resized()
{
    // This component is placed at (0, 58) in the editor. All coordinates here
    // are local, so we subtract 58 from the original absolute y positions.
    auto placeKnob = [] (juce::Slider& s, juce::Label& l, int x, int y, int w, int h)
    {
        l.setBounds (x, y, w, 13);
        s.setBounds (x, y + 13, w, h);
    };

    // Row 1 (orig y = 58..218 => local 0..160)
    oscATableBox.setBounds    (12, 28,  194, 22);
    oscAWarpModeBox.setBounds (12, 54, 194, 22);
    oscAPreview.setBounds     (12, 82, 194, 68);

    placeKnob (oscAPosSlider,   oscAPosLabel,   216, 38, 76, 82);
    placeKnob (oscAWarpSlider,  oscAWarpLabel,  294, 38, 76, 82);
    placeKnob (oscALevelSlider, oscALevelLabel, 372, 38, 76, 82);

    oscBTableBox.setBounds (482, 28,  194, 22);
    oscBPreview.setBounds  (482, 56, 194, 94);

    auto placeWideLabelKnob = [] (juce::Slider& s, juce::Label& l, int centerX, int y, int w, int h, int labelW)
    {
        l.setBounds (centerX - labelW / 2, y, labelW, 13);
        s.setBounds (centerX - w / 2, y + 13, w, h);
    };

    placeWideLabelKnob (oscBPosSlider,   oscBPosLabel,   710, 38, 58, 74, 74);
    placeWideLabelKnob (oscBOctSlider,   oscBOctLabel,   770, 38, 58, 74, 74);
    placeWideLabelKnob (oscBLevelSlider, oscBLevelLabel, 830, 38, 58, 74, 74);
    placeWideLabelKnob (airNoiseSlider,  airNoiseLabel,  890, 38, 58, 74, 74);

    // Row 2 (orig y = 228..354 => local 170..296)
    filterModeBox.setBounds (12, 202, 160, 24);
    placeKnob (filterResSlider, filterResLabel, 184, 198, 86, 78);
    placeKnob (filterEnvSlider, filterEnvLabel, 274, 198, 86, 78);
    placeKnob (driveSlider,     driveLabel,     364, 198, 86, 78);

    lfo1ShapeBox.setBounds (482, 202, 78, 24);
    placeWideLabelKnob (lfo1RateSlider, lfo1RateLabel, 594, 198, 58, 72, 74);
    placeWideLabelKnob (lfo1WtSlider,   lfo1WtLabel,   662, 198, 58, 72, 74);

    lfo2ShapeBox.setBounds (700, 202, 78, 24);
    placeWideLabelKnob (lfo2RateSlider, lfo2RateLabel, 812, 198, 58, 72, 74);
    placeWideLabelKnob (lfo2CutSlider,  lfo2CutLabel,  880, 198, 58, 72, 74);

    // Row 3 (orig y = 364..502 => local 306..444)
    for (size_t i = 0; i < 6; ++i)
    {
        int fx = 10 + static_cast<int> (i) * 47;
        voiceLabels[i].setBounds (fx, 334, 42, 12);
        voiceFaders[i].setBounds (fx + 7, 348, 28, 86);
    }

    int gStartX = 318;
    int gW = 73;
    placeKnob (detuneSlider,  detuneLabel,  gStartX + gW * 0, 338, gW, 74);
    placeKnob (widthSlider,   widthLabel,   gStartX + gW * 1, 338, gW, 74);
    placeKnob (glideSlider,   glideLabel,   gStartX + gW * 2, 338, gW, 74);
    placeKnob (attackSlider,  attackLabel,  gStartX + gW * 3, 338, gW, 74);
    placeKnob (releaseSlider, releaseLabel, gStartX + gW * 4, 338, gW, 74);
}

void EngineView::paint (juce::Graphics& g)
{
    const float W = static_cast<float> (getWidth());
    const float yOff = 58.0f; // original absolute coords; we draw in local space by subtracting

    auto drawEngineCard = [&g, yOff] (float x, float y, float w, float h,
                                      const juce::String& title, juce::Colour titleCol)
    {
        // y is in original absolute coords; convert to local
        const float ly = y - yOff;
        juce::Rectangle<float> card (x, ly, w, h);
        HaloUi::drawRecessedBay (g, card, 4.0f, false);

        const float inset = 8.0f;
        HaloUi::drawHexScrew (g, card.getX() + inset, card.getY() + inset, 2.4f);
        HaloUi::drawHexScrew (g, card.getRight() - inset, card.getY() + inset, 2.4f);
        HaloUi::drawHexScrew (g, card.getX() + inset, card.getBottom() - inset, 2.4f);
        HaloUi::drawHexScrew (g, card.getRight() - inset, card.getBottom() - inset, 2.4f);

        g.setFont (HaloType::silkscreen (9.6f));
        g.setColour (titleCol);
        g.drawText (title, static_cast<int> (x) + 14, static_cast<int> (ly) + 7,
                    static_cast<int> (w) - 28, 14, juce::Justification::left);

        // Small amber accent tick under title
        g.setColour (HaloPalette::amberGold.withAlpha (0.75f));
        g.fillRect (x + 14.0f, ly + 22.0f, 18.0f, 1.4f);

        HaloUi::drawEtchedHorizontalSeam (g, ly + 24.0f, x + 10.0f, x + w - 10.0f);
    };

    // Row 1 (y = 58..218)
    drawEngineCard (0.0f,   58.0f, 458.0f, 160.0f, "OSC A  //  WAVETABLE & WARP", HaloPalette::boneWhite);
    drawEngineCard (470.0f, 58.0f, 458.0f, 160.0f, "OSC B  //  SHIMMER LAYER & AIR", HaloPalette::amberGold);

    // Row 2 (y = 228..354)
    drawEngineCard (0.0f,   228.0f, 458.0f, 126.0f, "FILTER  //  ZDF ANALOG & DRIVE", HaloPalette::boneWhite);
    drawEngineCard (470.0f, 228.0f, 458.0f, 126.0f, "MODULATION  //  LFO 1 (WT) & LFO 2 (CUT)", HaloPalette::amberGold);

    // Row 3 (y = 364..502)
    drawEngineCard (0.0f,   364.0f, 300.0f, 138.0f, "VOICING  //  HARMONIC MIXER", HaloPalette::boneWhite);
    drawEngineCard (310.0f, 364.0f, 380.0f, 138.0f, "UNISON, GLIDE & ENVELOPE", HaloPalette::amberGold);
    drawEngineCard (700.0f, 364.0f, 228.0f, 138.0f, "OUTPUT SCOPE", HaloPalette::boneWhite);

    // Recessed OLED output scope (orig 728,388,204,102 => local 712,330,204,102)
    auto scopeWell = juce::Rectangle<float> (712.0f, 330.0f, 204.0f, 102.0f);
    HaloUi::drawOledWell (g, scopeWell, 3.0f);

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (scopeWell, 3.0f);
        g.reduceClipRegion (clip);

        // Scope grid
        g.setColour (HaloPalette::boneWhite.withAlpha (0.10f));
        for (int i = 1; i < 8; ++i)
            g.fillRect (scopeWell.getX() + scopeWell.getWidth() * static_cast<float> (i) / 8.0f,
                        scopeWell.getY(), 0.7f, scopeWell.getHeight());
        for (int i = 1; i < 4; ++i)
            g.fillRect (scopeWell.getX(), scopeWell.getY() + scopeWell.getHeight() * static_cast<float> (i) / 4.0f,
                        scopeWell.getWidth(), 0.7f);
        g.setColour (HaloPalette::boneWhite.withAlpha (0.14f));
        g.fillRect (scopeWell.getX(), scopeWell.getCentreY(), scopeWell.getWidth(), 0.8f);

        juce::Path scopePath;
        const float midY = scopeWell.getCentreY();
        const float ampY = scopeWell.getHeight() * 0.34f;
        const float startX = scopeWell.getX() + 6.0f;
        const float stepX = (scopeWell.getWidth() - 12.0f) / static_cast<float> (HaloEngineAudioProcessor::scopeSize - 1);

        for (int i = 0; i < HaloEngineAudioProcessor::scopeSize; ++i)
        {
            float sample = audioProcessor.scopeSamples[static_cast<size_t> (i)].load (std::memory_order_relaxed);
            float px = startX + static_cast<float> (i) * stepX;
            float py = midY - sample * ampY;
            if (i == 0) scopePath.startNewSubPath (px, py);
            else scopePath.lineTo (px, py);
        }

        g.setColour (HaloPalette::amberGold.withAlpha (0.16f));
        g.strokePath (scopePath, juce::PathStrokeType (3.2f));
        g.setColour (HaloPalette::boneWhite);
        g.strokePath (scopePath, juce::PathStrokeType (1.35f));
    }

    // Compact Key/Octave/Drone bar above keyboard (orig y=508..538 => local 450..480)
    juce::Rectangle<float> keyBar (0.0f, 450.0f, W, 30.0f);
    HaloUi::drawRecessedBay (g, keyBar, 3.0f, false);
    HaloUi::drawHexScrew (g, keyBar.getX() + 7.0f, keyBar.getY() + 6.0f, 2.0f);
    HaloUi::drawHexScrew (g, keyBar.getRight() - 7.0f, keyBar.getY() + 6.0f, 2.0f);
    HaloUi::drawHexScrew (g, keyBar.getX() + 7.0f, keyBar.getBottom() - 6.0f, 2.0f);
    HaloUi::drawHexScrew (g, keyBar.getRight() - 7.0f, keyBar.getBottom() - 6.0f, 2.0f);

    g.setFont (HaloType::silkscreen (9.0f));
    g.setColour (HaloPalette::mutedText);
    g.drawText ("KEY", 14, 452, 30, 26, juce::Justification::left);
    g.drawText ("OCT", 498, 452, 28, 26, juce::Justification::left);
}

void EngineView::tickPreviews()
{
    int oscATab = static_cast<int> (*audioProcessor.apvts.getRawParameterValue ("OSC_A_TABLE"));
    int oscAWm  = static_cast<int> (*audioProcessor.apvts.getRawParameterValue ("OSC_A_WARP_MODE"));
    float oscAW = *audioProcessor.apvts.getRawParameterValue ("OSC_A_WARP");
    float livePosA = audioProcessor.liveOscAPos.load (std::memory_order_relaxed);
    oscAPreview.updateState (oscATab, livePosA, oscAW, oscAWm);

    int oscBTab = static_cast<int> (*audioProcessor.apvts.getRawParameterValue ("OSC_B_TABLE"));
    float livePosB = audioProcessor.liveOscBPos.load (std::memory_order_relaxed);
    oscBPreview.updateState (oscBTab, livePosB, 0.0f, 0);
}
