# RC2 development priorities

## HD-first asset compatibility

Dink Smallwood HD is the primary asset source for RC2 development, installer validation and gameplay testing. Retain the GNU FreeDink engine and existing original 1.08 asset support as a backward-compatibility target. Use a single executable where feasible. Do not distribute proprietary game assets with Setup.

## Release blockers

- Validate a clean HD installation independently of original assets.
- Detect and validate both asset editions in Windows and Linux Setup.
- Prevent mixed-edition installations and preserve saves and user content during edition changes.
- Resolve missing large red heart sprites and DualSense input issues.
- Verify automatic FTP deployment, retry by rebuilding, and Windows/Linux installer parity.
- Regression-test original 1.08 support.

## Deferred

- True native 16:9 widescreen, preserving sprite proportions and optional original 4:3 mode.
- Offline dependency bundle, subject to redistribution review.
- FFPKG distribution.

## RC2 freeze and public release preparation

The HD console gameplay baseline is validated: startup, initial gameplay,
heart graphics and healing, touchpad map, save-machine graphics, saving
and loading. The local `release/rc2-validated` branch and
`rc2-gameplay-validated` tag preserve source commit 572fe80. The actual
console executable was the earlier d502a64 diagnostic build with the
corrected 1202-file HD assets; the rebuilt extractor at 85c860e and
standard non-diagnostic release executable still need final console smoke
validation. Do not include uncommitted startup profiling changes.

Only release-blocking fixes are permitted for RC2. Prioritize Windows and
Linux Setup, clean-host dependency provisioning, BYOA edition validation,
FTP recovery and save preservation, release documentation and checksums.
Defer additional engine features and D-Mod enhancements to RC3. Do not
publish proprietary campaign assets or push a public release before
installer validation and final approval.
