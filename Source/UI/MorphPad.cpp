#include "MorphPad.h"

//==============================================================================
MorphPadComponent::MorphPadComponent (HaloEngineAudioProcessor& proc)
    : processor (proc), apvts (proc.apvts)
{
}

//==============================================================================
void MorphPadComponent::resized()
{
    rebuildScopeCache();
}

juce::Rectangle<float> MorphPadComponent::getPadBounds() const
{
    return getLocalBounds().toFloat().reduced (28.0f);
}

//==============================================================================
void MorphPadComponent::tickAnimation (float audioLevel, float modWheel, float expression)
{
    animPhase += 0.042f;
    if (animPhase > juce::MathConstants<float>::twoPi * 100.0f)
        animPhase -= juce::MathConstants<float>::twoPi * 100.0f;

    const float targetEnergy = juce::jlimit (0.0f, 1.0f, audioLevel * 2.6f);
    if (targetEnergy > reactiveEnergy)
        reactiveEnergy += 0.28f * (targetEnergy - reactiveEnergy);
    else
        reactiveEnergy += 0.08f * (targetEnergy - reactiveEnergy);

    liveModAmt  = modWheel;
    liveExprAmt = expression;

    const float mx = *apvts.getRawParameterValue ("MORPH_X");
    const float my = *apvts.getRawParameterValue ("MORPH_Y");

    if (! springPrimed)
    {
        // Start on the parameter value, so the puck does not fly in on load.
        springPos = { mx, my };
        springVel = { 0.0f, 0.0f };
        springPrimed = true;
    }
    else
    {
        stepSpring (mx, my);
    }

    pushTrailPoint();
    repaint();
}

void MorphPadComponent::stepSpring (float targetX, float targetY)
{
    const juce::Point<float> target { targetX, targetY };

    // Sub-step the integration so the spring stays stable at 60 Hz.
    constexpr int   substeps = 4;
    const float     dt       = tickSeconds / static_cast<float> (substeps);
    const float     k        = springOmega * springOmega;
    const float     c        = 2.0f * springZeta * springOmega;

    for (int i = 0; i < substeps; ++i)
    {
        const juce::Point<float> delta = target - springPos;
        const juce::Point<float> accel { k * delta.x - c * springVel.x,
                                         k * delta.y - c * springVel.y };

        springVel += accel * dt;
        springPos += springVel * dt;
    }

    springPos.x = juce::jlimit (0.0f, 1.0f, springPos.x);
    springPos.y = juce::jlimit (0.0f, 1.0f, springPos.y);
}

void MorphPadComponent::pushTrailPoint()
{
    TrailNode node;
    node.pos = springPos;

    // Velocity in normalised units per tick, scaled into a 0..1 glow amount.
    const float speed = std::sqrt (springVel.x * springVel.x + springVel.y * springVel.y);
    node.energy = juce::jlimit (0.0f, 1.0f, speed * 0.55f);

    if (trailCount > 0)
    {
        const auto& newest = trailNodes[static_cast<size_t> (trailHead)];
        const float moved = newest.pos.getDistanceFrom (node.pos);

        if (moved < 0.0006f && node.energy < 0.02f && ! isDragging)
            return; // at rest: do not fill the buffer with duplicates
    }

    trailHead = (trailHead + 1) % trailLength;
    trailNodes[static_cast<size_t> (trailHead)] = node;
    trailCount = juce::jmin (trailCount + 1, trailLength);
}

//==============================================================================
void MorphPadComponent::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    if (scopeCache.isValid())
        g.drawImageAt (scopeCache, 0, 0);

    auto pad = getPadBounds();

    const float mx = *apvts.getRawParameterValue ("MORPH_X");
    const float my = *apvts.getRawParameterValue ("MORPH_Y");

    // Puck position comes from the spring, not straight from the parameter.
    const float px = pad.getX() + springPos.x * pad.getWidth();
    const float py = pad.getBottom() - springPos.y * pad.getHeight();

    // Dynamic corner telemetry (monospace, subtle amber)
    g.setFont (HaloType::mono (9.5f, true, 0.03f));
    g.setColour (HaloPalette::amberGold.withAlpha (0.92f));
    juce::String telemetry = "X: " + juce::String (mx, 2) + " // Y: " + juce::String (my, 2);
    g.drawText (telemetry, 16, 12, 260, 14, juce::Justification::left);

    g.setColour (HaloPalette::dimText);
    g.setFont (HaloType::mono (8.2f, false, 0.05f));
    g.drawText ("MORPH FIELD // DUAL AXIS", getWidth() - 236, 12, 220, 14, juce::Justification::right);

    bool learningX = false, learningY = false;
    int  ccX = -1, ccY = -1;

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (pad, 2.0f);
        g.reduceClipRegion (clip);

        // Tracking crosshair
        g.setColour (HaloPalette::amberGold.withAlpha (0.15f));
        g.fillRect (pad.getX(), py, pad.getWidth(), 1.0f);
        g.fillRect (px, pad.getY(), 1.0f, pad.getHeight());

        drawVelocityTrail (g);

        // Concentric radar rings around the reticle puck
        const float breathe = 0.5f + 0.5f * std::sin (animPhase * 0.9f);
        const float ring1R = 20.0f + reactiveEnergy * 13.0f + breathe * 2.0f + liveModAmt * 5.0f;
        const float ring2R = 32.0f + reactiveEnergy * 22.0f + (1.0f - breathe) * 2.5f;
        g.setColour (HaloPalette::amberGold.withAlpha (0.15f + reactiveEnergy * 0.16f + liveExprAmt * 0.05f));
        g.drawEllipse (px - ring2R, py - ring2R, ring2R * 2.0f, ring2R * 2.0f, 0.9f);
        g.setColour (HaloPalette::boneWhite.withAlpha (0.20f + reactiveEnergy * 0.18f));
        g.drawEllipse (px - ring1R, py - ring1R, ring1R * 2.0f, ring1R * 2.0f, 1.0f);

        // Small radar tick marks on outer ring
        g.setColour (HaloPalette::boneWhite.withAlpha (0.18f));
        for (int i = 0; i < 4; ++i)
        {
            const float a = static_cast<float> (i) * juce::MathConstants<float>::halfPi;
            const float s = std::sin (a), c = -std::cos (a);
            g.drawLine (px + s * (ring2R - 3.0f), py + c * (ring2R - 3.0f),
                        px + s * (ring2R + 3.0f), py + c * (ring2R + 3.0f), 0.8f);
        }

        // Precision reticle puck
        const float puckR = 8.4f + reactiveEnergy * 1.0f;
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (px - puckR + 1.8f, py - puckR + 3.2f, puckR * 2.0f, puckR * 2.0f);

        juce::ColourGradient puckGrad (juce::Colour (0xff343A44), px - puckR * 0.4f, py - puckR * 0.5f,
                                        juce::Colour (0xff101216), px + puckR * 0.6f, py + puckR * 0.7f, true);
        g.setGradientFill (puckGrad);
        g.fillEllipse (px - puckR, py - puckR, puckR * 2.0f, puckR * 2.0f);

        g.setColour (HaloPalette::boneWhite.withAlpha (0.55f));
        g.drawEllipse (px - puckR, py - puckR, puckR * 2.0f, puckR * 2.0f, 1.0f);

        g.setColour (HaloPalette::oled);
        g.fillEllipse (px - puckR * 0.62f, py - puckR * 0.62f, puckR * 1.24f, puckR * 1.24f);
        g.setColour (HaloPalette::amberGold.withAlpha (0.85f));
        g.drawEllipse (px - puckR * 0.62f, py - puckR * 0.62f, puckR * 1.24f, puckR * 1.24f, 0.9f);

        g.setColour (HaloPalette::amberGold.withAlpha (0.25f));
        g.fillEllipse (px - 3.6f, py - 3.6f, 7.2f, 7.2f);
        g.setColour (HaloPalette::amberSoft);
        g.fillEllipse (px - 2.2f, py - 2.2f, 4.4f, 4.4f);
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.fillEllipse (px - 1.15f, py - 1.25f, 1.5f, 1.5f);

        // Reticle ticks
        g.setColour (HaloPalette::boneWhite.withAlpha (0.42f));
        g.drawLine (px - puckR - 3.0f, py, px - puckR - 0.8f, py, 0.9f);
        g.drawLine (px + puckR + 0.8f, py, px + puckR + 3.0f, py, 0.9f);
        g.drawLine (px, py - puckR - 3.0f, px, py - puckR - 0.8f, 0.9f);
        g.drawLine (px, py + puckR + 0.8f, px, py + puckR + 3.0f, 0.9f);
    }

    // MIDI Learn / CC Binding indicators
    learningX = processor.isLearningParam ("MORPH_X");
    learningY = processor.isLearningParam ("MORPH_Y");
    ccX = processor.getMidiCCForParam ("MORPH_X");
    ccY = processor.getMidiCCForParam ("MORPH_Y");

    if (learningX || learningY)
    {
        g.setColour (HaloPalette::amberGold);
        g.drawEllipse (px - 13.0f, py - 13.0f, 26.0f, 26.0f, 1.4f);
        juce::String msg = learningX ? "MIDI LEARN: MOVE CC FOR MORPH X..." : "MIDI LEARN: MOVE CC FOR MORPH Y...";
        g.setFont (HaloType::mono (8.6f, true, 0.04f));
        g.setColour (HaloPalette::amberGold);
        g.drawText (msg, b.reduced (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredBottom);
    }
    else if (ccX >= 0 || ccY >= 0)
    {
        juce::String tag;
        if (ccX >= 0) tag += "X:CC" + juce::String (ccX);
        if (ccX >= 0 && ccY >= 0) tag += "  //  ";
        if (ccY >= 0) tag += "Y:CC" + juce::String (ccY);
        g.setFont (HaloType::mono (8.4f, true, 0.04f));
        g.setColour (HaloPalette::amberGold.withAlpha (0.85f));
        g.drawText (tag, b.reduced (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredBottom);
    }
}

//------------------------------------------------------------------------------
// 20-point luminescent ring-buffer trail, drawn oldest to newest.
//------------------------------------------------------------------------------
void MorphPadComponent::drawVelocityTrail (juce::Graphics& g)
{
    if (trailCount < 2)
        return;

    auto pad = getPadBounds();

    auto nodeAt = [this] (int ageFromNewest) -> const TrailNode&
    {
        const int idx = (trailHead - ageFromNewest + trailLength * 2) % trailLength;
        return trailNodes[static_cast<size_t> (idx)];
    };

    std::array<juce::Point<float>, trailLength> pts;
    for (int i = 0; i < trailCount; ++i)
    {
        const auto& n = nodeAt (i);
        pts[static_cast<size_t> (i)] = { pad.getX() + n.pos.x * pad.getWidth(),
                                         pad.getBottom() - n.pos.y * pad.getHeight() };
    }

    // pts[0] = newest. Walk back towards the oldest.
    for (int i = 0; i < trailCount - 1; ++i)
    {
        const float age     = static_cast<float> (i) / static_cast<float> (trailLength - 1);
        const float fade    = juce::jlimit (0.0f, 1.0f, 1.0f - age);
        const float energy  = nodeAt (i).energy;
        const float width   = 0.9f + fade * 2.2f;

        const auto& p0 = pts[static_cast<size_t> (i)];
        const auto& p1 = pts[static_cast<size_t> (i + 1)];

        // Wide soft bloom
        g.setColour (HaloPalette::amberGold.withAlpha (0.05f + fade * 0.10f + energy * 0.06f));
        g.drawLine ({ p0, p1 }, width * 4.0f);

        // Mid glow
        g.setColour (HaloPalette::amberSoft.withAlpha (0.09f + fade * 0.30f + energy * 0.14f));
        g.drawLine ({ p0, p1 }, width * 1.8f);

        // Bright luminous core
        g.setColour (HaloPalette::boneWhite.withAlpha (0.18f + fade * 0.55f + energy * 0.12f));
        g.drawLine ({ p0, p1 }, width * 0.55f);
    }

    // Glow beads on each buffered sample, brighter when the puck moves fast
    for (int i = 0; i < trailCount; ++i)
    {
        const float age    = static_cast<float> (i) / static_cast<float> (trailLength - 1);
        const float fade   = juce::jlimit (0.0f, 1.0f, 1.0f - age);
        const float energy = nodeAt (i).energy;
        const float r      = 0.8f + fade * 1.9f + energy * 1.6f;
        const auto& p      = pts[static_cast<size_t> (i)];

        g.setColour (HaloPalette::amberSoft.withAlpha (0.06f + fade * 0.16f + energy * 0.10f));
        g.fillEllipse (p.x - r * 2.4f, p.y - r * 2.4f, r * 4.8f, r * 4.8f);
        g.setColour (HaloPalette::boneWhite.withAlpha (0.12f + fade * 0.42f));
        g.fillEllipse (p.x - r * 0.5f, p.y - r * 0.5f, r, r);
    }
}

//==============================================================================
void MorphPadComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showAxisContextMenu();
        return;
    }

    isDragging = true;
    updateFromMouse (e);
}

void MorphPadComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;

    updateFromMouse (e);
}

void MorphPadComponent::mouseUp (const juce::MouseEvent&)
{
    isDragging = false;
}

void MorphPadComponent::updateFromMouse (const juce::MouseEvent& e)
{
    auto pad = getPadBounds();
    if (pad.getWidth() < 1.0f || pad.getHeight() < 1.0f)
        return;

    const float nx = juce::jlimit (0.0f, 1.0f, (e.position.x - pad.getX()) / pad.getWidth());
    const float ny = juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - pad.getY()) / pad.getHeight());

    if (auto* px = apvts.getParameter ("MORPH_X"))
        px->setValueNotifyingHost (nx);
    if (auto* py = apvts.getParameter ("MORPH_Y"))
        py->setValueNotifyingHost (ny);

    repaint();
}

//==============================================================================
void MorphPadComponent::rebuildScopeCache()
{
    const int w = getWidth();
    const int h = getHeight();
    if (w <= 0 || h <= 0)
        return;

    scopeCache = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (scopeCache);

    auto b = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (w), static_cast<float> (h));
    auto outer = b.reduced (2.0f);

    // Milled bezel with corner hex screws
    HaloUi::drawRecessedBay (g, outer, 4.0f, true);

    auto well = outer.reduced (22.0f);
    HaloUi::drawOledWell (g, well, 3.0f);

    auto pad = getPadBounds();

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (well, 3.0f);
        g.reduceClipRegion (clip);

        // Scope glass gradient + subtle diagonal reflection
        juce::ColourGradient glass (juce::Colour (0xff0C0F13), well.getX(), well.getY(),
                                     juce::Colour (0xff060709), well.getRight(), well.getBottom(), false);
        g.setGradientFill (glass);
        g.fillRect (well);

        juce::Path reflection;
        reflection.startNewSubPath (well.getX(), well.getY());
        reflection.lineTo (well.getX() + well.getWidth() * 0.62f, well.getY());
        reflection.lineTo (well.getX() + well.getWidth() * 0.28f, well.getBottom());
        reflection.lineTo (well.getX(), well.getBottom());
        reflection.closeSubPath();
        juce::ColourGradient refl (juce::Colours::white.withAlpha (0.045f), well.getX(), well.getY(),
                                    juce::Colours::white.withAlpha (0.0f), well.getX() + well.getWidth() * 0.5f, well.getBottom(), false);
        g.setGradientFill (refl);
        g.fillPath (reflection);

        // Fine precision crosshair grid (10% opacity)
        g.setColour (HaloPalette::boneWhite.withAlpha (0.10f));
        for (int i = 1; i < 10; ++i)
        {
            const float fx = pad.getX() + pad.getWidth() * static_cast<float> (i) / 10.0f;
            g.fillRect (fx, pad.getY(), 0.7f, pad.getHeight());
        }
        for (int i = 1; i < 10; ++i)
        {
            const float fy = pad.getY() + pad.getHeight() * static_cast<float> (i) / 10.0f;
            g.fillRect (pad.getX(), fy, pad.getWidth(), 0.7f);
        }

        // Stronger centerline and radar rings
        g.setColour (HaloPalette::boneWhite.withAlpha (0.16f));
        g.fillRect (pad.getCentreX(), pad.getY(), 0.8f, pad.getHeight());
        g.fillRect (pad.getX(), pad.getCentreY(), pad.getWidth(), 0.8f);

        g.setColour (HaloPalette::boneWhite.withAlpha (0.12f));
        for (float frac : { 0.16f, 0.32f, 0.48f })
        {
            const float r = pad.getWidth() * frac;
            g.drawEllipse (pad.getCentreX() - r, pad.getCentreY() - r * 0.72f,
                           r * 2.0f, r * 1.44f, 0.8f);
        }

        // Axis corner labels
        auto inner = well.reduced (12.0f);
        g.setFont (HaloType::sans (8.2f, true, 0.14f));
        g.setColour (HaloPalette::dimText);
        g.drawText ("BRIGHT",          inner.withTrimmedTop (20.0f), juce::Justification::topLeft);
        g.drawText ("CRYSTAL / CHIME", inner.withTrimmedTop (20.0f), juce::Justification::topRight);
        g.drawText ("SILK / WARM",     inner.withTrimmedBottom (8.0f), juce::Justification::bottomLeft);
        g.drawText ("HALO SHIMMER",    inner.withTrimmedBottom (8.0f), juce::Justification::bottomRight);
    }

    // Glass edge highlight / corner ticks
    g.setColour (HaloPalette::boneWhite.withAlpha (0.12f));
    const float tick = 10.0f;
    g.drawLine (well.getX() + 6.0f, well.getY() + 6.0f, well.getX() + 6.0f + tick, well.getY() + 6.0f, 1.0f);
    g.drawLine (well.getX() + 6.0f, well.getY() + 6.0f, well.getX() + 6.0f, well.getY() + 6.0f + tick, 1.0f);
    g.drawLine (well.getRight() - 6.0f, well.getY() + 6.0f, well.getRight() - 6.0f - tick, well.getY() + 6.0f, 1.0f);
    g.drawLine (well.getRight() - 6.0f, well.getY() + 6.0f, well.getRight() - 6.0f, well.getY() + 6.0f + tick, 1.0f);
}

//==============================================================================
void MorphPadComponent::showAxisContextMenu()
{
    int  ccX  = processor.getMidiCCForParam ("MORPH_X");
    int  ccY  = processor.getMidiCCForParam ("MORPH_Y");
    bool lrnX = processor.isLearningParam ("MORPH_X");
    bool lrnY = processor.isLearningParam ("MORPH_Y");

    juce::PopupMenu menu;
    menu.addSectionHeader ("MORPH X (TIMBRE)" + (ccX >= 0 ? " - CC " + juce::String (ccX) : juce::String()));
    menu.addItem (1, lrnX ? "Cancel MIDI Learn (Morph X)" : "MIDI Learn Morph X");
    menu.addItem (2, "Clear MIDI CC (Morph X)", ccX >= 0);
    menu.addSeparator();
    menu.addSectionHeader ("MORPH Y (BRIGHTNESS)" + (ccY >= 0 ? " - CC " + juce::String (ccY) : juce::String()));
    menu.addItem (3, lrnY ? "Cancel MIDI Learn (Morph Y)" : "MIDI Learn Morph Y");
    menu.addItem (4, "Clear MIDI CC (Morph Y)", ccY >= 0);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [this, lrnX, lrnY] (int result)
    {
        if (result == 1)
        {
            if (lrnX) processor.cancelMidiLearn();
            else      processor.startMidiLearn ("MORPH_X");
        }
        else if (result == 2)
        {
            processor.clearMidiCC ("MORPH_X");
        }
        else if (result == 3)
        {
            if (lrnY) processor.cancelMidiLearn();
            else      processor.startMidiLearn ("MORPH_Y");
        }
        else if (result == 4)
        {
            processor.clearMidiCC ("MORPH_Y");
        }
        repaint();
    });
}
