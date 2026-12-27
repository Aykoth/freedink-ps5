"""Validate and package user-supplied campaign files without modifying them."""
import argparse
import os
from pathlib import Path
import shutil
import tempfile
import zipfile

import hd_resources

MAX_FILE = 512 * 1024**2
MAX_TOTAL = 4 * 1024**3
MAX_ENTRIES = 20000

def protected(path):
    """Exclude user state, not the game's graphics/inter/save artwork.

    The input is relative to the campaign root (or the relevant payload
    root for non-campaign resources). Check every path component.
    """
    parts = path.casefold().split("/")
    for i, n in enumerate(parts):
        if n == "save" and parts[:i+1] == ["graphics", "inter", "save"]:
            continue
        if (n in {"save", "saves", "dmods", "dmod-saves", "debug.txt", "continue_state.dat"}
                or n.endswith(".asset-pack.tmp")
                or (n.startswith("save") and n.endswith(".dat"))):
            return True
    return False

def inspect(root):
    root = Path(root).expanduser().resolve(strict=True)
    if not root.is_dir():
        raise ValueError("Select the game assets directory")
    files = []
    seen = set()
    total = 0
    for folder, dirs, names in os.walk(root, followlinks=False):
        dirs[:] = sorted(d for d in dirs
                         if not protected((Path(folder) / d).relative_to(root).as_posix()))
        for d in dirs:
            if (Path(folder) / d).is_symlink() or (Path(folder) / d).is_junction():
                raise ValueError("This folder only links to the game files. Choose the folder where Dink Smallwood HD itself is installed.")
        for name in sorted(names):
            p = Path(folder) / name
            rel = p.relative_to(root).as_posix()
            if protected(rel):
                continue
            if p.is_symlink():
                raise ValueError("This folder only links to the game files. Choose the folder where Dink Smallwood HD itself is installed.")
            if (len(rel.encode("utf-8")) > 512 or any(c in rel for c in "\\:")
                    or any(ord(c) < 32 for c in rel) or p.is_symlink()
                    or not p.is_file()):
                raise ValueError(f"Unsupported asset path: {rel}")
            key = rel.casefold()
            if key in seen:
                raise ValueError(f"Case-insensitive filename collision: {rel}")
            seen.add(key)
            size = p.stat().st_size
            total += size
            files.append((p, rel))
            if size > MAX_FILE or total > MAX_TOTAL or len(files) > MAX_ENTRIES:
                raise ValueError("Game assets exceed PS5 extractor limits")
    missing = [n for n in ("dink.dat", "dink.ini", "hard.dat", "map.dat")
               if n not in seen]
    missing += [d + "/" for d in ("graphics", "tiles", "story")
                if not any(n.startswith(d + "/") for n in seen)]
    if missing:
        raise ValueError("Missing essential game assets: " + ", ".join(missing))
    warnings = []
    if not any(n.startswith("sound/") and n.endswith((".wav", ".ogg")) for n in seen):
        warnings.append("Missing sound effects (WAV/OGG)")
    if not any(n.startswith("sound/") and n.endswith((".mid", ".midi", ".ogg")) for n in seen):
        warnings.append("Missing music assets (MIDI/OGG)")
    return files, total, warnings

def package(root, output, compress=True, allow_missing_audio=False, hd_interface=False):
    campaign = hd_resources.campaign_path(root)
    files, total, warnings = inspect(campaign)
    if warnings and not allow_missing_audio:
        raise ValueError("; ".join(warnings) + ". Explicit confirmation required.")
    output = Path(output).expanduser().resolve()
    source = Path(root).expanduser().resolve()
    if output == source or source in output.parents or output in source.parents:
        raise ValueError("Output and source must be separate directories")
    output.mkdir(parents=True, exist_ok=True)
    dest = output / ("freedink-assets.zip" if compress else "dink")
    if dest.exists() or dest.is_symlink():
        raise FileExistsError(dest)
    extra = output / "hd"
    if hd_interface and (extra.exists() or extra.is_symlink()):
        raise FileExistsError(extra)
    from asset_identity import NAME, encode, from_zip, from_directory
    manifest = output / NAME
    if manifest.exists() or manifest.is_symlink():
        raise FileExistsError(manifest)
    with tempfile.TemporaryDirectory(prefix=".assets-", dir=output) as tmp:
        staged = Path(tmp) / dest.name
        if compress:
            # Flatpak installations date every file 1970, before ZIP begins.
            with zipfile.ZipFile(staged, "w", zipfile.ZIP_DEFLATED, compresslevel=6, strict_timestamps=False) as z:
                for p, rel in files:
                    z.write(p, rel)
            with zipfile.ZipFile(staged) as z:
                if z.testzip() is not None or len(z.infolist()) != len(files):
                    raise RuntimeError("Archive validation failed")
                if sum(i.file_size for i in z.infolist()) != total:
                    raise RuntimeError("Source sizes changed during packaging")
        else:
            for p, rel in files:
                target = staged / rel
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(p, target)
        if dest.exists() or dest.is_symlink():
            raise FileExistsError(dest)
        identity = from_zip(staged) if compress else from_directory(staged)
        if hd_interface:
            hd_resources.require_hd(identity)
            hd_resources.stage(root, campaign, Path(tmp) / "hd")
        manifest_stage = Path(tmp) / NAME
        manifest_stage.write_bytes(encode(identity))
        staged.rename(dest)
        manifest_stage.rename(manifest)
        if hd_interface:
            (Path(tmp) / "hd").rename(extra)
    print("Detected assets: " + identity["edition"], flush=True)
    print(f"Packaged {len(files)} files, {total} original bytes: {dest}", flush=True)
    if compress:
        print(f"ZIP: {dest.stat().st_size} bytes; CRC verified", flush=True)
    return dest

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source")
    parser.add_argument("output")
    parser.add_argument("--uncompressed", action="store_true")
    parser.add_argument("--allow-missing-audio", action="store_true")
    parser.add_argument("--hd-interface", action="store_true",
                        help="Stage selected menu files from a full HD installation")
    args = parser.parse_args()
    package(args.source, args.output, not args.uncompressed, args.allow_missing_audio, args.hd_interface)
