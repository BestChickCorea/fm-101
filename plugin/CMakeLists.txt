# SPDX-License-Identifier: MPL-2.0
# FM 101 as a plugin: VST3, and AU on a Mac. First the firmware as C (plugin/translate.sh OUT), then
#   cmake -S plugin -B build/plugin -DFM101_C=OUT -DJUCE_DIR_SRC=JUCE && cmake --build build/plugin
cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
file(STRINGS "${FM101_C}/version.txt" FM101_VERSION LIMIT_COUNT 1)
string(REGEX MATCH "^[0-9]+(\\.[0-9]+)*" FM101_NUMBER "${FM101_VERSION}")
project(FM101 VERSION ${FM101_NUMBER} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# the firmware: its memory checked by the code itself (no signal handlers in someone else's DAW), its faults C++ exceptions
add_library(fm101_core STATIC Fm101.cpp "${FM101_C}/firmware.c" "${FM101_C}/wasm-rt-impl.c")
target_include_directories(fm101_core PUBLIC "${FM101_C}")
target_compile_definitions(fm101_core PUBLIC WASM_RT_USE_MMAP=0 WASM_RT_TRAP_HANDLER=fm101_trap)
if(MSVC)
  target_compile_options(fm101_core PRIVATE /EHs /wd4101 /wd4102 /wd4146 /wd4244 /wd4267 /wd4702 /wd4018 /wd4190 /wd5105)
  target_compile_definitions(fm101_core PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(fm101_core PRIVATE -fexceptions -O2)
  target_link_libraries(fm101_core PUBLIC m)
endif()
add_executable(core_test tests/core_test.cpp)
target_link_libraries(core_test PRIVATE fm101_core)

add_subdirectory("${JUCE_DIR_SRC}" juce EXCLUDE_FROM_ALL)
set(FORMATS VST3)
if(APPLE)
  list(APPEND FORMATS AU)
endif()
juce_add_plugin(FM101
  PRODUCT_NAME "FM 101" COMPANY_NAME "BestChickCorea" COMPANY_WEBSITE "https://bestchickcorea.github.io/fm-101/"
  BUNDLE_ID com.bestchickcorea.fm101 PLUGIN_MANUFACTURER_CODE Bcco PLUGIN_CODE F101
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  AU_MAIN_TYPE kAudioUnitType_MusicDevice VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE FORMATS ${FORMATS})
juce_add_binary_data(FM101_Data SOURCES ../base/assets/fonts/BarlowSemiCondensed-Bold.ttf ../base/assets/fonts/BarlowSemiCondensed-Medium.ttf)
target_sources(FM101 PRIVATE Processor.cpp Editor.cpp)
target_compile_definitions(FM101 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(FM101 PRIVATE fm101_core FM101_Data juce::juce_audio_utils juce::juce_audio_processors
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

add_executable(plugin_test tests/plugin_test.cpp)
target_link_libraries(plugin_test PRIVATE FM101 fm101_core FM101_Data)
target_include_directories(plugin_test PRIVATE $<TARGET_PROPERTY:FM101,INCLUDE_DIRECTORIES>)
target_compile_definitions(plugin_test PRIVATE $<TARGET_PROPERTY:FM101,COMPILE_DEFINITIONS>)
