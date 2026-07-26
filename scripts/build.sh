#!/bin/sh
set -eu

if [ -z "${PICO_SDK_PATH:-}" ]; then
    echo "PICO_SDK_PATH is not set" >&2
    exit 2
fi

cmake -S . -B build \
    -DPICO_BOARD=pico2_w \
    -DPICO_PLATFORM=rp2350 \
    -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
