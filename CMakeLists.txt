# C++ LEVER: header-only C++23 library (charter §5.4).
cmake_minimum_required(VERSION 3.28)

file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/VERSION LEVER_VERSION LIMIT_COUNT 1)
project(lever VERSION ${LEVER_VERSION} LANGUAGES CXX)

# No C++20 modules while Apple Clang is in the CI (charter §5.4): no module scanning, which would
# also require clang-scan-deps, absent from some Clang packages.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(LEVER_TOP_LEVEL ${PROJECT_IS_TOP_LEVEL})
option(LEVER_BUILD_TESTS "Build the tests" ${LEVER_TOP_LEVEL})
option(LEVER_WERROR "Treat warnings as errors in tests" OFF)
set(LEVER_CONTRACT_SEMANTIC "" CACHE STRING
    "Contract semantic for the tests: ignore, observe, enforce or quick_enforce (empty: default)")

include(cmake/lever.cmake)

# Libraries, in stratum order (charter §5.1).
add_subdirectory(include/lever/core)
add_subdirectory(include/lever/bigint)
add_subdirectory(include/lever/fpa)
add_subdirectory(include/lever/numbers)
add_subdirectory(include/lever/mdarray)
add_subdirectory(include/lever/logic)
add_subdirectory(include/lever/sets)
add_subdirectory(include/lever/generators)
add_subdirectory(include/lever/algebra)
add_subdirectory(include/lever/integer)
add_subdirectory(include/lever/rational)
add_subdirectory(include/lever/modular)
add_subdirectory(include/lever/complex)
add_subdirectory(include/lever/certified)
add_subdirectory(include/lever/real)
add_subdirectory(include/lever/linear)
add_subdirectory(include/lever/polynomial)
add_subdirectory(include/lever/measure_theory)
add_subdirectory(include/lever/quantity)
add_subdirectory(include/lever/elementary)
add_subdirectory(include/lever/special)
add_subdirectory(include/lever/random)
add_subdirectory(include/lever/probability)

lever_finalize()

if(LEVER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
