#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
TOOL="${APPIMAGETOOL:-$ROOT/build/appimage-tools/appimagetool}"
OUT="${1:-$ROOT/dist/FreeDink-PS5-Setup-x86_64.AppImage}"
mkdir -p "$(dirname "$OUT")"
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
APP="$STAGE/AppDir"
SRC="$APP/usr/share/freedink"
mkdir -p "$SRC"
# Export only committed source, never local assets, logs or credentials.
git archive HEAD | tar -x -C "$SRC"
cp "$SRC/share/pixmaps/freedink.png" "$APP/freedink-setup.png"
cat > "$APP/freedink-setup.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=FreeDink PS5 Setup
Exec=AppRun
Icon=freedink-setup
Terminal=false
Categories=Utility;Development;
DESKTOP
cat > "$APP/AppRun" <<'RUN'
#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)/usr/share/freedink"
export PYTHONDONTWRITEBYTECODE=1
if [[ "${1:-}" == --backend ]]; then
    shift
    exec python3 -u "$ROOT/setup_gui/backend.py" "$@"
fi
if ! python3 -c 'import PyQt6' 2>/dev/null; then
    echo "Install Python 3 and PyQt6 (Ubuntu: sudo apt install python3 python3-pyqt6)." >&2
    exit 1
fi
exec python3 "$ROOT/setup_gui/gui.py" "$@"
RUN
chmod +x "$APP/AppRun"
ARCH=x86_64 "$TOOL" --appimage-extract-and-run "$APP" "$OUT"
sha256sum "$OUT" > "$OUT.sha256"
