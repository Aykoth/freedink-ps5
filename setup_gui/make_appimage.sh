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
if [[ "${2:-}" == "--rc3" ]]; then
    test "$#" -eq 3 || { echo "Expected output path, --rc3, and wheel directory" >&2; exit 2; }
    test ! -e "$OUT" || { echo "Output already exists" >&2; exit 1; }
    git ls-files -z --cached --others --exclude-standard | tar --null -T - -cf - | tar -xf - -C "$SRC"
    python3 setup_gui/release/stage_linux.py "$3" "$SRC/_pydeps"
elif [[ "${2:-}" == "--rc2" ]]; then
    test "$#" -eq 3 || { echo "Expected output path, --rc2, and wheel directory" >&2; exit 2; }
    test ! -e "$OUT" || { echo "Output already exists" >&2; exit 1; }
    python3 setup_gui/release/stage_rc2.py "$ROOT" "$STAGE/source"
    tar -xzf "$STAGE/source/rc2-e4cb88b.tar.gz" --no-same-owner -C "$SRC"
    python3 setup_gui/release/stage_linux.py "$3" "$SRC/_pydeps"
else
    # A development build uses the current commit and local packaging dependencies.
    git archive HEAD | tar -x -C "$SRC"
    PYDEPS="$ROOT/build/portable-stage/pydeps"
    test -d "$PYDEPS/PyQt6"
    test -d "$PYDEPS/PIL"
    cp -a "$PYDEPS" "$SRC/_pydeps"
fi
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
export PYTHONPATH="$ROOT/_pydeps"
export PYTHONNOUSERSITE=1
if [[ "${1:-}" == --prepare-ca || "${1:-}" == --refresh-ca || "${1:-}" == --verify-ca ]]; then
    exec python3 "$ROOT/setup_gui/ca_bundle.py" "$@"
fi
if ! python3 -c 'import sys; assert sys.version_info[:2] == (3,14); import PyQt6, PIL' 2>/dev/null; then
    echo "This AppImage requires Python 3.14 and compatible Linux runtime libraries." >&2
    exit 1
fi
if [[ "${1:-}" == --workflow ]]; then
    shift
    exec python3 -u "$ROOT/setup_gui/workflow.py" "$@"
fi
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
chmod -R a+rX "$APP"
ARCH=x86_64 "$TOOL" --appimage-extract-and-run "$APP" "$OUT"
(cd "$(dirname "$OUT")" && sha256sum -- "$(basename "$OUT")") > "$OUT.sha256"
