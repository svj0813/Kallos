#include "MorphPad.h"
#include <vector>

//==============================================================================
MorphPadComponent::MorphPadComponent (HaloEngineAudioProcessor& proc)
    : processor (proc), apvts (proc.apvts)
{
    // The GLSL program is compiled lazily on the first GL paint. If compilation
    // fails on older Mesa/Intel drivers, paint() uses the ColourGradient fallback.
    auraShader = std::make_unique<juce::OpenGLGraphicsContextCustomShader> (getAuraFragmentShader());
    auraShader->onShaderActivated = [this] (juce::OpenGLShaderProgram& program)
    {
        juce::OpenGLShaderProgram::Uniform uTime      (program, "uTime");
        juce::OpenGLShaderProgram::Uniform uPuckPos   (program, "uPuckPos");
        juce::OpenGLShaderProgram::Uniform uPuckVel   (program, "uPuckVel");
        juce::OpenGLShaderProgram::Uniform uEnergy    (program, "uAudioEnergy");
        juce::OpenGLShaderProgram::Uniform uAccent    (program, "uAccentColor");
        juce::OpenGLShaderProgram::Uniform uRect      (program, "uPadRect");

        const auto px = uniformState.px.load (std::memory_order_relaxed);
        const auto py = uniformState.py.load (std::memory_order_relaxed);
        uTime.set      (uniformState.time.load (std::memory_order_relaxed));
        uPuckPos.set   (px, py);
        uPuckVel.set   (uniformState.vel.load (std::memory_order_relaxed));
        uEnergy.set    (uniformState.energy.load (std::memory_order_relaxed));
        uAccent.set    (uniformState.ar.load (std::memory_order_relaxed),
                        uniformState.ag.load (std::memory_order_relaxed),
                        uniformState.ab.load (std::memory_order_relaxed));
        uRect.set      (uniformState.x.load (std::memory_order_relaxed),
                        uniformState.y.load (std::memory_order_relaxed),
                        uniformState.w.load (std::memory_order_relaxed),
                        uniformState.h.load (std::memory_order_relaxed));
    };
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

    // Audio-reactive telemetry from the audio thread (lock-free). The editor's
    // audioLevel is kept for compatibility, but RMS + voice count drive the aura.
    const float rmsTelemetry = processor.outputRms.load (std::memory_order_relaxed);
    const int   voiceCount   = processor.activeVoices.load (std::memory_order_relaxed);
    const float targetEnergy = juce::jlimit (0.0f, 1.0f,
        juce::jmax (audioLevel * 2.6f, rmsTelemetry * 4.2f + static_cast<float> (voiceCount) * 0.035f));
    if (targetEnergy > reactiveEnergy)
        reactiveEnergy += 0.28f * (targetEnergy - reactiveEnergy);
    else
        reactiveEnergy += 0.08f * (targetEnergy - reactiveEnergy);

    shaderTime   = animPhase;
    shaderEnergy = reactiveEnergy;
    shaderVoices = static_cast<float> (voiceCount);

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
juce::String MorphPadComponent::getAuraFragmentShader()
{
    // JUCE injects `pixelPos` / `pixelAlpha`; #highp# is rewritten for GL/GLES.
    // The field is analytic only: no noise, no full-pad fog, no bottom seam.
    return R"(
uniform #highp# float uTime;
uniform #highp# vec2  uPuckPos;
uniform #highp# float uPuckVel;
uniform #highp# float uAudioEnergy;
uniform #highp# vec3  uAccentColor;
uniform #highp# vec4  uPadRect;

void main()
{
    #highp# vec2 padSize = max (uPadRect.zw, vec2 (1.0));
    #highp# vec2 uv = clamp ((pixelPos - uPadRect.xy) / padSize, 0.0, 1.0);

    // pixelPos is top-left origin; parameters are bottom-up. Convert only the
    // puck, never the UV, so the whole rect maps continuously with no seam.
    #highp# vec2 puck = vec2 (uPuckPos.x, 1.0 - uPuckPos.y);
    #highp# float aspect = padSize.x / padSize.y;
    #highp# vec2 p = vec2 ((uv.x - puck.x) * aspect, uv.y - puck.y);
    #highp# float d = length (p);

    #highp# float energy = clamp (uAudioEnergy, 0.0, 1.0);
    #highp# float vel = clamp (uPuckVel, 0.0, 1.0);
    #highp# float breathe = 0.94 + 0.06 * sin (uTime * 0.55);

    // Obsidian anodized glass: #090A0D at the edges, #0E1117 at centre.
    #highp# float vig = smoothstep (0.16, 0.78, length ((uv - 0.5) * vec2 (aspect, 1.0)));
    #highp# vec3 obsidianDark  = vec3 (0.0353, 0.0392, 0.0510);
    #highp# vec3 obsidianLift  = vec3 (0.0549, 0.0667, 0.0902);
    #highp# vec3 col = mix (obsidianLift, obsidianDark, vig * 0.86);

    // Dual-axis spectral interference field, locked to the puck position.
    #highp# float sx = sin ((uv.x - puck.x) * 46.0 + uTime * 0.14);
    #highp# float sy = sin ((uv.y - puck.y) * 34.0 - uTime * 0.11);
    #highp# float spectral = pow (0.5 + 0.5 * sx * sy, 3.0);
    #highp# float axisX = exp (-abs (uv.y - puck.y) * 72.0);
    #highp# float axisY = exp (-abs (uv.x - puck.x) * 58.0);

    // Tight physical illumination envelope: core, near halo, wide bloom.
    #highp# float core = exp (-d * d * 68.0);
    #highp# float halo = exp (-d * d * 13.0);
    #highp# float wide = exp (-d * d * 3.8);
    #highp# float amp = (0.10 + energy * 0.42 + vel * 0.06) * breathe;

    #highp# vec3 cyanSlate = vec3 (0.357, 0.643, 0.812); // #5BA4CF
    #highp# vec3 warm = mix (uAccentColor, cyanSlate, 0.30 + 0.16 * sin (uv.x * 3.14159265));
    col += warm * (core * amp * 0.82 + halo * amp * 0.31);
    col += cyanSlate * wide * amp * (0.030 + spectral * 0.042);
    col += warm * (axisX + axisY) * amp * 0.016;
    col += vec3 (0.78, 0.88, 1.0) * core * (0.022 + energy * 0.028);

    gl_FragColor = pixelAlpha * vec4 (col, 1.0);
}
)";
}

//------------------------------------------------------------------------------
// Software fallback: same obsidian glass and puck-centred bloom, no fog.
//------------------------------------------------------------------------------
void MorphPadComponent::drawAuraFallback (juce::Graphics& g, juce::Rectangle<float> pad, juce::Colour accent)
{
    const float px = pad.getX() + springPos.x * pad.getWidth();
    const float py = pad.getBottom() - springPos.y * pad.getHeight();
    const float energy = juce::jlimit (0.0f, 1.0f, reactiveEnergy);
    const float breathe = 0.94f + 0.06f * std::sin (animPhase * 0.55f);
    const float spread = juce::jmax (pad.getWidth(), pad.getHeight());

    juce::ColourGradient glass (juce::Colour (0xff0E1117), pad.getCentreX(), pad.getCentreY(),
                                 juce::Colour (0xff090A0D), pad.getRight(), pad.getBottom(), true);
    g.setGradientFill (glass);
    g.fillRect (pad);

    const juce::Colour bloom = accent.interpolatedWith (juce::Colour (0xff5BA4CF), 0.36f);

    juce::ColourGradient halo (bloom.withAlpha ((0.055f + energy * 0.16f) * breathe), px, py,
                               bloom.withAlpha (0.0f), px + spread * 0.44f, py, true);
    g.setGradientFill (halo);
    g.fillRect (pad);

    juce::ColourGradient core (juce::Colours::white.withAlpha ((0.020f + energy * 0.035f) * breathe), px, py,
                               juce::Colours::transparentWhite, px + spread * 0.14f, py, true);
    g.setGradientFill (core);
    g.fillRect (pad);
}

//==============================================================================
void MorphPadComponent::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    if (scopeCache.isValid())
        g.drawImageAt (scopeCache, 0, 0);

    auto pad = getPadBounds();

    // --------------------------------------------------------------------------
    // Obsidian anodized glass + puck-centred dual-axis spectral illumination.
    // Crisp vector architecture is drawn on top; no fog or horizontal seam.
    // --------------------------------------------------------------------------
    const float morphX = *apvts.getRawParameterValue ("MORPH_X");
    const float morphY = *apvts.getRawParameterValue ("MORPH_Y");
    const float shimmer = *apvts.getRawParameterValue ("SHIMMER_AMT");
    const float spaceMix = *apvts.getRawParameterValue ("AMBIENCE_MIX");

    const juce::Colour warmAmber  (0xffE8A84C);
    const juce::Colour cyanSlate  (0xff5BA4CF);
    juce::Colour accent = juce::Colour (processor.uiAccentArgb.load (std::memory_order_relaxed));
    if (accent.getAlpha() == 0)
        accent = warmAmber;

    // Preset/theme tint: warm amber crosses toward cyan-slate as the harmonic
    // axis opens, with shimmer/space adding the cool shimmer-bloom character.
    juce::Colour themeTint = accent.interpolatedWith (cyanSlate, morphX * 0.48f);
    themeTint = themeTint.interpolatedWith (cyanSlate, shimmer * 0.18f + spaceMix * 0.10f);
    themeTint = themeTint.interpolatedWith (HaloPalette::boneWhite, morphY * 0.08f);

    const auto fillArea = pad.toNearestInt();
    const auto uRect = fillArea.toFloat();

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (pad, 2.0f);
        g.reduceClipRegion (clip);

        bool shaderDrawn = false;
        if (auraShader != nullptr && juce::OpenGLContext::getCurrentContext() != nullptr)
        {
            if (! shaderChecked)
            {
                const auto result = auraShader->checkCompilation (g.getInternalContext());
                shaderChecked = true;
                if (result.failed())
                    auraShader.reset();
            }

            if (auraShader != nullptr)
            {
                const float speed = std::sqrt (springVel.x * springVel.x + springVel.y * springVel.y);
                const float velAmount = juce::jlimit (0.0f, 1.0f, speed * 0.55f);
                uniformState.time.store   (shaderTime, std::memory_order_relaxed);
                uniformState.px.store     (springPos.x, std::memory_order_relaxed);
                uniformState.py.store     (springPos.y, std::memory_order_relaxed);
                uniformState.vel.store    (velAmount + shaderVoices * 0.012f, std::memory_order_relaxed);
                uniformState.energy.store (shaderEnergy, std::memory_order_relaxed);
                uniformState.ar.store     (themeTint.getFloatRed(),   std::memory_order_relaxed);
                uniformState.ag.store     (themeTint.getFloatGreen(), std::memory_order_relaxed);
                uniformState.ab.store     (themeTint.getFloatBlue(),  std::memory_order_relaxed);
                uniformState.x.store      (uRect.getX(), std::memory_order_relaxed);
                uniformState.y.store      (uRect.getY(), std::memory_order_relaxed);
                uniformState.w.store      (juce::jmax (1.0f, uRect.getWidth()),  std::memory_order_relaxed);
                uniformState.h.store      (juce::jmax (1.0f, uRect.getHeight()), std::memory_order_relaxed);

                auraShader->fillRect (g.getInternalContext(), fillArea);
                shaderDrawn = true;
            }
        }

        if (! shaderDrawn)
            drawAuraFallback (g, pad, themeTint);

        // Ultra-fine architectural reticle hairlines (1px, 12% alpha).
        g.setColour (HaloPalette::boneWhite.withAlpha (0.12f));
        for (int i = 1; i < 10; ++i)
        {
            const float fx = pad.getX() + pad.getWidth() * static_cast<float> (i) / 10.0f;
            const float fy = pad.getY() + pad.getHeight() * static_cast<float> (i) / 10.0f;
            g.fillRect (fx, pad.getY(), 1.0f, pad.getHeight());
            g.fillRect (pad.getX(), fy, pad.getWidth(), 1.0f);
        }
        g.setColour (HaloPalette::boneWhite.withAlpha (0.16f));
        g.fillRect (pad.getCentreX(), pad.getY(), 1.0f, pad.getHeight());
        g.fillRect (pad.getX(), pad.getCentreY(), pad.getWidth(), 1.0f);

        // Precision tick marks along both axes.
        g.setColour (HaloPalette::boneWhite.withAlpha (0.12f));
        for (int i = 0; i <= 10; ++i)
        {
            const float t = static_cast<float> (i) / 10.0f;
            const int major = (i % 5 == 0) ? 7 : 4;
            const float x = pad.getX() + pad.getWidth() * t;
            const float y = pad.getY() + pad.getHeight() * t;
            g.drawLine (x, pad.getY(), x, pad.getY() + major, 1.0f);
            g.drawLine (x, pad.getBottom() - major, x, pad.getBottom(), 1.0f);
            g.drawLine (pad.getX(), y, pad.getX() + major, y, 1.0f);
            g.drawLine (pad.getRight() - major, y, pad.getRight(), y, 1.0f);
        }

        // Clean engineering labels, kept clear of the tracking crosshair.
        g.setFont (HaloType::mono (8.0f, true, 0.05f));
        g.setColour (HaloPalette::dimText.withAlpha (0.92f));
        g.drawText ("X // HARMONIC TIMBRE", pad.getX() + 9.0f, pad.getY() + 7.0f, 190.0f, 12.0f,
                    juce::Justification::topLeft);
        g.drawText ("Y // SPATIAL DEPTH", pad.getX() + 9.0f, pad.getBottom() - 19.0f, 180.0f, 12.0f,
                    juce::Justification::bottomLeft);
        g.setColour (HaloPalette::dimText.withAlpha (0.70f));
        g.drawText ("MORPH FIELD // DUAL AXIS", pad.getRight() - 208.0f, pad.getY() + 7.0f, 198.0f, 12.0f,
                    juce::Justification::topRight);
    }

    const float mx = morphX;
    const float my = morphY;

    // Puck position comes from the spring, not straight from the parameter.
    const float px = pad.getX() + springPos.x * pad.getWidth();
    const float py = pad.getBottom() - springPos.y * pad.getHeight();

    // Dynamic corner telemetry (monospace, subtle amber)
    g.setFont (HaloType::mono (9.5f, true, 0.03f));
    g.setColour (HaloPalette::amberGold.withAlpha (0.92f));
    juce::String telemetry = "X: " + juce::String (mx, 2) + " // Y: " + juce::String (my, 2);
    g.drawText (telemetry, 16, 12, 260, 14, juce::Justification::left);

    bool learningX = false, learningY = false;
    int  ccX = -1, ccY = -1;

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (pad, 2.0f);
        g.reduceClipRegion (clip);

        // Tracking crosshair, kept hairline-thin so the field stays readable.
        g.setColour (themeTint.withAlpha (0.12f));
        g.fillRect (pad.getX(), py, pad.getWidth(), 1.0f);
        g.fillRect (px, pad.getY(), 1.0f, pad.getHeight());

        drawVelocityTrail (g);

        // One breathing outer ring only; no radar clutter.
        const float breathe = 0.5f + 0.5f * std::sin (animPhase * 0.9f);
        const float ringR = 21.0f + reactiveEnergy * 8.0f + breathe * 2.0f + liveModAmt * 3.0f;
        g.setColour (themeTint.withAlpha (0.10f + reactiveEnergy * 0.10f + breathe * 0.05f));
        g.drawEllipse (px - ringR, py - ringR, ringR * 2.0f, ringR * 2.0f, 1.0f);

        // Machined anodized puck: brushed core, 1.5px metallic rim, specular.
        const float puckR = 8.6f + reactiveEnergy * 0.8f;
        g.setColour (juce::Colours::black.withAlpha (0.58f));
        g.fillEllipse (px - puckR + 1.8f, py - puckR + 3.0f, puckR * 2.0f, puckR * 2.0f);

        juce::ColourGradient coreGrad (juce::Colour (0xff333A44), px - puckR * 0.45f, py - puckR * 0.55f,
                                       juce::Colour (0xff0A0C10), px + puckR * 0.65f, py + puckR * 0.70f, true);
        g.setGradientFill (coreGrad);
        g.fillEllipse (px - puckR, py - puckR, puckR * 2.0f, puckR * 2.0f);

        g.setColour (juce::Colour (0xff9AA5B4).withAlpha (0.72f));
        g.drawEllipse (px - puckR, py - puckR, puckR * 2.0f, puckR * 2.0f, 1.5f);

        g.setColour (juce::Colour (0xff07090C));
        g.fillEllipse (px - puckR * 0.66f, py - puckR * 0.66f, puckR * 1.32f, puckR * 1.32f);

        juce::Path spec;
        spec.addCentredArc (px, py, puckR * 0.82f, puckR * 0.82f, 0.0f, -2.45f, -0.85f, true);
        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.strokePath (spec, juce::PathStrokeType (0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (themeTint.withAlpha (0.90f));
        g.fillEllipse (px - 2.6f, py - 2.6f, 5.2f, 5.2f);
        g.setColour (juce::Colours::white.withAlpha (0.78f));
        g.fillEllipse (px - 1.05f, py - 1.15f, 1.5f, 1.5f);

        // Four tiny reticle nubs around the machined rim.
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
// Continuous tapered cubic-spline light ribbon over the last 16 frames.
// No bead stamps: one smooth Catmull-Rom centreline with variable-width edges.
//------------------------------------------------------------------------------
void MorphPadComponent::drawVelocityTrail (juce::Graphics& g)
{
    if (trailCount < 2)
        return;

    auto pad = getPadBounds();
    const int count = juce::jmin (trailCount, trailLength);

    auto nodeAt = [this] (int ageFromNewest) -> const TrailNode&
    {
        const int idx = (trailHead - ageFromNewest + trailLength * 2) % trailLength;
        return trailNodes[static_cast<size_t> (idx)];
    };

    std::array<juce::Point<float>, trailLength> newestFirst {};
    std::array<float, trailLength> energyFirst {};

    for (int i = 0; i < count; ++i)
    {
        const auto& n = nodeAt (i);
        newestFirst[static_cast<size_t> (i)] = { pad.getX() + n.pos.x * pad.getWidth(),
                                                 pad.getBottom() - n.pos.y * pad.getHeight() };
        energyFirst[static_cast<size_t> (i)] = n.energy;
    }

    // Oldest -> newest for a natural spline parameterisation.
    std::array<juce::Point<float>, trailLength> pts {};
    std::array<float, trailLength> energies {};
    for (int i = 0; i < count; ++i)
    {
        pts[static_cast<size_t> (i)] = newestFirst[static_cast<size_t> (count - 1 - i)];
        energies[static_cast<size_t> (i)] = energyFirst[static_cast<size_t> (count - 1 - i)];
    }

    auto catmullRom = [] (juce::Point<float> p0, juce::Point<float> p1,
                          juce::Point<float> p2, juce::Point<float> p3, float t)
    {
        auto axis = [] (float a, float b, float c, float d, float u)
        {
            return 0.5f * ((2.0f * b) + (-a + c) * u
                           + (2.0f * a - 5.0f * b + 4.0f * c - d) * u * u
                           + (-a + 3.0f * b - 3.0f * c + d) * u * u * u);
        };
        return juce::Point<float> (axis (p0.x, p1.x, p2.x, p3.x, t),
                                   axis (p0.y, p1.y, p2.y, p3.y, t));
    };

    constexpr int subdivisions = 6;
    std::vector<juce::Point<float>> spline;
    std::vector<float> splineEnergy;
    spline.reserve (static_cast<size_t> ((count - 1) * subdivisions + 1));
    splineEnergy.reserve (spline.capacity());

    for (int i = 0; i < count - 1; ++i)
    {
        const auto& p0 = pts[static_cast<size_t> (juce::jmax (0, i - 1))];
        const auto& p1 = pts[static_cast<size_t> (i)];
        const auto& p2 = pts[static_cast<size_t> (i + 1)];
        const auto& p3 = pts[static_cast<size_t> (juce::jmin (count - 1, i + 2))];

        for (int step = 0; step < subdivisions; ++step)
        {
            const float t = static_cast<float> (step) / static_cast<float> (subdivisions);
            spline.push_back (catmullRom (p0, p1, p2, p3, t));
            const float e0 = energies[static_cast<size_t> (i)];
            const float e1 = energies[static_cast<size_t> (i + 1)];
            splineEnergy.push_back (juce::jlimit (0.0f, 1.0f, e0 + (e1 - e0) * t));
        }
    }
    spline.push_back (pts[static_cast<size_t> (count - 1)]);
    splineEnergy.push_back (energies[static_cast<size_t> (count - 1)]);

    const int n = static_cast<int> (spline.size());
    if (n < 2)
        return;

    auto smoother = [] (float x)
    {
        x = juce::jlimit (0.0f, 1.0f, x);
        return x * x * (3.0f - 2.0f * x);
    };

    auto makeRibbon = [&] (float widthScale)
    {
        juce::Path path;

        auto edgePoint = [&] (int i, int sign) -> juce::Point<float>
        {
            const auto& prev = spline[static_cast<size_t> (juce::jmax (0, i - 1))];
            const auto& next = spline[static_cast<size_t> (juce::jmin (n - 1, i + 1))];
            auto dir = next - prev;
            const float len = dir.getDistanceFromOrigin();
            if (len < 0.0001f)
                dir = { 1.0f, 0.0f };
            else
                dir = dir / len;

            const juce::Point<float> normal { -dir.y, dir.x };
            const float age = static_cast<float> (i) / static_cast<float> (n - 1);
            const float taper = 0.18f + 0.82f * smoother (age);
            const float width = (0.7f + taper * 3.2f + splineEnergy[static_cast<size_t> (i)] * 1.1f) * widthScale;
            return spline[static_cast<size_t> (i)] + normal * (static_cast<float> (sign) * width);
        };

        path.startNewSubPath (edgePoint (0, 1));
        for (int i = 1; i < n; ++i)
            path.lineTo (edgePoint (i, 1));
        for (int i = n - 1; i >= 0; --i)
            path.lineTo (edgePoint (i, -1));
        path.closeSubPath();
        return path;
    };

    const auto& newest = spline[static_cast<size_t> (n - 1)];
    const auto& oldest = spline[static_cast<size_t> (0)];
    if (newest.getDistanceFrom (oldest) < 0.5f)
        return;

    const juce::Colour ribbon = HaloPalette::amberGold.interpolatedWith (
        juce::Colour (0xff5BA4CF), springPos.x * 0.55f);
    const float peak = splineEnergy[static_cast<size_t> (n - 1)];

    auto fillRibbon = [&] (float widthScale, juce::Colour bright, juce::Colour faded)
    {
        juce::ColourGradient grad (bright, newest.x, newest.y, faded, oldest.x, oldest.y, true);
        g.setGradientFill (grad);
        g.fillPath (makeRibbon (widthScale));
    };

    fillRibbon (3.4f, ribbon.withAlpha (0.055f + peak * 0.05f), juce::Colours::transparentBlack);
    fillRibbon (1.7f, ribbon.withAlpha (0.16f + peak * 0.10f), juce::Colours::transparentBlack);
    fillRibbon (0.55f, HaloPalette::boneWhite.withAlpha (0.34f + peak * 0.18f), juce::Colours::transparentWhite);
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

        // The live spectral field owns the grid and edge ticks. The cached
        // glass layer stays clean so nothing doubles up at 60 fps.
        g.setColour (HaloPalette::boneWhite.withAlpha (0.05f));
        g.drawLine (well.getX() + 1.0f, well.getY() + 1.0f, well.getRight() - 1.0f, well.getY() + 1.0f, 1.0f);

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
