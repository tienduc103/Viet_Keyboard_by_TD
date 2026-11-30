"""Package source, notices, tested DLL and Windows host; exclude caches/state."""
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT.parent / "Ban phim VietGPT-MVP.zip"
with zipfile.ZipFile(OUTPUT, "w", zipfile.ZIP_DEFLATED) as archive:
    for path in sorted(ROOT.rglob("*")):
        if not path.is_file():
            continue
        relative = path.relative_to(ROOT)
        if any(part in (".git", ".cache", ".sentry-native", "__pycache__", "build-cmake", "build-next", "state") for part in relative.parts):
            continue
        if relative.parts[0] == "build" and path.name not in ("vietgpt_engine.dll", "VietGPT.exe", "VietGPT.TSF.dll"):
            continue
        archive.write(path, ROOT.name + "/" + relative.as_posix())
print(OUTPUT)
