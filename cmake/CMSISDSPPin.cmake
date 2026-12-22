# Exact reviewed CMSIS-DSP revision 6c27d38bd524ad829e20b2f95d6e792bea6b9b52.
# No download occurs; callers supply their external source checkout explicitly.
set(_dsp_lab_cmsis_files
  "b40930bbcf80744c86c46a12bc9da056641d722716c378f5659b9e555ef833e1 LICENSE"
  "8155cb942874d9696ecfad73a1363ce82c55c696a65798804098d32139e3c591 Include/arm_math_types.h"
  "a19249cabe27e4795400eb918df4a304f435048497a80c7a0aa649667d0e56f4 Include/arm_math_memory.h"
  "6b5c4cea575a8e6fa9d6c17c166add970fba2bce05b85f88c1b80210a320918b Include/dsp/filtering_functions.h"
  "2fd5814907f67fa95d2df2942e50fee41ee33cbeb8d3812c417e66a2fcf58d64 Include/dsp/basic_math_functions.h"
  "dedd4c46bba242e4614d0addb84710f29752cb581b087ed6a75473508b85a8a7 Include/dsp/none.h"
  "19e19e84a7ace38b648ee1d4ddbe931a87a1dbb022f446150bee980d8f75cd81 Include/dsp/utils.h"
  "7e01d32b98fe162fb8db12441eb137e4f1247c9be94f314b49cd44c5d3e7f376 Include/dsp/support_functions.h"
  "6217d9d0a3814a5880a8e6548294ec87ed535905df623afffd2f7ecf8f09871e Include/dsp/fast_math_functions.h"
  "30ab2f260f1a96b0b5153d9efeb164a2e608ae36c6a6f31a588afe3674884282 PrivateInclude/arm_compiler_specific.h"
  "cc9b085072a87ac37258116b4015d2a9731ea878db0fe355300ca1621a22f2b9 Source/FilteringFunctions/arm_biquad_cascade_df2T_f64.c"
  "1e834a3b89f7e5867466b78970c047502e0ccaba8973a5147deb2b9fd6195bdc Source/BasicMathFunctions/arm_mult_f32.c"
 )
foreach(_entry IN LISTS _dsp_lab_cmsis_files)
  string(SUBSTRING "${_entry}" 0 64 _expected)
  string(SUBSTRING "${_entry}" 65 -1 _relative)
  set(_file "${DSP_LAB_CMSIS_DSP_DIR}/${_relative}")
  if(NOT EXISTS "${_file}")
    message(FATAL_ERROR "Missing pinned CMSIS-DSP file: ${_relative}")
  endif()
  file(SHA256 "${_file}" _actual)
  if(NOT _actual STREQUAL _expected)
    message(FATAL_ERROR "CMSIS-DSP source pin mismatch: ${_relative}")
  endif()
endforeach()
