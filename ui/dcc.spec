# DCC Exam - PyInstaller Spec File
# Build: pyinstaller dcc.spec --clean

import sys
import os
from pathlib import Path

# Project root (parent of ui/)
PROJECT_ROOT = Path(__file__).parent.parent.resolve()
BUILD_DIR = PROJECT_ROOT / "build"

block_cipher = None

# Collect dcc_core binary (built by CMake)
binaries = []
if sys.platform == "win32":
    # Windows: .pyd + OpenSSL DLLs
    for f in BUILD_DIR.glob("dcc_core*.pyd"):
        binaries.append((str(f), "."))
    for f in BUILD_DIR.glob("*.dll"):
        if "dcc_core" not in f.name:  # Skip the .pyd already added
            binaries.append((str(f), "."))
elif sys.platform == "darwin":
    # macOS: .so + dylibs
    for f in BUILD_DIR.glob("dcc_core*.so"):
        binaries.append((str(f), "."))
    for f in BUILD_DIR.glob("*.dylib"):
        binaries.append((str(f), "."))
else:
    # Linux: .so
    for f in BUILD_DIR.glob("dcc_core*.so"):
        binaries.append((str(f), "."))

# Icon path - use None for default PyInstaller icon
icon = None

a = Analysis(
    ['main.py'],
    pathex=[str(PROJECT_ROOT), str(PROJECT_ROOT / "ui")],
    binaries=binaries,
    datas=[],  # Add (src, dest) tuples for data files if needed
    hiddenimports=[
        'dcc_core',
        'PyQt6.sip',
        'ui.utils.styles.colors',
        'ui.utils.styles.base',
        'ui.utils.styles.accent',
        'ui.utils.styles.highdpi',
        'ui.widgets.question_widget',
        'ui.widgets.student_view',
        'ui.widgets.admin_view',
        'ui.widgets.network_indicator',
        'ui.widgets.timer.countdown_timer',
        'ui.widgets.progress.exam_progress',
        'ui.dialogs.student_info',
    ],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[
        'tkinter', 'matplotlib', 'numpy', 'pandas', 'scipy',
        'pytest', 'pytest_qt', 'black', 'mypy', 'ruff',
        'setuptools', 'pip', 'wheel'
    ],
    cipher=block_cipher,
    noarchive=False,
)

pyz = PYZ(a.pure, a.zipped_data, cipher=block_cipher)

exe = EXE(
    pyz, a.scripts, a.binaries, a.zipfiles, a.datas,
    name='dcc-exam',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    upx_exclude=[],
    runtime_tmpdir=None,
    console=False,  # GUI app - no console window
    disable_windowed_traceback=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon=icon,
)