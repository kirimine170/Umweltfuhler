#!/bin/sh
set -eu

cmake -S tests -B build/host-tests
cmake --build build/host-tests --parallel
ctest --test-dir build/host-tests --output-on-failure
