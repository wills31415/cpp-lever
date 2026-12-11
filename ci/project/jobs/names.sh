#!/usr/bin/env bash
# The Names job (design/decisions.md S52): conflicts of names in the library's headers, from Clang's
# syntax tree — a local that hides a variable of an enclosing namespace (MSVC's C4459, found here in
# seconds on every platform), two kinds under one name in one namespace. On the runner itself, with uv
# and the pinned libclang of ci/project/names.py; Clang 18's built-in headers from the package clang-18.
set -euo pipefail
source ci/engine/steps.sh

builtins() {
    command -v clang-18 > /dev/null || { sudo apt-get update -qq && sudo apt-get install -y -qq clang-18 > /dev/null; }
}

step "Clang 18's built-in headers" builtins
step "Conflicts of names" uv run ci/project/names.py
