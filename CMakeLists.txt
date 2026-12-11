cmake_minimum_required(VERSION 3.22)

project(GUTSHOT VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

# KobDSP: shared header-only DSP (Low Cut / High Cut and the 4x oversampler). Uses -DKOBDSP_DIR=...,
# else a KobDSP checkout next to this one (../KobDSP), else fetches it from GitHub.
set(KOBDSP_DIR "" CACHE PATH "Local KobDSP checkout (optional)")
if(NOT KOBDSP_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../KobDSP/CMakeLists.txt")
    set(KOBDSP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../KobDSP")
endif()
if(KOBDSP_DIR)
    add_subdirectory(${KOBDSP_DIR} KobDSP)
else()
    include(FetchContent)
    FetchContent_Declare(KobDSP GIT_REPOSITORY https://github.com/kevinoneill571-ux/KobDSP.git GIT_TAG main GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(KobDSP)
endif()

juce_add_plugin(Gutshot
    COMPANY_NAME "Gutshot Audio"
    BUNDLE_ID "com.gutshotaudio.gutshot"
    PLUGIN_MANUFACTURER_CODE Gtsh
    PLUGIN_CODE Gst1
    FORMATS AU VST3
    PRODUCT_NAME "GUTSHOT"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(Gutshot
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

target_compile_definitions(Gutshot
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Gutshot
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        kobdsp::kobdsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline render smoke test (not part of the plugin)
juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
target_sources(RenderTest PRIVATE Tests/RenderTest.cpp)
target_compile_definitions(RenderTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(RenderTest PRIVATE juce::juce_audio_processors juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
