cmake_minimum_required(VERSION 3.22)

project(KUGGE VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: bygg in C++-runtime i pluginet, så att köparen inte behöver installera något extra
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE hämtas automatiskt vid bygget
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# Linux: bygg även LV2
set(PHZ_EXTRA_FORMATS "")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(PHZ_EXTRA_FORMATS LV2)
endif()

# KUGGE är ett instrument (inbyggd röst) som också skickar MIDI ut, så att den kan styra andra synter.
juce_add_plugin(Kugge
    COMPANY_NAME "phunkshunz"
    PRODUCT_NAME "KUGGE"
    BUNDLE_ID "com.phunkshunz.kugge"
    PLUGIN_MANUFACTURER_CODE Phnk
    PLUGIN_CODE Kugg
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    LV2URI "https://phunkshunz.github.io/lv2/Kugg"
    FORMATS VST3 AU Standalone ${PHZ_EXTRA_FORMATS})

target_sources(Kugge
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp)

target_compile_definitions(Kugge
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Kugge
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# MSVC: läs källkoden som UTF-8, så att å, ä och ö blir rätt
if(MSVC)
    target_compile_options(Kugge PRIVATE /utf-8 /bigobj)
endif()

# Panelbild: cmake -B build -DKUGGE_SNAPSHOT=ON
option(KUGGE_SNAPSHOT "Bygg verktyget som ritar panelen" OFF)
if(KUGGE_SNAPSHOT)
    juce_add_console_app(KuggeSnapshot PRODUCT_NAME "KuggeSnapshot")
    target_sources(KuggeSnapshot PRIVATE tests/gui_snapshot.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_compile_definitions(KuggeSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0 JUCE_ALSA=0 JUCE_JACK=0)
    target_link_libraries(KuggeSnapshot PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)

    # Video: maskinen spelar och rattarna vrids, ljud + bildrutor
    juce_add_console_app(KuggeVideo PRODUCT_NAME "KuggeVideo")
    target_sources(KuggeVideo PRIVATE tests/video_render.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_compile_definitions(KuggeVideo PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0 JUCE_ALSA=0 JUCE_JACK=0)
    target_link_libraries(KuggeVideo PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
endif()
