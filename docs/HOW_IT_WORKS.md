# How it works (1.0.1)

## The parts
| Part | Where |
| --- | --- |
| Game engine | GNU FreeDink, in `src/`. The PS5 version replaces some of its files with those in `platform/ps5/engine/`. |
| Start, memory, storage | `platform/ps5/runtime/` |
| Add-on browser and installer | `platform/ps5/online/`: libcurl with checked HTTPS, libarchive |
| Picture | SDL 2 on OpenGL. The original picture is drawn by the CPU and shown by the GPU; the enhanced one is drawn by the GPU. |
| Music | Recordings first, then MIDI through FluidSynth with the original instruments. These are made on the first start from the player's own HD files. |
| Setup | `setup_gui/`, for Windows and Linux. It prepares the player's files and sends them with the ready-made app. |
| FreeDink HD Art | `hd-art-tool/`. It enlarges the player's own pictures with Real-ESRGAN. |

## On the console
Everything except the app is in `<drive>/freedink`. The game looks on internal storage, then M.2, then USB, and uses the first drive with game files.

| Folder or file | Contents |
| --- | --- |
| `dink` | the main game; saves in `dink/saves` |
| `dmods` | installed add-ons |
| `dmod-saves` | saves of add-ons; they stay when an add-on is removed |
| `hd` | HD menus and the enhanced graphics |
| `reports` | [problem reports](REPORTS.md) |
| `*.cfg` | settings |
| `graphics.log` | speed, slow moments with their cause, memory, errors |
| `audio.log`, `debug.log`, `startup.log` | music and sounds, engine messages, start |

## Enhanced graphics
- Each pack holds pictures at four times the original size. A picture without an enhanced version shows the original.
- Packs are separate for the main game, the menus and each add-on, so an add-on only adds what is its own.
- Ground and sprites of the neighbouring screens are prepared ahead. That keeps changes of screen short.

## Widescreen
The sides show the neighbouring screens, without people and animals. A neighbour counts only when its ground continues across the edge. Where none fits, the land goes on outdoors; indoors there is stone.

## What the PS5 needed
- **Every signed-in user has a controller of their own.** The game listens to all of them.
- **Large memory blocks are kept and used again.** Giving one of about 15 MB back to the system took about 0.13 seconds.
- **Some system libraries must not be needed.** A single unused function could make the program depend on a library that an app may not load. `scripts/audit-imports.py` (in the source package) checks every build.
- **Every frame is cleared.** The picture memory does not keep the last frame, so old sides would stay visible.
- **Leaving the game** asks the system to close the app; a normal program end fails.
- **The TV's resolution is not known to the game.** The PS5 reports the same values for a 1080p and a 4K TV.
