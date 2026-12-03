cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)

project(KenZoChaos VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

juce_add_plugin(KenZoChaos
    COMPANY_NAME "Ken-Zo"
    PLUGIN_MANUFACTURER_CODE KenZ
    PLUGIN_CODE Kzp1
    FORMATS VST3 AU
    PRODUCT_NAME "Ken-Zo Chaos"
    BUNDLE_ID com.kenzo.chaos
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Modulation)

target_sources(KenZoChaos PRIVATE
    SourceChaos/ChaosProcessor.cpp
    SourceChaos/ChaosProcessor.h
    SourceChaos/ChaosEditor.cpp
    SourceChaos/ChaosEditor.h)

target_compile_definitions(KenZoChaos PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(KenZoChaos
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
