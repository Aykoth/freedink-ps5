# Installation

Requires a PS5 environment already capable of launching native homebrew application folders with ShadowMountPlus. This guide assumes that environment is configured; it does not provide exploit setup. Firmware compatibility beyond the tested console is unverified.

Use [Setup](../setup_gui/README.md) or [build manually](BUILDING.md). Close FreeDink and back up your saves before deploying an update.

1. With Setup, transfer the generated `homebrew/PPSA89215` folder to `/data/homebrew/PPSA89215` and the generated `freedink` folder to `/data/freedink`. The manual build places the application in `dist/PPSA89215`.
2. Keep `eboot.bin`, `sce_module/libc.prx` and `sce_sys` together. Preserve `/data/freedink/dink/saves`. See [game asset preparation](GAME_ASSETS.md) for the campaign layout.
3. Mount and launch the application folder with ShadowMountPlus. Keep verification files and logs on your computer.

Controls: Cross attack/confirm, Square talk, Circle magic, Triangle inventory, Options menu, analog stick or D-pad movement. Optional keyboard support is disabled in RC2. The output is 1920x1080 software-rendered. RC3 supports directory and single-file FFPKG installations.

## RC3 installation formats

Choose the target storage and application format independently in Setup. Directory installs use `<mount>/homebrew/PPSA89215`; FFPKG installs use `<mount>/PPSA89215.ffpkg`. Both keep all game assets, settings and saves under `<mount>/freedink`. The internal mount is `/data`, M.2 is `/mnt/ext1`, and USB mounts are `/mnt/usb0` through `/mnt/usb7`. Build specifically for the chosen mount.

FFPKG generation uses bundled UFS2Tool and an existing compatible .NET 10 runtime or a private runtime downloaded from Microsoft and verified against official SHA-512 metadata. Directory builds do not require .NET. Windows Setup uses a dedicated WSL2 Ubuntu builder, including ICU. Keep the verification directory on your computer. Do not mount two applications with the same title ID simultaneously.

### Storage capacity

The tested PS5 FTP server does not advertise a free-space query. Setup reports the conservative total staged transfer size before deployment. Ensure sufficient additional space for campaign extraction; existing installations and saves are preserved.
