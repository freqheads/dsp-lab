cmake_minimum_required(VERSION 3.16)
project(DSPLab VERSION 1.2.0 LANGUAGES CXX)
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

# Audio runtime has no Python or architecture-decoder dependency.
add_library(dsp_lab_runtime INTERFACE)
add_library(DSPLab::runtime ALIAS dsp_lab_runtime)
set_target_properties(dsp_lab_runtime PROPERTIES EXPORT_NAME runtime)
target_link_libraries(dsp_lab_runtime INTERFACE dsp_lab_analysis)

# This separate opt-in target never fetches or redistributes the GPL dependency.
include(src/dsp_lab/cmake/DSPLabVital.cmake)

option(DSP_LAB_BUILD_CMSIS_NEON "Build optional AArch64 NEON block kernels" OFF)
set(DSP_LAB_CMSIS_DSP_DIR "" CACHE PATH "External source at the reviewed CMSIS-DSP pin")
if(DSP_LAB_BUILD_CMSIS_NEON)
  if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    message(FATAL_ERROR "DSP Lab CMSIS NEON requires an AArch64 target")
  endif()
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    message(FATAL_ERROR "DSP Lab CMSIS NEON currently supports Clang/GNU only")
  endif()
  include(cmake/CMSISDSPPin.cmake)
  enable_language(C)
  add_library(dsp_lab_cmsis_runtime STATIC
    src/dsp_lab/native/cmsis_blocks.cpp
    "${DSP_LAB_CMSIS_DSP_DIR}/Source/FilteringFunctions/arm_biquad_cascade_df2T_f64.c"
    "${DSP_LAB_CMSIS_DSP_DIR}/Source/BasicMathFunctions/arm_mult_f32.c")
  add_library(DSPLab::cmsis_runtime ALIAS dsp_lab_cmsis_runtime)
  set_target_properties(dsp_lab_cmsis_runtime PROPERTIES
    EXPORT_NAME cmsis_runtime POSITION_INDEPENDENT_CODE ON)
  target_link_libraries(dsp_lab_cmsis_runtime PUBLIC DSPLab::runtime)
  target_compile_definitions(dsp_lab_cmsis_runtime
    PUBLIC DSP_LAB_HAS_CMSIS_NEON=1 PRIVATE ARM_MATH_NEON __GNUC_PYTHON__)
  target_include_directories(dsp_lab_cmsis_runtime PRIVATE
    "${DSP_LAB_CMSIS_DSP_DIR}/Include" "${DSP_LAB_CMSIS_DSP_DIR}/PrivateInclude")
  target_compile_options(dsp_lab_cmsis_runtime PRIVATE -fno-fast-math -ffp-contract=off -fvisibility=hidden
    $<$<COMPILE_LANG_AND_ID:C,Clang,AppleClang>:-fdenormal-fp-math=ieee>
    $<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang>:-fdenormal-fp-math=ieee>)
  install(TARGETS dsp_lab_cmsis_runtime EXPORT DSPLabTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
  install(FILES "${DSP_LAB_CMSIS_DSP_DIR}/LICENSE"
    DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/DSPLab RENAME CMSIS-DSP-LICENSE)
endif()

option(DSP_LAB_BUILD_EXAMPLES "Build the standalone C++ examples" OFF)
if(DSP_LAB_BUILD_EXAMPLES)
  add_executable(dsp-lab-words-example examples/cpp_words.cpp)
  target_link_libraries(dsp-lab-words-example PRIVATE DSPLab::analysis)
  add_executable(dsp-lab-runtime-example examples/cpp_runtime.cpp)
  target_link_libraries(dsp-lab-runtime-example PRIVATE DSPLab::runtime)
  add_executable(dsp-lab-runtime-integer-example examples/cpp_runtime_integer.cpp)
  target_link_libraries(dsp-lab-runtime-integer-example PRIVATE DSPLab::runtime)
  add_executable(dsp-lab-runtime-integer-transfer-example examples/cpp_runtime_integer_transfer.cpp)
  target_link_libraries(dsp-lab-runtime-integer-transfer-example PRIVATE DSPLab::runtime)

  add_executable(dsp-lab-runtime-clock-example examples/cpp_runtime_clock.cpp)
  target_link_libraries(dsp-lab-runtime-clock-example PRIVATE DSPLab::runtime)
  if(DSP_LAB_ENABLE_VITAL)
    add_executable(dsp-lab-vital-example examples/cpp_vital_runtime.cpp)
    target_link_libraries(dsp-lab-vital-example PRIVATE DSPLab::vital_runtime)
  endif()
  add_executable(dsp-lab-runtime-blocks-example examples/cpp_runtime_blocks.cpp)
  target_link_libraries(dsp-lab-runtime-blocks-example PRIVATE DSPLab::runtime)
  if(DSP_LAB_BUILD_CMSIS_NEON)
    add_executable(dsp-lab-cmsis-blocks-example examples/cpp_runtime_blocks.cpp)
    target_link_libraries(dsp-lab-cmsis-blocks-example PRIVATE DSPLab::cmsis_runtime)
  endif()
  add_executable(dsp-lab-ui-plotter-example examples/cpp_ui_plotter.cpp)
  target_link_libraries(dsp-lab-ui-plotter-example PRIVATE DSPLab::analysis)
  add_executable(dsp-lab-ui-spectrum-example examples/cpp_ui_spectrum.cpp)
  target_link_libraries(dsp-lab-ui-spectrum-example PRIVATE DSPLab::analysis)
  add_executable(dsp-lab-ui-scalar-widgets-example examples/cpp_ui_scalar_widgets.cpp)
  target_link_libraries(dsp-lab-ui-scalar-widgets-example PRIVATE DSPLab::analysis)
endif()

option(DSP_LAB_BUILD_TESTS "Build portable C++ contract tests" OFF)
if(DSP_LAB_BUILD_TESTS)
  enable_testing()
  find_package(Threads REQUIRED)
  add_executable(dsp-lab-runtime-test tests/cpp/runtime_test.cpp)
  target_link_libraries(dsp-lab-runtime-test PRIVATE DSPLab::runtime)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(dsp-lab-runtime-test PRIVATE -ffp-contract=off)
  endif()
  add_test(NAME dsp-lab-runtime COMMAND dsp-lab-runtime-test)
  add_executable(dsp-lab-runtime-integer-test tests/cpp/runtime_integer_test.cpp)
  target_link_libraries(dsp-lab-runtime-integer-test PRIVATE DSPLab::runtime)
  add_test(NAME dsp-lab-runtime-integer COMMAND dsp-lab-runtime-integer-test)
  add_executable(dsp-lab-runtime-integer-transfer-test tests/cpp/runtime_integer_transfer_test.cpp)
  target_link_libraries(dsp-lab-runtime-integer-transfer-test PRIVATE DSPLab::runtime)
  add_test(NAME dsp-lab-runtime-integer-transfer COMMAND dsp-lab-runtime-integer-transfer-test)

  add_executable(dsp-lab-runtime-clock-test tests/cpp/runtime_clock_test.cpp)
  target_link_libraries(dsp-lab-runtime-clock-test PRIVATE DSPLab::runtime)
  add_test(NAME dsp-lab-runtime-clock COMMAND dsp-lab-runtime-clock-test)
  if(DSP_LAB_ENABLE_VITAL)
    add_executable(dsp-lab-vital-test tests/cpp/vital_runtime_test.cpp)
    target_link_libraries(dsp-lab-vital-test PRIVATE DSPLab::vital_runtime)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
      target_compile_options(dsp-lab-vital-test PRIVATE -ffp-contract=off)
    endif()
    add_test(NAME dsp-lab-vital COMMAND dsp-lab-vital-test)
  endif()
  add_executable(dsp-lab-fir-test tests/cpp/fir_test.cpp)
  target_link_libraries(dsp-lab-fir-test PRIVATE DSPLab::runtime)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(dsp-lab-fir-test PRIVATE -ffp-contract=off -fno-fast-math)
  endif()
  add_test(NAME dsp-lab-fir COMMAND dsp-lab-fir-test)
  add_executable(dsp-lab-ui-plotter-test tests/cpp/ui_plotter_test.cpp)
  target_link_libraries(dsp-lab-ui-plotter-test PRIVATE DSPLab::analysis)
  add_test(NAME dsp-lab-ui-plotter COMMAND dsp-lab-ui-plotter-test)
  add_executable(dsp-lab-ui-spectrum-test tests/cpp/ui_spectrum_test.cpp)
  target_link_libraries(dsp-lab-ui-spectrum-test PRIVATE DSPLab::analysis)
  add_test(NAME dsp-lab-ui-spectrum COMMAND dsp-lab-ui-spectrum-test)
  add_executable(dsp-lab-ui-scalar-widgets-test tests/cpp/ui_scalar_widgets_test.cpp)
  target_link_libraries(dsp-lab-ui-scalar-widgets-test PRIVATE DSPLab::analysis)
  add_test(NAME dsp-lab-ui-scalar-widgets COMMAND dsp-lab-ui-scalar-widgets-test)
  add_executable(dsp-lab-rt-resource-test tests/cpp/rt_resource_test.cpp)
  target_link_libraries(dsp-lab-rt-resource-test PRIVATE DSPLab::runtime Threads::Threads)
  add_test(NAME dsp-lab-rt-resource COMMAND dsp-lab-rt-resource-test)
  add_executable(dsp-lab-runtime-blocks-test tests/cpp/runtime_blocks_test.cpp)
  target_link_libraries(dsp-lab-runtime-blocks-test PRIVATE DSPLab::runtime)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(dsp-lab-runtime-blocks-test PRIVATE -ffp-contract=off)
  endif()
  add_test(NAME dsp-lab-runtime-blocks COMMAND dsp-lab-runtime-blocks-test)
  if(DSP_LAB_BUILD_CMSIS_NEON)
    add_executable(dsp-lab-cmsis-blocks-test tests/cpp/runtime_blocks_test.cpp)
    target_link_libraries(dsp-lab-cmsis-blocks-test PRIVATE DSPLab::cmsis_runtime)
    target_compile_options(dsp-lab-cmsis-blocks-test PRIVATE -ffp-contract=off -fno-fast-math)
    add_test(NAME dsp-lab-cmsis-blocks COMMAND dsp-lab-cmsis-blocks-test)
  endif()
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
install(TARGETS dsp_lab_analysis dsp_lab_runtime EXPORT DSPLabTargets)
install(EXPORT DSPLabTargets NAMESPACE DSPLab:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/DSPLab)
configure_package_config_file(cmake/DSPLabConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/DSPLab)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/DSPLabConfigVersion.cmake
  src/dsp_lab/cmake/DSPLabVital.cmake
  src/dsp_lab/cmake/vital-source-lock.json
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/DSPLab)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/DSPLab)
