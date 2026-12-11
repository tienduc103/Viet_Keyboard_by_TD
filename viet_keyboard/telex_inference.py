"""Conservative canonical Telex keys used to infer a new typo locally."""
from __future__ import annotations

from collections import Counter
import unicodedata

TONE_KEYS = {
    "\N{COMBINING ACUTE ACCENT}": "s",
    "\N{COMBINING GRAVE ACCENT}": "f",
    "\N{COMBINING HOOK ABOVE}": "r",
    "\N{COMBINING TILDE}": "x",
    "\N{COMBINING DOT BELOW}": "j",
}
MODIFIER_KEYS = {
    ("a", "\N{COMBINING BREVE}"): "aw",
    ("a", "\N{COMBINING CIRCUMFLEX ACCENT}"): "aa",
    ("e", "\N{COMBINING CIRCUMFLEX ACCENT}"): "ee",
    ("o", "\N{COMBINING CIRCUMFLEX ACCENT}"): "oo",
    ("o", "\N{COMBINING HORN}"): "ow",
    ("u", "\N{COMBINING HORN}"): "uw",
}
STRONG_SEQUENCES = ("aa", "aw", "ee", "oo", "ow", "uw", "dd")


def has_strong_telex_sequence(value: str) -> bool:
    return any(sequence in value for sequence in STRONG_SEQUENCES)


def canonical_telex(word: str) -> str:
    """Return one deterministic Telex spelling, with the tone key at the end."""
    output: list[str] = []
    tone = ""
    for character in unicodedata.normalize("NFC", word).lower():
        if character == "đ":
            output.append("dd")
            continue
        decomposed = unicodedata.normalize("NFD", character)
        base, marks = decomposed[0], decomposed[1:]
        output.append(next((MODIFIER_KEYS[(base, mark)] for mark in marks
                            if (base, mark) in MODIFIER_KEYS), base))
        for mark in marks:
            tone = TONE_KEYS.get(mark, tone)
    return "".join(output) + tone


def strong_telex_evidence(source: str, candidate_keys: str, distance: int) -> bool:
    """Reject ordinary Latin near-matches and tightly constrain distance-two inference."""
    if not has_strong_telex_sequence(source):
        return False
    if not has_strong_telex_sequence(candidate_keys):
        return False
    source_counts, target_counts = Counter(source), Counter(candidate_keys)
    if distance == 1:
        # A replaced letter is how English collides with keys (tool/tooi, hook/hoom);
        # only an inserted, dropped or swapped letter is evidence of a slip.
        return len(source) != len(candidate_keys) or source_counts == target_counts
    if distance != 2 or len(source) != len(candidate_keys) + 1:
        return False
    return (sum((source_counts - target_counts).values()) == 1 and
            not (target_counts - source_counts))


def _reduced_letters(value: str) -> Counter:
    """Letters left once Telex modifiers are ignored: drop `w`, merge aa/ee/oo/dd."""
    value = value.replace("w", "")
    for letter in "aeod":
        value = value.replace(letter * 2, letter)
    return Counter(value)


def review_telex_evidence(source: str, candidate_keys: str, distance: int) -> bool:
    """Evidence for offering a suggestion, never for applying it automatically."""
    if not 1 <= distance <= 2:
        return False
    source_counts, target_counts = _reduced_letters(source), _reduced_letters(candidate_keys)
    return sum(((source_counts - target_counts) + (target_counts - source_counts)).values()) <= 1
