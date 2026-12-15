#!/usr/bin/env python3
"""Configure, build and run the app on Windows, Linux or macOS.

Usage (from the project root; use python3 on Linux/macOS):
    python run_app.py              # build + run, with net check (release)
    python run_app.py --debug      # build + run, offline mode (no net check)
    python run_app.py --run-only   # skip the build, just launch
    python run_app.py --build-only # build, don't launch
    python run_app.py --clean      # delete build/ first, then build + run
"""

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

IS_WINDOWS = sys.platform == "win32"
IS_MAC = sys.platform == "darwin"

# Windows-only locations
MINGW = Path(r"C:\ProgramData\mingw64\mingw64")
CHOCO_BIN = Path(r"C:\ProgramData\chocolatey\bin")
OPENSSL = MINGW / "opt"
DLL_DIRS = [OPENSSL / "bin", MINGW / "bin"]


def fail(message):
    sys.exit(f"\n[ERROR] {message}")


def base_env():
    env = os.environ.copy()
    if IS_WINDOWS:
        env["PATH"] = os.pathsep.join(
            [str(MINGW / "bin"), str(CHOCO_BIN), env.get("PATH", "")]
        )
    return env


def openssl_args(env):
    """CMake options that tell it where OpenSSL is, per platform."""
    if IS_WINDOWS:
        ssl = OPENSSL.as_posix()
        return [
            f"-DOPENSSL_ROOT_DIR={ssl}",
            f"-DOPENSSL_INCLUDE_DIR={ssl}/include",
            f"-DOPENSSL_CRYPTO_LIBRARY={ssl}/lib/libcrypto.dll.a",
            f"-DOPENSSL_SSL_LIBRARY={ssl}/lib/libssl.dll.a",
        ]

    # An explicit OPENSSL_ROOT_DIR environment variable wins
    root = env.get("OPENSSL_ROOT_DIR")
    if not root and IS_MAC:
        brew = shutil.which("brew", path=env.get("PATH"))
        if brew:
            result = subprocess.run(
                [brew, "--prefix", "openssl@3"], capture_output=True, text=True
            )
            prefix = result.stdout.strip()
            if result.returncode == 0 and Path(prefix).is_dir():
                root = prefix

    # On Linux, CMake normally finds the system OpenSSL by itself
    return [f"-DOPENSSL_ROOT_DIR={root}"] if root else []


def run_step(title, command, cwd, env):
    print(f"\n=== {title} ===", flush=True)
    result = subprocess.run(command, cwd=cwd, env=env)
    if result.returncode != 0:
        fail(f"{title} failed (exit code {result.returncode}).")


def build(root, env, clean):
    if not (root / "CMakeLists.txt").is_file():
        fail(f"CMakeLists.txt not found in {root}")

    cmake = shutil.which("cmake", path=env.get("PATH"))
    if not cmake:
        fail("cmake was not found on PATH.")

    build_dir = root / "build"
    if clean and build_dir.exists():
        print(f"Removing {build_dir}")
        shutil.rmtree(build_dir)

    configure = [cmake, "-B", "build", "-S", "."]
    # Windows needs Ninja as before; elsewhere use it only if installed
    if IS_WINDOWS or shutil.which("ninja", path=env.get("PATH")):
        configure += ["-G", "Ninja"]
    configure += openssl_args(env)

    run_step("Configuring", configure, root, env)
    run_step("Building", [cmake, "--build", "build"], root, env)


def ensure_venv(root, env):
    venv = root / "ui" / "venv"
    if IS_WINDOWS:
        python = venv / "Scripts" / "python.exe"
    else:
        python = venv / "bin" / "python"

    if python.is_file():
        return python
    if venv.exists():
        fail(f"Virtual environment Python not found: {python}")

    run_step("Creating virtual environment",
             [sys.executable, "-m", "venv", str(venv)], root, env)
    if not python.is_file():
        fail(f"Virtual environment Python not found after creation: {python}")

    requirements = root / "ui" / "requirements.txt"
    if not requirements.is_file():
        fail(f"Python requirements file not found: {requirements}")
    run_step("Installing Python dependencies",
             [str(python), "-m", "pip", "install", "-r", str(requirements)],
             root, env)
    return python


def run_app(root, env, debug):
    if not (root / "build").is_dir():
        fail("build/ folder not found. Run without --run-only first.")

    python = ensure_venv(root, env)
    app_env = env.copy()
    app_env["PYTHONPATH"] = os.pathsep.join(
        p for p in [str(root / "build"), env.get("PYTHONPATH", "")] if p
    )
    if debug:
        app_env["DCC_OFFLINE_MODE"] = "1"
    else:
        # Don't inherit offline mode left over from an earlier shell session
        app_env.pop("DCC_OFFLINE_MODE", None)

    # os.add_dll_directory exists only on Windows
    add_dlls = "".join(
        f"os.add_dll_directory({str(d)!r}); " for d in DLL_DIRS
    ) if IS_WINDOWS else ""
    code = (
        "import os, runpy; "
        + add_dlls
        + "runpy.run_module('ui.main', run_name='__main__')"
    )
    mode = "debug, offline" if debug else "release"
    run_step(f"Running app ({mode})", [str(python), "-c", code], root, app_env)


def main():
    parser = argparse.ArgumentParser(description="Build and run the app.")
    parser.add_argument("--debug", action="store_true",
                        help="offline mode, skips the net check")
    parser.add_argument("--root", type=Path,
                        default=Path(__file__).resolve().parent,
                        help="project root (default: this script's folder)")
    parser.add_argument("--clean", action="store_true",
                        help="delete build/ before building")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--run-only", action="store_true")
    group.add_argument("--build-only", action="store_true")
    args = parser.parse_args()

    if args.clean and args.run_only:
        parser.error("--clean cannot be used with --run-only")

    root = args.root.resolve()
    env = base_env()

    if not args.run_only:
        build(root, env, args.clean)
    if not args.build_only:
        run_app(root, env, args.debug)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit("\nStopped by user.")