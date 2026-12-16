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

On Linux with the provisioned PacBrew v0.41.1 SDK and LLVM 21.1.8,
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

## RC3 controller settings (development)

The validated audio/volume checkpoint remains `c3323a0`
(`rc3-volume-repeat-validated`). The controller build preserves the released
RC2 source and the existing campaign save format.

Host regression:
`platform/ps5/tests/run-controller-settings.sh` uses an SDL virtual joystick
and the native PS5 input, controller-profile and choice implementations.
It covers direct physical button capture, collision-free swaps, reserved controls,
the legacy pause mapper, write-error rollback, invalid profiles, restarting,
old save bindings, D-pad/analog movement, physical Cross/Circle edges, native
choice cancellation and D-Mod script mapping behavior. Run the existing
`run-touchpad-map.sh` and Setup unit tests as well.

Hardware checklist (validated on PS5, commit `3604941`):

- In title Options, open Gamepad options. Check the parchment, full-row
  selection highlight, Back, Circle navigation and movement of the selection.
- Restore Defaults, select Map and press Cross to open the prompt. Release
  Cross and press Cross again. Map must become Cross and Attack must become
  Touchpad, without duplicate assignments.
- Select each other action with Cross and press a new physical button;
  verify Circle can be assigned while capture is active. Left/Right must not
  cycle assignments. Holding the opening Cross must not trigger a capture.
- During capture, test unsupported buttons and simultaneous button presses
  (no change), and Options to cancel (no change). Circle goes back when
  capture is inactive.
- Start or load a game. Confirm the selected gameplay mappings, reserved
  Options and both movement inputs work. Verify inventory uses physical Cross
  for selection and Circle to close, even if gameplay actions are swapped.
- Open the pause and load choices. Cross must select, Circle must cancel
  recognized native menus; a remapped Attack button must not select a choice.
- Restart the application and load an older save; the chosen profile should
  remain effective. Restore Defaults, then restart and confirm all defaults.
- Recheck the previously validated music/effects levels, hold-to-repeat,
  background music, map, save/load and main menu controls.
- If testing a D-Mod, confirm its script-assigned buttons are unaffected.
  Broad D-Mod compatibility and independent D-Mod saves are separate RC3 tasks.

The optional base-game profile is stored separately at
`/data/freedink/controller-settings-v1.cfg` (versioned, validated and saved
via temporary-file rename). Options, D-pad/analog movement and legacy
secondary input remain reserved. Without an explicit saved profile, existing
save bindings are retained. No game data, user artwork or save files should be
committed or distributed with this test build.

### Gamepad options hardware checkpoint — 2026-12-16

User reported **27/27 checks passed** with no unexpected behavior:
6 interface/navigation, 8 direct-capture, 6 gameplay/native-menu and
7 persistence/regression checks. This includes full parchment containment,
Map-to-Cross/Attack-to-Touchpad swaps, cancellation without changes,
persistent assignments and restoration, existing saves, audio repeat,
background music, sound effects and saving/loading.

Executable SHA-256:
`3adf623cbe9d6340a046328eea7295173dd0d56051470792bfd3ce1a8eb4bf12`.
Rollback tag: `rc3-gamepad-options-validated`. D-Mod-specific runtime coverage
remains pending.

## RC3 save namespace isolation (development)

Run `platform/ps5/tests/run-save-paths.sh` on a host. Tests exercise the
actual native save I/O implementation in a temporary directory, without
game assets or private saves:

- Existing base campaign slot and two D-Mods using the same slot number.
- Buffered reads/writes, slot metadata, read/write stdio, atomic replacement
  and script slot zero.
- Distinct external installations with the same basename; canonical aliases
  and refusal of a D-Mod alias into the base campaign.
- Rejection of linked slot files and linked save directories.
- No directory creation while checking absent saves, and no fallback to
  campaign saves. Existing content survives invalid writes and scope reset.

Hardware validation pending: launch FreeDink, verify Continue and all existing
save slots, load and transition screens, save to a spare slot, reload that slot,
restart and verify the saves and playtime remain correct. Recheck map, music,
Gamepad options and volume settings. Then test two distinct D-Mods once local
import and launch support are ready. Do not claim D-Mod hardware validation
from the host fixture alone.

### Save-isolation startup correction

Hardware result for `ef4b2dc`: startup failed before SDL initialization.
The console debug log reported that the save namespace could not be
established for `/data/freedink/dink`. The base scope now uses the existing
campaign directory validation and preserves the previously tested base
file-open/read/write/rename sequence. D-Mod directory and file probes use
the same no-follow open and fstat pattern as the console asset extractor
instead of the new lstat probe. Host coverage includes selecting the base
namespace without creating or probing its data directory, writing a spare
base slot, and retaining the independent D-Mod namespace protections.
Repeat startup and save/load testing on hardware before accepting this fix.

### Save isolation base-campaign hardware checkpoint — 2026-12-16

User confirmed that `f6c2a2d` launches and the requested save/load
regression works as intended. The previous startup rejection is resolved.
Preserve this build at `rc3-save-isolation-base-validated`. The signed
executable SHA-256 is
`ad996680c67c7a234fef7b4afc4a9d449690c411849924e05bea9e8d1f46d2ec`.
Automated FTP deployment was also verified; the server stores an ELF
representation whose loadable contents match the built executable. The
user did not provide individual new per-check measurements; actual
D-Mod runtime and save isolation on PS5 remain unvalidated.
