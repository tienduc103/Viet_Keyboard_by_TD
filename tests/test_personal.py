import json
import os
from pathlib import Path
import shutil
import subprocess
import unittest
from unittest.mock import patch
import uuid

from viet_keyboard.correction import Corrector
from viet_keyboard.personal import (PersonalData, PersonalReview, PersonalStore, SEAL_MAGIC, decode_personal,
                              encode_personal, unseal_personal)
from viet_keyboard.session import TypingSession

ROOT = Path(__file__).resolve().parents[1]


class PersonalTests(unittest.TestCase):
    def setUp(self):
        # Named workspace cache avoids Windows sandbox tempfile ACL behavior.
        self.directory = ROOT / ".cache" / "personal-tests" / uuid.uuid4().hex
        self.directory.mkdir(parents=True)
        assert self.directory.resolve().is_relative_to((ROOT / ".cache").resolve())
        self.store = PersonalStore(self.directory / "từ-riêng.tsv")
        self.addCleanup(shutil.rmtree, self.directory)

    def corrector(self):
        return Corrector(personal_store=self.store)

    def test_unicode_roundtrip_restart_and_merge(self):
        self.store.update("protect", "Tôii")
        PersonalStore(self.store.path).update("replace", "bizt", "biết")
        loaded = self.store.load()
        self.assertEqual(loaded.protected, {"tôii"})
        self.assertEqual(loaded.replacements, {"bizt": "biết"})
        self.assertEqual(decode_personal(encode_personal(loaded)), loaded)
        self.assertEqual(self.corrector().correct("bizt").replacement, "biết")
        self.assertFalse(self.corrector().correct("tôii").changed)

    def test_undo_persists_and_learning_off_does_not(self):
        session = TypingSession(corrector=self.corrector())
        self.addCleanup(session.close)
        self.assertEqual(session.type_text("tooii "), "tôi ")
        self.assertEqual(self.store.load().replacements.get("tôii"), "tôi")
        self.assertTrue(session.undo_correction())
        self.assertEqual(session.text, "tôii ")
        self.assertIn("tôii", self.store.load().protected)
        self.assertNotIn("tôii", self.store.load().replacements)
        restarted = TypingSession(corrector=self.corrector())
        self.addCleanup(restarted.close)
        self.assertEqual(restarted.type_text("tooii "), "tôii ")
        self.store.update("learning", learning=False)
        session = TypingSession(corrector=self.corrector())
        self.addCleanup(session.close)
        session.type_text("đươc ")
        self.assertTrue(session.undo_correction())
        self.assertNotIn("đươc", self.store.load().protected)
        self.assertFalse(session.corrector.correct("đươc").changed)
        self.assertTrue(self.corrector().correct("đươc").changed)

    def test_auto_pair_skips_context_only_correction(self):
        session = TypingSession(corrector=self.corrector())
        self.addCleanup(session.close)
        self.assertEqual(session.type_text("tooi khoogn "), "tôi không ")
        learned = self.store.load().replacements
        self.assertEqual(learned, {})
        self.assertNotIn("khôgn", learned)
        self.assertNotIn("khoogn", learned)

    def test_auto_pair_obeys_latest_learning_toggle(self):
        corrector = self.corrector()
        self.store.update("learning", learning=False)
        corrector.learn_correction("tôii", "tôi")
        self.assertFalse(self.store.load().learning)
        self.assertNotIn("tôii", self.store.load().replacements)

    def test_novel_inference_is_persisted_and_learning_toggle_disables_it(self):
        session = TypingSession(corrector=self.corrector())
        self.addCleanup(session.close)
        self.assertEqual(session.type_text("neesuu looixi suwa "), "nếu lỗi sửa ")
        self.assertEqual(self.store.load().replacements,
                         {"neesuu": "nếu", "looixi": "lỗi", "sưa": "sửa"})
        restarted = self.corrector()
        self.assertEqual(restarted.correct("neesuu").reason, "personal-rule")

        disabled_store = PersonalStore(self.directory / "disabled.tsv")
        disabled_store.update("learning", learning=False)
        disabled = TypingSession(corrector=Corrector(personal_store=disabled_store))
        self.addCleanup(disabled.close)
        # Learning off stops inference; `sưa` -> `sửa` is a verified rule and still applies.
        self.assertEqual(disabled.type_text("neesuu looixi suwa "), "neesuu looixi sửa ")
        self.assertEqual(disabled_store.load().replacements, {})

    def test_valid_word_is_not_learned_or_queued(self):
        session = TypingSession(corrector=self.corrector())
        self.addCleanup(session.close)
        keys = "coo muoons mowif cuwar ddwngf nam tool "
        self.assertEqual(session.type_text(keys), "cô muốn mời cửa đừng nam tool ")
        loaded = self.store.load()
        self.assertEqual(loaded.replacements, {})
        self.assertNotIn("cô", loaded.reviews)
        self.assertNotIn("cửa", loaded.reviews)
        self.assertNotIn("tool", loaded.reviews)

    def test_unchanged_mutation_does_not_rewrite_the_file(self):
        self.store.update("review", "nguoif", "người", context="tôi")
        with patch("viet_keyboard.personal.os.replace", side_effect=AssertionError("rewrite")):
            self.store.update("review", "nguoif", "người", context="tôi")
            self.store.update("ensure")
            self.store.update("forget", "khoongcos")
        self.store.path.unlink()
        self.store.update("ensure")
        self.assertTrue(self.store.path.exists())

    def test_review_rows_never_block_real_choices_near_the_size_limit(self):
        data = PersonalData()
        for index in range(5900):
            source = "".join(chr(97 + (index // 26 ** power) % 26) for power in range(4))
            data.reviews["zz" + source] = PersonalReview("tôi", "")
        self.store.path.write_bytes(encode_personal(data))
        size = self.store.path.stat().st_size
        self.assertGreater(size, 131072 - 16384)
        self.store.update("review", "mowisw", "mới", context="")
        self.assertNotIn("mowisw", self.store.load().reviews)
        self.store.update("replace", "bizt", "biết")
        self.assertEqual(self.store.load().replacements["bizt"], "biết")

    def test_suspicion_queue_keeps_bounded_context_until_manual_choice(self):
        session = TypingSession(corrector=self.corrector())
        self.addCleanup(session.close)
        self.assertEqual(session.type_text("tooi nguoif "), "tôi nguoif ")
        review = self.store.load().reviews["nguoif"]
        self.assertEqual((review.suggestion, review.context), ("người", "tôi"))
        self.assertEqual(decode_personal(encode_personal(self.store.load())), self.store.load())

        self.store.update("replace", "nguoif", "người")
        loaded = self.store.load()
        self.assertEqual(loaded.replacements["nguoif"], "người")
        self.assertNotIn("nguoif", loaded.reviews)

        self.store.update("review", "chaof", "cần", context="hôm nay tôi")
        self.store.update("dismiss-review", "chaof")
        loaded = self.store.load()
        self.assertNotIn("chaof", loaded.reviews)
        self.assertIn(("chaof", "cần"), loaded.dismissed_reviews)
        self.store.update("review", "chaof", "cần", context="tôi")
        self.assertNotIn("chaof", self.store.load().reviews)
        self.assertNotIn("cần", self.corrector().correct("chaof").suggestions)
        self.store.update("restore-review", "chaof", "cần")
        self.store.update("review", "chaof", "cần", context="tôi")
        self.assertEqual(self.store.load().reviews["chaof"].suggestion, "cần")
        self.store.update("learning", learning=False)
        self.store.update("review", "duocj", "đọc", context="tôi")
        self.assertNotIn("duocj", self.store.load().reviews)

    def test_suspicion_queue_has_no_row_count_limit(self):
        for index in range(300):
            source = "z" + chr(97 + index // 26) + chr(97 + index % 26)
            self.store.update("review", source, "tôi")
        self.assertEqual(len(self.store.load().reviews), 300)

    def test_custom_rule_survives_fresh_process(self):
        self.store.update("replace", "bizt", "biết")
        env = dict(os.environ, VIETKB_PERSONAL_FILE=str(self.store.path))
        text = subprocess.check_output([os.sys.executable, "-m", "viet_keyboard", "compose", "bizt "],
                                       cwd=ROOT, env=env).decode("utf-8").strip()
        self.assertEqual(text, "biết")

    def test_explicit_choices_override_rules_and_can_be_forgotten(self):
        corrector = self.corrector()
        corrector.update_personal("replace", "tôii", "tối")
        self.assertEqual(corrector.correct("tôii").replacement, "tối")
        corrector.update_personal("protect", "tôii")
        self.assertFalse(corrector.correct("tôii").changed)
        corrector.update_personal("forget", "tôii")
        self.assertEqual(corrector.correct("tôii").replacement, "tôi")

    def test_target_outside_seed_is_preserved_and_literal(self):
        corrector = self.corrector()
        corrector.update_personal("replace", "tyen", "tien")
        self.assertFalse(corrector.correct("tien").changed)
        session = TypingSession(corrector=corrector)
        self.addCleanup(session.close)
        self.assertEqual(session.type_text("tyen tien "), "tien tien ")

    def test_known_english_protected_code_and_disabled_priority(self):
        corrector = self.corrector()
        for word in ("tôi", "hello"):
            with self.assertRaises(ValueError):
                corrector.update_personal("replace", word, "biết")
        corrector.update_personal("replace", "bizt", "biết")
        for word in ("Bizt", "BIZT", "bizt1", "bizt_id", "bizt@test.com"):
            self.assertEqual(corrector.correct(word).replacement, word)
        self.assertFalse(corrector.correct("bizt", enabled=False).changed)
        self.assertFalse(corrector.correct("bizt", boundary=False).changed)

    def test_malformed_file_is_not_overwritten(self):
        bad = b"unknown version\nprotect\tprivate\n"
        self.store.path.write_bytes(bad)
        corrector = self.corrector()
        self.assertTrue(corrector.personal_error)
        with self.assertRaises(ValueError):
            self.store.update("protect", "tôii")
        self.assertEqual(self.store.path.read_bytes(), bad)

    def test_file_is_encrypted_at_rest(self):
        self.store.update("protect", "tôii")
        self.store.update("replace", "nguoif", "người")
        raw = self.store.path.read_bytes()
        self.assertTrue(raw.startswith(SEAL_MAGIC))
        for secret in ("tôii", "nguoif", "người", "VietKeyboard-Personal\t1"):
            self.assertNotIn(secret.encode("utf-8"), raw)
        self.assertEqual(self.store.load().protected, {"tôii"})

    def test_plain_legacy_file_is_read_then_sealed(self):
        plain = encode_personal(PersonalData(protected={"tôii"}))
        self.store.path.write_bytes(plain)
        self.assertEqual(self.store.load().protected, {"tôii"})
        self.store.update("ensure")  # No change in content, but the plain file is re-saved sealed.
        raw = self.store.path.read_bytes()
        self.assertTrue(raw.startswith(SEAL_MAGIC))
        self.assertEqual(unseal_personal(raw), plain)

    def test_pre_rename_sealed_file_is_read_then_resaved(self):
        from viet_keyboard import personal
        plain = encode_personal(PersonalData(protected={"tôii"}))
        legacy_plain = plain.replace(personal.HEADER.encode(), personal.LEGACY_HEADER.encode(), 1)
        self.assertNotEqual(legacy_plain, plain)
        self.store.path.write_bytes(personal.LEGACY_SEAL_MAGIC + personal._dpapi(legacy_plain, True))
        self.assertEqual(self.store.load().protected, {"tôii"})
        self.store.update("ensure")  # Same content, re-saved with the current names.
        raw = self.store.path.read_bytes()
        self.assertTrue(raw.startswith(SEAL_MAGIC))
        self.assertEqual(unseal_personal(raw), plain)

    def test_tampered_sealed_file_is_not_overwritten(self):
        self.store.update("protect", "tôii")
        bad = self.store.path.read_bytes()[:-8] + b"tampered"
        self.store.path.write_bytes(bad)
        with self.assertRaises(ValueError):
            self.store.load()
        with self.assertRaises(ValueError):
            self.store.update("protect", "đươc")
        self.assertEqual(self.store.path.read_bytes(), bad)

    def test_failed_atomic_replace_preserves_previous_file(self):
        self.store.update("protect", "tôii")
        before = self.store.path.read_bytes()
        with patch("viet_keyboard.personal.os.replace", side_effect=OSError("fixture disk failure")):
            with self.assertRaises(OSError):
                self.store.update("protect", "đươc")
        self.assertEqual(self.store.path.read_bytes(), before)

    def test_bad_entries_and_capacity_rejected(self):
        for word in ("", "foo bar", "foo@bar", "VN30", "a" * 33, "𠀀"):
            with self.assertRaises(ValueError):
                self.store.update("protect", word)
        with self.assertRaises(ValueError):
            self.store.update("replace", "bizt", "bizt")
        with self.assertRaises(ValueError):
            encode_personal(PersonalData(protected={chr(97 + i // 676) + chr(97 + i // 26 % 26) + chr(97 + i % 26) for i in range(1025)}))

    def test_builtin_context_still_works_with_personal_target(self):
        corrector = self.corrector()
        corrector.update_personal("replace", "khoonng", "không")
        self.assertEqual(corrector.correct("khoogn", left_context=("tôi",)).replacement, "không")

    def test_no_file_io_during_correction(self):
        corrector = self.corrector()
        corrector.update_personal("replace", "bizt", "biết")
        with patch.object(PersonalStore, "load", side_effect=AssertionError("I/O in correct")):
            self.assertEqual(corrector.correct("bizt").replacement, "biết")

    def test_latest_learning_toggle_wins_over_stale_session(self):
        corrector = self.corrector()
        self.store.update("learning", learning=False)
        corrector.learn_undo("tôii")
        self.assertNotIn("tôii", self.store.load().protected)
        self.assertFalse(corrector.correct("tôii").changed)


if __name__ == "__main__":
    unittest.main()
