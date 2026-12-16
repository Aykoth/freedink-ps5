# Release roadmap

## RC2 — published release candidate

- [x] HD-first campaign compatibility with classic 1.08 support retained.
- [x] Save-machine graphics, healing display and DualSense touchpad map verified.
- [x] Nine hardware regression checks passed on the frozen PS5 executable.
- [x] Windows online Setup and Linux AppImage reproduced the frozen executable.
- [x] User-supplied artwork, game data and saves excluded from the installers.
- [x] Packaging scripts, rebuild instructions, checksums, third-party notices and source archives published.
- [x] [RC2 downloads](https://github.com/Aykoth/freedink-ps5/releases/tag/v0.1.0-rc2) available on GitHub.

The RC2 engine stays frozen. Testing covers the documented hardware and local builds. Campaign completion, fresh-host coverage and broad D-Mod compatibility remain open.

## RC3 — approved development scope

1. [HD installation discovery and selective resource import](../setup_gui/README.md#hd-installation-discovery-in-rc3) implemented in development Setup. BYOA and campaign save protection retained.
2. RTTEX/RTFONT decoding, HD fonts, menus and interface sounds.
   - Independent audio volume and held-direction repeat validated on PS5.
   - Gamepad options, direct physical button capture, conflict-free swaps and
     persistence validated on PS5 (27/27 checks).
3. Extended HD scripting and D-Mod compatibility, discovery, management and independent saves.
   - Independent native save namespaces implemented and host-tested;
     base-campaign hardware regression passed, D-Mod runtime checks pending.
   - Add an in-game Dink Network browser (title/author, ratings, date and size),
     HTTPS downloading with progress/cancel, safe local installation and
     management, then launch and return to the base campaign. Local import and
     catalog transport and archive preflight foundations are implemented; PS5 integration pending.
4. Quick-save and quick-load.
5. Native widescreen with preserved sprite proportions.
6. Performance and startup optimization.
7. Single-file FFPKG/UFS2 packaging.
8. Final pre-release task: investigate and correct native application termination (SIGSYS on Quit), then verify clean return to the PS5 home screen from both title and gameplay menus.

Suggested implementation order is provisional; validate each feature against the frozen RC2 baseline. Keep original 1.08 support and do not distribute proprietary assets or personal artwork. Use a separate RC3 branch; preserve the validated RC2 tag and release preparation branch.
