#!/usr/bin/env bash
# C++ adapter: configures, builds and tests one variant (charter §7.8).
#
#     ci/adapters/cpp/build.sh <variant> <toolchain> [extra CMake arguments...]
#
# Variants: release (-O2, no instrumentation), verification (sanitizers available to the
# toolchain, hardened standard library, contracts enforced, -O1), fma (release with fused
# multiply-add allowed), thread (ThreadSanitizer, Concurrency job). CXX comes from setup.sh.
#
# Environment (from the CI's plan): LATEST=true on the latest version of a toolchain, where the
# Release job also runs the floating-point option tests (charter §7.8); REPEAT_SOURCES, the test
# sources the PR adds or changes (one per line, relative to tests/), run REPEAT more times each to
# expose flaky tests (charter §7.3).
set -euo pipefail
variant=$1 toolchain=$2
shift 2

build=build/$variant
# Git Bash on Windows rewrites arguments that look like paths (/fsanitize=address): not here.
export MSYS2_ARG_CONV_EXCL='*'

args=(-DLEVER_WERROR=ON)
msvc=false
short_traces=false   # true where the sanitizer runs without the traces of the allocations
[[ $toolchain == msvc ]] && msvc=true

# Standard library hardening: libc++ for Apple Clang, libstdc++ for GCC and Clang on Linux.
hardening=-D_GLIBCXX_ASSERTIONS
[[ $toolchain == apple-clang ]] && hardening=-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG

# CMAKE_CXX_FLAGS replaces CMake's defaults: for MSVC they carry C++ exception handling (/EHsc)
# and RTTI (/GR), which the library needs (it throws std::domain_error).
msvc_base="/DWIN32 /D_WINDOWS /EHsc /GR"

case "$variant:$msvc" in
    release:false)      type=Release flags="" ; args+=("-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG") ;;
    release:true)       type=Release flags="$msvc_base" ;;
    fma:false)          type=Release flags="-march=x86-64-v3 -ffp-contract=fast" ; args+=("-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG") ;;
    fma:true)           type=Release flags="$msvc_base /arch:AVX2 /fp:contract" ;;
    verification:false) type=Debug flags="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer $hardening"
                        args+=("-DCMAKE_CXX_FLAGS_DEBUG=-g -O1" -DLEVER_CONTRACT_SEMANTIC=enforce) ;;
    # ASan excludes /RTC1 and incremental linking. /O1 as the other toolchains' -O1: the charter
    # leaves compilation without optimization uncovered (§7.8); measured, it changes nothing to the
    # duration of the tests. What made them 13 to 26 times slower than in Release (issue #157) is the
    # stack trace that MSVC's ASan records at every allocation and every release, with a slow
    # unwinder: without it (malloc_context_size=0) the same errors are detected, and the report of
    # one only lacks where the memory was allocated and freed — a failed test is therefore run
    # again with the traces (again_with_traces).
    verification:true)  type=Debug flags="$msvc_base /fsanitize=address"
                        export ASAN_OPTIONS=malloc_context_size=0
                        short_traces=true
                        args+=("-DCMAKE_CXX_FLAGS_DEBUG=/Zi /O1" "-DCMAKE_EXE_LINKER_FLAGS_DEBUG=/debug /INCREMENTAL:NO"
                               -DLEVER_CONTRACT_SEMANTIC=enforce)
                        # The tests load the ASan runtime of the toolset.
                        asan=$(ls -d "/c/Program Files/Microsoft Visual Studio/"*/*/VC/Tools/MSVC/*/bin/Hostx64/x64 | tail -1)
                        export PATH="$asan:$PATH" ;;
    thread:false)       type=Debug flags="-fsanitize=thread -fno-omit-frame-pointer"
                        args+=("-DCMAKE_CXX_FLAGS_DEBUG=-g -O1" -DLEVER_CONTRACT_SEMANTIC=enforce) ;;
    *) echo "variant $variant is not available for $toolchain" >&2; exit 1 ;;
esac

generator=()
if ! $msvc && command -v ninja > /dev/null; then generator=(-G Ninja); fi
if ! $msvc; then args+=("-DCMAKE_CXX_COMPILER=${CXX:?CXX is set by setup.sh}"); fi

# Floating-point option tests: in the Release jobs of the latest versions only; elsewhere the
# second build of the tests under Clang's undetectable options is not even made.
# (A selection made only of such tests leaves the other jobs with nothing to run.)
filter=() no_tests=error
if [[ $variant != release || ${LATEST:-false} != true ]]; then
    filter=(-LE floating-options) no_tests=ignore
    args+=(-DLEVER_UNDETECTABLE_OPTIONS_TESTS=OFF)
fi
REPEAT=5
jobs=4             # tests at a time, in the first pass and in the repetition
test_timeout=300   # seconds per test (ctest --timeout)

# The failed tests once more, with the stack traces of the allocations, where the first run had
# none: the report of a memory error is then complete. Never changes the verdict.
again_with_traces() {
    $short_traces || return 0
    echo "The failed tests again, with the stack traces of the allocations:"
    ASAN_OPTIONS='' ctest --test-dir "$build" -C $type --output-on-failure --rerun-failed --timeout $test_timeout || true
}

set -x
cmake -S . -B "$build" "${generator[@]}" -DCMAKE_BUILD_TYPE=$type "-DCMAKE_CXX_FLAGS=$flags" "${args[@]}" "$@"
cmake --build "$build" --config $type --parallel $jobs
status=0
ctest --test-dir "$build" -C $type --output-on-failure --parallel $jobs --no-tests=$no_tests --timeout $test_timeout \
      --output-junit junit.xml ${filter[@]+"${filter[@]}"} || status=$?
set +x
(( status == 0 )) || again_with_traces

# A test past half of its limit has a thin margin: the runner's variance may make it time out (issue
# #56). Reported as a warning on the run, failed or not, so that the margin is seen before it breaks.
if [[ -f $build/junit.xml ]]; then
    awk -v limit="$test_timeout" '
        match($0, /<testcase name="[^"]*"/) { name = substr($0, RSTART + 16, RLENGTH - 17) }
        match($0, / time="[0-9.]+"/) {
            t = substr($0, RSTART + 7, RLENGTH - 8) + 0
            if (name != "" && t > limit / 2) {
                printf "::warning title=Slow test::%s took %.0f s, more than half of its %d s limit\n", name, t, limit
            }
            name = ""
        }' "$build/junit.xml"
fi
(( status == 0 )) || exit $status

# New or changed tests, again and again: a flaky test fails one of the runs. As many at a time as
# in the first pass: one at a time, a pull request that changes every test spent most of its job
# here (issue #157), and a test that fails only beside others would pass.
sources=$(printf '%s\n' "${REPEAT_SOURCES:-}" | sed '/^$/d' | sed 's/[.]/\\./g' | paste -sd '|' -)
if [[ -n $sources ]]; then
    echo "Repeating the new or changed tests $REPEAT times: $sources"
    ctest --test-dir "$build" -C $type --output-on-failure --parallel $jobs --timeout $test_timeout --no-tests=ignore \
          -L "^src=($sources)\$" ${filter[@]+"${filter[@]}"} --repeat until-fail:$REPEAT || status=$?
    (( status == 0 )) || again_with_traces
    exit $status
fi
