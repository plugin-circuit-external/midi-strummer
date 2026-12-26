# MidiStrummer as a WCLAP, see circuit-forge/cmake/circuit-forge.cmake for the two configurations. It needs no submodules.
cmake_minimum_required(VERSION 3.25)
project(midi-strummer-wclap VERSION 1.2.1 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")

set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="MidiStrummer" JucePlugin_Desc="MidiStrummer" JucePlugin_Manufacturer="MrMatch246"
    JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1
    JucePlugin_ProducesMidiOutput=1 JucePlugin_IsMidiEffect=1 JucePlugin_EditorRequiresKeyboardFocus=0)
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(BUNDLE "${CMAKE_BINARY_DIR}/midi-strummer.wclap")

add_library(midistrummer_processor OBJECT "${ROOT}/PluginProcessor.cpp")
target_include_directories(midistrummer_processor PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated" "${ROOT}")
target_compile_definitions(midistrummer_processor PUBLIC
    $<$<NOT:$<STREQUAL:${CIRCUIT_FORGE_VARIANT},editor>>:MIDISTRUMMER_HEADLESS=1>)
target_compile_options(midistrummer_processor PRIVATE -w)
target_link_libraries(midistrummer_processor PUBLIC circuit_forge_juce)

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    set(FONTS "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans.ttf" "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans-Bold.ttf")
    circuit_forge_binary_data(WEB_FONTS WebFonts ${FONTS})
    add_executable(midistrummer_editor editor.cpp "${ROOT}/PluginEditor.cpp" ${WEB_FONTS})
    target_compile_options(midistrummer_editor PRIVATE -w)
    target_link_libraries(midistrummer_editor PRIVATE midistrummer_processor)
    circuit_forge_editor(midistrummer_editor BUNDLE "${BUNDLE}" PAGE "${CMAKE_CURRENT_LIST_DIR}/index.html")
else()
    add_executable(midistrummer_module module.cpp "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp")
    target_link_libraries(midistrummer_module PRIVATE midistrummer_processor)
    circuit_forge_module(midistrummer_module BUNDLE "${BUNDLE}")
    add_custom_command(TARGET midistrummer_module POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "${ROOT}/LICENSE" "${BUNDLE}/LICENSE" VERBATIM)
endif()
