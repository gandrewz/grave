cmake_minimum_required(VERSION 3.22)
file(STRINGS VERSION GRAVE_VERSION LIMIT_COUNT 1)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(GRAVE VERSION ${GRAVE_VERSION} LANGUAGES C CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # no extra Windows runtime to install
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(GRAVE_PLUGIN "Build the plugin as well as the engine tools" ON)
set(GRAVE_CHANNEL "Beta" CACHE STRING "Beta or Stable. They install side by side as separate plugins.")

add_library(grave_engine STATIC engine/Heat.cpp)
target_include_directories(grave_engine PUBLIC engine)
set_target_properties(grave_engine PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
if(MSVC)
  target_compile_options(grave_engine PRIVATE /O2 /W3)
else()
  target_compile_options(grave_engine PRIVATE -O3 -fno-math-errno -fno-trapping-math -Wall -Wno-array-bounds -Wno-stringop-overflow)
endif()
add_executable(grave_cli tools/grave_cli.cpp)
target_link_libraries(grave_cli PRIVATE grave_engine)

if(GRAVE_PLUGIN)
  set(JUCE_DIR "" CACHE PATH "JUCE checkout, pinned to 9.0.7")
  if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
  else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
      GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a GIT_PROGRESS TRUE) # 9.0.7
    FetchContent_MakeAvailable(juce)
  endif()

  if(GRAVE_CHANNEL STREQUAL "Stable")
    set(G_NAME "GRAVE")
    set(G_CODE "GrvS")
    set(G_ID "com.grave.grave")
  else()
    set(G_NAME "GRAVE Beta")
    set(G_CODE "GrvB")
    set(G_ID "com.grave.grave.beta")
  endif()
  set(G_FORMATS VST3)
  if(APPLE)
    list(APPEND G_FORMATS AU)
  endif()
  juce_add_plugin(GravePlugin
    PRODUCT_NAME "${G_NAME}" COMPANY_NAME "GRAVE" BUNDLE_ID ${G_ID}
    PLUGIN_MANUFACTURER_CODE Grve PLUGIN_CODE ${G_CODE}
    FORMATS ${G_FORMATS} VST3_CATEGORIES Fx Distortion AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE)
  juce_add_binary_data(GraveAssets SOURCES assets/fonts/Tinos-Regular.ttf assets/fonts/Inter-Regular.otf assets/fonts/Inter-Medium.otf)
  target_sources(GravePlugin PRIVATE plugin/Processor.cpp plugin/Editor.cpp)
  target_compile_definitions(GravePlugin PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
    GRAVE_RELEASE_URL="https://github.com/gandrewz/grave/releases/latest" GRAVE_CHANNEL_NAME="${GRAVE_CHANNEL}")
  target_link_libraries(GravePlugin PRIVATE grave_engine GraveAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

if(GRAVE_PLUGIN) # links the plugin's own compiled code, so it tests exactly what ships (and builds fast)
  add_executable(grave_plugin_check tools/plugin_check.cpp)
  target_include_directories(grave_plugin_check PRIVATE $<TARGET_PROPERTY:GravePlugin,INCLUDE_DIRECTORIES>)
  target_compile_definitions(grave_plugin_check PRIVATE $<TARGET_PROPERTY:GravePlugin,COMPILE_DEFINITIONS>)
  target_link_libraries(grave_plugin_check PRIVATE GravePlugin grave_engine GraveAssets)
endif()
