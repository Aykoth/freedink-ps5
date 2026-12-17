#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SYOBON="${SYOBON_ROOT:-$ROOT/../syobon-reference}"

TITLE_ID="PPSA89215"
APP_NAME="GNU FreeDink"
CONTENT_SUFFIX="FREEDINKPS500001"

TOOL="$SYOBON/build/host/ps5-native-tool"
TEMPLATE="$ROOT/packaging/ps5/param.template.json"
EBoot="${FREEDINK_EBOOT:-$ROOT/build/rc1-clean/eboot.bin}"
LIBC="$SYOBON/runtime/libc.prx"

DIST="${FREEDINK_DIST_DIR:-$ROOT/dist}"
APP="$DIST/$TITLE_ID"
TMP="$DIST/.${TITLE_ID}.tmp"

set -e

for file in "$TOOL" "$TEMPLATE" "$EBoot" "$LIBC"; do
    [[ -f "$file" ]] || {
        echo "ERROR: Missing required file: $file" >&2
        exit 1
    }
done

echo "========== VERIFY RUNTIME MODULE =========="

(
    cd "$SYOBON/runtime"
    sha256sum --check --strict libc.prx.sha256
)

echo
echo "========== VERIFY SIGNED EXECUTABLE =========="

"$TOOL" self --inspect --file "$EBoot"

echo
echo "========== GENERATE APPLICATION METADATA =========="

mkdir -p "$DIST"
rm -rf "$TMP"
mkdir -p "$TMP/sce_sys" "$TMP/sce_module"

python3 - "$TEMPLATE" "$TMP/sce_sys/param.json" \
    "$TITLE_ID" "$APP_NAME" "$CONTENT_SUFFIX" <<'PY'
import json
import re
import sys

template, output, title_id, app_name, suffix = sys.argv[1:]

assert re.fullmatch(r"PPSA\d{5}", title_id)
assert re.fullmatch(r"[A-Z0-9]{16}", suffix)

with open(template, encoding="utf-8") as f:
    data = json.load(f)

data["titleId"] = title_id
data["conceptId"] = title_id[4:]
data["contentId"] = f"UP9000-{title_id}_00-{suffix}"

data["applicationCategoryType"] = 0
data["contentBadgeType"] = 1
data["gameIntent"] = {
    "permittedIntents": [
        {"intentType": "launchActivity"}
    ]
}

localized = data.setdefault("localizedParameters", {})
language = localized.setdefault("defaultLanguage", "en-US")
localized.setdefault(language, {})["titleName"] = app_name

with open(output, "w", encoding="utf-8") as f:
    json.dump(data, f, indent=2, ensure_ascii=False)
    f.write("\n")

print("Title ID:", data["titleId"])
print("Concept ID:", data["conceptId"])
print("Content ID:", data["contentId"])
print("Title:", app_name)
PY

echo
echo "========== COPY EXECUTABLE =========="

cp "$EBoot" "$TMP/eboot.bin"

echo
echo "========== COPY RUNTIME MODULE =========="

cp "$LIBC" "$TMP/sce_module/libc.prx"

echo
echo "========== COPY APPLICATION ARTWORK =========="

ARTWORK="${FREEDINK_ARTWORK:-$ROOT/packaging/ps5/artwork}"

for file in icon0.png pic0.dds pic1.dds; do
    if [[ ! -s "$ARTWORK/$file" ]]; then
        echo "ERROR: Missing artwork: $ARTWORK/$file" >&2
        exit 1
    fi

    cp "$ARTWORK/$file" "$TMP/sce_sys/$file"
    echo "Copied: $file"
done

echo
echo "========== VERIFY APPLICATION CONTENTS =========="

"$TOOL" self --inspect --file "$TMP/eboot.bin"
"$TOOL" self --inspect --file "$TMP/sce_module/libc.prx"

python3 - "$TMP/sce_sys/param.json" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as f:
    data = json.load(f)

assert data["titleId"] == "PPSA89215"
assert data["conceptId"] == "89215"
assert data["contentId"] == (
    "UP9000-PPSA89215_00-FREEDINKPS500001"
)
assert data["localizedParameters"]["en-US"]["titleName"] == "GNU FreeDink"

print("Metadata validation: PASSED")
PY

chmod -R u+rwX,go+rX "$TMP"
find "$TMP" -type d -exec chmod 0777 {} +

rm -rf "$APP"
mv "$TMP" "$APP"

echo
echo "========== APPLICATION PACKAGE COMPLETE =========="
find "$APP" -maxdepth 3 -type f -printf '%P %s bytes\n' | sort
