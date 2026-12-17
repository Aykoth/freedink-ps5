#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SDK=${PS5_PAYLOAD_SDK:-/opt/ps5-payload-sdk}
SYOBON=${SYOBON_ROOT:-$ROOT/../syobon-reference}
D=${FREEDINK_BUILD_DIR:-$ROOT/build/rc1-clean}
T=$SYOBON/build/host/ps5-native-tool
[[ -x "$T" ]] || { echo 'Build the patched reference host tool first (docs/BUILDING.md)' >&2; exit 1; }
TRACE=${FREEDINK_HEART_TRACE:-OFF}
case "$TRACE" in ON|OFF) ;; *) echo 'FREEDINK_HEART_TRACE must be ON or OFF' >&2; exit 2 ;; esac
echo "Heart rendering diagnostics: $TRACE"
STORAGE=${FREEDINK_STORAGE:-/data}
case "$STORAGE" in /data|/mnt/ext1|/mnt/usb[0-7]) ;; *) echo "Unsupported PS5 storage mount: $STORAGE" >&2; exit 2 ;; esac
echo "PS5 storage: $STORAGE"

cmake -S "$ROOT" -B "$D" -DCMAKE_TOOLCHAIN_FILE="$SDK/toolchain/prospero.cmake" -DFREEDINK_NATIVE_PS5=ON -DFREEDINK_STORAGE="$STORAGE" -DFREEDINK_HEART_TRACE="$TRACE" -DFREEDINK_HD_INTERFACE="${FREEDINK_HD_INTERFACE:-OFF}" -DFREEDINK_DMOD_SELECTOR="${FREEDINK_DMOD_SELECTOR:-OFF}" -DFREEDINK_DMOD_ONLINE="${FREEDINK_DMOD_ONLINE:-OFF}"
cmake --build "$D" -j "${JOBS:-4}"
"$T" link --in "$D/freedink" --out "$D/converted.elf" --stub-dir "$SDK/target/lib" --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf
"$T" self --sign --in "$D/converted.elf" --out "$D/eboot.bin" --magic 0x1D3D154F
"$T" self --inspect --file "$D/eboot.bin"
sha256sum "$D/eboot.bin"

printf "%s\n" "$STORAGE" > "$D/storage.txt"
