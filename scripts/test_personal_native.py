"""Native/Python file parity; writes only fixtures in the project's cache."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import uuid

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from viet_keyboard.personal import SEAL_MAGIC, PersonalData, PersonalStore, decode_personal, encode_personal


def main():
    directory = ROOT / ".cache" / "personal-native-tests" / uuid.uuid4().hex
    directory.mkdir(parents=True)
    assert directory.resolve().is_relative_to((ROOT / ".cache").resolve())
    path = directory / "từ-riêng.tsv"
    store = PersonalStore(path)
    env = dict(os.environ, VIETKB_PERSONAL_FILE=str(path))
    exe = Path(os.environ.get("VIETKB_HOST", ROOT / "build/VietKeyboard.exe"))
    checks = 0

    def require(condition):
        nonlocal checks
        checks += 1
        assert condition, f"Personal native check {checks} failed"

    def run(*arguments, success=True):
        result = subprocess.run([str(exe), *arguments], env=env, capture_output=True, check=False)
        require((result.returncode == 0) == success)
        return result.stdout

    try:
        store.update("review", "nguoif", "người", context="tôi")
        store.update("dismiss-review", "nguoif")
        require(("nguoif", "người") in store.load().dismissed_reviews)
        store.update("review", "nguoif", "người", context="tôi")
        require("nguoif" not in store.load().reviews)
        require(decode_personal(run("--list-learned")) == store.load())
        store.update("restore-review", "nguoif", "người")
        store.update("review", "nguoif", "người", context="tôi")
        run("--learn", "nguoif", "người")
        require("nguoif" not in store.load().reviews and ("nguoif", "người") not in store.load().dismissed_reviews and
                store.load().replacements["nguoif"] == "người")
        run("--forget-word", "nguoif")
        run("--protect-word", "tôii")
        store.update("protect", "tôii")
        require(decode_personal(run("--list-learned")) == store.load())
        run("--learn", "bizt", "biết")
        require(store.load().replacements == {"bizt": "biết"})
        # Native and Python share one sealed file: no word is readable on disk.
        raw = path.read_bytes()
        require(raw.startswith(SEAL_MAGIC) and "bizt".encode() not in raw and "tôii".encode() not in raw)
        run("--protect-word", "bizt")
        require("bizt" not in store.load().replacements)
        run("--learn", "bizt", "biết")
        require("bizt" not in store.load().protected)
        run("--learning-off")
        require(not store.load().learning)
        processes = [subprocess.Popen([str(exe), "--protect-word", "xyz"], env=env, stdout=subprocess.PIPE),
                     subprocess.Popen([sys.executable, "-m", "viet_keyboard", "personal", "protect", "abc"],
                                      cwd=ROOT, env=env, stdout=subprocess.PIPE)]
        for process in processes:
            process.communicate(timeout=10); require(process.returncode == 0)
        require(store.load().protected == {"tôii", "xyz", "abc"})
        run("--forget-word", "tôii")
        require("tôii" not in store.load().protected)
        before = path.read_bytes()
        blocked_temporary = path.with_name(path.name + ".tmp")
        blocked_temporary.mkdir()
        run("--protect-word", "abcx", success=False)
        require(path.read_bytes() == before)
        blocked_temporary.rmdir()
        for source in ("hello", "tôi", "foo@bar", "VN30"):
            run("--learn", source, "biết", success=False)
            require(path.read_bytes() == before)
        # A plain file from an older build: native reads it, then re-saves it sealed.
        path.write_bytes(encode_personal(PersonalData(protected={"cũz"})))
        run("--protect-word", "cũz")
        raw = path.read_bytes()
        require(raw.startswith(SEAL_MAGIC) and "cũz".encode() not in raw and store.load().protected == {"cũz"})
        path.write_bytes(b"VietKeyboard-Personal\t99\nprivate-fixture\n")
        before = path.read_bytes()
        run("--protect-word", "abc", success=False)
        require(path.read_bytes() == before)
        scenario = directory / "audit.tsv"
        env = dict(os.environ, VIETKB_PERSONAL_FILE=str(scenario))
        audited = PersonalStore(scenario)
        audited.update("replace", "cô", "có")
        audited.update("replace", "tool", "tôi")
        audited.update("replace", "tôii", "tôi")
        audited.update("review", "bài", "bàn", context="")
        audited.update("review", "nguoif", "người", context="tôi")
        audited.update("protect", "lạ")
        original = scenario.read_bytes()
        report = run("--audit-learned").decode("utf-8")
        require(scenario.read_bytes() == original and "would-demote=2 dropped-reviews=1" in report)
        require("cô\tcó" in report and "tool\ttôi" in report)
        report = run("--audit-learned", "--apply").decode("utf-8")
        loaded = audited.load()
        require("applied demoted=2 dropped-reviews=1" in report)
        quick = PersonalStore(directory / "quick.tsv")
        quick.update("protect", "abc")
        env = dict(os.environ, VIETKB_PERSONAL_FILE=str(quick.path))
        for _ in range(3):
            run("--audit-learned", "--apply")
        require(len(list(directory.glob("quick.tsv.bak-*"))) == 3)
        env = dict(os.environ, VIETKB_PERSONAL_FILE=str(scenario))
        require(loaded.replacements == {"tôii": "tôi"} and loaded.protected == {"lạ"})
        require(set(loaded.reviews) == {"cô", "tool", "nguoif"} and loaded.reviews["cô"].suggestion == "có")
        backups = list(directory.glob("audit.tsv.bak-*"))
        require(len(backups) == 1 and backups[0].read_bytes() == original)
        for backup in backups:
            backup.unlink()

        stamp = scenario.stat().st_mtime_ns
        run("--protect-word", "lạ")
        require(scenario.stat().st_mtime_ns == stamp)

        other = PersonalStore(directory / "copy.tsv")
        other.update("protect", "tôii")
        other.update("replace", "bizt", "biết")
        report = run("--merge-personal", str(other.path)).decode("utf-8")
        loaded = audited.load()
        require("tôii" in loaded.protected and "tôii" not in loaded.replacements and loaded.replacements["bizt"] == "biết")
        require(report.startswith("merged ") and len(list(directory.glob("audit.tsv.bak-*"))) == 1)
        run("--merge-personal", str(directory / "missing.tsv"), success=False)

        legacy = directory / "legacy"
        current = directory / "current"
        legacy.mkdir()
        current.mkdir()
        legacy_store = PersonalStore(legacy / "personal.tsv")
        legacy_store.update("replace", "mời", "mới")
        legacy_store.update("replace", "mowius", "mới")
        legacy_store.update("review", "bản", "bàn", context="")
        (legacy / "windows.ini").write_text("[VietKeyboard]\nmethod=vni\n", encoding="utf-8")
        legacy_bytes = (legacy / "personal.tsv").read_bytes()
        env = {key: value for key, value in os.environ.items() if key != "VIETKB_PERSONAL_FILE"}
        env.update(VIETKB_STATE_DIR=str(current), VIETKB_LEGACY_STATE_DIR=str(legacy))
        imported = decode_personal(run("--list-learned"))
        require(imported.replacements == {"mowius": "mới"} and imported.reviews["mời"].suggestion == "mới" and "bản" not in imported.reviews)
        require((legacy / "personal.tsv").read_bytes() == legacy_bytes)
        require((current / "windows.ini").read_text(encoding="utf-8") == "[VietKeyboard]\nmethod=vni\n")
        run("--forget-word", "mowius")
        require("mowius" not in decode_personal(run("--list-learned")).replacements)

        require(run("--version").decode("ascii").strip().count(".") == 2)
        diagnostics = run("--diagnostics").decode("utf-8")
        require(f"state {current}" in diagnostics and f"personal {current}" in diagnostics and "logs" in diagnostics)
        print(f"Personal native/Python persistence passed: {checks} checks")
    finally:
        shutil.rmtree(directory)


if __name__ == "__main__":
    main()
