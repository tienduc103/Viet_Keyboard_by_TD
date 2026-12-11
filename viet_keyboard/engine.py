"""Small ctypes adapter to the genuine vendored UniKey engine."""
from __future__ import annotations
import ctypes
import os
from pathlib import Path
import sys
from threading import RLock

ROOT = Path(__file__).resolve().parents[1]


class Engine:
    def __init__(self, method: str = "telex", library: str | Path | None = None,
                 *, spell_check=True, restore_non_vn=True):
        if method not in ("telex", "vni"):
            raise ValueError("Input method must be telex or vni")
        suffix = ".dll" if sys.platform == "win32" else ".so"
        path = Path(library or os.environ.get("VIETKB_ENGINE", ROOT / "build" / ("viet_keyboard_engine" + suffix)))
        if not path.is_file():
            raise FileNotFoundError("Build the UniKey engine first: python scripts/build.py")
        self._lib = ctypes.CDLL(str(path.resolve()))
        self._lib.vg_abi_version.restype = ctypes.c_int
        if self._lib.vg_abi_version() != 1:
            raise RuntimeError("Unsupported native engine ABI")
        self._lib.vg_create.argtypes = [ctypes.c_int]
        self._lib.vg_create.restype = ctypes.c_void_p
        self._lib.vg_destroy.argtypes = [ctypes.c_void_p]
        self._lib.vg_reset.argtypes = [ctypes.c_void_p]
        self._lib.vg_configure.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
        self._lib.vg_feed.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.POINTER(ctypes.c_int),
                                     ctypes.c_void_p, ctypes.POINTER(ctypes.c_int)]
        self._lib.vg_feed.restype = ctypes.c_int
        self._lock = RLock()
        self._handle = self._lib.vg_create(0 if method == "telex" else 1)
        if not self._handle:
            raise RuntimeError("Cannot create UniKey session")
        self._lib.vg_configure(self._handle, int(spell_check), int(restore_non_vn))

    def close(self) -> None:
        with self._lock:
            if self._handle:
                self._lib.vg_destroy(self._handle)
                self._handle = None

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def reset(self) -> None:
        with self._lock:
            if not self._handle:
                raise RuntimeError("Engine is closed")
            self._lib.vg_reset(self._handle)

    def feed(self, char: str, current: str) -> str:
        if len(char) != 1 or not (char == "\b" or 32 <= ord(char) <= 126):
            raise ValueError("Engine accepts printable ASCII keystrokes and Backspace")
        with self._lock:
            if not self._handle:
                raise RuntimeError("Engine is closed")
            output = ctypes.create_string_buffer(1024)
            size, backs = ctypes.c_int(1024), ctypes.c_int()
            handled = self._lib.vg_feed(self._handle, ord(char), ctypes.byref(backs), output, ctypes.byref(size))
            if handled < 0:
                raise RuntimeError("Invalid native engine operation")
            if not handled:
                return current[:-1] if char == "\b" else current + char
            if backs.value > len(current) or backs.value < 0 or not 0 <= size.value <= 1024:
                raise RuntimeError("Engine and displayed composition are out of sync")
            return (current[:-backs.value] if backs.value else current) + output.raw[:size.value].decode("utf-8")

    def compose(self, raw: str) -> str:
        with self._lock:
            self.reset()
            current = ""
            for char in raw:
                if char in "\n\r\t" or ord(char) > 126:
                    self.reset()
                    current += char
                else:
                    current = self.feed(char, current)
            return current
