#!/usr/bin/env python3
"""The cover that the menus of the GDEMU look for in a disc: 0GDTEX.PVR, 256 x 256, RGB565, twiddled.
usage: cover.py <picture> <0GDTEX.PVR>"""
import struct
import sys
from PIL import Image

SIDE = 256


def spread(n):
    """Its bits, one in two"""
    return sum((n >> i & 1) << 2 * i for i in range(8))


def cover(image):
    pixels = image.convert('RGB').resize((SIDE, SIDE), Image.Resampling.LANCZOS).load()
    out = [0] * (SIDE * SIDE)
    for y in range(SIDE):
        for x in range(SIDE):
            r, g, b = pixels[x, y]
            out[spread(x) << 1 | spread(y)] = r >> 3 << 11 | g >> 2 << 5 | b >> 3
    data = struct.pack(f'<{SIDE * SIDE}H', *out)
    # the index of the texture, that nobody uses here; and RGB565 (1), a twiddled square (1)
    return b'GBIX' + struct.pack('<I8x', 8) + b'PVRT' + struct.pack('<I4B2H', len(data) + 8, 1, 1, 0, 0, SIDE, SIDE) + data


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[2], 'wb') as f:
        f.write(cover(Image.open(sys.argv[1])))
