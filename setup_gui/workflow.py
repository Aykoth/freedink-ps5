"""Prepares the player's game files and adds the ready-made PS5 application. Sending them to a console is a separate step."""
import argparse
from pathlib import Path
import tempfile
import uuid
import app_bundle
from asset_identity import NAME
from assets import package
from resources import prepare

LAYOUT = {"homebrew", "freedink", ".verification", app_bundle.IMAGE}  # .verification: made by 0.8.0

def owned(output):
    return (output.is_dir() and not output.is_symlink() and (output / "freedink" / NAME).is_file()
            and {p.name for p in output.iterdir()} <= LAYOUT)

def run(assets, output, uncompressed=False, allow_missing_audio=False, hd_interface=False, format="directory"):
    """format: directory, ffpkg, or files (game files only, for an application installed from a store)."""
    if format not in ("directory", "ffpkg", "files"):
        raise ValueError("Unsupported application format")
    output = Path(output).expanduser().resolve()
    source = Path(assets).expanduser().resolve()
    if output == source or source in output.parents or output in source.parents:
        raise ValueError("Choose an output directory separate from the game assets")
    if output.exists() and not owned(output):
        raise FileExistsError("Output is not a folder made by FreeDink Setup: " + str(output))
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".freedink-setup-", dir=output.parent) as tmp:
        result = Path(tmp) / "result"
        print("STEP 1/3: Preparing your game files", flush=True)
        package(assets, result / "freedink", not uncompressed, allow_missing_audio, hd_interface)
        print("STEP 2/3: Adding fonts and music resources", flush=True)
        prepare(result / "freedink")
        print("STEP 3/3: Adding the PS5 application", flush=True)
        if format == "files":
            print("Skipped: game files only", flush=True)
        else:
            app_bundle.stage(result, format)
        # Normalize generated directories regardless of the host umask.
        for directory in [result, *result.rglob("*")]:
            if directory.is_dir() and not directory.is_symlink():
                directory.chmod(0o777)
        if output.exists():
            if not owned(output):
                raise FileExistsError(output)
            backup = output.with_name(output.name + ".previous-" + uuid.uuid4().hex)
            output.rename(backup)
            try:
                result.rename(output)
            except BaseException:
                backup.rename(output)
                raise
            print("Previous output kept: " + str(backup), flush=True)
        else:
            result.rename(output)
    print("Ready: " + str(output), flush=True)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--assets", required=True, help="Dink Smallwood HD folder, or its dink folder")
    p.add_argument("--output", required=True)
    p.add_argument("--uncompressed", action="store_true")
    p.add_argument("--allow-missing-audio", action="store_true")
    p.add_argument("--hd-interface", action="store_true", help="Include the HD menu files")
    p.add_argument("--format", choices=("directory", "ffpkg", "files"), default="directory")
    run(**vars(p.parse_args()))
