"""Content identity for user-provided assets; never includes save files."""
import hashlib
import json
from pathlib import Path
import zipfile

NAME = "asset-manifest.json"
STATE = "continue_state.dat"  # the PC game's "Continue"; Setup 0.8.0 packed it by mistake
HD_TEXTBOX = "324c2035c19f416f7b6f82ce957961b5a43ce51828117a220009410a28fd0a04"

def digest(stream):
    return hashlib.file_digest(stream, "sha256").hexdigest()

def build(records):
    from assets import MAX_ENTRIES, MAX_FILE, MAX_TOTAL, protected
    files = {}
    folded = set()
    dirs = {}
    total = 0
    for name, size, sha in records:
        parts = name.split("/")
        if (len(name.encode("utf-8")) > 512 or protected(name) or any(
                not p or p in {".", ".."}
                or any(ord(c) < 32 or c in "\\\\:" for c in p) for p in parts)):
            raise ValueError("Invalid campaign path: " + name)
        for i in range(1, len(parts)):
            parent = "/".join(parts[:i])
            if dirs.setdefault(parent.casefold(), parent) != parent:
                raise ValueError("Case-insensitive directory collision: " + parent)
        key = name.casefold()
        if key in folded:
            raise ValueError("Duplicate campaign path: " + name)
        if not 0 <= size <= MAX_FILE:
            raise ValueError("Invalid campaign file size: " + name)
        total += size
        folded.add(key)
        files[name] = {"size": size, "sha256": sha}
        if len(files) > MAX_ENTRIES or total > MAX_TOTAL:
            raise ValueError("Campaign exceeds extractor limits")
    if set(dirs) & folded:
        raise ValueError("Campaign file/directory collision")
    if not files:
        raise ValueError("Empty campaign")
    lookup = {k.casefold(): v for k,v in files.items()}
    if lookup.get("graphics/inter/text-box/dir.ff", {}).get("sha256") == HD_TEXTBOX:
        edition = "Dink Smallwood HD (recognized)"
    elif (any(n.startswith("story/") and n.endswith(".c") and n[:-2]+".d" in lookup for n in lookup)
          and any(n.startswith("sound/") and n.endswith(".ogg") for n in lookup)):
        edition = "HD-style assets (unverified edition)"
    else:
        edition = "Classic / FreeDink-compatible assets (unverified edition)"
    return {"version": 1, "edition": edition, "files": files}

def encode(identity):
    return (json.dumps(identity, sort_keys=True, separators=(",",":"),
                       ensure_ascii=False) + "\n").encode("utf-8")

def same_campaign(received, payload):
    """Compares a console's identity marker with ours, without the state file that 0.8.0 included."""
    try:
        identity = json.loads(received)
        identity["files"] = {n: r for n, r in identity["files"].items() if n.casefold() != STATE}
        return encode(identity) == payload
    except (ValueError, TypeError, KeyError, AttributeError):
        return False

def from_directory(root):
    from assets import inspect
    files, _, _ = inspect(root)
    def records():
        for p, name in files:
            with p.open("rb") as stream:
                yield name, p.stat().st_size, digest(stream)
    return build(records())

def from_zip(source):
    from assets import MAX_ENTRIES, MAX_FILE, MAX_TOTAL
    with zipfile.ZipFile(source) as archive:
        infos = archive.infolist()
        if (len(infos) > MAX_ENTRIES or any(i.is_dir() or i.file_size > MAX_FILE for i in infos)
                or sum(i.file_size for i in infos) > MAX_TOTAL):
            raise ValueError("Invalid campaign archive limits")
        def records():
            for info in infos:
                if info.filename.casefold() == STATE:
                    continue
                with archive.open(info) as stream:
                    yield info.filename, info.file_size, digest(stream)
        return build(records())

def from_payload(root):
    root = Path(root)
    archive = root / "freedink-assets.zip"
    directory = root / "dink"
    if archive.is_file() == directory.is_dir():
        raise ValueError("Exactly one campaign payload is required")
    return from_zip(archive) if archive.is_file() else from_directory(directory)
