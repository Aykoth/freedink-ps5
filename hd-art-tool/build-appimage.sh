#!/usr/bin/env bash
# usage: build-appimage.sh PROGRAM_FOLDER APPIMAGETOOL OUT.AppImage   PROGRAM_FOLDER comes from build.py on Linux.
set -euo pipefail
[ ! -e "$3" ] || { echo "exists: $3"; exit 1; }
W=$(cd "$(dirname "$0")/.." && pwd); S=$(mktemp -d -p "$(dirname "$3")"); trap 'rm -rf "$S"' EXIT; A=$S/AppDir
cp -r "$1" "$A"; cp "$W/engine/share/pixmaps/freedink.png" "$A/freedink-hd-art.png"
printf '%s\n' '[Desktop Entry]' Type=Application 'Name=FreeDink HD Art' Exec=AppRun Icon=freedink-hd-art Terminal=false 'Categories=Graphics;' > "$A/freedink-hd-art.desktop"
printf '%s\n' '#!/usr/bin/env bash' 'exec "$(dirname "$(readlink -f "$0")")/FreeDink-HD-Art" "$@"' > "$A/AppRun"
chmod -R u=rwX,go=rX "$A"; chmod 755 "$A/AppRun"
ARCH=x86_64 "$2" --appimage-extract-and-run "$A" "$3" > "$3.log" 2>&1 || { tail "$3.log"; exit 1; }
sha256sum "$3"
