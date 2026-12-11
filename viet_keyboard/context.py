"""Small, authored context allowlist. No corpus, model or user-text storage."""
from __future__ import annotations
from dataclasses import dataclass
import json
from pathlib import Path
import unicodedata

MAX_LEFT_WORDS = 3


@dataclass(frozen=True)
class ContextRule:
    target: str
    left: tuple[str, ...]


def load_context_rules(path: Path, words, english) -> dict[str, tuple[ContextRule, ...]]:
    data = json.loads(path.read_text(encoding="utf-8"))
    if (not isinstance(data, dict) or type(data.get("version")) is not int or
            data["version"] != 1 or set(data) != {"version", "rules"} or
            not isinstance(data["rules"], list) or not data["rules"]):
        raise ValueError("Unsupported context rule format")
    index: dict[str, list[ContextRule]] = {}

    def valid_token(word):
        return (isinstance(word, str) and 0 < len(word) <= 32 and word.isalpha() and
                word == word.lower() and word == unicodedata.normalize("NFC", word))

    for rule in data["rules"]:
        if not isinstance(rule, dict) or set(rule) != {"sources", "target", "left"}:
            raise ValueError("Invalid context rule fields")
        target = rule["target"]
        if not valid_token(target) or target not in words or target in english:
            raise ValueError("Context target must be a known Vietnamese word")
        if (not isinstance(rule["sources"], list) or not rule["sources"] or
                not isinstance(rule["left"], list) or not rule["left"]):
            raise ValueError("Context rules need sources and nonempty left context")
        for source in rule["sources"]:
            if not valid_token(source) or source in words or source in english:
                raise ValueError("Context source must be an unprotected typo, not a valid word")
            for left in rule["left"]:
                if (not isinstance(left, list) or not 1 <= len(left) <= MAX_LEFT_WORDS or
                        any(not valid_token(w) or w not in words or w in english for w in left)):
                    raise ValueError("Context prefix must contain 1–3 known Vietnamese words")
                entry = ContextRule(target, tuple(left))
                if entry not in index.setdefault(source, []):
                    index[source].append(entry)
    return {source: tuple(entries) for source, entries in index.items()}
