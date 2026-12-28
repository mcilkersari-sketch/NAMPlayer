cmake_minimum_required(VERSION 3.22)
project(NAMPlayer VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---- NeuralAmpModelerCore (cloned by GitHub Actions into Dependencies/NeuralAmpModelerCore) ----
set(NAM_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Dependencies/NeuralAmpModelerCore")
file(GLOB_RECURSE NAM_CORE_SOURCES
    "${NAM_CORE_DIR}/NAM/*.cpp"
)

add_library(NAMCoreStatic STATIC ${NAM_CORE_SOURCES})
target_include_directories(NAMCoreStatic PUBLIC
    "${NAM_CORE_DIR}"
    "${NAM_CORE_DIR}/NAM"
    "${NAM_CORE_DIR}/Dependencies/eigen"
    "${NAM_CORE_DIR}/Dependencies/nlohmann"
)
target_compile_definitions(NAMCoreStatic PUBLIC
    NAM_SAMPLE_FLOAT
)
if (MSVC)
    target_compile_options(NAMCoreStatic PRIVATE /O2 /W0 /EHsc)
endif()

juce_add_plugin(NAMPlayer
    COMPANY_NAME "NAMPlayer"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE NmPl
    PLUGIN_CODE NmP1
    FORMATS VST3
    PRODUCT_NAME "NAMPlayer"
)

juce_generate_juce_header(NAMPlayer)

target_sources(NAMPlayer PRIVATE
    Source/NamLibrary.h
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
)

target_compile_definitions(NAMPlayer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    NAM_SAMPLE_FLOAT
)

target_link_libraries(NAMPlayer PRIVATE
    NAMCoreStatic
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_cryptography
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
)

# Keep all NeuralAmpModelerCore static self-registering architecture parsers
# (WaveNet, SlimmableContainer/A2, LSTM, ConvNet, Sequential, Linear)
if (MSVC)
    target_link_options(NAMPlayer_VST3 PRIVATE "/WHOLEARCHIVE:$<TARGET_FILE:NAMCoreStatic>")
endif()
