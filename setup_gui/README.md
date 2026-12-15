# FreeDink PS5 Setup prototype

Linux development prototype; requires Python 3 and PyQt6, a prepared PS5 SDK, patched reference tooling and authorized artwork. Run `python3 setup_gui/gui.py` from the source tree. The backend can also run directly with `python3 setup_gui/backend.py --help`.

The worker compiles and packages in a temporary directory beneath the selected output, and refuses existing PPSA89215 output. Original campaign assets are supplied separately. No console deployment, dependency downloads, Windows WSL import or FFPKG generation is implemented yet.

Validation: offscreen GUI initialization passed; direct worker built and packaged RC1 on the prepared Ubuntu host in 37.41 seconds, with byte-identical eboot.bin. Interactive GUI workflow, fresh-host bootstrap, Windows Setup and AppImage packaging remain untested.
