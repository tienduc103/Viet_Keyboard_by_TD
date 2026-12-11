"""Build the standalone Windows host with the same portable compiler."""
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
    raise SystemExit('Set ZIG_EXE to a Zig 0.13.0 executable.')
env = build_env()
# The running host locks its exe; VG_HOST_OUTPUT builds a test copy next to it.
output = Path(os.environ.get('VG_HOST_OUTPUT', ROOT / 'build/VietKeyboard.exe'))
output.parent.mkdir(exist_ok=True)
# windows_host.cpp includes native/host/*.hpp: one translation unit for the host.
sources = [ROOT / 'native/windows_host.cpp'] + UNIKEY_SOURCES
cmd = [zig, 'c++', '-target', 'x86_64-windows-gnu', '-std=c++17', '-O2', '-g',
       '-DUNIKEYHOOK', '-UWIN32', '-I' + str(UNIKEY), '-municode', '-Wl,--subsystem,windows']
cmd += [str(path) for path in sources]
cmd += ['-luser32','-lgdi32','-lshell32','-lole32','-loleaut32','-luuid','-ladvapi32','-lnormaliz','-lwtsapi32','-lcrypt32',
        '-o', str(output)]
subprocess.run(cmd, cwd=ROOT, env=env, check=True)
print(f'Built {output}')
