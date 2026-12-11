from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import unittest
from viet_keyboard.engine import Engine
from viet_keyboard.session import TypingSession


class EngineTests(unittest.TestCase):
    def test_telex(self):
        with Engine() as engine:
            for source, target in {"tooi": "tôi", "nguwowif": "người", "dduowcj": "được", "tieengs Vieetj": "tiếng Việt", "xin chaof": "xin chào", "aaa": "aa"}.items():
                with self.subTest(source=source):
                    self.assertEqual(engine.compose(source), target)

    def test_vni(self):
        with Engine("vni") as engine:
            for source, target in {"to6i": "tôi", "d9u7o7c5": "được", "ngu7o7i2": "người", "tie6ng1 Vie6t5": "tiếng Việt"}.items():
                with self.subTest(source=source):
                    self.assertEqual(engine.compose(source), target)

    def test_backspace_and_reset(self):
        with Engine() as engine:
            self.assertEqual(engine.compose("tooi\bn"), "tôn")
            self.assertEqual(engine.compose("tooi"), "tôi")
            engine.reset()
            self.assertEqual(engine.feed("a", ""), "a")

    def test_independent_sessions_and_threads(self):
        def task(method):
            with Engine(method) as engine:
                expected, raw = ("tôi", "tooi") if method == "telex" else ("tôi", "to6i")
                return all(engine.compose(raw) == expected for _ in range(100))
        with ThreadPoolExecutor(max_workers=4) as pool:
            self.assertTrue(all(pool.map(task, ["telex", "vni"] * 4)))

    def test_native_lifecycle_validation(self):
        engine = Engine()
        with self.assertRaises(ValueError):
            engine.feed("é", "")
        engine.close()
        engine.close()
        with self.assertRaises(RuntimeError):
            engine.feed("a", "")

    def test_upstream_telex_fixtures(self):
        fixtures = json.loads((Path(__file__).parent / "upstream_telex.json").read_text(encoding="utf-8"))
        # Match upstream testBasic's exact configuration for these fixtures.
        with Engine(spell_check=False, restore_non_vn=False) as engine:
            for source, target in fixtures.items():
                with self.subTest(source=source):
                    self.assertEqual(engine.compose(source), target)


class SessionTests(unittest.TestCase):
    def session(self, **kwargs):
        instance = TypingSession(**kwargs)
        self.addCleanup(instance.close)
        return instance

    def test_end_to_end_typing(self):
        self.assertEqual(self.session().type_text("tooi dduowcj gox tieengs Vieetj "), "tôi được gõ tiếng Việt ")

    def test_unicode_corrections_and_punctuation(self):
        self.assertEqual(self.session().type_text("ngừoi, đươc tôii "), "người, được tôi ")

    def test_correction_only_at_boundary(self):
        session = self.session()
        session.type_text("tôii", final=False)
        self.assertEqual(session.text, "tôii")
        session.feed(" ")
        self.assertEqual(session.text, "tôi ")

    def test_undo_and_remember_exception(self):
        session = self.session()
        session.type_text("tôii ")
        self.assertTrue(session.undo_correction())
        self.assertEqual(session.text, "tôii ")
        self.assertFalse(session.undo_correction())
        session.type_text("tôii ")
        self.assertEqual(session.text, "tôii tôii ")

    def test_undo_does_not_cross_new_text(self):
        session = self.session()
        session.type_text("tôii ")
        session.feed("x")
        self.assertFalse(session.undo_correction())

    def test_english_names_tickers_and_code(self):
        self.assertEqual(self.session().type_text("hello Python FPT HPG VN30 foo@bar.com "), "hello Python FPT HPG VN30 foo@bar.com ")
        self.assertEqual(self.session(method="english").type_text("as test tôii "), "as test tôii ")

    def test_vni_integrated(self):
        self.assertEqual(self.session(method="vni").type_text("to6i d9u7o7c5 "), "tôi được ")
        self.assertEqual(self.session(method="vni").type_text("A1 VN30 HPG "), "A1 VN30 HPG ")

    def test_reopen_committed_token_and_unicode_paste(self):
        session = self.session()
        session.type_text("tooi ")
        session.feed("\b")
        session.feed("j")
        self.assertEqual(session.text, "tội")
        self.assertEqual(self.session().type_text("helloé "), "helloé ")

    def test_disabled_and_backspace(self):
        self.assertEqual(self.session(enabled=False).type_text("tôii "), "tôii ")
        session = self.session()
        session.type_text("tooi", final=False)
        session.feed("\b")
        self.assertEqual(session.text, "tô")


if __name__ == "__main__":
    unittest.main()
