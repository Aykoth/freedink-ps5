"""Local setup workflow; console deployment is a separate operation."""
import argparse
import os
import uuid
from pathlib import Path
import tempfile
from assets import package
from artwork import convert
from backend import build
from resources import prepare
from ffpkg import build_ffpkg
from storage import DEFAULT, STORAGES, validate
from provision import provision_sdk, provision_llvm, provision_native

def run(assets, icon, background, output, uncompressed=False, allow_missing_audio=False, jobs=4, heart_trace=False,
        hd_interface=False, storage=DEFAULT, format="directory", ufs2_tool=None):
    validate(storage)
    if format not in ("directory", "ffpkg"):
        raise ValueError("Unsupported application format")
    if format == "ffpkg":
        ufs2_tool = ufs2_tool or os.environ.get("FREEDINK_UFS2_TOOL") or Path(__file__).resolve().parent / "vendor/ufs2tool/UFS2Tool.dll"
        if not ufs2_tool or not Path(ufs2_tool).is_file():
            raise ValueError("Bundled UFS2Tool.dll missing; reinstall Setup or specify --ufs2-tool")
    output = Path(output).expanduser().resolve()
    source = Path(assets).expanduser().resolve()
    if output == source or source in output.parents or output in source.parents:
        raise ValueError("Choose an output directory separate from the game assets")
    def owned():
        return output.is_dir() and not output.is_symlink() and (
            (output / ".verification/eboot.elf").is_file()
            and (output / ".verification/libc.elf").is_file()
            and (output / "homebrew/PPSA89215/eboot.bin").is_file()
            and {p.name for p in output.iterdir()} in ({"homebrew", "freedink", ".verification"}, {"homebrew", "freedink", ".verification", "PPSA89215.ffpkg"})
        )
    if output.exists() and not owned():
        raise FileExistsError("Output is not a recognized FreeDink build: " + str(output))
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".freedink-setup-", dir=output.parent) as tmp:
        work = Path(tmp)
        result = work / "result"
        print("Preparing game assets", flush=True)
        package(assets, result / "freedink", not uncompressed, allow_missing_audio, hd_interface)
        prepare(result / "freedink", storage=storage)
        print("Converting artwork", flush=True)
        convert(icon, background, work / "artwork")
        env = provision_llvm()
        build(provision_sdk(), provision_native(env, jobs),
              work / "artwork", result / "homebrew", jobs, build_env=env,
              verification=result / ".verification", heart_trace=heart_trace, hd_interface=hd_interface, storage=storage)
        if format == "ffpkg":
            build_ffpkg(result / "homebrew/PPSA89215", result / "PPSA89215.ffpkg", ufs2_tool)
        # Normalize generated directories regardless of the host umask.
        for directory in [result, *result.rglob("*")]:
            if directory.is_dir() and not directory.is_symlink():
                directory.chmod(0o777)
        if output.exists():
            if not owned():
                raise FileExistsError(output)
            backup = output.with_name(output.name + ".previous-" + uuid.uuid4().hex)
            output.rename(backup)
            try:
                result.rename(output)
            except BaseException:
                backup.rename(output)
                raise
            print("Previous local build retained: " + str(backup), flush=True)
        else:
            result.rename(output)
    print("Local build completed: " + str(output), flush=True)

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    for name in ("assets", "icon", "background", "output"):
        p.add_argument("--"+name, required=True)
    p.add_argument("--uncompressed", action="store_true")
    p.add_argument("--allow-missing-audio", action="store_true")
    p.add_argument("--hd-interface", action="store_true",
                   help="Stage selected interface resources from a full HD installation")
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--format", choices=("directory", "ffpkg"), default="directory")
    p.add_argument("--ufs2-tool")
    p.add_argument("--storage", choices=STORAGES, default=DEFAULT)
    p.add_argument("--heart-trace", action="store_true", help="Build with bounded PS5 heart rendering diagnostics (local output only)")
    run(**vars(p.parse_args()))
