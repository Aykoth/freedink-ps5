"""Provision the pinned target SDK from upstream archives."""
import os
from pathlib import Path
import subprocess
import tempfile
import fcntl
from dependencies import acquire, PACBREW

def provision_sdk():
    root = Path(os.environ.get("XDG_DATA_HOME", Path.home()/".local/share"))/"freedink-ps5"/"toolchains"
    root.mkdir(parents=True, exist_ok=True)
    dest = root/"pacbrew-v0.41.1"
    marker = PACBREW[2]+"\n"
    with (root/".sdk.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if dest.exists():
            if (dest/".complete").is_file() and (dest/".complete").read_text()==marker and (dest/"target/user/homebrew/lib/libSDL2.a").is_file():
                print("Using provisioned SDK:", dest, flush=True)
                return dest
            raise RuntimeError("Incomplete SDK directory; move it aside before retrying: "+str(dest))
        ports = acquire(PACBREW)
        with tempfile.TemporaryDirectory(dir=root) as tmp:
            print("Extracting verified SDK and target libraries", flush=True)
            subprocess.run(["tar","-xzf",str(ports),"-C",tmp,"--no-same-owner"],check=True)
            stage = Path(tmp)/"opt/ps5-payload-sdk"
            for name in ("toolchain/prospero.cmake","bin/prospero-clang++","target/user/homebrew/lib/libSDL2.a","target/user/homebrew/lib/libminizip.a"):
                if not (stage/name).is_file():
                    raise RuntimeError("Missing SDK component: "+name)
            (stage/".complete").write_text(marker)
            stage.rename(dest)
    return dest

def provision_llvm():
    from dependencies import LLVM_PACKAGES
    root = Path(os.environ.get("XDG_DATA_HOME", Path.home()/".local/share"))/"freedink-ps5"/"toolchains"
    root.mkdir(parents=True, exist_ok=True)
    dest = root/"llvm-21.1.8-6ubuntu1-amd64"
    marker = "\n".join(spec[2] for spec in LLVM_PACKAGES)+"\n"
    with (root/".llvm.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if not dest.exists():
            with tempfile.TemporaryDirectory(dir=root) as tmp:
                stage = Path(tmp)/"root"
                stage.mkdir()
                for spec in LLVM_PACKAGES:
                    subprocess.run(["dpkg-deb","-x",str(acquire(spec)),str(stage)],check=True)
                (stage/".complete").write_text(marker)
                stage.rename(dest)
        if (dest/".complete").read_text() != marker:
            raise RuntimeError("Invalid LLVM installation marker")
        env = os.environ.copy()
        env["LLVM_CONFIG"] = str(dest/"usr/lib/llvm-21/bin/llvm-config")
        env["LD_LIBRARY_PATH"] = ":".join(str(dest/p) for p in ("usr/lib/x86_64-linux-gnu","usr/lib/llvm-21/lib"))
        version = subprocess.check_output([env["LLVM_CONFIG"],"--version"],env=env,text=True).strip()
        if version != "21.1.8":
            raise RuntimeError("Unexpected LLVM version: "+version)
        print("Using pinned LLVM:", version, flush=True)
        return env

def provision_native(env, jobs=4):
    import hashlib
    from dependencies import SYOBON
    patch = Path(__file__).resolve().parents[1]/"platform/ps5/patches/syobon-weak-imports.patch"
    marker = SYOBON[2]+"\n"+hashlib.sha256(patch.read_bytes()).hexdigest()+"\n"
    root = Path(os.environ.get("XDG_DATA_HOME", Path.home()/".local/share"))/"freedink-ps5"/"toolchains"
    root.mkdir(parents=True, exist_ok=True)
    dest = root/("native-9469362-"+marker.splitlines()[1][:12])
    with (root/".native.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if not dest.exists():
            with tempfile.TemporaryDirectory(dir=root) as tmp:
                stage = Path(tmp)/"source"
                stage.mkdir()
                subprocess.run(["tar","-xzf",str(acquire(SYOBON)),"-C",str(stage),"--strip-components=1","--no-same-owner"],check=True)
                subprocess.run(["git","apply",str(patch)],cwd=stage,check=True)
                hostenv = dict(env, USE_CCACHE="0", BUILD_JOBS=str(jobs), CXX=str(Path(env["LLVM_CONFIG"]).with_name("clang++")))
                hostenv["PATH"] = str(Path(env["LLVM_CONFIG"]).parent)+":"+hostenv["PATH"]
                subprocess.run(["bash","tools/rebuild-libc.sh"],cwd=stage,env=hostenv,check=True)
                (stage/".complete").write_text(marker)
                stage.rename(dest)
        if (dest/".complete").read_text()!=marker:
            raise RuntimeError("Invalid native tool installation")
        if hashlib.sha256((dest/"runtime/libc.prx").read_bytes()).hexdigest()!="e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036":
            raise RuntimeError("Native runtime checksum mismatch")
        if not os.access(dest/"build/host/ps5-native-tool",os.X_OK):
            raise RuntimeError("Missing native converter")
        return dest
