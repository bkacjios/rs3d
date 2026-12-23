#!/usr/bin/env python3
"""The icon of programs that hold nothing of the original: an orange dart over stars, drawn here.
usage: own_icon.py OUT.rc    writes the Windows resources (OUT.ico next to it)"""
import os
import struct
import sys

STARS = ((0.20, 0.24), (0.80, 0.18), (0.14, 0.62), (0.88, 0.56), (0.32, 0.10), (0.70, 0.86), (0.24, 0.88))


def color(x, y):
    """x, y: 0 to 1 -> red, green, blue, alpha"""
    dx, dy = max(abs(x - 0.5) - 0.3, 0), max(abs(y - 0.5) - 0.3, 0)
    if dx * dx + dy * dy > 0.19 ** 2:
        return 0, 0, 0, 0                                # outside the rounded square
    side = abs(x - 0.5)
    if 0.16 < y < 0.82 and side < (y - 0.16) * 0.52 and y < 0.82 - max(0, 0.16 - side) * 1.1:
        return (255, 150, 40, 255) if x < 0.5 else (214, 104, 16, 255)
    if any((x - a) ** 2 + (y - b) ** 2 < 0.022 ** 2 for a, b in STARS):
        return 235, 240, 255, 255
    return 16, 24, int(48 + 40 * y), 255


def rgba(size):
    """-> width, height, RGBA bytes"""
    out = bytearray()
    for y in range(size):
        for x in range(size):
            c = [color((x + (i + 0.5) / 4) / size, (y + (j + 0.5) / 4) / size) for i in range(4) for j in range(4)]
            a = sum(p[3] for p in c)
            out += bytes(sum(p[k] * p[3] for p in c) // a if a else 0 for k in range(3)) + bytes((a // 16,))
    return size, size, bytes(out)


def ico(sizes=(16, 32, 48, 256)):
    import exe_icon
    files = [exe_icon.png(*rgba(s)) for s in sizes]
    head, at = struct.pack("<HHH", 0, 1, len(sizes)), 6 + 16 * len(sizes)
    for s, f in zip(sizes, files):
        head += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(f), at)
        at += len(f)
    return head + b"".join(files)


if __name__ == "__main__":
    icon = os.path.splitext(sys.argv[1])[0] + ".ico"
    with open(icon, "wb") as f:
        f.write(ico())
    with open(sys.argv[1], "w") as f:
        f.write('1 ICON "%s"\n' % icon.replace("\\", "/"))
