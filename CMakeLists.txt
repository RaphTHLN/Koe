cmake_minimum_required(VERSION 3.22)
project(Koe VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: static MSVC runtime, so Koe.vst3 does not need the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# --- JUCE -------------------------------------------------------------------
# In order of preference:
#   1. a local checkout given with -DKOE_JUCE_PATH=/path/to/JUCE
#   2. the JUCE git submodule (git submodule update --init)
#   3. the pinned release, downloaded at configure time
set(KOE_JUCE_TAG "9.0.1")
set(KOE_JUCE_PATH "" CACHE PATH "Local JUCE checkout. Leave empty to use the submodule or download JUCE ${KOE_JUCE_TAG}.")

if(KOE_JUCE_PATH)
    add_subdirectory("${KOE_JUCE_PATH}" JUCE)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${KOE_JUCE_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# --- Third party ------------------------------------------------------------
add_subdirectory(ThirdParty/rnnoise)

# --- Plugin -----------------------------------------------------------------
juce_add_plugin(Koe
    COMPANY_NAME "Kotoba Audio"
    BUNDLE_ID "com.kotobaaudio.koe"
    PLUGIN_MANUFACTURER_CODE Ktba
    PLUGIN_CODE Koe1
    FORMATS VST3 Standalone
    PRODUCT_NAME "Koe"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    VST3_CATEGORIES Fx Dynamics EQ)

target_sources(Koe
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Parameters.cpp
        Source/DSP/Denoiser.cpp
        Source/UI/Format.cpp
        Source/UI/Widgets.cpp
        Source/UI/Graphs.cpp)

# --- Kotoba Audio design system ---------------------------------------------
# UI module (tokens, fonts, LookAndFeel, components). Uses the sibling checkout
# ../DesignSystem when present, otherwise downloads it.
set(KOTOBA_DESIGN_SYSTEM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../DesignSystem" CACHE PATH "Kotoba Audio design system")
if(NOT EXISTS "${KOTOBA_DESIGN_SYSTEM_DIR}/juce/KotobaUI.cmake")
    include(FetchContent)
    FetchContent_Declare(KotobaDesignSystem GIT_REPOSITORY https://github.com/kotoba-audio/DesignSystem.git GIT_TAG main GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(KotobaDesignSystem)
    set(KOTOBA_DESIGN_SYSTEM_DIR "${kotobadesignsystem_SOURCE_DIR}")
endif()
include("${KOTOBA_DESIGN_SYSTEM_DIR}/juce/KotobaUI.cmake")
kotoba_ui_add_to(Koe)

# The UI strings are UTF-8.
if(MSVC)
    target_compile_options(Koe PRIVATE /utf-8)
endif()

target_compile_definitions(Koe
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Koe
    PRIVATE
        rnnoise
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
