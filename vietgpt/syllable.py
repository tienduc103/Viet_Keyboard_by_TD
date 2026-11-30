"""Vietnamese syllable structure check: onset + rhyme + tone, no word list.

A token that is already a well-formed syllable must never be rewritten by
inference: `cô`, `cửa`, `mời` differ from `có`, `của`, `mới` by meaning, not by
spelling, and only context could tell them apart. The check is deliberately
permissive: wrongly calling a typo "valid" costs one missed correction, wrongly
calling a word "invalid" can corrupt the user's text.
`native/windows_core.hpp` implements the same rules over the same JSON data;
`tests/syllable_cases.json` holds the fixtures both must agree on.
"""
from __future__ import annotations
import json
from pathlib import Path
import unicodedata

_DATA = json.loads((Path(__file__).resolve().parents[1] / "data/phonotactics.json").read_text(encoding="utf-8"))
ONSETS = frozenset(_DATA["onsets"])
RHYMES = frozenset(_DATA["rhymes"])
QU_RHYMES = frozenset(_DATA["qu_rhymes"]) | RHYMES
# Each row is one vowel with tones in this order: level, grave, acute, hook, tilde, dot.
TONE_ROWS = ("aàáảãạ", "ăằắẳẵặ", "âầấẩẫậ", "eèéẻẽẹ", "êềếểễệ", "iìíỉĩị",
             "oòóỏõọ", "ôồốổỗộ", "ơờớởỡợ", "uùúủũụ", "ưừứửữự", "yỳýỷỹỵ")
_TONED = {char: (row[0], tone) for row in TONE_ROWS for tone, char in enumerate(row)}
_VOWELS = frozenset(row[0] for row in TONE_ROWS)
_MODIFIED = "ăâêôơư"
_FRONT = "eêiy"
_LEVEL, _ACUTE, _DOT = 0, 2, 5
_STOP_CODAS = ("c", "ch", "p", "t")
MAX_SYLLABLE_LENGTH = 8


def _tone_allowed(rhyme: str, position: int) -> bool:
    """Accept both `hòa`/`hoà` and `thúy`/`thuý`, reject `cuả`, `ngừơi`, `chíêu`."""
    vowels = ""
    for char in rhyme:
        if char not in _VOWELS:
            break
        vowels += char
    if position >= len(vowels):
        return False
    if len(vowels) == 1:
        return True
    if "ơ" in vowels and "ư" in vowels:
        return vowels[position] == "ơ"
    if any(vowel in _MODIFIED for vowel in vowels):
        return vowels[position] in _MODIFIED
    if len(vowels) < len(rhyme):  # Closed rhyme: the last vowel carries the tone.
        return position == len(vowels) - 1 or (vowels == "oo" and position == 0)
    if len(vowels) == 3:
        return position == 1
    return vowels in ("oa", "oe", "uy") or position == 0


def _parts_valid(onset: str, rhyme: str, tone: int, position: int) -> bool:
    if tone != _LEVEL and position < 0:
        return False  # The tone sits on a letter the onset absorbed.
    first = rhyme[:1]
    if onset == "gi":
        # `gi` absorbs the `i` of `iê`: giếng = gi + ếng.
        if first not in _VOWELS or first == "i":
            return False
        if rhyme not in RHYMES:
            rhyme, position = "i" + rhyme, position + 1
            if rhyme not in RHYMES:
                return False
    elif onset == "qu":
        if not first or first in "ouư" or rhyme not in QU_RHYMES:
            return False
    elif onset == "g" and first == "i":
        # `gì`, `gin`: this `i` is the vowel, since no other vowel follows it.
        if rhyme not in RHYMES or rhyme[1:2] in _VOWELS:
            return False
    else:
        if rhyme not in RHYMES:
            return False
        if onset in ("k", "gh", "ngh") and first not in _FRONT:
            return False
        if onset in ("gh", "ngh") and first == "y":
            return False
        if onset in ("c", "ng", "g") and first in _FRONT:
            return False
        if onset == "c" and rhyme[:2] in ("oa", "oă", "oe"):
            return False  # Spelled with `qu`.
    if rhyme.endswith(_STOP_CODAS) and tone not in (_ACUTE, _DOT):
        return False
    return tone == _LEVEL or _tone_allowed(rhyme, position)


def is_syllable(word: str) -> bool:
    """True when a lowercase token has the structure of one Vietnamese syllable."""
    word = unicodedata.normalize("NFC", word)
    if not word or len(word) > MAX_SYLLABLE_LENGTH:
        return False
    plain, tone, tone_index = "", _LEVEL, -1
    for index, char in enumerate(word):
        if char in _TONED:
            base, mark = _TONED[char]
            if mark != _LEVEL:
                if tone != _LEVEL:
                    return False
                tone, tone_index = mark, index
            plain += base
        elif char in "bcdđghklmnpqrstvx":
            plain += char
        else:
            return False
    for size in (3, 2, 1, 0):  # Longest onset first; `gi`/`g` may both apply.
        if len(plain) >= size and plain[:size] in ONSETS:
            position = tone_index - size if tone_index >= 0 else -1
            if _parts_valid(plain[:size], plain[size:], tone, position):
                return True
    return False
