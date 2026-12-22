# Own a unique scratch child; remove it after success or a handled test failure.
string(RANDOM LENGTH 16 ALPHABET 0123456789abcdef profile_suffix)
set(profile_scratch "${CMAKE_CURRENT_BINARY_DIR}/profile-test-${profile_suffix}")
file(MAKE_DIRECTORY "${profile_scratch}")
execute_process(COMMAND "${PROFILE_BINARY}" "${profile_scratch}" RESULT_VARIABLE result)
file(REMOVE_RECURSE "${profile_scratch}")
if(NOT result EQUAL 0)
  message(FATAL_ERROR "runtime profiler test failed: ${result}")
endif()
