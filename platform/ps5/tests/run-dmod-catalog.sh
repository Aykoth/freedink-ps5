#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -I platform/ps5/online \
    platform/ps5/tests/test_dmod_catalog.cpp platform/ps5/online/dmod_catalog.cpp -o "$out/test"
"$out/test" "$@"
