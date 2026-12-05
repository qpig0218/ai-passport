#!/usr/bin/env python3
"""Build the launcher bitmap fonts.

Outputs, all SIL OFL:

- assets/fonts/passport_display_44.c  Bebas Neue, 44 px, headings
- assets/fonts/passport_mono_16.c     Share Tech Mono, 16 px, status labels
- assets/fonts/passport_cjk_22.c      Noto Sans CJK TC Bold, 22 px, 4 bpp

The CJK subset is every non-ASCII character under main/ plus the most
frequent Traditional Chinese characters from the 2018 Taiwan word list
published by hermitdave/FrequencyWords. Rare name or title characters
outside that subset draw as placeholders. The full OTFs are not committed.

Example:
  python3 tools/gen_ui_fonts.py \\
    --bebas /tmp/fonts/BebasNeue-Regular.ttf \\
    --mono /tmp/fonts/ShareTechMono-Regular.ttf \\
    --cjk /tmp/fonts/NotoSansCJKtc-Bold.otf \\
    --freq /tmp/fontsrc/zh_tw_50k.txt
"""

from __future__ import annotations

import argparse
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FONT_DIR = ROOT / "assets" / "fonts"
MAIN = ROOT / "main"
HAN_TARGET = 2600


def source_symbols() -> list[str]:
    found: list[str] = []
    seen: set[str] = set()
    for path in sorted(MAIN.glob("*.c")) + sorted(MAIN.glob("*.h")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for ch in text:
            if ord(ch) >= 0x80 and ch not in seen:
                seen.add(ch)
                found.append(ch)
    return found


def frequent_han(path: Path, already: set[str], limit: int) -> list[str]:
    extra: list[str] = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        word = line.split(" ", 1)[0] if line else ""
        for ch in word:
            if ord(ch) < 0x3400 or ch in already:
                continue
            already.add(ch)
            extra.append(ch)
            if len(extra) >= limit:
                return extra
    return extra


def run_conv(font: Path, size: int, bpp: int, name: str, output: Path, extra: list[str]) -> None:
    cmd = [
        "npx",
        "--yes",
        "lv_font_conv@1.5.3",
        "--font",
        str(font),
        "--size",
        str(size),
        "--bpp",
        str(bpp),
        "--format",
        "lvgl",
        "--no-compress",
        "--lv-font-name",
        name,
        "--lv-include",
        "lvgl.h",
        "--range",
        "0x20-0x7E",
        "--output",
        str(output),
    ]
    cmd.extend(extra)
    subprocess.run(cmd, check=True)


def tighten_metrics(path: Path, line_height: int, base_line: int) -> None:
    """Noto CJK's em box is much taller than the Han glyphs. Shrink it so rows fit."""
    text = path.read_text(encoding="utf-8")
    text2, n1 = re.subn(r"\.line_height = \d+", f".line_height = {line_height}", text, count=1)
    text2, n2 = re.subn(r"\.base_line = \d+", f".base_line = {base_line}", text2, count=1)
    if n1 != 1 or n2 != 1:
        raise SystemExit(f"could not tighten metrics in {path}")
    path.write_text(text2, encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--bebas", type=Path, required=True)
    parser.add_argument("--mono", type=Path, required=True)
    parser.add_argument("--cjk", type=Path, required=True)
    parser.add_argument("--freq", type=Path, required=True)
    args = parser.parse_args()

    symbols = source_symbols()
    for ch in "共同創辦人暨技術長":
        if ch not in symbols:
            symbols.append(ch)
    seen = set(symbols)
    han_before = sum(1 for ch in symbols if ord(ch) >= 0x3400)
    symbols.extend(frequent_han(args.freq, seen, HAN_TARGET))
    symbol_text = "".join(symbols)
    (FONT_DIR / "cjk_subset.txt").write_text(symbol_text + "\n", encoding="utf-8")
    print(f"CJK symbols: {len(symbols)} (source Han {han_before}, subset file {len(symbol_text)} chars)")

    run_conv(args.bebas, 44, 4, "passport_display_44", FONT_DIR / "passport_display_44.c", [])
    run_conv(args.mono, 16, 4, "passport_mono_16", FONT_DIR / "passport_mono_16.c", [])
    run_conv(
        args.cjk,
        22,
        4,
        "passport_cjk_22",
        FONT_DIR / "passport_cjk_22.c",
        [
            "--range",
            "0x3000-0x303F",
            "--range",
            "0xFF01-0xFF5E",
            "--symbols",
            symbol_text,
        ],
    )
    tighten_metrics(FONT_DIR / "passport_cjk_22.c", 26, 6)


if __name__ == "__main__":
    main()
