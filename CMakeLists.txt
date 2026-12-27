cmake_minimum_required(VERSION 3.22)
project(CrystalPalace VERSION 0.2.3 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Built in, so that the plugin loads on a computer without the Microsoft runtime package.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
enable_testing()

option(CP_BUILD_PLUGIN "Build the JUCE plugin and host test" ON)

# DSP: plain C++, no JUCE.
add_library(crystal_dsp INTERFACE)
target_include_directories(crystal_dsp INTERFACE dsp)

add_executable(dsp_tests tests/dsp_tests.cpp)
target_link_libraries(dsp_tests PRIVATE crystal_dsp)
add_test(NAME dsp COMMAND dsp_tests)

if(CP_BUILD_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)

  # Rendered artwork, made by art/bench.py and art/pack.py.
  file(GLOB CRYSTAL_IMAGES CONFIGURE_DEPENDS art/images/*)
  juce_add_binary_data(artwork HEADER_NAME ArtData.h NAMESPACE artdata SOURCES ${CRYSTAL_IMAGES})

  juce_add_plugin(CrystalPalace
    PRODUCT_NAME "Crystal Palace"
    COMPANY_NAME "Radiophonic Instruments"     # shared by all of them, so that hosts can list them together
    BUNDLE_ID "local.crystalpalace.plugin"
    PLUGIN_MANUFACTURER_CODE Cpal
    PLUGIN_CODE Cpl1
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Modulation
    COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(CrystalPalace PRIVATE plugin/Processor.cpp plugin/Editor.cpp)
  target_compile_definitions(CrystalPalace PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(CrystalPalace
    PRIVATE crystal_dsp artwork juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

  # The manual goes with each, for the Help button.
  set(CRYSTAL_MANUAL "${CMAKE_CURRENT_SOURCE_DIR}/manual/Crystal Palace Manual.pdf")
  add_custom_command(TARGET CrystalPalace_VST3 POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CRYSTAL_MANUAL}" "$<TARGET_FILE_DIR:CrystalPalace_VST3>/../Resources/Crystal Palace Manual.pdf" VERBATIM)
  add_custom_command(TARGET CrystalPalace_Standalone POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CRYSTAL_MANUAL}" "$<TARGET_FILE_DIR:CrystalPalace_Standalone>" VERBATIM)

  # Loads the built VST3 as a DAW would and checks all 16 input buses.
  juce_add_console_app(host_test PRODUCT_NAME "host_test")
  target_sources(host_test PRIVATE tests/host_test.cpp)
  target_compile_definitions(host_test PRIVATE
    JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(host_test PRIVATE juce::juce_audio_processors
    juce::juce_recommended_config_flags)
  add_dependencies(host_test CrystalPalace_VST3)
  get_target_property(cp_vst3 CrystalPalace_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
  add_test(NAME host COMMAND host_test "${cp_vst3}")

  juce_add_console_app(ui_snapshot PRODUCT_NAME "ui_snapshot")
  target_sources(ui_snapshot PRIVATE tests/ui_snapshot.cpp)
  target_link_libraries(ui_snapshot PRIVATE CrystalPalace crystal_dsp artwork juce::juce_audio_utils)
  add_test(NAME window COMMAND ui_snapshot)
endif()
