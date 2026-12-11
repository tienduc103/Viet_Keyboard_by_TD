"""Build build/viet_keyboard_candidates.exe, the candidate-index oracle test and benchmark."""
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).parent))
from generate_native_data import main as generate
from toolchain import ROOT, build_env, find_zig

generate()
zig = find_zig()
if not zig:
    raise SystemExit('Set ZIG_EXE to a Zig 0.13.0 executable.')
output = ROOT / 'build/viet_keyboard_candidates.exe'
output.parent.mkdir(exist_ok=True)
cmd = [zig, 'c++', '-target', 'x86_64-windows-gnu', '-std=c++17', '-O2', '-municode',
       str(ROOT / 'native/candidate_tool.cpp'), '-lnormaliz', '-lpsapi', '-o', str(output)]
subprocess.run(cmd, cwd=ROOT, env=build_env(), check=True)
print(f'Built {output}')
