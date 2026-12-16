#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/data"
"${CXX:-c++}" -DFREEDINK_PS5=1 -std=c++11 -Wall -Wextra -Werror \
  -I platform/ps5/engine platform/ps5/tests/test_ps5_stat_policy.cpp \
  platform/ps5/engine/ps5_save_paths.cpp -Wl,--wrap=fstat -o "$tmp/test"
"$tmp/test" "$tmp/data"
