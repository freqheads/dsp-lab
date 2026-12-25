# Same-recipe complete scalar stream comparison; no timing/performance gate.
execute_process(COMMAND "${REFERENCE}" RESULT_VARIABLE reference_status
  OUTPUT_VARIABLE reference_output ERROR_VARIABLE reference_error)
if(NOT reference_status STREQUAL "0")
  message(FATAL_ERROR "Frozen dev25 fixture failed: ${reference_status}: ${reference_error}")
endif()
execute_process(COMMAND "${CANDIDATE}" RESULT_VARIABLE candidate_status
  OUTPUT_VARIABLE candidate_output ERROR_VARIABLE candidate_error)
if(NOT candidate_status STREQUAL "0")
  message(FATAL_ERROR "Current span fixture failed: ${candidate_status}: ${candidate_error}")
endif()
string(LENGTH "${reference_output}" reference_length)
if(reference_length LESS 100000)
  message(FATAL_ERROR "Fixture did not emit the complete observation stream")
endif()
if(NOT reference_output STREQUAL candidate_output)
  message(FATAL_ERROR "Cached push span observation streams differ for this compiler recipe")
endif()
