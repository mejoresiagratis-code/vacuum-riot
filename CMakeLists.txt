cmake_minimum_required(VERSION 3.22)
project(VacuumRiot VERSION 1.10.0 LANGUAGES C CXX)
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

set(VR_FORMATS VST3)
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

# JUCE no rehace este archivo al cambiar de version: con la cache, Windows mostraba una antigua en las propiedades
if(WIN32)
  file(GLOB_RECURSE VR_OLD_RC "${CMAKE_BINARY_DIR}/VacuumRiot_artefacts/*_resources.rc")
  if(VR_OLD_RC)
    file(REMOVE ${VR_OLD_RC})
  endif()
endif()

juce_add_binary_data(VRFonts SOURCES Resources/Shrikhand-Regular.ttf Resources/BarlowCondensed-SemiBold.ttf)
set_target_properties(VRFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(VacuumRiot PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(VacuumRiot PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(VacuumRiot
  PRIVATE VRFonts juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Lo que se ve en la ventana: "v1.3.2 build 20". Solo afecta a un archivo, asi la cache de JUCE sigue valiendo
set(VR_BUILD "dev" CACHE STRING "Numero de compilacion")
set_source_files_properties(Source/PluginEditor.cpp PROPERTIES COMPILE_DEFINITIONS "VR_VERSION=\"${PROJECT_VERSION}\";VR_BUILD=\"${VR_BUILD}\"")

option(VR_BUILD_TESTS "Compilar pruebas" ON)
if(VR_BUILD_TESTS)
  juce_add_console_app(VRTests PRODUCT_NAME "VRTests")
  # Enlaza con el codigo ya compilado del plugin: ni JUCE ni el plugin se compilan dos veces
  target_sources(VRTests PRIVATE Tests/Tests.cpp)
  target_compile_definitions(VRTests PRIVATE $<TARGET_PROPERTY:VacuumRiot,COMPILE_DEFINITIONS>)
  target_include_directories(VRTests PRIVATE $<TARGET_PROPERTY:VacuumRiot,INCLUDE_DIRECTORIES>)
  target_link_libraries(VRTests PRIVATE VacuumRiot)
  if(MSVC)
    target_link_options(VRTests PRIVATE /STACK:16777216)   # muchos sintetizadores locales; por defecto hay 1 MB
  endif()
  enable_testing()
  add_test(NAME engine COMMAND VRTests)
endif()
