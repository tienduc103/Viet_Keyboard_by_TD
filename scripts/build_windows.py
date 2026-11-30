"""Build the standalone Windows host with the same portable compiler."""
import os
import shutil
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).parent))
from generate_native_data import main as generate
ROOT = Path(__file__).resolve().parents[1]
generate()
zig = os.environ.get('ZIG_EXE', shutil.which('zig'))
if not zig:
    choices = list((ROOT.parents[1] / 'work/toolchain').glob('zig-*/zig.exe'))
    zig = str(choices[0]) if choices else None
if not zig:
    raise SystemExit('Set ZIG_EXE to a Zig 0.13.0 executable.')
workspace_work = ROOT.parents[1] / 'work'
cache = Path(os.environ.get('VG_BUILD_CACHE', workspace_work / 'zig-build-cache'
             if workspace_work.is_dir() else ROOT / '.cache/zig'))
cache.mkdir(parents=True, exist_ok=True)
# The running host locks its exe; VG_HOST_OUTPUT builds a test copy next to it.
output = Path(os.environ.get('VG_HOST_OUTPUT', ROOT / 'build/VietGPT.exe'))
output.parent.mkdir(exist_ok=True)
source = ROOT / 'third_party/unikey'
sources = [ROOT / 'native/windows_host.cpp'] + [source / (name + '.cpp') for name in
           ('byteio','charset','convert','data','inputproc','mactab','pattern','ukengine')]
cmd = [zig, 'c++', '-target', 'x86_64-windows-gnu', '-std=c++17', '-O2', '-g',
       '-DUNIKEYHOOK', '-UWIN32', '-I' + str(source), '-municode', '-Wl,--subsystem,windows']
cmd += [str(path) for path in sources]
cmd += ['-luser32','-lgdi32','-lshell32','-lole32','-loleaut32','-luuid','-ladvapi32','-lnormaliz','-lwtsapi32',
        '-o', str(output)]
env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(cache), ZIG_LOCAL_CACHE_DIR=str(cache / 'local'))
subprocess.run(cmd, cwd=ROOT, env=env, check=True)
print(f'Built {output}')
