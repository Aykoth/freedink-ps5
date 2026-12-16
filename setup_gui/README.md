# FreeDink PS5 Setup — RC2

Setup builds a native PS5 application using your own Dink Smallwood data and artwork. HD is recommended; classic 1.08 is retained as a compatibility target. No campaign or personal artwork is supplied.

## Host requirements

- Windows x86-64: use the EXE; WSL 2 must be available and enabled. The [online installer](windows/README.md) requires the x64 Visual C++ runtime and downloads a verified builder image on the first build.
- Linux x86-64: use the AppImage on a compatible Linux system with Python 3.14. Qt and Pillow are bundled; the Python interpreter is not. Run `chmod +x FreeDink-PS5-Setup*.AppImage` before launching. If FUSE is unavailable, use `--appimage-extract-and-run`.
- Internet access for dependency provisioning where required, sufficient free disk space, and a PS5 already configured for native homebrew with ShadowMountPlus.

## Build and deploy

1. Select the campaign `dink` directory containing `dink.ini`, graphics, story and map data. Do not mix editions.
2. Select your own icon and background images (PNG, JPEG or WebP). Setup converts these to PS5 artwork formats.
3. Select a dedicated local output directory and build. The default compressed asset archive is extracted by the game on first launch.
4. Close FreeDink on the PS5 and back up saves. Start ftpsrv, enter the console address and port, and connect using Setup. Internal SSD deployment is supported; external storage is not validated.
5. Transfer the generated package using Setup or follow the manual console installation guide. Mount the application with ShadowMountPlus and launch it.

The output contains `homebrew/PPSA89215` and `freedink`, with verification references kept locally. The console uses `/data/homebrew/PPSA89215` and `/data/freedink`; saves remain under `/data/freedink/dink/saves`. Do not overwrite an existing campaign with a different asset edition. Setup rejects conflicting managed asset sets; back up saves before arranging a clean edition change.

## Validation and limitations

Both installer workers completed end-to-end HD builds and produced identical native executables. The final executable passed nine console regression tests. Extended HD gameplay reached the purple Bonkas dungeon without reported gameplay or audio breakage. Fresh-host coverage, full campaign completion and D-Mod compatibility are not certified.

For Linux development, run `python3 setup_gui/gui.py` with PyQt6 and Pillow installed. See `make_appimage.sh` for the committed-source packaging process. See [rebuild instructions](../docs/QT-REBUILD.md) for both installers.
