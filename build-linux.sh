#!/usr/bin/env bash
# Build the engine for x86_64 Linux, in the openbor-linux container.
#
#   ./build-linux.sh          incremental build
#   ./build-linux.sh clean    wipe the build directory first
#
# Output: build.linux/OpenBOR2018            with debug info, for gdb
#         build.linux/release/OpenBOR2018    stripped, the one to copy around
#
# The image is built from /data/dockerfiles/openbor-linux on the build host:
# Debian 12, so the binary asks for nothing newer than glibc 2.36. Everything
# except SDL2 and libc is linked statically (BUILD_STATIC_DEPS), so the target
# machine needs only a 64-bit SDL2 -- which SteamOS and every desktop has.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
IMAGE="openbor-linux:latest"
BUILD="build.linux"

[ "${1:-}" = "clean" ] && rm -rf "$HERE/$BUILD"

# version.sh needs git, and a linked worktree's .git points outside the tree;
# mount whatever git names, read only, at the same path. Same as build-switch.sh.
GIT_MOUNTS=()
for d in "$(git -C "$HERE" rev-parse --absolute-git-dir 2>/dev/null)" \
         "$(git -C "$HERE" rev-parse --path-format=absolute --git-common-dir 2>/dev/null)"; do
    case "$d" in
        "" | "$HERE"/*) ;;
        *) GIT_MOUNTS+=(-v "$d:$d:ro") ;;
    esac
done

docker run --rm \
    -v "$HERE":/src -w /src \
    ${GIT_MOUNTS+"${GIT_MOUNTS[@]}"} \
    -u "$(id -u):$(id -g)" \
    "$IMAGE" bash -lc "
set -euo pipefail
git config --global --add safe.directory /src 2>/dev/null || true
cmake -S . -B $BUILD -G 'Unix Makefiles' \
      -DCMAKE_BUILD_TYPE=Release -DBUILD_STATIC_DEPS=ON
cmake --build $BUILD -j \"\$(nproc)\"
mkdir -p $BUILD/release
strip --strip-unneeded -o $BUILD/release/OpenBOR2018 $BUILD/OpenBOR2018
"

echo
ls -lh "$HERE/$BUILD/OpenBOR2018" "$HERE/$BUILD/release/OpenBOR2018"
