#include "PluginEditor.h"

#if JUCE_MODULE_AVAILABLE_juce_audio_plugin_client
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

PluginEditor::PluginEditor (HaloEngineAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      morphPad (p),
      oscAPreview (p.wavetableBank, HaloPalette::boneWhite),
      oscBPreview (p.wavetableBank, HaloPalette::amberGold),
      midiKeyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&customLookAndFeel);
    setSize (960, 620);

    // ==========================================================================
    // HEADER NAVIGATION & PRESET BROWSER
    // ==========================================================================
    stageTabButton.getProperties().set ("haloStyle", "tab");
    synthTabButton.getProperties().set ("haloStyle", "tab");

    for (auto* btn : { &stageTabButton, &synthTabButton })
    {
        btn->setClickingTogglesState (false);
        addAndMakeVisible (btn);
    }
    stageTabButton.onClick = [this] { setActiveTab (0); };
    synthTabButton.onClick = [this] { setActiveTab (1); };

    prevPresetButton.getProperties().set ("haloStyle", "step");
    nextPresetButton.getProperties().set ("haloStyle", "step");
    initPresetButton.getProperties().set ("haloStyle", "mini");
    savePresetButton.getProperties().set ("haloStyle", "mini");

    addAndMakeVisible (prevPresetButton);
    addAndMakeVisible (nextPresetButton);
    addAndMakeVisible (presetSelector);
    addAndMakeVisible (initPresetButton);
    addAndMakeVisible (savePresetButton);

    initPresetButton.setColour (juce::TextButton::textColourOffId, HaloPalette::mutedText);
    savePresetButton.setColour (juce::TextButton::textColourOffId, HaloPalette::amberGold);

    audioMidiButton.getProperties().set ("haloStyle", "mini");
    audioMidiButton.setColour (juce::TextButton::textColourOffId, HaloPalette::amberGold);
    audioMidiButton.setTooltip ("Audio & MIDI Settings");
    audioMidiButton.onClick = [this]
    {
       #if JUCE_MODULE_AVAILABLE_juce_audio_plugin_client
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            holder->showAudioSettingsDialog();
       #endif
        juce::ignoreUnused (this);
    };
    if (juce::JUCEApplicationBase::isStandaloneApp())
        addAndMakeVisible (audioMidiButton);
    else
        audioMidiButton.setVisible (false);

    refreshPresetList (0);
    presetSelector.onChange = [this]
    {
        int sel = presetSelector.getSelectedId() - 1;
        if (sel >= 0)
            loadPresetIndex (sel);
    };

    prevPresetButton.onClick = [this] { loadPresetIndex (currentPresetIdx - 1); };
    nextPresetButton.onClick = [this] { loadPresetIndex (currentPresetIdx + 1); };
    initPresetButton.onClick = [this]
    {
        HaloPresetBank::loadInitSawPatch (audioProcessor.apvts);
        audioProcessor.triggerPresetTransition();
        presetSelector.setText ("INIT // RAW SAW", juce::dontSendNotification);
        packBrowser.setSelectedPresetIndex (-1);
        morphPad.repaint();
    };
    savePresetButton.onClick = [this] { triggerSavePresetDialog(); };

    masterVolSlider.setColour (juce::Slider::rotarySliderFillColourId, HaloPalette::amberGold);
    masterVolSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    masterVolSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (masterVolSlider);

    masterVolLabel.setText ("MASTER", juce::dontSendNotification);
    masterVolLabel.setFont (HaloType::silkscreen (9.5f));
    masterVolLabel.setColour (juce::Label::textColourId, HaloPalette::mutedText);
    masterVolLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (masterVolLabel);

    masterVolAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "MASTER_VOL", masterVolSlider);
    masterVolSlider.onRightClick = [this] { showMidiLearnMenuForParam (&masterVolSlider, "MASTER_VOL", "MASTER"); };

    // ==========================================================================
    // GLOBAL ROOT KEY + OCTAVE + DRONE / SWELL PERFORMANCE BAR
    // ==========================================================================
    const std::array<juce::String, 12> noteNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    for (int i = 0; i < 12; ++i)
    {
        auto& btn = globalKeyButtons[static_cast<size_t> (i)];
        btn.getProperties().set ("haloStyle", "key");
        btn.setButtonText (noteNames[static_cast<size_t> (i)]);
        btn.onClick = [this, i]
        {
            if (auto* param = audioProcessor.apvts.getParameter ("DRONE_KEY"))
                param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float> (i)));
        };
        addAndMakeVisible (btn);
    }

    const std::array<juce::String, 3> octLabels { "I", "II", "III" };
    const std::array<juce::String, 3> octTooltips { "LOW OCTAVE", "MID OCTAVE", "HIGH OCTAVE" };
    for (int o = 0; o < 3; ++o)
    {
        auto& obtn = octaveButtons[static_cast<size_t> (o)];
        obtn.getProperties().set ("haloStyle", "octave");
        obtn.setButtonText (octLabels[static_cast<size_t> (o)]);
        obtn.setTooltip (octTooltips[static_cast<size_t> (o)]);
        obtn.onClick = [this, o]
        {
            if (auto* param = audioProcessor.apvts.getParameter ("DRONE_OCTAVE"))
                param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float> (o)));
        };
        addAndMakeVisible (obtn);
    }

    dronePowerButton.getProperties().set ("haloStyle", "stomp");
    dronePowerButton.setButtonText ("DRONE");
    dronePowerButton.setClickingTogglesState (true);
    addAndMakeVisible (dronePowerButton);
    dronePowerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "DRONE_ON", dronePowerButton);

    prayerMacroButton.getProperties().set ("haloStyle", "stomp");
    prayerMacroButton.setButtonText ("SWELL");
    prayerMacroButton.setClickingTogglesState (true);
    addAndMakeVisible (prayerMacroButton);
    prayerMacroAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (audioProcessor.apvts, "PRAYER_MACRO", prayerMacroButton);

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

    // ==========================================================================
    // TAB 0: 3-ZONE STAGE VIEW CONTROLS
    // ==========================================================================
    addAndMakeVisible (morphPad);
    addAndMakeVisible (packBrowser);
    packBrowser.onPresetSelected = [this] (int rowIdx) { loadPresetIndex (rowIdx); };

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

    prevSongButton.onClick = [this]
    {
        int pIdx = setlistManager.triggerSlot (setlistManager.getCurrentSlotIndex() - 1, audioProcessor.apvts);
        audioProcessor.triggerPresetTransition();
        currentPresetIdx = pIdx;
        presetSelector.setSelectedId (pIdx + 1, juce::dontSendNotification);
        packBrowser.setSelectedPresetIndex (pIdx);
        repaint();
    };
    nextSongButton.onClick = [this]
    {
        int pIdx = setlistManager.triggerSlot (setlistManager.getCurrentSlotIndex() + 1, audioProcessor.apvts);
        audioProcessor.triggerPresetTransition();
        currentPresetIdx = pIdx;
        presetSelector.setSelectedId (pIdx + 1, juce::dontSendNotification);
        packBrowser.setSelectedPresetIndex (pIdx);
        repaint();
    };
    addSongButton.onClick    = [this] { triggerAddSetlistSlotDialog(); };
    removeSongButton.onClick = [this] { setlistManager.removeCurrentSlot(); repaint(); };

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

    droneLevelSlider.onRightClick  = [this] { showMidiLearnMenuForParam (&droneLevelSlider,  "DRONE_LEVEL",  "DRONE"); };
    timbreMacroSlider.onRightClick = [this] { showMidiLearnMenuForParam (&timbreMacroSlider, "MORPH_X",      "TIMBRE (MORPH X)"); };
    shimmerSlider.onRightClick     = [this] { showMidiLearnMenuForParam (&shimmerSlider,     "SHIMMER_AMT",  "SHIMMER"); };
    spaceMixSlider.onRightClick    = [this] { showMidiLearnMenuForParam (&spaceMixSlider,    "AMBIENCE_MIX", "SPACE"); };
    spaceWarpSlider.onRightClick   = [this] { showMidiLearnMenuForParam (&spaceWarpSlider,   "SPACE_WARP",   "SIZE"); };
    spaceModSlider.onRightClick    = [this] { showMidiLearnMenuForParam (&spaceModSlider,    "SPACE_MOD",    "CHORUS"); };
    spaceDampSlider.onRightClick   = [this] { showMidiLearnMenuForParam (&spaceDampSlider,   "SPACE_DAMP",   "DAMP"); };
    airMacroSlider.onRightClick    = [this] { showMidiLearnMenuForParam (&airMacroSlider,    "AIR_NOISE",    "AIR"); };

    // ==========================================================================
    // TAB 1: SYNTH ENGINE CONTROLS
    // ==========================================================================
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

    midiKeyboard.setKeyWidth (22.0f);
    midiKeyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffC9D2DE));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, HaloPalette::obsidian);
    midiKeyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, HaloPalette::amberGold.withAlpha (0.85f));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, HaloPalette::amberGold.withAlpha (0.28f));
    addAndMakeVisible (midiKeyboard);

    loadPresetIndex (0);
    setActiveTab (0);
    startTimerHz (60);
}

PluginEditor::~PluginEditor()
{
    setLookAndFeel (nullptr);
}

void PluginEditor::refreshPresetList (int selectIndex)
{
    presetSelector.clear (juce::dontSendNotification);
    const auto all = HaloPresetBank::getAllPresets();
    for (int i = 0; i < static_cast<int> (all.size()); ++i)
        presetSelector.addItem (all[static_cast<size_t> (i)].name, i + 1);
    if (! all.empty())
    {
        currentPresetIdx = juce::jlimit (0, static_cast<int> (all.size()) - 1, selectIndex);
        presetSelector.setSelectedId (currentPresetIdx + 1, juce::dontSendNotification);
    }
    packBrowser.refreshPresets (all, currentPresetIdx);
}

void PluginEditor::loadPresetIndex (int newIndex)
{
    const auto all = HaloPresetBank::getAllPresets();
    int count = static_cast<int> (all.size());
    if (count == 0) return;

    currentPresetIdx = ((newIndex % count) + count) % count;
    presetSelector.setSelectedId (currentPresetIdx + 1, juce::dontSendNotification);
    packBrowser.setSelectedPresetIndex (currentPresetIdx);
    HaloPresetBank::applyPreset (audioProcessor.apvts, currentPresetIdx);
    audioProcessor.triggerPresetTransition();
    morphPad.repaint();
}

void PluginEditor::triggerSavePresetDialog()
{
    auto* aw = new juce::AlertWindow ("SAVE USER PRESET", "Enter a name to save this patch to your User Bank:", juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor ("presetName", "My Halo Patch", "Preset Name:");
    aw->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int result)
    {
        std::unique_ptr<juce::AlertWindow> cleaner (aw);
        if (result == 1 && HaloPresetBank::saveUserPreset (aw->getTextEditorContents ("presetName"), audioProcessor.apvts))
            refreshPresetList (static_cast<int> (HaloPresetBank::getAllPresets().size()) - 1);
    }), false);
}

void PluginEditor::triggerAddSetlistSlotDialog()
{
    auto* aw = new juce::AlertWindow ("PIN SONG TO LIVE SETLIST", "Pins current Preset, Root Key & Octave to your live setlist:", juce::MessageBoxIconType::NoIcon);
    int nextNum = static_cast<int> (setlistManager.getSlots().size()) + 1;
    aw->addTextEditor ("songTitle", "0" + juce::String (nextNum) + " // NEW SONG", "Song Title:");
    aw->addButton ("PIN TO SET", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int result)
    {
        std::unique_ptr<juce::AlertWindow> cleaner (aw);
        if (result == 1)
        {
            int keyIdx = static_cast<int> (*audioProcessor.apvts.getRawParameterValue ("DRONE_KEY"));
            int octIdx = static_cast<int> (*audioProcessor.apvts.getRawParameterValue ("DRONE_OCTAVE"));
            setlistManager.addSlot (aw->getTextEditorContents ("songTitle"), currentPresetIdx, keyIdx, octIdx);
            repaint();
        }
    }), false);
}

void PluginEditor::showMidiLearnMenuForParam (juce::Component* target,
                                              const juce::String& paramID,
                                              const juce::String& displayName)
{
    int  boundCC  = audioProcessor.getMidiCCForParam (paramID);
    bool learning = audioProcessor.isLearningParam (paramID);

    juce::String header = displayName;
    if (learning)
        header += "  (Waiting for MIDI CC...)";
    else if (boundCC >= 0)
        header += "  (Bound: CC " + juce::String (boundCC) + ")";

    juce::PopupMenu menu;
    menu.addSectionHeader (header);
    menu.addItem (1, learning ? "Cancel MIDI Learn" : "MIDI Learn");
    menu.addItem (2, "Clear MIDI CC", boundCC >= 0);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                        [this, paramID, learning] (int result)
    {
        if (result == 1)
        {
            if (learning)
                audioProcessor.cancelMidiLearn();
            else
                audioProcessor.startMidiLearn (paramID);
        }
        else if (result == 2)
        {
            audioProcessor.clearMidiCC (paramID);
        }
    });
}

void PluginEditor::setActiveTab (int tabIndex)
{
    currentTab = tabIndex;

    stageTabButton.getProperties().set ("active", currentTab == 0);
    synthTabButton.getProperties().set ("active", currentTab == 1);
    stageTabButton.repaint();
    synthTabButton.repaint();

    bool isStage = (currentTab == 0);
    morphPad.setVisible (isStage);
    packBrowser.setVisible (isStage);
    prevSongButton.setVisible (isStage);
    nextSongButton.setVisible (isStage);
    addSongButton.setVisible (isStage);
    removeSongButton.setVisible (isStage);

    for (auto* c : std::initializer_list<juce::Component*> {
        &droneLevelSlider, &timbreMacroSlider, &shimmerSlider, &spaceMixSlider,
        &spaceWarpSlider,  &spaceModSlider,    &spaceDampSlider, &airMacroSlider,
        &droneLevelLabel,  &timbreMacroLabel,  &shimmerLabel,  &spaceMixLabel,
        &spaceWarpLabel,   &spaceModLabel,     &spaceDampLabel, &airMacroLabel })
    {
        c->setVisible (isStage);
    }

    bool isSynth = (currentTab == 1);
    for (auto* c : std::initializer_list<juce::Component*> {
        &oscAPreview, &oscBPreview,
        &oscATableBox, &oscAWarpModeBox, &oscAPosSlider, &oscAWarpSlider, &oscALevelSlider,
        &oscAPosLabel, &oscAWarpLabel, &oscALevelLabel,
        &oscBTableBox, &oscBPosSlider, &oscBOctSlider, &oscBLevelSlider, &airNoiseSlider,
        &oscBPosLabel, &oscBOctLabel, &oscBLevelLabel, &airNoiseLabel,
        &filterModeBox, &lfo1ShapeBox, &lfo2ShapeBox,
        &filterResSlider, &filterEnvSlider, &driveSlider,
        &lfo1RateSlider, &lfo1WtSlider, &lfo2RateSlider, &lfo2CutSlider,
        &filterResLabel, &filterEnvLabel, &driveLabel,
        &lfo1RateLabel, &lfo1WtLabel, &lfo2RateLabel, &lfo2CutLabel,
        &detuneSlider, &widthSlider, &glideSlider, &attackSlider, &releaseSlider,
        &detuneLabel, &widthLabel, &glideLabel, &attackLabel, &releaseLabel,
        &midiKeyboard })
    {
        c->setVisible (isSynth);
    }

    for (size_t i = 0; i < 6; ++i)
    {
        voiceFaders[i].setVisible (isSynth);
        voiceLabels[i].setVisible (isSynth);
    }

    resized();
    repaint();
}

void PluginEditor::timerCallback()
{
    int activeKey = static_cast<int> (*audioProcessor.apvts.getRawParameterValue ("DRONE_KEY"));
    int activeOct = static_cast<int> (*audioProcessor.apvts.getRawParameterValue ("DRONE_OCTAVE"));

    auto setActiveFlag = [] (juce::Component& c, bool active)
    {
        if (static_cast<bool> (c.getProperties().getWithDefault ("active", false)) != active)
        {
            c.getProperties().set ("active", active);
            c.repaint();
        }
    };

    for (int i = 0; i < 12; ++i)
        setActiveFlag (globalKeyButtons[static_cast<size_t> (i)], i == activeKey);

    for (int o = 0; o < 3; ++o)
        setActiveFlag (octaveButtons[static_cast<size_t> (o)], o == activeOct);

    auto syncLearnState = [this] (MidiLearnableSlider& slider, const char* paramID)
    {
        slider.setMidiLearnState (audioProcessor.getMidiCCForParam (paramID),
                                  audioProcessor.isLearningParam (paramID));
    };

    syncLearnState (masterVolSlider,   "MASTER_VOL");
    syncLearnState (droneLevelSlider,  "DRONE_LEVEL");
    syncLearnState (timbreMacroSlider, "MORPH_X");
    syncLearnState (shimmerSlider,     "SHIMMER_AMT");
    syncLearnState (spaceMixSlider,    "AMBIENCE_MIX");
    syncLearnState (spaceWarpSlider,   "SPACE_WARP");
    syncLearnState (spaceModSlider,    "SPACE_MOD");
    syncLearnState (spaceDampSlider,   "SPACE_DAMP");
    syncLearnState (airMacroSlider,    "AIR_NOISE");

    if (currentTab == 0)
    {
        float rms = 0.5f * (audioProcessor.outLevelL.load (std::memory_order_relaxed)
                          + audioProcessor.outLevelR.load (std::memory_order_relaxed));
        float modW = audioProcessor.liveModWheel.load (std::memory_order_relaxed);
        float expr = audioProcessor.liveExpression.load (std::memory_order_relaxed);
        morphPad.tickAnimation (rms, modW, expr);
    }
    else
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

    repaint();
}

void PluginEditor::rebuildChassisCache()
{
    const int w = getWidth();
    const int h = getHeight();
    if (w <= 0 || h <= 0)
        return;
    if (chassisImage.isValid() && chassisImage.getWidth() == w && chassisImage.getHeight() == h)
        return;

    chassisImage = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (chassisImage);

    // Gunmetal / obsidian base gradient with top-left light falloff
    juce::ColourGradient base (juce::Colour (0xff1B1D22), 0.0f, 0.0f,
                                juce::Colour (0xff101113), static_cast<float> (w) * 0.75f, static_cast<float> (h), false);
    g.setGradientFill (base);
    g.fillAll();

    juce::ColourGradient topLight (juce::Colours::white.withAlpha (0.055f), 0.0f, 0.0f,
                                    juce::Colours::white.withAlpha (0.0f), static_cast<float> (w) * 0.52f,
                                    static_cast<float> (h) * 0.62f, true);
    g.setGradientFill (topLight);
    g.fillAll();

    // Deterministic brushed anodized horizontal micro-streaks
    uint32_t seed = 0x9E3779B9u;
    auto nextRand = [&seed]() -> uint32_t
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    };

    const int streakCount = (w * h) / 34;
    for (int i = 0; i < streakCount; ++i)
    {
        const uint32_t a = nextRand();
        const uint32_t b = nextRand();
        const int y = static_cast<int> (a % static_cast<uint32_t> (h));
        const int x = static_cast<int> (b % static_cast<uint32_t> (w));
        const int len = 14 + static_cast<int> ((a >> 9) % 190u);
        const float alpha = 0.006f + static_cast<float> ((b >> 12) & 0xFFu) * 0.000045f;
        const bool light = ((a >> 20) & 1u) != 0u;
        g.setColour ((light ? HaloPalette::boneWhite : juce::Colours::black).withAlpha (alpha));
        g.fillRect (x, y, juce::jmin (len, w - x), 1);
    }

    // Micro-grain speckle
    const int grainCount = (w * h) / 22;
    for (int i = 0; i < grainCount; ++i)
    {
        const uint32_t a = nextRand();
        const uint32_t b = nextRand();
        const int x = static_cast<int> (a % static_cast<uint32_t> (w));
        const int y = static_cast<int> (b % static_cast<uint32_t> (h));
        const float alpha = 0.012f + static_cast<float> ((a >> 16) & 0x3Fu) * 0.0007f;
        const bool light = ((b >> 21) & 1u) != 0u;
        g.setColour ((light ? HaloPalette::boneWhite : juce::Colours::black).withAlpha (alpha));
        g.fillRect (x, y, 1, 1);
    }

    // Soft corner vignette
    {
        juce::ColourGradient vignette (juce::Colours::transparentBlack,
                                        static_cast<float> (w) * 0.45f, static_cast<float> (h) * 0.45f,
                                        juce::Colours::black.withAlpha (0.32f),
                                        static_cast<float> (w), static_cast<float> (h), true);
        g.setGradientFill (vignette);
        g.fillAll();
    }
}

void PluginEditor::paint (juce::Graphics& g)
{
    auto fullBounds = getLocalBounds().toFloat();
    const float W = static_cast<float> (getWidth());

    // Cached procedural brushed anodized chassis
    if (chassisImage.isValid())
        g.drawImageAt (chassisImage, 0, 0);
    else
        g.fillAll (HaloPalette::obsidian);

    // ==========================================================================
    // TOP HEADER BAR (y = 0..48)
    // ==========================================================================
    {
        juce::ColourGradient headerGrad (juce::Colour (0xff1D2025), 0.0f, 0.0f,
                                          juce::Colour (0xff111317), 0.0f, 48.0f, false);
        g.setGradientFill (headerGrad);
        g.fillRect (0.0f, 0.0f, W, 48.0f);

        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.fillRect (0.0f, 0.0f, W, 1.0f);
        HaloUi::drawEtchedHorizontalSeam (g, 47.0f, 0.0f, W);

        g.setFont (HaloType::sans (17.5f, true, 0.26f));
        g.setColour (HaloPalette::boneWhite);
        g.drawText ("HALO", 18, 5, 140, 22, juce::Justification::left);

        g.setFont (HaloType::sans (7.6f, true, 0.18f));
        g.setColour (HaloPalette::amberGold);
        g.drawText ("AMBIENT SCORING ENGINE", 19, 27, 190, 12, juce::Justification::left);
    }

    // Brushed-metal rack LCD bezel around preset selector bar
    {
        auto rack = juce::Rectangle<float> (354.0f, 5.0f, 264.0f, 38.0f);
        g.setColour (juce::Colours::black.withAlpha (0.42f));
        g.fillRoundedRectangle (rack.translated (2.0f, 3.6f), 4.5f);

        juce::ColourGradient rackGrad (juce::Colour (0xff2A2E36), rack.getX(), rack.getY(),
                                        juce::Colour (0xff17191D), rack.getX(), rack.getBottom(), false);
        g.setGradientFill (rackGrad);
        g.fillRoundedRectangle (rack, 4.0f);

        g.setColour (juce::Colours::white.withAlpha (0.17f));
        g.fillRect (rack.getX() + 4.0f, rack.getY() + 0.7f, rack.getWidth() - 8.0f, 1.0f);
        g.setColour (juce::Colour (0xff090A0C));
        g.drawRoundedRectangle (rack.reduced (0.5f), 4.0f, 1.0f);

        HaloUi::drawHexScrew (g, rack.getX() + 4.4f, rack.getCentreY(), 2.1f);
        HaloUi::drawHexScrew (g, rack.getRight() - 4.4f, rack.getCentreY(), 2.1f);
    }

    // Output level meter in a recessed OLED window
    {
        float lvlL = juce::jlimit (0.0f, 1.0f, audioProcessor.outLevelL.load (std::memory_order_relaxed) * 2.4f);
        float lvlR = juce::jlimit (0.0f, 1.0f, audioProcessor.outLevelR.load (std::memory_order_relaxed) * 2.4f);

        auto meterWell = juce::Rectangle<float> (W - 108.0f, 11.0f, 100.0f, 26.0f);
        HaloUi::drawOledWell (g, meterWell, 2.5f);

        const float meterX = W - 94.0f;
        const float meterW = 76.0f;

        g.setFont (HaloType::mono (6.6f, true));
        g.setColour (HaloPalette::dimText);
        g.drawText ("L", static_cast<int> (W - 104.0f), 14, 8, 10, juce::Justification::centred);
        g.drawText ("R", static_cast<int> (W - 104.0f), 23, 8, 10, juce::Justification::centred);

        g.setColour (juce::Colour (0xff030405));
        g.fillRoundedRectangle (meterX, 17.0f, meterW, 4.0f, 1.0f);
        g.fillRoundedRectangle (meterX, 26.0f, meterW, 4.0f, 1.0f);

        g.setColour (HaloPalette::boneWhite);
        g.fillRoundedRectangle (meterX, 17.0f, meterW * lvlL, 4.0f, 1.0f);
        g.setColour (HaloPalette::amberGold);
        g.fillRoundedRectangle (meterX, 26.0f, meterW * lvlR, 4.0f, 1.0f);

        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRect (meterX + 1.0f, 17.6f, juce::jmax (0.0f, meterW * lvlL - 2.0f), 0.8f);
        g.fillRect (meterX + 1.0f, 26.6f, juce::jmax (0.0f, meterW * lvlR - 2.0f), 0.8f);
    }

    if (currentTab == 0)
    {
        // ======================================================================
        // TAB 0: STAGE VIEW (MORPH FIELD + PACK BROWSER + MACRO BAY + FOOTER BAY)
        // ======================================================================
        juce::Rectangle<float> macroStrip (16.0f, 438.0f, W - 32.0f, 94.0f);
        HaloUi::drawRecessedBay (g, macroStrip, 4.0f, false);
        HaloUi::drawHexScrew (g, macroStrip.getX() + 8.0f, macroStrip.getY() + 8.0f, 2.5f);
        HaloUi::drawHexScrew (g, macroStrip.getRight() - 8.0f, macroStrip.getY() + 8.0f, 2.5f);
        HaloUi::drawHexScrew (g, macroStrip.getX() + 8.0f, macroStrip.getBottom() - 8.0f, 2.5f);
        HaloUi::drawHexScrew (g, macroStrip.getRight() - 8.0f, macroStrip.getBottom() - 8.0f, 2.5f);

        const float colW = macroStrip.getWidth() / 8.0f;
        for (int c = 1; c < 8; ++c)
            HaloUi::drawEtchedVerticalSeam (g, macroStrip.getX() + static_cast<float> (c) * colW,
                                             macroStrip.getY() + 12.0f, macroStrip.getBottom() - 12.0f);

        // Performance & Setlist Footer bay (y = 540..610)
        juce::Rectangle<float> footerRect (16.0f, 540.0f, W - 32.0f, 70.0f);
        HaloUi::drawRecessedBay (g, footerRect, 4.0f, false);
        HaloUi::drawHexScrew (g, footerRect.getX() + 6.0f, footerRect.getY() + 6.0f, 2.3f);
        HaloUi::drawHexScrew (g, footerRect.getRight() - 6.0f, footerRect.getY() + 6.0f, 2.3f);
        HaloUi::drawHexScrew (g, footerRect.getX() + 6.0f, footerRect.getBottom() - 6.0f, 2.3f);
        HaloUi::drawHexScrew (g, footerRect.getRight() - 6.0f, footerRect.getBottom() - 6.0f, 2.3f);
        HaloUi::drawEtchedHorizontalSeam (g, 574.0f, footerRect.getX() + 8.0f, footerRect.getRight() - 8.0f);

        g.setFont (HaloType::silkscreen (9.0f));
        g.setColour (HaloPalette::mutedText);
        g.drawText ("KEY", 30, 545, 30, 26, juce::Justification::left);
        g.drawText ("OCT", 514, 545, 28, 26, juce::Justification::left);

        // Setlist LCD display
        auto setlistWell = juce::Rectangle<float> (188.0f, 577.0f, 564.0f, 25.0f);
        HaloUi::drawOledWell (g, setlistWell, 2.5f);

        const auto& slots = setlistManager.getSlots();
        int curIdx = setlistManager.getCurrentSlotIndex();
        if (! slots.empty() && curIdx >= 0 && curIdx < static_cast<int> (slots.size()))
        {
            const std::array<juce::String, 12> noteNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const std::array<juce::String, 3> octNames   { "I", "II", "III" };
            const auto& slot = slots[static_cast<size_t> (curIdx)];
            juce::String badge = "SETLIST [" + juce::String (curIdx + 1) + "/" + juce::String (slots.size()) + "]   "
                               + slot.songTitle + "   /   KEY "
                               + noteNames[static_cast<size_t> (juce::jlimit (0, 11, slot.keyIndex))] + " ("
                               + octNames[static_cast<size_t> (juce::jlimit (0, 2, slot.octaveIndex))] + ")";
            g.setFont (HaloType::mono (9.4f, true, 0.03f));
            g.setColour (HaloPalette::boneWhite);
            g.drawText (badge, setlistWell, juce::Justification::centred, true);
        }
        else
        {
            g.setFont (HaloType::mono (9.0f, false, 0.05f));
            g.setColour (HaloPalette::dimText);
            g.drawText ("SETLIST EMPTY  //  PIN A PATCH TO BEGIN", setlistWell, juce::Justification::centred);
        }
    }
    else
    {
        // ======================================================================
        // TAB 1: SYNTH ENGINE VIEW
        // ======================================================================
        auto drawEngineCard = [&g] (float x, float y, float w, float h,
                                    const juce::String& title, juce::Colour titleCol)
        {
            juce::Rectangle<float> card (x, y, w, h);
            HaloUi::drawRecessedBay (g, card, 4.0f, false);

            const float inset = 8.0f;
            HaloUi::drawHexScrew (g, card.getX() + inset, card.getY() + inset, 2.4f);
            HaloUi::drawHexScrew (g, card.getRight() - inset, card.getY() + inset, 2.4f);
            HaloUi::drawHexScrew (g, card.getX() + inset, card.getBottom() - inset, 2.4f);
            HaloUi::drawHexScrew (g, card.getRight() - inset, card.getBottom() - inset, 2.4f);

            g.setFont (HaloType::silkscreen (9.6f));
            g.setColour (titleCol);
            g.drawText (title, static_cast<int> (x) + 14, static_cast<int> (y) + 7,
                        static_cast<int> (w) - 28, 14, juce::Justification::left);

            // Small amber accent tick under title
            g.setColour (HaloPalette::amberGold.withAlpha (0.75f));
            g.fillRect (x + 14.0f, y + 22.0f, 18.0f, 1.4f);

            HaloUi::drawEtchedHorizontalSeam (g, y + 24.0f, x + 10.0f, x + w - 10.0f);
        };

        // Row 1 (y = 58..218)
        drawEngineCard (16.0f,  58.0f, 458.0f, 160.0f, "OSC A  //  WAVETABLE & WARP", HaloPalette::boneWhite);
        drawEngineCard (486.0f, 58.0f, 458.0f, 160.0f, "OSC B  //  SHIMMER LAYER & AIR", HaloPalette::amberGold);

        // Row 2 (y = 228..354)
        drawEngineCard (16.0f,  228.0f, 458.0f, 126.0f, "FILTER  //  ZDF ANALOG & DRIVE", HaloPalette::boneWhite);
        drawEngineCard (486.0f, 228.0f, 458.0f, 126.0f, "MODULATION  //  LFO 1 (WT) & LFO 2 (CUT)", HaloPalette::amberGold);

        // Row 3 (y = 364..502)
        drawEngineCard (16.0f,  364.0f, 300.0f, 138.0f, "VOICING  //  HARMONIC MIXER", HaloPalette::boneWhite);
        drawEngineCard (326.0f, 364.0f, 380.0f, 138.0f, "UNISON, GLIDE & ENVELOPE", HaloPalette::amberGold);
        drawEngineCard (716.0f, 364.0f, 228.0f, 138.0f, "OUTPUT SCOPE", HaloPalette::boneWhite);

        // Recessed OLED output scope
        auto scopeWell = juce::Rectangle<float> (728.0f, 388.0f, 204.0f, 102.0f);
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

        // Compact Key/Octave/Drone bar above keyboard (y = 508..538)
        juce::Rectangle<float> keyBar (16.0f, 508.0f, W - 32.0f, 30.0f);
        HaloUi::drawRecessedBay (g, keyBar, 3.0f, false);
        HaloUi::drawHexScrew (g, keyBar.getX() + 7.0f, keyBar.getY() + 6.0f, 2.0f);
        HaloUi::drawHexScrew (g, keyBar.getRight() - 7.0f, keyBar.getY() + 6.0f, 2.0f);
        HaloUi::drawHexScrew (g, keyBar.getX() + 7.0f, keyBar.getBottom() - 6.0f, 2.0f);
        HaloUi::drawHexScrew (g, keyBar.getRight() - 7.0f, keyBar.getBottom() - 6.0f, 2.0f);

        g.setFont (HaloType::silkscreen (9.0f));
        g.setColour (HaloPalette::mutedText);
        g.drawText ("KEY", 30, 510, 30, 26, juce::Justification::left);
        g.drawText ("OCT", 514, 510, 28, 26, juce::Justification::left);
    }
}

void PluginEditor::parentHierarchyChanged()
{
    juce::AudioProcessorEditor::parentHierarchyChanged();

    if (juce::JUCEApplicationBase::isStandaloneApp())
    {
        if (auto* window = dynamic_cast<juce::DocumentWindow*> (getTopLevelComponent()))
        {
            setSize (960, 620);
            window->centreWithSize (getWidth(), getHeight() + 28);
        }
    }
}

void PluginEditor::resized()
{
    rebuildChassisCache();

    // Top Header Controls (y = 0..48)
    stageTabButton.setBounds   (212, 10, 62, 28);
    synthTabButton.setBounds   (278, 10, 66, 28);

    prevPresetButton.setBounds (362, 10, 22, 28);
    presetSelector.setBounds   (386, 10, 200, 28);
    nextPresetButton.setBounds (590, 10, 22, 28);
    initPresetButton.setBounds (620, 10, 44, 28);
    savePresetButton.setBounds (666, 10, 46, 28);

    masterVolLabel.setBounds   (716, 2,  50, 10);
    masterVolSlider.setBounds  (723, 12, 36, 34);
    audioMidiButton.setBounds  (766, 10, 78, 28);

    auto placeKnob = [] (juce::Slider& s, juce::Label& l, int x, int y, int w, int h)
    {
        l.setBounds (x, y, w, 13);
        s.setBounds (x, y + 13, w, h);
    };

    if (currentTab == 0)
    {
        // Global Key/Octave/Drone inside Footer Top Row (y = 545..571)
        int kx = 58;
        for (int i = 0; i < 12; ++i)
            globalKeyButtons[static_cast<size_t> (i)].setBounds (kx + i * 37, 545, 34, 24);

        int ox = 544;
        for (int o = 0; o < 3; ++o)
            octaveButtons[static_cast<size_t> (o)].setBounds (ox + o * 38, 545, 34, 24);

        dronePowerButton.setBounds  (760, 545, 86, 24);
        prayerMacroButton.setBounds (852, 545, 82, 24);

        // Setlist Controls inside Footer Bottom Row (y = 577..603)
        prevSongButton.setBounds   (24,  577, 74, 25);
        nextSongButton.setBounds   (102, 577, 74, 25);
        addSongButton.setBounds    (760, 577, 86, 25);
        removeSongButton.setBounds (852, 577, 82, 25);
    }
    else
    {
        // Compact Key/Octave/Drone above MIDI Keyboard (y = 511..535)
        int kx = 58;
        for (int i = 0; i < 12; ++i)
            globalKeyButtons[static_cast<size_t> (i)].setBounds (kx + i * 37, 511, 34, 24);

        int ox = 544;
        for (int o = 0; o < 3; ++o)
            octaveButtons[static_cast<size_t> (o)].setBounds (ox + o * 38, 511, 34, 24);

        dronePowerButton.setBounds  (760, 511, 86, 24);
        prayerMacroButton.setBounds (852, 511, 82, 24);
    }

    // ==========================================================================
    // TAB 0: 3-ZONE STAGE VIEW LAYOUT
    // ==========================================================================
    morphPad.setBounds    (16,  58, 620, 372);
    packBrowser.setBounds (648, 58, 296, 372);

    const int stripX = 16;
    const int stripY = 444;
    const int colW   = (getWidth() - 32) / 8; // 116px per macro
    const int kW     = 84;
    const int kH     = 68;
    const int kOff   = (colW - kW) / 2;

    placeKnob (droneLevelSlider,  droneLevelLabel,  stripX + colW * 0 + kOff, stripY, kW, kH);
    placeKnob (timbreMacroSlider, timbreMacroLabel, stripX + colW * 1 + kOff, stripY, kW, kH);
    placeKnob (shimmerSlider,     shimmerLabel,     stripX + colW * 2 + kOff, stripY, kW, kH);
    placeKnob (spaceMixSlider,    spaceMixLabel,    stripX + colW * 3 + kOff, stripY, kW, kH);
    placeKnob (spaceWarpSlider,   spaceWarpLabel,   stripX + colW * 4 + kOff, stripY, kW, kH);
    placeKnob (spaceModSlider,    spaceModLabel,    stripX + colW * 5 + kOff, stripY, kW, kH);
    placeKnob (spaceDampSlider,   spaceDampLabel,   stripX + colW * 6 + kOff, stripY, kW, kH);
    placeKnob (airMacroSlider,    airMacroLabel,    stripX + colW * 7 + kOff, stripY, kW, kH);

    // ==========================================================================
    // TAB 1: SYNTH ENGINE LAYOUT
    // ==========================================================================
    // Row 1 (y = 58..218)
    oscATableBox.setBounds    (28, 86,  194, 22);
    oscAWarpModeBox.setBounds (28, 112, 194, 22);
    oscAPreview.setBounds     (28, 140, 194, 68);

    placeKnob (oscAPosSlider,   oscAPosLabel,   232, 96, 76, 82);
    placeKnob (oscAWarpSlider,  oscAWarpLabel,  310, 96, 76, 82);
    placeKnob (oscALevelSlider, oscALevelLabel, 388, 96, 76, 82);

    oscBTableBox.setBounds (498, 86,  194, 22);
    oscBPreview.setBounds  (498, 114, 194, 94);

    auto placeWideLabelKnob = [] (juce::Slider& s, juce::Label& l, int centerX, int y, int w, int h, int labelW)
    {
        l.setBounds (centerX - labelW / 2, y, labelW, 13);
        s.setBounds (centerX - w / 2, y + 13, w, h);
    };

    placeWideLabelKnob (oscBPosSlider,   oscBPosLabel,   726, 96, 58, 74, 74);
    placeWideLabelKnob (oscBOctSlider,   oscBOctLabel,   786, 96, 58, 74, 74);
    placeWideLabelKnob (oscBLevelSlider, oscBLevelLabel, 846, 96, 58, 74, 74);
    placeWideLabelKnob (airNoiseSlider,  airNoiseLabel,  906, 96, 58, 74, 74);

    // Row 2 (y = 228..354)
    filterModeBox.setBounds (28, 260, 160, 24);
    placeKnob (filterResSlider, filterResLabel, 200, 256, 86, 78);
    placeKnob (filterEnvSlider, filterEnvLabel, 290, 256, 86, 78);
    placeKnob (driveSlider,     driveLabel,     380, 256, 86, 78);

    lfo1ShapeBox.setBounds (498, 260, 78, 24);
    placeWideLabelKnob (lfo1RateSlider, lfo1RateLabel, 610, 256, 58, 72, 74);
    placeWideLabelKnob (lfo1WtSlider,   lfo1WtLabel,   678, 256, 58, 72, 74);

    lfo2ShapeBox.setBounds (716, 260, 78, 24);
    placeWideLabelKnob (lfo2RateSlider, lfo2RateLabel, 828, 256, 58, 72, 74);
    placeWideLabelKnob (lfo2CutSlider,  lfo2CutLabel,  896, 256, 58, 72, 74);

    // Row 3 (y = 364..502)
    for (size_t i = 0; i < 6; ++i)
    {
        int fx = 26 + static_cast<int> (i) * 47;
        voiceLabels[i].setBounds (fx, 392, 42, 12);
        voiceFaders[i].setBounds (fx + 7, 406, 28, 86);
    }

    int gStartX = 334;
    int gW = 73;
    placeKnob (detuneSlider,  detuneLabel,  gStartX + gW * 0, 396, gW, 74);
    placeKnob (widthSlider,   widthLabel,   gStartX + gW * 1, 396, gW, 74);
    placeKnob (glideSlider,   glideLabel,   gStartX + gW * 2, 396, gW, 74);
    placeKnob (attackSlider,  attackLabel,  gStartX + gW * 3, 396, gW, 74);
    placeKnob (releaseSlider, releaseLabel, gStartX + gW * 4, 396, gW, 74);

    // MIDI Keyboard along bottom of Engine view (y = 544..610)
    midiKeyboard.setBounds (16, 544, getWidth() - 32, 66);
}
