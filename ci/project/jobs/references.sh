#!/usr/bin/env bash
# The References job (charter §7.6, §7.5): the committed vectors are what their generators write,
# for the generators the change concerns ($CHANGED: the changed paths, one per line, or ALL;
# ci/project/references.sh). Runs on the runner itself, with uv.
set -euo pipefail
source ci/engine/steps.sh

changed=$(mktemp)
printf '%s\n' "${CHANGED:-ALL}" > "$changed"
step "Committed vectors are what their generators write" ci/project/references.sh "$changed"
# The durable reference store (charter §7.6) needs a dedicated release, the user's decision: until
# then, the families that need mpmath commit their vectors (design/decisions.md S13).
echo "No reference store yet; the mpmath vectors are committed and checked above."
