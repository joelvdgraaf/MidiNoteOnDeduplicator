cmake_minimum_required(VERSION 3.22)

project(MidiNoteOnDeduplicator VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Configure JUCE path (override via -DJUCE_DIR=C:/path/to/JUCE)
set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "Path to JUCE framework")

if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE niet gevonden op '${JUCE_DIR}'. Geef het juiste pad op via -DJUCE_DIR=...")
endif()

add_subdirectory("${JUCE_DIR}" JUCE)

juce_add_plugin(MidiNoteOnDeduplicator
    COMPANY_NAME "CustomAudio"
    PLUGIN_MANUFACTURER_CODE Cstm
    PLUGIN_CODE MnDd
    FORMATS VST3 Standalone
    PRODUCT_NAME "MIDI Note-On Deduplicator"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
)

juce_generate_juce_header(MidiNoteOnDeduplicator)

target_sources(MidiNoteOnDeduplicator
    PRIVATE
        Source/MidiNoteDeduplicator.h
        Source/MidiNoteDeduplicator.cpp
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
)

target_compile_definitions(MidiNoteOnDeduplicator
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=1
)

target_link_libraries(MidiNoteOnDeduplicator
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Unit Tests executable
enable_testing()

juce_add_console_app(MidiNoteOnDeduplicatorTests
    PRODUCT_NAME "MidiNoteOnDeduplicatorTests"
)

juce_generate_juce_header(MidiNoteOnDeduplicatorTests)

target_sources(MidiNoteOnDeduplicatorTests
    PRIVATE
        Source/MidiNoteDeduplicator.h
        Source/MidiNoteDeduplicator.cpp
        Tests/MidiNoteDeduplicatorTests.cpp
)

target_compile_definitions(MidiNoteOnDeduplicatorTests
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(MidiNoteOnDeduplicatorTests
    PRIVATE
        juce::juce_audio_basics
        juce::juce_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce_recommended_warning_flags
)

add_test(NAME MidiNoteOnDeduplicatorUnitTests COMMAND MidiNoteOnDeduplicatorTests)
