# Header-only target. Installing DSP Lab does not require a compiler.
if(NOT TARGET DSPLab::analysis)
  add_library(DSPLab::analysis INTERFACE IMPORTED)
  get_filename_component(_DSP_LAB_PACKAGE "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
  set_target_properties(DSPLab::analysis PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${_DSP_LAB_PACKAGE}/include"
    INTERFACE_COMPILE_FEATURES cxx_std_17)
endif()

if(NOT TARGET DSPLab::runtime)
  add_library(DSPLab::runtime INTERFACE IMPORTED)
  set_target_properties(DSPLab::runtime PROPERTIES INTERFACE_LINK_LIBRARIES DSPLab::analysis)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/DSPLabVital.cmake")
