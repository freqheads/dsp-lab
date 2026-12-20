cmake_minimum_required(VERSION 3.16)
project(DSPLab VERSION 1.1.0 LANGUAGES CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# The analysis target is header-only and has no Python or chip-library dependency.
add_library(dsp_lab_analysis INTERFACE)
add_library(DSPLab::analysis ALIAS dsp_lab_analysis)
set_target_properties(dsp_lab_analysis PROPERTIES EXPORT_NAME analysis)
target_compile_features(dsp_lab_analysis INTERFACE cxx_std_17)
target_include_directories(dsp_lab_analysis INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/dsp_lab/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

option(DSP_LAB_BUILD_EXAMPLES "Build the standalone C++ word example" OFF)
if(DSP_LAB_BUILD_EXAMPLES)
  add_executable(dsp-lab-words-example examples/cpp_words.cpp)
  target_link_libraries(dsp-lab-words-example PRIVATE DSPLab::analysis)
endif()

# An embedding application supplies its chosen upstream decoder target. We do
# not fetch dependencies, firmware or device configuration during configuration.
option(DSP_LAB_BUILD_DSP56300_DRIVER "Build the optional processor decoder wrapper" OFF)
if(DSP_LAB_BUILD_DSP56300_DRIVER)
  if(NOT TARGET dsp56kEmu)
    message(FATAL_ERROR "Provide the upstream dsp56kEmu target before adding DSP Lab")
  endif()
  add_executable(dsp-lab-dsp56300 src/dsp_lab/firmware/backends/dsp56300_driver.cpp)
  target_compile_features(dsp-lab-dsp56300 PRIVATE cxx_std_17)
  target_link_libraries(dsp-lab-dsp56300 PRIVATE dsp56kEmu)
endif()

install(DIRECTORY src/dsp_lab/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(TARGETS dsp_lab_analysis EXPORT DSPLabTargets)
install(EXPORT DSPLabTargets NAMESPACE DSPLab:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/DSPLab)
configure_package_config_file(cmake/DSPLabConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/DSPLab)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/DSPLab)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/DSPLab)
