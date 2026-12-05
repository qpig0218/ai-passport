#!/usr/bin/env python3
"""Decode the host-rendered Code 39 frame."""

import sys

from PIL import Image
from pyzbar.pyzbar import decode


def main() -> int:
    image = Image.open(sys.argv[1])
    found = [item.data.decode("ascii", "replace") for item in decode(image)]
    wanted = "/LG7TX35"
    if wanted not in found and f"*{wanted}*" not in found:
        raise SystemExit(f"barcode decode failed: {found}")
    print(f"barcode: {wanted}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
