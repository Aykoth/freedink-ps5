# RC3 extended engine compatibility audit

Status: planned; no additional engine compatibility is claimed yet.

## Targets and references

- Existing native PS5 FreeDink engine: implementation baseline.
- Classic Dink 1.07 and 1.08: regression targets.
- DinkHD 2.08: extended engine behavior and capability reference.
- YeOldeDink: independent compatibility implementation reference.

Record exact upstream revisions, licenses and observed behavior before importing
or adapting code. Prefer focused changes to the existing engine. Do not bundle
proprietary campaign or D-Mod assets.

## Audit workstreams

1. DinkC: inventory commands, argument semantics, return values, callbacks,
   variable scope, timing, script lifetime and version-dependent behavior.
2. Limits: compare sequences, frames, sprite IDs, active sprites, scripts,
   callbacks, variables, tilesets, sound slots and mixer channels. Audit memory
   costs, indexing, serialization and boundary conditions before raising limits.
3. Graphics: PNG alpha, legacy BMP and FF archives, sequence loading, resource
   lookup, HD texture/font support, sprite proportions and rendering semantics.
4. Audio: OGG/MIDI preference, looping, inherited area music, intentional
   silence, scripted playback and save-load transitions.
5. Maps and saves: map formats, save layouts, version migration, corruption
   handling, independent D-Mod saves and classic save regression tests.
6. D-Mod discovery: metadata, declared engine requirements, capability checks,
   installation validation, launch and return-to-menu lifecycle. Include the
   Dink Network in-game catalog and verified HTTPS package transfers,
   bounded unpacking, cancellation and local storage.
7. Verification: host unit tests, reproducible script fixtures, native PS5
   builds, hardware tests and performance measurements.

## Candidate validation catalogue

Classic baseline: Mystery Island, Stone of Balance, Pilgrim's Quest.
Additional compatibility coverage: Malachi the Jerk, Charlie's Legacy.
Extended HD candidates: Hack n' Slash and Necromancer.

Verify each release's actual engine requirements and redistribution terms
before testing. Necromancer is a long-term stress-test candidate, not a
guaranteed RC3 release feature.

## Sequence

Complete current HD interface and audio corrections first. Pin reference
revisions and build a capability matrix, then implement and test small
independent compatibility changes. Keep the validated release and saves intact.
Publish only capabilities demonstrated by tests; track unsupported features
explicitly. Preserve the remaining RC3 roadmap items.
