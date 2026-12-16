"""Stage the RC2 Windows first-run download build in a new directory."""
from pathlib import Path
import argparse
import re
import tarfile
from stage_rc2 import LAUNCHER, SPEC, check, git, source_archive


def stage(repo, dest):
    dest.mkdir()
    source = dest / "rc2-e4cb88b.tar.gz"
    source_archive(repo, source)
    gui = dest / "windows-rc2-hd-e4cb88b/setup_gui"
    gui.mkdir(parents=True)
    with tarfile.open(source) as archive:
        for m in archive:
            if m.isfile() and re.fullmatch(r"setup_gui/[a-z_0-9]+\.py", m.name):
                (gui / Path(m.name).name).write_bytes(archive.extractfile(m).read())
    for name in ("gui.py", "windows_entry.py"):
        (gui / name).write_bytes(git(repo, "show", LAUNCHER + ":setup_gui/" + name))
    worker = Path(__file__).with_name("windows_download.py")
    (gui / "windows_worker.py").write_bytes(worker.read_bytes())
    form = (gui / "gui.py").read_text(encoding="utf-8")
    before = '        self.compress = QCheckBox("Compress game assets (recommended)")'
    check(form.count(before) == 1, "Unrecognized GUI")
    text = '''        note = QLabel("First build downloads Ubuntu Base and tools, then creates a dedicated WSL 2 builder next to Setup. Keep Setup in a writable folder.")
        note.setWordWrap(True)
        settings.addWidget(note)
'''
    (gui / "gui.py").write_text(form.replace(before, text + before), encoding="utf-8", newline="\n")
    spec = git(repo, "show", LAUNCHER + ":setup_gui/" + SPEC).decode()
    spec, count = re.subn(r"(?m)^    datas=.*$", "    datas=[('rc2-e4cb88b.tar.gz', '.')],", spec)
    check(count == 1 and "rootfs" not in spec and spec.count("pyz = PYZ(a.pure)") == 1, "Unexpected spec")
    spec = spec.replace("pyz = PYZ(a.pure)", """from pathlib import Path
a.binaries = [item for item in a.binaries
              if not Path(item[0]).name.lower().startswith(('msvcp140', 'vcruntime140'))]
pyz = PYZ(a.pure)""")
    spec = spec.replace("FreeDink-PS5-Setup-RC2-HD", "FreeDink-PS5-Setup-RC2-Online")
    (dest / "rc2-online.spec").write_text(spec, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path)
    parser.add_argument("dest", type=Path)
    options = parser.parse_args()
    stage(options.repo, options.dest)
