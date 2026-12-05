#!/usr/bin/env python3
"""Bake a 240x320 badge background into a flash slot.

The photo is cover-cropped with Lanczos (never upscaled), lightly sharpened,
then the status band and bottom gradient are flattened in. Static caption
text is drawn into the same RGB565 frame so the firmware does not need a
46 px CJK face. Battery percent and the page pill stay live on the device.

Style A is charcoal #1c1f24 at strength 0.95. Style B is grey #464a50 at
strength 0.92. Pixels are RGB565, little-endian, with 4x4 Bayer dithering.

Example:
  python3 tools/make_badge_image.py photo.jpg --style A --slot 0 -o slot0.bin \\
      --font-cjk /path/NotoSansCJKtc-Black.otf \\
      --font-display /path/BebasNeue-Regular.ttf \\
      --font-mono /path/ShareTechMono-Regular.ttf
  python3 tools/make_badge_image.py photo.jpg --style B --slot 1 -o slot1.bin
  esptool.py --chip esp32c3 write_flash 0x310000 slot0.bin 0x336000 slot1.bin
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

W = 240
H = 320
PIXELS = W * H * 2
HDR = 16
SLOT0 = 0x310000
STRIDE = 0x26000

STYLES = {
    "A": ((0x1C, 0x1F, 0x24), 0.95),
    "B": ((0x46, 0x4A, 0x50), 0.92),
}

BAYER = (
    (0, 8, 2, 10),
    (12, 4, 14, 6),
    (3, 11, 1, 9),
    (15, 7, 13, 5),
)


def cover_scale(src_w: int, src_h: int) -> float:
    if src_w <= 0 or src_h <= 0:
        raise ValueError("empty photo")
    scale = max(W / src_w, H / src_h)
    return min(scale, 1.0)


def composite(image, style: str):
    from PIL import Image, ImageFilter

    color, strength = STYLES[style]
    src = image.convert("RGB")
    scale = cover_scale(src.width, src.height)
    canvas = Image.new("RGB", (W, H), color)
    if scale < 1.0:
        tw = max(1, int(round(src.width * scale)))
        th = max(1, int(round(src.height * scale)))
        resized = src.resize((tw, th), Image.Resampling.LANCZOS)
        left = max(0, (tw - W) // 2)
        top = max(0, (th - H) // 2)
        cropped = resized.crop((left, top, left + W, top + H))
        canvas.paste(cropped, (0, 0))
    else:
        left = max(0, (W - src.width) // 2)
        top = max(0, (H - src.height) // 2)
        canvas.paste(src, (left, top))
    canvas = canvas.filter(ImageFilter.UnsharpMask(radius=1.0, percent=60, threshold=2))
    pix = canvas.load()
    y0 = int(H * 0.34)
    span = max(1, H - 1 - y0)
    for y in range(H):
        top_a = 0.0
        if y < 44:
            fall = (1.0 - y / 44.0) ** 1.5
            top_a = 0.55 * fall
        bot_a = 0.0
        if y >= y0:
            t = (y - y0) / span
            bot_a = min(1.0, t * 1.25) ** 0.85 * strength
        for x in range(W):
            r, g, b = pix[x, y]
            if top_a:
                r = int(r * (1 - top_a) + 0x1C * top_a)
                g = int(g * (1 - top_a) + 0x1F * top_a)
                b = int(b * (1 - top_a) + 0x24 * top_a)
            if bot_a:
                r = int(r * (1 - bot_a) + color[0] * bot_a)
                g = int(g * (1 - bot_a) + color[1] * bot_a)
                b = int(b * (1 - bot_a) + color[2] * bot_a)
            pix[x, y] = (max(0, min(255, r)), max(0, min(255, g)), max(0, min(255, b)))
    return canvas


def draw_caption(image, style: str, brand: str, name: str, org: str, role: str, fonts: dict) -> None:
    from PIL import ImageDraw, ImageFont

    draw = ImageDraw.Draw(image)
    amber = (230, 177, 90)
    white = (244, 239, 230)
    grey = (170, 174, 180)

    def font(kind: str, size: int):
        path = fonts.get(kind)
        if path and Path(path).is_file():
            return ImageFont.truetype(str(path), size)
        return ImageFont.load_default()

    if style == "A":
        draw.text((16, 10), brand, font=font("cjk", 16), fill=white)
        draw.rectangle((12, 214, 16, 258), fill=amber)
        draw.text((22, 206), name, font=font("cjk", 46), fill=white)
        draw.rectangle((16, 266, 48, 268), fill=amber)
        draw.rectangle((48, 266, 168, 268), fill=grey)
        draw.text((16, 274), org, font=font("cjk", 15), fill=white)
        draw.text((16, 294), role, font=font("cjk", 15), fill=amber)
    else:
        draw.text((16, 12), brand, font=font("mono", 15), fill=white)
        draw.text((16, 186), role, font=font("mono", 15), fill=amber)
        draw.rectangle((12, 214, 16, 266), fill=amber)
        draw.text((22, 204), name, font=font("display", 66), fill=white)
        draw.rectangle((16, 274, 150, 276), fill=grey)
        draw.text((16, 282), org, font=font("mono", 17), fill=white)


def dither_rgb565(image) -> bytes:
    pix = image.load()
    out = bytearray(PIXELS)
    i = 0
    for y in range(H):
        for x in range(W):
            r, g, b = pix[x, y]
            bias = (BAYER[y & 3][x & 3] + 0.5) / 16.0 - 0.5

            def quant(value: int, bits: int) -> int:
                levels = (1 << bits) - 1
                step = 255.0 / levels
                shifted = value + bias * step
                q = int(round(min(255.0, max(0.0, shifted)) / step))
                return min(levels, max(0, q))

            word = (quant(r, 5) << 11) | (quant(g, 6) << 5) | quant(b, 5)
            out[i] = word & 0xFF
            out[i + 1] = (word >> 8) & 0xFF
            i += 2
    return bytes(out)


def pack_slot(rgb565: bytes, style: str) -> bytes:
    if len(rgb565) != PIXELS:
        raise ValueError("RGB565 frame must be 153600 bytes")
    style_id = 0 if style == "A" else 1
    header = struct.pack("<4sHHBBHI", b"BDG1", W, H, style_id, 1, 0, PIXELS)
    return header + rgb565


def flash_line(slot: int, path: Path) -> str:
    offset = SLOT0 + slot * STRIDE
    return f"esptool.py --chip esp32c3 write_flash 0x{offset:X} {path}"


def main() -> int:
    parser = argparse.ArgumentParser(description="Bake a badge slot image")
    parser.add_argument("photo", type=Path)
    parser.add_argument("--style", choices=("A", "B"), required=True)
    parser.add_argument("--slot", type=int, choices=(0, 1), required=True)
    parser.add_argument("-o", "--output", type=Path, required=True)
    parser.add_argument("--brand", default="")
    parser.add_argument("--name", default="")
    parser.add_argument("--org", default="")
    parser.add_argument("--role", default="")
    parser.add_argument("--font-cjk", type=Path)
    parser.add_argument("--font-display", type=Path)
    parser.add_argument("--font-mono", type=Path)
    parser.add_argument("--no-text", action="store_true")
    args = parser.parse_args()

    from PIL import Image

    defaults = {
        "A": ("本一科技", "廖家德", "本一科技", "共同創辦人暨技術長"),
        "B": ("THE ONE AITECH", "ADER", "The One AITech", "CTO // Co-founder"),
    }
    brand, name, org, role = defaults[args.style]
    if args.brand:
        brand = args.brand
    if args.name:
        name = args.name
    if args.org:
        org = args.org
    if args.role:
        role = args.role

    image = composite(Image.open(args.photo), args.style)
    if not args.no_text:
        draw_caption(
            image,
            args.style,
            brand,
            name,
            org,
            role,
            {"cjk": args.font_cjk, "display": args.font_display, "mono": args.font_mono},
        )
    blob = pack_slot(dither_rgb565(image), args.style)
    args.output.write_bytes(blob)
    print(f"wrote {args.output} ({len(blob)} bytes, style {args.style})")
    print(flash_line(args.slot, args.output))
    print("Partition badgeimg starts at 0x310000. Slot stride is 0x26000.")
    print("Flash the new partition table first. storage is reformatted on the next boot.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
