"""Generate inputs for `viet_keyboard_candidates.exe --verify/--bench` (docs/CANDIDATE_ENGINE.md).

`syllables.tsv` is every well-formed syllable from data/phonotactics.json with its
canonical Telex keys and a deterministic pseudo frequency. It is a scale fixture,
not a shipped dictionary: frequencies carry no linguistic meaning.
`queries.txt` holds the real dictionary words, their Telex keys and typo-shaped
mutations of both, for the real and the synthetic dictionary.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import sys
import unicodedata

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from viet_keyboard.syllable import ONSETS, QU_RHYMES, RHYMES, TONE_ROWS, is_syllable
from viet_keyboard.telex_inference import canonical_telex

LETTERS = "abcdefghijklmnopqrstuvwxyz"
TONED = {row[0]: row for row in TONE_ROWS}


def stable(value: str) -> int:
    return int.from_bytes(hashlib.sha256(value.encode("utf-8")).digest()[:4], "little")


def syllables() -> list[str]:
    found = set()
    for onset in ONSETS:
        for rhyme in RHYMES | QU_RHYMES:
            plain = onset + rhyme
            found.add(plain)
            for position, char in enumerate(plain):
                if char in TONED:
                    for tone in range(1, 6):
                        found.add(plain[:position] + TONED[char][tone] + plain[position + 1:])
    return sorted(word for word in found if is_syllable(word))


def mutations(word: str, alphabet: str) -> set[str]:
    """Typo shapes: drop, double, swap, substitute and insert one letter."""
    out = {word}
    for i in range(len(word)):
        out.add(word[:i] + word[i + 1:])
        out.add(word[:i] + word[i] + word[i:])
        if i + 1 < len(word):
            out.add(word[:i] + word[i + 1] + word[i] + word[i + 2:])
        letter = alphabet[stable(word + str(i)) % len(alphabet)]
        out.add(word[:i] + letter + word[i + 1:])
        out.add(word[:i] + letter + word[i:])
    return {item for item in out if item}


def skeleton(text: str) -> str:
    return "".join(c for c in unicodedata.normalize("NFD", text.replace("đ", "d"))
                   if not unicodedata.combining(c))


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, default=ROOT / ".cache" / "candidates")
    parser.add_argument("--sample", type=int, default=1500, help="synthetic syllables to mutate")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    words = json.loads((ROOT / "data/dictionary.json").read_text(encoding="utf-8"))
    synthetic = syllables()
    with (args.out / "syllables.tsv").open("w", encoding="utf-8", newline="\n") as handle:
        for word in synthetic:
            if not word.isascii():
                frequency = 60 + stable(word) % 41
                handle.write(f"{canonical_telex(word)}\t{word}\t{frequency}\n")
    sample = sorted(synthetic, key=stable)[:args.sample]
    marked = "ăâđêôơưàáảãạèéẻẽẹìíỉĩịòóỏõọùúủũụỳýỷỹỵ"
    queries: set[str] = set()
    for word in list(words) + sample:
        keys = canonical_telex(word)
        queries |= mutations(keys, LETTERS)
        queries |= mutations(word, marked + LETTERS)
        queries.add(skeleton(word))
    queries = {q for q in queries if q == q.lower() and 1 <= len(q) <= 16 and q.isalpha()}
    ordered = sorted(queries)
    (args.out / "queries.txt").write_text("\n".join(ordered) + "\n", encoding="utf-8", newline="\n")
    # Every eighth query: keeps the routine check against the slow linear oracle short.
    (args.out / "queries_sample.txt").write_text("\n".join(ordered[::8]) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(synthetic)} syllables, {len(queries)} queries -> {args.out}")


if __name__ == "__main__":
    main()
