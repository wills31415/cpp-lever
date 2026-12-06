#!/usr/bin/env bash
# C++ adapter: installs the pinned ccache and makes CMake wrap the compiler with it (charter §7.6).
# The binaries are the official release archives, checked against their SHA-256 (computed on
# 2026-12-06 from https://github.com/ccache/ccache/releases/tag/v4.14.4).
set -euo pipefail
version=4.14.4
case "$(uname -s)-$(uname -m)" in
    Linux-x86_64)            archive=linux-x86_64-musl-static  sum=0bc8e7d2f7f23a9c31d824955d51e6b61eb4ffbe32ae2615696769d87c3a07a2 ;;
    Linux-aarch64)           archive=linux-aarch64-musl-static sum=9d0232495e07dc10ba498b33a3650db339b8970ed022f254af6d8270250be490 ;;
    Darwin-x86_64|Darwin-arm64) archive=darwin                 sum=de1429cbcd37d761c5b01153aa99f6f7df7b9a6796d0bd6661bea72782954c72 ;;
    *) echo "no pinned ccache for $(uname -s)-$(uname -m)" >&2; exit 1 ;;
esac
dir=${RUNNER_TEMP:?}/ccache
file=$dir/ccache.tar.gz
mkdir -p "$dir"
curl -fsSL --retry 5 --retry-all-errors -o "$file" \
     "https://github.com/ccache/ccache/releases/download/v$version/ccache-$version-$archive.tar.gz"
echo "$sum  $file" | sha256sum -c - 2>/dev/null || echo "$sum  $file" | shasum -a 256 -c -
tar -xzf "$file" -C "$dir" --strip-components 1
"$dir/ccache" --version | head -1
{
    echo "CCACHE_DIR=$GITHUB_WORKSPACE/.ccache"
    echo "CCACHE_BASEDIR=$GITHUB_WORKSPACE"
    echo "CCACHE_COMPILERCHECK=content"
    echo "CCACHE_MAXSIZE=200M"
    echo "CMAKE_CXX_COMPILER_LAUNCHER=$dir/ccache"
} >> "$GITHUB_ENV"
echo "$dir" >> "$GITHUB_PATH"
