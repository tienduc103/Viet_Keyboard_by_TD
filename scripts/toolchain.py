"""Shared Zig toolchain lookup and the vendored UniKey sources for every native build script."""
from __future__ import annotations
import os
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parents[1]
# Local workspace: Zig toolchain, build cache, intermediate files. Not part of the repo.
WORK = ROOT / ".work"
UNIKEY = ROOT / "third_party" / "unikey"
UNIKEY_SOURCES = [UNIKEY / (name + ".cpp") for name in
                  ("byteio", "charset", "convert", "data", "inputproc", "mactab", "pattern", "ukengine")]


def find_zig(explicit: str | None = None) -> str | None:
    """ZIG_EXE or PATH, then the development workspace copy (.work/toolchain, ignored by Git)."""
    zig = explicit or os.environ.get("ZIG_EXE", shutil.which("zig"))
    if not zig:
        choices = list((WORK / "toolchain").glob("zig-*/zig.exe"))
        zig = str(choices[0]) if choices else None
    return zig


def build_env() -> dict[str, str]:
    """Environment with Zig caches outside the source tree when the workspace allows it."""
    cache = Path(os.environ.get("VG_BUILD_CACHE", WORK / "zig-build-cache"
                                if WORK.is_dir() else ROOT / ".cache" / "zig"))
    cache.mkdir(parents=True, exist_ok=True)
    return dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(cache), ZIG_LOCAL_CACHE_DIR=str(cache / "local"))
