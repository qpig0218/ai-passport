#!/usr/bin/env python3
"""Bake a synthetic photo and check the slot container."""

import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp:
        photo = Path(tmp) / "photo.png"
        slot = Path(tmp) / "slot.bin"
        Image.new("RGB", (800, 1200), (40, 70, 110)).save(photo)
        subprocess.check_call(
            [
                sys.executable,
                str(ROOT / "tools" / "make_badge_image.py"),
                str(photo),
                "--style",
                "A",
                "--slot",
                "0",
                "--no-text",
                "-o",
                str(slot),
            ]
        )
        data = slot.read_bytes()
        magic, w, h, style, flags, _reserved, payload = struct.unpack_from("<4sHHBBHI", data)
        assert magic == b"BDG1"
        assert (w, h, style, flags, payload) == (240, 320, 0, 1, 240 * 320 * 2)
        assert len(data) == 16 + payload
    print("badge image: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
