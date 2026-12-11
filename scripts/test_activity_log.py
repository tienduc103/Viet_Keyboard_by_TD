"""Activity log: rotation bounds, one record per line, and no path for typed text to reach it."""
from pathlib import Path
import os
import re
import shutil
import subprocess
import uuid

ROOT = Path(__file__).resolve().parents[1]
LINE = re.compile(r"^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}[+-]\d{2}:\d{2} (INFO|ERROR|DEBUG) \d+ \S")
# Variables that hold what the user typed or learned. None may appear in a log call.
TYPED_TEXT = ("composition.word", "composition.raw", "undoBefore", "undoAfter", "reviewSource", "reviewSuggestion",
              "reviewContext", "leftContext", "personalRows", "personalReviewRows", ".replacements[", ".protectedWords.begin",
              "before", "after", "chars[", "expectedTest", "learned")


def check_rotation():
    directory = ROOT / ".cache" / "activity-log-tests" / uuid.uuid4().hex
    directory.mkdir(parents=True)
    assert directory.resolve().is_relative_to((ROOT / ".cache").resolve())
    exe = Path(os.environ.get("VIETKB_HOST", ROOT / "build/VietKeyboard.exe"))
    try:
        result = subprocess.run([str(exe), "--log-self-test", str(directory)], capture_output=True, check=False, timeout=60)
        assert result.returncode == 0 and b"log-fixture-written" in result.stdout, result
        names = sorted(path.name for path in directory.iterdir())
        assert names == ["viet_keyboard.1.log", "viet_keyboard.2.log", "viet_keyboard.log"], names
        total = 0
        for path in directory.iterdir():
            size = path.stat().st_size
            total += size
            assert 0 < size <= 512 * 1024, (path.name, size)
        assert total <= 3 * 512 * 1024, total
        lines = (directory / "viet_keyboard.log").read_text(encoding="utf-8").splitlines()
        sanitized = [line for line in lines if "sanitize-fixture" in line]
        assert len(sanitized) == 1 and sanitized[0].endswith("sanitize-fixture one  two three"), sanitized
        for line in lines:
            assert LINE.match(line) or line.startswith("log.dropped "), line
        return 8
    finally:
        shutil.rmtree(directory)


def check_log_calls_carry_no_typed_text():
    # The host is one translation unit split across windows_host.cpp and native/host/.
    files = [ROOT / "native/windows_host.cpp"] + sorted((ROOT / "native/host").glob("*.hpp"))
    source = "\n".join(path.read_text(encoding="utf-8") for path in files)
    calls = re.findall(r"activityLog\.write\(.*?\);", source, flags=re.S)
    assert len(calls) >= 15, len(calls)
    for call in calls:
        for name in TYPED_TEXT:
            assert name not in call, (name, call)
    return len(calls)


def main():
    rotation = check_rotation()
    calls = check_log_calls_carry_no_typed_text()
    print(f"Activity log passed: {rotation} rotation checks, {calls} log calls without typed text")


if __name__ == "__main__":
    main()
