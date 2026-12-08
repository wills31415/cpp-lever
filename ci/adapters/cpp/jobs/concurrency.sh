#!/usr/bin/env bash
# C++ adapter, Concurrency job: the selected tests ($SELECTION, one per line) built and run under
# ThreadSanitizer with the toolchain of the configuration ($TOOLCHAIN, $CXX).
set -euo pipefail
source ci/engine/steps.sh

selection=$(mktemp)
printf '%s\n' "$SELECTION" > "$selection"
step "ThreadSanitizer" ci/adapters/cpp/build.sh thread "$TOOLCHAIN" "-DLEVER_TEST_SELECTION=$selection"
