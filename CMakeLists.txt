cmake_minimum_required(VERSION 3.22)
project(SpeechShredder VERSION 0.1.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SpeechShredder
    COMPANY_NAME "SpeechShredder"
    PLUGIN_MANUFACTURER_CODE Shrd
    PLUGIN_CODE Sh01
    FORMATS VST3
    PRODUCT_NAME "Speech Shredder"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(SpeechShredder PRIVATE
    PluginProcessor.cpp
    PluginProcessor.h)

target_compile_definitions(SpeechShredder PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(SpeechShredder
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
