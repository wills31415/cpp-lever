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
add_subdirectory(include/lever/notions/version)
add_subdirectory(include/lever/notions/core)
add_subdirectory(include/lever/notions/big_integers)
add_subdirectory(include/lever/notions/floating_point_arithmetic)
add_subdirectory(include/lever/notions/numbers)
add_subdirectory(include/lever/notions/mdarray)
add_subdirectory(include/lever/notions/logic)
add_subdirectory(include/lever/notions/sets)
add_subdirectory(include/lever/notions/generators)
add_subdirectory(include/lever/notions/algebra)
add_subdirectory(include/lever/notions/integer)
add_subdirectory(include/lever/notions/rational)
add_subdirectory(include/lever/notions/modular)
add_subdirectory(include/lever/notions/complex)
add_subdirectory(include/lever/notions/certified)
add_subdirectory(include/lever/notions/real)
add_subdirectory(include/lever/notions/linear_algebra)
add_subdirectory(include/lever/notions/polynomial)
add_subdirectory(include/lever/notions/combinatorics)
add_subdirectory(include/lever/notions/measure_theory)
add_subdirectory(include/lever/notions/quantity)
add_subdirectory(include/lever/notions/elementary_functions)
add_subdirectory(include/lever/notions/special_functions)
add_subdirectory(include/lever/notions/random)
add_subdirectory(include/lever/notions/probability)

lever_finalize()

if(LEVER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
