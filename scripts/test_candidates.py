"""Differential test of the native candidate index against the linear oracle.

Runs build/viet_keyboard_candidates.exe --verify on the shipped table and on every
well-formed syllable (docs/CANDIDATE_ENGINE.md). The syllable run checks every
eighth query unless `--full` is given. Build the tool first with
scripts/build_candidate_tool.py.
"""
from pathlib import Path
import json
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / "build" / "viet_keyboard_candidates.exe"
OUT = ROOT / ".cache" / "candidates"


def main() -> int:
    if not TOOL.is_file():
        print(f"Missing {TOOL}; run scripts/build_candidate_tool.py")
        return 1
    subprocess.run([sys.executable, str(ROOT / "scripts" / "candidate_corpus.py"), "--out", str(OUT)], check=True)
    failed = False
    full = "--full" in sys.argv
    runs = (("built-in table", "queries.txt", []),
            ("all syllables", "queries.txt" if full else "queries_sample.txt", [str(OUT / "syllables.tsv")]))
    for label, queries, extra in runs:
        run = subprocess.run([str(TOOL), "--verify", str(OUT / queries), *extra],
                             capture_output=True, text=True, encoding="utf-8")
        lines = run.stdout.strip().splitlines()
        result = json.loads(lines[-1]) if lines and lines[-1].startswith("{") else {}
        ok = run.returncode == 0 and result.get("mismatches") == 0
        failed |= not ok
        print(f"{'OK  ' if ok else 'FAIL'} {label}: {lines[-1] if lines else run.stderr.strip()}")
        for line in lines[:-1]:
            print("     " + line)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
