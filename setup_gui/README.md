# FreeDink PS5 Setup prototype

Linux development prototype; requires Python 3 and PyQt6, a prepared PS5 SDK, patched reference tooling and authorized artwork. Run `python3 setup_gui/gui.py` from the source tree. The backend can also run directly with `python3 setup_gui/backend.py --help`.

The worker compiles and packages in a temporary directory beneath the selected output, and refuses existing PPSA89215 output. Original campaign assets are supplied separately. No console deployment, dependency downloads, Windows WSL import or FFPKG generation is implemented yet.

Validation: offscreen GUI initialization passed; direct worker built and packaged RC1 on the prepared Ubuntu host in 37.41 seconds, with byte-identical eboot.bin. Interactive GUI workflow, fresh-host bootstrap, Windows Setup and AppImage packaging remain untested.

## Linux AppImage prototype

Run `bash setup_gui/make_appimage.sh` with appimagetool available at build/appimage-tools/appimagetool (or set APPIMAGETOOL). The packager exports committed source only. Like the reference launcher, this initial AppImage uses host Python 3 and PyQt6; it does not bundle a Python runtime, SDK, native reference tools or game assets. On Ubuntu install python3 and python3-pyqt6. Select prepared SDK, reference and artwork paths in the GUI. Use --appimage-extract-and-run if FUSE is unavailable. This is not yet a standalone dependency installer.
