# Release roadmap

## RC2 — feature complete, publication pending

- [x] HD-first compatibility and classic compatibility target retained.
- [x] Save-machine artwork, heart healing and touchpad map verified.
- [x] Windows EXE and Linux AppImage HD builds completed.
- [x] Identical native executable from both installers.
- [x] Asset equivalence explained and personal artwork exclusion audited.
- [x] Final executable passed nine hardware checks; extended gameplay reached purple Bonkas dungeon without reported gameplay or audio breakage.
- [x] Public README and Setup instructions drafted.
- [ ] Integrate exact tested Windows packaging sources and build instructions.
- [ ] Complete dependency license/source and redistribution review, including WSL rootfs and bundled Python libraries.
- [ ] Finalize installer checksums, release notes and source provenance.
- [ ] Publish approved source and release artifacts on GitHub.

RC2 engine is frozen. Publication blockers do not justify new engine features. Full campaign, fresh-host, firmware and D-Mod coverage remain limited.

## RC3 — approved development scope

1. HD installation discovery and selective resource import, with BYOA and save protection.
2. RTTEX/RTFONT decoding, HD fonts, menus and interface sounds.
3. Extended HD scripting and D-Mod compatibility, discovery, management and independent saves.
4. Quick-save and quick-load.
5. Native widescreen with preserved sprite proportions.
6. Performance and startup optimization.
7. Single-file FFPKG/UFS2 packaging.

Suggested implementation order is provisional; validate each feature against the frozen RC2 baseline. Keep original 1.08 support and do not distribute proprietary assets or personal artwork. Use a separate RC3 branch; preserve the validated RC2 tag and release preparation branch.
