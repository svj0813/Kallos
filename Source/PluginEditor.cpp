#include "PluginEditor.h"

#if JUCE_MODULE_AVAILABLE_juce_audio_plugin_client
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

PluginEditor::PluginEditor (HaloEngineAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      stageView (p, setlistManager),
      engineView (p),
      midiKeyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&customLookAndFeel);
    setSize (960, 620);

    // JUCE's standalone wrapper mutes input by default and reserves a 30px
    // notification strip when the processor has an input bus. This instrument
    // is synthesizer-first; clear the default mute before the wrapper reads it
    // so the yellow feedback banner never consumes window height.
#if JUCE_MODULE_AVAILABLE_juce_audio_plugin_client
    if (juce::JUCEApplicationBase::isStandaloneApp())
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            holder->getMuteInputValue() = false;
#endif

    // GPU-composited rendering. 60 Hz timer drives repaints; no continuous repaint.
    openGLContext.setContinuousRepainting (false);
    openGLContext.attachTo (*this);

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

#if JUCE_DEBUG
    inspectButton.getProperties().set ("haloStyle", "mini");
    inspectButton.setColour (juce::TextButton::textColourOffId, HaloPalette::mutedText);
    inspectButton.setTooltip ("Toggle melatonin UI inspector (Debug only)");
    inspectButton.onClick = [this] { inspector.toggle(); };
    addAndMakeVisible (inspectButton);
#endif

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

    // ==========================================================================
    // TAB VIEWS
    // ==========================================================================
    addAndMakeVisible (stageView);
    addAndMakeVisible (engineView);

    // Keep shared performance controls above tab views (they occupy footer/key bar areas).
    for (auto* c : std::initializer_list<juce::Component*> { &dronePowerButton, &prayerMacroButton })
        c->toFront (false);
    for (int i = 0; i < 12; ++i)
        globalKeyButtons[static_cast<size_t> (i)].toFront (false);
    for (int o = 0; o < 3; ++o)
        octaveButtons[static_cast<size_t> (o)].toFront (false);

    stageView.onPresetSelected = [this] (int rowIdx) { loadPresetIndex (rowIdx); };
    stageView.onPrevSong = [this]
    {
        int pIdx = setlistManager.triggerSlot (setlistManager.getCurrentSlotIndex() - 1, audioProcessor.apvts);
        audioProcessor.triggerPresetTransition();
        currentPresetIdx = pIdx;
        presetSelector.setSelectedId (pIdx + 1, juce::dontSendNotification);
        stageView.setSelectedPresetIndex (pIdx);
        updateSetlistDisplay();
    };
    stageView.onNextSong = [this]
    {
        int pIdx = setlistManager.triggerSlot (setlistManager.getCurrentSlotIndex() + 1, audioProcessor.apvts);
        audioProcessor.triggerPresetTransition();
        currentPresetIdx = pIdx;
        presetSelector.setSelectedId (pIdx + 1, juce::dontSendNotification);
        stageView.setSelectedPresetIndex (pIdx);
        updateSetlistDisplay();
    };
    stageView.onPinSong    = [this] { triggerAddSetlistSlotDialog(); };
    stageView.onDeleteSong = [this] { setlistManager.removeCurrentSlot(); updateSetlistDisplay(); };
    stageView.onMidiLearnRequest = [this] (MidiLearnableSlider& slider, const juce::String& paramID, const juce::String& name)
    {
        showMidiLearnMenuForParam (&slider, paramID, name);
    };

    // Shared MIDI keyboard (ENGINE tab only)
    midiKeyboard.setKeyWidth (22.0f);
    midiKeyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffC9D2DE));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, HaloPalette::obsidian);
    midiKeyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, HaloPalette::amberGold.withAlpha (0.85f));
    midiKeyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, HaloPalette::amberGold.withAlpha (0.28f));
    addAndMakeVisible (midiKeyboard);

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
        audioProcessor.uiAccentArgb.store (juce::Colour (0xffE8A84C).getARGB(), std::memory_order_relaxed);
        presetSelector.setText ("INIT // RAW SAW", juce::dontSendNotification);
        stageView.setSelectedPresetIndex (-1);
        repaint();
    };
    savePresetButton.onClick = [this] { triggerSavePresetDialog(); };

    loadPresetIndex (0);
    setActiveTab (0);
    startTimerHz (60);
}

PluginEditor::~PluginEditor()
{
    setLookAndFeel (nullptr);
    openGLContext.detach();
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
    stageView.refreshPresets (all, currentPresetIdx);
}

void PluginEditor::loadPresetIndex (int newIndex)
{
    const auto all = HaloPresetBank::getAllPresets();
    int count = static_cast<int> (all.size());
    if (count == 0) return;

    currentPresetIdx = ((newIndex % count) + count) % count;
    presetSelector.setSelectedId (currentPresetIdx + 1, juce::dontSendNotification);
    stageView.setSelectedPresetIndex (currentPresetIdx);
    HaloPresetBank::applyPreset (audioProcessor.apvts, currentPresetIdx);
    audioProcessor.triggerPresetTransition();

    // Preset-linked UI tint for the Morph Pad aura (lock-free GL read).
    // Each patch carries its own distinct accent, so theme changes follow the
    // selected signature patch instead of being derived from live morph values.
    const uint32_t accentArgb = HaloPresetBank::getAccentArgbForPresetIndex (currentPresetIdx);
    audioProcessor.uiAccentArgb.store (accentArgb, std::memory_order_relaxed);
    repaint();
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
            updateSetlistDisplay();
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

void PluginEditor::updateSetlistDisplay()
{
    const auto& slots = setlistManager.getSlots();
    int curIdx = setlistManager.getCurrentSlotIndex();
    if (! slots.empty() && curIdx >= 0 && curIdx < static_cast<int> (slots.size()))
    {
        const auto& slot = slots[static_cast<size_t> (curIdx)];
        stageView.setSongInfo (slot.songTitle, curIdx, static_cast<int> (slots.size()), slot.keyIndex, slot.octaveIndex);
    }
    else
    {
        stageView.setSongInfo ({}, -1, 0, 0, 0);
    }
}

void PluginEditor::setActiveTab (int tabIndex)
{
    currentTab = tabIndex;

    stageTabButton.getProperties().set ("active", currentTab == 0);
    synthTabButton.getProperties().set ("active", currentTab == 1);
    stageTabButton.repaint();
    synthTabButton.repaint();

    const bool isStage = (currentTab == 0);
    const bool isSynth = (currentTab == 1);

    stageView.setVisible (isStage);
    engineView.setVisible (isSynth);
    midiKeyboard.setVisible (isSynth);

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
    syncLearnState (stageView.droneLevelSlider,  "DRONE_LEVEL");
    syncLearnState (stageView.timbreMacroSlider, "MORPH_X");
    syncLearnState (stageView.shimmerSlider,     "SHIMMER_AMT");
    syncLearnState (stageView.spaceMixSlider,    "AMBIENCE_MIX");
    syncLearnState (stageView.spaceWarpSlider,   "SPACE_WARP");
    syncLearnState (stageView.spaceModSlider,    "SPACE_MOD");
    syncLearnState (stageView.spaceDampSlider,   "SPACE_DAMP");
    syncLearnState (stageView.airMacroSlider,    "AIR_NOISE");

    if (currentTab == 0)
    {
        float rms = 0.5f * (audioProcessor.outLevelL.load (std::memory_order_relaxed)
                          + audioProcessor.outLevelR.load (std::memory_order_relaxed));
        float modW = audioProcessor.liveModWheel.load (std::memory_order_relaxed);
        float expr = audioProcessor.liveExpression.load (std::memory_order_relaxed);
        stageView.tick (rms, modW, expr);
    }
    else
    {
        engineView.tickPreviews();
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
        g.drawText ("KALLOS", 18, 5, 140, 22, juce::Justification::left);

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

#if JUCE_DEBUG
    // Subtle debug-only inspector toggle tucked between master vol and output meter.
    inspectButton.setBounds (834, 14, 16, 20);
    inspectButton.setButtonText ("i");
#endif

    // Tab views occupy the content area below header.
    stageView.setBounds (16, 58, getWidth() - 32, getHeight() - 68);
    engineView.setBounds (16, 58, getWidth() - 32, getHeight() - 68);

    // Ensure shared controls render above tab views.
    for (int i = 0; i < 12; ++i)
        globalKeyButtons[static_cast<size_t> (i)].toFront (false);
    for (int o = 0; o < 3; ++o)
        octaveButtons[static_cast<size_t> (o)].toFront (false);
    dronePowerButton.toFront (false);
    prayerMacroButton.toFront (false);
    midiKeyboard.toFront (false);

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

    // MIDI Keyboard along bottom of Engine view (y = 544..610)
    midiKeyboard.setBounds (16, 544, getWidth() - 32, 66);
}
