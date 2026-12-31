#pragma once
#include <JuceHeader.h>
#include "DSP/SupermassiveTank.h"
#include "DSP/WavetableOsc.h"
#include "DSP/ModFilterEngine.h"
#include "DSP/AmbientArpEngine.h"
#include <array>
#include <vector>
#include <cstdint>
#include <atomic>

class KallosAudioProcessor : public juce::AudioProcessor,
                                 private juce::Timer
{
public:
    KallosAudioProcessor();
    ~KallosAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Called from the editor (and internal state restore) to request a click-free
    // master transition dip of 340 ms.
    void triggerPresetTransition() noexcept
    {
        presetTransitionRequested.store (true, std::memory_order_release);
    }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::MidiKeyboardState keyboardState;
    WavetableBank wavetableBank;

    std::atomic<int>   suggestedKeyIndex { -1 };
    std::atomic<float> outLevelL { 0.0f };
    std::atomic<float> outLevelR { 0.0f };
    std::atomic<float> duckMeter { 0.0f };
    // Audio-reactive UI telemetry (lock-free reads from UI/GL thread)
    std::atomic<float> outputRms { 0.0f };
    std::atomic<int>   activeVoices { 0 };
    std::atomic<uint32_t> uiAccentArgb { 0xffE5A93Cu }; // active preset/theme tint

    // Live telemetry for Synth Tab UI (Modulated WT Positions & Oscilloscope)
    std::atomic<float> liveOscAPos { 0.45f };
    std::atomic<float> liveOscBPos { 0.55f };
    std::atomic<float> liveFilterNorm { 0.52f };

    static constexpr int scopeSize = 128;
    std::array<std::atomic<float>, scopeSize> scopeSamples {};

    // MIDI CC Integration & MIDI Learn
    static constexpr int numLearnableParams = 11;
    static inline const std::array<const char*, numLearnableParams> learnableParamIds {{
        "MASTER_VOL", "DRONE_LEVEL", "SHIMMER_AMT", "AMBIENCE_DECAY", "AMBIENCE_MIX",
        "SPACE_WARP", "SPACE_MOD", "SPACE_DAMP", "MORPH_X", "MORPH_Y", "AIR_NOISE"
    }};

    static int getLearnableParamIndex (const juce::String& paramID) noexcept;
    void startMidiLearn (const juce::String& paramID);
    void cancelMidiLearn();
    void clearMidiCC (const juce::String& paramID);
    int  getMidiCCForParam (const juce::String& paramID) const;
    bool isLearningParam (const juce::String& paramID) const;
    bool isAnyMidiLearnActive() const;

    std::atomic<float> liveModWheel   { 0.0f };
    std::atomic<float> liveExpression { 1.0f };

private:
    void timerCallback() override;
    void updateDroneFrequencies (int keyIndex, bool snapImmediately);
    void analyzeIncomingPitch();

    static inline double applySpectralWarp (double phase, int warpMode, float warpAmt, float modSignal) noexcept
    {
        if (warpAmt <= 0.001f || warpMode == 0)
            return phase;

        if (warpMode == 1)
        {
            double pivot = 0.5 - warpAmt * 0.42;
            if (phase < pivot)
                return 0.5 * (phase / pivot);
            return 0.5 + 0.5 * ((phase - pivot) / (1.0 - pivot));
        }
        if (warpMode == 2)
        {
            double syncMult = 1.0 + warpAmt * 2.5;
            double synced = phase * syncMult;
            return synced - std::floor (synced);
        }
        double fmPhase = phase + static_cast<double> (modSignal * warpAmt * 0.45f);
        return fmPhase - std::floor (fmPhase);
    }

    double currentSampleRate = 44100.0; // host sample rate (resampler target)
    int lastKeyIndex = -1;
    float lastModPosA = 0.0f, lastModPosB = 0.0f, lastModCut = 0.0f; // engine telemetry (set per internal sample)

    // Locked internal DSP engine rate. Synthesis, filter, chorus and shimmer FDN
    // all run at this fixed rate regardless of the host sample rate. Output is
    // cleanly linearly upsampled to the host buffer in processBlock().
    static constexpr double kEngineSampleRate = 24000.0;
    static constexpr double kInvEngineSr      = 1.0 / kEngineSampleRate;
    static constexpr int    kEngineBlockSize  = 32; // internal vectorization block

    // Linear resampler state: engine (24 kHz) -> host output rate.
    // All ring-buffer storage is pre-allocated in prepareToPlay(); nothing is
    // allocated on the audio thread.
    double resamplerPosition = 0.0; // absolute internal-sample position for next output
    int64_t engineWriteIndex = 0;   // absolute internal-sample index next to generate
    int ringCapacity = 2048;        // pre-allocated ring size (set in prepareToPlay)
    double hostTime = 0.0;          // absolute host-sample time at current block start
    std::vector<float> internalRingL, internalRingR;

    static constexpr size_t numVoices = 6;
    static constexpr size_t unisonCount = 7;
    static constexpr size_t numDroneBanks = 4;

    struct DroneBank
    {
        std::array<std::array<double, unisonCount>, numVoices> phasesA {};
        std::array<std::array<double, unisonCount>, numVoices> phasesB {};
        std::array<double, numVoices> subPhases {};
        std::array<float, numVoices> freqs {};
        std::array<float, numVoices> targetFreqs {};
        float env = 0.0f;
        float targetEnv = 0.0f;
    };
    std::array<DroneBank, numDroneBanks> droneBanks;
    size_t activeDroneBank = 0;
    float dronePowerEnv = 1.0f;
    float swellEnv = 0.0f;

    std::atomic<bool> presetTransitionRequested { false };
    int transitionSamplesRemaining = 0;
    int transitionTotalSamples = 0;

    struct MidiVoice
    {
        int midiNote = -1;
        float freq = 261.63f;
        double subPhase = 0.0;
        std::array<double, unisonCount> phasesA {};
        std::array<double, unisonCount> phasesB {};
        HaloADSR env1Amp;
        HaloADSR env2Mod;
        float velocity = 1.0f;
        float warmL = 0.0f;
        float warmR = 0.0f;
    };
    static constexpr size_t maxMidiVoices = 8;
    std::array<MidiVoice, maxMidiVoices> midiVoices;

    // Phase 3: Modulation LFOs & ZDF Multi-Mode Filter
    HaloLFO lfo1 { 101 };
    HaloLFO lfo2 { 202 };
    HaloMultiFilter mainMultiFilter;

    OrganicAirGenerator organicAir;
    juce::dsp::StateVariableTPTFilter<float> dcBlockL, dcBlockR;
    juce::dsp::StateVariableTPTFilter<float> masterGlueLpL, masterGlueLpR;
    float analogBodyStateL = 0.0f;
    float analogBodyStateR = 0.0f;
    float masterHighStateL = 0.0f;
    float masterHighStateR = 0.0f;
    float oscSideLow = 0.0f;

    // Per-sample ramps for the continuous performance macros:
    // MORPH_X, MORPH_Y, DRONE_LEVEL, SHIMMER_AMT, AMBIENCE_MIX (space mix),
    // AMBIENCE_DECAY + SPACE_WARP (space size), SPACE_MOD (chorus), SPACE_DAMP, AIR_NOISE.
    juce::SmoothedValue<float> droneLevelSmoothed;
    juce::SmoothedValue<float> morphXSmoothed;
    juce::SmoothedValue<float> morphYSmoothed;

    juce::SmoothedValue<float> masterVolSmoothed;
    juce::SmoothedValue<float> wetMixSmoothed;
    juce::SmoothedValue<float> shimmerSmoothed;
    juce::SmoothedValue<float> decaySmoothed;
    juce::SmoothedValue<float> spaceWarpSmoothed;
    juce::SmoothedValue<float> spaceModSmoothed;
    juce::SmoothedValue<float> spaceDampSmoothed;
    juce::SmoothedValue<float> airNoiseSmoothed;
    juce::SmoothedValue<float> oscAPosSmoothed;
    juce::SmoothedValue<float> oscBPosSmoothed;
    juce::SmoothedValue<float> oscALevelSmoothed;
    juce::SmoothedValue<float> oscBLevelSmoothed;
    juce::SmoothedValue<float> detuneSmoothed;
    juce::SmoothedValue<float> stereoWidthSmoothed;
    juce::SmoothedValue<float> filterResSmoothed;
    juce::SmoothedValue<float> warmDriveSmoothed;
    juce::SmoothedValue<float> modWheelSmoothed;
    juce::SmoothedValue<float> expressionSmoothed;
    juce::SmoothedValue<float> oscAWarpSmoothed;
    juce::SmoothedValue<float> filterEnvAmtSmoothed;
    std::array<juce::SmoothedValue<float>, numVoices> voiceLevelSmoothed;

    // Re-arms the preset-facing parameter ramps to the longer 380 ms glide without
    // disturbing their current values. Real-time safe: no allocation or locking.
    void rearmPresetSmoothers() noexcept;

    float modWheelTarget = 0.0f;
    float expressionTarget = 1.0f;

    std::array<juce::RangedAudioParameter*, numLearnableParams> learnableParams {};
    std::array<std::atomic<int>, numLearnableParams> midiCCBindings {};
    std::atomic<int> learningParamIndex { -1 };
    std::array<std::atomic<float>, numLearnableParams> ccUpdateValue {};
    std::array<std::atomic<bool>, numLearnableParams> ccUpdatePending {};

    std::vector<float> chorusBufL, chorusBufR;
    int chorusWriteIdx = 0;
    double chorusLfoPhase = 0.0;

    SupermassiveTank supermassiveTank;
    AmbientArpEngine arpEngine;

    float inputEnvelope = 0.0f;

    std::vector<float> detectBuffer;
    int detectWritePos = 0;
    int candidateKey = -1;
    int candidateConfirmCount = 0;
    int scopeWriteIdx = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KallosAudioProcessor)
};
