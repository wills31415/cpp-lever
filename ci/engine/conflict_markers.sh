#!/usr/bin/env bash
# No committed file keeps the markers of an unresolved merge conflict: a line that begins with seven
# '<' or seven '>' followed by a space (what git writes around the two sides). A merge committed with
# its conflicts unresolved fails here, on every run, before any build.
#
#     ci/engine/conflict_markers.sh        (exit 1 listing each marker found)
set -euo pipefail
if found=$(git grep -nIE '^(<{7}|>{7}) ' -- . ':!ci/engine/conflict_markers.sh'); then
    echo "Unresolved merge conflict markers:"
    echo "$found"
    exit 1
fi
echo "No merge conflict marker in the committed files."
