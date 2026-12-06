# Builds TARGET in BUILD_DIR (configuration CONFIG) and succeeds only if the build fails with a
# message matching EXPECT: a compile-fail test cannot pass for an unrelated reason.
cmake_minimum_required(VERSION 3.28)
execute_process(COMMAND ${CMAKE_COMMAND} --build ${BUILD_DIR} --target ${TARGET} --config ${CONFIG}
                RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(result EQUAL 0)
    message(FATAL_ERROR "${TARGET} compiled, it was expected to be refused")
endif()
if(NOT "${out}${err}" MATCHES "${EXPECT}")
    message(FATAL_ERROR "${TARGET} failed without the expected message '${EXPECT}'\n${out}${err}")
endif()
message(STATUS "refused as expected")
