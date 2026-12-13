#!/usr/bin/env python3
"""Pack a PicoGSC ASCII PGM capture into a high-nibble-first C array."""

import re
import sys
from pathlib import Path


def pack_pgm(text):
    tokens = re.sub(r"#[^\r\n]*", "", text).split()
    if len(tokens) < 4 or tokens[0] != "P2":
        raise ValueError("expected an ASCII PGM (P2) header")
    width, height, maxval = map(int, tokens[1:4])
    if (width, height) != (640, 400):
        raise ValueError(f"expected 640x400, got {width}x{height}")
    if maxval != 15:
        raise ValueError(f"expected maxval 15 for raw 4-bit captures, got {maxval}")

    pixels = tokens[4:]
    if len(pixels) != width * height:
        raise ValueError(f"expected {width * height} pixels, found {len(pixels)}")
    packed = bytearray()
    for i in range(0, len(pixels), 2):
        left, right = int(pixels[i]), int(pixels[i + 1])
        if not (0 <= left <= 15 and 0 <= right <= 15):
            raise ValueError(f"expected pixel values 0..15 at pair {i // 2}")
        packed.append((left << 4) | right)
    return packed


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: pgm2h.py <file.pgm>")
    try:
        packed = pack_pgm(Path(sys.argv[1]).read_text(encoding="ascii"))
    except (OSError, ValueError) as error:
        sys.exit(f"pgm2h: {error}")

    print("// PicoGSC capture, 640x400, 4bpp packed, high nibble first")
    print("// raw bus values - QuickDraw polarity (high = dark)")
    print(f"const unsigned char pb_frame[{len(packed)}] = {{")
    for i in range(0, len(packed), 16):
        print("  " + ",".join(map(str, packed[i:i + 16])) + ",")
    print("};")


if __name__ == "__main__":
    main()
