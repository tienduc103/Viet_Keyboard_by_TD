"""Exercise personal-manager focus restoration with an isolated local file."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import uuid

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from viet_keyboard.personal import PersonalStore


def main():
    directory = ROOT / ".cache" / "personal-focus-tests" / uuid.uuid4().hex
    directory.mkdir(parents=True)
    assert directory.resolve().is_relative_to((ROOT / ".cache").resolve())
    path = directory / "focus.tsv"
    store = PersonalStore(path)
    store.update("protect", "can")
    store.update("replace", "khoong", "không")
    store.update("replace", "tieesng", "tiếng")
    store.update("review", "chieuf", "chiều", context="theo")
    store.update("review", "chowf", "chờ", context="tôi")
    store.update("review", "danhf", "dành", context="tôi")
    env = dict(os.environ, VIETKB_PERSONAL_FILE=str(path))
    exe = Path(os.environ.get("VIETKB_HOST", ROOT / "build/VietKeyboard.exe"))
    try:
        status = subprocess.run([str(exe), "--status"], capture_output=True, check=False)
        # 1 means not running. 2 means a host is running but does not answer (older elevated build).
        if status.returncode != 1:
            raise RuntimeError("Hãy thoát Viet Keyboard by TD trước khi chạy personal focus integration test.")
        result = subprocess.run(
            [str(exe), "--integration-test-personal-focus"],
            env=env,
            capture_output=True,
            check=False,
            timeout=15,
        )
        output = result.stdout.decode("utf-8", errors="replace").strip()
        if result.returncode or "Personal manager focus integration passed: 6 checks" not in output:
            raise RuntimeError(output or f"Personal focus harness failed with exit code {result.returncode}")
        print(output)
    finally:
        shutil.rmtree(directory)


if __name__ == "__main__":
    main()
