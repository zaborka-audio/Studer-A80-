cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(TapeA80 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------- plugin
option(TAPEA80_INSTALL "Copy built plugins to ~/Library/Audio/Plug-Ins" OFF)

juce_add_plugin(TapeA80
    PRODUCT_NAME "TapeA80"
    COMPANY_NAME "A80Lab"
    BUNDLE_ID "com.a80lab.tapea80"
    PLUGIN_MANUFACTURER_CODE A8Lb
    PLUGIN_CODE Ta80
    FORMATS AU VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD ${TAPEA80_INSTALL})

target_sources(TapeA80 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(TapeA80 PRIVATE Source)

target_compile_definitions(TapeA80 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(TapeA80
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- offline probe
# Runs the DSP engine on test tones and prints level / THD / frequency response,
# in the same form as measurements taken from the real machine.
juce_add_console_app(tape_probe PRODUCT_NAME "tape_probe")
target_sources(tape_probe PRIVATE tools/tape_probe.cpp)
target_include_directories(tape_probe PRIVATE Source)
target_compile_definitions(tape_probe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(tape_probe PRIVATE
    juce::juce_dsp
    juce::juce_recommended_config_flags)

# ---------------------------------------------------------------- GUI snapshot
# Renders the editor to a PNG so the interface can be checked without a host.
juce_add_console_app(gui_snapshot PRODUCT_NAME "gui_snapshot")
target_sources(gui_snapshot PRIVATE
    tools/gui_snapshot.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_include_directories(gui_snapshot PRIVATE Source)
target_compile_definitions(gui_snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(gui_snapshot PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags)
