"""Build the native engine with a portable Zig C++ compiler; no pip packages."""
from __future__ import annotations
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--zig", default=os.environ.get("ZIG_EXE", shutil.which("zig")))
    parser.add_argument("--debug", action="store_true")
    args = parser.parse_args()
    if not args.zig:
        # Development workspace fallback; an end user can pass --zig instead.
        local = list((ROOT.parents[1] / "work" / "toolchain").glob("zig-*/zig.exe"))
        args.zig = str(local[0]) if local else None
    if not args.zig:
        parser.error("Provide --zig PATH or ZIG_EXE (Zig 0.13.0 tested); or use CMake.")
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    workspace_work = ROOT.parents[1] / "work"
    cache = Path(os.environ.get("VG_BUILD_CACHE", workspace_work / "zig-build-cache"
                                if workspace_work.is_dir() else ROOT / ".cache" / "zig"))
    cache.mkdir(parents=True, exist_ok=True)
    suffix = ".dll" if sys.platform == "win32" else ".so"
    output = build / ("vietgpt_engine" + suffix)
    sources = [ROOT / "native" / "bridge.cpp"] + [ROOT / "third_party" / "unikey" / (name + ".cpp")
        for name in ("byteio", "charset", "convert", "data", "inputproc", "mactab", "pattern", "ukengine")]
    cmd = [str(Path(args.zig).resolve()), "c++", "-std=c++17", "-shared", "-DUNIKEYHOOK",
           "-UWIN32", "-I" + str(ROOT / "third_party" / "unikey"),
           "-O0" if args.debug else "-O2"]
    if sys.platform == "win32":
        cmd += ["-target", "x86_64-windows-gnu"]
    else:
        cmd += ["-fPIC"]
    cmd += [str(path) for path in sources] + ["-o", str(output)]
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(cache), ZIG_LOCAL_CACHE_DIR=str(cache / "local"))
    subprocess.run(cmd, cwd=ROOT, env=env, check=True)
    print(output)


if __name__ == "__main__":
    main()
