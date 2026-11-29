cmake_minimum_required(VERSION 3.22)
project(Ssl4000Console VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
# JUCE 8 is fetched at configure time. Needs internet on first configure.
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6)
FetchContent_MakeAvailable(JUCE)
# AU is macOS-only; on Linux build VST3 + Standalone.
if(APPLE)
    set(SSL_FORMATS VST3 AU Standalone)
else()
    set(SSL_FORMATS VST3 Standalone)
endif()
juce_add_plugin(Ssl4000Console
    COMPANY_NAME "Fleet Warzone"
    PLUGIN_MANUFACTURER_CODE Fwz1
    PLUGIN_CODE S40C
    FORMATS ${SSL_FORMATS}
    PRODUCT_NAME "Ssl4000Console"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE)
target_sources(Ssl4000Console PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(Ssl4000Console PRIVATE ../DSP)
target_compile_definitions(Ssl4000Console PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Ssl4000Console PRIVATE
    juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp)
