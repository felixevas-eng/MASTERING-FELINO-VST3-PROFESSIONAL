cmake_minimum_required(VERSION 3.22)
project(MasteringFelino VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(MasteringFelino
  PRODUCT_NAME "MASTERING FELINO"
  COMPANY_NAME "Felino Audio"
  PLUGIN_MANUFACTURER_CODE Feln
  PLUGIN_CODE Mfel
  FORMATS VST3
  VST3_CATEGORIES Fx Mastering
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(FelinoAssets SOURCES Resources/background.png Resources/RobotoCondensed-Bold.ttf)
set_target_properties(FelinoAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(MasteringFelino PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(MasteringFelino PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(MasteringFelino
  PRIVATE FelinoAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(FELINO_TESTS "Compilar las pruebas" OFF)
if(FELINO_TESTS)
  juce_add_console_app(FelinoTests)
  target_sources(FelinoTests PRIVATE Tests/tests.cpp)
  target_include_directories(FelinoTests PRIVATE Source
    $<TARGET_PROPERTY:MasteringFelino,INCLUDE_DIRECTORIES>)
  target_compile_definitions(FelinoTests PRIVATE
    $<TARGET_PROPERTY:MasteringFelino,COMPILE_DEFINITIONS>)
  target_link_libraries(FelinoTests PRIVATE MasteringFelino juce::juce_audio_utils juce::juce_dsp)
endif()
