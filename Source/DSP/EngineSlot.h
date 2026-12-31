#pragma once
#include <JuceHeader.h>
#include "SupermassiveTank.h"
#include "WavetableOsc.h"
#include "ModFilterEngine.h"
#include <array>
#include <vector>
#include <cstdint>
#include <cmath>
#include <random>

// ==============================================================================
// KALLOS - Instantiable internal DSP engine slot (GitHub Issue #3)
//
// Each slot owns one complete 24 kHz engine voice: drone/MIDI voices,
// oscillators, ZDF multi-filter, BBD chorus, shimmer FDN tank, master chain,
// LFOs, envelopes, and every parameter smoother. Two slots are pre-allocated
// inside KallosAudioProcessor::prepareToPlay() so preset changes can crossfade
// between an outgoing and incoming engine with zero audio-thread allocations.
// ==============================================================================
class EngineSlot
{
public:
    static constexpr double kEngineSampleRate = 24000.0;
    static constexpr double kInvEngineSr      = 1.0 / kEngineSampleRate;
    static constexpr int    kEngineBlockSize  = 32;

    static constexpr size_t numVoices     = 6;
    static constexpr size_t unisonCount   = 7;
    static constexpr size_t numDroneBanks = 4;
    static constexpr size_t maxMidiVoices = 8;

    // Snapshot of all parameters the engine needs. Filled once per host block
    // from the APVTS (or on preset switch for the incoming slot).
    struct Params
    {
        int   keyIndex     = 0;
        int   octIndex     = 1;
        bool  droneActive  = true;
        bool  prayerOn     = false;
        bool  detectOn     = true;
        float masterVol    = 0.85f;
        float droneLevel   = 0.72f;
        float shimmerAmt   = 0.62f;
        float decayAmt     = 0.86f;
        float ambMix       = 0.58f;
        float spaceWarp    = 0.74f;
        float spaceMod     = 0.55f;
        float spaceDamp    = 0.32f;
        float morphX       = 0.42f;
        float morphY       = 0.66f;
        float airNoise     = 0.14f;
        float autoDuck     = 0.0f;

        int   oscATable    = 2;
        float oscAPos      = 0.45f;
        int   oscAWarpMode = 1;
        float oscAWarp     = 0.22f;
        float oscALevel    = 0.85f;
        int   oscBTable    = 1;
        float oscBPos      = 0.55f;
        int   oscBOct      = 1;
        float oscBLevel    = 0.76f;

        int   filterMode   = 0;
        float filterEnvAmt = 0.35f;
        float env2Att      = 0.65f;
        float env2Dec      = 1.40f;
        float env2Sus      = 0.55f;
        float env2Rel      = 1.50f;

        float lfo1Rate     = 0.35f;
        int   lfo1Shape    = 2;
        float lfo1WtAmt    = 0.28f;
        float lfo2Rate     = 0.18f;
        int   lfo2Shape    = 0;
        float lfo2CutAmt   = 0.22f;

        float detune       = 0.42f;
        float stereoWidth  = 0.90f;
        float filterRes    = 0.24f;
        float warmDrive    = 0.25f;
        float attackSec    = 0.32f;
        float releaseSec   = 1.45f;

        std::array<float, numVoices> voiceLevels {{ 0.80f, 0.85f, 0.52f, 0.48f, 0.22f, 0.14f }};
        float modWheel     = 0.0f;
        float expression   = 1.0f;
    };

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

    explicit EngineSlot (uint32_t seed = 42)
        : lfo1 (seed + 101u), lfo2 (seed + 202u)
    {
        std::mt19937 rng (seed);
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
    }

    // Allocates every buffer at the locked 24 kHz engine rate. Called only from
    // prepareToPlay(); never allocates on the audio thread.
    void prepare (double sampleRate)
    {
        juce::ignoreUnused (sampleRate);
        engineSr = kEngineSampleRate;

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
        masterGlueLpL.setResonance (0.70710678f);
        masterGlueLpR.setResonance (0.70710678f);

        const int chorusSize = static_cast<int> (kEngineSampleRate * 0.05) + 16;
        chorusBufL.assign (static_cast<size_t> (chorusSize), 0.0f);
        chorusBufR.assign (static_cast<size_t> (chorusSize), 0.0f);

        organicAir.prepare (kEngineSampleRate);
        supermassiveTank.prepare (kEngineSampleRate);

        // Precompute per-sample coefficients once.
        const float sr = static_cast<float> (kEngineSampleRate);
        envAttack      = std::exp (-1.0f / (sr * 0.015f));
        envRelease     = std::exp (-1.0f / (sr * 0.350f));
        glideCoeff     = 1.0f - std::exp (-1.0f / (sr * kPerformanceGlideSec));
        bankGlideCoeff = 1.0f - std::exp (-1.0f / (sr * kDroneBankGlideSec));
        lowTiltCoeff   = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 180.0f / sr);
        highTiltCoeff  = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 4200.0f / sr);
        sideBassCoeff  = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 150.0f / sr);

        resetRuntimeState();
    }

    // Resets the slot to a clean state and snaps every smoother to the incoming
    // preset. Used when a standby slot becomes the incoming engine.
    void initializeFromParams (const Params& p)
    {
        params = p;
        resetRuntimeState();

        for (auto& mv : midiVoices)
        {
            mv.midiNote = -1;
            mv.freq = 261.63f;
            mv.velocity = 1.0f;
            mv.warmL = 0.0f;
            mv.warmR = 0.0f;
            mv.env1Amp.reset();
            mv.env2Mod.reset();
        }

        lfo1.prepare (kEngineSampleRate);
        lfo2.prepare (kEngineSampleRate);

        dronePowerEnv = p.droneActive ? 1.0f : 0.0f;
        swellEnv      = p.prayerOn    ? 1.0f : 0.0f;

        snapSmoothers (p);
        updateDroneFrequencies (p.keyIndex, true);
        lastKeyIndex = p.keyIndex + p.octIndex * 12;

        active = true;
    }

    // Updates the target values for the running engine. Continuous controls glide
    // on their own smoothers; discrete controls are stored for the next sample.
    void applyTargets (const Params& p) noexcept
    {
        params = p;

        droneLevelSmoothed.setTargetValue (p.droneLevel);
        morphXSmoothed.setTargetValue (p.morphX);
        morphYSmoothed.setTargetValue (p.morphY);

        masterVolSmoothed.setTargetValue (p.masterVol);
        wetMixSmoothed.setTargetValue (p.ambMix);
        shimmerSmoothed.setTargetValue (p.shimmerAmt);
        decaySmoothed.setTargetValue (p.decayAmt);
        spaceWarpSmoothed.setTargetValue (p.spaceWarp);
        spaceModSmoothed.setTargetValue (p.spaceMod);
        spaceDampSmoothed.setTargetValue (p.spaceDamp);
        airNoiseSmoothed.setTargetValue (p.airNoise);

        oscAPosSmoothed.setTargetValue (p.oscAPos);
        oscBPosSmoothed.setTargetValue (p.oscBPos);
        oscALevelSmoothed.setTargetValue (p.oscALevel);
        oscBLevelSmoothed.setTargetValue (p.oscBLevel);
        detuneSmoothed.setTargetValue (p.detune);
        stereoWidthSmoothed.setTargetValue (p.stereoWidth);
        filterResSmoothed.setTargetValue (p.filterRes);
        warmDriveSmoothed.setTargetValue (p.warmDrive);
        oscAWarpSmoothed.setTargetValue (p.oscAWarp);
        filterEnvAmtSmoothed.setTargetValue (p.filterEnvAmt);
        for (size_t i = 0; i < numVoices; ++i)
            voiceLevelSmoothed[i].setTargetValue (p.voiceLevels[i]);

        modWheelSmoothed.setTargetValue (p.modWheel);
        expressionSmoothed.setTargetValue (p.expression);

        const int combinedKeyState = p.keyIndex + p.octIndex * 12;
        if (combinedKeyState != lastKeyIndex)
        {
            updateDroneFrequencies (p.keyIndex, false);
            lastKeyIndex = combinedKeyState;
        }
    }

    // Stops all DSP work for this slot. Called immediately when a crossfade ends.
    void deactivate() noexcept
    {
        active = false;
    }

    bool isActive() const noexcept { return active; }

    void noteOn (int note, float velocity) noexcept
    {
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
        mv.velocity = juce::jlimit (0.001f, 1.0f, velocity);
        mv.env1Amp.noteOn();
        mv.env2Mod.noteOn();
    }

    void noteOff (int note) noexcept
    {
        for (auto& mv : midiVoices)
        {
            if (mv.env1Amp.isActive() && mv.midiNote == note)
            {
                mv.env1Amp.noteOff();
                mv.env2Mod.noteOff();
            }
        }
    }

    void allNotesOff() noexcept
    {
        for (auto& mv : midiVoices)
        {
            mv.env1Amp.noteOff();
            mv.env2Mod.noteOff();
        }
    }

    int getActiveVoiceCount() const noexcept
    {
        int count = 0;
        for (const auto& mv : midiVoices)
            if (mv.env1Amp.isActive())
                ++count;
        return count;
    }

    // Renders one 24 kHz sample. Returns the post-master stereo output.
    // engineSampleIndex is the global internal sample index (used for the
    // half-rate shimmer tank update parity). No allocations.
    void renderSample (const WavetableBank& wavetableBank,
                       float dryL, float dryR,
                       int64_t engineSampleIndex,
                       float& outL, float& outR)
    {
        const float monoIn = 0.5f * (dryL + dryR);

        float absIn = std::abs (monoIn);
        if (absIn > inputEnvelope)
            inputEnvelope = envAttack * inputEnvelope + (1.0f - envAttack) * absIn;
        else
            inputEnvelope = envRelease * inputEnvelope + (1.0f - envRelease) * absIn;

        const bool droneActive = params.droneActive;
        const bool prayerOn    = params.prayerOn;
        const bool detectOn    = params.detectOn;
        juce::ignoreUnused (detectOn);

        const int   keyIndex       = params.keyIndex;
        juce::ignoreUnused (keyIndex);
        const float autoDuck       = params.autoDuck;
        const int   oscATable      = params.oscATable;
        const int   oscAWarpMode   = params.oscAWarpMode;
        const int   oscBTable      = params.oscBTable;
        const int   oscBOct        = params.oscBOct;
        const float oscBOctMult    = std::pow (2.0f, static_cast<float> (oscBOct));
        const int   filterMode     = params.filterMode;
        const float env2Att        = params.env2Att;
        const float env2Dec        = params.env2Dec;
        const float env2Sus        = params.env2Sus;
        const float env2Rel        = params.env2Rel;
        const float lfo1Rate       = params.lfo1Rate;
        const int   lfo1Shape      = params.lfo1Shape;
        const float lfo1WtAmt      = params.lfo1WtAmt;
        const float lfo2Rate       = params.lfo2Rate;
        const int   lfo2Shape      = params.lfo2Shape;
        const float lfo2CutAmt     = params.lfo2CutAmt;
        const float attackSec      = params.attackSec;
        const float releaseSec     = params.releaseSec;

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

        std::array<float, numVoices> curVoiceWeights {};
        for (size_t i = 0; i < numVoices; ++i)
            curVoiceWeights[i] = voiceLevelSmoothed[i].getNextValue() * kVoiceMixGains[i];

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

        const float invSr = static_cast<float> (kInvEngineSr);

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
            const float mid = 0.5f * (synthL + synthR);
            const float side = 0.5f * (synthL - synthR);
            oscSideLow += sideBassCoeff * (side - oscSideLow);
            const float sideHigh = (side - oscSideLow) * (0.30f + 0.70f * curWidth);
            const float center = mid + oscSideLow * 0.10f;
            synthL = (center + sideHigh) * 0.62f;
            synthR = (center - sideHigh) * 0.62f;
        }

        float driveGain = 1.15f + curDrive * 3.8f;
        auto fastTanh = [] (float v) noexcept {
            v = juce::jlimit (-3.5f, 3.5f, v);
            float v2 = v * v;
            return v * (27.0f + v2) / (27.0f + 9.0f * v2);
        };
        float normDrive = 1.0f / fastTanh (driveGain);
        synthL = fastTanh (synthL * driveGain) * normDrive;
        synthR = fastTanh (synthR * driveGain) * normDrive;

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

        chorusLfoPhase += 0.42 * kInvEngineSr;
        if (chorusLfoPhase >= 1.0) chorusLfoPhase -= 1.0;

        float lfo1C = static_cast<float> (std::sin (chorusLfoPhase * juce::MathConstants<double>::twoPi));
        float lfo2C = static_cast<float> (std::cos (chorusLfoPhase * juce::MathConstants<double>::twoPi));

        const int chorusBufSize = static_cast<int> (chorusBufL.size());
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

        lastChorusedL = chorusedL;
        lastChorusedR = chorusedR;

        lastModPosA = effPosA;
        lastModPosB = effPosB;
        lastModCut  = modCutoffNorm;

        // 8-channel Hadamard FDN shimmer tank
        float tankInL = dryL + chorusedL * 0.74f;
        float tankInR = dryR + chorusedR * 0.74f;

        float effDecay   = juce::jlimit (0.0f, 1.0f, curWetBase * 0.85f + curDecay * 0.55f + 0.12f * swellEnv);
        float effShimmer = juce::jlimit (0.0f, 1.0f, curShimmer * (0.20f + 0.80f * exShim) + mwOpen * 0.42f + swellEnv * 0.22f);
        float effDamp    = juce::jlimit (0.0f, 1.0f, curSpaceDamp + 0.22f * swellEnv);

        float wetL = 0.0f;
        float wetR = 0.0f;
        if ((engineSampleIndex & 1) == 0)
        {
            prevWetL = currWetL;
            prevWetR = currWetR;
            supermassiveTank.processSample (0.5f * (tankInL + prevTankInL),
                                            0.5f * (tankInR + prevTankInR),
                                            currWetL, currWetR,
                                            effDecay, curSpaceWarp, curSpaceMod,
                                            effShimmer, effDamp, curWidth);
            wetL = 0.5f * (prevWetL + currWetL);
            wetR = 0.5f * (prevWetR + currWetR);
        }
        else
        {
            wetL = currWetL;
            wetR = currWetR;
        }
        prevTankInL = tankInL;
        prevTankInR = tankInR;

        float duckGain = 1.0f - juce::jlimit (0.0f, 0.72f, inputEnvelope * autoDuck * 4.5f);
        float finalWetMix = juce::jlimit (0.0f, 1.0f, curWetBase + 0.22f * swellEnv) * duckGain;

        float masterGain = curMasterVol * exLoud;

        float sumL = (dryL + chorusedL * 0.72f + wetL * finalWetMix * 1.08f) * masterGain;
        float sumR = (dryR + chorusedR * 0.72f + wetR * finalWetMix * 1.08f) * masterGain;

        sumL *= kMasterHeadroomGain;
        sumR *= kMasterHeadroomGain;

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

        outL = warmSaturate (sumL * 0.92f);
        outR = warmSaturate (sumR * 0.92f);
    }

    // Telemetry visible to the processor/UI.
    float inputEnvelope   = 0.0f;
    float lastModPosA     = 0.0f;
    float lastModPosB     = 0.0f;
    float lastModCut      = 0.0f;
    float lastChorusedL   = 0.0f;
    float lastChorusedR   = 0.0f;

private:
    static constexpr float kPerformanceGlideSec = 0.65f;
    static constexpr float kDroneBankGlideSec   = 1.15f;
    static constexpr float kPresetRampSec       = 0.95f;
    static constexpr float kMasterHeadroomGain  = 0.354813f;

    static constexpr std::array<float, numVoices> kVoiceMixGains {{ 0.17f, 0.38f, 0.38f, 0.42f, 0.24f, 0.20f }};

    static constexpr std::array<float, unisonCount> unisonOffsets { -1.0f, -0.58f, -0.22f, 0.0f, 0.22f, 0.58f, 1.0f };
    static constexpr std::array<float, unisonCount> unisonPans    { -0.82f, 0.62f, -0.34f, 0.0f, 0.34f, -0.62f, 0.82f };
    static constexpr std::array<float, unisonCount> unisonGains   {  0.22f, 0.28f,  0.34f, 0.46f, 0.34f, 0.28f, 0.22f };
    static constexpr std::array<float, unisonCount> unisonFinePans { -0.055f, 0.040f, -0.020f, 0.0f, 0.020f, -0.040f, 0.055f };
    static constexpr std::array<float, numVoices> voiceSpread     {  0.18f, 0.42f,  0.62f, 0.82f, 1.00f, 1.12f };
    static constexpr std::array<float, numVoices> voicePanBias    { -0.035f, -0.018f, 0.0f, 0.018f, 0.035f, 0.052f };
    static constexpr std::array<float, maxMidiVoices> midiVoicePanBias
        { -0.065f, 0.055f, -0.040f, 0.030f, -0.020f, 0.045f, -0.055f, 0.035f };

    static inline float smoothstep01 (float x) noexcept
    {
        x = juce::jlimit (0.0f, 1.0f, x);
        return x * x * (3.0f - 2.0f * x);
    }

    static inline float expressionLoudness (float x) noexcept
    {
        return std::pow (juce::jlimit (0.0f, 1.0f, x), 1.30f);
    }

    static inline float expressionTone (float x) noexcept
    {
        return std::pow (juce::jlimit (0.0f, 1.0f, x), 0.60f);
    }

    static inline float expressionShimmer (float x) noexcept
    {
        return std::pow (juce::jlimit (0.0f, 1.0f, x), 1.75f);
    }

    static inline float velocityLevel (float v) noexcept
    {
        return std::pow (juce::jlimit (0.001f, 1.0f, v), 0.70f);
    }

    static inline float velocityOpen (float v) noexcept
    {
        return std::pow (juce::jlimit (0.0f, 1.0f, v), 1.55f);
    }

    static inline float warmSaturate (float x) noexcept
    {
        const float x2 = x * x;
        return x * (1.0f - (0.15f * x2) / (1.0f + 0.30f * x2));
    }

    static inline void addConstantPower (float osc, float pan, float gain, float& l, float& r) noexcept
    {
        const float x = juce::jlimit (-1.0f, 1.0f, pan);
        const float g = osc * gain;
        const float lGain = 0.70710678f - 0.5f * x - 0.20710678f * x * x;
        const float rGain = 0.70710678f + 0.5f * x - 0.20710678f * x * x;
        l += g * lGain;
        r += g * rGain;
    }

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

    void resetRuntimeState()
    {
        for (auto& bank : droneBanks)
        {
            bank.env = 0.0f;
            bank.targetEnv = 0.0f;
            bank.freqs.fill (0.0f);
            bank.targetFreqs.fill (0.0f);
        }
        activeDroneBank = 0;
        dronePowerEnv = 0.0f;
        swellEnv = 0.0f;

        mainMultiFilter.reset();
        dcBlockL.reset();
        dcBlockR.reset();
        masterGlueLpL.reset();
        masterGlueLpR.reset();
        organicAir.reset();
        supermassiveTank.reset();

        analogBodyStateL = 0.0f;
        analogBodyStateR = 0.0f;
        masterHighStateL = 0.0f;
        masterHighStateR = 0.0f;
        oscSideLow = 0.0f;

        std::fill (chorusBufL.begin(), chorusBufL.end(), 0.0f);
        std::fill (chorusBufR.begin(), chorusBufR.end(), 0.0f);
        chorusWriteIdx = 0;
        chorusLfoPhase = 0.0;

        inputEnvelope = 0.0f;
        lastModPosA = 0.0f;
        lastModPosB = 0.0f;
        lastModCut = 0.0f;
        lastChorusedL = 0.0f;
        lastChorusedR = 0.0f;

        prevTankInL = 0.0f;
        prevTankInR = 0.0f;
        prevWetL = 0.0f;
        prevWetR = 0.0f;
        currWetL = 0.0f;
        currWetR = 0.0f;
    }

    void snapSmoothers (const Params& p)
    {
        auto snap = [this] (juce::SmoothedValue<float>& sv, float v, double rampSec) {
            sv.reset (kEngineSampleRate, rampSec);
            sv.setCurrentAndTargetValue (v);
        };

        snap (droneLevelSmoothed, p.droneLevel, kPresetRampSec);
        snap (morphXSmoothed, p.morphX, 0.20);
        snap (morphYSmoothed, p.morphY, kPresetRampSec);

        snap (masterVolSmoothed, p.masterVol, 0.18);
        snap (wetMixSmoothed, p.ambMix, kPresetRampSec);
        snap (shimmerSmoothed, p.shimmerAmt, kPresetRampSec);
        snap (decaySmoothed, p.decayAmt, kPresetRampSec);
        snap (spaceWarpSmoothed, p.spaceWarp, kPresetRampSec);
        snap (spaceModSmoothed, p.spaceMod, 0.20);
        snap (spaceDampSmoothed, p.spaceDamp, 0.20);
        snap (airNoiseSmoothed, p.airNoise, 0.18);

        snap (oscAPosSmoothed, p.oscAPos, kPresetRampSec);
        snap (oscBPosSmoothed, p.oscBPos, kPresetRampSec);
        snap (oscALevelSmoothed, p.oscALevel, 0.16);
        snap (oscBLevelSmoothed, p.oscBLevel, 0.16);
        snap (detuneSmoothed, p.detune, 0.18);
        snap (stereoWidthSmoothed, p.stereoWidth, 0.18);
        snap (filterResSmoothed, p.filterRes, 0.18);
        snap (warmDriveSmoothed, p.warmDrive, 0.18);
        snap (modWheelSmoothed, p.modWheel, 0.06);
        snap (expressionSmoothed, p.expression, 0.06);
        snap (oscAWarpSmoothed, p.oscAWarp, 0.18);
        snap (filterEnvAmtSmoothed, p.filterEnvAmt, 0.18);
        for (size_t i = 0; i < numVoices; ++i)
            snap (voiceLevelSmoothed[i], p.voiceLevels[i], kPresetRampSec);
    }

    void updateDroneFrequencies (int keyIndex, bool snapImmediately) noexcept
    {
        int octShift = params.octIndex;
        static constexpr double baseRoots[3] { 36.0, 48.0, 60.0 };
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

    double engineSr = kEngineSampleRate;

    // Voice state
    std::array<DroneBank, numDroneBanks> droneBanks;
    size_t activeDroneBank = 0;
    float dronePowerEnv = 0.0f;
    float swellEnv = 0.0f;
    std::array<MidiVoice, maxMidiVoices> midiVoices;

    // Modulation & filter
    HaloLFO lfo1;
    HaloLFO lfo2;
    HaloMultiFilter mainMultiFilter;

    OrganicAirGenerator organicAir;
    juce::dsp::StateVariableTPTFilter<float> dcBlockL, dcBlockR;
    juce::dsp::StateVariableTPTFilter<float> masterGlueLpL, masterGlueLpR;
    float analogBodyStateL = 0.0f;
    float analogBodyStateR = 0.0f;
    float masterHighStateL = 0.0f;
    float masterHighStateR = 0.0f;
    float oscSideLow = 0.0f;

    // Parameter smoothers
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

    // Chorus
    std::vector<float> chorusBufL, chorusBufR;
    int chorusWriteIdx = 0;
    double chorusLfoPhase = 0.0;

    // Shimmer FDN tank + interpolated half-rate state
    SupermassiveTank supermassiveTank;
    float prevTankInL = 0.0f, prevTankInR = 0.0f;
    float prevWetL = 0.0f, prevWetR = 0.0f;
    float currWetL = 0.0f, currWetR = 0.0f;

    // Cached block parameters & derived coefficients
    Params params;
    int lastKeyIndex = -1;
    bool active = false;
    float envAttack = 0.0f, envRelease = 0.0f;
    float glideCoeff = 0.0f, bankGlideCoeff = 0.0f;
    float lowTiltCoeff = 0.0f, highTiltCoeff = 0.0f, sideBassCoeff = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngineSlot)
};
