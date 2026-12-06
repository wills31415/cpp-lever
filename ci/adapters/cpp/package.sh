#!/usr/bin/env bash
# C++ adapter, Package job: install the library, then build and run a consumer that uses
# find_package(lever).
set -euo pipefail
prefix=$PWD/build/prefix
cmake -S . -B build/install -DCMAKE_CXX_COMPILER="$CXX" -DLEVER_BUILD_TESTS=OFF
cmake --install build/install --prefix "$prefix"
cmake -S tests/package -B build/consumer -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_PREFIX_PATH="$prefix"
cmake --build build/consumer
ctest --test-dir build/consumer --output-on-failure --no-tests=error
