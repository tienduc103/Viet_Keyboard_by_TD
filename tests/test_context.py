import json
from pathlib import Path
import unittest
import unicodedata
from unittest.mock import patch

from viet_keyboard.context import ContextRule, MAX_LEFT_WORDS, load_context_rules
from viet_keyboard.correction import Corrector
from viet_keyboard.session import TypingSession

CASES = json.loads((Path(__file__).parent / "context_cases.json").read_text(encoding="utf-8"))


class ContextTests(unittest.TestCase):
    def setUp(self):
        self.corrector = Corrector()

    def session(self, **kwargs):
        session = TypingSession(**kwargs)
        self.addCleanup(session.close)
        return session

    def test_shared_typing_cases(self):
        for case in CASES["typing"]:
            with self.subTest(case=case["id"]):
                self.assertEqual(self.session(method=case["method"]).type_text(case["keys"]), case["expected"])

    def test_unicode_text_spacing_and_protection(self):
        for case in CASES["unicode"]:
            with self.subTest(text=case["input"]):
                self.assertEqual(self.corrector.correct_text(case["input"]), case["expected"])

    def test_context_is_required_and_matches_suffix(self):
        isolated = self.corrector.correct("khoogn")
        self.assertFalse(isolated.changed)
        self.assertEqual(isolated.suggestions, ("không",))
        matched = self.corrector.correct("khoogn", left_context=("hôm", "nay", "tôi"))
        self.assertEqual((matched.replacement, matched.reason), ("không", "verified-context"))
        self.assertFalse(self.corrector.correct("khoogn", left_context=("tôi", "mã")).changed)
        self.assertFalse(self.corrector.correct("khoogn", left_context=("ta",)).changed)

    def test_every_context_rule_and_nfd(self):
        for source, entries in self.corrector.context_rules.items():
            for entry in entries:
                with self.subTest(source=source, left=entry.left):
                    decision = self.corrector.correct(unicodedata.normalize("NFD", source), left_context=entry.left)
                    self.assertEqual(decision.replacement, entry.target)
                    self.assertFalse(self.corrector.correct(entry.target, left_context=entry.left).changed)

    def test_ambiguous_context_only_suggests(self):
        self.corrector.context_rules["khoogn"] += (ContextRule("biết", ("tôi",)),)
        decision = self.corrector.correct("khoogn", left_context=("tôi",))
        self.assertFalse(decision.changed)
        self.assertEqual(set(decision.suggestions), {"không", "biết"})

    def test_disabled_composing_and_protected(self):
        for kwargs in ({"enabled": False}, {"boundary": False}):
            self.assertFalse(self.corrector.correct("khoogn", left_context=("tôi",), **kwargs).changed)
        for token in ("Khoogn", "KHOOGN", "khoogn1", "khoogn_id", "foo@khoogn.com"):
            self.assertFalse(self.corrector.correct(token, left_context=("tôi",)).changed)
        self.corrector.protect("khoogn")
        self.assertEqual(self.corrector.correct_text("tôi khoogn"), "tôi khoogn")
        self.assertEqual(self.session(corrector=self.corrector).type_text("tooi khoogn "), "tôi khoogn ")
        self.assertEqual(self.session(enabled=False).type_text("tooi khoogn "), "tôi khoogn ")
        self.assertEqual(self.session(method="english").type_text("tooi khoogn "), "tooi khoogn ")

    def test_boundary_then_undo_remembers_typo(self):
        session = self.session()
        session.type_text("tooi khoogn", final=False)
        original = session.text
        self.assertEqual(original, "tôi khôgn") # Intermediate UniKey output.
        session.feed(" ")
        self.assertEqual(session.text, "tôi không ")
        self.assertEqual(session.commits[-1].decision.reason, "verified-context")
        self.assertTrue(session.undo_correction())
        self.assertEqual(session.text, original + " ")
        session.type_text("tooi khoogn ")
        self.assertEqual(session.text, "tôi khôgn tôi khôgn ")

    def test_backspace_and_reopened_token_clear_context(self):
        session = self.session()
        session.type_text("tooi khoogx", final=False)
        session.feed("\b")
        session.type_text("n ")
        self.assertEqual(session.text, "tôi khoogn ")
        session = self.session()
        session.type_text("tooi ")
        session.feed("\b")
        self.assertEqual(session.left_context, ())

    def test_context_bound_and_session_isolation(self):
        session = self.session()
        session.type_text("hoom nay tooi ddang muoons ")
        self.assertEqual(session.left_context, ("tôi", "đang", "muốn"))
        self.assertEqual(len(session.left_context), MAX_LEFT_WORDS)
        session.type_text("tooi ")
        self.assertEqual(self.session().type_text("khoogn "), "khoogn ")
        session.close()
        self.assertEqual(session.left_context, ())

    def test_explicit_finalize_without_delimiter_cannot_supply_context(self):
        session = self.session()
        session.type_text("tooi")
        session.type_text("khoogn ")
        self.assertEqual(session.text, "tôikhoogn ")

    def test_known_words_never_rewritten(self):
        for word in self.corrector.words:
            self.assertFalse(self.corrector.correct(word, left_context=("tôi",)).changed, word)

    def test_context_data_validation(self):
        for rule in (
            {"sources": ["không"], "target": "không", "left": [["tôi"]]},
            {"sources": ["hello"], "target": "không", "left": [["tôi"]]},
            {"sources": ["khoogn"], "target": "lạ_chưa_có", "left": [["tôi"]]},
            {"sources": ["khoogn"], "target": "không", "left": [[]]},
            {"sources": ["khoogn"], "target": "không", "left": [["tôi"] * 4]},
            {"sources": "khoogn", "target": "không", "left": [["tôi"]]},
            {"sources": ["khoogn"], "target": "không", "left": "tôi"},
        ):
            with patch.object(Path, "read_text", return_value=json.dumps({"version": 1, "rules": [rule]})):
                with self.assertRaises(ValueError):
                    load_context_rules(Path("context.json"), self.corrector.words, self.corrector.english)


if __name__ == "__main__":
    unittest.main()
