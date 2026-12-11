"""Build the experimental x64 TSF text-service DLL with the vendored UniKey core."""
import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).parent))
from generate_native_data import main as generate
from toolchain import ROOT, UNIKEY, UNIKEY_SOURCES, build_env, find_zig

generate()
zig = find_zig()
if not zig:
    raise SystemExit("Set ZIG_EXE to a Zig 0.13.0 executable.")
env = build_env()
output = Path(os.environ.get("VG_TSF_OUTPUT", ROOT / "build/VietKeyboard.TSF.dll"))
output.parent.mkdir(exist_ok=True)
sources = [ROOT / "native/tsf_service.cpp", ROOT / "native/tsf_service.def"] + UNIKEY_SOURCES
cmd = [zig, "c++", "-target", "x86_64-windows-gnu", "-std=c++17", "-O2", "-g", "-shared",
       "-DUNIKEYHOOK", "-UWIN32", "-I" + str(UNIKEY)]
cmd += [str(path) for path in sources]
cmd += ["-luser32", "-lole32", "-loleaut32", "-luuid", "-ladvapi32", "-lnormaliz",
        "-o", str(output)]
subprocess.run(cmd, cwd=ROOT, env=env, check=True)
print(f"Built {output}")
