# Release roadmap
> History up to 0.8.0. Done since: FFPKG, true color, GPU picture, original MIDI. Planned after 0.9.0: HD and widescreen.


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
   - Installed D-Mod management validated on PS5, including Lyna
     reinstallation, consistent D-Mod wording, cancellation and save retention.
     Host tests confirmed safe file handling and save preservation.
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
- [x] Safe installed D-Mod management preserving saves; hardware checks passed.
- Catalog search and sorting excluded from RC3 at the player's request.
- [x] Setup and native executable support for selected internal, USB and extended
  storage. Implemented explicit targets for /data, /mnt/ext1 and /mnt/usb0–7;
  Setup FTP and storage isolation regression tests pass (57/57 total), and
  internal, ext1 and USB0 native builds pass signed integrity checks.
  M.2 (/mnt/ext1) and USB0 (/mnt/usb0) each passed 6/6 hardware tests:
  first-launch extraction, HD menu/audio, gameplay and save, restart
  persistence, Mystery Island installation/launch, and clean exit. Verified
  external campaign saves and installed Island directories over FTP. USB1–7
  use the same validated mount-selection implementation but individual ports
  have not been hardware-tested. Temporary distinct test application IDs
  avoid ShadowMountPlus conflicts without changing the production title ID
  or selected data root.
- Startup polish (1e67389): HD glow preparation is pixel-identical in 27
  host cases; successful asset verification now continues automatically.
  The internal PS5 build launched, but the player reported that the visible
  startup delay remains noticeable; deeper startup profiling/optimization
  is deferred rather than delaying RC3. Final Setup validation still needs
  to confirm automatic transition on first extraction.
- [ ] Automatic CA provisioning in the final Linux AppImage and Windows Setup.
- [ ] FFPKG/UFS2 package, directory package, corresponding source and final
  distribution validation; no bundled personal or proprietary game assets.

The archive-cleanup hardware milestone uses executable built from c4af9bf,
SHA-256 e6abacfeff78c255a8a951a1ddf6cb27b98a182c3b8a02df152a0923a5844641.
The D-Mod management milestone uses executable built from 77a458d,
SHA-256 7b1f93da4866c5b391244eaabd730a2a8cd5a4455341f034d1a32eee787c4f93.
The launch, deletion and management workflows are validated on the current PS5; remaining
distribution paths and broad D-Mod compatibility are not yet validated.

Suggested implementation order is provisional; validate each feature against the frozen RC2 baseline. Keep original 1.08 support and do not distribute proprietary assets or personal artwork. Use a separate RC3 branch; preserve the validated RC2 tag and release preparation branch.
