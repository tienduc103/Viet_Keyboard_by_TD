import unittest
import unicodedata
from viet_keyboard.correction import Corrector, edit_distance
from viet_keyboard.telex_inference import canonical_telex


class CorrectionTests(unittest.TestCase):
    def setUp(self):
        self.corrector = Corrector()

    def test_requested_examples(self):
        for source, target in {"ngừoi": "người", "đươc": "được", "tôii": "tôi", "khongg": "không"}.items():
            with self.subTest(source=source):
                self.assertEqual(self.corrector.correct(source).replacement, target)

    def test_every_rule_is_reachable_and_idempotent(self):
        for source, target in self.corrector.rules.items():
            with self.subTest(source=source):
                self.assertEqual(self.corrector.correct(source).replacement, target)
                self.assertFalse(self.corrector.correct(target).changed)

    def test_protected_content(self):
        for token in ("Lan", "Nguyễn", "Ngừoi", "AI", "FPT", "HPG", "VN30", "AAPL", "hello", "test", "python", "tien", "nguoif", "user_name", "foo@bar.com", "C:\\src", "😊", "aaa" * 100):
            with self.subTest(token=token):
                self.assertEqual(self.corrector.correct(token).replacement, token)

    def test_all_valid_dictionary_words_preserved(self):
        for word in self.corrector.words:
            self.assertFalse(self.corrector.correct(word).changed, word)

    def test_no_correction_before_boundary_or_when_disabled(self):
        self.assertFalse(self.corrector.correct("ngừoi", boundary=False).changed)
        self.assertFalse(self.corrector.correct("ngừoi", enabled=False).changed)

    def test_nfd_input(self):
        self.assertEqual(self.corrector.correct(unicodedata.normalize("NFD", "đươc")).replacement, "được")
        valid = unicodedata.normalize("NFD", "người")
        self.assertEqual(self.corrector.correct(valid).replacement, valid)

    def test_user_exception_has_priority(self):
        self.corrector.protect("tôii")
        self.assertFalse(self.corrector.correct("tôii").changed)

    def test_ambiguous_edit_only_suggests(self):
        result = self.corrector.correct("bạ")
        self.assertFalse(result.changed)
        self.assertIn("bạn", result.suggestions)
        self.assertLessEqual(len(result.suggestions), 3)

    def test_unicode_edit_distance(self):
        self.assertEqual(edit_distance("tiếgn", "tiếng"), 1)
        self.assertEqual(edit_distance("đươc", "được"), 1)
        self.assertEqual(edit_distance("người", "người"), 0)
        self.assertEqual(edit_distance("a" * 100, "b", 2), 3)

    def test_conservative_novel_telex_inference(self):
        for source, target in {"neesuu": "nếu", "looixi": "lỗi", "suwa": "sửa"}.items():
            with self.subTest(source=source):
                decision = self.corrector.correct(source)
                self.assertEqual(decision.replacement, target)
                self.assertEqual(decision.reason, "novel-inference")
        # `sưa` is a real syllable, so this needs the deliberate rule, not inference.
        self.assertEqual(self.corrector.correct("sưa").reason, "verified-rule")
        self.assertEqual(self.corrector.correct("sưa").replacement, "sửa")
        for token in ("need", "news", "nguoif", "lan", "book"):
            with self.subTest(token=token):
                self.assertFalse(self.corrector.correct(token).changed)

    def test_canonical_telex_examples(self):
        self.assertEqual(canonical_telex("nếu"), "neeus")
        self.assertEqual(canonical_telex("lỗi"), "looix")
        self.assertEqual(canonical_telex("sửa"), "suwar")


if __name__ == "__main__":
    unittest.main()
