import sys
import os
import ctypes
import traceback
import runpy
from pathlib import Path
import gui
import ca_bundle
import windows_worker
import ftp_deploy
import ftp_test

if len(sys.argv)>1 and sys.argv[1] in ("--prepare-ca","--refresh-ca","--verify-ca"):
    ca_bundle.main(sys.argv[1:])
    sys.exit(0)
elif len(sys.argv)>2 and sys.argv[1]=="--worker":
    # Windowed bootloader has no Python stdio; QProcess supplies inherited pipes.
    for attr, handle_id in (("stdout", -11), ("stderr", -12)):
        if getattr(sys, attr) is None:
            import msvcrt
            ctypes.windll.kernel32.GetStdHandle.restype = ctypes.c_void_p
            handle = ctypes.windll.kernel32.GetStdHandle(handle_id)
            if handle not in (None, 0, ctypes.c_void_p(-1).value):
                fd = msvcrt.open_osfhandle(handle, os.O_WRONLY)
                setattr(sys, attr, os.fdopen(fd, "w", encoding="utf-8", errors="replace", buffering=1))
    name=sys.argv[2]
    args=sys.argv[3:]
    if name=="workflow":
        try:
            windows_worker.build(args,Path(sys._MEIPASS),Path(sys.executable).parent)
        except Exception:
            traceback.print_exc()
            sys.exit(1)
    elif name in ("ftp_test","ftp_deploy"):
        sys.argv=[name,*args]
        runpy.run_module(name,run_name="__main__")
    else:
        raise SystemExit("Unknown worker")
else:
    app=gui.QApplication(sys.argv)
    window=gui.Setup()
    window.show()
    sys.exit(app.exec())
