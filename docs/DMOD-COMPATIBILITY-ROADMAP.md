# D-Mod compatibility roadmap

Reference audit: FreeDink PS5 commit 8a2bb69; RTDink commit
9bb96cd355387a753d2cce560eeff0c64c1ef674. Use the HD engine as a
behavioral reference, not as a replacement or a source of copied code.
Keep the existing FreeDink/PS5 runtime, SDL pipeline, controller and save
fixes. No game or D-Mod content is bundled; keep BYOA.

## Current capabilities and confirmed gaps

The engine already accepts a D-Mod directory via --game, has distinct
D-Mod and base-game asset roots, and resolves names case-insensitively.
FreeDink already provides load_tile, map_tile, load_map, preload_seq,
sound_set_vol, comparison operators >=, <= and !=, and guards many invalid
sprite arguments. These do not need wholesale reimplementation.

The shared native save namespace is now implemented on RC3. All save
reads, writes, slot existence/metadata checks and Continue lookup route
through the same selected scope. The base campaign retains
`/data/freedink/dink/saves` and the legacy file layout. Managed D-Mods at
`/data/freedink/dmods/<id>` use `/data/freedink/dmod-saves/installed/<id>`
for stable lowercase installation IDs. Other explicitly launched directories
use a collision-free encoding of their canonical installation path under
`dmod-saves/external`. Moving an external installation changes its save
namespace; no automatic migration is attempted.

The host tests prove namespace separation with two toy mods and the
campaign, metadata access, atomic replacement, no read-side directory
creation, path aliases and symlink/hardlink rejection. The base campaign
passed PS5 regression testing at `f6c2a2d`; actual D-Mod launching and saves
require subsequent hardware validation. Do not expose the D-Mod selector
until that validation and import constraints are in place. Setup excludes
the separate D-Mod save tree from payloads.

The default DinkC version is 108, while the inspected HD reference reports
114. Do not advertise version 114 wholesale: scripts may branch into
features that our build has not implemented.

| Capacity | FreeDink PS5 | RTDink reference |
| --- | ---: | ---: |
| Animation sequence slots | 1000 | 2000 |
| Addressable sprite graphics | 4000 | 30000 |
| Packed animation frame limit | 50 | 100 |
| Concurrent script slots | 200 | 400 |
| Script callbacks | 100 | 200 |
| Active gameplay sprite slots | 300 | 300 |
| Loaded sounds | 100 | 200 |
| Tile screens | 41 | 61 plus reserved slot |
| Script variables | 250 | 250 |

These are configured capacities, not proof of workload performance.
Increasing limits requires bounds, allocator and sentinel audits; do not
change fixed legacy save/map structures. In particular the PS5 save reader
and writer serialize GFX_TILES_NB_SETS+1 tile filenames and calculate a
minimum save size from that constant. A naive increase from 41 to 61
would shift the save layout. Separate runtime capacity from legacy storage,
and add an explicitly versioned extension only if needed.

## Priority 1: improve shared graphics/script behavior

- Correct HD 32-bit FF bitmap alpha, then test 16-bit/bitfield/RLE BMPs and
  optional PNG tile loading; retain the original palette behavior.
- Test sequence replacement, frame aliases, frame limits, and ordering of
  lazy/eager Dink.ini sequence definitions against known behavior. Related
  HD changelog examples: Mayhem, Echoes of the Ancient, Bloop the Fish.
- Harden malformed dir.ff headers/offsets, missing images, script indices,
  nested external calls, long lines, division and missing resources.
  FreeDink already implements some historical fixes; reproduce a failure
  or add a regression test before changing behavior.
- Verify script-selected music and sound behavior. Current PS5 PlayMidi
  prefers OGG over MIDI in both mod and base scopes; HD uses original MIDI
  by default in D-Mods. Implement an explicit per-game music policy.
- Keep performance diagnostics bounded, with optional detailed script logs.

## Priority 2: isolated D-Mod support

- Per-campaign/per-mod save routing implemented and host tested with
  overlapping slots. Legacy campaign hardware regression passed; confirm
  D-Mod namespaces on physical PS5 hardware before exposing D-Mod launching.
- Add validated, bounded local .dmod import (archive traversal/symlink and
  extraction limits), independent install directories and a controller-
  friendly in-game selector. Local folder/archive import is host-tested.
- Approved RC3 online support: browse the live Dink Network catalog, sort and
  search by title/author, select a package, explicitly confirm downloading,
  show progress/cancellation, validate and install into a private staged
  directory, then list/manage installed mods and launch with isolated saves.
  Keep existing installs and saves intact on failure; never bundle packages.
- Define base-game fallback precedence per resource and per sequence.
  Do not combine frames from an incomplete custom sequence with unrelated
  base-game sprites.
- Validate keyboard and controller actions, mouse-oriented custom menus,
  and optional emulated pointer. Test map open/close separately.

## Priority 3: advanced compatibility

- Incrementally increase image, script and callback limits after stress
  tests; raise tile capacity only after the save-format audit above.
- Evaluate independently implemented HD-specific DinkC behaviors such as
  get_dinkspeed, set_music_vol, show_quick_message and an opt-in fixes
  level. Avoid pretending to be RTDink; report capabilities honestly.
- Consider caching parsed scripts/labels and reducing redundant file
  reads. Profile a script-heavy D-Mod before optimizing.
- Add a repeatable compatibility matrix with permitted user-supplied
  D-Mods or synthetic reproductions of the reported issues.
- Defer full engine-state save states, broad
  rendering redesign and timing changes until base functionality is stable.

RC2 still prioritizes the stable HD-first campaign release, missing heart,
HD bitmap rendering, DualSense map action and installer parity. This
roadmap is a subsequent compatibility milestone, not a requirement to
implement every HD feature before RC2.

Source references for investigation: RTDink bin/version_history.txt and
source/dink/dink.h, source/dink/dink.cpp; FreeDink
src/gfx_sprites.h, src/gfx_tiles.h, src/dinkc.h, src/dinkc_bindings.cpp,
src/game_engine.cpp, src/BgTilesetsManager.cpp and PS5 engine overrides.
