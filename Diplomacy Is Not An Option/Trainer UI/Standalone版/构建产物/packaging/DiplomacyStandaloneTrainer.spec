# -*- mode: python ; coding: utf-8 -*-


a = Analysis(
    ['..\\..\\源码\\run_trainer.py'],
    pathex=['.\\src'],
    binaries=[],
    datas=[('D:\\Documents\\Trainer\\Diplomacy Is Not An Option\\Trainer UI\\Standalone版\\源码\\src\\dino_trainer\\manifests\\*', 'dino_trainer\\manifests')],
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
    name='DiplomacyStandaloneTrainer',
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
