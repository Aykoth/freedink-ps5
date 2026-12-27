"""The ready-made PS5 application that Setup delivers. It holds no game files."""
import hashlib
import json
import os
from pathlib import Path
import shutil

TITLE = "PPSA89215"
IMAGE = TITLE + ".ffpkg"
REQUIRED = {"eboot.bin", "sce_module/libc.prx", "sce_sys/param.json",
            "sce_sys/icon0.png", "sce_sys/pic0.dds", "sce_sys/pic1.dds"}

def location():
    override = os.environ.get("FREEDINK_APP")
    return Path(override) if override else Path(__file__).resolve().parent / "app"

def digest(path):
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def load(root=None):
    """Checks every file against SHA256SUMS. Returns {relative path: sha256}."""
    root = Path(root or location())
    sums = root / "SHA256SUMS"
    if not sums.is_file():
        raise ValueError("The PS5 application is missing from Setup; download Setup again")
    expected = {}
    for line in sums.read_text(encoding="utf-8").splitlines():
        value, _, name = line.partition("  ")
        parts = name.split("/")
        if len(value) != 64 or "\\" in name or ":" in name or any(p in ("", ".", "..") for p in parts) or name in expected:
            raise ValueError("Invalid application file list")
        expected[name] = value
    actual = {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file() or p.is_symlink()} - {"SHA256SUMS"}
    if actual != set(expected) or not {TITLE + "/" + n for n in REQUIRED} <= actual:
        raise ValueError("The PS5 application in Setup is incomplete; download Setup again")
    for name, value in expected.items():
        if (root / name).is_symlink() or digest(root / name) != value:
            raise ValueError("The PS5 application in Setup is damaged; download Setup again: " + name)
    if json.loads((root / TITLE / "sce_sys/param.json").read_text(encoding="utf-8"))["titleId"] != TITLE:
        raise ValueError("Incorrect application title ID")
    return expected

def stage(output, format="directory", root=None):
    """Copies the application into output in the layout used on the console."""
    root = Path(root or location())
    files = load(root)
    if format == "ffpkg":
        if IMAGE not in files:
            raise ValueError("This Setup has no FFPKG application")
        chosen = {IMAGE: IMAGE}
    else:
        chosen = {n: "homebrew/" + n for n in files if n.startswith(TITLE + "/")}
    for name, target in chosen.items():
        dest = Path(output) / target
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / name, dest)
        if digest(dest) != files[name]:
            raise IOError("Copy differs: " + target)
    print(f"PS5 application added: {len(chosen)} files", flush=True)
