"""Round-trip the experimental TSF registration without activating the profile."""
from pathlib import Path
import ctypes
import os
import winreg

ROOT = Path(__file__).resolve().parents[1]
path = Path(os.environ.get("VIETKB_TSF", ROOT / "build/VietKeyboard.TSF.dll")).resolve()
CLSID = "{6F5E8D68-E62A-45BE-9970-51D4C7EFA43B}"
key = rf"Software\Classes\CLSID\{CLSID}"
dll = ctypes.WinDLL(str(path))
for name in ("DllRegisterServer", "DllUnregisterServer"):
    function = getattr(dll, name)
    function.argtypes = []
    function.restype = ctypes.c_long

def exists() -> bool:
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, key):
            return True
    except FileNotFoundError:
        return False

if not ctypes.windll.shell32.IsUserAnAdmin():
    raise SystemExit("TSF registration test requires an elevated Administrator process")

unregistered = False
try:
    result = dll.DllRegisterServer()
    if result < 0:
        raise SystemExit(f"DllRegisterServer failed: 0x{result & 0xffffffff:08X}")
    if not exists():
        raise SystemExit("Machine COM registration was not created")
    result = dll.DllUnregisterServer()
    unregistered = result >= 0
    if result < 0:
        raise SystemExit(f"DllUnregisterServer failed: 0x{result & 0xffffffff:08X}")
    if exists():
        raise SystemExit("Machine COM registration remains after unregister")
finally:
    if not unregistered:
        dll.DllUnregisterServer()
print("TSF registration round-trip passed; profile is not left installed")
