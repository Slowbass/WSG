cmake_minimum_required(VERSION 3.22)
project(WSG VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE : téléchargé automatiquement (ou fourni via -DJUCE_DIR=...)
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(WSG_FORMATS VST3 CACHE STRING "Formats de plugin à construire")

juce_add_plugin(WSG
    PRODUCT_NAME "WSG"
    COMPANY_NAME "Ali"
    BUNDLE_ID "fr.ali.wsg"
    PLUGIN_MANUFACTURER_CODE Alik
    PLUGIN_CODE Wsg1
    FORMATS ${WSG_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(WSG PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_include_directories(WSG PRIVATE src)

target_compile_definitions(WSG PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MSVC)
    # Les noms des commandes sont en UTF-8 (accents)
    target_compile_options(WSG PRIVATE /utf-8)
endif()

target_link_libraries(WSG
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)


# Outils facultatifs : image de l'interface et test des CC (-DWSG_OUTILS=ON)
option(WSG_OUTILS "Construire les outils de capture et de test" OFF)
if(WSG_OUTILS)
    juce_add_console_app(test_midi)
    target_sources(test_midi PRIVATE outils/test_midi.cpp)
    target_compile_definitions(test_midi PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(test_midi PRIVATE WSG juce::juce_audio_utils)

    juce_add_console_app(capture)
    target_sources(capture PRIVATE outils/capture.cpp)
    target_link_libraries(capture PRIVATE WSG juce::juce_audio_utils)
endif()
