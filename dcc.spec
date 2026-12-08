import os
import sys
from importlib.machinery import EXTENSION_SUFFIXES
from pathlib import Path

from PyInstaller.utils.hooks import collect_submodules

ROOT = Path(SPECPATH)
BUILD = ROOT / "build"
sys.path[:0] = [str(ROOT), str(BUILD)]

binaries, core_modules = [], []

# Compiled modules and libraries produced by CMake
for f in BUILD.rglob("*"):
    rel = f.relative_to(BUILD)
    if not f.is_file() or "CMakeFiles" in rel.parts:
        continue
    suffix = next((s for s in sorted(EXTENSION_SUFFIXES, key=len, reverse=True)
                   if f.name.endswith(s)), None)
    if suffix or f.suffix in (".dll", ".dylib"):
        binaries.append((str(f), str(rel.parent)))
    if suffix:
        core_modules.append(".".join([*rel.parent.parts, f.name[:-len(suffix)]]))

if not core_modules:
    raise SystemExit("No compiled Python module found in build/. Build first.")
print("Core modules found:", core_modules)

# OpenSSL and MinGW runtime DLLs (Windows)
if sys.platform == "win32":
    mingw = Path(r"C:\ProgramData\mingw64\mingw64")
    dll_dirs = [mingw / "opt" / "bin", mingw / "bin"]
    os.environ["PATH"] = os.pathsep.join(
        [*map(str, dll_dirs), os.environ["PATH"]])
    for folder in dll_dirs:
        for pattern in ("libcrypto*.dll", "libssl*.dll", "libstdc++*.dll",
                        "libgcc*.dll", "libwinpthread*.dll"):
            binaries += [(str(p), ".") for p in folder.glob(pattern)]

# Launcher that starts the app the same way your command does
launcher = BUILD / "_launcher.py"
launcher.write_text(
    "import runpy\nrunpy.run_module('ui.main', run_name='__main__')\n")

a = Analysis(
    [str(launcher)],
    pathex=[str(ROOT), str(BUILD)],
    binaries=binaries,
    datas=[],  # add UI assets here, e.g. ("ui/assets", "ui/assets")
    hiddenimports=core_modules + collect_submodules(
        "ui", filter=lambda name: not name.startswith("ui.venv")),
)
pyz = PYZ(a.pure)
exe = EXE(pyz, a.scripts, a.binaries, a.datas, name="dcc-exam",
          console=False, upx=False)
