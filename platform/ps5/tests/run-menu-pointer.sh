#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror platform/ps5/tests/test_menu_pointer.cpp -o "$tmp/test"
"$tmp/test"
