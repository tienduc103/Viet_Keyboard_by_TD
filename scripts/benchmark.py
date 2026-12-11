"""Measure warmed core latency, separate from UI rendering and startup."""
from __future__ import annotations
import argparse
import json
from pathlib import Path
import platform
import sys
import subprocess
from time import perf_counter_ns

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from viet_keyboard.correction import Corrector
from viet_keyboard.engine import Engine
from viet_keyboard.session import TypingSession


def stats(samples):
    ordered = sorted(samples)
    return {"samples": len(samples), "p50_ms": round(ordered[len(ordered) // 2] / 1e6, 6),
            "p95_ms": round(ordered[int(len(ordered) * .95)] / 1e6, 6),
            "p99_ms": round(ordered[int(len(ordered) * .99)] / 1e6, 6),
            "max_ms": round(ordered[-1] / 1e6, 6)}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, default=ROOT / "docs" / "benchmark.json")
    args = parser.parse_args()
    corrector = Corrector()
    tokens = ("ngừoi", "đươc", "tôii", "người", "FPT", "hello", "bạ", "đưởc")
    for _ in range(200):
        for token in tokens:
            corrector.correct(token)
    correction = []
    for _ in range(2000):
        for token in tokens:
            start = perf_counter_ns()
            corrector.correct(token)
            correction.append(perf_counter_ns() - start)
    context_tokens = (("khoogn", ("tôi",)), ("khôgn", ("tôi",)), ("biêt", ("không",)),
                      ("hiêu", ("không",)), ("khoogn", ()), ("khoogn", ("mã",)),
                      ("hello", ("tôi",)), ("không", ("tôi",)))
    for _ in range(200):
        for token, left in context_tokens:
            corrector.correct(token, left_context=left)
    contextual = []
    for _ in range(2000):
        for token, left in context_tokens:
            start = perf_counter_ns()
            corrector.correct(token, left_context=left)
            contextual.append(perf_counter_ns() - start)
    keys = []
    with Engine() as engine:
        for repeat in range(2200):
            engine.reset()
            current = ""
            for char in "tooi dduowcj gox tieengs Vieetj ":
                start = perf_counter_ns()
                current = engine.feed(char, current)
                if repeat >= 200:
                    keys.append(perf_counter_ns() - start)
    sessions = []
    for _ in range(200):
        session = TypingSession(corrector=corrector)
        start = perf_counter_ns()
        assert session.type_text("tooi dduowcj ngừoi tôii FPT hello ") == "tôi được người tôi FPT hello "
        sessions.append(perf_counter_ns() - start)
        session.close()
    result = {"platform": platform.platform(), "python": platform.python_version(),
              "dictionary_words": len(corrector.words), "rules": len(corrector.rules),
              "context_typo_sources": len(corrector.context_rules),
              "engine_keystroke": stats(keys), "boundary_correction": stats(correction),
              "contextual_correction": stats(contextual),
              "short_paragraph": stats(sessions),
              "scope": "Warm microbenchmark; excludes DLL loading, index construction, UI debounce/rendering and cross-app input."}
    native = ROOT / "build" / "VietKeyboard.exe"
    if sys.platform == "win32" and native.is_file():
        result["native_contextual_correction"] = json.loads(subprocess.check_output(
            [str(native), "--benchmark-context"], encoding="utf-8"))
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result, ensure_ascii=True, indent=2))


if __name__ == "__main__":
    main()
