cmake_minimum_required(VERSION 3.22)
project(dvd_warp VERSION 0.6.1 LANGUAGES C CXX)

set(JUCE_SOURCE_DIR "" CACHE PATH "Local JUCE checkout")
if(JUCE_SOURCE_DIR)
    add_subdirectory("${JUCE_SOURCE_DIR}" JUCE)
else()
    find_package(JUCE 8.0.12 EXACT CONFIG QUIET)
    if(NOT JUCE_FOUND)
        include(FetchContent)
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                                 GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()
endif()

juce_add_plugin(dvd_warp
    COMPANY_NAME "dvd"
    BUNDLE_ID "audio.dvd.warp"
    PLUGIN_MANUFACTURER_CODE Dvda
    PLUGIN_CODE Dvwp
    NEEDS_MIDI_INPUT TRUE
    IS_SYNTH FALSE
    FORMATS VST3 Standalone
    PRODUCT_NAME "dvd.warp"
)
juce_add_binary_data(warp_art SOURCES art/discs.png art/fonts/Inter-Medium.ttf art/fonts/JetBrainsMono-Regular.ttf)
target_sources(dvd_warp PRIVATE Plugin.cpp WarpEditor.h)
target_compile_features(dvd_warp PRIVATE cxx_std_17)
target_compile_definitions(dvd_warp PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(dvd_warp PRIVATE warp_art juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(WARP_BUILD_TEST "Build the in-process DSP smoke test" OFF)
if(WARP_BUILD_TEST)
    enable_testing()
    add_executable(warp_test Smoke.cpp)
    target_link_libraries(warp_test PRIVATE dvd_warp juce::juce_audio_utils juce::juce_dsp)
    add_test(NAME warp_smoke COMMAND warp_test)
endif()

