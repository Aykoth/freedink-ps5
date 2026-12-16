"""Stage the current RC3 online Windows installer without a bundled rootfs."""
import argparse
from pathlib import Path
import subprocess
import tarfile
import shutil
import hashlib

def stage(repo, dest):
    dest.mkdir()
    archive = dest / "rc3-source.tar.gz"
    paths = subprocess.check_output(["git", "-C", str(repo), "ls-files", "-z", "--cached", "--others", "--exclude-standard"]).split(b"\0")
    with tarfile.open(archive, "w:gz") as out:
        for raw in sorted(set(paths) - {b""}):
            name = raw.decode()
            out.add(repo / name, arcname=name, recursive=False)
    gui = dest / "setup_gui"
    gui.mkdir()
    for p in (repo / "setup_gui").glob("*.py"):
        shutil.copyfile(p, gui / p.name)
    shutil.copyfile(repo / "setup_gui/release/windows_download.py", gui / "windows_worker.py")
    spec = (repo / "setup_gui/FreeDink-PS5-Setup-RC2-HD.spec").read_text()
    spec = spec.replace("windows-rc2-hd-e4cb88b/setup_gui/", "setup_gui/")
    start = spec.index("    datas=")
    end = spec.index("\n", start)
    spec = spec[:start] + "    datas=[('rc3-source.tar.gz', '.'), ('setup_gui/resources/ca-certificates.crt', 'resources')]," + spec[end:]
    spec = spec.replace("FreeDink-PS5-Setup-RC2-HD", "FreeDink-PS5-Setup-RC3-Windows-x64")
    spec = spec.replace("pyz = PYZ(a.pure)", """from pathlib import Path
a.binaries = [item for item in a.binaries
              if not Path(item[0]).name.lower().startswith(('msvcp140', 'vcruntime140'))]
pyz = PYZ(a.pure)""")
    (gui / "resources").mkdir()
    shutil.copyfile(repo / "setup_gui/resources/ca-certificates.crt", gui / "resources/ca-certificates.crt")
    (dest / "rc3-online.spec").write_text(spec)
    print("Source SHA256:", hashlib.sha256(archive.read_bytes()).hexdigest())

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("repo", type=Path)
    p.add_argument("dest", type=Path)
    a = p.parse_args()
    stage(a.repo.resolve(), a.dest.resolve())
