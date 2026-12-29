# PyInstaller recipe for Windows and Linux: a folder with the program, without a console window.
import pathlib, sys
H = pathlib.Path(SPECPATH); G = H / "setup_gui" if (H / "setup_gui").is_dir() else next(p for p in (H.parent / "engine/setup_gui", H.parent / "setup_gui") if p.is_dir())
a = Analysis([str(H / "window.py")], pathex=[str(H), str(G)], hiddenimports=["freedink_hd_art", "send_to_ps5", "dmod_import", "assets", "asset_identity", "hd_resources"],
    excludes=["tkinter", "PyQt6.QtNetwork", "PyQt6.QtQml", "PyQt6.QtQuick", "numpy.f2py", "PIL.ImageTk", "PIL.ImageQt"])
if sys.platform != "win32":     # the desktop's own libraries stay the desktop's; only what Python and Qt's X11 part need comes along
    KEEP = ("libpython", "libcrypto", "libssl", "libz.", "libz-", "libbz2", "liblzma", "libzstd", "libexpat", "libffi", "libmpdec", "libsqlite", "libxcb", "libxkbcommon")
    a.binaries = [b for b in a.binaries if "platformthemes" not in b[0] and not (b[1].startswith(("/lib", "/usr/lib")) and "/python3" not in b[1] and not pathlib.Path(b[0]).name.startswith(KEEP))]
icon = {"icon": str(H / "freedink.ico")} if (H / "freedink.ico").exists() else {}
exe = EXE(PYZ(a.pure), a.scripts, [], exclude_binaries=True, name="FreeDink-HD-Art", console=False, upx=False, **icon)
COLLECT(exe, a.binaries, a.datas, name="FreeDink-HD-Art", upx=False)
