"""Foreground Windows harness with real key events, isolated from the user's state.

Needs: Viet Keyboard by TD and other input methods closed, Caps Lock off, hands off the keyboard for
about a minute. Refuses to report success unless the harness printed its own pass line.
Afterwards checks that the activity log recorded the run without any of the typed text.
"""
from pathlib import Path
import ctypes
import os
import shutil
import subprocess
import sys
import uuid

ROOT = Path(__file__).resolve().parents[1]
EXE = Path(os.environ.get("VIETKB_HOST", ROOT / "build/VietKeyboard.exe"))
VK_CAPITAL = 0x14
# Strings the harness types or produces. None of them may appear in the log.
TYPED = ("tooi", "tôi", "dduowcj", "được", "gox", "tieengs", "tiếng", "Vieetj", "khoogn", "không", "bieets", "biết",
         "neesuu", "nếu", "looixi", "lỗi", "suwa", "sửa", "thuwr", "thử", "nguoif", "người", "bizt", "khongg", "DDI", "BOOK")


def harness(arguments, env, *expected):
    print("  chạy", " ".join(arguments), flush=True)
    result = subprocess.run([str(EXE), *arguments], env=env, capture_output=True, check=False, timeout=180)
    output = result.stdout.decode("utf-8", errors="replace").strip()
    if result.returncode or not any(line in output for line in expected):
        raise SystemExit(f"Harness không đạt (exit {result.returncode}): {output or '<không có output>'}")
    print("  " + output.splitlines()[-1], flush=True)
    return output


def main():
    status = subprocess.run([str(EXE), "--status"], capture_output=True, check=False)
    if status.returncode != 1:
        raise SystemExit("Hãy thoát Viet Keyboard by TD (Ctrl+Shift+F12) trước khi chạy harness.")
    if ctypes.windll.user32.GetKeyState(VK_CAPITAL) & 1:
        raise SystemExit("Hãy tắt Caps Lock trước khi chạy harness.")
    directory = ROOT / ".cache" / "integration-tests" / uuid.uuid4().hex
    directory.mkdir(parents=True)
    assert directory.resolve().is_relative_to((ROOT / ".cache").resolve())
    base = {key: value for key, value in os.environ.items() if key != "VIETKB_PERSONAL_FILE"}
    try:
        env = dict(base, VIETKB_STATE_DIR=str(directory))
        harness(["--integration-test"], env, "Windows input integration passed")
        log = (directory / "logs" / "viet_keyboard.log").read_text(encoding="utf-8")
        for needle in ("host.start", "stats reason=exit", "host.stop"):
            assert needle in log, f"Log thiếu {needle}"
        leaked = [word for word in TYPED if word in log]
        assert not leaked, f"Log chứa chữ đã gõ: {leaked}"
        print("  log có đủ bản ghi và không chứa chữ đã gõ", flush=True)
        learning = dict(base, VIETKB_STATE_DIR=str(directory), VIETKB_PERSONAL_FILE=str(directory / "personal.tsv"))
        harness(["--integration-test-learning"], learning, "Learning integration passed")
        harness(["--integration-test-learning"], learning, "Learning restart integration passed")
        log = (directory / "logs" / "viet_keyboard.log").read_text(encoding="utf-8")
        leaked = [word for word in TYPED if word in log]
        assert not leaked, f"Log chứa chữ đã gõ: {leaked}"
        print("Windows harness passed", flush=True)
    finally:
        shutil.rmtree(directory, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
