"""Load the TSF DLL without registering it and run its COM/core smoke checks."""
from pathlib import Path
import ctypes
import os

ROOT = Path(__file__).resolve().parents[1]
path = Path(os.environ.get("VIETKB_TSF", ROOT / "build/VietKeyboard.TSF.dll"))
if not path.is_file():
    raise SystemExit("Build TSF first: scripts\\python.cmd scripts/build_tsf.py")
dll = ctypes.WinDLL(str(path.resolve()))
for export in ("DllGetClassObject", "DllCanUnloadNow", "DllRegisterServer", "DllUnregisterServer"):
    if not hasattr(dll, export):
        raise SystemExit(f"TSF DLL is missing export: {export}")
dll.vg_tsf_self_test.argtypes = [ctypes.POINTER(ctypes.c_int)]
dll.vg_tsf_self_test.restype = ctypes.c_int
checks = ctypes.c_int()
result = dll.vg_tsf_self_test(ctypes.byref(checks))
if result:
    raise SystemExit(f"TSF self-test failed after {checks.value} checks")
print(f"TSF self-test passed: {checks.value} checks")
