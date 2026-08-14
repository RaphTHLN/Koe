cmake_minimum_required(VERSION 3.22)
project(Koe VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(/home/aelth/Téléchargements/JUCE JUCE)

juce_add_plugin(Koe
    COMPANY_NAME "Aelth"
    PLUGIN_MANUFACTURER_CODE Manu
    PLUGIN_CODE Gain
    FORMATS VST3
    PRODUCT_NAME "Koe")

target_sources(Koe
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

target_compile_definitions(Koe
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Koe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
