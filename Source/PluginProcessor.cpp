#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <random>
#include <chrono>

namespace
{
// -0.3 dBTP sample-peak ceiling. Unity below the knee, soft tanh approach above.
constexpr float kSafetyCeiling = 0.96593273f;
constexpr float kSafetyKnee    = 0.50f;
constexpr std::array<const char*, 6> kVoiceMixIds {{ "VOICE_SUB", "VOICE_ROOT", "VOICE_FIFTH", "VOICE_OCT", "VOICE_NINTH", "VOICE_HIGH" }};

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
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      engineA (42),
      engineB (1337)
{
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

    // Pre-allocate both engine slots at the locked 24 kHz rate (Issue #3).
    // All buffer storage lives here; the audio thread never allocates.
    engineA.prepare (kEngineSampleRate);
    engineB.prepare (kEngineSampleRate);

    arpEngine.prepare (kEngineSampleRate);
    detectBuffer.assign (2048, 0.0f);
    detectWritePos = 0;

    const auto initialParams = fetchEngineParams();
    engineA.initializeFromParams (initialParams);
    engineB.initializeFromParams (initialParams);
    engineB.deactivate();

    activeSlot = 0;
    crossfading = false;
    crossfadeElapsed = 0;
    crossfadeTotalSamples = 1;
}

void KallosAudioProcessor::releaseResources() {}

bool KallosAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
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
    buffer.clear();
    const auto blockStart = std::chrono::steady_clock::now();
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
        // Issue #3: start a dual-engine equal-power crossfade. The new preset
        // engine is initialized on the standby slot; the outgoing slot keeps
        // rendering its held notes and shimmer tail until the fade completes.
        const auto newParams = fetchEngineParams();
        const int newActive = 1 - activeSlot;
        slotFor (newActive).initializeFromParams (newParams);
        activeSlot = newActive;

        const float fadeMs = getPresetCrossfadeMs();
        crossfadeTotalSamples = juce::jmax (1, static_cast<int> (kEngineSampleRate * fadeMs * 0.001f));
        crossfadeElapsed = 0;
        crossfading = true;
    }

    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            // New notes always go to the incoming/active engine during a fade.
            slotFor (activeSlot).noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        }
        else if (msg.isNoteOff())
        {
            const int note = msg.getNoteNumber();
            slotFor (0).noteOff (note);
            slotFor (1).noteOff (note);
        }
        else if (msg.isAllNotesOff())
        {
            slotFor (0).allNotesOff();
            slotFor (1).allNotesOff();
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

    const auto blockParams = fetchEngineParams();
    slotFor (activeSlot).applyTargets (blockParams);

    auto* inL  = totalNumInputChannels > 0 ? buffer.getReadPointer (0) : nullptr;
    auto* inR  = totalNumInputChannels > 1 ? buffer.getReadPointer (1) : inL;

    // Resampler steps: host <-> locked 24 kHz engine.
    const double downStep = currentSampleRate / kEngineSampleRate; // host samples per internal sample
    const double upStep   = kEngineSampleRate / currentSampleRate; // internal samples per host sample

    // ------------------------------------------------------------------
    // Engine->host linear resampler. Each internal sample is rendered by the
    // active EngineSlot (or by both slots with an equal-power cos/sin fade
    // while a preset crossfade is running), then written into the pre-allocated
    // ring. Zero audio-thread allocation.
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
            const float monoIn = 0.5f * (dryL + dryR);

            if (blockParams.detectOn)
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

            float mixL = 0.0f;
            float mixR = 0.0f;
            if (crossfading)
            {
                const float fadeDenom = static_cast<float> (juce::jmax (1, crossfadeTotalSamples));
                const float t = juce::jlimit (0.0f, 1.0f, static_cast<float> (crossfadeElapsed) / fadeDenom);
                const float gOut = std::cos (t * juce::MathConstants<float>::halfPi);
                const float gIn  = std::sin (t * juce::MathConstants<float>::halfPi);

                float outL = 0.0f, outR = 0.0f, inLfs = 0.0f, inRfs = 0.0f;
                slotFor (1 - activeSlot).renderSample (wavetableBank, dryL, dryR,
                                                       engineWriteIndex, outL, outR);
                slotFor (activeSlot).renderSample (wavetableBank, dryL, dryR,
                                                   engineWriteIndex, inLfs, inRfs);
                mixL = outL * gOut + inLfs * gIn;
                mixR = outR * gOut + inRfs * gIn;

                ++crossfadeElapsed;
                if (crossfadeElapsed >= crossfadeTotalSamples)
                {
                    // Immediately deactivate the outgoing slot so it costs no
                    // CPU after the crossfade ends.
                    slotFor (1 - activeSlot).deactivate();
                    crossfading = false;
                }
            }
            else
            {
                slotFor (activeSlot).renderSample (wavetableBank, dryL, dryR,
                                                   engineWriteIndex, mixL, mixR);
            }

            if ((engineWriteIndex % 4) == 0)
            {
                const auto& sc = slotFor (activeSlot);
                scopeSamples[static_cast<size_t> (scopeWriteIdx)].store (
                    juce::jlimit (-1.0f, 1.0f, (sc.lastChorusedL + sc.lastChorusedR) * 1.15f),
                    std::memory_order_relaxed);
                scopeWriteIdx = (scopeWriteIdx + 1) % scopeSize;
            }

            const int wslot = (int) (engineWriteIndex % static_cast<int64_t> (ringCapacity));
            internalRingL[static_cast<size_t> (wslot)] = mixL;
            internalRingR[static_cast<size_t> (wslot)] = mixR;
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

    const auto& activeSlotRef = slotFor (activeSlot);
    liveOscAPos.store (activeSlotRef.lastModPosA, std::memory_order_relaxed);
    liveOscBPos.store (activeSlotRef.lastModPosB, std::memory_order_relaxed);
    liveFilterNorm.store (activeSlotRef.lastModCut, std::memory_order_relaxed);

    outLevelL.store (buffer.getRMSLevel (0, 0, numSamples), std::memory_order_relaxed);
    outLevelR.store (totalNumOutputChannels > 1 ? buffer.getRMSLevel (1, 0, numSamples)
                                                : outLevelL.load (std::memory_order_relaxed), std::memory_order_relaxed);
    duckMeter.store (juce::jlimit (0.0f, 1.0f, activeSlotRef.inputEnvelope * blockParams.autoDuck * 3.5f), std::memory_order_relaxed);

    // Audio-reactive UI telemetry (lock-free reads from UI/GL thread).
    {
        float rms = outLevelL.load (std::memory_order_relaxed);
        if (totalNumOutputChannels > 1)
            rms = 0.5f * (rms + outLevelR.load (std::memory_order_relaxed));
        const float prevRms = outputRms.load (std::memory_order_relaxed);
        outputRms.store (prevRms + 0.25f * (juce::jlimit (0.0f, 1.0f, rms * 2.0f) - prevRms),
                         std::memory_order_relaxed);

        activeVoices.store (activeSlotRef.getActiveVoiceCount(), std::memory_order_relaxed);
    }

    // Real-time DSP profiling. Atomics only; no allocation and no locking.
    const auto blockEnd = std::chrono::steady_clock::now();
    const double durationUs = std::chrono::duration<double, std::micro> (blockEnd - blockStart).count();
    const double deadlineUs = (currentSampleRate > 0.0 && numSamples > 0)
        ? (static_cast<double> (numSamples) / currentSampleRate) * 1.0e6
        : 1.0;
    telemetry.processBlockDurationUs.store (static_cast<float> (durationUs), std::memory_order_relaxed);
    telemetry.dspCpuLoadPercent.store (static_cast<float> (durationUs / deadlineUs * 100.0), std::memory_order_relaxed);
    if (durationUs > deadlineUs)
        telemetry.deadlineOverrunCount.fetch_add (1, std::memory_order_relaxed);
    telemetry.blocksProcessed.fetch_add (1, std::memory_order_relaxed);
}

EngineSlot::Params KallosAudioProcessor::fetchEngineParams()
{
    auto readStageParam = [&] (int idx, const char* paramId) -> float
    {
        const auto sIdx = static_cast<size_t> (idx);
        if (ccUpdatePending[sIdx].load (std::memory_order_acquire) && learnableParams[sIdx] != nullptr)
            return learnableParams[sIdx]->convertFrom0to1 (ccUpdateValue[sIdx].load (std::memory_order_acquire));
        return *apvts.getRawParameterValue (paramId);
    };

    EngineSlot::Params p;
    p.keyIndex     = static_cast<int> (*apvts.getRawParameterValue ("DRONE_KEY"));
    p.octIndex     = static_cast<int> (*apvts.getRawParameterValue ("DRONE_OCTAVE"));
    p.droneActive  = *apvts.getRawParameterValue ("DRONE_ON") > 0.5f;
    p.prayerOn     = *apvts.getRawParameterValue ("PRAYER_MACRO") > 0.5f;
    p.detectOn     = *apvts.getRawParameterValue ("KEY_DETECT_ON") > 0.5f;
    p.masterVol    = readStageParam (0, "MASTER_VOL");
    p.droneLevel   = readStageParam (1, "DRONE_LEVEL");
    p.shimmerAmt   = readStageParam (2, "SHIMMER_AMT");
    p.decayAmt     = readStageParam (3, "AMBIENCE_DECAY");
    p.ambMix       = readStageParam (4, "AMBIENCE_MIX");
    p.spaceWarp    = readStageParam (5, "SPACE_WARP");
    p.spaceMod     = readStageParam (6, "SPACE_MOD");
    p.spaceDamp    = readStageParam (7, "SPACE_DAMP");
    p.morphX       = readStageParam (8, "MORPH_X");
    p.morphY       = readStageParam (9, "MORPH_Y");
    p.airNoise     = readStageParam (10, "AIR_NOISE");
    p.autoDuck     = *apvts.getRawParameterValue ("AUTO_DUCK");

    p.oscATable    = static_cast<int> (*apvts.getRawParameterValue ("OSC_A_TABLE"));
    p.oscAPos      = *apvts.getRawParameterValue ("OSC_A_POS");
    p.oscAWarpMode = static_cast<int> (*apvts.getRawParameterValue ("OSC_A_WARP_MODE"));
    p.oscAWarp     = *apvts.getRawParameterValue ("OSC_A_WARP");
    p.oscALevel    = *apvts.getRawParameterValue ("OSC_A_LEVEL");

    p.oscBTable    = static_cast<int> (*apvts.getRawParameterValue ("OSC_B_TABLE"));
    p.oscBPos      = *apvts.getRawParameterValue ("OSC_B_POS");
    p.oscBOct      = static_cast<int> (*apvts.getRawParameterValue ("OSC_B_OCT"));
    p.oscBLevel    = *apvts.getRawParameterValue ("OSC_B_LEVEL");

    p.filterMode   = static_cast<int> (*apvts.getRawParameterValue ("FILTER_MODE"));
    p.filterEnvAmt = *apvts.getRawParameterValue ("FILTER_ENV_AMT");
    p.env2Att      = *apvts.getRawParameterValue ("ENV2_ATTACK");
    p.env2Dec      = *apvts.getRawParameterValue ("ENV2_DECAY");
    p.env2Sus      = *apvts.getRawParameterValue ("ENV2_SUSTAIN");
    p.env2Rel      = *apvts.getRawParameterValue ("ENV2_RELEASE");

    p.lfo1Rate     = *apvts.getRawParameterValue ("LFO1_RATE");
    p.lfo1Shape    = static_cast<int> (*apvts.getRawParameterValue ("LFO1_SHAPE"));
    p.lfo1WtAmt    = *apvts.getRawParameterValue ("LFO1_WT_AMT");
    p.lfo2Rate     = *apvts.getRawParameterValue ("LFO2_RATE");
    p.lfo2Shape    = static_cast<int> (*apvts.getRawParameterValue ("LFO2_SHAPE"));
    p.lfo2CutAmt   = *apvts.getRawParameterValue ("LFO2_CUT_AMT");

    p.detune       = *apvts.getRawParameterValue ("SYNTH_DETUNE");
    p.stereoWidth  = *apvts.getRawParameterValue ("SYNTH_WIDTH");
    p.filterRes    = *apvts.getRawParameterValue ("SYNTH_RES");
    p.warmDrive    = *apvts.getRawParameterValue ("SYNTH_DRIVE");
    p.attackSec    = *apvts.getRawParameterValue ("SYNTH_ATTACK");
    p.releaseSec   = *apvts.getRawParameterValue ("SYNTH_RELEASE");

    for (size_t i = 0; i < EngineSlot::numVoices; ++i)
        p.voiceLevels[i] = *apvts.getRawParameterValue (kVoiceMixIds[i]);

    p.modWheel     = modWheelTarget;
    p.expression   = expressionTarget;
    return p;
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
