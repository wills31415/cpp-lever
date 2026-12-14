#!/usr/bin/env bash
# Every macro defined by a public header is prefixed with LEVER_ (charter §4.8).
set -euo pipefail
bad=$(grep -rnE '^[[:space:]]*#[[:space:]]*define[[:space:]]+[A-Za-z_]' include ci/project/*.hpp.in \
      | grep -vE '#[[:space:]]*define[[:space:]]+LEVER_' || true)
if [[ -n $bad ]]; then
    echo "Macros without the LEVER_ prefix:"; echo "$bad"; exit 1
fi
echo "All macros are prefixed."
