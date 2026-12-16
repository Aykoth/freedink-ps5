"""Windows prototype: isolated WSL build and native FTP workers."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import uuid
from functools import partial
run = partial(subprocess.run, creationflags=subprocess.CREATE_NO_WINDOW)
def stream(command):
    with subprocess.Popen(command, creationflags=subprocess.CREATE_NO_WINDOW,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          stdin=subprocess.DEVNULL) as child:
        for raw in iter(child.stdout.readline, b""):
            print(raw.decode("utf-8", errors="replace").replace("\x00", "").rstrip(), flush=True)
        if child.wait():
            raise subprocess.CalledProcessError(child.returncode, command)

DISTRO = "FreeDink-PS5-RC2-Builder"
MARKER = "freedink-ps5-rc2-v1"

def checked(*args):
    p = run(["wsl.exe", *map(str,args)], capture_output=True, check=True)
    raw = p.stdout
    return raw.decode("utf-16-le" if b"\0" in raw else "utf-8", errors="replace").strip().lstrip("\ufeff")

def linux_path(path):
    p = Path(path).resolve()
    if not p.drive or p.drive.startswith("\\"):
        raise ValueError("Select a local Windows drive path")
    return checked("-d", DISTRO, "-u", "root", "--exec", "wslpath", "-a", str(p))

def build(args, bundle, home):
    names = checked("--list", "--quiet").splitlines()
    if DISTRO.casefold() not in [n.strip().casefold() for n in names]:
        image = bundle / "freedink-rc2-rootfs.tar.gz"
        expected = (bundle / "rootfs.sha256").read_text().strip()
        with image.open("rb") as f:
            if hashlib.file_digest(f,"sha256").hexdigest() != expected:
                raise RuntimeError("Bundled rootfs checksum mismatch")
        dest = home / "wsl-builder"
        if dest.exists() and any(dest.iterdir()):
            raise RuntimeError("WSL destination not empty; refusing overwrite")
        dest.mkdir(parents=True, exist_ok=True)
        print("Importing private WSL2 environment", flush=True)
        stream(["wsl.exe","--import",DISTRO,str(dest),str(image),"--version","2"])
    if checked("-d",DISTRO,"-u","root","--exec","cat","/etc/freedink-builder-image") != MARKER:
        raise RuntimeError("Existing WSL distribution is not our builder")
    source = "/opt/freedink-build-" + uuid.uuid4().hex
    prefix = ["wsl.exe","-d",DISTRO,"-u","root","--exec"]
    run(prefix+["mkdir","-p",source],check=True)
    stream(prefix+["tar","-xzf",linux_path(bundle/"rc2-e4cb88b.tar.gz"),"-C",source])
    mapped = list(args)
    for flag in ("--assets","--icon","--background","--output"):
        i = mapped.index(flag)+1
        mapped[i] = linux_path(mapped[i])
    try:
        stream(prefix+["python3","-u",source+"/setup_gui/workflow.py",*mapped])
    finally:
        run(prefix+["rm","-rf",source],check=False)

def main():
    bundle = Path(getattr(sys,"_MEIPASS",Path(__file__).parent))
    home = Path(sys.executable).parent if getattr(sys,"frozen",False) else Path(__file__).resolve().parents[2]
    build(sys.argv[2:],bundle,home)

if __name__ == "__main__":
    main()
