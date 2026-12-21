cmake_minimum_required(VERSION 3.22)

project(HaloEngine VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

add_subdirectory(/home/shauryaj/AudioDev/JUCE JUCE)

FetchContent_Declare(melatonin_inspector
    GIT_REPOSITORY https://github.com/sudara/melatonin_inspector.git
    GIT_TAG        main
    GIT_SHALLOW    TRUE
    SOURCE_DIR     ${CMAKE_CURRENT_BINARY_DIR}/melatonin_inspector
)
FetchContent_MakeAvailable(melatonin_inspector)

juce_add_plugin(HaloEngine
    COMPANY_NAME "ShawarmaAudio"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Shwr
    PLUGIN_CODE Klls
    FORMATS VST3 Standalone
    PRODUCT_NAME "Kallos Ambient Engine"
)

juce_generate_juce_header(HaloEngine)

juce_add_binary_data(HaloEngineAssets
    SOURCES
        Assets/studio_nebula_bg.png
        Assets/film_grain_overlay.png
        Assets/art_crystal_halo.png
        Assets/art_cathedral_choir.png
        Assets/art_supersaw_horizon.png
        Assets/art_bowed_cello.png
        Assets/art_celestial_harp.png
        Assets/art_velvet_sanctuary.png
)

# Embedded Vite/React WebUI. A dedicated namespace/header avoids colliding
# with the artwork BinaryData used by the native UI.
juce_add_binary_data(HaloWebUI
    NAMESPACE HaloWebUIData
    HEADER_NAME HaloWebUIData.h
    SOURCES
        WebUI/dist/index.html
        WebUI/dist/assets/index.js
)

target_sources(HaloEngine
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/UI/HaloTheme.h
        Source/UI/HaloLookAndFeel.h
        Source/UI/HaloLookAndFeel.cpp
        Source/UI/MidiLearnableSlider.h
        Source/UI/WavetablePreviewComponent.h
        Source/UI/FlexPackBrowserComponent.h
        Source/UI/FlexPackBrowserComponent.cpp
        Source/UI/MorphPad.h
        Source/UI/MorphPad.cpp
        Source/UI/StageView.h
        Source/UI/StageView.cpp
        Source/UI/EngineView.h
        Source/UI/EngineView.cpp
        Source/DSP/SupermassiveTank.h
        Source/DSP/AmbientArpEngine.h
        Source/DSP/WavetableOsc.h
        Source/DSP/ModFilterEngine.h
        Source/DSP/PresetBank.h
        Source/DSP/SetlistManager.h
)

target_compile_definitions(HaloEngine
    PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(HaloEngine
    PRIVATE
        HaloEngineAssets
        HaloWebUI
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_opengl
        $<$<CONFIG:Debug>:melatonin_inspector>
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
