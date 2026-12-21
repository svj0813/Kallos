#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <cmath>

// ==============================================================================
// KALLOS ENGINE - 8-CHANNEL HADAMARD FDN SHIMMER TANK (studio-grade)
// - 8 mutually-prime modulated delay lines (Lagrange3rd), SIZE-scaled
// - Quadrature LFO tap modulation (subtle, de-correlated)
// - Energy-preserving 8x8 Fast Walsh-Hadamard mixing (1/sqrt(8))
// - Per-line 1-pole HF damping (DAMP) + feedback gain (SPACE/decay)
// - In-loop dual-tap Hann-windowed granular shimmer (+12 st, +7 st)
// - DC-blocking HP (~15 Hz) + soft-knee safety limiter inside feedback loop
// - Pre-allocated 120 Hz TPT high-pass on the wet return for low-end clarity
// Real-time safe: all buffers/delay lines pre-allocated in prepare().
// ==============================================================================
class SupermassiveTank
{
public:
    SupermassiveTank() = default;

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        const double srScale = sampleRate / 44100.0;

        // Pre-delay buffer (up to 150 ms)
        const int preDelaySize = static_cast<int> (sampleRate * 0.15) + 8;
        preDelayL.assign (static_cast<size_t> (preDelaySize), 0.0f);
        preDelayR.assign (static_cast<size_t> (preDelaySize), 0.0f);
        preWriteIdx = 0;

        // 4-Stage cascaded allpass diffusers (coprime lengths)
        static constexpr std::array<int, 4> apBaseL { 241, 419, 683, 1031 };
        static constexpr std::array<int, 4> apBaseR { 263, 449, 719, 1069 };
        for (int i = 0; i < 4; ++i)
        {
            const int lenL = static_cast<int> (static_cast<double> (apBaseL[static_cast<size_t> (i)]) * srScale) + 4;
            const int lenR = static_cast<int> (static_cast<double> (apBaseR[static_cast<size_t> (i)]) * srScale) + 4;
            allpassL[static_cast<size_t> (i)].buf.assign (static_cast<size_t> (lenL), 0.0f);
            allpassR[static_cast<size_t> (i)].buf.assign (static_cast<size_t> (lenR), 0.0f);
            allpassL[static_cast<size_t> (i)].idx = 0;
            allpassR[static_cast<size_t> (i)].idx = 0;
        }

        // 8 mutually-prime FDN delay lengths (ms). Scaled by SIZE at runtime.
        static constexpr std::array<double, numLines> fdnMs {
            29.0, 37.0, 47.0, 59.0, 73.0, 89.0, 107.0, 131.0
        };

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = 1;
        spec.numChannels = 1;

        // Wet-return clarity filter: a Butterworth 12 dB/oct TPT high-pass that
        // keeps dense SPACE + SHIMMER tails out of the monitor low end. State is
        // allocated here and in the pre-allocated voice buffers, never in process.
        returnHpL.prepare (spec);
        returnHpR.prepare (spec);
        returnHpL.setType (juce::dsp::StateVariableTPTFilterType::highpass);
        returnHpR.setType (juce::dsp::StateVariableTPTFilterType::highpass);
        returnHpL.setCutoffFrequency (120.0f);
        returnHpR.setCutoffFrequency (120.0f);
        returnHpL.setResonance (0.70710678f);
        returnHpR.setResonance (0.70710678f);
        returnHpL.reset();
        returnHpR.reset();

        const float maxSizeScale = 1.60f; // headroom for SIZE scaling + modulation excursion
        for (int c = 0; c < numLines; ++c)
        {
            baseDelaySamples[static_cast<size_t> (c)] =
                static_cast<float> ((fdnMs[static_cast<size_t> (c)] * 0.001) * sampleRate);
            const int maxDelaySamples = static_cast<int> (baseDelaySamples[static_cast<size_t> (c)] * maxSizeScale) + 96;

            fdnDelays[static_cast<size_t> (c)].prepare (spec);
            fdnDelays[static_cast<size_t> (c)].setMaximumDelayInSamples (maxDelaySamples);
            fdnDelays[static_cast<size_t> (c)].reset();
            // Prime the delay with a safe initial length.
            fdnDelays[static_cast<size_t> (c)].setDelay (juce::jlimit (4.0f,
                static_cast<float> (maxDelaySamples - 4), baseDelaySamples[static_cast<size_t> (c)]));

            // Quadrature phase relationship across taps (90-deg steps, de-correlated).
            lfoPhases[static_cast<size_t> (c)] = static_cast<double> (c) * 0.25;
            lfoPhases[static_cast<size_t> (c)] -= std::floor (lfoPhases[static_cast<size_t> (c)]);

            dampState[static_cast<size_t> (c)] = 0.0f;
            dcState[static_cast<size_t> (c)] = 0.0f;
            dcX1[static_cast<size_t> (c)] = 0.0f;
        }

        // Dual-tap granular shimmer buffers (pre-allocated, no alloc in process).
        // Needs to be long enough for +7 st (slower read advance) Hann grains.
        const int shimLen = static_cast<int> (sampleRate * 0.14) + 16;
        shimBuf.assign (static_cast<size_t> (shimLen), 0.0f);
        shimWriteIdx = 0;
        shimPhaseOct = 0.0f;
        shimPhaseFifth = 0.0f;
        shimmerLp = 0.0f;

        lastFeedbackL = 0.0f;
        lastFeedbackR = 0.0f;
        sideLowState = 0.0f;
    }

    void reset()
    {
        std::fill (preDelayL.begin(), preDelayL.end(), 0.0f);
        std::fill (preDelayR.begin(), preDelayR.end(), 0.0f);
        for (auto& ap : allpassL) { std::fill (ap.buf.begin(), ap.buf.end(), 0.0f); ap.idx = 0; }
        for (auto& ap : allpassR) { std::fill (ap.buf.begin(), ap.buf.end(), 0.0f); ap.idx = 0; }

        for (int c = 0; c < numLines; ++c)
        {
            fdnDelays[static_cast<size_t> (c)].reset();
            dampState[static_cast<size_t> (c)] = 0.0f;
            dcState[static_cast<size_t> (c)] = 0.0f;
            dcX1[static_cast<size_t> (c)] = 0.0f;
        }

        std::fill (shimBuf.begin(), shimBuf.end(), 0.0f);
        shimWriteIdx = 0;
        shimPhaseOct = 0.0f;
        shimPhaseFifth = 0.0f;
        shimmerLp = 0.0f;
        lastFeedbackL = 0.0f;
        lastFeedbackR = 0.0f;
        sideLowState = 0.0f;
        returnHpL.reset();
        returnHpR.reset();
    }

    // Parameters:
    // decay:     0.0 -> 1.0 (SPACE / feedback energy)
    // warp:      0.0 -> 1.0 (SIZE / delay scaling & diffusion)
    // modDepth:  0.0 -> 1.0 (CHORUS/mod / LFO tap modulation depth)
    // shimmer:   0.0 -> 1.0 (+12 & +7 shimmer injection)
    // highDamp:  0.0 -> 1.0 (DAMP / HF absorption)
    // width:     0.0 -> 1.0 (stereo spread)
    void processSample (float inL, float inR, float& outL, float& outR,
                        float decay, float warp, float modDepth,
                        float shimmer, float highDamp, float width) noexcept
    {
        const int preLen = static_cast<int> (preDelayL.size());
        if (preLen <= 0 || shimBuf.empty())
        {
            outL = 0.0f; outR = 0.0f;
            return;
        }

        // --- Pre-delay (scaled subtly by SIZE/warp) ---
        preDelayL[static_cast<size_t> (preWriteIdx)] = inL;
        preDelayR[static_cast<size_t> (preWriteIdx)] = inR;

        const float preDelaySamples = (0.012f + juce::jlimit (0.0f, 1.0f, warp) * 0.043f)
                                      * static_cast<float> (sampleRate);
        int preReadIdx = preWriteIdx - static_cast<int> (preDelaySamples);
        while (preReadIdx < 0) preReadIdx += preLen;
        preReadIdx %= preLen;
        float diffL = preDelayL[static_cast<size_t> (preReadIdx)];
        float diffR = preDelayR[static_cast<size_t> (preReadIdx)];
        preWriteIdx = (preWriteIdx + 1) % preLen;

        // --- 4-stage allpass diffuser (cloud smearing) ---
        const float apCoeff = 0.42f + juce::jlimit (0.0f, 1.0f, warp) * 0.30f;
        for (int i = 0; i < 4; ++i)
        {
            diffL = processAllpass (allpassL[static_cast<size_t> (i)], diffL, apCoeff);
            diffR = processAllpass (allpassR[static_cast<size_t> (i)], diffR, apCoeff);
        }

        // --- Read 8 modulated FDN delay lines (Lagrange3rd) ---
        std::array<float, numLines> lineOut {};
        const double lfoRateBase = 0.26 / sampleRate; // slow, musical
        const float modExcursion = (1.2f + juce::jlimit (0.0f, 1.0f, modDepth) * 18.0f)
                                   * static_cast<float> (sampleRate / 44100.0);
        const float sizeScale = 0.78f + juce::jlimit (0.0f, 1.0f, warp) * 0.52f; // SIZE

        for (int c = 0; c < numLines; ++c)
        {
            auto& delay = fdnDelays[static_cast<size_t> (c)];
            const int maxDelay = delay.getMaximumDelayInSamples();

            // Quadrature LFO tap modulation: adjacent lines in quadrature (sin/cos relationship).
            const double phaseInc = lfoRateBase * (1.0 + 0.13 * static_cast<double> (c));
            lfoPhases[static_cast<size_t> (c)] += phaseInc;
            if (lfoPhases[static_cast<size_t> (c)] >= 1.0)
                lfoPhases[static_cast<size_t> (c)] -= 1.0;

            const double phase = lfoPhases[static_cast<size_t> (c)] * juce::MathConstants<double>::twoPi;
            // Quadrature pair: even lines use sin, odd lines use cos (90 deg offset).
            const float lfoVal = (c % 2 == 0)
                ? static_cast<float> (std::sin (phase))
                : static_cast<float> (std::cos (phase));

            float delaySamps = baseDelaySamples[static_cast<size_t> (c)] * sizeScale + lfoVal * modExcursion;
            delaySamps = juce::jlimit (4.0f, static_cast<float> (maxDelay - 4), delaySamps);

            delay.setDelay (delaySamps);
            lineOut[static_cast<size_t> (c)] = delay.popSample (0);
        }

        // --- Energy-preserving 8x8 Fast Walsh-Hadamard Transform (1/sqrt(8)) ---
        std::array<float, numLines> mixed = lineOut;
        fwht8 (mixed);
        constexpr float hadamardNorm = 0.35355339059327373f; // 1/sqrt(8)
        for (int c = 0; c < numLines; ++c)
            mixed[static_cast<size_t> (c)] *= hadamardNorm;

        // --- Feedback-loop granular shimmer tap (+12 st & +7 st) from feedback bus ---
        // Use post-Hadamard feedback bus energy (pre-injection) so harmonics bloom exponentially.
        float busL = 0.0f;
        float busR = 0.0f;
        for (int c = 0; c < numLines; ++c)
        {
            if ((c % 2) == 0) busL += mixed[static_cast<size_t> (c)];
            else              busR += mixed[static_cast<size_t> (c)];
        }
        busL *= 0.25f;
        busR *= 0.25f;
        const float shimmerTap = 0.5f * (busL + busR);

        // Write shimmer source into buffer (feedback bus tap).
        const int shimLen = static_cast<int> (shimBuf.size());
        shimBuf[static_cast<size_t> (shimWriteIdx)] = shimmerTap;

        // Dual-tap Hann-windowed granular pitch shifters.
        const float octUp    = readGrainHann (shimBuf, shimWriteIdx, shimPhaseOct);    // +12 st
        const float fifthUp  = readGrainHann (shimBuf, shimWriteIdx, shimPhaseFifth);  // +7 st

        // Advance grain phases. increment = (ratio - 1) / grainSize
        const float grainSize = static_cast<float> (shimLen);
        const float incOct   = (2.0f - 1.0f) / grainSize;               // +12 semitones = 2.0x
        const float incFifth = (1.4983070768766815f - 1.0f) / grainSize; // +7 semitones

        shimPhaseOct += incOct;
        if (shimPhaseOct >= 1.0f) shimPhaseOct -= 1.0f;
        shimPhaseFifth += incFifth;
        if (shimPhaseFifth >= 1.0f) shimPhaseFifth -= 1.0f;

        shimWriteIdx = (shimWriteIdx + 1) % shimLen;

        // Tone-control the shimmer send (keeps bloom smooth/dark) then level by SHIMMER.
        const float shimAmt = juce::jlimit (0.0f, 1.0f, shimmer);
        const float shimRaw = (octUp * 0.68f + fifthUp * 0.52f) * shimAmt * 0.45f;
        const float shimLpCoeff = juce::jlimit (0.05f, 0.45f, 0.34f - juce::jlimit (0.0f, 1.0f, highDamp) * 0.20f);
        shimmerLp += shimLpCoeff * (shimRaw - shimmerLp);
        const float shimmerInject = shimmerLp;

        // --- Per-line damping, DC block, safety limit, feedback write ---
        const float fbGain = 0.68f + std::pow (juce::jlimit (0.0f, 1.0f, decay), 0.65f) * 0.305f; // SPACE
        const float dampNorm = juce::jlimit (0.0f, 1.0f, highDamp);
        const float dampCoeff = juce::jlimit (0.02f, 0.62f,
                                              0.56f * std::exp (-2.8f * dampNorm)
                                              * (1.0f - 0.35f * juce::jlimit (0.0f, 1.0f, decay)));

        // ~15 Hz DC-blocking high-pass (1-pole) coefficient.
        const float dcR = std::exp (-juce::MathConstants<float>::twoPi * 15.0f / static_cast<float> (sampleRate));
        const float dcCoeff = juce::jlimit (0.90f, 0.9999f, dcR);

        float sumL = 0.0f;
        float sumR = 0.0f;

        for (int c = 0; c < numLines; ++c)
        {
            const size_t idx = static_cast<size_t> (c);

            // HF damping (one-pole lowpass in feedback loop)
            const float x = mixed[idx] * fbGain;
            dampState[idx] += dampCoeff * (x - dampState[idx]);
            float damped = dampState[idx];

            // 1-pole DC-blocking HP (~15 Hz) inside feedback loop
            const float dcOut = damped - dcX1[idx] + dcCoeff * dcState[idx];
            dcX1[idx] = damped;
            dcState[idx] = juce::jlimit (-2.0f, 2.0f, dcOut); // denormal/overflow guard
            const float clean = dcState[idx];

            // Soft-knee safety limiter (no blow-up / DC accumulation at high SPACE+SHIMMER)
            const float limited = std::tanh (juce::jlimit (-4.0f, 4.0f, clean * 1.15f));

            // Inject diffused stereo input + shimmer into alternating lines.
            // Shimmer is injected into the feedback/matrix path so it blooms exponentially.
            const float inject = ((c % 2) == 0)
                ? (diffL * 0.34f + shimmerInject * 0.38f)
                : (diffR * 0.34f + shimmerInject * 0.38f);

            const float toWrite = juce::jlimit (-4.0f, 4.0f, limited + inject);
            fdnDelays[idx].pushSample (0, toWrite);

            if ((c % 2) == 0) sumL += lineOut[idx];
            else              sumR += lineOut[idx];
        }

        sumL *= 0.45f;
        sumR *= 0.45f;

        // 120 Hz wet-return high-pass: removes the low-end mud that accumulates
        // when SPACE and SHIMMER are both driven hard, before width processing.
        sumL = returnHpL.processSample (0, sumL);
        sumR = returnHpR.processSample (0, sumR);

        lastFeedbackL = sumL;
        lastFeedbackR = sumR;

        // Stereo width: preserve mono-compatible mid, spread high side.
        const float mid  = 0.5f * (sumL + sumR);
        const float side = 0.5f * (sumL - sumR);
        const float bassCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 170.0f
                                                 / static_cast<float> (sampleRate));
        sideLowState += bassCoeff * (side - sideLowState);
        const float sideHigh = (side - sideLowState) * (0.35f + 0.75f * juce::jlimit (0.0f, 1.0f, width));
        const float warmMid = mid + sideLowState * 0.16f;
        outL = warmMid + sideHigh;
        outR = warmMid - sideHigh;
    }

private:
    struct AllpassStage
    {
        std::vector<float> buf;
        int idx = 0;
    };

    static inline float processAllpass (AllpassStage& ap, float input, float coeff) noexcept
    {
        const int len = static_cast<int> (ap.buf.size());
        if (len <= 0) return input;
        const int idx = ap.idx % len;
        const float bufOut = ap.buf[static_cast<size_t> (idx)];
        const float out = -input * coeff + bufOut;
        ap.buf[static_cast<size_t> (idx)] = juce::jlimit (-4.0f, 4.0f, input + bufOut * coeff);
        ap.idx = (idx + 1) % len;
        return out;
    }

    // Dual-tap Hann-windowed granular read (pitch shifter).
    // phase is [0,1) normalized grain phase; increment controls pitch ratio.
    static inline float readGrainHann (const std::vector<float>& buf, int writeIdx, float phase) noexcept
    {
        const int len = static_cast<int> (buf.size());
        if (len < 4)
            return 0.0f;

        const float pA = phase - std::floor (phase);
        float pB = pA + 0.5f;
        pB -= std::floor (pB);

        // Map phase to read offset behind write head (1 grain window).
        const float maxOffset = static_cast<float> (len - 4);
        const float offsetA = (1.0f - pA) * maxOffset;
        const float offsetB = (1.0f - pB) * maxOffset;

        auto readLinear = [&] (float offset) -> float
        {
            float readPos = static_cast<float> (writeIdx) - offset;
            while (readPos < 0.0f) readPos += static_cast<float> (len);
            while (readPos >= static_cast<float> (len)) readPos -= static_cast<float> (len);
            const int i0 = static_cast<int> (readPos) % len;
            const int i1 = (i0 + 1) % len;
            const float frac = readPos - std::floor (readPos);
            return buf[static_cast<size_t> (i0)] * (1.0f - frac) + buf[static_cast<size_t> (i1)] * frac;
        };

        // Hann windows for equal-power crossfade between dual taps.
        const float wA = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * pA);
        const float wB = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * pB);

        return readLinear (offsetA) * wA + readLinear (offsetB) * wB;
    }

    static constexpr int numLines = 8;

    static inline void fwht8 (std::array<float, numLines>& data) noexcept
    {
        // In-place Fast Walsh-Hadamard Transform (radix-2), length 8.
        for (int step = 1; step < numLines; step <<= 1)
        {
            for (int i = 0; i < numLines; i += (step << 1))
            {
                for (int j = 0; j < step; ++j)
                {
                    const float a = data[static_cast<size_t> (i + j)];
                    const float b = data[static_cast<size_t> (i + j + step)];
                    data[static_cast<size_t> (i + j)] = a + b;
                    data[static_cast<size_t> (i + j + step)] = a - b;
                }
            }
        }
    }
    double sampleRate = 44100.0;

    std::vector<float> preDelayL, preDelayR;
    int preWriteIdx = 0;

    std::array<AllpassStage, 4> allpassL, allpassR;

    std::array<juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>, numLines> fdnDelays;
    std::array<float, numLines> baseDelaySamples {};
    std::array<double, numLines> lfoPhases {};
    std::array<float, numLines> dampState {};
    std::array<float, numLines> dcState {};
    std::array<float, numLines> dcX1 {};

    std::vector<float> shimBuf;
    int shimWriteIdx = 0;
    float shimPhaseOct = 0.0f;
    float shimPhaseFifth = 0.0f;
    float shimmerLp = 0.0f;

    float lastFeedbackL = 0.0f;
    float lastFeedbackR = 0.0f;
    float sideLowState = 0.0f;

    // Pre-allocated wet-return clarity filters (120 Hz, Butterworth Q).
    juce::dsp::StateVariableTPTFilter<float> returnHpL, returnHpR;
};
