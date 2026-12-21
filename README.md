# KALLOS ENGINE

**An atmospheric cinematic wavetable & shimmer synthesizer built with JUCE 9 (C++20).**

Inspired by boutique scoring instruments like **Spitfire Audio (LABS / Albion)** and **ffosso**, Halo Engine pairs a tactile 2D Timbre & Shimmer Morph Pad with a lush Feedback Delay Network (FDN) shimmer reverb cloud, multi-voice unison oscillators, and live performance setlist management.

---

## Core Features

* **2D Timbre & Shimmer Morph Pad:** Expressive X/Y performance pad dynamically interpolating wavetable position, filter cutoff, harmonic brightness, and shimmer bloom.
* **FDN Shimmer & Cloud Tank:** Multi-tap stereo Feedback Delay Network with octave shimmer pitch-shifting, cloud diffusion (`SIZE`), stereo chorus modulation (`CHORUS`), and high-frequency air damping (`DAMP`).
* **Stage Performance Architecture:**
  * Dedicated **STAGE** and **SYNTH ENGINE** views separating live performance controls from deep synthesis routing.
  * Integrated **Setlist Manager** with root key, octave transposition (`LOW` / `MID` / `HIGH`), drone hold (`DRONE`), and instant swell triggers.
  * Real-time **Parameter & Shimmer Visualizer** displaying live stereo oscilloscope traces alongside active parameter telemetry.
* **Zero-Clip DSP Engine:** Per-sample parameter smoothing and analog-style `tanh` soft-limiting on the master bus for click-free automation and warm harmonic saturation.

---

## Project Architecture

    HaloEngine/
    ├── CMakeLists.txt              # JUCE 9 CMake build configuration (Standalone & VST3)
    └── Source/
        ├── PluginProcessor.h/.cpp  # Audio DSP engine, APVTS state, FDN shimmer tank, MIDI processing
        └── PluginEditor.h/.cpp     # Custom JUCE UI, Morph Pad, Setlist bar, Visualizer & LookAndFeel

* **Tech Stack:** 100% Native C++20 & JUCE 9 (`AudioProcessorValueTreeState` parameter management).
* **Supported Formats:** Linux Standalone & VST3.

---

## Building from Source (Fedora / Linux)

Use **Ninja** with Link-Time Optimization (`LTO`) disabled for fast incremental builds (~3–5 seconds):

    # Configure Release build
    cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF

    # Build Standalone binary
    cmake --build build-release --target HaloEngine_Standalone -- -j 2

    # Launch Standalone
    ./build-release/HaloEngine_artefacts/Release/Standalone/"Kallos Ambient Engine"

---

## Development Roadmap

- [x] Header `MASTER_VOL` control, compact 2-row Reverb & Shimmer layout, and live Parameter Visualizer
- [x] Per-sample parameter smoothing and `tanh` soft-limiter in `processBlock`
- [ ] **MIDI Integration:** Native `CC 1` (Mod Wheel) & `CC 11` (Expression) mapping + right-click MIDI Learn persisted in plugin state
- [ ] **Boutique Visual Overhaul (Spitfire / ffosso Aesthetic):** Embedded atmospheric background textures (`juce_add_binary_data`), 60fps animated hero Morph Orb with luminescent trails, and minimalist macro controls
- [ ] **Organic DSP Polish:** Tape wow/flutter pitch drift, filtered air/felt texture layer routed into the shimmer tank, and curated cinematic factory presets
