#!/bin/sh
set -eu

firmware="${1:-build/umweltfuhler.uf2}"

if [ ! -f "$firmware" ]; then
    echo "firmware not found: $firmware" >&2
    exit 2
fi

picotool load -f -x "$firmware"
