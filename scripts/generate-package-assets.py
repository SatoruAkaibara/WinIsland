#!/usr/bin/env python3
"""Render the app's simple capsule mark as exact package PNG assets; no third-party libraries."""
from pathlib import Path
import struct
import zlib


def rounded(x, y, left, top, width, height, radius):
    if not (left <= x < left + width and top <= y < top + height):
        return False
    cx = min(max(x, left + radius), left + width - radius)
    cy = min(max(y, top + radius), top + height - radius)
    return (x - cx) ** 2 + (y - cy) ** 2 <= radius ** 2


def make_png(size):
    rows = bytearray()
    for y in range(size):
        rows.append(0)
        for x in range(size):
            red = green = blue = 0
            for sy in range(4):
                for sx in range(4):
                    px, py = (x + (sx + .5) / 4) / size, (y + (sy + .5) / 4) / size
                    if rounded(px, py, .08, .08, .84, .84, .19):
                        color = (18, 18, 21)
                        if rounded(px, py, .20, .37, .60, .26, .13):
                            color = (226, 228, 235)
                        red += color[0]; green += color[1]; blue += color[2]
            alpha = 255  # Opaque background is deliberate for predictable package logo rendering.
            rows.extend((red // 16, green // 16, blue // 16, alpha))
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b'')


if __name__ == '__main__':
    assets = Path(__file__).resolve().parent.parent / 'packaging/Assets'
    assets.mkdir(parents=True, exist_ok=True)
    for name, size in [('StoreLogo.png', 50), ('Square44x44Logo.png', 44), ('Square150x150Logo.png', 150)]:
        (assets / name).write_bytes(make_png(size))
    print('Generated the three package logo PNGs.')
