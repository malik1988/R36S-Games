#!/bin/sh
set -eu

# Git Bash reports /d/... paths; Docker Desktop needs D:/... for bind mounts.
ROOT=$(cd "$(dirname "$0")" && (pwd -W 2>/dev/null || pwd))
IMAGE=r36s-billiards3d-cross:latest

export MSYS_NO_PATHCONV=1
export MSYS2_ARG_CONV_EXCL='*'

docker build -t "$IMAGE" -f "$ROOT/Dockerfile.cross" "$ROOT"
docker run --rm -v "$ROOT:/src" -w /src "$IMAGE" sh -eu -c '
    rm -rf build-arm64
    cmake -S . -B build-arm64 \
        -DCMAKE_TOOLCHAIN_FILE=toolchain-aarch64.cmake \
        -DCMAKE_BUILD_TYPE=Release
    cmake --build build-arm64 --parallel 2
    cp build-arm64/billiards3d.aarch64 ./billiards3d.aarch64
    file billiards3d.aarch64
'
