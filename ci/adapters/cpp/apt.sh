#!/usr/bin/env bash
# apt_install <package>…: installs Debian or Ubuntu packages without asking, as root (sudo when the
# job is not). The mirrors are refreshed in place: during a sync an index may be refused ("File has
# unexpected size … Mirror sync in progress?", #147). apt retries each download (Acquire::Retries),
# and the update itself is tried again after 15 s, then 45 s: a sync lasts seconds to minutes.
apt_install() {
    local root=() attempt pause
    if [[ $(id -u) != 0 ]]; then root=(sudo); fi
    export DEBIAN_FRONTEND=noninteractive
    for attempt in 1 2 3; do
        if "${root[@]}" apt-get update -qq -o Acquire::Retries=3; then
            break
        fi
        if [[ $attempt == 3 ]]; then
            return 1
        fi
        pause=$((attempt == 1 ? 15 : 45))
        echo "apt-get update failed (attempt $attempt of 3): again in $pause s" >&2
        sleep "$pause"
    done
    "${root[@]}" apt-get install -y -qq --no-install-recommends -o Acquire::Retries=3 "$@" > /dev/null
}
