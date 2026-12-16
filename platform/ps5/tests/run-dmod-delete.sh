#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/data"
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror platform/ps5/tests/test_dmod_delete.cpp platform/ps5/online/dmod_store.cpp -o "$tmp/test"
"$tmp/test" "$tmp/data"
