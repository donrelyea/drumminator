cmake_minimum_required(VERSION 3.22)

project(Drumminator VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

if(DRUMMINATOR_JUCE_PATH)
    add_subdirectory(${DRUMMINATOR_JUCE_PATH} ${CMAKE_BINARY_DIR}/juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

file(GLOB DRUMMINATOR_SAMPLE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Samples/*.flac)
juce_add_binary_data(DrumminatorSamples
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES ${DRUMMINATOR_SAMPLE_FILES})

if(APPLE)
    set(DRUMMINATOR_FORMATS VST3 AU Standalone)
else()
    set(DRUMMINATOR_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Drumminator
    COMPANY_NAME "Relyea"
    BUNDLE_ID com.relyea.drumminator
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rlya
    PLUGIN_CODE Drmn
    FORMATS ${DRUMMINATOR_FORMATS}
    PRODUCT_NAME "Drumminator"
    PLUGIN_NAME "Drumminator"
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEB_BROWSER FALSE)

set(DRUMMINATOR_ENGINE
    Source/Engine/Kit.cpp
    Source/Engine/Pattern.cpp
    Source/Engine/FactoryGrooves.cpp
    Source/Engine/MidiExport.cpp
    Source/Engine/Sampler.cpp
    Source/Engine/FxChain.cpp)

set(DRUMMINATOR_UI
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Ui/PatternGrid.cpp
    Source/Ui/DrumPads.cpp
    Source/Ui/MixerStrip.cpp
    Source/Ui/FxRack.cpp
    Source/Ui/OutputLegend.cpp
    Source/Ui/OutputLegendOverlay.cpp
    Source/Ui/WindowPlacement.cpp
    Source/Ui/WindowRecovery.cpp)

if(APPLE)
    list(APPEND DRUMMINATOR_UI Source/Ui/WindowRecovery_mac.mm)
endif()

target_sources(Drumminator PRIVATE ${DRUMMINATOR_ENGINE} ${DRUMMINATOR_UI})
target_include_directories(Drumminator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

target_compile_definitions(Drumminator PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(Drumminator
    PRIVATE
        DrumminatorSamples
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_recommended_config_flags)

add_executable(DrumminatorShot
    Source/ShotMain.cpp
    ${DRUMMINATOR_ENGINE}
    ${DRUMMINATOR_UI})
target_include_directories(DrumminatorShot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(DrumminatorShot PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JucePlugin_Name="Drumminator")
target_link_libraries(DrumminatorShot PRIVATE
    DrumminatorSamples
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

enable_testing()
add_executable(DrumminatorTests
    Tests/TestMain.cpp
    ${DRUMMINATOR_ENGINE}
    ${DRUMMINATOR_UI})
target_include_directories(DrumminatorTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(DrumminatorTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JucePlugin_Name="Drumminator")
target_link_libraries(DrumminatorTests PRIVATE
    DrumminatorSamples
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)
add_test(NAME drumminator COMMAND DrumminatorTests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

if(APPLE)
    set_target_properties(Drumminator DrumminatorShot DrumminatorTests PROPERTIES
        XCODE_ATTRIBUTE_CLANG_LINK_OBJC_RUNTIME YES)
endif()
