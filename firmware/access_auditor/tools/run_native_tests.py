#!/usr/bin/env python3
"""Compile and run the auditcore unit tests on this PC (no ESP32 needed).

Uses the first C++ compiler it finds: g++, clang++, or zig (pip install ziglang).

    python tools/run_native_tests.py
"""
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def find_compiler():
    for exe in ("g++", "clang++"):
        if shutil.which(exe):
            return [exe]
    try:
        import ziglang  # noqa: F401  (pip install ziglang)
        return [sys.executable, "-m", "ziglang", "c++"]
    except ImportError:
        return None


def main() -> int:
    cxx = find_compiler()
    if not cxx:
        print("No C++ compiler found. Install one, or run: pip install ziglang")
        return 2
    sources = glob.glob(os.path.join(ROOT, "lib", "auditcore", "src", "*.cpp"))
    sources += glob.glob(os.path.join(ROOT, "test", "native", "*.cpp"))
    out_dir = os.path.join(ROOT, ".pio", "native-tests")
    os.makedirs(out_dir, exist_ok=True)
    exe = os.path.join(out_dir, "test_auditcore.exe" if os.name == "nt" else "test_auditcore")
    cmd = cxx + ["-std=c++11", "-O1", "-Wall", "-Wextra",
                 "-I", os.path.join(ROOT, "lib", "auditcore", "src"), "-o", exe] + sources
    print("compiling:", " ".join(os.path.basename(c) for c in cmd[:4]), "...")
    subprocess.run(cmd, check=True)
    return subprocess.run([exe]).returncode


if __name__ == "__main__":
    sys.exit(main())
