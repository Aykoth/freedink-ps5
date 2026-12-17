#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/source/story" "$tmp/data"
for f in dink.dat map.dat dink.ini story/main.c; do printf x > "$tmp/source/$f"; done
printf 'Example D-Mod\n' > "$tmp/source/dmod.diz"
python3 -B setup_gui/dmod_import.py import "$tmp/source" --data-root "$tmp/data" --id island >/dev/null
# Simulate a previously installed archive filename in a legacy FDD1 manifest.
sed -i '3s/.*/old-package-2_06.dmod/' "$tmp/data/dmods/island/freedink-dmod-v1.txt"
mkdir "$tmp/data/dmods/partial"
ln -s island "$tmp/data/dmods/alias"
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror platform/ps5/tests/test_dmod_store.cpp platform/ps5/online/dmod_store.cpp -o "$tmp/test"
"$tmp/test" "$tmp/data"
