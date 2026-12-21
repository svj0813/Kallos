#pragma once
#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "HaloTheme.h"
#include <array>
#include <cmath>
#include <atomic>
#include <memory>

//==============================================================================
// Recessed glass-covered OLED vector scope (X/Y Morph Field).
// The puck follows MORPH_X / MORPH_Y through a critically damped spring, so
// dragging and automation both feel weighted. A 16-point ring buffer feeds a
// continuous tapered spline ribbon behind the machined puck.
//==============================================================================
class MorphPadComponent : public juce::Component
{
public:
    explicit MorphPadComponent (HaloEngineAudioProcessor& proc);

    void resized() override;
    void paint (juce::Graphics&) override;

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

    // Called from the editor's 60 Hz timer.
    void tickAnimation (float audioLevel, float modWheel, float expression);

private:
    static constexpr int   trailLength  = 16;
    static constexpr float tickSeconds  = 1.0f / 60.0f;
    static constexpr float springOmega  = 26.0f;   // rad/s, responsiveness
    static constexpr float springZeta   = 0.82f;   // < 1 = a little spring overshoot

    struct TrailNode
    {
        juce::Point<float> pos;
        float energy = 0.0f;
    };

    juce::Rectangle<float> getPadBounds() const;

    void rebuildScopeCache();
    void showAxisContextMenu();
    void updateFromMouse (const juce::MouseEvent& e);
    void stepSpring (float targetX, float targetY);
    void pushTrailPoint();
    void drawVelocityTrail (juce::Graphics& g);
    void drawAuraFallback (juce::Graphics& g, juce::Rectangle<float> pad, juce::Colour accent);
    bool drawShaderAura (juce::Graphics& g, juce::Rectangle<float> pad, juce::Colour accent);
    static juce::String getAuraFragmentShader();

    HaloEngineAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;

    juce::Image scopeCache;

    // Normalised (0..1) spring state, independent of the pad size.
    juce::Point<float> springPos { 0.42f, 0.66f };
    juce::Point<float> springVel { 0.0f, 0.0f };
    bool springPrimed = false;

    std::array<TrailNode, trailLength> trailNodes {};
    int trailHead  = 0;   // index of the newest node
    int trailCount = 0;

    float animPhase     = 0.0f;
    float reactiveEnergy = 0.0f;
    float liveModAmt     = 0.0f;
    float liveExprAmt    = 1.0f;
    bool  isDragging     = false;

    // GLSL aura shader (compiled lazily on first GL paint; falls back if unavailable).
    std::unique_ptr<juce::OpenGLGraphicsContextCustomShader> auraShader;
    bool shaderChecked = false;
    float shaderTime      = 0.0f;
    float shaderEnergy    = 0.0f;
    float shaderVoices    = 0.0f;
    juce::Colour shaderAccent { 0xffE5A93C };

    // Uniform state mirrored from the UI/GL threads for the GL activation callback.
    struct ShaderUniformState
    {
        std::atomic<float> time { 0.0f }, px { 0.5f }, py { 0.5f }, vel { 0.0f }, energy { 0.0f };
        std::atomic<float> ar { 0.90f }, ag { 0.66f }, ab { 0.24f };
        std::atomic<float> x { 0.0f }, y { 0.0f }, w { 1.0f }, h { 1.0f };
    };
    ShaderUniformState uniformState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphPadComponent)
};
