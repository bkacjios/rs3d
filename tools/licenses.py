#!/usr/bin/env python3
"""The licenses of the libraries in the programs without the original's data, as one text to go with them.
usage: licenses.py OUT.txt    needs the submodules"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
HEAD = """Rogue Squadron 3D: an unofficial program for the PC game "Star Wars: Rogue Squadron 3D" (1998). It holds none of the game's data
and needs a copy of the game. It is not made, approved or supported by Lucasfilm, LucasArts, Factor 5 or Disney, who own the game,
its names and trademarks.

Source: https://github.com/bkacjios/rs3d

It contains the libraries below. Not every program has all of them.
"""
# name, file, part of the file (None: all of it)
PARTS = [
    ("SDL 3", "SDL/LICENSE.txt", None),
    ("SDL 3: HIDAPI, under its BSD license", "SDL/src/hidapi/LICENSE-bsd.txt", None),
    ("SDL 3: yuv2rgb", "SDL/src/video/yuv2rgb/LICENSE", None),
    ("bgfx", "bgfx/LICENSE", None),
    ("bgfx: DirectX headers", "bgfx/3rdparty/directx-headers/LICENSE", None),
    ("bgfx: Dawn headers", "bgfx/3rdparty/dawn/LICENSE", None),
    ("bgfx: RenderDoc header", "bgfx/3rdparty/renderdoc/renderdoc_app.h", r"/\*{5,}\n.*?\*{5,}/"),
    ("bx", "bx/LICENSE", None),
    ("bimg", "bimg/LICENSE", None),
    ("bimg: astc-encoder, the Vulkan, OpenGL and EGL headers of Khronos in bgfx, and its OpenXR headers (Apache License 2.0)",
     "bimg/3rdparty/astc-encoder/LICENSE.txt", None),
    ("zlib 1.0.9, changed (third_party/patches in the source)", "zlib/zlib.h", r"/\* zlib\.h.*?madler@\S+"),
    ("Independent JPEG Group's JPEG software 6b, changed (third_party/patches in the source).\n"
     "This software is based in part on the work of the Independent JPEG Group", "jpeg/README", r"LEGAL ISSUES\n=+\n.*?(?=\nREFERENCES\n=)"),
    ("Nintendo 3DS: CitroGX, changed (tools/3ds/citrogx-stereo.patch in the source)", "citrogx/LICENSE", None),
    ("LuaJIT 2.1, changed (third_party/patches in the source), with parts of Lua 5.1 and dlmalloc", "luajit/COPYRIGHT", None),
    ("m-overlay: its class and object modules for Lua, changed", "../tools/licenses/m-overlay.txt", None),
    ("Windows: MinGW-w64 runtime", "../tools/licenses/mingw-w64-runtime.txt", None),
    ("Compilers' runtimes, and the program that opens the AppImage", "../tools/licenses/runtimes.txt", None),
]


def text():
    out = [HEAD]
    for name, path, part in PARTS:
        body = open(os.path.join(ROOT, "third_party", path), encoding="utf-8", errors="replace").read().replace("\r", "")
        if part:
            found = re.search(part, body, re.S)
            if not found:
                sys.exit("%s: the license is not where it was" % path)
            body = found[0]
        out.append("%s\n%s\n%s\n\n%s\n" % ("=" * 100, name, "=" * 100, body.strip("\n")))
    return "\n".join(out)


if __name__ == "__main__":
    with open(sys.argv[1], "w", encoding="utf-8") as f:
        f.write(text())
