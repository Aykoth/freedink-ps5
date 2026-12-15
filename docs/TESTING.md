# Testing

RC1 initial console regression: all nine user checks passed (startup, new game, sprites, movement/transitions, collision, audio, wizard encounter, inventory/controller, save/load). Clean CMake compiled 78 objects without diagnostic object reuse; converted and signed executable passed inspection. Recorded RC1 SHA-256: 19944aefe62264e1f1a0dd3d7d42ff1d9d57c1ad4bd573ea05bea2d872ee5a71. Runtime checkpoint: one native heap failure, 876623 pool hits, 81 successful sound effect starts, 98 successful audio loads, no matching fatal kernel errors in captured interval. MIDI intro 5–7 ms, gameplay 23–146 ms. These are observations, not universal benchmarks.

For each new build test the same nine checks, then longer sessions and multiple saves. Inspect startup.log, debug.log, audio.log and memory-performance.log under /data/freedink. Keep logs local and redact paths or personal data before sharing. Verify fresh builds separately; a successful short regression does not certify the entire campaign.

A fresh local Git checkout on the prepared Ubuntu host reproduced the console-tested RC1 executable byte-for-byte (SHA-256 above). No root config.h or diagnostic object files were required. This does not yet establish fresh-host SDK reproducibility.

## RC2 consolidated HD-first hardware test

Build from a clean committed snapshot, not a working tree containing
unrelated experiments. Standard builds contain the HD packed-alpha and
DualSense map corrections and have heart logging disabled. For a separate,
local diagnostic build, run the Setup command-line workflow with the
usual BYOA directories and artwork, and add `--heart-trace`:

    ./FreeDink-PS5-Setup-x86_64.AppImage --workflow \
      --assets /path/to/dink --icon /path/to/icon.png \
      --background /path/to/background.png \
      --output /path/to/RC2-heart-diagnostic --heart-trace

The equivalent source command starts with `python3 setup_gui/workflow.py`.
The command builds only local files; it never uploads. Normal GUI Setup
does not enable the trace. Keep this test output separate from the
ordinary build and do not distribute the user's game assets or artwork.

Before hardware testing, close the existing game and back up all saves
and the currently working app. Compare the installed campaign manifest
with the test output; never merge differing asset editions. Edition
changes require a separately approved, clean installation.

1. Boot independently with HD and classic data, preserving the original
   save directory. Check startup, splash and main menu.
2. Open a dialogue that uses the HD text-box background; check opacity,
   text legibility, clipping and responsiveness. Compare classic dialogue.
3. With a known map pickup available, press the physical touchpad once
   to open the map, hold it (no repeated toggle), release, then click
   again to close. Verify movement, attack, talk, magic, inventory and menu.
4. Reproduce a naturally occurring full-heal heart in sequence 52 while
   below maximum life. Record whether the red sprite is visible and
   animated, and confirm health reaches maximum on collection.
5. For the diagnostic build only, retrieve new lines starting at
   `HEART diagnostic build active` in /data/freedink/startup.log.
   Record the sequence, frame, surface, outcome and bounding box;
   the trace is capped at 72 observations per process. A drawn
   submission is not proof of visible pixels on the physical display.
6. Save/load, quit and relaunch. Repeat on classic assets in an isolated
   test installation; do not overwrite the user's working saves.

A host or package verification pass is not a substitute for hardware
validation. Restore the standard executable after diagnosis.

### Consolidated local validation (source d502a64)

On ubuntups5 with the provisioned PacBrew v0.41.1 SDK and LLVM 21.1.8,
the committed source and rebuilt Linux AppImage passed:

- Host touchpad action regression; classic and HD heart-sequence tests
  with 3133/3999 usable slots occupied before loading hearts.
- Synthetic alpha/classic palette regression and actual locally supplied
  HD dialog BMP alpha test (0.706 ms/blit on this host, not a PS5 timing).
- Setup regression suite: 18/18; AppImage extraction, CLI help and
  offscreen GUI initialization with automatic FTP initially disabled.
- End-to-end Setup from the extracted AppImage: compressed HD diagnostic
  (1201 files) and uncompressed classic standard (796 files). Both
  independently verified asset manifests against the original input
  directories and packaged payloads; no protected saves in either.
- Signed eboot.bin and libc.prx integrity, extracted ELF load segment
  comparisons, title metadata, artwork dimensions and runtime resources.
  Diagnostic log strings exist only in the diagnostic ELF. The standard
  eboot.bin is byte-identical to the earlier verified b38f64e build.

Local outputs (not releases; game data and personal artwork remain local):

    dist/FreeDink-PS5-Setup-RC2-d502a64-x86_64.AppImage
    build/rc2-consolidated-d502a64/hd-diagnostic
    build/rc2-consolidated-d502a64/classic-standard

SHA-256:
- AppImage: c65bf48cf8c402ee348503aafb7ea244b856ba0809e763f5980afa876a0eb1e1
- Standard eboot.bin: 5365ec41dc34fa18c89b1d860994b1c0facce3433f6e963324e83179ce5c3374
- Diagnostic eboot.bin: f8501ab977e5ae200740949e0b338cb983d446299fe6a2643dafe6af7e5ec860

No console transfers performed. Windows Setup, fresh Linux hosts and
physical PS5 playback still need validation. The Linux developer
AppImage currently requires host Python 3.14 and compatible libraries.
