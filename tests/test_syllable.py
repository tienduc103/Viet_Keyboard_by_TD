import json
from pathlib import Path
import unicodedata
import unittest

from viet_keyboard.correction import Corrector
from viet_keyboard.session import TypingSession
from viet_keyboard.syllable import is_syllable
from viet_keyboard.telex_inference import canonical_telex

ROOT = Path(__file__).resolve().parents[1]
CASES = json.loads((ROOT / "tests/syllable_cases.json").read_text(encoding="utf-8"))
# Deliberate exception: `suwa` -> `sửa` is a user-requested example even though `sưa` is a word.
RULE_SOURCES_THAT_ARE_SYLLABLES = {"sưa"}


class SyllableTests(unittest.TestCase):
    def test_shared_fixtures(self):
        for word in CASES["valid"]:
            with self.subTest(word=word):
                self.assertTrue(is_syllable(word))
        for word in CASES["invalid"]:
            with self.subTest(word=word):
                self.assertFalse(is_syllable(word))

    def test_decomposed_input_is_normalized(self):
        self.assertTrue(is_syllable(unicodedata.normalize("NFD", "người")))
        self.assertFalse(is_syllable(unicodedata.normalize("NFD", "ngừoi")))

    def test_stop_coda_requires_acute_or_dot(self):
        self.assertTrue(is_syllable("tốt") and is_syllable("cạp") and is_syllable("mách"))
        for word in ("tôt", "tồt", "tổt", "tỗt", "cap", "mach"):
            self.assertFalse(is_syllable(word), word)

    def test_project_dictionary_agrees(self):
        corrector = Corrector()
        for word in corrector.words:
            self.assertTrue(is_syllable(word), word)
        for source, target in corrector.rules.items():
            self.assertTrue(is_syllable(target), target)
            self.assertEqual(is_syllable(source), source in RULE_SOURCES_THAT_ARE_SYLLABLES, source)


class NoFalseCorrectionTests(unittest.TestCase):
    def setUp(self):
        self.corrector = Corrector()

    def test_valid_words_are_never_rewritten(self):
        for word in CASES["valid"]:
            if word in self.corrector.rules:
                continue
            with self.subTest(word=word):
                self.assertFalse(self.corrector.correct(word).changed)

    def test_typing_valid_words_keeps_them(self):
        session = TypingSession(corrector=self.corrector)
        self.addCleanup(session.close)
        # UniKey picks one tone position (hòa, not hoà) and `oó` needs different keys.
        engine_spelling = {"hoà", "khoẻ", "thuý", "xoè", "moóc", "soóc"}
        for word in CASES["valid"]:
            if word in self.corrector.rules or word.isascii() or word in engine_spelling:
                continue
            with self.subTest(word=word):
                session.commits.clear()
                self.assertEqual(session.type_text(canonical_telex(word) + " "), word + " ")

    def test_english_near_telex_keys_is_kept(self):
        # A replaced letter is not typo evidence; these used to become tôi/tốt/hôm/nếu.
        for word in ("tool", "took", "tools", "hook", "needs", "nam", "cam", "cua", "voi", "thi", "on", "go", "can"):
            with self.subTest(word=word):
                self.assertFalse(self.corrector.correct(word).changed)

    def test_real_telex_typos_are_still_fixed(self):
        for source, target in {"neesuu": "nếu", "looixi": "lỗi", "suwa": "sửa", "tieesngg": "tiếng", "mowius": "mới",
                               "cxhuwa": "chưa", "viẹc": "việc", "khoongg": "không"}.items():
            with self.subTest(source=source):
                self.assertEqual(self.corrector.correct(source).replacement, target)

    def test_review_only_for_real_suspects(self):
        for word in ("cô", "bài", "bản", "cửa", "chiều", "đừng", "tool", "chat", "pro", "git", "view", "load", "a", "ok", "pc"):
            with self.subTest(word=word):
                self.assertEqual(self.corrector.review_candidates(word), ())
        for word, target in {"nguoif": "người", "biet": "biết", "khong": "không", "nesu": "nếu", "nafyu": "này",
                             "bnafn": "bàn", "chwua": "chưa", "nhuwngh": "nhưng"}.items():
            with self.subTest(word=word):
                self.assertEqual(self.corrector.review_candidates(word)[0], target)


if __name__ == "__main__":
    unittest.main()
