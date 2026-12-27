"""RC3 local, BYOA D-Mod import and catalogue. Never launches or deploys a mod."""
from __future__ import annotations

import argparse
import bz2
from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import re
import shutil
import tarfile
import tempfile
import unicodedata

from assets import MAX_ENTRIES, MAX_FILE, MAX_TOTAL, protected

MARKER = "freedink-dmod-v1.txt"
MAGIC = "FDD1"
CORE = {"dink.dat", "map.dat", "dink.ini"}
ENGINES = {"unknown", "classic", "hd"}
MAX_PATH_BYTES = 512
MAX_TITLE = 100
MAX_MARKER = MAX_ENTRIES * 600 + 1024
ID_RE = re.compile(r"[a-z0-9][a-z0-9_-]{0,63}\Z")
WINDOWS_RESERVED = {"con", "prn", "aux", "nul", *(
    f"{prefix}{i}" for prefix in ("com", "lpt") for i in range(1, 10)
)}


@dataclass(frozen=True)
class ModInfo:
    id: str
    title: str
    engine: str
    files: int
    bytes: int
    path: Path


def linked(path: Path) -> bool:
    return path.is_symlink() or getattr(path, "is_junction", lambda: False)()


def safe_parts(name: str, directory: bool = False) -> tuple[str, ...]:
    # Common tar tools prefix members with './'; only leading markers
    # are accepted. Never normalize an internal '..' or an absolute path.
    if not name or name.startswith("/"):
        raise ValueError(f"Invalid D-Mod path: {name!r}")
    while name.startswith("./"):
        name = name[2:]
    if name.startswith("/"):
        raise ValueError(f"Absolute D-Mod path: {name!r}")
    if directory:
        name = name.rstrip("/")
    if directory and name in ("", "."):
        return ()
    # Old Windows tools add an empty folder entry named only "\\".
    if directory and name.split("/")[-1] == "\\":
        safe_parts(name[:-1].rstrip("/") or ".", True)
        return ()
    if not name or len(name.encode("utf-8")) > MAX_PATH_BYTES or name.startswith("/"):
        raise ValueError(f"Invalid D-Mod path: {name!r}")
    parts = tuple(name.split("/"))
    for part in parts:
        stem = part.split(".", 1)[0].rstrip(" ").casefold()
        if (not part or part in (".", "..") or len(part.encode("utf-8")) > 255
                or part[-1] in " ." or stem in WINDOWS_RESERVED
                or any(ord(c) < 32 or ord(c) == 127 or unicodedata.category(c).startswith("C") or c in '\\:*?"<>|' for c in part)):
            raise ValueError(f"Unsafe D-Mod path: {name!r}")
    return parts


class Inventory:
    """Reject case-insensitive file/dir and Unicode normalization collisions."""
    def __init__(self):
        self.names: dict[str, tuple[str, bool]] = {}
        self.total = 0
        self.count = 0

    def register(self, parts: tuple[str, ...], directory: bool, size: int = 0):
        self.count += 1
        if self.count > MAX_ENTRIES or size < 0 or size > MAX_FILE:
            raise ValueError("D-Mod entry limits exceeded")
        self.total += size
        if self.total > MAX_TOTAL:
            raise ValueError("D-Mod unpacked size limit exceeded")
        for i in range(1, len(parts) + 1):
            name = "/".join(parts[:i])
            key = unicodedata.normalize("NFC", name).casefold()
            is_dir = i < len(parts) or directory
            previous = self.names.get(key)
            if previous is not None and (previous != (name, is_dir) or not is_dir):
                raise ValueError(f"Duplicate or conflicting D-Mod path: {name}")
            self.names[key] = (name, is_dir)


class TarReader:
    """A bzip2 tar stream, with the zeros that old D-Mod tools leave out after the last file.

    They are added only after bzip2 has verified the whole stream. complete()
    then tells whether only filler was missing, never a byte of the last file.
    The PS5 installer (dmod_archive.cpp) follows the same rule.
    """
    def __init__(self, stream):
        self.stream = stream
        self.total = 0
        self.padding = None

    def read(self, size):
        if self.padding is None:
            try:
                data = self.stream.read(size)
            except OSError as exc:
                raise ValueError("Damaged D-Mod archive") from exc
            self.total += len(data)
            if data or not size:
                return data
            self.padding = -self.total % 512
        n = min(size, self.padding)
        self.padding -= n
        return bytes(n)

    def complete(self, last_size):
        rest = self.total % 512
        return rest == 0 or (last_size % 512 != 0 and rest >= last_size % 512)


def unpack(source: Path, destination: Path):
    with source.open("rb") as f:
        bzip2 = f.read(3) == b"BZh"
    if not bzip2:
        return unpack_tar(source, destination, None)
    with bz2.open(source) as stream:
        return unpack_tar(source, destination, TarReader(stream))


def unpack_tar(source: Path, destination: Path, reader: TarReader | None):
    if source.stat().st_size > MAX_TOTAL:
        raise ValueError("D-Mod archive exceeds size limit")
    inv = Inventory()
    try:
        # DFArc .dmod files are tar+bzip2; streaming also accepts other
        # common tar compressions without unpacking header lists in memory.
        opened = tarfile.open(fileobj=reader, mode="r|") if reader else tarfile.open(source, mode="r|*")
        last_size = 0
        with opened as archive:
            for member in archive:
                if not (member.isdir() or member.isreg()) or member.issparse():
                    raise ValueError("Links, devices, sparse files and special archive entries are not allowed")
                parts = safe_parts(member.name, member.isdir())
                last_size = member.size
                if not parts and not member.isdir():
                    raise ValueError("Invalid D-Mod path")
                inv.register(parts, member.isdir(), member.size)
                if not parts:
                    continue
                target = destination.joinpath(*parts)
                if member.isdir():
                    target.mkdir(parents=True, exist_ok=True)
                    continue
                target.parent.mkdir(parents=True, exist_ok=True)
                stream = archive.extractfile(member)
                if stream is None:
                    raise ValueError("Cannot read D-Mod archive entry")
                with stream, target.open("xb") as out:
                    remaining = member.size
                    while remaining:
                        data = stream.read(min(remaining, 1024 * 1024))
                        if not data:
                            raise ValueError("Truncated D-Mod archive entry")
                        out.write(data)
                        remaining -= len(data)
        if reader:
            while reader.read(1024 * 1024):  # to the end, so that bzip2 checks everything
                pass
            if not reader.complete(last_size):
                raise ValueError("Truncated D-Mod archive")
    except (tarfile.TarError, EOFError) as exc:
        raise ValueError("Invalid or truncated D-Mod tar archive") from exc


def root_has_core(path: Path) -> bool:
    if not path.is_dir() or linked(path):
        return False
    names = {p.name.casefold() for p in path.iterdir()
             if p.is_file() and not linked(p)}
    return CORE.issubset(names)


def game_root(source: Path) -> Path:
    candidates = [source] if root_has_core(source) else []
    candidates.extend(p for p in source.iterdir() if root_has_core(p))
    if len(candidates) != 1:
        raise ValueError("Select exactly one D-Mod containing dink.dat, map.dat and dink.ini")
    return candidates[0]


def files_for(source: Path):
    inv = Inventory()
    selected = []
    for folder, dirs, names in os.walk(source, followlinks=False):
        parent = Path(folder)
        for dirname in sorted(dirs):
            path = parent / dirname
            if linked(path):
                raise ValueError(f"Linked D-Mod directory: {path.relative_to(source)}")
            rel = path.relative_to(source).as_posix()
            parts = safe_parts(rel, True)
            inv.register(parts, True)
        dirs[:] = sorted(n for n in dirs if not protected((parent / n).relative_to(source).as_posix()))
        for name in sorted(names):
            path = parent / name
            rel = path.relative_to(source).as_posix()
            parts = safe_parts(rel)
            if linked(path) or not path.is_file() or path.stat().st_nlink != 1:
                raise ValueError(f"Linked or special D-Mod file: {rel}")
            size = path.stat().st_size
            inv.register(parts, False, size)
            if protected(rel) or rel.casefold() == MARKER.casefold():
                continue
            selected.append((path, rel, size))
    names = {rel.casefold(): size for _, rel, size in selected}
    if not all(names.get(required, 0) > 0 for required in CORE):
        raise ValueError("Essential D-Mod files are missing or empty")
    # DinkC can fall back to base scripts, but this initial importer
    # requires at least one mod-owned entry script to distinguish a mod
    # from a partial or accidental campaign data selection.
    if not any(names.get(f"story/{script}.{ext}", 0) > 0
               for script in ("main", "start") for ext in ("c", "d")):
        raise ValueError("Missing a D-Mod main or start DinkC script")
    return sorted(selected, key=lambda item: item[1].casefold())


def slug(source_name: str) -> str:
    result = re.sub(r"[^a-z0-9]+", "-", source_name.casefold()).strip("-")[:64].rstrip("-")
    if not result or not ID_RE.fullmatch(result):
        raise ValueError("Specify an explicit lowercase D-Mod installation ID")
    return result


def title_for(files, fallback: str) -> str:
    for path, rel, _ in files:
        if rel.casefold() == "dmod.diz":
            with path.open("rb") as stream:
                raw = stream.read(4096)
            try:
                content = raw.decode("utf-8-sig")
            except UnicodeError:
                content = raw.decode("cp1252", errors="replace")
            for line in content.splitlines():
                # The native HD bitmap font is printable ASCII only.
                line = unicodedata.normalize("NFKD", line).encode("ascii", "ignore").decode()
                line = "".join(c if 32 <= ord(c) < 127 and c != chr(96) else " " for c in line)
                line = " ".join(line.split())
                if line:
                    return line[:MAX_TITLE]
    return fallback


def digest_copy(source: Path, target: Path, size: int) -> str:
    target.parent.mkdir(parents=True, exist_ok=True)
    h = hashlib.sha256()
    read = 0
    with source.open("rb") as stream, target.open("xb") as out:
        while data := stream.read(1024 * 1024):
            read += len(data)
            if read > size:
                raise ValueError("D-Mod source changed during import")
            h.update(data)
            out.write(data)
    if read != size:
        raise ValueError("D-Mod source changed during import")
    return h.hexdigest()


def _mods_root(data_root: Path, create: bool) -> Path:
    root = data_root.expanduser().resolve(strict=True)
    if not root.is_dir():
        raise ValueError("Select a local FreeDink data directory")
    mods = root / "dmods"
    if linked(mods):
        raise ValueError("D-Mod installation root may not be linked")
    if create:
        mods.mkdir(exist_ok=True)
    if mods.exists() and not mods.is_dir():
        raise ValueError("D-Mod installation root is not a directory")
    return mods


def import_mod(source: Path, data_root: Path, install_id: str | None = None,
               engine: str = "unknown") -> ModInfo:
    if engine not in ENGINES:
        raise ValueError("Unknown engine requirement hint")
    source = source.expanduser()
    if linked(source):
        raise ValueError("Select an actual D-Mod archive or folder, not a link")
    source = source.resolve(strict=True)
    mods = _mods_root(data_root, False)
    root = mods.parent
    if source == root or source in root.parents or root in source.parents:
        raise ValueError("Import source and destination data directory must be separate")
    # No content is published until inspection, validation and hashing finish.
    with tempfile.TemporaryDirectory(prefix=".dmod-inspect-") as temp:
        working = Path(temp)
        if source.is_file():
            raw = working / "archive"
            raw.mkdir()
            unpack(source, raw)
            selected_root = game_root(raw)
        elif source.is_dir():
            selected_root = game_root(source)
        else:
            raise ValueError("Select a D-Mod archive or directory")
        files = files_for(selected_root)
        if install_id is None:
            base_name = (source.stem if source.is_file() and selected_root.name == "archive"
                         else selected_root.name)
            install_id = slug(base_name)
        if not ID_RE.fullmatch(install_id) or install_id in WINDOWS_RESERVED or install_id == "dink":
            raise ValueError("Invalid or reserved installation ID")
        title = title_for(files, install_id)
        mods = _mods_root(data_root, True)
        target = mods / install_id
        lock = mods / (".import-" + install_id + ".lock")
        lock.mkdir()
        try:
            if target.exists() or linked(target):
                raise FileExistsError(f"D-Mod already installed: {install_id}")
            with tempfile.TemporaryDirectory(prefix=".stage-", dir=mods) as stage:
                staged = Path(stage) / "mod"
                staged.mkdir()
                records = []
                total = 0
                for path, rel, size in files:
                    digest = digest_copy(path, staged.joinpath(*rel.split("/")), size)
                    records.append(f"{digest}\t{size}\t{rel}")
                    total += size
                header = [MAGIC, install_id, title, engine, str(len(records)), str(total)]
                (staged / MARKER).write_text("\n".join(header + records) + "\n", encoding="utf-8", newline="\n")
                if target.exists() or linked(target):
                    raise FileExistsError(f"D-Mod already installed: {install_id}")
                staged.rename(target)
        finally:
            lock.rmdir()
    return ModInfo(install_id, title, engine, len(records), total, target)


def _read_marker(path: Path):
    marker = path / MARKER
    if linked(path) or linked(marker) or not marker.is_file() or marker.stat().st_size > MAX_MARKER:
        raise ValueError("Invalid managed D-Mod marker")
    lines = marker.read_text(encoding="utf-8").rstrip("\n").split("\n")
    if (len(lines) < 6 or lines[0] != MAGIC or lines[1] != path.name
            or not ID_RE.fullmatch(lines[1]) or not lines[2] or len(lines[2]) > MAX_TITLE
            or any(ord(c) < 32 or ord(c) >= 127 or c == chr(96) for c in lines[2])
            or lines[3] not in ENGINES):
        raise ValueError("Invalid managed D-Mod metadata")
    count, total = int(lines[4]), int(lines[5])
    if count < 1 or count > MAX_ENTRIES or total < 1 or total > MAX_TOTAL or len(lines) != 6 + count:
        raise ValueError("Invalid managed D-Mod manifest counts")
    return ModInfo(lines[1], lines[2], lines[3], count, total, path), lines[6:]


def discover(data_root: Path) -> list[ModInfo]:
    mods = _mods_root(data_root, False)
    if not mods.exists():
        return []
    result = []
    for path in sorted(mods.iterdir()):
        if not ID_RE.fullmatch(path.name) or not path.is_dir() or linked(path):
            continue
        # Manually copied / incomplete folders are not advertised as
        # managed installations. They can be validated through import.
        try:
            info, _ = _read_marker(path)
        except (OSError, UnicodeError, ValueError):
            continue
        result.append(info)
    return result


def verify(data_root: Path, install_id: str) -> ModInfo:
    if not ID_RE.fullmatch(install_id):
        raise ValueError("Invalid installation ID")
    root = _mods_root(data_root, False)
    info, records = _read_marker(root / install_id)
    selected = files_for(info.path)
    if len(selected) != info.files:
        raise ValueError("D-Mod file count changed")
    total = 0
    for (path, rel, size), record in zip(selected, records, strict=True):
        h = hashlib.sha256()
        with path.open("rb") as stream:
            while chunk := stream.read(1024 * 1024):
                h.update(chunk)
        if record != f"{h.hexdigest()}\t{size}\t{rel}":
            raise ValueError(f"Modified or invalid D-Mod file: {rel}")
        total += size
    if total != info.bytes:
        raise ValueError("D-Mod size changed")
    return info


def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="command", required=True)
    imp = sub.add_parser("import")
    imp.add_argument("source", type=Path)
    imp.add_argument("--data-root", required=True, type=Path)
    imp.add_argument("--id")
    imp.add_argument("--engine", choices=sorted(ENGINES), default="unknown",
                     help="User-declared requirement hint; not an engine compatibility claim")
    listing = sub.add_parser("list")
    listing.add_argument("--data-root", required=True, type=Path)
    check = sub.add_parser("verify")
    check.add_argument("id")
    check.add_argument("--data-root", required=True, type=Path)
    args = p.parse_args()
    try:
        if args.command == "import":
            entries = [import_mod(args.source,args.data_root,args.id,args.engine)]
        elif args.command == "list":
            entries = discover(args.data_root)
        else:
            entries = [verify(args.data_root,args.id)]
        for mod in entries:
            print(f"{mod.id}: {mod.title} | {mod.engine} | {mod.files} files | {mod.bytes} bytes")
            print(mod.path)
        if not entries:
            print("No managed D-Mods installed.")
    except (OSError, ValueError) as exc:
        p.exit(1, f"Import/catalogue error: {exc}\n")


if __name__ == "__main__":
    main()
