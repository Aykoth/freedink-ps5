# -*- mode: python ; coding: utf-8 -*-


a = Analysis(
    ['windows-rc2-hd-e4cb88b/setup_gui/windows_entry.py'],
    pathex=[],
    binaries=[],
    datas=[('rootfs-cache/freedink-rc2-rootfs.tar.gz', '.'), ('rootfs-cache/rootfs.sha256', '.'), ('rc2-e4cb88b.tar.gz', '.')],
    hiddenimports=[],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[],
    noarchive=False,
    optimize=0,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    a.binaries,
    a.datas,
    [],
    name='FreeDink-PS5-Setup-RC2-HD',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    upx_exclude=[],
    runtime_tmpdir=None,
    console=False,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
)
