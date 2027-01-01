# GNU FreeDink for PS5

![Platform](https://img.shields.io/badge/Platform-PS5-003791) ![Version](https://img.shields.io/badge/Version-1.0.1-238636) ![License](https://img.shields.io/badge/License-GPL--3.0-blue) ![Assets](https://img.shields.io/badge/Assets-BYOA-orange) ![Title ID](https://img.shields.io/badge/Title%20ID-PPSA89215-8957e5)

Native PlayStation 5 port of GNU FreeDink, the free engine for Dink Smallwood. No emulator.

> **You need your own Dink Smallwood files.** They are not included and not offered here. Dink Smallwood HD is recommended; it brings the HD menus. This is an unofficial project, not affiliated with Sony or RTsoft.

> **The project is finished; from now on there will only be bug fixes.** The whole game was played on one PS5 in 4K with Enhanced graphics. Other setups are untested, so testers are welcome: please report in [Issues](https://github.com/Aykoth/freedink-ps5/issues), and keep a copy of your saves.

## Install
1. Download FreeDink PS5 Setup from the [releases page](https://github.com/Aykoth/freedink-ps5/releases): the EXE for Windows, the AppImage for Linux.
2. Choose your Dink Smallwood folder and an output folder, then press **Prepare FreeDink for PS5**.
3. Let Setup send the result to the PS5, or copy it yourself.
4. Start GNU FreeDink. The first start unpacks the game files; press Cross when it is done.

Installed from a store? Choose **Game files only** in Setup. Updating? See the [installation guide](docs/INSTALLATION.md).

The PS5 must already be able to run homebrew, with ShadowMountPlus and ftpsrv.

## What it does
- Optional enhanced graphics at four times the original size, made from your own files with [FreeDink HD Art](docs/HD_ART.md)
- Widescreen with the land beside the screen, or the original 4:3; draws in 4K when the PS5 sends 4K
- Quick save and quick load
- Original campaign and Mystery Island, with the HD menus of Dink Smallwood HD
- Add-on quests (D-Mods): browse and install them on the console, each with its own saves
- Original MIDI instruments, made on the console from your own HD files
- GPU-accelerated picture through OpenGL
- True color option for D-Mods that need it
- Optional cheats: invincibility, instant magic, infinite gold, more experience
- DualSense with changeable buttons, touchpad map; add-ons that use extra keys get L1, R1, L2 and R2
- **Report a Problem** in the pause menu saves a file for a bug report
- One app for internal storage, M.2 and USB

## Controls
| Input | Action |
| --- | --- |
| Left stick / D-pad | Move |
| Cross | Attack, confirm |
| Square | Talk |
| Circle | Magic, cancel |
| Triangle | Inventory |
| Options | Pause menu |
| Touchpad | Map |
| L3, held | Quick save |
| R3, held | Quick load |
| L1, R1, L2, R2 | Extra keys of add-ons (see the pause menu) |

## Guides
| | |
| --- | --- |
| [Installation](docs/INSTALLATION.md) | storage, updating, stores |
| [Setup program](setup_gui/README.md) | what each choice does |
| [Enhanced graphics](docs/HD_ART.md) | making and sending them |
| [Game files](docs/GAME_ASSETS.md) | which files are needed and what is kept |
| [Known issues](docs/KNOWN_ISSUES.md) | limits, and what to send with a report |
| [Building](docs/BUILDING.md) | from the source package |
| [How it works](docs/HOW_IT_WORKS.md) | the parts, and the folders on the console |
| [Fixes](docs/FIXES.md), [build history](docs/BUILD_HISTORY.md) | faults and their causes, every build with its result |
| [Reporting a problem](docs/REPORTS.md) | the report file, and what is in it |
| [All documents](docs/README.md) | with those for earlier versions |
| [Changelog](CHANGELOG.md) | version history |

## Contributing
Reports and pull requests are welcome. Please do not attach game files, saves, addresses or passwords.

The engine's original layout is kept. PS5 code is in `platform/ps5/`, the Setup program in `setup_gui/`. The root `README` is the original one of GNU FreeDink.

## Credits and licence
GNU FreeDink and this port are free software under the GNU GPL, version 3 or later: [COPYING](COPYING), [AUTHORS](AUTHORS), [NOTICE](NOTICE), [third-party notices](THIRD_PARTY_NOTICES.md), [credits](CREDITS.md).

- **Aykoth**: maintainer, direction and testing on the PS5
- **ChatGPT (OpenAI)** and **Claude (Anthropic)**: AI-assisted engineering and documentation
- **GNU FreeDink contributors**: the engine
- **BlackBearReloaded**: ps5-opengl and the PS5 app template; **John Törnblom**: PS5 payload SDK
- **Syobon Action PS5** and **Ghostknight FreeDink** contributors: earlier tooling and engine fixes
