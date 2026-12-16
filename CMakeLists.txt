cmake_minimum_required(VERSION 3.22)

project(SPAN VERSION 2.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE hämtas automatiskt vid bygget (eller från JUCE_DIR om den finns lokalt)
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# Linux: bygg även LV2
set(PHZ_EXTRA_FORMATS "")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(PHZ_EXTRA_FORMATS LV2)
endif()
# DEMO: cmake -DSPAN_DEMO=ON ger SPAN-DEMO, ett eget plugin som kan ligga bredvid fullversionen
option(SPAN_DEMO "Bygg demoversionen" OFF)
if(SPAN_DEMO)
    set(SPAN_PRODUCT "SPAN-DEMO")
    set(SPAN_BUNDLE "com.phunkshunz.spandemo")
    set(SPAN_CODE Sndm)
    set(SPAN_LV2 "https://phunkshunz.github.io/lv2/SpanDemo")
else()
    set(SPAN_PRODUCT "SPAN")
    set(SPAN_BUNDLE "com.phunkshunz.span")
    set(SPAN_CODE Span)
    set(SPAN_LV2 "https://phunkshunz.github.io/lv2/Span")
endif()

juce_add_plugin(Span
    COMPANY_NAME "Phunkshunz AUDIO"
    PRODUCT_NAME "${SPAN_PRODUCT}"
    BUNDLE_ID "${SPAN_BUNDLE}"
    PLUGIN_MANUFACTURER_CODE Phnk
    PLUGIN_CODE ${SPAN_CODE}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    LV2URI "${SPAN_LV2}"
    FORMATS VST3 AU Standalone ${PHZ_EXTRA_FORMATS})

target_sources(Span
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp)

if(SPAN_DEMO)
    target_compile_definitions(Span PUBLIC SPAN_DEMO=1)
endif()

target_compile_definitions(Span
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Span
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Linux används bara för utveckling och tester: inget ljudkort, inga X-tillägg
if(UNIX AND NOT APPLE AND TARGET Span)
    target_compile_definitions(Span PUBLIC JUCE_ALSA=0 JUCE_JACK=0
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0)
endif()

# MSVC: läs källkoden som UTF-8, så att å, ä och ö blir rätt
if(MSVC)
    if(TARGET Span)
        target_compile_options(Span PRIVATE /utf-8 /bigobj)
    endif()
endif()

# Testverktyg: cmake -B build -DSPAN_TESTS=ON
option(SPAN_TESTS "Bygg testverktygen" OFF)
if(SPAN_TESTS)
    foreach(tool SpanTest SpanSnapshot)
        juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
        target_include_directories(${tool} PRIVATE src tests)
        target_sources(${tool} PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp)
        target_compile_definitions(${tool} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1
            SPAN_TEST_UNLOCKED=1 JucePlugin_Name="SPAN" JUCE_ALSA=0 JUCE_JACK=0
            JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0 $<$<BOOL:${SPAN_DEMO}>:SPAN_DEMO=1>)
        target_link_libraries(${tool} PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
        if(MSVC)
            target_compile_options(${tool} PRIVATE /utf-8 /bigobj)
        endif()
    endforeach()
    target_sources(SpanTest PRIVATE tests/span_test.cpp)
    target_sources(SpanSnapshot PRIVATE tests/gui_snapshot.cpp)
endif()

# Render the real plugin editor in CI without installing it into a DAW.
add_executable(TelePanelCheck EXCLUDE_FROM_ALL tests/PanelCheck.cpp)
target_include_directories(TelePanelCheck PRIVATE $<TARGET_PROPERTY:Span,INCLUDE_DIRECTORIES>)
target_compile_definitions(TelePanelCheck PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_libraries(TelePanelCheck PRIVATE Span)
