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
