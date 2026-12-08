#!/usr/bin/env bash
# The Architecture job (charter §4.3, §5.1, §7.3): with the toolchain of its configuration ($CXX),
# the prefixed macros, every header compiling on its own, the double rule on the include graph and
# the compile budget. Runs locally as in the CI, from the repository root.
set -euo pipefail
source ci/engine/steps.sh

# Each function chains its commands with &&: `set -e` does not apply inside the condition of `step`.

headers() {
    cmake -S . -B build/headers -G Ninja -DCMAKE_CXX_COMPILER="$CXX" -DLEVER_CHECK_HEADERS=ON -DLEVER_WERROR=ON &&
        cmake --build build/headers --target headers_standalone
}

double_rule() {
    # Strata, levels and ownership on the include graph (charter §5.1); domains from CMake.
    { command -v python3 > /dev/null || { apt-get update -qq && apt-get install -y -qq python3 > /dev/null; }; } &&
        python3 ci/project/double_rule.py --domains build/headers/lever-domains.json
}

compile_budget() {
    # Instructions per probe unit (valgrind, exact), blocking beyond the budget of the level;
    # budgets in ci/project/compile_budget.yml.
    { command -v valgrind > /dev/null || apt-get install -y -qq --no-install-recommends valgrind > /dev/null; } &&
        python3 ci/project/compile_budget.py --domains build/headers/lever-domains.json
}

step "Prefixed macros" ci/project/check_macros.sh
step "Headers compile on their own" headers
step "Double rule" double_rule
step "Compile budget" compile_budget
