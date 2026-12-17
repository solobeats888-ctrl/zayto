cmake_minimum_required(VERSION 3.22)
project(Zayto VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE 8.0.4 (igual que Box): se descarga solo, o usa una copia local con -DJUCE_DIR=...
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

if(APPLE)
    set(ZAYTO_FORMATS VST3 AU)
else()
    set(ZAYTO_FORMATS VST3)
endif()

juce_add_plugin(Zayto
    COMPANY_NAME "Viszeversza"
    BUNDLE_ID com.viszeversa.zayto
    PLUGIN_MANUFACTURER_CODE Vszv
    PLUGIN_CODE Zyt1
    PRODUCT_NAME "ZAYTO"
    VERSION 0.3.0
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS ${ZAYTO_FORMATS})

set(ZAYTO_SOURCES
    Source/Engine/Composition.cpp
    Source/Engine/CallResponse.cpp
    Source/Engine/Harmony.cpp
    Source/Engine/Song.cpp
    Source/PreviewSynth.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_sources(Zayto PRIVATE ${ZAYTO_SOURCES})

target_compile_definitions(Zayto PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Zayto
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Pruebas (solo desarrollo): cmake -DZAYTO_TESTS=ON
option(ZAYTO_TESTS "Compilar las pruebas" OFF)
if(ZAYTO_TESTS)
    juce_add_console_app(ZaytoTest PRODUCT_NAME "ZaytoTest")
    target_sources(ZaytoTest PRIVATE tests/PluginTest.cpp ${ZAYTO_SOURCES})
    target_compile_definitions(ZaytoTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="ZAYTO")
    target_link_libraries(ZaytoTest PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
