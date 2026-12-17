"""Windows RC3 online installer. Only the user-local WSL 2 builder receives packages."""
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import uuid
from urllib.request import urlopen

DISTRO = "FreeDink-PS5-RC3-Online"
MARKER = "/etc/freedink-builder-image"
PENDING = "freedink-ps5-rc3-online-installing-v1"
LEGACY_READY = "freedink-ps5-rc3-online-v1"
READY = "freedink-ps5-rc3-online-v2"
FILE = "ubuntu-base-26.04.1-base-amd64.tar.gz"
URL = "https://cdimage.ubuntu.com/ubuntu-base/releases/26.04/release/" + FILE
# Ubuntu CD Image Automatic Signing Key (2012), verified against SHA256SUMS.gpg.
SHA = "a496a960472ce474a59590b8987d3a1135d3cbef1991f3b1abe8cacfea8bf85a"
SIZE = 34931253
PACKAGES = (
    "ca-certificates python3 python3-pil cmake make ninja-build pkg-config git wget "
    "unzip xz-utils gcc g++ libstdc++6 libffi8 libedit2 zlib1g libzstd1 libxml2-16 libicu78 "
    "libtinfo6 libbsd0 libmd0"
).split()
HIDDEN = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def report(text):
    print(text, flush=True)


def verify(image):
    if image.is_symlink() or not image.is_file() or image.stat().st_size != SIZE:
        raise ValueError("Unexpected Ubuntu Base file or size. Import refused.")
    with image.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != SHA:
            raise ValueError("Ubuntu Base SHA-256 mismatch. Import refused.")


def acquire(folder):
    folder.mkdir(parents=True, exist_ok=True)
    image = folder / FILE
    if image.exists() or image.is_symlink():
        try:
            verify(image)
        except ValueError as exc:
            raise ValueError(f"{exc} Remove the damaged file at {image} and retry.") from exc
        report("Verified cached Ubuntu Base (SHA-256).")
        return image
    report("Downloading Ubuntu Base 26.04.1 from Canonical (35 MB)...")
    temp = None
    try:
        with urlopen(URL, timeout=60) as reply:
            if reply.status != 200 or not reply.geturl().startswith("https://"):
                raise ValueError("Invalid Ubuntu Base response.")
            with tempfile.NamedTemporaryFile(dir=folder, suffix=".part", delete=False) as out:
                temp = Path(out.name)
                total = 0
                while chunk := reply.read(1024 * 1024):
                    total += len(chunk)
                    if total > SIZE:
                        raise ValueError("Oversized Ubuntu Base download. Import refused.")
                    out.write(chunk)
                    report(f"Ubuntu Base {total * 100 // SIZE}%")
        verify(temp)
        temp.replace(image)
        report("Ubuntu Base SHA-256 verified.")
        return image
    finally:
        if temp is not None:
            temp.unlink(missing_ok=True)


def decode(raw):
    return raw.decode("utf-16-le" if b"\x00" in raw else "utf-8",
                      errors="replace").lstrip("\ufeff").strip()


def checked(*args):
    p = subprocess.run(["wsl.exe", *map(str, args)], capture_output=True, creationflags=HIDDEN)
    if p.returncode:
        raise RuntimeError(decode(p.stderr) or decode(p.stdout) or "WSL command failed.")
    return decode(p.stdout)


def stream(*args):
    command = ["wsl.exe", *map(str, args)]
    with subprocess.Popen(command, creationflags=HIDDEN, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL) as child:
        for raw in child.stdout:
            report(raw.decode("utf-8", errors="replace").replace("\x00", "").rstrip())
        if child.wait():
            raise RuntimeError(f"WSL command failed with exit code {child.returncode}.")


def prefix():
    return ["-d", DISTRO, "-u", "root", "--cd", "/", "--exec"]


def set_marker(value):
    checked(*prefix(), "sh", "-ec", 'echo "$1" > "$2.tmp" && mv "$2.tmp" "$2"',
            "sh", value, MARKER)


def ensure_builder(home):
    try:
        names = checked("--list", "--quiet").splitlines()
    except (OSError, RuntimeError) as exc:
        raise RuntimeError(f"Check that WSL 2 is installed and enabled. {exc}") from exc
    if DISTRO.casefold() not in {n.strip().casefold() for n in names}:
        folder = home / "freedink-rc3-online"
        dest = folder / "builder"
        if dest.is_symlink() or (dest.exists() and (not dest.is_dir() or any(dest.iterdir()))):
            raise RuntimeError(f"Existing builder directory will not be overwritten: {dest}")
        source = acquire(folder)
        dest.mkdir(parents=True, exist_ok=True)
        report("Importing verified Ubuntu Base into a separate WSL 2 builder...")
        stream("--import", DISTRO, dest, source, "--version", "2")
        set_marker(PENDING)
    try:
        state = checked(*prefix(), "cat", MARKER)
    except RuntimeError as exc:
        raise RuntimeError(f"Cannot identify {DISTRO}. Existing distribution left intact.") from exc
    if state == READY:
        report("Reusing the FreeDink RC3 online builder.")
        return
    if state not in (PENDING, LEGACY_READY):
        raise RuntimeError(f"Unrecognized {DISTRO} marker. Existing distribution left intact.")
    report("Installing build tools in the dedicated WSL builder. Retry Build if interrupted.")
    apt = [*prefix(), "env", "DEBIAN_FRONTEND=noninteractive", "apt-get",
           "-o", "Acquire::Retries=3", "-o", "Acquire::Languages=none",
           "-o", "Acquire::http::Timeout=40"]
    stream(*apt, "--error-on=any", "update")
    stream(*apt, "install", "-y", "--no-install-recommends", *PACKAGES)
    checked(*prefix(), "python3", "-c", "from PIL import Image, ImageOps")
    checked(*prefix(), "sh", "-ec",
            'for cmd in gcc g++ cmake make pkg-config git wget unzip ninja; do command -v "$cmd"; done')
    set_marker(READY)
    report("FreeDink RC3 online builder ready.")


def linux_path(path):
    local = Path(path).resolve()
    if not local.drive or local.drive.startswith("\\"):
        raise ValueError("Select a local Windows drive path.")
    return checked(*prefix(), "wslpath", "-a", local)


def build(args, bundle, home):
    ensure_builder(home)
    mapped = list(args)
    for flag in ("--assets", "--icon", "--background", "--output"):
        index = mapped.index(flag) + 1
        mapped[index] = linux_path(mapped[index])
    archive = linux_path(bundle / "rc3-source.tar.gz")
    work = "/opt/freedink-build-" + uuid.uuid4().hex
    checked(*prefix(), "mkdir", work)
    try:
        stream(*prefix(), "tar", "-xzf", archive, "-C", work)
        stream(*prefix(), "python3", "-u", work + "/setup_gui/workflow.py", *mapped)
    finally:
        subprocess.run(["wsl.exe", *prefix(), "rm", "-rf", "--", work],
                       creationflags=HIDDEN, check=False)
