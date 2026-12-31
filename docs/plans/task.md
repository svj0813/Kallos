| id | task | status | notes |
| --- | --- | --- | --- |
| halo-ui-1 | Rewrite hardware LookAndFeel, fonts, chassis cache, OLED scope, switches | done | Source/PluginEditor.h/.cpp |
| halo-ui-2 | Build HaloEngine_Standalone with -j 2 | done | Build passed |
| halo-warm-1 | Warm cinematic headroom (-9 dB sum, 8.2 kHz master LP, shimmer damping) | done | PluginProcessor.cpp, SupermassiveTank.h |
| halo-glide-1 | 150-250 ms parameter glides + constant-power preset/key/drone crossfades | done | PluginProcessor.h/.cpp, PluginEditor.cpp |
| halo-preset-1 | 12 curated presets with category/pack/isPremium metadata | done | Source/DSP/PresetBank.h |
| halo-verify-1 | Build HaloEngine_Standalone with -j 2 | done | exit 0 |
| halo-seamless-1 | 400 ms S-curve preset transition + 380 ms preset parameter glides | done | PluginProcessor.h/.cpp, build passed |
| halo-ui-labels | Tighten silkscreen tracking to 0.09 and widen ENGINE labels to stop ellipsis | done | Source/PluginEditor.h/.cpp |
| halo-ui-standalone | Native title bar in standalone + AUDIO / MIDI settings button in header | done | Source/PluginEditor.h/.cpp |
| halo-verify-2 | Build HaloEngine_Standalone with -j 2 | done | exit 0 |
| halo-ui-window | Remove native title bar toggle; centre standalone window at editor size | done | Source/PluginEditor.cpp |
| halo-verify-3 | Build HaloEngine_Standalone with -j 2 | done | exit 0 |
| halo-glide-2 | 550 ms preset duck/bloom envelope + 520 ms preset smoother ramps | done | Source/PluginProcessor.h/.cpp |
| halo-verify-4 | Build HaloEngine_Standalone with -j 2 | done | exit 0 |
| halo-glide-3 | 340 ms dip to 0.35 floor + 680 ms preset smoother ramps | done | Source/PluginProcessor.h/.cpp |
| halo-verify-5 | Build HaloEngine_Standalone with -j 2 | done | exit 0 |
| halo-ui-modularize-1 | Extract HaloTheme.h and HaloLookAndFeel.h/.cpp from PluginEditor | done | Source/UI/*, CMakeLists.txt, PluginEditor.h |
| halo-verify-6 | Build HaloEngine_Standalone with -j 2 | done | exit 0 |
| halo-ui-modularize-2 | Extract MorphPadComponent into Source/UI/MorphPad.h/.cpp | done | CMakeLists.txt, PluginEditor.h |
| halo-morph-feel-1 | Spring-damped puck ballistics + 20-point luminescent velocity trail at 60 Hz | done | Source/UI/MorphPad.h/.cpp |
| halo-verify-7 | Build HaloEngine_Standalone with -j 2 | done | exit 0 |
| halo-ui-polish-1 | Redesign Morph Pad obsidian spectral field, hairline reticle, spline ribbon, machined puck | done | Source/UI/MorphPad.h/.cpp; build exit 0 |
| halo-ui-polish-2 | Rework Stage footer ARP/CHORD pill strip, macro wells, artwork hierarchy | done | Source/UI/StageView.cpp, FlexPackBrowserComponent.cpp, HaloLookAndFeel.cpp; build exit 0 |
| halo-ui-polish-3 | Suppress standalone input-muted banner via standalone holder default | done | Source/PluginEditor.cpp; banner hidden before wrapper reads value |
| halo-verify-8 | Build HaloEngine_Standalone with -j 2 | done | exit 0; standalone linked |
| halo-dsp-harden-1 | 120 Hz wet-return HP, unison spread, -0.3 dBTP soft-knee safety limiter | done | Source/PluginProcessor.cpp, Source/DSP/SupermassiveTank.h; build exit 0 |
| halo-state-1 | Harden/verify full APVTS state persistence without clicks | done | Source/PluginProcessor.cpp; copyState/replaceState + version stamp |
| halo-verify-9 | Build HaloEngine_Standalone + HaloEngine_VST3 with -j 2 | done | exit 0; standalone + VST3 linked |
| halo-preset-audit-1 | Normalize 12 existing patches for loudness, morph corners, ARP defaults, distinct accents | done | Source/DSP/PresetBank.h; finalizePresetList normalization |
| halo-preset-add-1 | Add signature patches 13-22 with FACTORY/PRO metadata, all unlocked | done | Source/DSP/PresetBank.h; 22 named patches, 5 FACTORY + 5 PRO new-tier split |
| halo-preset-ui-1 | Bind per-patch accent to Morph Pad tint and dynamic preset counts | done | Source/PluginEditor.cpp, Source/UI/FlexPackBrowserComponent.cpp; dynamic counts verified |
| halo-verify-10 | Build Standalone + VST3 with -j 2 after preset expansion | done | exit 0; standalone + VST3 linked; git diff --check clean |
| halo-webui-scaffold-1 | Scaffold Vite + React + TypeScript WebUI dashboard and bridge | done | WebUI/; 960x620 KALLOS frontend, 60fps XY canvas, macros, presets, dock |
| halo-web-bridge-1 | Wire JUCE 9 relays, telemetry, preset events, embedded resources | done | Source/PluginEditor.h/.cpp; 8 macros + master + XY + dock relays, telemetry, select/init/save/setActiveTab |
| halo-web-cmake-1 | Enable juce_gui_extra, JUCE_WEB_BROWSER=1, HaloWebUI binary data | done | CMakeLists.txt; recursive WebUI/dist embedding in HaloWebUIData |
| halo-web-verify-1 | Build WebUI/dist and both plugin targets with -j 2 | done | npm run build exit 0; Kallos_Standalone + Kallos_VST3 exit 0 |
| kallos-shell-1 | Build React UI shell: 5 tabs, Rive Morph Orb (OrbMachine, morphX/morphY), 4 vector knobs, motion tilts + page transitions, onParameterChange sink | done | WebUI/src/*, package.json; npm run build + tsc exit 0; headless Firefox render checked; kallos-orb.riv still to be added |
| kallos-webui-lite-1 | Add static/lite flag bypassing TiltPanel 3D transforms, motion/react transitions, and Rive/WASM loading for WebKitGTK | done | WebUI/src/uiMode.ts, App/TiltPanel/MorphOrb/RiveOrb, styles.css; npm build + Kallos_Standalone build exit 0; lite Firefox loads no motion/Rive chunks or rive.wasm |
| kallos-stage-1 | Finish Stage / Performance view: DRONE_LEVEL, DRONE_OCTAVE, DRONE_ACTIVE, DRONE_KEY, SWELL_ACTIVE, ARP_MODE, ARP_RATE, ARP_VOICING, ARP_STRUM_MS wired via onParameterChange under lite-mode rules | done | WebUI/src/components/StageView.tsx, App.tsx, styles.css; npm run build exit 0 |
| kallos-presets-1 | Replace Preset Browser placeholder with lite-mode factory/pro/user browser: search, category filters, active highlight, init/save via JUCE bridge | done | WebUI/src/components/PresetBrowserView.tsx, App.tsx, styles.css; npm run build exit 0; lite Firefox render checked |
| kallos-setlist-1 | Replace Setlist Manager placeholder with lite-mode setlist ordering/song-switching view wired to native setlist state and JUCE bridge telemetry/native functions | done | WebUI/src/components/SetlistManagerView.tsx, juceBridge.ts, App.tsx, styles.css, Source/PluginEditor.*, Source/DSP/SetlistManager.h; npm run build + Kallos_Standalone build exit 0; lite Firefox render checked |
| kallos-settings-1 | Replace Settings placeholder with lite-mode settings view wired to TIMBRE/SPACE/CHORUS/DAMP/AIR relays and native audio/MIDI bridge calls (open audio settings, MIDI learn/clear/status) | done | WebUI/src/components/SettingsView.tsx, juceBridge.ts, parameters.ts, App.tsx, styles.css, Source/PluginEditor.*; npm run build + Kallos_Standalone build exit 0; lite Firefox render checked |
| halo-dsp-issue-1 | Locked 24 kHz internal engine rate, 32-sample block vectorization, linear upsampling to host output, zero audio-thread allocs | done | Source/PluginProcessor.h/.cpp; Kallos + Kallos_Standalone + Kallos_VST3 build -j 2 exit 0 |
| halo-dsp-issue-2 | Default standalone audio device buffer size to 512 samples at startup (Linux PipeWire/ALSA + mobile) | done | Source/StandaloneApp.cpp + JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP + CMakeLists.txt; Kallos_Standalone build -j 2 exit 0 |
| issue-1 | Lock internal DSP engine at 24 kHz with 32-sample block vectorization + linear upsampling to host output, zero audio-thread allocations | done | Source/PluginProcessor.h/.cpp; engine + resampler ring pre-allocated; Standalone + VST3 build exit 0 |
| issue-2 | Default standalone audio device buffer size to 512 samples on startup | done | Source/StandaloneApp.cpp + CMakeLists.txt (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP); 512-sample buffer at device creation |
| issue-3 | Dual-engine parallel equal-power crossfade for click-free preset switching | done | Source/DSP/EngineSlot.h, Source/PluginProcessor.h/.cpp, Source/DSP/WavetableOsc.h, CMakeLists.txt; two pre-allocated 24 kHz EngineSlot instances, 200 ms cos/sin crossfade, outgoing slot deactivated after fade, zero audio-thread allocations; Kallos + Kallos_Standalone + Kallos_VST3 build -j 2 exit 0 |
| kallos-dsp-telemetry-1 | Add lock-free AudioTelemetry DSP profiling (block us, CPU load %%, overruns) to processor and WebUI telemetry state | done | Source/PluginProcessor.h/.cpp, Source/PluginEditor.cpp, WebUI/src/juceBridge.ts |
| kallos-dsp-tests-1 | Add KallosDspTests CTest offline verification suite (rates, crossfade clicks, limiter, zero-alloc steady state) | done | Source/Tests/KallosDspTests.cpp, CMakeLists.txt; ctest 1/1 passed |
