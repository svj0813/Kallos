cmake_minimum_required(VERSION 3.22)

project(Kallos VERSION 1.0.0)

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

juce_add_plugin(Kallos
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
    NEEDS_WEB_BROWSER TRUE
    PRODUCT_NAME "Kallos Ambient Engine"
)

juce_generate_juce_header(Kallos)

juce_add_binary_data(KallosAssets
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
# with the artwork BinaryData used by the native UI. Every emitted file under
# WebUI/dist (JS, CSS, SVG, fonts, ...) is bundled so runtime needs no files
# on disk.
file(GLOB_RECURSE HALO_WEBUI_FILES CONFIGURE_DEPENDS
    RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}
    WebUI/dist/*)
juce_add_binary_data(HaloWebUI
    NAMESPACE HaloWebUIData
    HEADER_NAME HaloWebUIData.h
    SOURCES ${HALO_WEBUI_FILES}
)

target_sources(Kallos
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/UI/KallosTheme.h
        Source/UI/KallosLookAndFeel.h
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
        Source/DSP/EngineSlot.h
        Source/DSP/PresetBank.h
        Source/DSP/SetlistManager.h
)

target_compile_options(Kallos PRIVATE $<$<CONFIG:Release>:-O3 -ffast-math -fno-finite-math-only>)

target_compile_definitions(Kallos
    PUBLIC
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Kallos
    PRIVATE
        KallosAssets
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

# Custom standalone application: requests a 512-sample audio device buffer at
# startup so Linux (PipeWire/ALSA) and mobile never starve (GitHub Issue #2).
target_sources (Kallos_Standalone PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions (Kallos_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP)

# Headless offline DSP verification suite (CTest).
enable_testing()
add_executable(KallosDspTests Source/Tests/KallosDspTests.cpp)
target_include_directories(KallosDspTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
    ${CMAKE_CURRENT_BINARY_DIR}/Kallos_artefacts/JuceLibraryCode
    ${CMAKE_CURRENT_BINARY_DIR}/juce_binarydata_KallosAssets/JuceLibraryCode
    ${CMAKE_CURRENT_BINARY_DIR}/juce_binarydata_HaloWebUI/JuceLibraryCode
)
# Pull header include paths from the JUCE module interface targets without
# compiling the JUCE module sources a second time (Kallos already contains
# them).
foreach(_kallos_mod
        juce_audio_plugin_client juce_audio_processors juce_audio_processors_headless
        juce_gui_extra juce_gui_basics juce_graphics juce_events juce_core
        juce_data_structures juce_audio_basics juce_audio_utils juce_audio_formats
        juce_audio_devices juce_dsp juce_opengl)
    if(TARGET juce::${_kallos_mod})
        get_target_property(_kallos_incs juce::${_kallos_mod} INTERFACE_INCLUDE_DIRECTORIES)
        if(_kallos_incs)
            target_include_directories(KallosDspTests PRIVATE ${_kallos_incs})
        endif()
    endif()
endforeach()
target_link_libraries(KallosDspTests PRIVATE Kallos)
add_test(NAME KallosDspTests COMMAND KallosDspTests)
