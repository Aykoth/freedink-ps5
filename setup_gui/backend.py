"""Shared Linux build worker. No network downloads or console writes."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from storage import DEFAULT, STORAGES, validate, verify_build

ROOT = Path(__file__).resolve().parents[1]

def preflight(sdk, reference, artwork):
    for tool in ("bash", "cmake", "make", "pkg-config", "sha256sum"):
        if not shutil.which(tool):
            raise RuntimeError(f"Missing host tool: {tool}")
    for path in (sdk / "toolchain/prospero.cmake",
                 reference / "build/host/ps5-native-tool",
                 reference / "runtime/libc.prx",
                 reference / "runtime/libc.prx.sha256",
                 *(artwork / n for n in ("icon0.png", "pic0.dds", "pic1.dds"))):
        if not path.is_file() or not path.stat().st_size:
            raise RuntimeError(f"Missing required file: {path}")

def build(sdk, reference, artwork, output, jobs, build_env=None, verification=None, heart_trace=False, hd_interface=False, storage=DEFAULT):
    validate(storage)
    sdk, reference, artwork, output = (Path(p).expanduser().resolve() for p in (sdk, reference, artwork, output))
    preflight(sdk, reference, artwork)
    if not 1 <= jobs <= 64:
        raise ValueError("Jobs must be between 1 and 64")
    output.mkdir(parents=True, exist_ok=True)
    destination = output / "PPSA89215"
    if destination.exists() or destination.is_symlink():
        raise RuntimeError(f"Output already exists: {destination}; choose a new directory")
    with tempfile.TemporaryDirectory(prefix=".freedink-", dir=output) as tmp:
        work = Path(tmp)
        env = dict(build_env if build_env is not None else os.environ, PS5_PAYLOAD_SDK=str(sdk), SYOBON_ROOT=str(reference),
                   FREEDINK_BUILD_DIR=str(work / "build"), JOBS=str(jobs),
                   FREEDINK_ARTWORK=str(artwork), FREEDINK_EBOOT=str(work / "build/eboot.bin"),
                   FREEDINK_DIST_DIR=str(work / "dist"),
                   FREEDINK_HEART_TRACE="ON" if heart_trace else "OFF",
                   FREEDINK_STORAGE=storage,
                   FREEDINK_HD_INTERFACE="ON" if hd_interface else "OFF",
                   FREEDINK_DMOD_SELECTOR="ON" if hd_interface else "OFF",
                   FREEDINK_DMOD_ONLINE="ON" if hd_interface else "OFF")
        print("STAGE 1/3: Compile, convert and sign", flush=True)
        subprocess.run(["bash", str(ROOT / "packaging/ps5/build-native.sh")], env=env, check=True)
        print("STAGE 2/3: Validate and package", flush=True)
        subprocess.run(["bash", str(ROOT / "packaging/ps5/package.sh")], env=env, check=True)
        print("STAGE 3/3: Publish local output", flush=True)
        if destination.exists() or destination.is_symlink():
            raise RuntimeError("Output appeared during build; refusing replacement")
        if verification is not None:
            verification = Path(verification)
            verification.mkdir(parents=True, exist_ok=False)
            shutil.copyfile(work / "build/converted.elf", verification / "eboot.elf")
            shutil.copyfile(work / "build/storage.txt", verification / "storage.txt")
            verify_build(verification.parent, storage)
            shutil.copyfile(reference / "build/runtime-shim/libc-a.raw.elf", verification / "libc.elf")
        (work / "dist/PPSA89215").rename(destination)
    print(f"SUCCESS: {destination}", flush=True)

def main():
    p = argparse.ArgumentParser()
    for name in ("sdk", "reference", "artwork", "output"):
        p.add_argument("--"+name, required=True)
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--storage", choices=STORAGES, default=DEFAULT)
    p.add_argument("--heart-trace", action="store_true", help="Build with bounded PS5 heart rendering diagnostics")
    args = p.parse_args()
    build(**vars(args))

if __name__ == "__main__":
    main()
