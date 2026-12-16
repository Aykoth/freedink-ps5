# FreeDink PS5 Setup — RC3 development

Setup builds a native PS5 application using your own Dink Smallwood data and artwork. HD is recommended; classic 1.08 is retained as a compatibility target. No campaign or personal artwork is supplied.

## HD installation discovery in RC3

This feature is available in the development sources. The published RC2 installers still expect the `dink` directory.

Select the installation folder containing `dink`, `interface` and `audio`. Setup uses the campaign under `dink` and offers **Include HD interface files** when it recognizes the HD campaign and finds supported files. The option starts unchecked and resets on source changes. Select `dink` directly for a campaign-only build. Setup never scans the parent of a selected campaign.

The optional import accepts up to 18 named files from the [resource list](hd_resources.py). It checks the packed texture and font containers and WAV audio, then stages the original files under `freedink/hd`. Missing optional files are skipped. Invalid selected files stop the build. Advertising, installers, D-Mod folders and personal files outside the campaign are excluded. The campaign ZIP, asset identity and save directory stay separate.

This step prepares resources for future rendering and playback. The in-game UI is unchanged. To test locally without building a PS5 executable or contacting a console, run this from the repository root with a new output directory.

```sh
python3 setup_gui/assets.py "/path/to/DinkSmallwoodHD" "/path/to/output/freedink" --hd-interface
```

The same option is available in `setup_gui/workflow.py`. The RC2 packaging scripts remain pinned to their released sources.

## RC2 host requirements

- Windows x86-64: use the EXE; WSL 2 must be available and enabled. The [online installer](windows/README.md) requires the x64 Visual C++ runtime and downloads a verified builder image on the first build.
- Linux x86-64: use the AppImage on a compatible Linux system with Python 3.14. Qt and Pillow are bundled; the Python interpreter is not. Run `chmod +x FreeDink-PS5-Setup*.AppImage` before launching. If FUSE is unavailable, use `--appimage-extract-and-run`.
- Internet access for dependency provisioning where required, sufficient free disk space, and a PS5 already configured for native homebrew with ShadowMountPlus.

## Build and deploy with RC2

1. Select the campaign `dink` directory containing `dink.ini`, graphics, story and map data. Do not mix editions.
2. Select your own icon and background images (PNG, JPEG or WebP). Setup converts these to PS5 artwork formats.
3. Select a dedicated local output directory and build. The default compressed asset archive is extracted by the game on first launch.
4. Close FreeDink on the PS5 and back up saves. Start ftpsrv, enter the console address and port, and connect using Setup. Internal SSD deployment is supported; external storage is not validated.
5. Transfer the generated package using Setup or follow the manual console installation guide. Mount the application with ShadowMountPlus and launch it.

The output contains `homebrew/PPSA89215` and `freedink`, with verification references kept locally. The console uses `/data/homebrew/PPSA89215` and `/data/freedink`; saves remain under `/data/freedink/dink/saves`. Do not overwrite an existing campaign with a different asset edition. Setup rejects conflicting managed asset sets; back up saves before arranging a clean edition change.

## Validation and limitations

Both installer workers completed end-to-end HD builds and produced identical native executables. The final executable passed nine console regression tests. Extended HD gameplay reached the purple Bonkas dungeon without reported gameplay or audio breakage. Fresh-host coverage, full campaign completion and D-Mod compatibility are not certified.

For Linux development, run `python3 setup_gui/gui.py` with PyQt6 and Pillow installed. See `make_appimage.sh` for the committed-source packaging process. See [rebuild instructions](../docs/QT-REBUILD.md) for both installers.


## Local D-Mod import (RC3 development)

The standalone development tool accepts a player-supplied extracted D-Mod
folder or a DFArc-style tar archive (including bzip2-compressed .dmod files).
Run these commands from setup_gui, selecting a separate local data directory
that already exists:

```sh
python3 dmod_import.py import --help
python3 dmod_import.py list --help
python3 dmod_import.py verify --help
```

The importer creates a managed dmods/<id> installation and a versioned
manifest. Existing installs are never overwritten, save files and runtime
state are excluded, and unsupported archives are rejected. This is a
host development tool, not yet a replacement for the in-game browser.
No D-Mod assets or personal artwork are included.
