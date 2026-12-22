cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(Peser VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)

set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE" CACHE PATH "Path to JUCE")
add_subdirectory("${JUCE_DIR}" juce)

juce_add_plugin(Peser
    PRODUCT_NAME "PESER"
    COMPANY_NAME "Jemsii"
    PLUGIN_MANUFACTURER_CODE Jmsi
    PLUGIN_CODE Pesr
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    FORMATS VST3
    VST3_CATEGORIES Instrument Sampler
    COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER_BUILD})

set(FLAGS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XINPUT=0)
juce_add_binary_data(PeserArt SOURCES assets/logo.otf)
target_sources(Peser PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(Peser PUBLIC ${FLAGS})
target_link_libraries(Peser
    PRIVATE PeserArt juce::juce_audio_processors juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

juce_add_console_app(PeserTest PRODUCT_NAME "PeserTest")
target_sources(PeserTest PRIVATE tests/test.cpp Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(PeserTest PRIVATE ${FLAGS} JucePlugin_Name="PESER")
target_link_libraries(PeserTest PRIVATE PeserArt juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)
