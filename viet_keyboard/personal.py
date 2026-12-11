"""Explicit personal choices only; versioned UTF-8 shared with the native host."""
from __future__ import annotations
from contextlib import contextmanager
import copy
from dataclasses import dataclass, field
import os
from pathlib import Path
import time
import unicodedata

HEADER = "VietKeyboard-Personal\t1"
# Files written before the rename to Viet Keyboard by TD; read, then re-saved with HEADER.
LEGACY_HEADER = "VietGPT-Personal\t1"
MAX_ENTRIES = 1024
MAX_BYTES = 131072
# Review rows are optional hints: they stop growing here so real choices still fit.
REVIEW_RESERVE_BYTES = 16384
# Same envelope as native/personal_store.hpp: a magic line, then a DPAPI blob bound to the
# Windows user. Plain files from older builds are read and re-saved sealed on the next update.
SEAL_MAGIC = b"VietKeyboard-Personal-DPAPI\t1\n"
LEGACY_SEAL_MAGIC = b"VietGPT-Personal-DPAPI\t1\n"
SEAL_OVERHEAD = 4096
# Do not change: every sealed file, old or new, is encrypted with exactly these bytes.
_SEAL_ENTROPY = b"VietGPT personal dictionary v1"
_SEAL_DESCRIPTION = "Viet Keyboard by TD personal dictionary"


def _dpapi(data: bytes, protect: bool) -> bytes:
    import ctypes
    from ctypes import wintypes

    class Blob(ctypes.Structure):
        _fields_ = [("cbData", wintypes.DWORD), ("pbData", ctypes.POINTER(ctypes.c_char))]

    def blob(value: bytes):
        buffer = ctypes.create_string_buffer(value, len(value))
        return Blob(len(value), ctypes.cast(buffer, ctypes.POINTER(ctypes.c_char))), buffer

    crypt32 = ctypes.WinDLL("crypt32", use_last_error=True)
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.LocalFree.argtypes = [ctypes.c_void_p]
    source, _keep_source = blob(data)
    entropy, _keep_entropy = blob(_SEAL_ENTROPY)
    output = Blob()
    ui_forbidden = 0x1
    if protect:
        ok = crypt32.CryptProtectData(ctypes.byref(source), _SEAL_DESCRIPTION, ctypes.byref(entropy),
                                      None, None, ui_forbidden, ctypes.byref(output))
    else:
        ok = crypt32.CryptUnprotectData(ctypes.byref(source), None, ctypes.byref(entropy),
                                        None, None, ui_forbidden, ctypes.byref(output))
    if not ok:
        raise ValueError("Không mã hoá được từ điển cá nhân; giữ file cũ." if protect else
                         "Không giải mã được từ điển cá nhân (khác tài khoản Windows hoặc khác máy?); không ghi đè.")
    try:
        return ctypes.string_at(output.pbData, output.cbData)
    finally:
        ctypes.memset(ctypes.cast(output.pbData, ctypes.c_void_p), 0, output.cbData)
        kernel32.LocalFree(ctypes.cast(output.pbData, ctypes.c_void_p))


def seal_personal(plain: bytes) -> bytes:
    return SEAL_MAGIC + _dpapi(plain, True)


def unseal_personal(raw: bytes) -> bytes:
    """Plain bytes for either format; legacy plain files pass through unchanged."""
    for magic in (SEAL_MAGIC, LEGACY_SEAL_MAGIC):
        if raw.startswith(magic):
            return _dpapi(raw[len(magic):], False)
    return raw


def default_state_dir() -> Path:
    override = os.environ.get("VIETKB_STATE_DIR")
    if override:
        return Path(override)
    local = os.environ.get("LOCALAPPDATA")
    return Path(local) / "VietKeyboard" if local else Path(__file__).resolve().parents[1] / "state"


def default_personal_path() -> Path:
    override = os.environ.get("VIETKB_PERSONAL_FILE")
    if override:
        return Path(override)
    path = default_state_dir() / "personal.tsv"
    # The Windows host imports the pre-rename %LOCALAPPDATA%\VietGPT store (or, before that, the
    # repo-local file) on first run; read it until then.
    if path.exists():
        return path
    local = None if os.environ.get("VIETKB_STATE_DIR") else os.environ.get("LOCALAPPDATA")
    for legacy in ([Path(local) / "VietGPT/personal.tsv"] if local else []) + [
            Path(__file__).resolve().parents[1] / "state/personal.tsv"]:
        if legacy.exists():
            return legacy
    return path


def personal_word(word: str, *, target=False) -> str:
    word = unicodedata.normalize("NFC", word)
    if not target:
        word = word.lower()
    if not 1 <= len(word) <= 32 or not word.isalpha() or any(ord(c) > 0xffff for c in word):
        raise ValueError("Từ cá nhân cần 1–32 chữ cái, không có khoảng trắng/số/ký hiệu.")
    return word


@dataclass
class PersonalReview:
    suggestion: str
    context: str = ""


def personal_context(context: str) -> str:
    if len(context) > 128 or any(c in context for c in "\t\r\n"):
        raise ValueError("Ngữ cảnh xem xét không hợp lệ.")
    words = context.split(" ") if context else []
    if len(words) > 3 or any(not word or personal_word(word) != word for word in words):
        raise ValueError("Ngữ cảnh xem xét không hợp lệ.")
    return context


@dataclass
class PersonalData:
    learning: bool = True
    protected: set[str] = field(default_factory=set)
    replacements: dict[str, str] = field(default_factory=dict)
    reviews: dict[str, PersonalReview] = field(default_factory=dict)
    dismissed_reviews: set[tuple[str, str]] = field(default_factory=set)


def decode_personal(raw: bytes) -> PersonalData:
    if len(raw) > MAX_BYTES:
        raise ValueError("Từ điển cá nhân vượt giới hạn dung lượng.")
    lines = raw.decode("utf-8", errors="strict").splitlines()
    if len(lines) < 2 or lines[0] not in (HEADER, LEGACY_HEADER) or lines[1] not in ("learning\t0", "learning\t1"):
        raise ValueError("Từ điển cá nhân sai định dạng/phiên bản; không ghi đè.")
    result = PersonalData(learning=lines[1] == "learning\t1")
    for line in lines[2:]:
        parts = line.split("\t")
        if len(parts) == 2 and parts[0] == "protect":
            word = personal_word(parts[1])
            if word != parts[1] or word in result.protected:
                raise ValueError("Từ cá nhân không chuẩn hóa hoặc bị lặp.")
            result.protected.add(word)
        elif len(parts) == 3 and parts[0] == "replace":
            source, target = personal_word(parts[1]), personal_word(parts[2], target=True)
            if source != parts[1] or target != parts[2] or source == target or source in result.replacements:
                raise ValueError("Cặp sửa cá nhân không hợp lệ.")
            result.replacements[source] = target
        elif len(parts) == 4 and parts[0] == "review":
            source, suggestion = personal_word(parts[1]), personal_word(parts[2], target=True)
            context = personal_context(parts[3])
            if source != parts[1] or suggestion != parts[2] or source in result.reviews:
                raise ValueError("Mục nghi ngờ không hợp lệ.")
            result.reviews[source] = PersonalReview(suggestion, context)
        elif len(parts) == 3 and parts[0] == "dismiss":
            source, suggestion = personal_word(parts[1]), personal_word(parts[2], target=True)
            if source != parts[1] or suggestion != parts[2] or (source, suggestion) in result.dismissed_reviews:
                raise ValueError("Cặp đã loại khỏi hàng chờ không hợp lệ.")
            result.dismissed_reviews.add((source, suggestion))
        else:
            raise ValueError("Dòng từ điển cá nhân không hợp lệ.")
    if len(result.protected) + len(result.replacements) > MAX_ENTRIES:
        raise ValueError("Từ điển cá nhân vượt 1.024 mục.")
    if result.protected.intersection(result.replacements):
        raise ValueError("Mỗi từ chỉ có một lựa chọn cá nhân.")
    if result.reviews.keys() & (result.protected | result.replacements.keys()):
        raise ValueError("Mục nghi ngờ xung đột với lựa chọn cá nhân.")
    if any((source, review.suggestion) in result.dismissed_reviews for source, review in result.reviews.items()):
        raise ValueError("Mục nghi ngờ xung đột với cặp đã loại.")
    return result


def encode_personal(data: PersonalData) -> bytes:
    lines = [HEADER, f"learning\t{int(data.learning)}"]
    lines += [f"protect\t{word}" for word in sorted(data.protected)]
    lines += [f"replace\t{source}\t{target}" for source, target in sorted(data.replacements.items())]
    lines += [f"review\t{source}\t{item.suggestion}\t{item.context}" for source, item in sorted(data.reviews.items())]
    lines += [f"dismiss\t{source}\t{suggestion}" for source, suggestion in sorted(data.dismissed_reviews)]
    raw = ("\n".join(lines) + "\n").encode("utf-8")
    decode_personal(raw) # Same bounds/validation for both directions.
    return raw


class PersonalStore:
    def __init__(self, path: Path | None = None):
        self.path = Path(path) if path is not None else default_personal_path()

    def load(self) -> PersonalData:
        try:
            with self.path.open("rb") as stream:
                raw = stream.read(MAX_BYTES + SEAL_OVERHEAD + 1)
        except FileNotFoundError:
            return PersonalData()
        if len(raw) > MAX_BYTES + SEAL_OVERHEAD:
            raise ValueError("Từ điển cá nhân vượt giới hạn dung lượng.")
        return decode_personal(unseal_personal(raw))

    def sealed_on_disk(self) -> bool:
        try:
            with self.path.open("rb") as stream:
                return stream.read(len(SEAL_MAGIC)) == SEAL_MAGIC
        except FileNotFoundError:
            return True

    @contextmanager
    def _lock(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        lock_path = self.path.with_name(self.path.name + ".lock")
        with lock_path.open("a+b") as stream:
            import msvcrt
            deadline = time.monotonic() + 1
            while True:
                stream.seek(0)
                try:
                    msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
                    break
                except OSError:
                    if time.monotonic() >= deadline:
                        raise TimeoutError("Từ điển cá nhân đang bận; lựa chọn chưa được lưu.")
                    time.sleep(.02)
            try:
                yield
            finally:
                stream.seek(0)
                msvcrt.locking(stream.fileno(), msvcrt.LK_UNLCK, 1)

    def update(self, kind: str, source="", target="", *, learning=True, context="") -> PersonalData:
        with self._lock():
            data = self.load() # Merge with latest choices from other processes.
            existed = self.path.exists()
            sealed = self.sealed_on_disk()
            before = copy.deepcopy(data)
            if kind in ("undo", "auto-replace", "review") and not data.learning:
                return data
            if kind in ("protect", "undo"):
                source = personal_word(source)
                data.protected.add(source)
                data.replacements.pop(source, None)
                data.reviews.pop(source, None)
                data.dismissed_reviews = {pair for pair in data.dismissed_reviews if pair[0] != source}
            elif kind in ("replace", "auto-replace"):
                source, target = personal_word(source), personal_word(target, target=True)
                if source == target:
                    raise ValueError("Từ sai và từ đúng phải khác nhau.")
                data.replacements[source] = target
                data.protected.discard(source)
                data.reviews.pop(source, None)
                data.dismissed_reviews = {pair for pair in data.dismissed_reviews if pair[0] != source}
            elif kind == "forget":
                source = personal_word(source)
                data.protected.discard(source)
                data.replacements.pop(source, None)
            elif kind == "review":
                source, target = personal_word(source), personal_word(target, target=True)
                context = personal_context(context)
                if (source not in data.protected and source not in data.replacements and
                        (source, target) not in data.dismissed_reviews and
                        (source in data.reviews or len(encode_personal(data)) < MAX_BYTES - REVIEW_RESERVE_BYTES)):
                    data.reviews[source] = PersonalReview(target, context)
            elif kind == "dismiss-review":
                source = personal_word(source)
                review = data.reviews.pop(source, None)
                if review:
                    data.dismissed_reviews.add((source, review.suggestion))
            elif kind == "restore-review":
                data.dismissed_reviews.discard((personal_word(source), personal_word(target, target=True)))
            elif kind == "learning":
                data.learning = bool(learning)
            elif kind != "ensure":
                raise ValueError("Unknown personal operation")
            if existed and sealed and data == before:
                return data  # Nothing changed: no rewrite or flush for a repeated word.
            raw = seal_personal(encode_personal(data))  # A plain legacy file is re-saved sealed.
            temporary = self.path.with_name(self.path.name + ".tmp")
            with temporary.open("wb") as stream:
                stream.write(raw)
                stream.flush()
                os.fsync(stream.fileno())
            os.replace(temporary, self.path)
            return data
