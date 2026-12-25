cmake_minimum_required(VERSION 3.22)
project(VacuumRiot VERSION 1.3.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
if(MSVC)
  add_compile_options(/utf-8 /MP)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(JUCE_DIR_LOCAL "" CACHE PATH "Copia local de JUCE (opcional)")
if(JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(VR_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND VR_FORMATS AU)
  enable_language(OBJC OBJCXX)
endif()

juce_add_plugin(VacuumRiot
  PRODUCT_NAME "Vacuum Riot"
  COMPANY_NAME "Vacuum Riot"
  BUNDLE_ID "com.vacuumriot.synth"
  PLUGIN_MANUFACTURER_CODE Vcrt
  PLUGIN_CODE Vrt1
  FORMATS ${VR_FORMATS}
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Instrument Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(VRFonts SOURCES Resources/Shrikhand-Regular.ttf Resources/BarlowCondensed-SemiBold.ttf)
set_target_properties(VRFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(VacuumRiot PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(VacuumRiot PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(VacuumRiot
  PRIVATE VRFonts juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
# La optimizacion al enlazar tarda minutos en Windows: el CI la quita salvo al publicar una version
option(VR_LTO "Optimizar al enlazar" ON)
if(VR_LTO)
  target_link_libraries(VacuumRiot PUBLIC juce::juce_recommended_lto_flags)
endif()

option(VR_BUILD_TESTS "Compilar pruebas" ON)
if(VR_BUILD_TESTS)
  juce_add_console_app(VRTests PRODUCT_NAME "VRTests")
  target_sources(VRTests PRIVATE Tests/Tests.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_compile_definitions(VRTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1 JucePlugin_Name="Vacuum Riot")
  target_link_libraries(VRTests PRIVATE VRFonts juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  enable_testing()
  add_test(NAME engine COMMAND VRTests)
endif()
