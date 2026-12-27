# RC2 installer distribution review
> Record of RC2 and RC3 (up to 0.8.0). For 0.9.0 see the release page and `THIRD_PARTY_NOTICES.md`.


The [RC2 release](https://github.com/Aykoth/freedink-ps5/releases/tag/v0.1.0-rc2) includes Windows and Linux Setup. The original tag is preserved. The [installer source](https://github.com/Aykoth/freedink-ps5/tree/3f5ebaf39e91be4b9d25806c0961f039a508bf39) includes the build scripts for these binaries.

## Published files

| File | SHA-256 |
| --- | --- |
| FreeDink-PS5-Setup-RC2-Windows-x64.exe | `04d49931978702819dc68d7cf80a04ffd95cfab25e1b20fa02dfa58164a0f36d` |
| FreeDink-PS5-Setup-RC2-x86_64.AppImage | `ebbdda0d63af4502f41ca4156b2575b377d82c326d968b615f8ed0598155e1a4` |
| Frozen PS5 executable generated locally | `c633ba4b0a10411a9afd8194068b1fec82082c3d42ce4888a8b9945d727bbafd` |

The installer source tree is exported from `e4cb88b` with the example FTP address and host reference sanitized. Windows includes the launcher from `12ceb67` and a dedicated online worker. The two hosts have different local campaign inputs. Compare each output with its own baseline before comparing the generated native executables across hosts.

## Installer validation

- On Windows with WSL 2 already enabled, the online EXE downloaded the verified base image and imported a separate distribution. The first FreePats request timed out after provisioning. Rerunning Build reused the builder and completed the HD workflow. A subsequent cached run reported no downloads. Both successful runs matched all 1,341 baseline output files, including members of the campaign archive. The ZIP also matched byte for byte.
- A same-size copy of the downloaded Ubuntu Base archive with one changed bit failed SHA-256 verification before import. The original cache remained intact. This test used the staged worker with WSL calls mocked.
- On Linux, the original and repackaged AppImages matched across 1,343 output files with the same local input. The final AppImage passed the 20 embedded Setup tests and the offscreen Qt startup and replacement checks. Every Qt and ICU dependency referenced by the included Qt modules and plugins was present.
- Both platforms produced the frozen PS5 executable digest above. The repository suite passed 29 tests, including nine offline cases for the Windows worker. Testing did not cover a fresh Windows installation without WSL, every Linux desktop, or console deployment.

## Components

| Component | Windows online | Linux AppImage |
| --- | --- | --- |
| PyQt6 and Qt | 6.12.1 | 6.10.2 |
| SIP runtime | 13.13.1 | 13.13.1 |
| Python | Embedded 3.15.2 | Host 3.14 |
| Pillow | Installed in WSL via APT | 12.1.1 with wheel codecs |
| Bundle format | PyInstaller 6.22.3 | Type 2 runtime revision `fedfad5` |
| Additional runtime components | OpenSSL 3.5.9, Mesa 11.2.2, LLVM 3.6.2 | ICU 73.2, libfuse 3.15.0, SquashFUSE 0.5.2 |

The Windows build uses the system Visual C++ runtime and downloads Ubuntu Base at first use. No Ubuntu filesystem, MSVCP140 or VCRUNTIME140 binaries are in the online EXE. The AppImage packages selected Qt libraries and plugins from pinned wheels. It excludes pip installation paths, cached bytecode, PDF and multimedia modules. See the [Qt rebuild guide](QT-REBUILD.md) and the Windows setup guide in the RC2 source.

The separate notices archive includes upstream licenses and attribution records. The Qt source archive contains both upstream Qt versions, both PyQt6 versions and SIP. The historical Ubuntu archive covers only the older bundled builder. Current online installs use APT and may have different versions.

## Release materials

The [release page](https://github.com/Aykoth/freedink-ps5/releases/tag/v0.1.0-rc2) provides the installer checksums, notices, Qt and runtime source packages. The [rebuild guide](QT-REBUILD.md) explains how to replace Qt and build Setup. The notices preserve the upstream terms for each component. See the [Qt licensing guidance](https://www.qt.io/development/open-source-lgpl-obligations) and [PyQt terms](https://riverbankcomputing.com/software/pyqt/).

Keep game data, generated applications, artwork, saves, WSL disks, logs and credentials private. The nine hardware checks apply to the frozen executable. A matching digest verifies that executable only.

## RC3 release candidate verification

RC3 adds storage-aware directory and FFPKG generation, bundled UFS2Tool,
and official Microsoft .NET 10 runtime provisioning on demand. See
[UFS2Tool notices](../setup_gui/vendor/ufs2tool/NOTICE.md) for dependency
provenance and license texts. Windows uses the dedicated online WSL builder
with ICU installed through Ubuntu APT; Linux requires host Python 3.14.

Full HD builds from source, Linux AppImage candidate 3 and Windows online
candidate 3 all generated the frozen executable SHA-256:

`d81eb2fa1c35b4d22ad5495940d09f330c645d4e3f595f78d5033560cacd3b40`

The Linux source and AppImage outputs matched in 168 of 169 files; only
the UFS2 container differed. Container byte reproducibility is not claimed.
All generated Linux directories had mode 0777. These are candidate results,
not a claim of validation of every final installer or storage configuration.
Game assets and personal artwork remain bring-your-own-assets inputs.
