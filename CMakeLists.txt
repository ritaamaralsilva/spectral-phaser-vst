cmake_minimum_required(VERSION 3.22)

project(SpectralPhaser VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SPECTRALPHASER_JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE" CACHE PATH
    "Path to the JUCE source directory")
if(NOT EXISTS "${SPECTRALPHASER_JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found at ${SPECTRALPHASER_JUCE_PATH}. Set SPECTRALPHASER_JUCE_PATH to the JUCE source directory.")
endif()

add_subdirectory("${SPECTRALPHASER_JUCE_PATH}" JUCE)

juce_add_plugin(SpectralPhaser
    COMPANY_NAME "SpectralPhaser"
    BUNDLE_ID "com.spectralphaser.plugin"
    PLUGIN_MANUFACTURER_CODE SpPh
    PLUGIN_CODE SpP1
    FORMATS VST3 AU
    PRODUCT_NAME "SpectralPhaser"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(SpectralPhaser PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/DSP/SpectralPhaser.cpp
    Source/DSP/SpectralPhaser.h
    Source/DSP/ParametricEQ.cpp
    Source/DSP/ParametricEQ.h
    Source/DSP/OutputLimiter.cpp
    Source/DSP/OutputLimiter.h
    Source/DSP/HM2Drive.cpp
    Source/DSP/HM2Drive.h
    Source/SpectrumFifo.h
    Source/Visualisation.cpp
    Source/Visualisation.h
    Source/PastelTheme.h
)

target_compile_definitions(SpectralPhaser PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(SpectralPhaser PRIVATE
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

option(SPECTRALPHASER_BUILD_TESTS "Build processor tests" OFF)
if(SPECTRALPHASER_BUILD_TESTS)
    enable_testing()
    add_executable(SpectralPhaserTests)
    target_sources(SpectralPhaserTests PRIVATE Tests/ProcessorTests.cpp)
    target_link_libraries(SpectralPhaserTests PRIVATE
        SpectralPhaser
        juce::juce_audio_processors
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )
    add_test(NAME SpectralPhaserTests COMMAND SpectralPhaserTests)
endif()
