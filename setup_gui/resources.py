"""Prepare the verified FreePats runtime and upstream font."""
from dependencies import acquire, digest, FREEPATS
from ca_bundle import prepare as prepare_ca
import os
from pathlib import Path
import shutil
import io
import tarfile
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE if getattr(sys, "frozen", False) else HERE.parent  # the Windows program keeps share/ beside the modules
DIGEST = FREEPATS[2]

def remap_midi_config(config):
    # Relative to timidity.cfg, so the folder works on every drive.
    return config.replace("/data/freedink/timidity/", "")

def unpack_deb(deb, output):
    """Files of a Debian package whose checksum was already verified. Works without dpkg, so also on Windows."""
    data = Path(deb).read_bytes()
    if data[:8] != b"!<arch>\n":
        raise ValueError("Not a Debian package")
    offset = 8
    while offset + 60 <= len(data):
        name = data[offset:offset+16].decode("ascii").strip().rstrip("/")
        size = int(data[offset+48:offset+58])
        body = data[offset+60:offset+60+size]
        offset += 60 + size + size % 2
        if name.startswith("data.tar"):
            with tarfile.open(fileobj=io.BytesIO(body)) as archive:
                archive.extractall(output, filter="data", members=[m for m in archive if m.isfile() or m.isdir()])
            return
    raise ValueError("Debian package without data")

def prepare(output):
    output = Path(output)
    override = os.environ.get("FREEDINK_FREEPATS_DEB")
    bundled = HERE/"resources"/FREEPATS[0]  # present in released Setups; otherwise downloaded
    deb = Path(override) if override else bundled if bundled.is_file() else acquire(FREEPATS)
    if digest(deb) != DIGEST:
        raise ValueError("FreePats package checksum mismatch")
    with tempfile.TemporaryDirectory(prefix="freedink-midi-") as tmp:
        unpack_deb(deb,tmp)
        root = Path(tmp)
        dest = output/"timidity"
        dest.mkdir()
        config = (HERE/"resources/timidity.cfg").read_text()
        for line in config.splitlines():
            parts = line.split()
            if len(parts)==2 and parts[0].isdigit():
                prefix = "/data/freedink/timidity/"
                if not parts[1].startswith(prefix):
                    raise ValueError("Invalid patch path")
                rel = Path(parts[1][len(prefix):])
                if rel.is_absolute() or ".." in rel.parts:
                    raise ValueError("Unsafe patch path")
                src = root/"usr/share/midi/freepats"/rel
                target = dest/rel
                target.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(src,target)
        (dest/"timidity.cfg").write_text(remap_midi_config(config), newline="\n")
        notices = output/"licenses"
        notices.mkdir()
        prepare_ca(output)
        for name in ("ca-certificates.NOTICE.txt","ca-certificates.COPYRIGHT.txt"):
            shutil.copyfile(HERE/"resources"/name,notices/name)
        shutil.copyfile(root/"usr/share/doc/freepats/copyright",notices/"FreePats-copyright.txt")
        shutil.copyfile(ROOT/"share/README.fonts",notices/"LiberationSans-license.txt")
        shutil.copyfile(ROOT/"share/freedink/LiberationSans-Regular.ttf",output/"LiberationSans-Regular.ttf")
        print("Runtime resources prepared:",len(list(dest.rglob("*.pat"))),"MIDI patches and font",flush=True)
