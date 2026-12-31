#pragma once
#include <JuceHeader.h>
#include "DSP/SupermassiveTank.h"
#include "DSP/WavetableOsc.h"
#include "DSP/ModFilterEngine.h"
#include "DSP/AmbientArpEngine.h"
#include "DSP/EngineSlot.h"
#include <array>
#include <vector>
#include <cstdint>
#include <atomic>

// Lock-free, allocation-free real-time DSP profiling counters. Written only on
// the audio thread; read from the UI/WebUI thread with relaxed atomics.
struct AudioTelemetry
{
    std::atomic<float>    processBlockDurationUs { 0.0f }; // last processBlock wall time
    std::atomic<float>    dspCpuLoadPercent      { 0.0f }; // % of buffer deadline used
    std::atomic<uint64_t> deadlineOverrunCount   { 0 };    // blocks slower than deadline
    std::atomic<uint64_t> blocksProcessed        { 0 };
};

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
    // dual-engine equal-power crossfade from the current preset to the new one.
    void triggerPresetTransition() noexcept
    {
        presetTransitionRequested.store (true, std::memory_order_release);
    }

    // Configurable crossfade window in milliseconds (default 200 ms).
    void setPresetCrossfadeMs (float ms) noexcept
    {
        presetCrossfadeMs.store (juce::jlimit (5.0f, 2000.0f, ms), std::memory_order_relaxed);
    }

    float getPresetCrossfadeMs() const noexcept
    {
        return presetCrossfadeMs.load (std::memory_order_relaxed);
    }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::MidiKeyboardState keyboardState;
    WavetableBank wavetableBank;

    std::atomic<int>   suggestedKeyIndex { -1 };
    std::atomic<float> outLevelL { 0.0f };
    std::atomic<float> outLevelR { 0.0f };
    std::atomic<float> duckMeter { 0.0f };
    // Real-time DSP profiling (lock-free reads from UI/WebUI thread)
    AudioTelemetry telemetry;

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
    void analyzeIncomingPitch();
    EngineSlot::Params fetchEngineParams();
    EngineSlot& slotFor (int index) noexcept { return index == 0 ? engineA : engineB; }

    double currentSampleRate = 44100.0; // host sample rate (resampler target)

    // Locked internal DSP engine rate. Synthesis, filter, chorus and shimmer FDN
    // all run at this fixed rate regardless of the host sample rate. Output is
    // cleanly linearly upsampled to the host buffer in processBlock().
    static constexpr double kEngineSampleRate = EngineSlot::kEngineSampleRate;
    static constexpr double kInvEngineSr      = EngineSlot::kInvEngineSr;
    static constexpr int    kEngineBlockSize  = EngineSlot::kEngineBlockSize;

    // Linear resampler state: engine (24 kHz) -> host output rate.
    // All ring-buffer storage is pre-allocated in prepareToPlay(); nothing is
    // allocated on the audio thread.
    double resamplerPosition = 0.0; // absolute internal-sample position for next output
    int64_t engineWriteIndex = 0;   // absolute internal-sample index next to generate
    int ringCapacity = 2048;        // pre-allocated ring size (set in prepareToPlay)
    double hostTime = 0.0;          // absolute host-sample time at current block start
    std::vector<float> internalRingL, internalRingR;

    // Dual pre-allocated engine slots (Issue #3). activeSlot always receives new
    // notes; during a crossfade (1 - activeSlot) is the outgoing slot.
    EngineSlot engineA;
    EngineSlot engineB;
    int activeSlot = 0;
    bool crossfading = false;
    int crossfadeElapsed = 0;
    int crossfadeTotalSamples = 1;
    std::atomic<float> presetCrossfadeMs { 200.0f };

    std::atomic<bool> presetTransitionRequested { false };

    float modWheelTarget = 0.0f;
    float expressionTarget = 1.0f;

    std::array<juce::RangedAudioParameter*, numLearnableParams> learnableParams {};
    std::array<std::atomic<int>, numLearnableParams> midiCCBindings {};
    std::atomic<int> learningParamIndex { -1 };
    std::array<std::atomic<float>, numLearnableParams> ccUpdateValue {};
    std::array<std::atomic<bool>, numLearnableParams> ccUpdatePending {};

    AmbientArpEngine arpEngine;

    std::vector<float> detectBuffer;
    int detectWritePos = 0;
    int candidateKey = -1;
    int candidateConfirmCount = 0;
    int scopeWriteIdx = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KallosAudioProcessor)
};
