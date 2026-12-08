# Sourced by the scripts of unique jobs: each check is a group of the log and, when it fails, an
# annotation named after it (shown at the top of the run and in its summary), then the job stops.
#
#     step "Check name" command args...
#
# The command runs as the condition of an `if`, where `set -e` does not apply: a function passed to
# `step` chains its commands with `&&`.

step() {
    local name=$1
    shift
    echo "::group::$name"
    if "$@"; then
        echo "::endgroup::"
    else
        local status=$?
        echo "::endgroup::"
        echo "::error title=$name::$name failed (exit status $status); its log is in the group \"$name\"."
        exit "$status"
    fi
}
