#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <random>

namespace
{
constexpr float kPerformanceGlideSec = 0.65f; // slow orchestral swell for drone / swell envelopes
constexpr float kDroneBankGlideSec = 1.15f;    // 1.15 s lush key / octave voice-bank crossfade
constexpr float kPresetTransitionSec = 0.82f;  // 820 ms prolonged S-curve master bloom
constexpr float kPresetRampSec       = 0.95f;  // 950 ms preset parameter glide
constexpr float kMasterHeadroomGain = 0.354813f; // -9 dB summing-bus headroom before master limiter
// -0.3 dBTP sample-peak ceiling. Unity below the knee, soft tanh approach above.
constexpr float kSafetyCeiling = 0.96593273f;
constexpr float kSafetyKnee    = 0.50f;
constexpr std::array<const char*, 6> kVoiceMixIds {{ "VOICE_SUB", "VOICE_ROOT", "VOICE_FIFTH", "VOICE_OCT", "VOICE_NINTH", "VOICE_HIGH" }};
// Upper partials are deliberately restrained for warm tape / felt-piano tone.
constexpr std::array<float, 6> kVoiceMixGains {{ 0.17f, 0.38f, 0.38f, 0.42f, 0.24f, 0.20f }};

inline float smoothstep01 (float x) noexcept
{
    x = juce::jlimit (0.0f, 1.0f, x);
    return x * x * (3.0f - 2.0f * x);
}

// Soft playing stays present but intimate; the top of the controller opens the instrument.
inline float expressionLoudness (float x) noexcept
{
    return std::pow (juce::jlimit (0.0f, 1.0f, x), 1.30f);
}

inline float expressionTone (float x) noexcept
{
    return std::pow (juce::jlimit (0.0f, 1.0f, x), 0.60f);
}

inline float expressionShimmer (float x) noexcept
{
    return std::pow (juce::jlimit (0.0f, 1.0f, x), 1.75f);
}

inline float velocityLevel (float v) noexcept
{
    return std::pow (juce::jlimit (0.001f, 1.0f, v), 0.70f);
}

inline float velocityOpen (float v) noexcept
{
    return std::pow (juce::jlimit (0.0f, 1.0f, v), 1.55f);
}

inline float warmSaturate (float x) noexcept
{
    const float x2 = x * x;
    return x * (1.0f - (0.15f * x2) / (1.0f + 0.30f * x2));
}

inline void addConstantPower (float osc, float pan, float gain, float& l, float& r) noexcept
{
    // Fast constant-power approximation (accurate to < 0.01 dB, zero trig calls)
    const float x = juce::jlimit (-1.0f, 1.0f, pan);
    const float g = osc * gain;
    const float lGain = 0.70710678f - 0.5f * x - 0.20710678f * x * x;
    const float rGain = 0.70710678f + 0.5f * x - 0.20710678f * x * x;
    l += g * lGain;
    r += g * rGain;
}

// Final output protection: completely transparent below the knee, then a
// continuous-tangent tanh shoulder that asymptotes at -0.3 dBTP.
inline float softKneeSafetyLimit (float x) noexcept
{
    const float ax = std::abs (x);
    if (ax <= kSafetyKnee)
        return x;

    const float range = kSafetyCeiling - kSafetyKnee;
    const float limited = kSafetyKnee + range * std::tanh ((ax - kSafetyKnee) / range);
    return std::copysign (limited, x);
}

// Linear downsampling helper: reconstruct the continuous host input at a
// fractional position (host samples, relative to the current block) using linear
// interpolation. Used to feed the locked 24 kHz engine from the host buffer.
// Data-independent, no allocation.
inline float readInputLinear (const float* src, double relPos, int numSamples) noexcept
{
    if (src == nullptr || numSamples <= 1)
        return 0.0f;
    const double p = juce::jlimit (0.0, static_cast<double> (numSamples - 1), relPos);
    const int i0 = static_cast<int> (std::floor (p));
    const int i1 = juce::jmin (numSamples - 1, i0 + 1);
    const float frac = static_cast<float> (p - static_cast<double> (i0));
    return src[static_cast<size_t> (i0)] * (1.0f - frac) + src[static_cast<size_t> (i1)] * frac;
}
}

KallosAudioProcessor::KallosAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    std::mt19937 rng (42);
    std::uniform_real_distribution<double> dist (0.0, 1.0);

    for (auto& bank : droneBanks)
    {
        for (size_t v = 0; v < numVoices; ++v)
        {
            bank.subPhases[v] = dist (rng);
            for (size_t u = 0; u < unisonCount; ++u)
            {
                bank.phasesA[v][u] = dist (rng);
                bank.phasesB[v][u] = dist (rng);
            }
        }
    }

    for (auto& mv : midiVoices)
    {
        mv.subPhase = dist (rng);
        for (size_t u = 0; u < unisonCount; ++u)
        {
            mv.phasesA[u] = dist (rng);
            mv.phasesB[u] = dist (rng);
        }
    }

    for (size_t i = 0; i < static_cast<size_t> (numLearnableParams); ++i)
    {
        midiCCBindings[i].store (-1, std::memory_order_relaxed);
        ccUpdateValue[i].store (0.0f, std::memory_order_relaxed);
        ccUpdatePending[i].store (false, std::memory_order_relaxed);
        learnableParams[i] = apvts.getParameter (learnableParamIds[i]);
    }

    startTimerHz (60);
}

KallosAudioProcessor::~KallosAudioProcessor()
{
    stopTimer();
}

int KallosAudioProcessor::getLearnableParamIndex (const juce::String& paramID) noexcept
{
    for (int i = 0; i < numLearnableParams; ++i)
        if (paramID == learnableParamIds[static_cast<size_t> (i)])
            return i;
    return -1;
}

void KallosAudioProcessor::startMidiLearn (const juce::String& paramID)
{
    int idx = getLearnableParamIndex (paramID);
    if (idx >= 0)
        learningParamIndex.store (idx, std::memory_order_release);
}

void KallosAudioProcessor::cancelMidiLearn()
{
    learningParamIndex.store (-1, std::memory_order_release);
}

void KallosAudioProcessor::clearMidiCC (const juce::String& paramID)
{
    int idx = getLearnableParamIndex (paramID);
    if (idx >= 0)
    {
        midiCCBindings[static_cast<size_t> (idx)].store (-1, std::memory_order_release);
        ccUpdatePending[static_cast<size_t> (idx)].store (false, std::memory_order_release);
        int expected = idx;
        learningParamIndex.compare_exchange_strong (expected, -1, std::memory_order_acq_rel);
    }
}

int KallosAudioProcessor::getMidiCCForParam (const juce::String& paramID) const
{
    int idx = getLearnableParamIndex (paramID);
    if (idx >= 0)
        return midiCCBindings[static_cast<size_t> (idx)].load (std::memory_order_acquire);
    return -1;
}

bool KallosAudioProcessor::isLearningParam (const juce::String& paramID) const
{
    int idx = getLearnableParamIndex (paramID);
    return idx >= 0 && learningParamIndex.load (std::memory_order_acquire) == idx;
}

bool KallosAudioProcessor::isAnyMidiLearnActive() const
{
    return learningParamIndex.load (std::memory_order_acquire) >= 0;
}

void KallosAudioProcessor::timerCallback()
{
    for (size_t i = 0; i < static_cast<size_t> (numLearnableParams); ++i)
    {
        if (ccUpdatePending[i].exchange (false, std::memory_order_acq_rel))
        {
            float normVal = ccUpdateValue[i].load (std::memory_order_acquire);
            if (learnableParams[i] != nullptr)
                learnableParams[i]->setValueNotifyingHost (normVal);
        }
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout KallosAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("MASTER_VOL", "Master Volume", 0.0f, 1.5f, 0.85f));

    juce::StringArray keys { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("DRONE_KEY", "Drone Key", keys, 0));
    params.push_back (std::make_unique<juce::AudioParameterInt>    ("DRONE_OCTAVE", "Drone Octave", 0, 2, 1));
    params.push_back (std::make_unique<juce::AudioParameterBool>   ("DRONE_ON", "Drone Active", true));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("DRONE_LEVEL", "Drone Level", 0.0f, 1.0f, 0.72f));

    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("MORPH_X", "Texture Morph X", 0.0f, 1.0f, 0.42f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("MORPH_Y", "Brightness Morph Y", 0.0f, 1.0f, 0.66f));

    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("SHIMMER_AMT", "Shimmer Octave", 0.0f, 1.0f, 0.62f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("AMBIENCE_DECAY", "Space Decay", 0.0f, 1.0f, 0.86f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("AUTO_DUCK", "Band Auto-Duck", 0.0f, 1.0f, 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("AMBIENCE_MIX", "Ambience Mix", 0.0f, 1.0f, 0.58f));

    params.push_back (std::make_unique<juce::AudioParameterBool>   ("PRAYER_MACRO", "Prayer / Transition", false));
    params.push_back (std::make_unique<juce::AudioParameterBool>   ("KEY_DETECT_ON", "Smart Key Assist", true));

    // Ambient Arp / Chord Engine (scale-locked to KEY)
    juce::StringArray arpModes { "OFF", "CHORD STRUM", "UP", "DOWN", "UP/DOWN", "AMBIENT CASCADE" };
    juce::StringArray arpRates { "1/4", "1/8", "1/8D", "1/16" };
    juce::StringArray arpVoices { "OCTAVES", "OPEN 5THS", "SUS2 / ADD9" };
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("ARP_MODE", "Arp Mode", arpModes, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("ARP_RATE", "Arp Rate", arpRates, 1));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("ARP_VOICING", "Arp Voicing", arpVoices, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("ARP_STRUM_MS", "Arp Strum / Humanize", 0.0f, 80.0f, 18.0f));

    // Phase 1: Supermassive FDN Space Parameters
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("SPACE_WARP", "Cloud Warp", 0.0f, 1.0f, 0.74f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("SPACE_MOD",  "Tank Mod",   0.0f, 1.0f, 0.55f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("SPACE_DAMP", "Air Damp",   0.0f, 1.0f, 0.32f));

    // Phase 2: Serum/Vital Dual Wavetable + Warp + Organic Air
    juce::StringArray wtNames { "ANALOG SAW-TRI", "VOCAL CHOIR", "GLASS BELL", "PWM ENSEMBLE", "BOWED STRINGS" };
    juce::StringArray warpModes { "OFF", "PHASE BEND", "HARD SYNC", "FM (B -> A)" };

    params.push_back (std::make_unique<juce::AudioParameterChoice> ("OSC_A_TABLE", "Osc A Table", wtNames, 2));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("OSC_A_POS",   "Osc A Position", 0.0f, 1.0f, 0.45f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("OSC_A_WARP_MODE", "Osc A Warp Mode", warpModes, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("OSC_A_WARP",  "Osc A Warp",  0.0f, 1.0f, 0.22f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("OSC_A_LEVEL", "Osc A Level", 0.0f, 1.0f, 0.85f));

    params.push_back (std::make_unique<juce::AudioParameterChoice> ("OSC_B_TABLE", "Osc B Table", wtNames, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("OSC_B_POS",   "Osc B Position", 0.0f, 1.0f, 0.55f));
    params.push_back (std::make_unique<juce::AudioParameterInt>    ("OSC_B_OCT",   "Osc B Octave", -1, 2, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("OSC_B_LEVEL", "Osc B Level", 0.0f, 1.0f, 0.76f));

    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("AIR_NOISE",   "Organic Air", 0.0f, 1.0f, 0.14f));

    // Phase 3: ZDF Multi-Mode Filter + ENV 2 + LFO 1 & LFO 2 Modulation Matrix
    juce::StringArray filterModes { "LP 24dB LADDER", "LP 12dB OB-6", "BP FORMANT", "NOTCH PHASER" };
    juce::StringArray lfoShapes   { "SINE", "TRIANGLE", "WANDER" };

    params.push_back (std::make_unique<juce::AudioParameterChoice> ("FILTER_MODE", "Filter Mode", filterModes, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("FILTER_ENV_AMT", "Filter Env 2", -1.0f, 1.0f, 0.35f));

    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("ENV2_ATTACK",  "Env2 Attack",  0.01f, 3.0f, 0.65f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("ENV2_DECAY",   "Env2 Decay",   0.05f, 4.0f, 1.40f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("ENV2_SUSTAIN", "Env2 Sustain", 0.0f,  1.0f, 0.55f));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("ENV2_RELEASE", "Env2 Release", 0.05f, 4.0f, 1.50f));

    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("LFO1_RATE",    "LFO 1 Rate",   0.05f, 8.0f, 0.35f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("LFO1_SHAPE",   "LFO 1 Shape",  lfoShapes, 2));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("LFO1_WT_AMT",  "LFO 1 -> WT",  0.0f,  1.0f, 0.28f));

    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("LFO2_RATE",    "LFO 2 Rate",   0.05f, 8.0f, 0.18f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("LFO2_SHAPE",   "LFO 2 Shape",  lfoShapes, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("LFO2_CUT_AMT", "LFO 2 -> Cut", 0.0f,  1.0f, 0.22f));

    // 6-Voice Harmonic Mixer & Global Synth Controls
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("VOICE_SUB",   "Sub Octave",  0.0f, 1.0f, 0.80f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("VOICE_ROOT",  "Root Voice",  0.0f, 1.0f, 0.85f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("VOICE_FIFTH", "Fifth Voice", 0.0f, 1.0f, 0.52f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("VOICE_OCT",   "Octave Voice",0.0f, 1.0f, 0.48f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("VOICE_NINTH", "Ninth Voice", 0.0f, 1.0f, 0.22f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("VOICE_HIGH",  "High Fifth",  0.0f, 1.0f, 0.14f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("SYNTH_DETUNE", "Unison Detune", 0.0f, 1.0f, 0.42f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("SYNTH_WIDTH",  "Stereo Width",  0.0f, 1.0f, 0.90f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("SYNTH_RES",    "Filter Res",    0.0f, 1.0f, 0.24f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("SYNTH_DRIVE",  "Analog Drive",  0.0f, 1.0f, 0.25f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("SYNTH_GLIDE",  "Key Glide",     0.05f, 2.5f, 0.85f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("SYNTH_ATTACK", "MIDI Attack",   0.01f, 2.0f, 0.32f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("SYNTH_RELEASE","MIDI Release",  0.05f, 4.0f, 1.45f));

    return { params.begin(), params.end() };
}

const juce::String KallosAudioProcessor::getName() const { return JucePlugin_Name; }
bool KallosAudioProcessor::acceptsMidi() const { return true; }
bool KallosAudioProcessor::producesMidi() const { return false; }
bool KallosAudioProcessor::isMidiEffect() const { return false; }
double KallosAudioProcessor::getTailLengthSeconds() const { return 6.0; }

int KallosAudioProcessor::getNumPrograms() { return 1; }
int KallosAudioProcessor::getCurrentProgram() { return 0; }
void KallosAudioProcessor::setCurrentProgram (int) {}
const juce::String KallosAudioProcessor::getProgramName (int) { return {}; }
void KallosAudioProcessor::changeProgramName (int, const juce::String&) {}

void KallosAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate; // host rate; only used for the engine->host resampler

    // Pre-allocate the engine->host resampler ring. Needs to hold one host block
    // of internal samples plus the 32-sample engine chunk lookahead, so the
    // write/read lead never wraps over unread data. Allocated once here, never
    // on the audio thread.
    ringCapacity = juce::jmax (2048, static_cast<int> (samplesPerBlock) * 2 + kEngineBlockSize + 128);
    internalRingL.assign (static_cast<size_t> (ringCapacity), 0.0f);
    internalRingR.assign (static_cast<size_t> (ringCapacity), 0.0f);
    resamplerPosition = 0.0;
    engineWriteIndex = 0;

    // The DSP engine runs at a locked 24 kHz regardless of the host sample rate.
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = kEngineSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (kEngineBlockSize);
    spec.numChannels = 1;

    for (auto& mv : midiVoices)
    {
        mv.env1Amp.prepare (kEngineSampleRate);
        mv.env2Mod.prepare (kEngineSampleRate);
    }

    lfo1.prepare (kEngineSampleRate);
    lfo2.prepare (kEngineSampleRate);
    mainMultiFilter.prepare (kEngineSampleRate);

    dcBlockL.prepare (spec);
    dcBlockR.prepare (spec);
    dcBlockL.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    dcBlockR.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    dcBlockL.setCutoffFrequency (32.0f);
    dcBlockR.setCutoffFrequency (32.0f);

    masterGlueLpL.prepare (spec);
    masterGlueLpR.prepare (spec);
    masterGlueLpL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    masterGlueLpR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    masterGlueLpL.setCutoffFrequency (8200.0f);
    masterGlueLpR.setCutoffFrequency (8200.0f);
    // 1/sqrt(2) is a Butterworth 12 dB/oct rolloff with no resonant peak.
    masterGlueLpL.setResonance (0.70710678f);
    masterGlueLpR.setResonance (0.70710678f);
    analogBodyStateL = 0.0f;
    analogBodyStateR = 0.0f;
    masterHighStateL = 0.0f;
    masterHighStateR = 0.0f;
    oscSideLow = 0.0f;

    int chorusSize = static_cast<int> (kEngineSampleRate * 0.05) + 16;
    chorusBufL.assign (static_cast<size_t> (chorusSize), 0.0f);
    chorusBufR.assign (static_cast<size_t> (chorusSize), 0.0f);
    chorusWriteIdx = 0;

    organicAir.prepare (kEngineSampleRate);
    supermassiveTank.prepare (kEngineSampleRate);
    arpEngine.prepare (kEngineSampleRate);

    // Per-sample linear ramps. Long enough that macro moves and preset loads
    // do not staircase the filter, the tank, or the drone level.
    // Preset-load glides: 150-250 ms so a full patch change blooms instead of snapping.
    droneLevelSmoothed.reset (kEngineSampleRate, kPresetRampSec);
    droneLevelSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("DRONE_LEVEL"));
    morphXSmoothed.reset (kEngineSampleRate, 0.20);
    morphXSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("MORPH_X"));
    morphYSmoothed.reset (kEngineSampleRate, kPresetRampSec);
    morphYSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("MORPH_Y"));

    masterVolSmoothed.reset (kEngineSampleRate, 0.18);
    masterVolSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("MASTER_VOL"));
    wetMixSmoothed.reset (kEngineSampleRate, kPresetRampSec);
    wetMixSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("AMBIENCE_MIX"));
    shimmerSmoothed.reset (kEngineSampleRate, kPresetRampSec);
    shimmerSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SHIMMER_AMT"));
    decaySmoothed.reset (kEngineSampleRate, kPresetRampSec);
    decaySmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("AMBIENCE_DECAY"));
    spaceWarpSmoothed.reset (kEngineSampleRate, kPresetRampSec);
    spaceWarpSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SPACE_WARP"));
    spaceModSmoothed.reset (kEngineSampleRate, 0.20);
    spaceModSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SPACE_MOD"));
    spaceDampSmoothed.reset (kEngineSampleRate, 0.20);
    spaceDampSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SPACE_DAMP"));
    airNoiseSmoothed.reset (kEngineSampleRate, 0.18);
    airNoiseSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("AIR_NOISE"));

    oscAPosSmoothed.reset (kEngineSampleRate, kPresetRampSec);
    oscAPosSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("OSC_A_POS"));
    oscBPosSmoothed.reset (kEngineSampleRate, kPresetRampSec);
    oscBPosSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("OSC_B_POS"));
    oscALevelSmoothed.reset (kEngineSampleRate, 0.16);
    oscALevelSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("OSC_A_LEVEL"));
    oscBLevelSmoothed.reset (kEngineSampleRate, 0.16);
    oscBLevelSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("OSC_B_LEVEL"));
    detuneSmoothed.reset (kEngineSampleRate, 0.18);
    detuneSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SYNTH_DETUNE"));
    stereoWidthSmoothed.reset (kEngineSampleRate, 0.18);
    stereoWidthSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SYNTH_WIDTH"));
    filterResSmoothed.reset (kEngineSampleRate, 0.18);
    filterResSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SYNTH_RES"));
    warmDriveSmoothed.reset (kEngineSampleRate, 0.18);
    warmDriveSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("SYNTH_DRIVE"));

    modWheelSmoothed.reset (kEngineSampleRate, 0.06);
    modWheelSmoothed.setCurrentAndTargetValue (modWheelTarget);
    expressionSmoothed.reset (kEngineSampleRate, 0.06);
    expressionSmoothed.setCurrentAndTargetValue (expressionTarget);
    oscAWarpSmoothed.reset (kEngineSampleRate, 0.18);
    oscAWarpSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("OSC_A_WARP"));
    filterEnvAmtSmoothed.reset (kEngineSampleRate, 0.18);
    filterEnvAmtSmoothed.setCurrentAndTargetValue (*apvts.getRawParameterValue ("FILTER_ENV_AMT"));
    for (size_t i = 0; i < numVoices; ++i)
    {
        voiceLevelSmoothed[i].reset (kEngineSampleRate, kPresetRampSec);
        voiceLevelSmoothed[i].setCurrentAndTargetValue (*apvts.getRawParameterValue (kVoiceMixIds[i]));
    }

    dronePowerEnv = (*apvts.getRawParameterValue ("DRONE_ON") > 0.5f) ? 1.0f : 0.0f;
    swellEnv = (*apvts.getRawParameterValue ("PRAYER_MACRO") > 0.5f) ? 1.0f : 0.0f;

    detectBuffer.assign (2048, 0.0f);
    detectWritePos = 0;

    int initialKey = static_cast<int> (*apvts.getRawParameterValue ("DRONE_KEY"));
    int initialOct = static_cast<int> (*apvts.getRawParameterValue ("DRONE_OCTAVE"));
    updateDroneFrequencies (initialKey, true);
    lastKeyIndex = initialKey + initialOct * 12;
}

void KallosAudioProcessor::releaseResources() {}

bool KallosAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void KallosAudioProcessor::updateDroneFrequencies (int keyIndex, bool snapImmediately)
{
    int octShift = static_cast<int> (*apvts.getRawParameterValue ("DRONE_OCTAVE"));
    static constexpr double baseRoots[3] { 36.0, 48.0, 60.0 }; // C2 (LOW), C3 (MID), C4 (HIGH)
    double rootMidi = baseRoots[juce::jlimit (0, 2, octShift)] + static_cast<double> (keyIndex);
    float rootHz = static_cast<float> (440.0 * std::pow (2.0, (rootMidi - 69.0) / 12.0));

    std::array<float, numVoices> targetFreqs {
        rootHz * 0.5f,
        rootHz * 1.0f,
        rootHz * 1.4983f,
        rootHz * 2.0f,
        rootHz * 2.2449f,
        rootHz * 2.9966f
    };

    if (snapImmediately)
    {
        for (size_t b = 0; b < numDroneBanks; ++b)
        {
            droneBanks[b].freqs = targetFreqs;
            droneBanks[b].targetFreqs = targetFreqs;
            droneBanks[b].env = (b == 0) ? 1.0f : 0.0f;
            droneBanks[b].targetEnv = (b == 0) ? 1.0f : 0.0f;
        }
        activeDroneBank = 0;
        return;
    }

    // Retire every bank, then bloom the quietest one at the new pitch.
    // A near-silent bank takes the new pitch immediately; a bank that is still
    // audible glides there over the same ~1s exponential used for the crossfade.
    size_t nextBank = 0;
    float lowestEnv = 10.0f;
    for (size_t b = 0; b < numDroneBanks; ++b)
    {
        droneBanks[b].targetEnv = 0.0f;
        if (b != activeDroneBank && droneBanks[b].env < lowestEnv)
        {
            lowestEnv = droneBanks[b].env;
            nextBank = b;
        }
    }

    activeDroneBank = nextBank;
    droneBanks[activeDroneBank].targetFreqs = targetFreqs;
    if (droneBanks[activeDroneBank].env < 0.02f)
        droneBanks[activeDroneBank].freqs = targetFreqs;
    droneBanks[activeDroneBank].targetEnv = 1.0f;
}

void KallosAudioProcessor::analyzeIncomingPitch()
{
    const int N = static_cast<int> (detectBuffer.size());
    float energy = 0.0f;
    for (float s : detectBuffer)
        energy += s * s;

    if (energy / static_cast<float> (N) < 0.0004f)
        return;

    int minLag = static_cast<int> (kEngineSampleRate / 600.0);
    int maxLag = static_cast<int> (kEngineSampleRate / 75.0);
    maxLag = juce::jmin (maxLag, N / 2);

    float bestCorr = 0.0f;
    int bestLag = -1;

    for (int lag = minLag; lag <= maxLag; lag += 2)
    {
        float corr = 0.0f;
        for (int i = 0; i < N - maxLag; i += 4)
            corr += detectBuffer[static_cast<size_t> (i)] * detectBuffer[static_cast<size_t> (i + lag)];

        if (corr > bestCorr)
        {
            bestCorr = corr;
            bestLag = lag;
        }
    }

    if (bestLag > 0)
    {
        int refineStart = juce::jmax (minLag, bestLag - 2);
        int refineEnd   = juce::jmin (maxLag, bestLag + 2);
        for (int lag = refineStart; lag <= refineEnd; ++lag)
        {
            float corr = 0.0f;
            for (int i = 0; i < N - maxLag; i += 2)
                corr += detectBuffer[static_cast<size_t> (i)] * detectBuffer[static_cast<size_t> (i + lag)];

            if (corr > bestCorr)
            {
                bestCorr = corr;
                bestLag = lag;
            }
        }
    }

    if (bestLag > 0)
    {
        double detectedHz = kEngineSampleRate / static_cast<double> (bestLag);
        double midiNote = 69.0 + 12.0 * std::log2 (detectedHz / 440.0);
        int noteClass = (static_cast<int> (std::round (midiNote)) % 12 + 12) % 12;

        if (noteClass == candidateKey)
        {
            candidateConfirmCount++;
            if (candidateConfirmCount >= 24)
                suggestedKeyIndex.store (noteClass, std::memory_order_relaxed);
        }
        else
        {
            candidateKey = noteClass;
            candidateConfirmCount = 1;
        }
    }
}

void KallosAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, numSamples);

    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);

    // Scale-locked Ambient Arp / Chord Engine (sample-accurate, pre-voice allocation).
    // Host PPQ sync when available, else 120 BPM internal fallback clock.
    AmbientArpEngine::Settings arpSettings;
    arpSettings.mode = static_cast<int> (*apvts.getRawParameterValue ("ARP_MODE"));
    arpSettings.rate = static_cast<int> (*apvts.getRawParameterValue ("ARP_RATE"));
    arpSettings.voicing = static_cast<int> (*apvts.getRawParameterValue ("ARP_VOICING"));
    arpSettings.strumMs = *apvts.getRawParameterValue ("ARP_STRUM_MS");
    arpSettings.keyIndex = static_cast<int> (*apvts.getRawParameterValue ("DRONE_KEY"));
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) arpSettings.bpm = *bpm;
            arpSettings.hostPlaying = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) { arpSettings.ppqPosition = *ppq; arpSettings.hasPpq = arpSettings.hostPlaying; }
        }
    }
    if (! arpSettings.hasPpq) { arpSettings.bpm = 120.0; arpSettings.ppqPosition = 0.0; }

    // Standalone / Drone-driven Arp & Chord Voicing trigger:
    // When DRONE_ON is enabled and ARP_MODE != OFF, feed the selected DRONE_KEY + DRONE_OCTAVE
    // root note into AmbientArpEngine so ARP, RATE, and VOICING (OCTAVES / OPEN 5THS / SUS2)
    // play live even without an external MIDI keyboard.
    static int sDroneArpNote = -1;
    const bool droneOnNow = (*apvts.getRawParameterValue ("DRONE_ON") > 0.5f);
    const int droneOctNow = static_cast<int> (*apvts.getRawParameterValue ("DRONE_OCTAVE"));
    const int targetDroneMidi = juce::jlimit (24, 96, 36 + droneOctNow * 12 + arpSettings.keyIndex);
    const bool wantDroneArp = droneOnNow && (arpSettings.mode != AmbientArpEngine::off);

    if (wantDroneArp)
    {
        if (sDroneArpNote != targetDroneMidi)
        {
            if (sDroneArpNote >= 0)
                midiMessages.addEvent (juce::MidiMessage::noteOff (1, sDroneArpNote), 0);
            midiMessages.addEvent (juce::MidiMessage::noteOn (1, targetDroneMidi, (juce::uint8) 96), 0);
            sDroneArpNote = targetDroneMidi;
        }
    }
    else if (sDroneArpNote >= 0)
    {
        midiMessages.addEvent (juce::MidiMessage::noteOff (1, sDroneArpNote), 0);
        sDroneArpNote = -1;
    }

    juce::MidiBuffer arpProcessed;
    arpEngine.process (midiMessages, arpProcessed, numSamples, arpSettings);
    midiMessages.swapWith (arpProcessed);

    if (presetTransitionRequested.exchange (false, std::memory_order_acq_rel))
    {
        transitionTotalSamples = juce::jmax (1, static_cast<int> (currentSampleRate * kPresetTransitionSec));
        transitionSamplesRemaining = transitionTotalSamples;
        rearmPresetSmoothers();
    }

    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            int note = msg.getNoteNumber();
            size_t slot = 0;
            float lowestEnv = 10.0f;
            for (size_t v = 0; v < maxMidiVoices; ++v)
            {
                if (! midiVoices[v].env1Amp.isActive())
                {
                    slot = v;
                    break;
                }
                if (midiVoices[v].env1Amp.getValue() < lowestEnv)
                {
                    lowestEnv = midiVoices[v].env1Amp.getValue();
                    slot = v;
                }
            }
            auto& mv = midiVoices[slot];
            mv.midiNote = note;
            mv.freq = static_cast<float> (440.0 * std::pow (2.0, (note - 69.0) / 12.0));
            mv.velocity = juce::jlimit (0.001f, 1.0f, msg.getFloatVelocity());
            mv.env1Amp.noteOn();
            mv.env2Mod.noteOn();
        }
        else if (msg.isNoteOff())
        {
            int note = msg.getNoteNumber();
            for (auto& mv : midiVoices)
            {
                if (mv.env1Amp.isActive() && mv.midiNote == note)
                {
                    mv.env1Amp.noteOff();
                    mv.env2Mod.noteOff();
                }
            }
        }
        else if (msg.isAllNotesOff())
        {
            for (auto& mv : midiVoices)
            {
                mv.env1Amp.noteOff();
                mv.env2Mod.noteOff();
            }
        }
        else if (msg.isController())
        {
            const int ccNum = msg.getControllerNumber();
            const float normVal = juce::jlimit (0.0f, 1.0f, static_cast<float> (msg.getControllerValue()) / 127.0f);

            if (ccNum >= 0 && ccNum <= 119)
            {
                int learnIdx = learningParamIndex.load (std::memory_order_acquire);
                if (learnIdx >= 0 && learnIdx < numLearnableParams)
                {
                    if (learningParamIndex.compare_exchange_strong (learnIdx, -1, std::memory_order_acq_rel))
                        midiCCBindings[static_cast<size_t> (learnIdx)].store (ccNum, std::memory_order_release);
                }

                bool matchedLearned = false;
                for (int i = 0; i < numLearnableParams; ++i)
                {
                    if (midiCCBindings[static_cast<size_t> (i)].load (std::memory_order_relaxed) == ccNum)
                    {
                        ccUpdateValue[static_cast<size_t> (i)].store (normVal, std::memory_order_release);
                        ccUpdatePending[static_cast<size_t> (i)].store (true, std::memory_order_release);
                        matchedLearned = true;
                    }
                }

                if (! matchedLearned)
                {
                    if (ccNum == 1)
                    {
                        modWheelTarget = normVal;
                        liveModWheel.store (normVal, std::memory_order_relaxed);
                    }
                    else if (ccNum == 11)
                    {
                        expressionTarget = normVal;
                        liveExpression.store (normVal, std::memory_order_relaxed);
                    }
                }
            }
        }
    }

    auto readStageParam = [&] (int idx, const char* paramId) -> float
    {
        const auto sIdx = static_cast<size_t> (idx);
        if (ccUpdatePending[sIdx].load (std::memory_order_acquire) && learnableParams[sIdx] != nullptr)
            return learnableParams[sIdx]->convertFrom0to1 (ccUpdateValue[sIdx].load (std::memory_order_acquire));
        return *apvts.getRawParameterValue (paramId);
    };

    int   keyIndex    = static_cast<int> (*apvts.getRawParameterValue ("DRONE_KEY"));
    bool  droneActive = *apvts.getRawParameterValue ("DRONE_ON") > 0.5f;
    float masterVol   = readStageParam (0, "MASTER_VOL");
    float droneLevel  = readStageParam (1, "DRONE_LEVEL");
    float shimmerAmt  = readStageParam (2, "SHIMMER_AMT");
    float decayAmt    = readStageParam (3, "AMBIENCE_DECAY");
    float ambMix      = readStageParam (4, "AMBIENCE_MIX");
    float spaceWarp   = readStageParam (5, "SPACE_WARP");
    float spaceMod    = readStageParam (6, "SPACE_MOD");
    float spaceDamp   = readStageParam (7, "SPACE_DAMP");
    float morphX      = readStageParam (8, "MORPH_X");
    float morphY      = readStageParam (9, "MORPH_Y");
    float airNoiseAmt = readStageParam (10, "AIR_NOISE");
    float autoDuck    = *apvts.getRawParameterValue ("AUTO_DUCK");
    bool  prayerOn    = *apvts.getRawParameterValue ("PRAYER_MACRO") > 0.5f;
    bool  detectOn    = *apvts.getRawParameterValue ("KEY_DETECT_ON") > 0.5f;

    int   oscATable    = static_cast<int> (*apvts.getRawParameterValue ("OSC_A_TABLE"));
    float oscAPosBase  = *apvts.getRawParameterValue ("OSC_A_POS");
    int   oscAWarpMode = static_cast<int> (*apvts.getRawParameterValue ("OSC_A_WARP_MODE"));
    float oscAWarpAmt  = *apvts.getRawParameterValue ("OSC_A_WARP");
    float oscALevel    = *apvts.getRawParameterValue ("OSC_A_LEVEL");

    int   oscBTable    = static_cast<int> (*apvts.getRawParameterValue ("OSC_B_TABLE"));
    float oscBPosBase  = *apvts.getRawParameterValue ("OSC_B_POS");
    int   oscBOct      = static_cast<int> (*apvts.getRawParameterValue ("OSC_B_OCT"));
    float oscBLevel    = *apvts.getRawParameterValue ("OSC_B_LEVEL");
    float oscBOctMult  = std::pow (2.0f, static_cast<float> (oscBOct));

    int   filterMode   = static_cast<int> (*apvts.getRawParameterValue ("FILTER_MODE"));
    float filterEnvAmt = *apvts.getRawParameterValue ("FILTER_ENV_AMT");
    float env2Att      = *apvts.getRawParameterValue ("ENV2_ATTACK");
    float env2Dec      = *apvts.getRawParameterValue ("ENV2_DECAY");
    float env2Sus      = *apvts.getRawParameterValue ("ENV2_SUSTAIN");
    float env2Rel      = *apvts.getRawParameterValue ("ENV2_RELEASE");

    float lfo1Rate     = *apvts.getRawParameterValue ("LFO1_RATE");
    int   lfo1Shape    = static_cast<int> (*apvts.getRawParameterValue ("LFO1_SHAPE"));
    float lfo1WtAmt    = *apvts.getRawParameterValue ("LFO1_WT_AMT");

    float lfo2Rate     = *apvts.getRawParameterValue ("LFO2_RATE");
    int   lfo2Shape    = static_cast<int> (*apvts.getRawParameterValue ("LFO2_SHAPE"));
    float lfo2CutAmt   = *apvts.getRawParameterValue ("LFO2_CUT_AMT");

    float detuneAmt   = *apvts.getRawParameterValue ("SYNTH_DETUNE");
    float stereoWidth = *apvts.getRawParameterValue ("SYNTH_WIDTH");
    float filterRes   = *apvts.getRawParameterValue ("SYNTH_RES");
    float warmDrive   = *apvts.getRawParameterValue ("SYNTH_DRIVE");
    float attackSec   = *apvts.getRawParameterValue ("SYNTH_ATTACK");
    float releaseSec  = *apvts.getRawParameterValue ("SYNTH_RELEASE");

    int octIndex = static_cast<int> (*apvts.getRawParameterValue ("DRONE_OCTAVE"));
    int combinedKeyState = keyIndex + octIndex * 12;
    if (combinedKeyState != lastKeyIndex)
    {
        updateDroneFrequencies (keyIndex, false);
        lastKeyIndex = combinedKeyState;
    }

    droneLevelSmoothed.setTargetValue (droneLevel);
    morphXSmoothed.setTargetValue (morphX);
    morphYSmoothed.setTargetValue (morphY);

    masterVolSmoothed.setTargetValue (masterVol);
    wetMixSmoothed.setTargetValue (ambMix);
    shimmerSmoothed.setTargetValue (shimmerAmt);
    decaySmoothed.setTargetValue (decayAmt);
    spaceWarpSmoothed.setTargetValue (spaceWarp);
    spaceModSmoothed.setTargetValue (spaceMod);
    spaceDampSmoothed.setTargetValue (spaceDamp);
    airNoiseSmoothed.setTargetValue (airNoiseAmt);

    oscAPosSmoothed.setTargetValue (oscAPosBase);
    oscBPosSmoothed.setTargetValue (oscBPosBase);
    oscALevelSmoothed.setTargetValue (oscALevel);
    oscBLevelSmoothed.setTargetValue (oscBLevel);
    detuneSmoothed.setTargetValue (detuneAmt);
    stereoWidthSmoothed.setTargetValue (stereoWidth);
    filterResSmoothed.setTargetValue (filterRes);
    warmDriveSmoothed.setTargetValue (warmDrive);
    oscAWarpSmoothed.setTargetValue (oscAWarpAmt);
    filterEnvAmtSmoothed.setTargetValue (filterEnvAmt);
    for (size_t i = 0; i < numVoices; ++i)
        voiceLevelSmoothed[i].setTargetValue (*apvts.getRawParameterValue (kVoiceMixIds[i]));

    modWheelSmoothed.setTargetValue (modWheelTarget);
    expressionSmoothed.setTargetValue (expressionTarget);

    auto* inL  = totalNumInputChannels > 0 ? buffer.getReadPointer (0) : nullptr;
    auto* inR  = totalNumInputChannels > 1 ? buffer.getReadPointer (1) : inL;

    const float envAttack      = std::exp (-1.0f / (static_cast<float> (kEngineSampleRate) * 0.015f));
    const float envRelease     = std::exp (-1.0f / (static_cast<float> (kEngineSampleRate) * 0.350f));

    // Resampler steps: host <-> locked 24 kHz engine.
    const double downStep = currentSampleRate / kEngineSampleRate; // host samples per internal sample
    const double upStep   = kEngineSampleRate / currentSampleRate; // internal samples per host sample
    // Smooth orchestral swells: slow envelope glide and an even slower bank crossfade.
    const float glideCoeff     = 1.0f - std::exp (-1.0f / (static_cast<float> (kEngineSampleRate) * kPerformanceGlideSec));
    const float bankGlideCoeff = 1.0f - std::exp (-1.0f / (static_cast<float> (kEngineSampleRate) * kDroneBankGlideSec));
    const float lowTiltCoeff   = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 180.0f / static_cast<float> (kEngineSampleRate));
    const float highTiltCoeff  = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 4200.0f / static_cast<float> (kEngineSampleRate));
    const float sideBassCoeff  = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 150.0f / static_cast<float> (kEngineSampleRate));
    const int chorusBufSize = static_cast<int> (chorusBufL.size());
    const double invSr      = kInvEngineSr;

    static constexpr std::array<float, unisonCount> unisonOffsets { -1.0f, -0.58f, -0.22f, 0.0f, 0.22f, 0.58f, 1.0f };
    static constexpr std::array<float, unisonCount> unisonPans    { -0.82f, 0.62f, -0.34f, 0.0f, 0.34f, -0.62f, 0.82f };
    static constexpr std::array<float, unisonCount> unisonGains   {  0.22f, 0.28f,  0.34f, 0.46f, 0.34f, 0.28f, 0.22f };
    // Deterministic fine offsets decorrelate the unison cluster without a random
    // walk or per-sample allocation. The broad pan law above still dominates.
    static constexpr std::array<float, unisonCount> unisonFinePans { -0.055f, 0.040f, -0.020f, 0.0f, 0.020f, -0.040f, 0.055f };
    // Sub and root stay narrow; the upper partials are what bloom outward.
    static constexpr std::array<float, numVoices> voiceSpread     {  0.18f, 0.42f,  0.62f, 0.82f, 1.00f, 1.12f };
    static constexpr std::array<float, numVoices> voicePanBias    { -0.035f, -0.018f, 0.0f, 0.018f, 0.035f, 0.052f };
    static constexpr std::array<float, maxMidiVoices> midiVoicePanBias
        { -0.065f, 0.055f, -0.040f, 0.030f, -0.020f, 0.045f, -0.055f, 0.035f };

    std::array<float, numVoices> curVoiceWeights {};

    // ------------------------------------------------------------------
    // Engine->host linear resampler. The locked 24 kHz engine renders 32-sample
    // chunks into the pre-allocated ring; this resampler linearly interpolates
    // from the ring onto each host output sample. Zero audio-thread allocation.
    auto renderEngineChunk = [&] ()
    {
        for (int k = 0; k < kEngineBlockSize; ++k)
        {
            // Map this internal sample back to its host-time position and
            // linearly downsample the host input (engine runs at 24 kHz; host may
            // run faster or slower). Position is absolute and persists across
            // blocks via engineWriteIndex / hostTime.
            const double relHostPos = static_cast<double> (engineWriteIndex) * downStep - hostTime;
            const float dryL = readInputLinear (inL, relHostPos, numSamples);
            const float dryR = readInputLinear (inR, relHostPos, numSamples);
            float monoIn = 0.5f * (dryL + dryR);

        if (detectOn)
        {
            detectBuffer[static_cast<size_t> (detectWritePos++)] = monoIn;
            if (detectWritePos >= static_cast<int> (detectBuffer.size()))
            {
                analyzeIncomingPitch();
                detectWritePos = 0;
            }
        }
        else
        {
            suggestedKeyIndex.store (-1, std::memory_order_relaxed);
        }

        float absIn = std::abs (monoIn);
        if (absIn > inputEnvelope)
            inputEnvelope = envAttack * inputEnvelope + (1.0f - envAttack) * absIn;
        else
            inputEnvelope = envRelease * inputEnvelope + (1.0f - envRelease) * absIn;

        float modWheelVal = modWheelSmoothed.getNextValue();
        float exprVal     = expressionSmoothed.getNextValue();
        float curX        = morphXSmoothed.getNextValue();
        const float mwOpen = smoothstep01 (modWheelVal);
        const float exLoud = expressionLoudness (exprVal);
        const float exTone = expressionTone (exprVal);
        const float exShim = expressionShimmer (exprVal);

        dronePowerEnv += glideCoeff * ((droneActive ? 1.0f : 0.0f) - dronePowerEnv);
        swellEnv      += glideCoeff * ((prayerOn ? 1.0f : 0.0f) - swellEnv);

        float curY = juce::jlimit (0.0f, 1.0f, morphYSmoothed.getNextValue() + mwOpen * 0.34f);
        curY = juce::jlimit (0.0f, 1.0f, curY * (1.0f - 0.46f * swellEnv));
        float dGain = droneLevelSmoothed.getNextValue() * dronePowerEnv * (1.0f + 0.22f * swellEnv);

        float curMasterVol = masterVolSmoothed.getNextValue();
        float curWetBase   = wetMixSmoothed.getNextValue();
        float curShimmer   = shimmerSmoothed.getNextValue();
        float curDecay     = decaySmoothed.getNextValue();
        float curSpaceWarp = spaceWarpSmoothed.getNextValue();
        float curSpaceMod  = spaceModSmoothed.getNextValue();
        float curSpaceDamp = spaceDampSmoothed.getNextValue();
        float curAirNoise  = airNoiseSmoothed.getNextValue();

        float curOscAPos   = oscAPosSmoothed.getNextValue();
        float curOscBPos   = oscBPosSmoothed.getNextValue();
        float curOscALevel = oscALevelSmoothed.getNextValue();
        float curOscBLevel = oscBLevelSmoothed.getNextValue();
        float curDetune    = detuneSmoothed.getNextValue();
        float curWidth     = stereoWidthSmoothed.getNextValue();
        float curRes       = filterResSmoothed.getNextValue();
        float curDrive     = warmDriveSmoothed.getNextValue();
        const float curOscAWarp = oscAWarpSmoothed.getNextValue();
        const float curFilterEnvAmt = filterEnvAmtSmoothed.getNextValue();
        for (size_t i = 0; i < numVoices; ++i)
            curVoiceWeights[i] = voiceLevelSmoothed[i].getNextValue() * kVoiceMixGains[i];

        // Advance LFO 1 (Wavetable Position Scanner) & LFO 2 (Filter Cutoff Drift)
        float lfo1Val = lfo1.process (lfo1Rate, lfo1Shape);
        float lfo2Val = lfo2.process (lfo2Rate, lfo2Shape);

        float effPosA = juce::jlimit (0.0f, 1.0f, curOscAPos * 0.78f + (curX - 0.5f) * 0.44f + lfo1Val * lfo1WtAmt * 0.42f);
        float effPosB = juce::jlimit (0.0f, 1.0f, curOscBPos * 0.78f + (curX - 0.5f) * 0.44f - lfo1Val * lfo1WtAmt * 0.35f);
        float weightA = curOscALevel * (1.15f - curX * 0.45f);
        float weightB = curOscBLevel * (0.55f + curX * 0.65f);

        float maxDetuneSemis = (0.04f + curDetune * 0.36f) / 12.0f;
        std::array<float, unisonCount> detuneRatios {};
        for (size_t u = 0; u < unisonCount; ++u)
            detuneRatios[u] = std::pow (2.0f, unisonOffsets[u] * maxDetuneSemis);

        float synthL = 0.0f;
        float synthR = 0.0f;
        float activeEnergy = 0.0f;
        float maxEnv2Mod = 0.0f;

        for (size_t b = 0; b < numDroneBanks; ++b)
        {
            auto& bank = droneBanks[b];
            bank.env += bankGlideCoeff * (bank.targetEnv - bank.env);
            if (bank.env < 0.0004f || dGain <= 0.0005f)
                continue;

            for (size_t v = 0; v < numVoices; ++v)
            {
                const float targetHz = bank.targetFreqs[v];
                const float currentHz = bank.freqs[v];
                if (targetHz > 1.0f && currentHz > 1.0f)
                {
                    const float ratio = targetHz / currentHz;
                    if (ratio > 1.0015f || ratio < 0.9985f)
                        bank.freqs[v] = currentHz * std::exp (bankGlideCoeff * std::log (ratio));
                }
                else if (targetHz > 1.0f)
                {
                    bank.freqs[v] = targetHz;
                }
            }

            const float bankGain = std::sin (juce::jlimit (0.0f, 1.0f, bank.env) * juce::MathConstants<float>::halfPi) * dGain;
            activeEnergy += bankGain * 0.65f;

            for (size_t v = 0; v < numVoices; ++v)
            {
                float rawFreq = bank.freqs[v];
                float voiceDrift = std::sin (static_cast<float> (bank.subPhases[v]) * 0.031f + static_cast<float> (v) * 1.17f
                                             + lfo1Val * 0.85f) * (0.0018f + curDetune * 0.0025f);
                float baseFreq = rawFreq * (1.0f + voiceDrift);
                float weight = curVoiceWeights[v] * (v == 0 ? (1.0f + 0.40f * swellEnv) : 1.0f);
                if (weight < 0.001f)
                    continue;

                double subDt = baseFreq * invSr;
                double subP  = bank.subPhases[v] + subDt;
                if (subP >= 1.0) subP -= 1.0;
                bank.subPhases[v] = subP;
                float subSine = static_cast<float> (std::sin (subP * juce::MathConstants<double>::twoPi));

                float voiceL = subSine * 0.42f;
                float voiceR = subSine * 0.42f;

                for (size_t u = 0; u < unisonCount; u += 2)
                {
                    float detuneRatio = detuneRatios[u];

                    double dtB = (baseFreq * oscBOctMult * detuneRatio) * invSr;
                    double pB  = bank.phasesB[v][u] + dtB;
                    if (pB >= 1.0) pB -= 1.0;
                    bank.phasesB[v][u] = pB;
                    float sampleB = wavetableBank.lookup (oscBTable, effPosB, pB);

                    double dtA = (baseFreq * detuneRatio) * invSr;
                    double pA  = bank.phasesA[v][u] + dtA;
                    if (pA >= 1.0) pA -= 1.0;
                    bank.phasesA[v][u] = pA;
                    double warpedPhaseA = applySpectralWarp (pA, oscAWarpMode, curOscAWarp, sampleB);
                    float sampleA = wavetableBank.lookup (oscATable, effPosA, warpedPhaseA);

                    const float combinedOsc = (sampleA * weightA + sampleB * weightB) * 0.65f;
                    const float pan = juce::jlimit (-1.0f, 1.0f,
                        unisonPans[u] * curWidth * voiceSpread[v]
                        + (unisonFinePans[u] + voicePanBias[v]) * curWidth);
                    addConstantPower (combinedOsc, pan, unisonGains[u] * 1.32f, voiceL, voiceR);
                }

                synthL += voiceL * weight * bankGain;
                synthR += voiceR * weight * bankGain;
            }
        }

        for (size_t m = 0; m < maxMidiVoices; ++m)
        {
            auto& mv = midiVoices[m];
            if (! mv.env1Amp.isActive())
                continue;

            float shapedEnv = mv.env1Amp.process (attackSec, 0.35f, 1.0f, releaseSec);
            float modEnvVal = mv.env2Mod.process (env2Att, env2Dec, env2Sus, env2Rel);
            maxEnv2Mod = juce::jmax (maxEnv2Mod, modEnvVal);
            const float velAmp  = velocityLevel (mv.velocity);
            const float velOpen = velocityOpen (mv.velocity);
            const float localWeightB = weightB * (0.36f + 0.64f * velOpen);
            activeEnergy += shapedEnv * velAmp * 0.45f;

            double subDt = (mv.freq * 0.5) * invSr;
            mv.subPhase += subDt;
            if (mv.subPhase >= 1.0) mv.subPhase -= 1.0;
            float subOut = static_cast<float> (std::sin (mv.subPhase * juce::MathConstants<double>::twoPi)) * 0.36f;

            float mL = subOut;
            float mR = subOut;

            for (size_t u = 0; u < unisonCount; u += 2)
            {
                float detuneRatio = detuneRatios[u];

                double dtB = (mv.freq * oscBOctMult * detuneRatio) * invSr;
                double pB  = mv.phasesB[u] + dtB;
                if (pB >= 1.0) pB -= 1.0;
                mv.phasesB[u] = pB;
                float sampleB = wavetableBank.lookup (oscBTable, effPosB, pB);

                double dtA = (mv.freq * detuneRatio) * invSr;
                double pA  = mv.phasesA[u] + dtA;
                if (pA >= 1.0) pA -= 1.0;
                mv.phasesA[u] = pA;
                double warpedPhaseA = applySpectralWarp (pA, oscAWarpMode, curOscAWarp, sampleB);
                float sampleA = wavetableBank.lookup (oscATable, effPosA, warpedPhaseA);

                const float combinedOsc = (sampleA * weightA + sampleB * localWeightB) * 0.65f;
                const float pan = juce::jlimit (-1.0f, 1.0f,
                    unisonPans[u] * curWidth * 0.92f
                    + (unisonFinePans[u] * 0.60f + midiVoicePanBias[m]) * curWidth);
                addConstantPower (combinedOsc, pan, unisonGains[u] * 1.32f, mL, mR);
            }

            const float warmHz = 240.0f + 6800.0f * velOpen;
            const float warmCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * warmHz / static_cast<float> (kEngineSampleRate));
            mv.warmL += warmCoeff * (mL - mv.warmL);
            mv.warmR += warmCoeff * (mR - mv.warmR);
            const float body = 1.0f - velOpen;
            mL = mv.warmL * (0.58f * body) + mL * (1.0f - 0.58f * body);
            mR = mv.warmR * (0.58f * body) + mR * (1.0f - 0.58f * body);

            synthL += mL * shapedEnv * velAmp * 0.48f;
            synthR += mR * shapedEnv * velAmp * 0.48f;
        }

        float airL = 0.0f, airR = 0.0f;
        const float airSend = juce::jlimit (0.0f, 1.0f, curAirNoise * (0.28f + 0.72f * exTone) + mwOpen * 0.05f);
        organicAir.processSample (airL, airR, curY, airSend * 0.72f * juce::jmin (1.0f, activeEnergy));
        synthL += airL * 0.62f;
        synthR += airR * 0.62f;

        {
            // Low-mid fundamentals stay mono-coherent; upper partials bloom with width.
            const float mid = 0.5f * (synthL + synthR);
            const float side = 0.5f * (synthL - synthR);
            oscSideLow += sideBassCoeff * (side - oscSideLow);
            const float sideHigh = (side - oscSideLow) * (0.30f + 0.70f * curWidth);
            const float center = mid + oscSideLow * 0.10f;
            synthL = (center + sideHigh) * 0.62f;
            synthR = (center - sideHigh) * 0.62f;
        }

        // Pre-Filter Analog Drive
        float driveGain = 1.15f + curDrive * 3.8f;
        auto fastTanh = [] (float v) noexcept {
            v = juce::jlimit (-3.5f, 3.5f, v);
            float v2 = v * v;
            return v * (27.0f + v2) / (27.0f + 9.0f * v2);
        };
        float normDrive = 1.0f / fastTanh (driveGain);
        synthL = fastTanh (synthL * driveGain) * normDrive;
        synthR = fastTanh (synthR * driveGain) * normDrive;

        // Low expression keeps the ladder warm; higher values open the cutoff.
        float exprCutScale = 0.34f + 0.66f * exTone;
        float modCutoffNorm = juce::jlimit (0.0f, 1.0f,
            (curY + maxEnv2Mod * curFilterEnvAmt * 0.48f + lfo2Val * lfo2CutAmt * 0.35f) * exprCutScale);
        float cutoffHz = 130.0f * std::pow (54.0f, modCutoffNorm);

        mainMultiFilter.processStereo (synthL, synthR, cutoffHz, curRes, filterMode);

        float filtL = dcBlockL.processSample (0, synthL);
        float filtR = dcBlockR.processSample (0, synthR);

        // Stereo BBD Chorus
        chorusBufL[static_cast<size_t> (chorusWriteIdx)] = filtL;
        chorusBufR[static_cast<size_t> (chorusWriteIdx)] = filtR;

        chorusLfoPhase += 0.42 * invSr;
        if (chorusLfoPhase >= 1.0) chorusLfoPhase -= 1.0;

        float lfo1C = static_cast<float> (std::sin (chorusLfoPhase * juce::MathConstants<double>::twoPi));
        float lfo2C = static_cast<float> (std::cos (chorusLfoPhase * juce::MathConstants<double>::twoPi));

        auto readChorusDelay = [&] (const std::vector<float>& buf, float delayMs) {
            float delaySamples = (delayMs * 0.001f) * static_cast<float> (kEngineSampleRate);
            float readPos = static_cast<float> (chorusWriteIdx) - delaySamples;
            while (readPos < 0.0f) readPos += static_cast<float> (chorusBufSize);
            int idx0 = static_cast<int> (readPos) % chorusBufSize;
            int idx1 = (idx0 + 1) % chorusBufSize;
            float frac = readPos - std::floor (readPos);
            return buf[static_cast<size_t> (idx0)] * (1.0f - frac) + buf[static_cast<size_t> (idx1)] * frac;
        };

        const float chorusAmt = juce::jlimit (0.0f, 1.0f, curSpaceMod);
        const float bbdWet = chorusAmt * chorusAmt * 0.40f;
        const float bbdDry = 1.0f - bbdWet * 0.25f;
        const float lfoDepth = 0.8f + chorusAmt * 4.2f;
        float chorusedL = bbdDry * filtL + bbdWet * readChorusDelay (chorusBufL, 11.0f + chorusAmt * 3.0f + lfo1C * lfoDepth);
        float chorusedR = bbdDry * filtR + bbdWet * readChorusDelay (chorusBufR, 13.5f + chorusAmt * 3.4f + lfo2C * lfoDepth);

        chorusWriteIdx = (chorusWriteIdx + 1) % chorusBufSize;

        if (engineWriteIndex % 4 == 0)
        {
            scopeSamples[static_cast<size_t> (scopeWriteIdx)].store (
                juce::jlimit (-1.0f, 1.0f, (chorusedL + chorusedR) * 1.15f),
                std::memory_order_relaxed);
            scopeWriteIdx = (scopeWriteIdx + 1) % scopeSize;
        }

        lastModPosA = effPosA;
        lastModPosB = effPosB;
        lastModCut  = modCutoffNorm;

        // 8-channel Hadamard FDN shimmer tank (studio-grade)
        float tankInL = dryL + chorusedL * 0.74f;
        float tankInR = dryR + chorusedR * 0.74f;

        // SPACE controls feedback gain/energy; DECAY+SWELL still shape sustain length.
        float effDecay   = juce::jlimit (0.0f, 1.0f, curWetBase * 0.85f + curDecay * 0.55f + 0.12f * swellEnv);
        float effShimmer = juce::jlimit (0.0f, 1.0f, curShimmer * (0.20f + 0.80f * exShim) + mwOpen * 0.42f + swellEnv * 0.22f);
        float effDamp    = juce::jlimit (0.0f, 1.0f, curSpaceDamp + 0.22f * swellEnv);

        static float sPrevTankInL = 0.0f, sPrevTankInR = 0.0f;
        static float sPrevWetL = 0.0f, sPrevWetR = 0.0f;
        static float sCurrWetL = 0.0f, sCurrWetR = 0.0f;
        float wetL = 0.0f;
        float wetR = 0.0f;
        if ((engineWriteIndex & 1) == 0)
        {
            sPrevWetL = sCurrWetL;
            sPrevWetR = sCurrWetR;
            supermassiveTank.processSample (0.5f * (tankInL + sPrevTankInL),
                                            0.5f * (tankInR + sPrevTankInR),
                                            sCurrWetL, sCurrWetR,
                                            effDecay, curSpaceWarp, curSpaceMod,
                                            effShimmer, effDamp, curWidth);
            wetL = 0.5f * (sPrevWetL + sCurrWetL);
            wetR = 0.5f * (sPrevWetR + sCurrWetR);
        }
        else
        {
            wetL = sCurrWetL;
            wetR = sCurrWetR;
        }
        sPrevTankInL = tankInL;
        sPrevTankInR = tankInR;

        float duckGain = 1.0f - juce::jlimit (0.0f, 0.72f, inputEnvelope * autoDuck * 4.5f);
        float finalWetMix = juce::jlimit (0.0f, 1.0f, curWetBase + 0.22f * swellEnv) * duckGain;

        float masterGain = curMasterVol * exLoud;

        float sumL = (dryL + chorusedL * 0.72f + wetL * finalWetMix * 1.08f) * masterGain;
        float sumR = (dryR + chorusedR * 0.72f + wetR * finalWetMix * 1.08f) * masterGain;

        // Master gain staging: -9 dB summing-bus headroom before the warm saturator.
        sumL *= kMasterHeadroomGain;
        sumR *= kMasterHeadroomGain;

        // Analog tilt: lift the low shelf, ease the high shelf, then a warm 8.2 kHz 12 dB/oct silk lowpass.
        analogBodyStateL += lowTiltCoeff * (sumL - analogBodyStateL);
        analogBodyStateR += lowTiltCoeff * (sumR - analogBodyStateR);
        masterHighStateL += highTiltCoeff * (sumL - masterHighStateL);
        masterHighStateR += highTiltCoeff * (sumR - masterHighStateR);
        sumL += analogBodyStateL * 0.20f - (sumL - masterHighStateL) * 0.24f;
        sumR += analogBodyStateR * 0.20f - (sumR - masterHighStateR) * 0.24f;

        sumL = masterGlueLpL.processSample (0, sumL);
        sumR = masterGlueLpR.processSample (0, sumR);

        sumL = warmSaturate (sumL);
        sumR = warmSaturate (sumR);

        // Smooth S-curve preset transition envelope: dips to a warm 0.35 floor
        // and blooms back to 1.0 across 340 ms.
        float transitionEnv = 1.0f;
        if (transitionSamplesRemaining > 0)
        {
            const float phase = 1.0f - static_cast<float> (transitionSamplesRemaining)
                                      / static_cast<float> (juce::jmax (1, transitionTotalSamples));
            if (phase < 0.45f)
            {
                const float t = phase / 0.45f;
                const float curve = t * t * (3.0f - 2.0f * t);
                transitionEnv = 1.0f - 0.38f * curve;
            }
            else
            {
                const float t = juce::jlimit (0.0f, 1.0f, (phase - 0.45f) / 0.55f);
                const float curve = t * t * (3.0f - 2.0f * t);
                const float bloom = curve * curve * (3.0f - 2.0f * curve);
                transitionEnv = 0.62f + 0.38f * bloom;
            }
            --transitionSamplesRemaining;
        }

            const int wslot = (int) (engineWriteIndex % static_cast<int64_t> (ringCapacity));
            internalRingL[static_cast<size_t> (wslot)] = warmSaturate (sumL * 0.92f) * transitionEnv;
            internalRingR[static_cast<size_t> (wslot)] = warmSaturate (sumR * 0.92f) * transitionEnv;
            ++engineWriteIndex;
        }
    };

    double pos = resamplerPosition;
    const double increment = upStep;
    auto* outL = buffer.getWritePointer (0);
    auto* outR = totalNumOutputChannels > 1 ? buffer.getWritePointer (1) : outL;

    for (int s = 0; s < numSamples; ++s)
    {
        while (engineWriteIndex <= (int64_t) std::floor (pos) + 1)
            renderEngineChunk();

        const int64_t idx0 = (int64_t) std::floor (pos);
        const float frac = static_cast<float> (pos - static_cast<double> (idx0));
        const int s0 = (int) (idx0 % static_cast<int64_t> (ringCapacity));
        const int s1 = (int) ((idx0 + 1) % static_cast<int64_t> (ringCapacity));
        outL[s] = internalRingL[static_cast<size_t> (s0)] * (1.0f - frac)
                + internalRingL[static_cast<size_t> (s1)] * frac;
        outR[s] = internalRingR[static_cast<size_t> (s0)] * (1.0f - frac)
                + internalRingR[static_cast<size_t> (s1)] * frac;
        pos += increment;
    }
    resamplerPosition = pos;
    hostTime += static_cast<double> (numSamples);

    // Very last audio operation: transparent soft-knee protection for extreme
    // preset morphs. Unity below -6 dBFS, tanh shoulder to a -0.3 dBTP ceiling.
    for (int ch = 0; ch < juce::jmin (2, totalNumOutputChannels); ++ch)
    {
        auto* channelData = buffer.getWritePointer (ch);
        for (int s = 0; s < numSamples; ++s)
            channelData[s] = softKneeSafetyLimit (channelData[s]);
    }

    liveOscAPos.store (lastModPosA, std::memory_order_relaxed);
    liveOscBPos.store (lastModPosB, std::memory_order_relaxed);
    liveFilterNorm.store (lastModCut, std::memory_order_relaxed);

    outLevelL.store (buffer.getRMSLevel (0, 0, numSamples), std::memory_order_relaxed);
    outLevelR.store (totalNumOutputChannels > 1 ? buffer.getRMSLevel (1, 0, numSamples)
                                                : outLevelL.load (std::memory_order_relaxed), std::memory_order_relaxed);
    duckMeter.store (juce::jlimit (0.0f, 1.0f, inputEnvelope * autoDuck * 3.5f), std::memory_order_relaxed);

    // Audio-reactive UI telemetry (lock-free reads from UI/GL thread).
    {
        float rms = outLevelL.load (std::memory_order_relaxed);
        if (totalNumOutputChannels > 1)
            rms = 0.5f * (rms + outLevelR.load (std::memory_order_relaxed));
        const float prevRms = outputRms.load (std::memory_order_relaxed);
        outputRms.store (prevRms + 0.25f * (juce::jlimit (0.0f, 1.0f, rms * 2.0f) - prevRms),
                         std::memory_order_relaxed);

        int voices = 0;
        for (const auto& mv : midiVoices)
            if (mv.env1Amp.isActive()) ++voices;
        activeVoices.store (voices, std::memory_order_relaxed);
    }
}

void KallosAudioProcessor::rearmPresetSmoothers() noexcept
{
    auto rearm = [this] (juce::SmoothedValue<float>& sv) noexcept
    {
        const float current = sv.getCurrentValue();
        sv.reset (currentSampleRate, kPresetRampSec);
        sv.setCurrentAndTargetValue (current);
    };

    // Cutoff (MORPH_Y), oscillator positions, shimmer, space mix, space size,
    // drone level, and harmonic mixer levels glide across the preset change.
    rearm (morphYSmoothed);
    rearm (oscAPosSmoothed);
    rearm (oscBPosSmoothed);
    rearm (shimmerSmoothed);
    rearm (wetMixSmoothed);
    rearm (decaySmoothed);
    rearm (spaceWarpSmoothed);
    rearm (droneLevelSmoothed);
    for (size_t i = 0; i < numVoices; ++i)
        rearm (voiceLevelSmoothed[i]);
}

bool KallosAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* KallosAudioProcessor::createEditor()
{
    return new PluginEditor (*this);
}

void KallosAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // copyState() snapshots the complete APVTS tree: every continuous and
    // discrete control, including ARP_MODE/RATE/VOICING/STRUM_MS, DRONE_KEY,
    // MORPH_X and MORPH_Y. Additional MIDI CC bindings ride alongside it.
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml != nullptr)
    {
        xml->setAttribute ("haloStateVersion", 2);

        auto* bindingsEl = xml->createNewChildElement ("MIDI_CC_BINDINGS");
        for (int i = 0; i < numLearnableParams; ++i)
        {
            int cc = midiCCBindings[static_cast<size_t> (i)].load (std::memory_order_acquire);
            if (cc >= 0)
                bindingsEl->setAttribute (learnableParamIds[static_cast<size_t> (i)], cc);
        }
        copyXmlToBinary (*xml, destData);
    }
}

void KallosAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        for (size_t i = 0; i < static_cast<size_t> (numLearnableParams); ++i)
        {
            midiCCBindings[i].store (-1, std::memory_order_release);
            ccUpdatePending[i].store (false, std::memory_order_release);
        }

        if (auto* bindingsEl = xmlState->getChildByName ("MIDI_CC_BINDINGS"))
        {
            for (int i = 0; i < numLearnableParams; ++i)
            {
                const char* paramId = learnableParamIds[static_cast<size_t> (i)];
                if (bindingsEl->hasAttribute (paramId))
                {
                    int cc = bindingsEl->getIntAttribute (paramId, -1);
                    if (cc >= 0 && cc <= 119)
                        midiCCBindings[static_cast<size_t> (i)].store (cc, std::memory_order_release);
                }
            }
            xmlState->removeChildElement (bindingsEl, true);
        }

        // Replace the entire APVTS tree atomically. Continuous parameters are
        // already on their smoothed audio-thread ramps; the atomic transition
        // request starts the click-free key/drone/morph dip on the next block.
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
        triggerPresetTransition();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KallosAudioProcessor();
}
