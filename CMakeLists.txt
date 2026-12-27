cmake_minimum_required(VERSION 3.22)
project(FREHYTUNE VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(FREHYTUNE PRODUCT_NAME "FREHYTUNE" COMPANY_NAME "wrthl3ss"
  PLUGIN_MANUFACTURER_CODE Wrth PLUGIN_CODE Frhy FORMATS VST3 Standalone
  VST3_CATEGORIES Fx "Pitch Shift" MICROPHONE_PERMISSION_ENABLED TRUE)
juce_generate_juce_header(FREHYTUNE)
target_sources(FREHYTUNE PRIVATE Source/Plugin.cpp)
target_compile_definitions(FREHYTUNE PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(FREHYTUNE PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
