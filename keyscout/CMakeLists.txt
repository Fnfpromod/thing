cmake_minimum_required(VERSION 3.22)
project(Keyscout VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(KS_FORMATS VST3)
if(APPLE)
  list(APPEND KS_FORMATS AU)
endif()
if(KEYSCOUT_STANDALONE)
  list(APPEND KS_FORMATS Standalone)
endif()

juce_add_plugin(Keyscout
  COMPANY_NAME "Keyscout"
  PLUGIN_MANUFACTURER_CODE Ksct
  PLUGIN_CODE Ksc1
  FORMATS ${KS_FORMATS}
  PRODUCT_NAME "Keyscout"
  VST3_CATEGORIES Fx Analyzer
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Keyscout PRIVATE
  Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions(Keyscout PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Keyscout
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(MSVC)
  target_compile_options(Keyscout PRIVATE /utf-8)
endif()
