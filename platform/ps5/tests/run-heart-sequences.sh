#!/usr/bin/env bash
# Host-only regression using a caller-supplied classic or HD data directory.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
cd "$root"
if [[ $# -lt 1 || $# -gt 2 || ( $# -eq 2 && "$2" != --stress ) ]]; then
    echo "Usage: $0 /path/to/dink [--stress]" >&2; exit 2
fi
gfx_inc=()
if [[ -n ${SDL2_GFX_INCLUDE:-} ]]; then
    gfx_inc=(-I "$SDL2_GFX_INCLUDE")
else
    read -ra gfx_inc <<< "$(pkg-config --cflags SDL2_gfx)"
fi
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
"${CXX:-c++}" -std=c++17 -fpermissive -Wno-write-strings -DFREEDINK_PS5 \
    '-DPACKAGE_STRING="FreeDink test"' -ffunction-sections -fdata-sections \
    -I src -I platform/ps5/engine -I ps5_stubs "${gfx_inc[@]}" \
    $(pkg-config --cflags sdl2 SDL2_image) \
    platform/ps5/tests/test_heart_sequences.cpp \
    platform/ps5/engine/{gfx_sprites,packed_sprite_alpha,io_util}.cpp \
    src/{fastfile,dinkini,str_util,IOGfxDisplay,IOGfxSurface,ImageLoader,rect,freedink_xpm,live_sprite}.cpp \
    -Wl,--gc-sections $(pkg-config --libs sdl2 SDL2_image) -o "$out/test"
"$out/test" "$@"
