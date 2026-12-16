# HD asset compatibility audit (RC2)

Baseline: FreeDink PS5 Setup commit b41f7e3; RTDink reference commit
9bb96cd355387a753d2cce560eeff0c64c1ef674. Compared local original 1.08
data, RTDink reference data, and selected fingerprints from a separate
installed HD copy on Windows. No game files are included in this report.

## Findings

- Dink.dat, Hard.dat and Map.dat match byte-for-byte across all three
  inspected sources. The 849 normalized non-comment Dink.ini lines match
  in order across all three, despite different raw file hashes.
- Case-insensitive inventory comparison of original and reference graphics:
  262 of 264 files match byte-for-byte; only graphics/inter/menu/dir.ff
  and graphics/inter/text-box/dir.ff differ. The corresponding Windows HD
  archives match the reference hashes.
- Both engines read the same basic FF layout: little-endian count and
  17-byte directory records (32-bit offset, 13-byte name).
- Original graphics FFs contain 3447 BMP payloads, all 8-bit.
  Reference HD contains 3446 8-bit BMPs and one 32-bit BMP. Non-BMP
  archive members were not counted as pictures.
- The HD 32-bit member is graphics/inter/text-box/dir.ff, main-02.bmp
  (540x330, BI_RGB, alpha bytes 131 and 255). It supplies sequence 30,
  frame 2, which the choice-dialog renderer uses as a background.
  The current PS5 archive loader explicitly rejects non-8-bit surfaces.
  Its rejection path also fails to close the FF handle and leaves a frame
  hole. This is a confirmed compatibility gap, not a confirmed crash.
  Preserve the original paletted path; investigate correct RGBA compositing
  onto our current indexed/truecolor software surfaces before changing it.
- HD adds 18 OGG music tracks, plus additional sound and MIDI support
  files. The current PS5 music loader already tries OGG replacements for
  MIDI. Verify actual HD music/sound playback, including fallback cases.
- Both engines prefer .d scripts before .c within the same data root.
  Original data has 381 .d scripts; reference HD has 381 .d and 380 .c
  (one different .d filename and 41 shared .d files with changed hashes).
  Windows HD has the same script extension counts. Audit changed scripts
  and runtime commands rather than changing script selection precedence.
- These checks do not establish full gameplay/save compatibility. The
  original and HD installations must each be validated independently.

## Full-heal red heart (release blocker)

The reference HD, original 1.08 and installed Windows HD heart archive
graphics/bonuses/heart/dir.ff all have SHA-256
56340511d40a7ccdc1be4b41da0471ab244f0eeab315f61600871204f9113b21.
All five HEART frames are valid 8-bit BMP payloads. The full-heal script
heart.d is likewise byte-identical across the inspected sources.
It uses sequence 52, initially frame 1, and restores life to maximum.
Dink.ini defines five physical frames and aliases frames 6-8 to 4, 3, 2.
Therefore missing source artwork or HD-only format changes do not explain
the reported invisible sprite. Inspect lazy sequence loading, case
resolution, frame aliases and draw calls in a controlled hardware test.
Do not conflate this with the separate HD 32-bit dialogue image issue.

## Implementation order and acceptance criteria

1. Detect original/HD asset editions and prevent mixing different
   installed asset sets. Preserve saves and never distribute game assets.
   Do a clean HD-only deployment only after backing up saves and obtaining
   the user's confirmation that gameplay is closed.
2. Add a narrowly scoped HD bitmap compatibility fix and test both the
   original palette behavior and HD dialog rendering.
3. Diagnose sequence 52 on hardware; confirm five physical frames,
   three aliases, visible animation and actual full healing.
4. Map DualSense touchpad click to the existing map action, verify no
   regression in controller input, check map open/close on hardware.
5. Verify original and HD on Linux and Windows builders; compare built
   artifacts and test independent gameplay and save/load.

RTDink is a reference for behavior, not a replacement engine or a source
of bundled game files. This audit changed no engine code or PS5 data.

## Targeted packed-alpha implementation

The PS5 archive loader now accepts decoded 32-bit bitmaps, converts them
to RGBA, preserves explicit partial alpha and applies the existing opaque
white/black key policy (except LEFTALIGN). The ordinary 8-bit path is
unchanged. Unsupported depths close the archive handle and terminate the
sequence instead of leaving an uninitialized hole.

Tagged RGBA surfaces use an explicit indexed-color compositing path for
unscaled software blits. It preserves the original destination index for
zero alpha, blends other pixels against the destination palette, and maps
the result to the nearest available palette color. A per-blit cache
avoids repeating palette lookups. Truecolor destinations and ordinary
untagged surfaces use SDL's normal blit. This is not a switch to a
truecolor engine; palette quantization remains, and scaled high-color
sprites / additional bitmap depths are outside this correction.

Host regression test (no game data required):

```sh
c++ -O2 -std=c++11 -Iplatform/ps5/engine \
  platform/ps5/tests/test_packed_sprite_alpha.cpp \
  platform/ps5/engine/packed_sprite_alpha.cpp \
  $(pkg-config --cflags --libs sdl2 SDL2_image) -o /tmp/test-packed-alpha
/tmp/test-packed-alpha
```

An optional path to a locally extracted, user-supplied HD main-02.bmp
checks the actual 540x330 frame. The inspected reference frame yielded
56,346 keyed-transparent, 92,826 partial-alpha, and 29,028 opaque pixels.
Measured host compositing time was about 0.7 ms per blit; hardware
performance and dialogue appearance still require real PS5 validation.

## Heart regression and opt-in hardware trace

Run the host check against a user-supplied data root, on a Linux host with
a C++ compiler and SDL2, SDL2_image and SDL2_gfx development headers:

    platform/ps5/tests/run-heart-sequences.sh /path/to/dink --stress

The optional SDL2_GFX_INCLUDE environment variable can point to a directory
containing SDL2_framerate.h when the host SDL2_gfx development package is
unavailable. The test uses the actual PS5 packed sprite loader, classic
reference palette, RLE setup, case resolver, dink.ini registration, and
live animation advancement, with a headless display adapter and host SDL.
It never copies or modifies the game assets.

The reference HD and GNU FreeDink data passed all 24 logical frame checks,
including 15 distinct packed images, their aliases, frame delays and
nonempty indexed blits. Loading all other active sequences first used
3133/3999 usable sprite slots in both sets. This does not reproduce the
console symptom or validate the PS5 display driver.

Build with `FREEDINK_HEART_TRACE=ON` when invoking
`packaging/ps5/build-native.sh`, or use `--heart-trace` with the
local Setup workflow. The default is OFF, including normal GUI builds.
The diagnostic executable writes a session marker to startup.log. It emits bounded
HEART messages to startup.log, indicating missing graphics, hidden
sprites, clipping, blit failure or successful submission of frames in
sequence 52. A successful submission does not prove a pixel is visible
on the physical display. No trace is emitted in standard builds.
The missing heart remains an RC2 blocker until reproduced and validated
on the console; do not alter game artwork or gameplay merely to conceal it.

## DualSense map input

The pinned PacBrew v0.41.1 SDL2 PS5 joystick backend emits the physical
touchpad click on zero-based raw button 4. The existing default mapping
left it unused. The PS5 engine now maps it to ACTION_MAP, keeping button
5's existing map binding and all other input mappings intact. Older PS5
saves with NOOP in slot 4 are interpreted as Map at polling time, without
rewriting the save or its mapping. Explicit remaps to another action
are preserved; NOOP on this specific PS5 slot now means the map fallback.

The host regression uses SDL virtual joystick input and the actual PS5
check_joystick path to test click/hold/release, repeat click, old saved
mappings, explicit remaps, existing controls, and simultaneous map
buttons. Run `platform/ps5/tests/run-touchpad-map.sh`; SDL2_GFX_INCLUDE
can point to the SDL2_gfx headers if that host package is unavailable.
Physical console input and actual map open/close remain to be verified.

## RC2 console validation: save-machine archive omission

A clean HD installation extracted 1201 files, reached the main menu and
played through the first Bonca. The tester reported improved sound and
graphics; sequence 52's red heart was photographed on screen and the
hardware trace logged successful submissions of frames 1–8. The
full-healing action and touchpad map still need explicit confirmation.

The invisible save machine was not a rendering regression: the asset
packager's component-only save protection mistakenly pruned
graphics/inter/save. Debug logs confirmed sequence 449 was repeatedly
trying to load the missing sprite files. The HD, original and FreeDink
asset sources contain an identical dir.ff with five 120x85 8-bit images.
The only file excluded from the tested HD source was this archive.

The save protection now evaluates the campaign-relative path in Setup
inspection, identity validation, FTP deployment and the native extractor.
Only the legitimate graphics/inter/save component is exempted; real
save files, save directories, D-Mod directories and temporary files
remain protected, including nested paths. The revised HD and classic
packages contain 1202 and 797 files respectively. For the specific
previous HD test install, the repair adds exactly the previously omitted
dir.ff without changing any prior manifest entry, and updates the
installed archive/manifest. Other differing asset manifests must still
be rejected rather than merged.

The tester subsequently confirmed on PS5 that the restored save machine
is displayed properly. Saving/loading behavior remains a separate gameplay
validation item. All seven existing save files were hash-verified unchanged
during the targeted repair.

## RC2 hardware follow-up

The tester confirmed that heart healing works and the DualSense touchpad
map works as intended on PS5. These hardware validation items are closed
for the tested HD build. Save-machine graphics are also confirmed; explicit
save/load functional validation remains separate.

The tester also confirmed successful saving and loading on PS5. The
save-machine functional validation is therefore closed for this HD build.

## Final RC2 release executable — 2026-12-15

Windows EXE and Linux AppImage generated byte-identical signed eboot.bin:
`c633ba4b0a10411a9afd8194068b1fec82082c3d42ce4888a8b9945d727bbafd`.
The installed diagnostic ELF and runtime were verified before replacing only
`eboot.bin`. The replacement ELF loadable segments were verified over FTP;
all seven existing save files retained identical SHA-256 hashes.
The tester confirmed all nine hardware regression checks passed: startup,
existing save loading, music and effects, movement and combat, heart pickup
and healing, touchpad map, save-machine graphics, save/reload, exit/relaunch.
This is a smoke test, not full campaign or D-Mod certification.
Shared HD assets matched after normalizing 385 text-file line endings;
Linux input additionally contained TimGM6mb.sf2 and its license. No other
shared asset differences were detected. TiMidity resources matched exactly.

Extended HD campaign observation: the hardware tester progressed to the
purple Bonkas in the dungeon on RC2 and reported no gameplay-breaking or
audio-breaking issues through that point. This is a user-reported gameplay
milestone, not a complete campaign certification.
