# RC2 redistribution checklist

Publication remains pending. This inventory is an engineering audit, not legal clearance.

## Tested artifacts

- Windows EXE SHA-256: `372e333c1d9f3a99d8e49419d75d3caa4bd90aff09673b83886926684b28afda`.
- Linux AppImage SHA-256: `fadb828ab50765453053638bf877809ca739137199642954aad22c9e4ebe7b1c`.
- Both embed engine source snapshot `e4cb88b` and generate the same hardware-tested native executable.
- Windows rootfs SHA-256: `b108e952b18d11364d44ba9d6c5f6dded2878ea2dc295abbf7c0e0e464407e14`.

## Components

| Component | Windows | Linux | Action |
| --- | --- | --- | --- |
| PyQt6 | 6.12.1 | 6.10.2 | GPL-3.0-only; provide exact corresponding source and notices |
| Qt6 | 6.12.1 | 6.10.2 | Review actual module licenses, third-party notices and LGPL replacement/relinking requirements |
| SIP runtime | 13.13.1 | 13.13.1 | Preserve BSD notice |
| Pillow | 13.0.0 | 12.1.1 | Preserve license and bundled codec notices |
| Python | 3.15 | Host-provided 3.14 | Preserve applicable Python and bundled component notices |
| PyInstaller | 6.22.3 | Not used | Preserve bootloader license and exception |
| Microsoft runtime | Bundled DLLs | Not used | Verify redistribution terms and provenance |
| Ubuntu rootfs | 217 package records | Not bundled | Preserve copyright files and arrange exact corresponding source for applicable packages |

All 217 rootfs package copyright paths are accounted for, including chained binutils documentation symlinks. The Windows EXE has no separately named top-level license files; add an accessible notice package. Linux staging includes four Python package license files; verify final artifact and Qt third-party coverage.

Native dependencies are pinned in `setup_gui/dependencies.py`: PacBrew 0.41.1, LLVM 21.1.8, Syobon revision 9469362 and FreePats 20060219-4build1. Review generated binary obligations separately from download-only tooling.

## Release gates

- [ ] Integrate exact Windows build source and rootfs creation recipe.
- [ ] Collect complete notices and exact corresponding source or compliant source distribution arrangements.
- [ ] Review Qt replacement mechanism and Microsoft runtime terms.
- [ ] Replace private-network example placeholder and review history.
- [ ] Rebuild installers if needed, audit contents and repeat native executable hash comparison.
- [ ] Approve release manifest and repository visibility change.

No original campaign files, personal artwork, saves or credentials may be distributed.
