# Building the Setup programs, and replacing Qt (0.9.0)

Work in the `freedink` folder of the source package. `scripts/stage-setup.py` collects what Setup needs; it takes the FreePats package named in `setup_gui/dependencies.py`, and the finished app in `engine/setup_gui/app` (the contents of the release's app, its FFPKG and `SHA256SUMS`; made by `scripts/build-setup-app.sh`).

    python3 scripts/stage-setup.py freepats_20060219-4build1_all.deb NEW_FOLDER

**Linux**, Qt 6.10.2, Python 3.14:

    pip download --only-binary=:all: --no-deps -d WHEELS PyQt6==6.10.2 PyQt6-Qt6==6.10.2 PyQt6-sip==13.13.1
    scripts/build-setup-linux.sh NEW_FOLDER WHEELS /path/to/appimagetool OUT.AppImage

**Windows**, Qt 6.12.1, Python 3.15: `scripts/build-setup-windows.ps1` with the staged folder, `setup-windows.spec` and `windows-requirements.lock`; its first lines explain the parameters.

## Replacing Qt
- Linux: run the AppImage with `--appimage-extract`, replace `squashfs-root/usr/share/freedink/_pydeps/PyQt6/Qt6` with a compatible build in the same layout, and start `squashfs-root/AppRun`.
- Windows: replace `Lib\site-packages\PyQt6\Qt6` in the build environment and build again.

The sources of Qt 6.10.2 and 6.12.1, both PyQt6 versions, SIP, ICU and the AppImage start-up program are on the [RC2 release page](https://github.com/Aykoth/freedink-ps5/releases/tag/v0.1.0-rc2).
