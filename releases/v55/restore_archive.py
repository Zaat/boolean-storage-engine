#!/usr/bin/env python3
"""Reassemble the exact sealed V55 qualification ZIP; no overwrite."""
import hashlib
from pathlib import Path
import sys

EXPECTED = "fc4cc92978e00666f75f39456993573f65a4c0ede8a1df4a48cc9b54274fad68"
SIZE = 3930086
PARTS = 10

def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: restore_archive.py NEW_ZIP")
    root = Path(__file__).resolve().parent
    chunks = sorted((root / "archive").glob("part-*.bin"))
    if [p.name for p in chunks] != [f"part-{i:02d}.bin" for i in range(PARTS)]:
        raise ValueError("archive part set mismatch")
    data = b"".join(p.read_bytes() for p in chunks)
    if len(data) != SIZE or hashlib.sha256(data).hexdigest() != EXPECTED:
        raise ValueError("original ZIP checksum mismatch")
    with Path(sys.argv[1]).open("xb") as out:
        out.write(data)
    print(f"PASS {SIZE} bytes SHA256 {EXPECTED}")

if __name__ == "__main__":
    main()
