#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/source/story" "$tmp/source/graphics/inter/save" "$tmp/data/dink"
for f in dink.dat map.dat dink.ini story/main.c graphics/inter/save/dir.ff graphics/modified.bmp graphics/other.bmp; do printf x > "$tmp/source/$f"; done
printf 'Test Quest v1.0\n' > "$tmp/source/dmod.diz"
for id in clean changed other; do
    python3 -B setup_gui/dmod_import.py import "$tmp/source" --data-root "$tmp/data" --id "$id" >/dev/null
    mkdir -p "$tmp/data/dmod-saves/installed/$id"
    printf keep-save > "$tmp/data/dmod-saves/installed/$id/save1.dat"
done
printf base > "$tmp/data/dink/map.dat"
printf never-remove > "$tmp/data/outside"
printf custom > "$tmp/data/dmods/changed/custom-save.dat"
printf modified > "$tmp/data/dmods/changed/graphics/modified.bmp"
rm "$tmp/data/dmods/changed/graphics/other.bmp"
ln -s "$tmp/data/outside" "$tmp/data/dmods/changed/graphics/other.bmp"
ln -s other "$tmp/data/dmods/alias"
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror platform/ps5/tests/test_dmod_uninstall.cpp platform/ps5/online/dmod_store.cpp -o "$tmp/test"
"$tmp/test" "$tmp/data"
python3 -B setup_gui/dmod_import.py import "$tmp/source" --data-root "$tmp/data" --id clean >/dev/null
test "$(cat "$tmp/data/dmod-saves/installed/clean/save1.dat")" = keep-save
echo "Reinstallation preserved original save"
