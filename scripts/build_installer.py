"""Build the per-user Windows installer (Inno Setup 6) from the tested build\\VietKeyboard.exe.

Output: .work/releases/VietKeyboard-Setup-<version>.exe. The installer carries the exe,
license notices and a git archive of HEAD as corresponding source, so the tree must be
clean and the exe built from HEAD. Pass --allow-dirty only for a local trial build.
"""
from pathlib import Path
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "installer" / "VietKeyboard.iss"
EXE = ROOT / "build" / "VietKeyboard.exe"
WORK = ROOT / ".work" / "installer"
OUTPUT = ROOT / ".work" / "releases"


def find_iscc() -> Path:
    environment = os.environ.get
    candidates = [
        environment("VIETKB_ISCC", ""),
        str(Path(environment("LOCALAPPDATA", "")) / "Programs" / "Inno Setup 6" / "ISCC.exe"),  # winget --scope user
        str(Path(environment("ProgramFiles(x86)", "")) / "Inno Setup 6" / "ISCC.exe"),
        str(Path(environment("ProgramFiles", "")) / "Inno Setup 6" / "ISCC.exe"),
        shutil.which("ISCC") or "",
    ]
    for candidate in candidates:
        if candidate and Path(candidate).is_file():
            return Path(candidate)
    sys.exit("ISCC.exe not found. Install: winget install --id JRSoftware.InnoSetup -e --scope user")


def git(*arguments: str) -> str:
    return subprocess.run(["git", *arguments], cwd=ROOT, check=True, capture_output=True, text=True).stdout.strip()


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--allow-dirty", action="store_true", help="build even if tracked files differ from HEAD")
    options = parser.parse_args()

    if not EXE.is_file():
        sys.exit(f"Missing {EXE}: build it first (python scripts/build_windows.py)")
    version = re.search(r'HostVersion\[\]\s*=\s*"([^"]+)"', (ROOT / "native/host/constants.hpp").read_text(encoding="utf-8")).group(1)
    reported = subprocess.run([str(EXE), "--version"], capture_output=True, text=True).stdout.strip()
    if reported != version:
        sys.exit(f"{EXE.name} reports {reported!r}, source says {version!r}: rebuild before packaging")
    dirty = git("status", "--porcelain", "--untracked-files=no")
    if dirty and not options.allow_dirty:
        sys.exit("Tracked files differ from HEAD; commit first so the bundled source matches:\n" + dirty)

    commit = git("rev-parse", "--short=12", "HEAD")
    WORK.mkdir(parents=True, exist_ok=True)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for old in WORK.glob("VietKeyboard-source-*.zip"):
        old.unlink()
    source = WORK / f"VietKeyboard-source-{commit}.zip"
    git("archive", "--format=zip", f"--prefix=Viet_Keyboard_by_TD-{commit}/", "-o", str(source), "HEAD")

    iscc = find_iscc()
    subprocess.run([str(iscc), "/Q", f"/DAppVersion={version}", f"/DSourceArchive={source}", f"/DOutputDir={OUTPUT}", str(SCRIPT)], check=True)
    setup = OUTPUT / f"VietKeyboard-Setup-{version}.exe"
    print(f"{setup}\n  setup  sha256 {sha256(setup)}\n  exe    sha256 {sha256(EXE)}\n  source {source.name} (HEAD {commit}{', DIRTY' if dirty else ''})")


if __name__ == "__main__":
    main()
