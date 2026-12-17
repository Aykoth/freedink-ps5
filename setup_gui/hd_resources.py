"""Opt-in HD interface staging. The campaign keeps its RC2 layout and identity."""
import io
from pathlib import Path
import struct
import wave
import zlib

import asset_identity

# Relative to the selected installation. Never enumerate and copy a whole tree.
FILES = frozenset({
    "interface/font_normal.rtfont",
    "interface/font_normalx2.rtfont",
    "interface/font_big.rtfont",
    "interface/font_bigx2.rtfont",
    "interface/ipad/bkgd_stone.rttex",
    "interface/ipad/main_but_addon10.rttex",
    "interface/ipad/main_but_about.rttex",
    "interface/ipad/bkgd_anim_fire.rttex",
    "interface/ipad/logo_dink.rttex",
    "interface/ipad/main_but_new.rttex",
    "interface/ipad/main_but_load.rttex",
    "interface/ipad/main_but_continue.rttex",
    "interface/ipad/main_but_options.rttex",
    "interface/ipad/main_but_quit.rttex",
    "interface/large/pause_icon.rttex",
    "interface/large/pop_up.rttex",
    "interface/large/pop_up_button.rttex",
    "interface/large/button_arrow_back.rttex",
    "audio/click.wav",
    "audio/buzzer2.wav",
    "audio/pause_open.wav",
    "audio/pause_close.wav",
})
MAX_BYTES = 8 * 1024 * 1024
MARKER = "graphics/inter/text-box/dir.ff"


def _child(folder, name):
    matches = [p for p in folder.iterdir() if p.name.casefold() == name]
    if len(matches) > 1:
        raise ValueError("Ambiguous installation entry: " + name)
    if not matches:
        return None
    child = matches[0]
    if child.is_symlink() or child.is_junction():
        raise ValueError("Linked installation entry: " + name)
    return child


def campaign_path(selected):
    """Accept a campaign or its immediate parent. Never search upward."""
    root = Path(selected).expanduser().resolve(strict=True)
    if not root.is_dir():
        raise ValueError("Select a game installation or campaign directory")
    nested = _child(root, "dink")
    if nested is None:
        return root
    if not nested.is_dir() or _child(root, "dink.ini") is not None:
        raise ValueError("Ambiguous game folder. Select the campaign directory directly.")
    return nested


def _lookup(base, relative, cache):
    current = base
    for part in relative.split("/"):
        key = (current, part)
        if key not in cache:
            cache[key] = _child(current, part)
        current = cache[key]
        if current is None:
            return None
    if not current.is_file():
        raise ValueError("Expected a regular file: " + relative)
    return current


def require_hd(identity):
    for name, record in identity["files"].items():
        if name.casefold() == MARKER and record["sha256"] == asset_identity.HD_TEXTBOX:
            return
    raise ValueError("HD interface import requires a recognized HD campaign.")


def discover(selected, campaign):
    """Return only explicitly named siblings of a recognized HD campaign."""
    base = Path(selected).expanduser().resolve(strict=True)
    if campaign == base:
        return {}
    cache = {}
    marker = _lookup(campaign, MARKER, cache)
    if not marker or marker.stat().st_size > MAX_BYTES:
        return {}
    with marker.open("rb") as f:
        if asset_identity.digest(f) != asset_identity.HD_TEXTBOX:
            return {}
    found = {}
    for relative in sorted(FILES):
        path = _lookup(base, relative, cache)
        if path is not None:
            found[relative] = path
    return found


def validate(path, relative):
    """Check the container and return the exact original bytes for local staging."""
    if (relative not in FILES or path.is_symlink() or path.is_junction()
            or not path.is_file() or path.stat().st_size > MAX_BYTES):
        raise ValueError("Unsupported HD resource: " + relative)
    with path.open("rb") as f:
        data = f.read(MAX_BYTES + 1)
    if not 12 <= len(data) <= MAX_BYTES:
        raise ValueError("Invalid HD resource size: " + relative)
    try:
        if relative.endswith(".wav"):
            if int.from_bytes(data[4:8], "little") + 8 != len(data):
                raise ValueError("RIFF size mismatch")
            with wave.open(io.BytesIO(data)) as wav:
                count = wav.getnframes()
                size = count * wav.getsampwidth() * wav.getnchannels()
                if not 0 < size <= MAX_BYTES or len(wav.readframes(count)) != size:
                    raise ValueError("Incomplete audio")
        else:
            magic, packed, length, method = struct.unpack_from("<8sIIB", data)
            if (magic != b"RTPACK\0\0" or method != 1 or packed != len(data) - 32
                    or not 8 < length <= MAX_BYTES):
                raise ValueError("Invalid RTPACK header")
            decoder = zlib.decompressobj()
            body = decoder.decompress(data[32:], length + 1)
            expected = b"RTFONT\0\0" if relative.endswith(".rtfont") else b"RTTXTR\0\0"
            if (not decoder.eof or decoder.unused_data or len(body) != length
                    or not body.startswith(expected)):
                raise ValueError("Invalid packed payload")
    except (EOFError, struct.error, ValueError, wave.Error, zlib.error) as exc:
        raise ValueError(f"Invalid HD resource {relative}: {exc}") from exc
    return data


def stage(selected, campaign, dest):
    found = discover(selected, campaign)
    if not found:
        raise ValueError("Select the full recognized HD installation to import interface files.")
    for relative, path in found.items():
        target = dest / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(validate(path, relative))
    print(f"HD interface files staged: {len(found)} of {len(FILES)}", flush=True)
