# Changelog

## v1.0.1

- The controller works when more than one user is signed in to the PS5. The game follows the controller in use; before, it listened only to the last user's.
- Report a Problem in the pause menu saves the last minute and the state of the game in `<drive>/freedink/reports`.
- After a crash or a freeze, the next start saves a report there.

## v1.0.0

- Enhanced graphics at four times the original size for the game, its menus and add-ons, made from the player's own files by the new program FreeDink HD Art. Options > Graphics: Enhanced or Original.
- The GPU draws sprites and ground at that size.
- Widescreen: the land beside the screen (default), stone sides, or the original 4:3. Options > Screen.
- Output follows the TV: 4K when the PS5 sends 4K, else 1080p. Options > Output can hold it at 1080p.
- Quick save (hold L3) and quick load (hold R3), one per quest.
- Add-ons that use extra keyboard keys get L1, R1, L2 and R2; the pause menu shows and changes them.
- Cheats and quick save also in add-ons with their own pause menu. Cheats go off when another quest is opened.
- The load list looks like the save list; Circle returns to the pause menu.
- A button that closes a menu no longer casts magic or attacks.
- Faster change of screens.

## v0.9.0

- Presentation uses the accelerated OpenGL driver. The game picture itself is still drawn by the CPU; upload, scaling and presentation are accelerated.
- The CPU renderer is gone. If OpenGL cannot start, the reason is in `graphics.log`.
- MIDI music can use the original instruments (FluidSynth 2.4.8) from `/data/freedink/soundfont/dink.sf2`. Without that file, or with a damaged one, music plays as before. `audio.log` names the player (`midi_player=`).
- Duck Island (map music 1016) plays the original `16.mid` instead of the different HD recording `16.ogg`. Everywhere else recordings still win over MIDI.
- The MIDI instruments are made automatically on first start from the player's own Dink HD files. An existing `soundfont/dink.sf2` is never replaced.
- Cheats, in Options and in the pause menu: Invincibility, Instant Magic, Infinite Gold, Experience 2x/5x/10x. Off at every start; saves keep the player's own gold.
- Setup accepts the Flatpak edition of Dink HD, whose files are dated 1970.
- New `/data/freedink/graphics.log`: requested and actual renderer, frame times, errors, heap use.
- The first-run installer screen draws through the same renderer.
- Sound effect fixes since 0.8.0.
- Colors option: Original or True color.
- D-Mods from older packing tools install (298 of 305 tested, 247 before).
- One program finds the game files on internal storage, M.2 or USB; a screen explains what to do without them; first-time setup waits for Cross.
- OpenSSL 3.5.10, curl 8.24.0, libarchive 3.8.12.
- Setup delivers the ready-made app; WSL builder and downloads removed. It leaves out the PC game's "Continue" state.

## v0.1.0-RC1 (internal)

Native PS5 startup, controller and software rendering; original asset layout; buffered saves; MIDI and sound effect fixes; Ghostknight argument and soundbank corrections; expandable memory pool and pool-first routing; clean CMake native build. Initial console regression passed. D-Mods and FFPKG/UFS2 remain planned.
