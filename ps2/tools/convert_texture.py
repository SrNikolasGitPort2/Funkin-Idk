#!/usr/bin/env python3
"""Convert PNG/JPEG artwork to compact PS2 GS RGBA5551 texture files.

Requires Pillow: python -m pip install Pillow
Output .fnftex files use power-of-two dimensions and transparent padding.
"""
from __future__ import annotations

import argparse
import struct
from pathlib import Path

MAGIC = b"FNFPS2T\0"
VERSION = 1
FORMAT_RGBA5551 = 1
HEADER = struct.Struct("<8sHHHHHHHHI")


def next_power_of_two(value: int) -> int:
    return max(8, 1 << (value - 1).bit_length())


def convert_image(image, max_size: int = 512) -> bytes:
    rgba = image.convert("RGBA")
    rgba.thumbnail((max_size, max_size), resample=3)
    content_width, content_height = rgba.size
    width = next_power_of_two(content_width)
    height = next_power_of_two(content_height)
    if width > max_size or height > max_size:
        raise ValueError("image exceeds the selected PS2 texture size limit")

    padded = __import__("PIL.Image", fromlist=["Image"]).new(
        "RGBA", (width, height), (0, 0, 0, 0)
    )
    padded.paste(rgba, (0, 0))

    pixels = bytearray()
    for red, green, blue, alpha in padded.getdata():
        value = (
            (red >> 3)
            | ((green >> 3) << 5)
            | ((blue >> 3) << 10)
            | ((1 if alpha >= 128 else 0) << 15)
        )
        pixels.extend(struct.pack("<H", value))

    header = HEADER.pack(
        MAGIC,
        VERSION,
        width,
        height,
        content_width,
        content_height,
        0,
        0,
        FORMAT_RGBA5551,
        len(pixels),
    )
    return header + pixels


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="source PNG/JPEG image")
    parser.add_argument("-o", "--output", type=Path, required=True, help="output .fnftex")
    parser.add_argument("--max-size", type=int, choices=(64, 128, 256, 512), default=512)
    args = parser.parse_args()

    try:
        from PIL import Image
    except ImportError:
        parser.error("Pillow is required; install it with: python -m pip install Pillow")

    with Image.open(args.input) as image:
        payload = convert_image(image, args.max_size)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(payload)
    header = HEADER.unpack_from(payload)
    print(f"Created {args.output}: texture={header[2]}x{header[3]}, content={header[4]}x{header[5]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
