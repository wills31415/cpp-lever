#!/usr/bin/env bash
# The References job (charter §7.6, §7.5): every tools/references/<family>.py regenerates its files in
# memory and compares them with the committed ones (--check). A committed vector can only differ from
# its generator if the generator or one of the files it writes changed, so a PR checks only those:
#
#     ci/project/references.sh <changed-files>     (one path per line, or ALL)
#
# - ALL (unknown path, dispatch without a PR, background run), any change under tools/references/
#   (generators import each other's helpers) or of the infrastructure (.github/, ci/, cmake/, the root
#   CMakeLists.txt): every generator;
# - otherwise, a generator named in the first four lines of a changed file (every generated file names
#   its generator in its header; documentation that merely cites a generator does not count).
# A generator that declares its requirements (PEP 723 inline metadata, pinned versions) runs under uv.
set -euo pipefail
changed=$1

generators=()
# The infrastructure that runs them (the workflows, the CI scripts, the build) checks all, as the test
# selection does for an unknown path.
if grep -qx 'ALL' "$changed" || grep -qE '^(tools/references/|\.github/|ci/|cmake/|CMakeLists\.txt$)' "$changed"; then
    generators=(tools/references/*.py)
else
    for generator in tools/references/*.py; do
        while IFS= read -r path; do
            if [[ -f $path ]] && head -4 "$path" | grep -qF "$generator"; then
                generators+=("$generator")
                break
            fi
        done < "$changed"
    done
fi

if (( ${#generators[@]} == 0 )); then
    echo "No generator or generated file changed: no reference to check."
    exit 0
fi
status=0
for generator in "${generators[@]}"; do
    echo "::group::$generator --check"
    if grep -q '^# /// script$' "$generator"; then
        uv run --no-project "$generator" --check || status=1
    else
        python3 "$generator" --check || status=1
    fi
    echo "::endgroup::"
done
exit $status
