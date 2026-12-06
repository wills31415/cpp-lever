# Runs PROGRAM and succeeds only if it terminates abnormally (non-zero status or signal) and, when
# EXPECT is given, prints a line matching it. Used for contract semantics that terminate.
cmake_minimum_required(VERSION 3.28)
execute_process(COMMAND ${PROGRAM} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
# A hang is no termination: a test killed by the timeout fails (it used to pass as "terminated").
if("${result}" MATCHES "[Tt]ime[d ]*out")
    message(FATAL_ERROR "${PROGRAM} did not terminate within 120 s: ${result}\n${out}${err}")
endif()
if(result EQUAL 0)
    message(FATAL_ERROR "${PROGRAM} was expected to terminate, it returned 0\n${out}${err}")
endif()
if(DEFINED EXPECT AND NOT "${out}${err}" MATCHES "${EXPECT}")
    message(FATAL_ERROR "${PROGRAM} terminated (${result}) without the expected message '${EXPECT}'\n${out}${err}")
endif()
message(STATUS "terminated as expected: ${result}")
