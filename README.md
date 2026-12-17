# GNU FreeDink — PS5 Native Port

![Platform](https://img.shields.io/badge/Platform-PS5-003791) ![v0.8.0 Beta](https://img.shields.io/badge/v0.8.0-Beta-238636) ![License](https://img.shields.io/badge/License-GPL--3.0-blue) ![Assets](https://img.shields.io/badge/Assets-BYOA-orange) ![Title ID](https://img.shields.io/badge/Title%20ID-PPSA89215-8957e5)

Native PlayStation 5 port of the GNU FreeDink engine for Dink Smallwood. No emulator required. HD-first asset compatibility, DualSense input and ShadowMountPlus directory and FFPKG deployment.

**[Quick start](#quick-start) · [Compatibility](#beta-hardware-validation) · [Architecture](#native-port-architecture) · [Build from source](#step-by-step-build-guide) · [Roadmap](#roadmap-to-v100) · [Contribute](#contributing)**

> Bring your own game assets and artwork. No original campaign data, personal artwork, firmware or console keys are distributed. This is an independent, unofficial native engine port, not a static recompilation.

## Quick start

| Host | v0.8.0 Beta Setup | Requirements |
| --- | --- | --- |
| Windows x86-64 | [Online EXE · 37.4 MB](https://github.com/Aykoth/freedink-ps5/releases/download/v0.8.0/FreeDink-PS5-Setup-v0.8.0-Windows-x64.exe) | WSL 2 enabled and Visual C++ x64 runtime |
| Linux x86-64 | [AppImage · 40.1 MB](https://github.com/Aykoth/freedink-ps5/releases/download/v0.8.0/FreeDink-PS5-Setup-v0.8.0-x86_64.AppImage) | Python 3.14 and compatible desktop libraries |

1. Obtain your own Dink Smallwood HD or classic campaign files.
2. Select the campaign folder, your own icon and background, an output directory, target storage and directory or FFPKG format in Setup.
3. Build the application, then connect to your PS5 using ftpsrv.
4. Close any running FreeDink instance, preserve saves, deploy and launch through ShadowMountPlus.

See the [Setup guide](setup_gui/README.md) and [console installation guide](docs/INSTALLATION.md). The [v0.8.0 Beta release](https://github.com/Aykoth/freedink-ps5/releases/tag/v0.8.0) includes [checksums](https://github.com/Aykoth/freedink-ps5/releases/download/v0.8.0/SHA256SUMS.txt), [third-party notices](https://github.com/Aykoth/freedink-ps5/releases/download/v0.8.0/FreeDink-PS5-v0.8.0-Third-Party-Notices.zip) and source archives.

## Features and compatibility

| Feature | v0.8.0 Beta status |
| --- | --- |
| Native PS5 gameplay with HD and original FreeDink assets | Hardware tested; complete playthroughs pending |
| HD title, pause and save menus; RTTEX/RTFONT | Implemented and tested |
| DualSense remapping and independent audio controls | Persistent; hardware tested |
| Continue, campaign switching and isolated saves | Hardware tested |
| Dink Network catalog, HTTPS downloads and offline D-Mod installation | Hardware tested |
| Managed D-Mod removal and reinstall preserving saves | Hardware tested |
| Internal SSD, M.2 and USB0 | Hardware tested |
| USB1–7 | Implemented; individual ports untested |
| Directory and UFS2 FFPKG generation | Hardware tested |
| Windows and Linux Setup, automatic CA and .NET provisioning | Implemented; candidate workflows validated |

## Beta hardware validation

Setup regression: 59/59; controller checks: 27/27; internal, M.2 and USB0 storage checks: 6/6 each. Native shutdown validated on firmware 13.60. Full-feature source, Windows and Linux candidate workflows produced the same internal executable SHA-256 `d81eb2fa1c35b4d22ad5495940d09f330c645d4e3f595f78d5033560cacd3b40`. Whole FFPKG byte reproducibility is not claimed. The published installers preserve the validated RC3 build identity; internal labels may still say RC3.

**Community testing is welcome**, especially complete original campaign playthroughs with both asset editions. Report bugs, crashes and progression blockers through [GitHub Issues](https://github.com/Aykoth/freedink-ps5/issues). Ogg decoding, broad D-Mod compatibility and full campaign certification remain open.

[Technical changelog](https://github.com/Aykoth/freedink-ps5/releases/download/v0.8.0/TECHNICAL-CHANGELOG.md) · [Hardware acceptance](https://github.com/Aykoth/freedink-ps5/releases/download/v0.8.0/RC3-ACCEPTANCE.md) · [Source archive](https://github.com/Aykoth/freedink-ps5/releases/download/v0.8.0/FreeDink-PS5-v0.8.0-Source.tar.gz)

## Setup installers

Choose one installer from the table above. The first build requires internet access. The [Windows installer](setup_gui/windows/README.md) downloads and verifies Ubuntu Base, then creates a dedicated WSL 2 builder. Linux users can run the AppImage with `--appimage-extract-and-run` if FUSE is unavailable. See [Setup instructions](setup_gui/README.md) or [rebuild the installers](docs/QT-REBUILD.md).

---

## Native port architecture

```mermaid
flowchart TD
    A[GNU FreeDink engine] --> B[PS5 engine adaptations]
    B --> C[SDL2 video, audio and input]
    B --> D[Native startup and allocator]
    C --> E[PS5 system libraries]
    D --> E
    F[User-supplied game assets] --> B
    B --> G[Persistent saves and diagnostics]
```

The existing CMake build is retained. PS5-specific engine overrides and runtime components live in `platform/ps5/`, keeping the native application path separate from diagnostic experiments. Key work includes native application startup, ELF conversion and signing, allocator fallback, case-aware asset resolution, audio lifecycle fixes, software surface handling, controller navigation and buffered save I/O.

See [architecture](docs/ARCHITECTURE.md) for implementation details.

---

## Required game assets

Supply a lawful copy of Dink Smallwood data. Dink Smallwood HD is recommended for v0.8.0 Beta; original version 1.08 remains a compatibility target. An authorized distribution is linked from the [original publisher](https://www.rtsoft.com/wiki/doku.php?id=dink).

The console data layout is:

```text
/data/freedink/
├── dink/
│   ├── graphics/
│   ├── tiles/
│   ├── story/
│   ├── sound/
│   ├── dink.ini
│   ├── ...                  # Original map and hardness data
│   └── saves/               # Writable; preserve existing saves
├── LiberationSans-Regular.ttf
└── timidity/
    ├── timidity.cfg
    ├── Tone_000/
    └── Drum_000/
```

Directory names above are illustrative; preserve original asset names and case. Copy the contents of the original `dink` folder directly into `/data/freedink/dink`, without another nested `dink` directory. The font is an upstream engine resource. MIDI playback requires a separately obtained compatible patch set (tested with FreePats) and a configuration referencing its console paths.

See [game asset preparation](docs/GAME_ASSETS.md). Setup automates supported asset preparation and configuration; HD interface resource import is supported.

---

## Step-by-step build guide

### Prerequisites (Linux x86-64)

- Git, CMake (minimum 3.16; tested 4.2.3), Make, Ninja, Python 3, pkg-config and SHA-256 tools.
- C/C++ host compiler with C++20 support for the reference converter.
- PS5 Payload SDK at `/opt/ps5-payload-sdk` (override with `PS5_PAYLOAD_SDK`). Tested target Clang 21.1.8.
- PS5 target libraries: SDL2 2.30.12, SDL2_image 2.8.2, SDL2_mixer 2.8.0, SDL2_ttf 2.22.0, SDL2_gfx 1.0.2 and their dependencies; see [full dependency list](docs/BUILDING.md).

### 1. Clone the source and native tooling reference

```bash
git clone https://github.com/Aykoth/freedink-ps5.git
git clone https://github.com/kvaps/syobon-action-ps5.git syobon-reference
cd syobon-reference
git checkout 946936228f626412be6e962f563b10544cffe2be
git apply ../freedink-ps5/platform/ps5/patches/syobon-weak-imports.patch
```

Prepare the reference host dependencies according to its documentation (including zlib), then build its tools and runtime:

```bash
bash tools/build-host-tools.sh
make libc
(cd runtime && sha256sum --check --strict libc.prx.sha256)
```

The complete SDK and reference dependency bootstrap has not yet been independently reproduced on a fresh host.

### 2. Compile and sign the native application

```bash
cd ../freedink-ps5
JOBS=4 bash packaging/ps5/build-native.sh
```

Output: `build/rc1-clean/eboot.bin`. The script compiles the engine, converts the ELF, signs the application and checks integrity. Game data is not needed to compile.

### 3. Assemble the PS5 application folder

Provide authorized local artwork (`icon0.png`, `pic0.dds`, `pic1.dds`), then run:

```bash
FREEDINK_ARTWORK=/path/to/artwork bash packaging/ps5/package.sh
```

Output:

```text
dist/PPSA89215/
├── eboot.bin
├── sce_module/
│   └── libc.prx
└── sce_sys/
    ├── param.json
    ├── icon0.png
    ├── pic0.dds
    └── pic1.dds
```

Packaging was validated from a fresh checkout with the existing runtime and locally supplied artwork. The script replaces its existing output folder; back up any custom files first.

---

## Installation on PS5

Requires a PS5 environment already configured to launch native homebrew using ShadowMountPlus. Transfer the assembled `PPSA89215` folder to `/data/homebrew/`, prepare the separate `/data/freedink/` asset tree, and mount/launch the application with ShadowMountPlus. Close the game before updating its executable and back up saves first.

| Deployment mode | Status |
| --- | --- |
| Loose application folder | Verified on real hardware |
| Single-file FFPKG (UFS2) | Verified on real hardware |
| External storage | M.2 and USB0 verified; USB1–7 implemented |

Setup can also generate and deploy an FFPKG, with writable game data at `/mnt/ext1/freedink` or `/mnt/usb0/freedink` on the selected external drive. See [installation](docs/INSTALLATION.md).

## DualSense controls

| Input | Action |
| --- | --- |
| Left analog stick / D-pad | Move / navigate |
| Cross | Attack / confirm |
| Square | Talk |
| Circle | Magic |
| Triangle | Inventory |
| Options | Menu |
| Touchpad | Map |

Controller mappings can be customized in Gamepad options. Keyboard support remains disabled.

## Diagnostics & bug reports

Runtime logs are stored in the selected game data root (for example `/data/freedink/`): `startup.log`, `debug.log`, `audio.log`, `memory-performance.log`. When reporting an issue, include the version, reproduction steps, campaign area and relevant sanitized log excerpts. Do not share personal saves, game files or private network details.

Known limitations include script-null warnings, repeated large mappings and incomplete extended-campaign coverage. See [known issues](docs/KNOWN_ISSUES.md).

---

## Roadmap to v1.0.0

- **v0.8.0 Beta (published):** HD interface, configurable controls, independent audio and saves, integrated D-Mod management, storage-aware Setup, FFPKG and clean shutdown.
- **v0.9.0 (planned):** complete campaign playthroughs with original and HD assets; address community-reported compatibility issues.
- **v1.0.0 (planned):** stable release after validation and regression review.

Further work: extended DinkC and D-Mod compatibility, true color, quick save/load, additional bindings, widescreen, startup optimization, audio decoder improvements and catalog search/sort. These are development goals, not guaranteed release features.

## Contributing

Community contributions are welcome through GitHub issues and pull requests. Describe reproduction steps, asset edition and firmware when relevant. Keep patches focused and include tests where practical. Do not submit proprietary campaign files, personal artwork, saves, credentials or private logs.

## Repository layout

The upstream GNU FreeDink source and build infrastructure are retained to preserve portability and history. PS5-specific changes are isolated from the original engine wherever practical.

| Directory | Purpose |
| --- | --- |
| `platform/ps5/` | Native PS5 engine overrides, runtime, linker configuration and tests |
| `packaging/ps5/` | Native build and application packaging scripts and metadata template |
| `ps5_stubs/` | Platform compatibility headers and source shims |
| `setup_gui/` | Desktop Setup application, asset validation, provisioning and FTP deployment |
| `docs/` | PS5 port documentation |
| `src/`, `share/`, `gnulib/`, `po/` | Upstream engine, resources, portability and translations |
| `doc/` | Historical upstream technical documentation |
| `android/`, `debian/`, `nsis/`, `autobuild/`, `contrib/` | Retained upstream platform and build infrastructure |

The root `README` is the original upstream documentation, retained because legacy build and distribution scripts reference it. This `README.md` is the entry point for the PS5 port. The two PS5 directories serve different purposes and are not duplicate copies.

## Technical documentation

| Guide | Details |
| --- | --- |
| [Building](docs/BUILDING.md) | Toolchain and dependencies |
| [Installation](docs/INSTALLATION.md) | Console setup |
| [Game assets](docs/GAME_ASSETS.md) | BYOA and MIDI resources |
| [Architecture](docs/ARCHITECTURE.md) | Native runtime and engine changes |
| [Testing](docs/TESTING.md) | Regression and reproducibility |
| [Known issues](docs/KNOWN_ISSUES.md) | Troubleshooting |
| [Roadmap](docs/ROADMAP.md) | Future development |
| [Changelog](CHANGELOG.md) | Version history |

## Credits, attribution & license

This project is developed with AI assistance under human direction, review and real-hardware testing.

- **Aykoth** — PS5 port maintainer, project direction and console testing.
- **ChatGPT (OpenAI)** — AI-assisted engineering, debugging, build tooling and technical documentation.
- **GNU FreeDink contributors** — original engine; see [AUTHORS](AUTHORS).
- **Syobon Action PS5 reference and Ghostknight FreeDink contributors** — native tooling and relevant engine fixes; see [third-party notices](THIRD_PARTY_NOTICES.md).

See [COPYING](COPYING) for GPL terms and [third-party notices](THIRD_PARTY_NOTICES.md) for component attribution. Original game data and external artwork are not included. This is an unofficial project, not affiliated with Sony or RTsoft.

Additional attribution: [Credits](CREDITS.md) and [NOTICE](NOTICE).
