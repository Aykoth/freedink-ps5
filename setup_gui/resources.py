"""Prepare the verified FreePats runtime and upstream font."""
from dependencies import acquire, digest, FREEPATS
from ca_bundle import prepare as prepare_ca
from storage import DEFAULT, data_root
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent.parent
DIGEST = FREEPATS[2]

def remap_midi_config(config, storage=DEFAULT):
    return config.replace("/data/freedink/timidity/", data_root(storage) + "/timidity/")

def prepare(output, storage=DEFAULT):
    data_root(storage) # validate before acquiring resources
    output = Path(output)
    override = os.environ.get("FREEDINK_FREEPATS_DEB")
    deb = Path(override) if override else acquire(FREEPATS)
    if digest(deb) != DIGEST:
        raise ValueError("FreePats package checksum mismatch")
    with tempfile.TemporaryDirectory(prefix="freedink-midi-") as tmp:
        subprocess.run(["dpkg-deb","-x",str(deb),tmp],check=True)
        root = Path(tmp)
        dest = output/"timidity"
        dest.mkdir()
        config = (ROOT/"setup_gui/resources/timidity.cfg").read_text()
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
        (dest/"timidity.cfg").write_text(remap_midi_config(config, storage))
        notices = output/"licenses"
        notices.mkdir()
        prepare_ca(output)
        for name in ("ca-certificates.NOTICE.txt","ca-certificates.COPYRIGHT.txt"):
            shutil.copyfile(ROOT/"setup_gui/resources"/name,notices/name)
        shutil.copyfile(root/"usr/share/doc/freepats/copyright",notices/"FreePats-copyright.txt")
        shutil.copyfile(ROOT/"share/README.fonts",notices/"LiberationSans-license.txt")
        shutil.copyfile(ROOT/"share/freedink/LiberationSans-Regular.ttf",output/"LiberationSans-Regular.ttf")
        print("Runtime resources prepared:",len(list(dest.rglob("*.pat"))),"MIDI patches and font",flush=True)
