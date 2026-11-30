"""Append-only local typing host; no global hooks or access to other apps."""
from __future__ import annotations
from dataclasses import dataclass
from .correction import Corrector, Decision
from .engine import Engine

TRAILING = ".,!?;:)]}\"'"


@dataclass
class Commit:
    original: str
    output: str
    delimiter: str
    decision: Decision
    raw: str = ""


class TypingSession:
    def __init__(self, method="telex", corrector=None, enabled=True):
        if method not in ("telex", "vni", "english"):
            raise ValueError("Unknown input mode")
        self.method = method
        self.engine = Engine(method) if method != "english" else None
        self.corrector = corrector or Corrector()
        self.enabled = enabled
        self.commits: list[Commit] = []
        self.raw = ""
        self.word = ""
        self.left_context: tuple[str, ...] = ()

    @property
    def text(self):
        return "".join(item.output + item.delimiter for item in self.commits) + self.word

    def close(self):
        self.left_context = ()
        if self.engine:
            self.engine.close()

    def feed(self, char: str):
        if len(char) != 1:
            raise ValueError("Feed one character at a time")
        if char == "\b":
            self.left_context = ()
            if self.raw:
                self.raw = self.raw[:-1]
                self.word = self.engine.compose(self.raw) if self.engine else self.raw
            elif self.commits and self.commits[-1].decision.changed:
                self.undo_correction()
            elif self.commits:
                # Reopen the preceding token instead of retaining stale state.
                item = self.commits.pop()
                self.raw = item.raw
                self.word = self.engine.compose(self.raw) if self.engine and self.raw.isascii() else self.raw
            return self.text
        if char.isspace():
            self.commit(char)
        else:
            self.raw += char
            # Pasted Unicode stays literal. Reset to avoid engine backspaces
            # crossing a foreign character or a decomposed combining mark.
            if self.engine and 32 <= ord(char) <= 126 and self.raw.isascii():
                self.word = self.engine.feed(char, self.word)
            else:
                self.word = self.raw
                if self.engine:
                    self.engine.reset()
        return self.text

    def commit(self, delimiter=""):
        if not self.enabled or self.method == "english":
            self.left_context = ()
        if not self.raw:
            if delimiter:
                self.commits.append(Commit("", "", delimiter, Decision("", "", "empty")))
                self.left_context = self.corrector.advance_context(self.left_context, "", delimiter)
            return self.text
        word = self.word
        raw_token = self.raw.rstrip(TRAILING)
        # Uppercase words still compose (DDI -> ĐI) but never autocorrect;
        # uppercase tokens with digits or symbols (VN30, AT&T) or listed in
        # data/uppercase_codes.json (GAS, USA) are codes.
        uppercase = raw_token.isupper()
        protected_raw = (self.method == "english" or raw_token.casefold() in self.corrector.english or
                         self.corrector.protected_word(raw_token) or (uppercase and not raw_token.isalpha()) or
                         raw_token in self.corrector.uppercase_codes or
                         any(c in self.raw for c in "@/\\_=<>`"))
        active = self.enabled and self.method != "english" and not protected_raw and not uppercase
        composed_token = word.rstrip(TRAILING)
        direct = self.corrector.correct(composed_token, enabled=active, left_context=self.left_context)
        keep_composed = direct.changed or self.corrector.protected_word(composed_token)
        if self.engine and not keep_composed:
            # Let UniKey restore a non-Vietnamese sequence at the word boundary.
            word = self.engine.feed(" ", word)
            if word.endswith(" "):
                word = word[:-1]
        if protected_raw:
            word = self.raw
        token = word.rstrip(TRAILING)
        suffix = word[len(token):]
        decision = self.corrector.correct(token, enabled=active, left_context=self.left_context)
        output = decision.replacement + suffix
        self.commits.append(Commit(word, output, delimiter, decision, self.raw))
        if decision.changed:
            self.corrector.learn_correction(token, decision.replacement)
        else:
            self.corrector.remember_suspicion(token, decision.suggestions, self.left_context)
        self.left_context = (self.corrector.advance_context(self.left_context, decision.replacement, suffix + delimiter)
                             if active and delimiter else ())
        self.raw = self.word = ""
        if self.engine:
            self.engine.reset()
        return self.text

    def undo_correction(self):
        # Undo only the most recent committed correction; never rewrites history
        # across new text or a changed cursor/focus context.
        if self.raw or not self.commits or not self.commits[-1].decision.changed:
            return False
        item = self.commits[-1]
        item.output = item.original
        item.decision = Decision(item.original, item.original, "undone")
        self.corrector.learn_undo(item.original.rstrip(TRAILING))
        self.left_context = ()
        return True

    def type_text(self, raw: str, final=True):
        for char in raw:
            self.feed(char)
        if final:
            self.commit()
        return self.text
