// Headless offline DSP verification suite for Kallos.
// Renders processBlock() directly at several host sample rates and checks:
//   1. finite, non-zero audio output
//   2. sample-to-sample continuity through a 200 ms preset crossfade
//   3. -0.3 dBTP safety limiter compliance
//   4. steady-state execution without crashes or heap allocations
//   5. real-time DSP telemetry updates

#include "PluginProcessor.h"
#include "DSP/PresetBank.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <new>
#include <string>
#include <vector>

//==============================================================================
// Allocation counter: enabled only around steady-state processBlock calls.
namespace
{
std::atomic<bool>     gTrackAllocs { false };
std::atomic<uint64_t> gAllocCount  { 0 };
}

void* operator new (std::size_t size)
{
    if (gTrackAllocs.load (std::memory_order_relaxed))
        gAllocCount.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (size == 0 ? 1 : size))
        return p;
    throw std::bad_alloc();
}

void* operator new[] (std::size_t size) { return operator new (size); }
void* operator new (std::size_t size, const std::nothrow_t&) noexcept
{
    if (gTrackAllocs.load (std::memory_order_relaxed))
        gAllocCount.fetch_add (1, std::memory_order_relaxed);
    return std::malloc (size == 0 ? 1 : size);
}
void* operator new[] (std::size_t size, const std::nothrow_t&) noexcept { return operator new (size, std::nothrow); }

void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete[] (void* p, const std::nothrow_t&) noexcept { std::free (p); }

//==============================================================================
namespace
{
constexpr float kSafetyCeiling = 0.96593273f; // -0.3 dBTP

int gFailures = 0;

void check (bool condition, const std::string& label)
{
    if (! condition)
    {
        ++gFailures;
        std::printf ("  [FAIL] %s\n", label.c_str());
    }
    else
    {
        std::printf ("  [PASS] %s\n", label.c_str());
    }
}

struct BlockStats
{
    bool   allFinite   = true;
    bool   allNonZero  = false;
    float  peak        = 0.0f;
    float  maxDelta    = 0.0f;
    double sumSquares  = 0.0;
    uint64_t samples   = 0;
    uint64_t allocs    = 0;
    float  lastL       = 0.0f;
    float  lastR       = 0.0f;
    bool   hasLast     = false;
};

void setParam (KallosAudioProcessor& p, const char* id, float plainValue)
{
    if (auto* param = p.apvts.getParameter (id))
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
}

// Renders one block and accumulates statistics.
void renderBlock (KallosAudioProcessor& p,
                  juce::AudioBuffer<float>& buffer,
                  juce::MidiBuffer& midi,
                  BlockStats& stats,
                  bool trackSelection)
{
    if (trackSelection)
    {
        std::atomic_store_explicit (&gTrackAllocs, true, std::memory_order_relaxed);
    }

    p.processBlock (buffer, midi);

    if (trackSelection)
    {
        std::atomic_store_explicit (&gTrackAllocs, false, std::memory_order_relaxed);
        stats.allocs = gAllocCount.load (std::memory_order_relaxed);
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float v = data[i];
            if (! std::isfinite (v))
                stats.allFinite = false;

            const float av = std::abs (v);
            if (av > stats.peak)
                stats.peak = av;
            if (av > 0.0f)
                stats.allNonZero = true;

            stats.sumSquares += static_cast<double> (v) * static_cast<double> (v);
            ++stats.samples;
        }
    }

    // Sample-to-sample deltas are measured on the left channel (mono-safe).
    const auto* dataL = buffer.getReadPointer (0);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float v = dataL[i];
        if (stats.hasLast)
        {
            const float d = std::abs (v - stats.lastL);
            if (d > stats.maxDelta)
                stats.maxDelta = d;
        }
        stats.lastL = v;
        stats.hasLast = true;
    }
}

struct ProcessorHarness
{
    KallosAudioProcessor processor;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    int blockSize = 512;

    void prepare (double sampleRate, int bs = 512)
    {
        blockSize = bs;
        processor.setRateAndBufferSizeDetails (sampleRate, blockSize);
        processor.prepareToPlay (sampleRate, blockSize);
        buffer.setSize (2, blockSize);
        buffer.clear();
        midi.clear();
    }

    void resetAudio()
    {
        buffer.clear();
    }
};

//==============================================================================
void testSampleRate (double sampleRate)
{
    std::printf ("\n=== Sample rate %.1f Hz ===\n", sampleRate);
    ProcessorHarness h;
    h.prepare (sampleRate, 512);

    setParam (h.processor, "DRONE_ON", 1.0f);
    setParam (h.processor, "DRONE_LEVEL", 0.72f);
    setParam (h.processor, "MASTER_VOL", 0.85f);
    setParam (h.processor, "ARP_MODE", 0.0f);
    setParam (h.processor, "KEY_DETECT_ON", 1.0f);

    BlockStats renderStats;
    const int totalBlocks = static_cast<int> (sampleRate / 512.0) + 1; // ~1 second

    // First block: start a note so there is a clear voice source.
    h.midi.addEvent (juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (100)), 0);
    for (int b = 0; b < totalBlocks; ++b)
    {
        if (b > 0)
            h.midi.clear();
        h.resetAudio();
        renderBlock (h.processor, h.buffer, h.midi, renderStats, false);
    }

    check (renderStats.allFinite, "all output samples are finite");
    check (renderStats.allNonZero, "output is non-zero");
    const double rms = std::sqrt (renderStats.sumSquares / static_cast<double> (juce::jmax<uint64_t> (1, renderStats.samples)));
    check (rms > 1.0e-5, "output RMS > -100 dBFS (rms=" + std::to_string (rms) + ")");
    check (renderStats.peak <= kSafetyCeiling + 1.0e-4f,
           "peak respects -0.3 dBTP ceiling (peak=" + std::to_string (renderStats.peak) + ")");

    const float durationUs = h.processor.telemetry.processBlockDurationUs.load (std::memory_order_relaxed);
    const float cpuLoad = h.processor.telemetry.dspCpuLoadPercent.load (std::memory_order_relaxed);
    const uint64_t blocks = h.processor.telemetry.blocksProcessed.load (std::memory_order_relaxed);
    check (durationUs > 0.0f, "telemetry processBlock duration is populated");
    check (cpuLoad > 0.0f && std::isfinite (cpuLoad), "telemetry DSP CPU load is populated");
    check (blocks == static_cast<uint64_t> (totalBlocks), "telemetry block counter matches render count");

    // Steady-state allocation check (no MIDI, ARP off, engine warmed up).
    h.midi.clear();
    BlockStats steadyStats;
    for (int b = 0; b < 30; ++b)
    {
        h.resetAudio();
        juce::MidiBuffer empty;
        h.midi.swapWith (empty);
        BlockStats warm;
        renderBlock (h.processor, h.buffer, h.midi, warm, false);
    }
    std::atomic_store_explicit (&gAllocCount, uint64_t (0), std::memory_order_relaxed);
    for (int b = 0; b < 40; ++b)
    {
        h.resetAudio();
        juce::MidiBuffer empty;
        h.midi.swapWith (empty);
        renderBlock (h.processor, h.buffer, h.midi, steadyStats, true);
    }
    check (steadyStats.allFinite, "steady-state output is finite");
    check (steadyStats.allocs == 0,
           "steady-state processBlock makes zero heap allocations (allocs=" + std::to_string (steadyStats.allocs) + ")");
}

//==============================================================================
void testCrossfadeContinuity()
{
    const double sampleRate = 48000.0;
    std::printf ("\n=== 200 ms preset crossfade continuity @ %.1f Hz ===\n", sampleRate);
    ProcessorHarness h;
    h.prepare (sampleRate, 512);
    h.processor.setPresetCrossfadeMs (200.0f);

    // Start on a known preset then render to steady state with a held note.
    HaloPresetBank::applyPreset (h.processor.apvts, 0);
    h.processor.triggerPresetTransition();
    h.midi.addEvent (juce::MidiMessage::noteOn (1, 60, static_cast<juce::uint8> (100)), 0);

    BlockStats warm;
    for (int b = 0; b < 60; ++b) // ~0.64 s
    {
        if (b > 0)
            h.midi.clear();
        h.resetAudio();
        renderBlock (h.processor, h.buffer, h.midi, warm, false);
    }

    // Establish baseline sample-to-sample delta without a crossfade.
    BlockStats baseline;
    baseline.lastL = h.buffer.getSample (0, h.blockSize - 1);
    baseline.hasLast = true;
    for (int b = 0; b < 10; ++b)
    {
        h.midi.clear();
        h.resetAudio();
        renderBlock (h.processor, h.buffer, h.midi, baseline, false);
    }

    // Change preset and start the 200 ms equal-power crossfade.
    HaloPresetBank::applyPreset (h.processor.apvts, 7);
    h.processor.triggerPresetTransition();

    BlockStats fade;
    fade.lastL = h.buffer.getSample (0, h.blockSize - 1);
    fade.hasLast = true;
    const int fadeBlocks = static_cast<int> (std::ceil (0.40 * sampleRate / h.blockSize)); // 400 ms window covers 200 ms fade
    for (int b = 0; b < fadeBlocks; ++b)
    {
        h.midi.clear();
        h.resetAudio();
        renderBlock (h.processor, h.buffer, h.midi, fade, false);
    }

    std::printf ("  baseline max delta=%.6f  crossfade max delta=%.6f\n",
                 baseline.maxDelta, fade.maxDelta);
    check (fade.allFinite, "crossfade output is finite");
    // A click is a large discontinuity. The 24 kHz -> host upsampler and the
    // equal-power cos/sin fade keep deltas small and bounded. Allow a generous
    // multiple of the steady-state baseline but block real click-sized jumps.
    const float allowed = juce::jmax (0.20f, baseline.maxDelta * 4.0f);
    check (fade.maxDelta <= allowed,
           "no click-sized discontinuity during 200 ms crossfade (maxDelta=" + std::to_string (fade.maxDelta)
           + " allowed=" + std::to_string (allowed) + ")");
}

//==============================================================================
void testSafetyLimiter()
{
    const double sampleRate = 48000.0;
    std::printf ("\n=== -0.3 dBTP safety limiter @ %.1f Hz ===\n", sampleRate);
    ProcessorHarness h;
    h.prepare (sampleRate, 512);

    // Drive the engine as hot as possible.
    setParam (h.processor, "MASTER_VOL", 1.5f);
    setParam (h.processor, "DRONE_LEVEL", 1.0f);
    setParam (h.processor, "DRONE_ON", 1.0f);
    setParam (h.processor, "OSC_A_LEVEL", 1.0f);
    setParam (h.processor, "OSC_B_LEVEL", 1.0f);
    setParam (h.processor, "VOICE_SUB", 1.0f);
    setParam (h.processor, "VOICE_ROOT", 1.0f);
    setParam (h.processor, "VOICE_FIFTH", 1.0f);
    setParam (h.processor, "VOICE_OCT", 1.0f);
    setParam (h.processor, "VOICE_NINTH", 1.0f);
    setParam (h.processor, "VOICE_HIGH", 1.0f);
    setParam (h.processor, "AMBIENCE_MIX", 1.0f);
    setParam (h.processor, "SHIMMER_AMT", 1.0f);
    setParam (h.processor, "SYNTH_DRIVE", 1.0f);
    setParam (h.processor, "SYNTH_RES", 1.0f);
    setParam (h.processor, "PRAYER_MACRO", 1.0f);
    setParam (h.processor, "ARP_MODE", 0.0f);

    // Push a full chord plus the drone.
    for (int n = 48; n <= 72; n += 3)
        h.midi.addEvent (juce::MidiMessage::noteOn (1, n, static_cast<juce::uint8> (127)), 0);

    BlockStats stats;
    const int blocks = static_cast<int> (2.0 * sampleRate / h.blockSize);
    for (int b = 0; b < blocks; ++b)
    {
        if (b > 0)
            h.midi.clear();
        h.resetAudio();
        renderBlock (h.processor, h.buffer, h.midi, stats, false);
    }

    std::printf ("  observed peak=%.8f (ceiling=%.8f)\n", stats.peak, kSafetyCeiling);
    check (stats.allFinite, "limiter output is finite");
    check (stats.allNonZero, "limiter test produced audio");
    check (stats.peak <= kSafetyCeiling + 1.0e-4f, "output never exceeds -0.3 dBTP ceiling");
}
} // namespace

//==============================================================================
int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::printf ("Kallos DSP offline verification suite\n");

    testSampleRate (44100.0);
    testSampleRate (48000.0);
    testSampleRate (96000.0);
    testCrossfadeContinuity();
    testSafetyLimiter();

    if (gFailures == 0)
    {
        std::printf ("\nAll DSP tests passed.\n");
        return 0;
    }

    std::printf ("\n%d DSP test check(s) FAILED.\n", gFailures);
    return 1;
}
