cmake_minimum_required(VERSION 3.22)
project(DronezProcessor VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── Locate JUCE ────────────────────────────────────────────────────────────────
# Reuse JUCE already fetched by the juce-spike build if it exists, so a
# network download is not required on the same machine.  Falls through to a
# fresh FetchContent clone otherwise.

set(_JUCE_SPIKE_CACHE "${CMAKE_CURRENT_LIST_DIR}/../juce-spike/build/_deps/juce-src")
if (EXISTS "${_JUCE_SPIKE_CACHE}/CMakeLists.txt")
    message(STATUS "Reusing JUCE from spike cache: ${_JUCE_SPIKE_CACHE}")
    set(FETCHCONTENT_SOURCE_DIR_JUCE "${_JUCE_SPIKE_CACHE}")
else()
    message(STATUS "JUCE spike cache not found — will download JUCE 7.0.9 (~90 MB)")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.9
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(JUCE)

# ── Plugin target ──────────────────────────────────────────────────────────────
# juce_add_plugin creates one CMake target per requested format.
# DronezProcessor_Standalone — native executable (always built)
# DronezProcessor_VST3       — .vst3 bundle (built when FORMATS includes VST3)
#
# Both share PluginProcessor.cpp / PluginEditor.cpp.

juce_add_plugin(DronezProcessor
    PRODUCT_NAME              "Dronez"
    COMPANY_NAME              "Dronez"
    BUNDLE_ID                 "com.dronez.processor"
    PLUGIN_MANUFACTURER_CODE  "Drnz"
    PLUGIN_CODE               "Dro1"
    VERSION                   "0.2.0"

    # Build both standalone executable and VST3 plugin bundle.
    # Standalone is the primary target; VST3 proves the plugin plumbing works.
    FORMATS                   Standalone VST3

    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE

    # 0-in / 2-out stereo synth
    PLUGIN_MANUFACTURER_CODE  "Drnz"
    PLUGIN_CODE               "Dro1"

    EDITOR_WANTS_KEYBOARD_FOCUS FALSE

    VST3_CATEGORIES           "Instrument"
)

juce_generate_juce_header(DronezProcessor)

target_sources(DronezProcessor PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(DronezProcessor PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    # Silence the "preferred channel configs" deprecation warning in JUCE 7
    JUCE_SILENCE_XCODE_15_LINKER_WARNING=1
)

if (MSVC)
    target_compile_options(DronezProcessor PRIVATE /utf-8)
endif()

target_link_libraries(DronezProcessor
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client   # standalone + VST3 entry points
        juce::juce_audio_processors      # AudioProcessor, APVTS
        juce::juce_audio_utils           # AudioAppComponent (used by Standalone wrapper)
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp                   # dsp::Reverb
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
