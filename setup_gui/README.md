# FreeDink PS5 Setup — RC3 development

Setup builds a native PS5 application using your own Dink Smallwood data and artwork. HD is recommended; classic 1.08 is retained as a compatibility target. No campaign or personal artwork is supplied.

## HD installation discovery in RC3

This feature is available in the development sources. The published RC2 installers still expect the `dink` directory.

Select the installation folder containing `dink`, `interface` and `audio`. Setup uses the campaign under `dink` and offers **Include HD interface files** when it recognizes the HD campaign and finds supported files. The option is selected automatically when compatible HD resources are detected; you can disable it for a campaign-only build. Select `dink` directly for a campaign-only build. Setup never scans the parent of a selected campaign.

The optional import accepts up to 22 named files from the [resource list](hd_resources.py). It checks the packed texture and font containers and WAV audio, then stages the original files under `freedink/hd`. Missing optional files are skipped. Invalid selected files stop the build. Advertising, installers, D-Mod folders and personal files outside the campaign are excluded. The campaign ZIP, asset identity and save directory stay separate.

This enables the HD interface, campaign selector and online D-Mod features. To test locally without building a PS5 executable or contacting a console, run this from the repository root with a new output directory.

```sh
python3 setup_gui/assets.py "/path/to/DinkSmallwoodHD" "/path/to/output/freedink" --hd-interface
```

The same option is available in `setup_gui/workflow.py`. The RC2 packaging scripts remain pinned to their released sources.

## RC3 host requirements

- Windows x86-64: use the EXE; WSL 2 must be available and enabled. The [online installer](windows/README.md) requires the x64 Visual C++ runtime and downloads a verified builder image on the first build.
- Linux x86-64: use the AppImage on a compatible Linux system with Python 3.14. Qt and Pillow are bundled; the Python interpreter is not. Run `chmod +x FreeDink-PS5-Setup*.AppImage` before launching. If FUSE is unavailable, use `--appimage-extract-and-run`.
- Internet access for dependency provisioning where required, sufficient free disk space, and a PS5 already configured for native homebrew with ShadowMountPlus.

## Build and deploy with RC3

1. Select the campaign `dink` directory containing `dink.ini`, graphics, story and map data. Do not mix editions.
2. Select your own icon and background images (PNG, JPEG or WebP). Setup converts these to PS5 artwork formats.
3. Select a dedicated local output directory and build. The default compressed asset archive is extracted by the game on first launch.
4. Close FreeDink on the PS5 and back up saves. Start ftpsrv, enter the console address and port, and connect using Setup. Internal SSD, M.2 and USB0 deployment have passed hardware tests; USB1–7 are implemented but not individually tested.
5. Transfer the generated package using Setup or follow the manual console installation guide. Mount the application with ShadowMountPlus and launch it.

The output contains `homebrew/PPSA89215` and `freedink`, with verification references kept locally. The console uses `/data/homebrew/PPSA89215` and `/data/freedink`; saves remain under `/data/freedink/dink/saves`. Do not overwrite an existing campaign with a different asset edition. Setup rejects conflicting managed asset sets; back up saves before arranging a clean edition change.

## Selecting PS5 storage (RC3 development)

The Setup storage selector applies to the executable, the application folder
and every game resource. The default is unchanged (`/data`). Choose M.2
(`/mnt/ext1`) or USB 0–7 (`/mnt/usb0` through `/mnt/usb7`) only when that device
is accessible through ftpsrv. The corresponding layout is:

- `<mount>/homebrew/PPSA89215` — mount this application with ShadowMountPlus.
- `<mount>/freedink/dink` — base campaign and its `saves` directory.
- `<mount>/freedink/dmods`, `dmod-saves`, `incoming` — independent D-Mod
  installations, saves and local archives.
- `<mount>/freedink/hd`, `timidity`, CA bundle and settings — all use the same target.

Each native build is explicitly bound to its selected mount. Do not move
an executable built for one storage target to another and expect its data
root to change. Rebuild for the other target, or use Setup to generate a
separate output. Manual transfers go to the chosen mount; keep the local
`.verification/storage.txt` and reference ELF with the generated output.
Automatic FTP transfer rejects mismatches, missing mount directories and
read-only mount placeholders. FTP access alone is not proof that the device
is natively usable by a mounted game. A missing installation does not fall
back to the internal campaign. Saves/settings are not migrated; back up
existing saves before making manual changes. Do not disconnect a drive
while FreeDink is running.

The CLI equivalent is `python3 setup_gui/workflow.py --storage /mnt/usb0 ...`;
direct native builders can instead set `FREEDINK_STORAGE=/mnt/usb0` when
running `packaging/ps5/build-native.sh`. Setup generates the matching MIDI
patch configuration automatically. When changing targets, mount the matching
application folder rather than the previous copy with the same title ID.

The RC3 external storage implementation has passed host tests and native
compilation. M.2 (/mnt/ext1) and USB0 (/mnt/usb0) each passed six PS5
hardware tests, including asset extraction, gameplay, persistent saves,
D-Mod installation and launch, and clean exit. USB1–7 support the same
implementation but have not been individually tested. ShadowMountPlus cannot
mount two copies with the same title ID simultaneously; select one
production installation at a time. Private development test copies can
use temporary distinct IDs, while the published package stays PPSA89215.
Published RC2 installers remain internal-only.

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

## Application format

Select Directory (default) or FFPKG independently of the storage selector. FFPKG places `PPSA89215.ffpkg` at the selected mount root, with game data in the same `freedink` directory used by directory installs. Setup bundles UFS2Tool and provisions .NET 10 from Microsoft when needed, verifying the download and caching the private runtime. Windows provisioning includes ICU. The CLI accepts `--format directory` or `--format ffpkg`.
