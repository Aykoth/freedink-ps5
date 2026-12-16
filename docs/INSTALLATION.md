# Installation

Requires a PS5 environment already capable of launching native homebrew application folders with ShadowMountPlus. This guide assumes that environment is configured; it does not provide exploit setup. Firmware compatibility beyond the tested console is unverified.

Use [Setup](../setup_gui/README.md) or [build manually](BUILDING.md). Close FreeDink and back up your saves before deploying an update.

1. With Setup, transfer the generated `homebrew/PPSA89215` folder to `/data/homebrew/PPSA89215` and the generated `freedink` folder to `/data/freedink`. The manual build places the application in `dist/PPSA89215`.
2. Keep `eboot.bin`, `sce_module/libc.prx` and `sce_sys` together. Preserve `/data/freedink/dink/saves`. See [game asset preparation](GAME_ASSETS.md) for the campaign layout.
3. Mount and launch the application folder with ShadowMountPlus. Keep verification files and logs on your computer.

Controls: Cross attack/confirm, Square talk, Circle magic, Triangle inventory, Options menu, analog stick or D-pad movement. Optional keyboard support is disabled in RC2. The output is 1920x1080 software-rendered. Single-file FFPKG support is planned for RC3.
