#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
"${CXX:-c++}" -std=c++11 -O0 -Wall -Wextra -Werror platform/ps5/tests/test_hd_glow.cpp -o "$out/test"
"$out/test"
