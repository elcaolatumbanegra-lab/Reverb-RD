cmake_minimum_required(VERSION 3.22)

# Runtime estatico en Windows: el plugin no necesita instalar el VC++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ReverbRD VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ReverbRD
    COMPANY_NAME               "Flakito Gil Prod"
    PLUGIN_MANUFACTURER_CODE   Fgil
    PLUGIN_CODE                Rvrd
    FORMATS                    VST3 Standalone
    PRODUCT_NAME               "Reverb RD"
    DESCRIPTION                "Professional Reverb Plugin by Flakito Gil Prod"
    BUNDLE_ID                  com.flakitogilprod.reverbrd
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    VST3_CATEGORIES            Fx Reverb
    COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(ReverbRD PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DSP/ReverbEngine.cpp)

target_compile_definitions(ReverbRD PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ReverbRD
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
