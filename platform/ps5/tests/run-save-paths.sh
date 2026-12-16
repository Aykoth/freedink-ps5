#!/usr/bin/env bash
# Host-only test of the exact native save namespace and I/O implementation.
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
mkdir "$out/data"
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -I platform/ps5/engine \
    platform/ps5/tests/test_save_paths.cpp platform/ps5/engine/ps5_save_paths.cpp \
    -o "$out/test"
"$out/test" "$out/data"
