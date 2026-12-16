# Rebuilding the RC2 setup tools

The Windows online build and Linux AppImage both use the engine at `e4cb88b686429dc2df976eaaf1efe2043ce15dac`. The two packaging edits to this tree replace a development hostname and FTP example. No engine code changes. The Windows launcher and PyInstaller spec come from `12ceb67c2bae4d3952e53fd313cb30bea7656133`. Use a full Git checkout containing both commits and the scripts in `setup_gui/release`. Run the commands from the repository root. Keep the original installers and all personal assets outside the build directories.

## Windows x86-64 with Qt 6.12.1

Prerequisites include Git, 64-bit Python 3.15.2 and the current Microsoft Visual C++ x64 runtime. WSL 2 is required to build a PS5 application. The Setup EXE itself builds in PowerShell without a WSL export.

```powershell
python -m venv .venv-rc2
$python = (Resolve-Path '.venv-rc2\Scripts\python.exe').Path
& $python -m pip install -r setup_gui\windows-requirements.lock
& $python setup_gui\release\stage_online.py . ..\rc2-online-build
Push-Location ..\rc2-online-build
try {
    & $python -m PyInstaller rc2-online.spec
} finally {
    Pop-Location
}
```

Use an unused path for each staging run. The output is `dist\FreeDink-PS5-Setup-RC2-Online.exe` under the staging directory. The GitHub release uses the filename `FreeDink-PS5-Setup-RC2-Windows-x64.exe` for this same executable. The spec includes only the worker source as project data. The installer obtains the base image from Canonical during its first build. No previously generated console package or artwork enters the EXE.

To replace Qt, close any running copy of Setup. In the virtual environment move `Lib\site-packages\PyQt6\Qt6` outside the environment, then install a compatible replacement in its place. Preserve the wheel layout, including `bin`, `plugins` and `translations`. Alternatively install a compatible replacement wheel with `& $python -m pip install --no-deps --force-reinstall .\replacement.whl`, substituting its actual filename. Run the staging and PyInstaller commands in a fresh directory. Launch the resulting EXE from a writable local folder. Keep the x64 Visual C++ runtime installed.

## Linux x86-64 with Qt 6.10.2

Use CPython 3.14, Git, Bash and appimagetool. Set `APPIMAGETOOL` to the absolute location of the executable if it is outside `build/appimage-tools`. The build uses `appimagetool` and the Type 2 runtime. The tested runtime revision is `fedfad5`. A later runtime or packaging timestamp can change the AppImage digest.

```sh
mkdir ../rc2-wheels
python3 -m pip download --only-binary=:all: --no-deps -d ../rc2-wheels \
  PyQt6==6.10.2 PyQt6-Qt6==6.10.2 PyQt6-sip==13.13.1 Pillow==12.1.1
bash setup_gui/make_appimage.sh ../Setup-RC2.AppImage --rc2 ../rc2-wheels
```

The packaging script checks each wheel digest. To run a locally modified Qt build, extract the AppImage into an empty directory, then point the application at your replacement. The replacement directory must contain `lib`, `plugins` and the other runtime files using the same layout as the wheel.

```sh
mkdir ../rc2-extracted
cd ../rc2-extracted
../Setup-RC2.AppImage --appimage-extract
qt=squashfs-root/usr/share/freedink/_pydeps/PyQt6/Qt6
mv "$qt" ./original-Qt6
ln -s /absolute/path/to/replacement/Qt6 "$qt"
./squashfs-root/AppRun
```

To restore the original runtime, unlink the replacement symlink and move `original-Qt6` back to the same path. Running the extracted directory needs no repacking. You can also modify the wheel checks and module selection in `stage_linux.py` for your own build.

## Test scope

Run `python3 -B -m unittest discover -s setup_gui/tests` from the repository root. The network tests use local fixtures. A local Linux replacement test confirmed that the GUI loaded the replacement Qt Core library via the process memory map. The earlier Windows replacement test reinstalled the matching Qt wheel in a separate environment and rebuilt Setup. These tests used same-version Qt libraries. Independently modified Qt builds have not been tested.
