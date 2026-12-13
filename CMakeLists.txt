cmake_minimum_required(VERSION 3.16)
project(ZYNNM_XT VERSION 3.0.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_DIR ""  CACHE PATH "Folder of JUCE 6.0.8")
set(ZYN_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "ZynAddSubFX source root (has src/ and rtosc/)")
set(ZYN_BUILD "" CACHE PATH "Build folder of the engine step (has the .a libraries)")
set(ZYN_VST2_SDK "" CACHE PATH "Optional: VST2 SDK folder (has pluginterfaces/vst2.x)")

if(NOT JUCE_DIR)
    message(FATAL_ERROR "Set -DJUCE_DIR=<path to JUCE 6.0.8>")
endif()
if(NOT ZYN_BUILD)
    message(FATAL_ERROR "Set -DZYN_BUILD=<engine build folder>")
endif()

# ---- engine libraries (built by the engine step) ---------------------------
foreach(lib zynaddsubfx_core zynaddsubfx_nio zynaddsubfx_gui_bridge rtosc-cpp rtosc)
    file(GLOB_RECURSE found "${ZYN_BUILD}/lib${lib}.a")
    list(LENGTH found n)
    if(n EQUAL 0)
        message(FATAL_ERROR "Engine library lib${lib}.a not found under ${ZYN_BUILD}")
    endif()
    list(GET found 0 path)
    list(APPEND ZYN_LIBS "${path}")
endforeach()

set(ZYN_SYSTEM_LIBS fftw3 mxml lo z pthread
    ws2_32 iphlpapi winmm wsock32)

set(ZYN_DEFS NO_UI=1 DISABLE_GUI USE_NSM=1 WIN32 ASM_F2I_YES HAVE_ASYNC=0)
set(ZYN_INCS "${ZYN_ROOT}/src" "${ZYN_ROOT}/rtosc/include" "${ZYN_BUILD}/src")

set(ENGINE_HOST_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/Source/EngineHost.cpp")
set_source_files_properties("${ENGINE_HOST_SOURCE}" PROPERTIES
    COMPILE_DEFINITIONS "${ZYN_DEFS}"
    INCLUDE_DIRECTORIES "${ZYN_INCS}")

# ---- Test 1: engine only, no JUCE, no window -------------------------------
add_executable(EngineSmokeTest tests/EngineSmokeTest.cpp "${ENGINE_HOST_SOURCE}")
target_link_libraries(EngineSmokeTest PRIVATE
    -Wl,--start-group ${ZYN_LIBS} -Wl,--end-group ${ZYN_SYSTEM_LIBS}
    -static -static-libgcc -static-libstdc++)

# ---- Test 2: the JUCE plugin / standalone ----------------------------------
add_compile_options(-Wa,-mbig-obj)                 # JUCE objects are huge on MinGW
add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601)   # Windows 7

if(ZYN_VST2_SDK)
    set(ZYN_FORMATS Standalone VST3 VST)
else()
    set(ZYN_FORMATS Standalone VST3)
endif()

add_subdirectory("${JUCE_DIR}" JUCE)
if(ZYN_VST2_SDK)
    juce_set_vst2_sdk_path("${ZYN_VST2_SDK}")
endif()

juce_add_plugin(ZynnmXT
    COMPANY_NAME "ZYNNM"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE ZyNm
    PLUGIN_CODE Zxt1
    FORMATS ${ZYN_FORMATS}
    PRODUCT_NAME "ZYNNM XT")

juce_generate_juce_header(ZynnmXT)

target_sources(ZynnmXT PRIVATE
    Source/ZynProcessor.h
    Source/ZynProcessor.cpp
    Source/ZynEditor.h
    Source/ZynEditor.cpp
    "${ENGINE_HOST_SOURCE}")

target_compile_definitions(ZynnmXT PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_WINRT_MIDI=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_include_directories(ZynnmXT PRIVATE Source)

target_link_libraries(ZynnmXT PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    -Wl,--start-group ${ZYN_LIBS} -Wl,--end-group ${ZYN_SYSTEM_LIBS})

target_link_options(ZynnmXT PUBLIC -static -static-libgcc -static-libstdc++)
