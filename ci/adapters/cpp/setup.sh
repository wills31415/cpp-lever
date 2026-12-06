#!/usr/bin/env bash
# C++ adapter: makes the toolchain of a configuration available and exports CXX to the job.
#
#     ci/adapters/cpp/setup.sh <toolchain> <version>
#
# In a pinned container (Linux) the toolchain and the build tools are installed with explicit
# major versions; on provider images (version "image") the image's toolchain is used as is.
set -euo pipefail
toolchain=$1 version=$2

apt_install() {
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends "$@" > /dev/null
}

case "$toolchain" in
    gcc)        # official gcc:<version> image: the compiler is the image's
        apt_install cmake ninja-build
        cxx=g++ ;;
    clang)      # ubuntu:24.04 image: Clang from the distribution or from apt.llvm.org
        apt_install ca-certificates curl cmake ninja-build libstdc++-14-dev
        if ! apt-cache show "clang-$version" > /dev/null 2>&1; then
            install -d /etc/apt/keyrings
            curl -fsSL --retry 5 https://apt.llvm.org/llvm-snapshot.gpg.key -o /etc/apt/keyrings/llvm.asc
            echo "deb [signed-by=/etc/apt/keyrings/llvm.asc] http://apt.llvm.org/noble/ llvm-toolchain-noble-$version main" \
                > /etc/apt/sources.list.d/llvm.list
        fi
        apt_install "clang-$version" "libclang-rt-$version-dev"
        cxx=clang++-$version ;;
    apple-clang)
        cxx=/usr/bin/clang++ ;;
    msvc)
        cxx=cl ;;
    *)
        echo "unknown toolchain: $toolchain" >&2; exit 1 ;;
esac

echo "CXX=$cxx" >> "${GITHUB_ENV:-/dev/null}"
if [[ $toolchain != msvc ]]; then "$cxx" --version | head -1; fi
cmake --version | head -1
