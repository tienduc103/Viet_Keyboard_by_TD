"""Offline integrity check of the pinned, unmodified source snapshot."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
manifest = json.loads((ROOT / "third_party" / "SHA256SUMS.json").read_text(encoding="utf-8"))
for name, expected in manifest.items():
    actual = hashlib.sha256((ROOT / "third_party" / "unikey" / name).read_bytes()).hexdigest()
    if actual != expected:
        raise SystemExit(f"Vendored source changed: {name}")
print(f"Verified {len(manifest)} vendored files.")
