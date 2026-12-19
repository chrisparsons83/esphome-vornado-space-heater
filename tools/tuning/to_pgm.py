"""Turns camera snapshots into the 8-bit grayscale PGM fixtures the decoder tests
read, with the same BT.601 luma as the device (jpeg_grayscale.cpp).

  uv run --with pillow python tools/tuning/to_pgm.py in.jpg out.pgm [in.jpg out.pgm ...]
"""
import sys

from PIL import Image

for src, dst in zip(sys.argv[1::2], sys.argv[2::2]):
    rgb = Image.open(src).convert("RGB")
    width, height = rgb.size
    luma = bytes((r * 77 + g * 150 + b * 29) >> 8 for r, g, b in rgb.getdata())
    with open(dst, "wb") as out:
        out.write(b"P5\n%d %d\n255\n" % (width, height) + luma)
