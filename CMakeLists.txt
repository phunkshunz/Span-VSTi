cmake_minimum_required(VERSION 3.22)

project(SPAN VERSION 2.2.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
# Closed-source VST3 replacement lane. Existing verified AU/CLAP bytes are not rebuilt.
option(PHZ_MIT_VST3_ONLY "Build only VST3 against verified MIT VST3 SDK 3.8.0" ON)
if(PHZ_MIT_VST3_ONLY)
    include(FetchContent)
    if(DEFINED FETCHCONTENT_SOURCE_DIR_JUCE AND NOT "${FETCHCONTENT_SOURCE_DIR_JUCE}" STREQUAL "")
        message(FATAL_ERROR "MIT VST3 lane requires the exact pinned official archive, not a local override")
    endif()
    FetchContent_Declare(JUCE
        URL https://codeload.github.com/juce-framework/JUCE/tar.gz/e929d107f59a7d14d826236bbe66fcc4ee46fdc8
        URL_HASH SHA256=80de37d536220c7aefa9fc511d4a506dcf2bafc621ee7c0d7410ddd3ac7998db
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    add_compile_definitions(JUCE_ASIO=0)
    FetchContent_MakeAvailable(JUCE)
    set(PHZ_MIT_SDK_DIR "${juce_SOURCE_DIR}/modules/juce_audio_processors_headless/format_types/VST3_SDK")
    file(SHA256 "${PHZ_MIT_SDK_DIR}/LICENSE.txt" PHZ_SDK_LICENSE_SHA)
    if(NOT PHZ_SDK_LICENSE_SHA STREQUAL "d6115b263faa1cdf8c7372d70889c833dde1cec95252e7ee93e4f7d599ec96ca")
        message(FATAL_ERROR "Unexpected VST3 SDK license bytes")
    endif()
    file(READ "${PHZ_MIT_SDK_DIR}/pluginterfaces/vst/vsttypes.h" PHZ_SDK_TYPES)
    if(NOT PHZ_SDK_TYPES MATCHES "VST 3[.]8[.]0")
        message(FATAL_ERROR "Expected VST3 SDK 3.8.0")
    endif()
else()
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

set(SPAN_FORMATS "VST3;AU;Standalone;${PHZ_EXTRA_FORMATS}" CACHE STRING "Formats")
if(PHZ_MIT_VST3_ONLY)
    set(SPAN_FORMATS VST3)
elseif("VST3" IN_LIST SPAN_FORMATS)
    message(FATAL_ERROR "Legacy pre-MIT VST3 SDK builds are disabled in this migration branch")
endif()
juce_add_plugin(Span
    COMPANY_NAME "Phunkshunz Audio"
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
    FORMATS ${SPAN_FORMATS})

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

if(NOT PHZ_MIT_VST3_ONLY)
set(CLAP_JUCE_EXTENSIONS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(clapjuce GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git GIT_TAG cacbc07d54a86f35c2c4430ab37cdb57b6b746da GIT_SUBMODULES_RECURSE TRUE)
FetchContent_MakeAvailable(clapjuce)
clap_juce_extensions_plugin(TARGET Span CLAP_ID "${SPAN_BUNDLE}" CLAP_FEATURES instrument sampler synthesizer)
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
    juce_add_console_app(SpanLoopTest PRODUCT_NAME SpanLoopTest)
    target_sources(SpanLoopTest PRIVATE tests/LoopHostTest.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_include_directories(SpanLoopTest PRIVATE src)
    target_compile_definitions(SpanLoopTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 SPAN_TEST_UNLOCKED=1 JucePlugin_Name="SPAN" JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0)
    target_link_libraries(SpanLoopTest PRIVATE juce::juce_audio_utils juce::juce_dsp)
  if(NOT PHZ_MIT_VST3_ONLY)
    add_executable(span_format_smoke tests/FormatSmoke.cpp)
    target_include_directories(span_format_smoke PRIVATE "${JUCE_MODULES_DIR}/juce_audio_processors/format_types/VST3_SDK")
    target_link_libraries(span_format_smoke PRIVATE clap-core ${CMAKE_DL_LIBS})
  endif()
endif()

# Render the real plugin editor in CI without installing it into a DAW.
add_executable(TelePanelCheck EXCLUDE_FROM_ALL tests/PanelCheck.cpp)
target_include_directories(TelePanelCheck PRIVATE $<TARGET_PROPERTY:Span,INCLUDE_DIRECTORIES>)
target_compile_definitions(TelePanelCheck PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_libraries(TelePanelCheck PRIVATE Span)

# Preserve the legacy compatibility factory class without introducing foreign IDs.
if(PHZ_MIT_VST3_ONLY)
    target_compile_definitions(Span PUBLIC JUCE_VST3_COMPATIBLE_CLASSES=)
    add_executable(PhzVst3SdkSmoke tests/Vst3MitSmoke.cpp)
    target_include_directories(PhzVst3SdkSmoke PRIVATE "${PHZ_MIT_SDK_DIR}")
    target_compile_definitions(PhzVst3SdkSmoke PRIVATE PHZ_VST3_CLASS_WORD=0x5370616E)
    target_link_libraries(PhzVst3SdkSmoke PRIVATE ${CMAKE_DL_LIBS})
    if(APPLE)
        target_link_libraries(PhzVst3SdkSmoke PRIVATE "-framework CoreFoundation")
    endif()
endif()
