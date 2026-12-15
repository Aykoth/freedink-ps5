"""Local setup workflow; console deployment is a separate operation."""
import argparse
import os
from pathlib import Path
import tempfile
from assets import package
from artwork import convert
from backend import build
from resources import prepare
from provision import provision_sdk, provision_llvm, provision_native

def run(assets, icon, background, output, uncompressed=False, allow_missing_audio=False, jobs=4):
    output = Path(output).expanduser().resolve()
    source = Path(assets).expanduser().resolve()
    if output == source or source in output.parents or output in source.parents:
        raise ValueError("Choose an output directory separate from the game assets")
    if output.exists():
        raise FileExistsError("Choose a new output directory: " + str(output))
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".freedink-setup-", dir=output.parent) as tmp:
        work = Path(tmp)
        result = work / "result"
        print("Preparing game assets", flush=True)
        package(assets, result / "freedink", not uncompressed, allow_missing_audio)
        prepare(result / "freedink")
        print("Converting artwork", flush=True)
        convert(icon, background, work / "artwork")
        env = provision_llvm()
        build(provision_sdk(), provision_native(env, jobs),
              work / "artwork", result / "homebrew", jobs, build_env=env, verification=result / ".verification")
        if output.exists():
            raise FileExistsError(output)
        result.rename(output)
    print("Local build completed: " + str(output), flush=True)

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    for name in ("assets", "icon", "background", "output"):
        p.add_argument("--"+name, required=True)
    p.add_argument("--uncompressed", action="store_true")
    p.add_argument("--allow-missing-audio", action="store_true")
    p.add_argument("--jobs", type=int, default=4)
    run(**vars(p.parse_args()))
