# Dub as a plug-in: AU (Logic Pro, GarageBand), VST3 (Ableton Live, FL Studio,
# Cubase, Studio One, Reaper...), CLAP (Bitwig, Reaper) and "Dub Mini", a small
# window that floats beside any editor (Final Cut, Premiere, Resolve...).
# On Windows: the same without the AU.
#
# The plug-in is a front end: the Dub app does the downloading and converting,
# so the plug-in stays small and needs no Python, yt-dlp or ffmpeg of its own.
#
#   cmake -S plugin -B plugin/build -DCMAKE_BUILD_TYPE=Release
#   cmake --build plugin/build --config Release -j 8
#
# See plugin/README.md.
cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS to run on")
# Windows: no separate Visual C++ runtime to install.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(DubPlugin VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/utf-8 /MP)  # /MP: use every core
endif()

option(DUB_CLAP "Also build a CLAP plug-in (fetches clap-juce-extensions)" ON)
option(DUB_FX "Also build Dub FX, the audio-effect version" ON)
option(DUB_TESTS "Build dub_client_check, a command-line check of the Dub app's API" ON)
set(DUB_JUCE_DIR "" CACHE PATH "Use this JUCE checkout instead of downloading one")

include(FetchContent)
if(DUB_JUCE_DIR)
    add_subdirectory("${DUB_JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(DUB_CLAP)
    FetchContent_Declare(clap_juce_extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        # main as of Dec 2026: the first version that builds with JUCE 9
        GIT_TAG cacbc07d54a86f35c2c4430ab37cdb57b6b746da
        GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(clap_juce_extensions)
endif()

set(DUB_SOURCES
    Source/DubClient.cpp
    Source/DubSession.cpp
    Source/HostActions.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

set(DUB_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    DUB_VERSION="${PROJECT_VERSION}")

# One plug-in target. KIND is INSTRUMENT, EFFECT or STANDALONE.
function(dub_plugin target)
    cmake_parse_arguments(ARG "" "KIND;NAME;PRODUCT;CODE;BUNDLE" "FORMATS" ${ARGN})
    if(ARG_KIND STREQUAL "EFFECT")
        set(synth FALSE)
        set(au_type kAudioUnitType_Effect)
        set(vst3_cat Fx Tools)
        set(clap_features audio-effect utility)
    else()
        set(synth TRUE)
        set(au_type kAudioUnitType_MusicDevice)
        set(vst3_cat Instrument Tools)
        set(clap_features instrument utility)
    endif()

    juce_add_plugin(${target}
        COMPANY_NAME "Jasper Meller"
        COMPANY_WEBSITE "https://github.com/Jasperpi/dub"
        BUNDLE_ID ${ARG_BUNDLE}
        PLUGIN_NAME "${ARG_NAME}"
        PRODUCT_NAME "${ARG_PRODUCT}"
        DESCRIPTION "YouTube and SoundCloud audio into your session"
        PLUGIN_MANUFACTURER_CODE Jmlr
        PLUGIN_CODE ${ARG_CODE}
        FORMATS ${ARG_FORMATS}
        IS_SYNTH ${synth}
        NEEDS_MIDI_INPUT ${synth}
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        AU_MAIN_TYPE ${au_type}
        VST3_CATEGORIES ${vst3_cat}
        COPY_PLUGIN_AFTER_BUILD FALSE
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
        HARDENED_RUNTIME_ENABLED FALSE)

    target_sources(${target} PRIVATE ${DUB_SOURCES})
    target_include_directories(${target} PRIVATE Source)
    target_compile_definitions(${target} PUBLIC ${DUB_DEFINITIONS}
        DUB_KIND_${ARG_KIND}=1)
    target_link_libraries(${target}
        PRIVATE juce::juce_audio_utils juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags
               juce::juce_recommended_lto_flags
               juce::juce_recommended_warning_flags)

    if(DUB_CLAP AND NOT ARG_KIND STREQUAL "STANDALONE")
        clap_juce_extensions_plugin(TARGET ${target}
            CLAP_ID "${ARG_BUNDLE}"
            CLAP_FEATURES ${clap_features})
    endif()
endfunction()

# Logic Pro: Software Instrument track > Instrument slot > AU Instruments > Jasper Meller > Dub.
dub_plugin(Dub KIND INSTRUMENT NAME "Dub" PRODUCT "Dub" CODE Dubi
    BUNDLE com.jaspermeller.dub.plugin FORMATS AU VST3)

# The same thing as an audio effect, for an audio track's or a bus's effect slots.
if(DUB_FX)
    dub_plugin(DubFX KIND EFFECT NAME "Dub FX" PRODUCT "Dub FX" CODE Dubx
        BUNDLE com.jaspermeller.dub.fx FORMATS AU VST3)
endif()

# A small window of its own, to float beside Final Cut, Premiere, Resolve...
dub_plugin(DubMini KIND STANDALONE NAME "Dub Mini" PRODUCT "Dub Mini" CODE Dubm
    BUNDLE com.jaspermeller.dub.mini FORMATS Standalone)

if(DUB_TESTS)
    juce_add_console_app(dub_client_check PRODUCT_NAME "dub_client_check")
    target_sources(dub_client_check PRIVATE Tests/ClientCheck.cpp Source/DubClient.cpp
        Source/HostActions.cpp)
    target_include_directories(dub_client_check PRIVATE Source)
    target_compile_definitions(dub_client_check PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        DUB_VERSION="${PROJECT_VERSION}")
    target_link_libraries(dub_client_check PRIVATE juce::juce_core juce::juce_events
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
