#!/usr/bin/env python3
"""The icon of programs that hold nothing of the original: tools/icon/rs3d.svg, as pictures in rs3d.ico.
usage: own_icon.py OUT.rc       writes the Windows resources
       own_icon.py --make       makes rs3d.ico again from the SVG, with rsvg-convert and Pillow"""
import io
import os
import struct
import subprocess
import sys
import zlib

import exe_icon

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "icon")
ICO = os.path.join(HERE, "rs3d.ico")
ANDROID = os.path.join(HERE, "android.png")     # fills its square: make_apk.py


def rgba(size):
    """-> width, height, RGBA bytes; size: 16, 32, 48 or 256"""
    data = open(ICO, "rb").read()
    for i in range(struct.unpack_from("<H", data, 4)[0]):
        width, _, _, _, _, _, length, at = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
        if (width or 256) != size:
            continue
        png, p, packed = data[at:at + length], 8, b""
        while p < len(png):
            n, tag = struct.unpack_from(">I4s", png, p)
            if tag == b"IDAT":
                packed += png[p + 8:p + 8 + n]
            p += 12 + n
        rows, row = zlib.decompress(packed), 1 + 4 * size
        assert not any(rows[::row])                     # as exe_icon.png writes them
        return size, size, b"".join(rows[y * row + 1:(y + 1) * row] for y in range(size))
    raise ValueError(size)


def make(sizes=(16, 32, 48, 256)):
    from PIL import Image
    files = []
    for s in sizes:
        png = subprocess.run(["rsvg-convert", "-w", str(s), os.path.join(HERE, "rs3d.svg")], check=True, capture_output=True).stdout
        files.append(exe_icon.png(s, s, Image.open(io.BytesIO(png)).convert("RGBA").tobytes()))
    head, at = struct.pack("<HHH", 0, 1, len(sizes)), 6 + 16 * len(sizes)
    for s, f in zip(sizes, files):
        head += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(f), at)
        at += len(f)
    with open(ICO, "wb") as f:
        f.write(head + b"".join(files))


if __name__ == "__main__":
    if sys.argv[1] == "--make":
        make()
    else:
        with open(sys.argv[1], "w") as f:
            f.write('1 ICON "%s"\n' % ICO.replace("\\", "/"))
