# Installation (1.0.1)

You need a PS5 that already runs homebrew with ShadowMountPlus, ftpsrv for sending files, and your own Dink Smallwood files. This guide does not cover preparing the console. Tested on one console, firmware 13.60.

## New installation
Use [Setup](../setup_gui/README.md). It sends:

| What | Where |
| --- | --- |
| the app | `<drive>/homebrew/PPSA89215` |
| or the app as one file | `<drive>/PPSA89215.ffpkg` |
| game files, saves, D-Mods, settings | `<drive>/freedink` |

`<drive>` is `/data` (internal), `/mnt/ext1` (M.2) or `/mnt/usb0` to `/mnt/usb7`.

Then start GNU FreeDink. The first start checks and unpacks the game files; press Cross when it is done.

If the game says that it found no game files, send them with Setup. The screen notices them by itself.

## Enhanced graphics
Optional. See [HD_ART.md](HD_ART.md). The files go to `<drive>/freedink/hd`.

## From a store
A store installs only the app. Run Setup with **Game files only (app installed from a store)**.

## Which drive is used
The game looks on internal storage first, then M.2, then USB, and uses the first drive with game files. Saves stay on that drive. The app itself may be on another drive.

## Updating from an earlier version
1. Close FreeDink. Make a copy of your saves: `<drive>/freedink/dink/saves`, `dmod-saves`, and any `save*.dat` in `<drive>/freedink/dink`.
2. Replace only the app: unzip `FreeDink-PS5-v1.0.1.zip` and send its `PPSA89215` folder over `<drive>/homebrew/PPSA89215`. If you used the FFPKG, remove the old `PPSA89215.ffpkg` first.

Game files, saves and D-Mods stay as they are. Do not install the app twice: ShadowMountPlus handles one copy per title ID.

Sending game files again with Setup is possible only from the same edition. The Windows and Linux editions of Dink Smallwood HD differ in many files, so Setup refuses to mix them. Your saves are not touched by this.
