cmake_minimum_required(VERSION 3.22)
project(Aether VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Aether
  PRODUCT_NAME "AETHER"
  COMPANY_NAME "Aether Audio"
  PLUGIN_MANUFACTURER_CODE Aeau
  PLUGIN_CODE Aeth
  FORMATS VST3 AU Standalone
  VST3_CATEGORIES Fx Reverb)

target_sources(Aether PRIVATE Source/Plugin.cpp)
target_compile_definitions(Aether PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Aether PRIVATE juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
