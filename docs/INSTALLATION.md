# Installation

Requires a PS5 environment already capable of launching native homebrew application folders with ShadowMountPlus. This guide assumes that environment is configured; it does not provide exploit setup. Firmware compatibility beyond the tested console is unverified.

Build the application folder using BUILDING.md. Close FreeDink before replacing its executable. Transfer dist/PPSA89215 to the homebrew application location (tested /data/homebrew/PPSA89215), retaining eboot.bin, sce_module/libc.prx and sce_sys metadata/artwork. Mount/launch the folder using ShadowMountPlus. Supply game data as described in GAME_ASSETS.md. Back up saves first. Do not transfer diagnostic logs or personal data.

Controls: Cross attack/confirm, Square talk, Circle magic, Triangle inventory, Options menu, analog stick or D-pad movement. Optional keyboard support is disabled in RC1. The output is 1920x1080 software-rendered. FFPKG/UFS2 single-file installation is planned, not available in RC1.
