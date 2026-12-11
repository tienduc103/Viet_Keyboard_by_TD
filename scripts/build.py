"""Build the native engine with a portable Zig C++ compiler; no pip packages."""
from __future__ import annotations
import argparse
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).parent))
from toolchain import ROOT, UNIKEY, UNIKEY_SOURCES, build_env, find_zig


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--zig", default=None)
    parser.add_argument("--debug", action="store_true")
    args = parser.parse_args()
    # --zig, then ZIG_EXE/PATH, then the development workspace; an end user can pass --zig.
    args.zig = find_zig(args.zig)
    if not args.zig:
        parser.error("Provide --zig PATH or ZIG_EXE (Zig 0.13.0 tested); or use CMake.")
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    env = build_env()
    suffix = ".dll" if sys.platform == "win32" else ".so"
    output = build / ("viet_keyboard_engine" + suffix)
    sources = [ROOT / "native" / "bridge.cpp"] + UNIKEY_SOURCES
    cmd = [str(Path(args.zig).resolve()), "c++", "-std=c++17", "-shared", "-DUNIKEYHOOK",
           "-UWIN32", "-I" + str(UNIKEY),
           "-O0" if args.debug else "-O2"]
    if sys.platform == "win32":
        cmd += ["-target", "x86_64-windows-gnu"]
    else:
        cmd += ["-fPIC"]
    cmd += [str(path) for path in sources] + ["-o", str(output)]
    subprocess.run(cmd, cwd=ROOT, env=env, check=True)
    print(output)


if __name__ == "__main__":
    main()
