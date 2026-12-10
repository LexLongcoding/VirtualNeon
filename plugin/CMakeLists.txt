cmake_minimum_required(VERSION 3.22)
project(VirtualNeon VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    # static runtime: the .vst3 / .exe run on machines without the VC++ redistributable
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------- JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------- WebView2 (Windows)
# The UI runs in Microsoft Edge WebView2. JUCE links its static loader; we fetch the
# NuGet package automatically so no manual NuGet / PowerShell steps are needed.
if(WIN32)
    set(WV2_VERSION 1.0.1901.177)
    set(WV2_ROOT "${CMAKE_BINARY_DIR}/nuget")
    set(WV2_DIR  "${WV2_ROOT}/Microsoft.Web.WebView2.${WV2_VERSION}")
    if(NOT EXISTS "${WV2_DIR}/build/native/include/WebView2.h")
        message(STATUS "Downloading Microsoft.Web.WebView2 ${WV2_VERSION} from nuget.org")
        file(DOWNLOAD "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${WV2_VERSION}"
             "${WV2_ROOT}/webview2.zip" STATUS dl_status TLS_VERIFY ON)
        list(GET dl_status 0 dl_code)
        if(NOT dl_code EQUAL 0)
            message(FATAL_ERROR "WebView2 download failed: ${dl_status}")
        endif()
        file(ARCHIVE_EXTRACT INPUT "${WV2_ROOT}/webview2.zip" DESTINATION "${WV2_DIR}")
    endif()
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${WV2_ROOT}" CACHE PATH "" FORCE)
endif()

# ---------------------------------------------------------------- plugin
juce_add_plugin(VirtualNeon
    PRODUCT_NAME                "Virtual Neon"
    COMPANY_NAME                "Virtual Neon"
    BUNDLE_ID                   com.virtualneon.synth
    PLUGIN_MANUFACTURER_CODE    Vneo
    PLUGIN_CODE                 Vnsy
    FORMATS                     VST3 Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    NEEDS_WEB_BROWSER           TRUE
    NEEDS_WEBVIEW2              TRUE
    VST3_CATEGORIES             Instrument Synth
    COPY_PLUGIN_AFTER_BUILD     FALSE)

# The UI is the bundled single-file web app (dist/VirtualNeon.html, copied here by tools/bundle.py)
juce_add_binary_data(VirtualNeonData SOURCES Resources/VirtualNeon.html)

target_sources(VirtualNeon PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(VirtualNeon PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../engine)

target_compile_definitions(VirtualNeon PUBLIC
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE=0)

target_link_libraries(VirtualNeon
    PRIVATE
        VirtualNeonData
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
