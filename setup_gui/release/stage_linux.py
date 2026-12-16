"""Stage Linux Setup from the exact wheels, omitting unused Qt modules and pip state."""
from pathlib import Path
import hashlib
import re
import sys
import zipfile

WHEELS = {
    "pillow-12.1.1": "a37691702ed687799de29a518d63d4682d9016932db66d4e90c345831b02fb4e",
    "pyqt6-6.10.2": "78e1b3d5763e4cbc84485aef600e0aba5e1932fd263b716f92cd1a40dfa5e924",
    "pyqt6_qt6-6.10.2": "19c10b5f0806e9f9bac2c9759bd5d7d19a78967f330fd60a2db409177fa76e49",
    "pyqt6_sip-13.13.1": "c3bbc6d119c581d3f90a5c3cfc97025e6ae2ccc5bfc87a2fa68fe3d72ec2e631",
}
QT = re.compile(
    r"PyQt6/(?:__init__\.py|Qt(?:Core|Gui|Widgets)\.abi3\.so|sip\.cpython-314-x86_64-linux-gnu\.so"
    r"|Qt6/lib/lib(?:Qt6(?:Core|Gui|Widgets|DBus|Network|WaylandClient|WlShellIntegration|XcbQpa|OpenGL|Svg)\.so\.6|icu(?:data|i18n|uc)\.so\.73)"
    r"|Qt6/plugins/(?:platforms/libq(?:xcb|wayland|minimal|offscreen)|imageformats/libq(?:jpeg|webp|gif|ico|svg)"
    r"|(?:iconengines|platforminputcontexts|platformthemes|xcbglintegrations|wayland-[a-z-]+)/[a-z0-9-]+)\.so"
    r"|Qt6/translations/qtbase_[A-Za-z_]+\.qm)"
)


def stage(wheels, dst):
    dst.mkdir()
    for package, sha in WHEELS.items():
        matches = list(wheels.glob(package + "-*.whl"))
        if len(matches) != 1:
            raise ValueError("Expected one matching wheel for " + package)
        path = matches[0]
        with path.open("rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != sha:
                raise ValueError("Unexpected wheel hash for " + package)
        with zipfile.ZipFile(path) as z:
            for name in z.namelist():
                if name.endswith("/"):
                    continue
                if (QT.fullmatch(name) or name.startswith(("PIL/", "pillow.libs/"))
                        or re.fullmatch(r"[^/]+\.dist-info/(?:licenses/)?(?:LICENSE|METADATA|WHEEL)", name)):
                    z.extract(name, dst)
    for file in ("PyQt6/QtCore.abi3.so", "PyQt6/Qt6/lib/libQt6Core.so.6",
                 "PyQt6/Qt6/plugins/platforms/libqxcb.so", "PIL/Image.py"):
        if not (dst / file).is_file():
            raise ValueError("Missing " + file)


if __name__ == "__main__":
    stage(Path(sys.argv[1]), Path(sys.argv[2]))
