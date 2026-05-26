cmake_minimum_required(VERSION 3.22)
project(DronezSpike VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── Fetch JUCE ─────────────────────────────────────────────────────────────────
# Downloads JUCE from GitHub on first configure (~90 MB shallow clone).
# Requires: git on PATH, internet access.
# Cached under <build>/_deps/juce-src on subsequent runs.
#
# Version: 7.0.9  (stable release; CMake API unchanged in JUCE 8)
# To update: change GIT_TAG. Any JUCE 7.x or 8.x tag should work.
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.9
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)
FetchContent_MakeAvailable(JUCE)

# ── Standalone app target ──────────────────────────────────────────────────────
juce_add_gui_app(DronezSpike
    PRODUCT_NAME    "Dronez Spike"
    COMPANY_NAME    "Dronez"
    BUNDLE_ID       "com.dronez.spike"
    VERSION         "0.1.0"
)

# Generates JuceHeader.h with all selected module includes
juce_generate_juce_header(DronezSpike)

target_sources(DronezSpike PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
)

target_compile_definitions(DronezSpike PRIVATE
    # Disable unused JUCE subsystems to keep build lean
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# Force MSVC to parse source as UTF-8 (required for Unicode in comments/strings)
if (MSVC)
    target_compile_options(DronezSpike PRIVATE /utf-8)
endif()

target_link_libraries(DronezSpike PRIVATE
    juce::juce_audio_basics     # Reverb, audio buffer primitives
    juce::juce_audio_devices    # AudioDeviceManager, MidiInput
    juce::juce_audio_formats    # AudioFormatManager (for future sample loading)
    juce::juce_audio_utils      # AudioAppComponent
    juce::juce_core
    juce::juce_data_structures
    juce::juce_dsp              # dsp::Reverb
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)
