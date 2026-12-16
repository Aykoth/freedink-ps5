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
   - Independent native save namespaces, base campaign and Mystery Island
     validated on PS5. Final HD main menu and campaign switching validated.
   - Dink Network catalog, secure downloading, offline .dmod and .tar.bz2
     installation, ZIP containing one traditional D-Mod archive, title metadata,
     scroll/repeat navigation, installation completion and Play Now validated.
   - The user-approved offline archive deletion confirmation passed all seven
     hardware checks on the corrected native build. Only the original archive
     is removed; the installed mod and its independent saves remain intact.
   - Installed D-Mod management is implemented; Lyna reinstallation succeeded
     on PS5. Host tests confirmed uninstall/reinstall save preservation and
     safe file handling. Hardware save recovery and final wording checks remain.
   - Catalog search/sort is explicitly out of scope for RC3 (controller input
     usability); broad D-Mod compatibility (including True Color and custom
     key bindings) is deferred to RC4.
4. Quick-save and quick-load.
5. Native widescreen with preserved sprite proportions.
6. Performance and startup optimization.
7. Single-file FFPKG/UFS2 packaging.
8. Native clean termination (PS5 firmware 13.60) validated from title and gameplay menus; restart returns to the active campaign title screen. Gameplay and music pause validated.

### Current RC3 release gates

- [x] Original campaign and Mystery Island play/save/load; independent namespaces.
- [x] Online/offline installation and ZIP container policy; successful install UI,
  safe archive deletion, and Play Now (7/7 hardware checks).
- [x] Pinned public CA bundle and live HTTPS catalog host tests.
- [ ] Safe installed D-Mod management preserving saves.
- Catalog search and sorting excluded from RC3 at the player's request.
- [ ] Setup and native executable support for selected internal, USB and extended
  storage; verify real mounts and no silent fallback.
- [ ] Automatic CA provisioning in the final Linux AppImage and Windows Setup.
- [ ] FFPKG/UFS2 package, directory package, corresponding source and final
  distribution validation; no bundled personal or proprietary game assets.

The archive-cleanup hardware milestone uses executable built from c4af9bf,
SHA-256 e6abacfeff78c255a8a951a1ddf6cb27b98a182c3b8a02df152a0923a5844641.
The launch and deletion workflow is validated on the current PS5; remaining
distribution paths and broad D-Mod compatibility are not yet validated.

Suggested implementation order is provisional; validate each feature against the frozen RC2 baseline. Keep original 1.08 support and do not distribute proprietary assets or personal artwork. Use a separate RC3 branch; preserve the validated RC2 tag and release preparation branch.
