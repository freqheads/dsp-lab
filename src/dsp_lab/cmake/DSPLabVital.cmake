# Optional external GPL dependency. No source is fetched or installed by DSP Lab.
option(DSP_LAB_ENABLE_VITAL "Enable the optional GPL Vital SIMD adapter" OFF)
set(DSP_LAB_VITAL_INCLUDE_DIR "" CACHE PATH
  "Directory containing pinned Vital src/synthesis/framework/poly_values.h")

if(DSP_LAB_ENABLE_VITAL AND NOT TARGET DSPLab::vital_runtime)
  if(NOT TARGET DSPLab::runtime)
    message(FATAL_ERROR "Create DSPLab::runtime before enabling the Vital adapter")
  endif()
  set(_dsp_lab_vital_header "${DSP_LAB_VITAL_INCLUDE_DIR}/poly_values.h")
  if(NOT IS_ABSOLUTE "${DSP_LAB_VITAL_INCLUDE_DIR}" OR
      NOT EXISTS "${_dsp_lab_vital_header}")
    message(FATAL_ERROR
      "Set DSP_LAB_VITAL_INCLUDE_DIR to the absolute pinned Vital framework directory")
  endif()
  file(SHA256 "${_dsp_lab_vital_header}" _dsp_lab_vital_actual_sha256)
  set(_dsp_lab_vital_expected_sha256
    "e31805d35e0c8fe5ba5277f7e6a8ce38dbea1d5c0876f15bf55eca9cb4d4671a")
  if(NOT _dsp_lab_vital_actual_sha256 STREQUAL _dsp_lab_vital_expected_sha256)
    message(FATAL_ERROR
      "Vital poly_values.h SHA256 mismatch; use the revision in vital-source-lock.json")
  endif()
  # Recheck the pin when an already configured build sees external bytes change.
  # Otherwise the compiler could rebuild with a replaced header without a new
  # configure-time validation.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_dsp_lab_vital_header}" "${CMAKE_CURRENT_LIST_DIR}/vital-source-lock.json")
  add_library(DSPLab::vital_runtime INTERFACE IMPORTED)
  file(TO_CMAKE_PATH "${_dsp_lab_vital_header}" _dsp_lab_vital_header_include)
  set_target_properties(DSPLab::vital_runtime PROPERTIES
    INTERFACE_LINK_LIBRARIES DSPLab::runtime
    INTERFACE_INCLUDE_DIRECTORIES "${DSP_LAB_VITAL_INCLUDE_DIR}"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${DSP_LAB_VITAL_INCLUDE_DIR}"
    INTERFACE_COMPILE_DEFINITIONS
      "DSP_LAB_ENABLE_VITAL=1;DSP_LAB_VITAL_HEADER_PATH=\"${_dsp_lab_vital_header_include}\"")
  message(STATUS
    "Optional Vital SIMD adapter enabled: external GPL-3.0-or-later dependency")
  unset(_dsp_lab_vital_header)
  unset(_dsp_lab_vital_actual_sha256)
  unset(_dsp_lab_vital_expected_sha256)
  unset(_dsp_lab_vital_header_include)
endif()
