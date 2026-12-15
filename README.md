# GNU FreeDink — Native PS5 Port

![Platform](https://img.shields.io/badge/Platform-PS5-003791) ![Status](https://img.shields.io/badge/Status-v0.1.0--RC1-orange) ![Engine](https://img.shields.io/badge/FreeDink-109.6-blue) ![Assets](https://img.shields.io/badge/Game%20data-BYOA-green)

Unofficial native PlayStation 5 port of GNU FreeDink, the free software engine for Dink Smallwood. Built for x86-64 PS5 homebrew using SDL2, a native application startup runtime, a custom memory allocation fallback and ShadowMountPlus folder deployment. No emulator is required.

**Bring your own assets (BYOA):** this repository distributes engine source and build tooling, not the original Dink Smallwood campaign, commercial game files or third-party promotional artwork.

This project is developed extensively with AI assistance, under human direction, review and real-hardware testing.

[Hardware status](#verified-hardware-status--performance) · [Game assets](#required-game-assets) · [Build guide](#step-by-step-build-guide) · [Installation](#installation-on-ps5) · [Controls](#dualsense-controls) · [Roadmap](#roadmap)

---

## Verified hardware status & performance

The initial release candidate has been tested on physical PS5 hardware, including gameplay, scene transitions, audio and save/load regression checks.

| Component | Verified RC1 result |
| --- | --- |
| Title ID | `PPSA89215` |
| Content ID | `UP9000-PPSA89215_00-FREEDINKPS500001` |
| Engine | GNU FreeDink 109.6, native x86-64 build |
| Display | 1920 × 1080 output, SDL2 software rendering |
| Input | DualSense movement, combat, dialogue, inventory and menus |
| Campaign | Original 1.08 data; initial gameplay and wizard encounter tested |
| Audio | 48 kHz stereo; WAV effects, MIDI synthesis and OGG support |
| Audio diagnostics | 98 successful loads, 81 effect starts in captured RC1 sessions |
| MIDI load observations | Intro 5–7 ms; sampled gameplay tracks 23–146 ms |
| Memory diagnostics | 1 native heap allocation failure; 876,623 pool hits at final checkpoint |
| Tracked mapped memory | 32.78 MiB peak; 26.84 MiB at final checkpoint (not total process memory) |
| Saves | Original save format; save/load tested on console |
| Deployment | ShadowMountPlus loose application folder |
| Build reproducibility | Byte-identical executable from a fresh Git checkout on prepared host |

> **Testing scope:** all nine initial regression checks passed. No matching fatal kernel errors were observed in the captured RC1 interval. This is not a full campaign certification or an FPS benchmark. Extended sessions, additional firmware versions, D-Mods and keyboard input remain unverified or unsupported.

### Runtime evidence

Selected counters from the final RC1 memory checkpoint (addresses omitted):

```text
mapped=28147712 peak=34373632 blocks=23
heap_fail=1 strdup_fail=0 pool_regions=1
pool_used=15981232 pool_live=6190 pool_hits=876623
```

The allocator uses a 64 MiB fallback pool region with expansion support. The counters describe tracked mappings and pool activity, not total PS5 RAM usage. A native allocation failure was handled by the fallback path during testing.

The console-tested signed executable was reproduced from a fresh checkout without reusing diagnostic objects:

```text
SHA-256: 19944aefe62264e1f1a0dd3d7d42ff1d9d57c1ad4bd573ea05bea2d872ee5a71
Size:    5012593 bytes
SELF:    integrity valid
```

See [testing and diagnostics](docs/TESTING.md) for scope and regression procedure.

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

Supply a lawful copy of Dink Smallwood data. Original version 1.08 was used for RC1 testing. An authorized distribution is linked from the [original publisher](https://www.rtsoft.com/wiki/doku.php?id=dink).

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

See [game asset preparation](docs/GAME_ASSETS.md). A complete automated asset/configuration setup is not yet provided.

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
| Single-file FFPKG (UFS2) | Planned; not available in RC1 |
| External storage discovery | Not verified |

See [installation](docs/INSTALLATION.md).

## DualSense controls

| Input | Action |
| --- | --- |
| Left analog stick / D-pad | Move / navigate |
| Cross | Attack / confirm |
| Square | Talk |
| Circle | Magic |
| Triangle | Inventory |
| Options | Menu |

Keyboard support is disabled in RC1.

## Diagnostics & bug reports

Runtime logs are stored in `/data/freedink/`: `startup.log`, `debug.log`, `audio.log`, `memory-performance.log`. When reporting an issue, include the version, reproduction steps, campaign area and relevant sanitized log excerpts. Do not share personal saves, game files or private network details.

Known limitations include script-null warnings, repeated large mappings and incomplete extended-campaign coverage. See [known issues](docs/KNOWN_ISSUES.md).

---

## Roadmap

- [x] Native application boot and ShadowMountPlus folder deployment
- [x] Original campaign initial regression, audio, controller and save/load
- [x] RC1 clean-checkout reproducibility and folder packaging validation
- [ ] Extended campaign and memory regression
- [ ] Fresh-host dependency bootstrap and asset setup tooling
- [ ] Local D-Mod discovery, selection and independent saves
- [ ] D-Mod compatibility and safe Dink Network download/install
- [ ] ShadowMountPlus FFPKG/UFS2 packaging
- [ ] Optional rendering improvements and 4K output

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

- **Aykoth** — PS5 port maintainer, project direction and console testing.
- **ChatGPT (OpenAI)** — AI-assisted engineering, debugging, build tooling and technical documentation.
- **GNU FreeDink contributors** — original engine; see [AUTHORS](AUTHORS).
- **Syobon Action PS5 reference and Ghostknight FreeDink contributors** — native tooling and relevant engine fixes; see [third-party notices](THIRD_PARTY_NOTICES.md).

See [COPYING](COPYING) for GPL terms and [third-party notices](THIRD_PARTY_NOTICES.md) for component attribution. Original game data and external artwork are not included. This is an unofficial project, not affiliated with Sony or RTsoft.
