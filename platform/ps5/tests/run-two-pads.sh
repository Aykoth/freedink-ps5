#!/usr/bin/env bash
# Host-only input test; requires SDL 2.0.14+ with virtual joystick support.
set -euo pipefail
cd "$(dirname "$0")/../../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
gfx_inc=()
if [[ -n ${SDL2_GFX_INCLUDE:-} ]]; then
    gfx_inc=(-idirafter "$SDL2_GFX_INCLUDE")
else
    read -ra gfx_inc <<< "$(pkg-config --cflags SDL2_gfx)"
fi
"${CXX:-c++}" -std=c++17 -fpermissive -Wno-write-strings -DFREEDINK_PS5 \
    '-DSDL_HINT_ANDROID_SEPARATE_MOUSE_AND_TOUCH="SDL_ANDROID_SEPARATE_MOUSE_AND_TOUCH"' \
    -g -fsanitize=address -ffunction-sections -fdata-sections -I src -I platform/ps5/engine -I ps5_stubs \
    $(pkg-config --cflags sdl2) "${gfx_inc[@]}" \
    platform/ps5/tests/test_two_pads.cpp platform/ps5/engine/{input,update_frame}.cpp \
    -Wl,--gc-sections $(pkg-config --libs sdl2) -o "$out/test"
"$out/test"
