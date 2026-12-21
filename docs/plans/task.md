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
