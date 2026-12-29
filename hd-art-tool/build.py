#!/usr/bin/env python3
"""usage: build.py REAL_ESRGAN_FOLDER OUT   Builds the program folder OUT/FreeDink-HD-Art. Run with a Python that has PyInstaller, PyQt6, numpy and Pillow."""
import hashlib, importlib.metadata as md, pathlib, shutil, subprocess, sys, sysconfig
H = pathlib.Path(__file__).resolve().parent; ai, out = (pathlib.Path(p).resolve() for p in sys.argv[1:3]); D = out / "FreeDink-HD-Art"; win = sys.platform == "win32"
KNOWN = {"realesrgan-x4plus.bin": 33424520, "realesrgan-x4plus.param": 116029}
out.mkdir(parents=True)
subprocess.run([sys.executable, "-m", "PyInstaller", "--noconfirm", "--distpath", str(out), "--workpath", str(out / "work"), str(H / "build.spec")], check=True)
(D / "ai/models").mkdir(parents=True)
for n in ["realesrgan-ncnn-vulkan.exe", "vcomp140.dll"] if win else ["realesrgan-ncnn-vulkan"]: shutil.copy2(ai / n, D / "ai" / n)   # not vcomp140d.dll: a debug file, not redistributable
for n, size in KNOWN.items():
    assert (ai / "models" / n).stat().st_size == size, n; shutil.copy2(ai / "models" / n, D / "ai/models" / n)
shutil.copytree(H / "licences", D / "licences"); shutil.copy2(H / "README.txt", D / "README.txt")
P = D / "licences/python"; P.mkdir()
for name in ("numpy", "pillow", "PyQt6", "PyQt6-Qt6", "PyQt6-sip", "pyinstaller"):
    d = md.distribution(name)
    for f in d.files or []:
        if ".dist-info" in str(f) and any(w in f.name.upper() for w in ("LICEN", "COPYING")) and f.locate().is_file():
            q = str(f).replace("\\", "/").split(".dist-info/", 1)[1].replace("licenses/", "").replace("/", "_"); shutil.copy2(f.locate(), P / f"{name}-{d.version}-{q}")
for c in (pathlib.Path(sys.base_prefix) / "LICENSE.txt", pathlib.Path(sysconfig.get_path("stdlib")) / "LICENSE.txt", pathlib.Path(f"/usr/share/doc/python3.{sys.version_info[1]}/copyright")):
    if c.is_file(): shutil.copy2(c, P / f"Python-{sys.version.split()[0]}.txt"); break
else: raise SystemExit("Python's licence was not found")
shutil.rmtree(out / "work"); files = [p for p in sorted(D.rglob("*")) if p.is_file()]
(D / "SHA256SUMS.txt").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(D).as_posix()}\n" for p in files), encoding="utf-8")
print(len(files), "files", sum(p.stat().st_size for p in files) // 1000000, "MB;", len(list(P.iterdir())), "licence texts")
