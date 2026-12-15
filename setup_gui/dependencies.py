"""Verified, user-local dependency download cache."""
import hashlib
import os
from pathlib import Path
import tempfile
import zipfile
import shutil
from urllib.request import urlopen

FREEPATS = ("freepats_20060219-4build1_all.deb",
            "https://archive.ubuntu.com/ubuntu/pool/universe/f/freepats/freepats_20060219-4build1_all.deb",
            "383639cbd404da14e5585d71ecc7dec86c3ffbac74405bef874879eb95321f37",
            64 * 1024 * 1024)

def digest(path):
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def cache_root(cache=None):
    return Path(cache or Path(os.environ.get('XDG_CACHE_HOME', Path.home()/'.cache'))/'freedink-ps5'/'downloads')

def acquire(spec, cache=None):
    cache = cache_root(cache)
    return _acquire(spec, cache)

def _acquire(spec, cache=None):
    name, url, expected, limit = spec
    cache = Path(cache or Path(os.environ.get("XDG_CACHE_HOME", Path.home()/".cache"))/"freedink-ps5"/"downloads")
    cache.mkdir(parents=True, exist_ok=True)
    dest = cache/name
    if dest.is_file() and digest(dest) == expected:
        print("Verified cached dependency:", name, flush=True)
        return dest
    print("Downloading dependency:", name, flush=True)
    tmp = None
    try:
        with tempfile.NamedTemporaryFile(dir=cache, prefix=".download-", delete=False) as out:
            tmp = Path(out.name)
            h = hashlib.sha256()
            count = 0
            with urlopen(url, timeout=30) as response:
                if not response.geturl().startswith("https://"):
                    raise ValueError("Insecure download redirect")
                while chunk := response.read(1024*1024):
                    count += len(chunk)
                    if count > limit:
                        raise ValueError("Dependency exceeds size limit")
                    h.update(chunk)
                    out.write(chunk)
                    print(f"{name}: {count//1024} KiB downloaded", flush=True)
            if h.hexdigest() != expected:
                raise ValueError("Dependency checksum mismatch: "+name)
        os.replace(tmp, dest)
        return dest
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)

PACBREW = ("ps5-payload-dev-v0.41.1.tar.gz",
           "https://github.com/ps5-payload-dev/pacbrew-repo/releases/download/v0.41.1/ps5-payload-dev.tar.gz",
           "e811bc2e4676c5bb7f80a8fe928d2985dce599996a5ca6b54da3e72699287887",
           512 * 1024 * 1024)
LLVM_PACKAGES = (('clang-21_21.1.8-6ubuntu1_amd64.deb', 'https://archive.ubuntu.com/ubuntu/pool/universe/l/llvm-toolchain-21/clang-21_21.1.8-6ubuntu1_amd64.deb', '792701d9c82e5f237879cc0bda552d8a127ea24b0c7d520e815aff14bd314b03', 127928), ('lld-21_21.1.8-6ubuntu1_amd64.deb', 'https://archive.ubuntu.com/ubuntu/pool/universe/l/llvm-toolchain-21/lld-21_21.1.8-6ubuntu1_amd64.deb', 'eb4f4208329364938c91d958fcdc3226db032c88ae3529adce13c4f3983c0603', 1518618), ('llvm-21_21.1.8-6ubuntu1_amd64.deb', 'https://archive.ubuntu.com/ubuntu/pool/universe/l/llvm-toolchain-21/llvm-21_21.1.8-6ubuntu1_amd64.deb', '9227b4149f0f553a58befd85bc905f1c91719dbae1c1971fade102f53692a40b', 20012922), ('libllvm21_21.1.8-6ubuntu1_amd64.deb', 'https://archive.ubuntu.com/ubuntu/pool/main/l/llvm-toolchain-21/libllvm21_21.1.8-6ubuntu1_amd64.deb', '9e758998dcb4aa27abbe64f2dee7bc490d9eb0721afa334a82a2b1bf6c7648f9', 30710558), ('libclang-cpp21_21.1.8-6ubuntu1_amd64.deb', 'https://archive.ubuntu.com/ubuntu/pool/main/l/llvm-toolchain-21/libclang-cpp21_21.1.8-6ubuntu1_amd64.deb', '53687c45a0a4d9eac7dc1f70b2c098a9b4994f2c12d66518b26fc7f7a09bba49', 13724698), ('libclang-common-21-dev_21.1.8-6ubuntu1_amd64.deb', 'https://archive.ubuntu.com/ubuntu/pool/universe/l/llvm-toolchain-21/libclang-common-21-dev_21.1.8-6ubuntu1_amd64.deb', 'c7188f593d77017a4ebb6fea76bb4b5180a3e5a1e7b9f0e3dbd5f5abf7e7183e', 769884))
SYOBON = ("syobon-9469362.tar.gz", "https://codeload.github.com/kvaps/syobon-action-ps5/tar.gz/946936228f626412be6e962f563b10544cffe2be", "5c3fa2c2b36a32e960c998f0e4f41f36c379dcea8a9937cecbc842d3e26d2af5", 16*1024*1024)
SPECS = (FREEPATS, PACBREW, SYOBON) + LLVM_PACKAGES

def export_cache(output, cache=None):
    output = Path(output)
    if output.exists():
        raise FileExistsError(output)
    paths = [(spec, cache_root(cache)/spec[0]) for spec in SPECS]
    for spec, path in paths:
        if not path.is_file() or digest(path) != spec[2]:
            raise ValueError("Missing or invalid cached dependency: "+spec[0])
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as f:
        tmp = Path(f.name)
    try:
        with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_STORED) as z:
            for spec, path in paths:
                z.write(path, spec[0])
        with zipfile.ZipFile(tmp) as z:
            if z.testzip() is not None:
                raise ValueError("Archive verification failed")
        os.link(tmp, output)
    finally:
        tmp.unlink(missing_ok=True)

def import_cache(source, cache=None):
    cache = cache_root(cache)
    cache.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=cache) as tmp, zipfile.ZipFile(source) as z:
        if sorted(z.namelist()) != sorted(s[0] for s in SPECS):
            raise ValueError("Unexpected or missing archive entries")
        for name, url, expected, limit in SPECS:
            info = z.getinfo(name)
            if info.file_size > limit:
                raise ValueError("Oversized dependency")
            path = Path(tmp)/name
            with z.open(info) as src, path.open("wb") as dst:
                shutil.copyfileobj(src, dst, 1024*1024)
            if digest(path) != expected:
                raise ValueError("Invalid dependency: "+name)
        for name, *_ in SPECS:
            os.replace(Path(tmp)/name, cache/name)

if __name__ == "__main__":
    import argparse
    p = argparse.ArgumentParser()
    p.add_argument("dependency", choices=["freepats", "pacbrew"])
    p.add_argument("--cache")
    a = p.parse_args()
    print(acquire({"freepats": FREEPATS, "pacbrew": PACBREW}[a.dependency], a.cache))
