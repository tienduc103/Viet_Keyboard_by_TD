"""Conservative boundary correction with NFC, rules and indexed edit distance."""
from __future__ import annotations
from dataclasses import dataclass
import json
from pathlib import Path
import re
import unicodedata
from .context import MAX_LEFT_WORDS, load_context_rules
from .personal import PersonalData, PersonalStore, personal_word
from .syllable import is_syllable
from .telex_inference import canonical_telex, has_strong_telex_sequence, review_telex_evidence, strong_telex_evidence

DATA = Path(__file__).resolve().parents[1] / "data"


def nfc(text: str) -> str:
    return unicodedata.normalize("NFC", text)


def skeleton(text: str) -> str:
    return "".join(c for c in unicodedata.normalize("NFD", text.replace("đ", "d"))
                   if not unicodedata.combining(c))


def edit_distance(a: str, b: str, limit: int = 2) -> int:
    """Bounded optimal-string-alignment distance (adjacent swaps cost one)."""
    if abs(len(a) - len(b)) > limit:
        return limit + 1
    previous_previous = None
    previous = list(range(len(b) + 1))
    for i, char_a in enumerate(a, 1):
        current = [i]
        for j, char_b in enumerate(b, 1):
            cost = int(char_a != char_b)
            value = min(previous[j] + 1, current[j - 1] + 1, previous[j - 1] + cost)
            if previous_previous is not None and i > 1 and j > 1 and a[i - 1] == b[j - 2] and a[i - 2] == b[j - 1]:
                value = min(value, previous_previous[j - 2] + 1)
            current.append(value)
        previous_previous, previous = previous, current
    return min(previous[-1], limit + 1)


def deletes(word: str) -> set[str]:
    return {word} | {word[:i] + word[i + 1:] for i in range(len(word))}


@dataclass(frozen=True)
class Decision:
    original: str
    replacement: str
    reason: str
    suggestions: tuple[str, ...] = ()

    @property
    def changed(self) -> bool:
        return self.original != self.replacement


class Corrector:
    def __init__(self, data: Path = DATA, protected_words=(), personal_store: PersonalStore | None = None):
        self.words = {nfc(k): int(v) for k, v in json.loads((data / "dictionary.json").read_text(encoding="utf-8")).items()}
        self.rules = json.loads((data / "rules.json").read_text(encoding="utf-8"))
        self.protected = {nfc(w).casefold() for w in protected_words}
        self.english = set(json.loads((data / "english.json").read_text(encoding="utf-8")))
        self.uppercase_codes = set(json.loads((data / "uppercase_codes.json").read_text(encoding="utf-8")))
        self.context_rules = load_context_rules(data / "context_rules.json", self.words, self.english)
        self.personal_store = personal_store
        self.personal = PersonalData()
        self.personal_error = ""
        self.personal_words: set[str] = set()
        if personal_store:
            try:
                self.personal = personal_store.load()
            except (OSError, ValueError) as exc:
                self.personal_error = str(exc)
        self._refresh_personal_words()
        self.telex_candidates = tuple((canonical_telex(word), word, frequency)
                                      for word, frequency in self.words.items()
                                      if not word.isascii() and frequency >= 80)
        # Accentless spelling -> candidates, so `khong` finds `không` without folding every target per word.
        self.telex_by_skeleton: dict[str, tuple[tuple[str, int], ...]] = {}
        for _, target, frequency in self.telex_candidates:
            key = skeleton(target)
            self.telex_by_skeleton[key] = (*self.telex_by_skeleton.get(key, ()), (target, frequency))
        self.index: dict[str, set[str]] = {}
        self.folded: dict[str, set[str]] = {}
        for word in self.words:
            for key in deletes(word):
                self.index.setdefault(key, set()).add(word)
            self.folded.setdefault(skeleton(word), set()).add(word)
        for source, target in self.rules.items():
            if target not in self.words or source == target:
                raise ValueError(f"Invalid correction rule: {source}")

    def _refresh_personal_words(self) -> None:
        # Targets the user chose are never rewritten again.
        self.personal_words = {target.lower() for target in self.personal.replacements.values()}

    def protect(self, word: str) -> None:
        self.protected.add(nfc(word).casefold())

    def learn_undo(self, word: str) -> None:
        self.protect(word)
        if self.personal_store and self.personal.learning:
            try:
                self.personal = self.personal_store.update("undo", word)
                self._refresh_personal_words()
                self.personal_error = ""
            except (OSError, ValueError) as exc:
                self.personal_error = str(exc)

    def learn_correction(self, source: str, target: str) -> None:
        """Persist a context-independent correction pair when opt-in learning is enabled."""
        if not self.personal_store or not self.personal.learning:
            return
        source, target = personal_word(source), personal_word(target, target=True)
        if source == target or self.personal.replacements.get(source) == target:
            return
        # Never turn a context-only decision into an unconditional personal rule.
        if self.correct(source).replacement != target:
            return
        try:
            self.personal = self.personal_store.update("auto-replace", source, target)
            self._refresh_personal_words()
            self.personal_error = ""
        except (OSError, ValueError) as exc:
            self.personal_error = str(exc)

    def remember_suspicion(self, source: str, suggestions: tuple[str, ...], left_context: tuple[str, ...]) -> None:
        """Queue one bounded local review row; the user still decides whether to learn it."""
        if not self.personal_store or not self.personal.learning or not suggestions:
            return
        # Suggestions may still help a UI, but a well-formed word is not a suspect.
        # Two letters are chat shorthand (đc, đt), not typos.
        if not source.isascii() and (len(source) < 3 or is_syllable(nfc(source).lower())):
            return
        try:
            if (personal_word(source), personal_word(suggestions[0], target=True)) in self.personal.dismissed_reviews:
                return
            self.personal = self.personal_store.update(
                "review", source, suggestions[0], context=" ".join(left_context[-MAX_LEFT_WORDS:]))
            self.personal_error = ""
        except (OSError, ValueError) as exc:
            self.personal_error = str(exc)

    def update_personal(self, kind: str, source="", target="", *, learning=True) -> None:
        if not self.personal_store:
            raise ValueError("Chưa chọn file từ điển cá nhân.")
        if kind == "replace" and (personal_word(source) in self.words or personal_word(source) in self.english):
            raise ValueError("Giữ nguyên từ đã hợp lệ hoặc thuộc danh sách English.")
        self.personal = self.personal_store.update(kind, source, target, learning=learning)
        self._refresh_personal_words()
        if kind in ("forget", "replace"):
            self.protected.discard(nfc(source).lower())
        self.personal_error = ""

    def excluded_word(self, word: str) -> bool:
        return nfc(word).casefold() in self.protected or nfc(word).lower() in self.personal.protected

    def protected_word(self, word: str) -> bool:
        return self.excluded_word(word) or nfc(word).lower() in self.personal_words

    def is_protected(self, token: str) -> bool:
        return (not token or len(token) > 32 or token != token.lower() or
                not token.isalpha() or self.protected_word(token) or
                token.casefold() in self.english)

    def candidates(self, word: str) -> tuple[str, ...]:
        pool = set(self.folded.get(skeleton(word), ()))
        for key in deletes(word):
            pool.update(self.index.get(key, ()))
        # Rank the whole pool; cutting it alphabetically first could drop the best match.
        ranked = [(edit_distance(word, candidate), int(skeleton(word) != skeleton(candidate)),
                   -self.words[candidate], candidate) for candidate in pool]
        return tuple(item[3] for item in sorted(ranked) if 0 < item[0] <= 2)[:3]

    def review_candidates(self, word: str) -> tuple[str, ...]:
        """Broader dictionary suggestions for manual review; never auto-applied."""
        word = nfc(word)
        if self.is_protected(word) or word in self.words or word in self.rules or not 2 <= len(word) <= 16:
            return ()
        if not word.isascii():
            return () if len(word) < 3 or is_syllable(word) else self.candidates(word)
        # Marks left out: `khong` for `không`. Valid syllables stay suggestions only.
        ranked = [(0, -frequency, target) for target, frequency in self.telex_by_skeleton.get(word, ())
                  if (word, target) not in self.personal.dismissed_reviews]
        if not ranked and len(word) >= 4:
            for keys, target, frequency in self.telex_candidates:
                if not keys or keys[0] != word[0] or abs(len(keys) - len(word)) > 2:
                    continue
                distance = edit_distance(word, keys, 2)
                if review_telex_evidence(word, keys, distance) and (word, target) not in self.personal.dismissed_reviews:
                    ranked.append((distance, -frequency, target))
        result = []
        for _, _, target in sorted(ranked):
            if target not in result:
                result.append(target)
        return tuple(result[:3])

    def infer_novel(self, word: str) -> str | None:
        """Infer one high-confidence target from a new Telex/accent typo."""
        if (not self.personal.learning or not 2 <= len(word) <= 16 or
                not word.isalpha() or word != word.lower()):
            return None
        # A well-formed syllable may be a different word; only an invalid token is a typo.
        if is_syllable(word):
            return None
        if not word.isascii():
            targets = {target for target in self.folded.get(skeleton(word), ())
                       if self.words[target] >= 80 and target != word and
                       edit_distance(word, target, 1) == 1}
            return next(iter(targets)) if len(targets) == 1 else None
        if len(word) < 4:
            return None
        if not has_strong_telex_sequence(word):
            return None
        ranked = []
        for keys, target, frequency in self.telex_candidates:
            if not keys or keys[0] != word[0] or abs(len(keys) - len(word)) > 2:
                continue
            distance = edit_distance(word, keys, 2)
            if distance <= 2 and strong_telex_evidence(word, keys, distance):
                ranked.append((distance, -frequency, target))
        if not ranked:
            return None
        ranked.sort()
        best_distance = ranked[0][0]
        targets = {target for distance, _, target in ranked if distance == best_distance}
        return next(iter(targets)) if len(targets) == 1 else None

    def advance_context(self, left: tuple[str, ...], token: str, delimiter: str) -> tuple[str, ...]:
        """Keep at most three known words; punctuation/foreign tokens break context."""
        if delimiter and any(c != " " for c in delimiter):
            return ()
        if not token:
            return left
        word = nfc(token).lower()
        # Permit sentence-initial capitalization, never arbitrary mixed case.
        if (token not in (token.lower(), token.capitalize()) or word not in self.words or
                word in self.english or self.excluded_word(word)):
            return ()
        return (*left, word)[-MAX_LEFT_WORDS:]

    def correct(self, token: str, *, boundary: bool = True, enabled: bool = True,
                left_context: tuple[str, ...] = ()) -> Decision:
        if not enabled or not boundary:
            return Decision(token, token, "disabled" if not enabled else "composing")
        word = nfc(token)
        if self.is_protected(word):
            return Decision(token, token, "protected")
        if word in self.words:
            return Decision(token, token, "known-word")
        if word in self.personal.replacements:
            target = self.personal.replacements[word]
            return Decision(token, target, "personal-rule", (target,))
        if word in self.rules:
            target = self.rules[word]
            return Decision(token, target, "verified-rule", (target,))
        context = tuple(nfc(w).lower() for w in left_context[-MAX_LEFT_WORDS:])
        entries = self.context_rules.get(word, ())
        targets = sorted({entry.target for entry in entries if not self.excluded_word(entry.target)})
        matched = {entry.target for entry in entries if entry.target in targets and
                   len(context) >= len(entry.left) and context[-len(entry.left):] == entry.left}
        if len(matched) == 1:
            target = next(iter(matched))
            return Decision(token, target, "verified-context", (target,))
        if targets:
            # Missing or conflicting evidence is never enough to rewrite a token.
            suggestions = tuple(target for target in targets if (word, target) not in self.personal.dismissed_reviews)[:3]
            return Decision(token, token, "suggest-only" if suggestions else "unknown", suggestions)
        inferred = self.infer_novel(word)
        if inferred:
            return Decision(token, inferred, "novel-inference", (inferred,))
        # Accentless unknown words might be English, a name, or a ticker.
        if word.isascii():
            suggestions = self.review_candidates(word)
            return Decision(token, token, "suggest-only" if suggestions else "unknown-latin", suggestions)
        suggestions = self.candidates(word)
        # A small dictionary is not evidence that an unknown token is wrong.
        return Decision(token, token, "suggest-only" if suggestions else "unknown", suggestions)

    def correct_text(self, text: str, *, enabled: bool = True) -> str:
        """Correct supplied Unicode text, preserving spacing; never run Telex again."""
        left: tuple[str, ...] = ()
        output = []
        for item in re.findall(r"\S+|\s+", text):
            if item.isspace():
                left = self.advance_context(left, "", item)
                output.append(item)
                continue
            token = item.rstrip(".,!?;:")
            suffix = item[len(token):]
            decision = self.correct(token, enabled=enabled, left_context=left)
            output.append(decision.replacement + suffix)
            left = self.advance_context(left, decision.replacement, suffix)
        return "".join(output)
