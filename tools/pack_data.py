#!/usr/bin/env python3
"""The game's data for RE_EMBED_DATA: an assembler file that links them into the EXE (src/re/embedded.c unpacks them).

    tools/pack_data.py GAME_DIR OUT.S

Takes BUNDLE.nnn from GAME_DIR and everything in GAME_DIR/DATA, names as they are on disk, relative to GAME_DIR with
backslashes. The table, `re_pack`: the number of files, then per file the offsets of its name and of its bytes from
re_pack and its size. `re_pack_id` is the SHA-1 of the names and bytes, as text: what was unpacked last is kept by it.
"""
import hashlib
import os
import re
import sys


def files(game):
    out = [n for n in os.listdir(game) if re.fullmatch(r"(?i)bundle\.\d{3}", n) and os.path.isfile(os.path.join(game, n))]
    data = next((n for n in os.listdir(game) if n.lower() == "data" and os.path.isdir(os.path.join(game, n))), None)
    if data is None:
        sys.exit("%s: no DATA folder: give the game's folder (-DRE_GAME_DIR=...)" % game)
    for root, _, names in os.walk(os.path.join(game, data)):
        for n in names:
            out.append(os.path.relpath(os.path.join(root, n), game))
    return sorted(out, key=str.lower)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    game, out = sys.argv[1:]
    names = files(game)
    if not any(n.lower() == "bundle.000" for n in names):
        sys.exit("%s: no BUNDLE.000: give the game's folder (-DRE_GAME_DIR=...)" % game)
    sha = hashlib.sha1()
    for n in names:
        sha.update(n.replace(os.sep, "\\").lower().encode() + b"\0")
        with open(os.path.join(game, n), "rb") as f:
            for block in iter(lambda: f.read(1 << 20), b""):
                sha.update(block)
    lines = ["\t.section .rdata,\"dr\"", "\t.balign 4", "\t.globl _re_pack", "_re_pack:", "\t.long %d" % len(names)]
    for i in range(len(names)):
        lines.append("\t.long name%d - _re_pack, data%d - _re_pack, data%d_end - data%d" % (i, i, i, i))
    for i, n in enumerate(names):
        lines.append('name%d:\t.asciz "%s"' % (i, n.replace(os.sep, "\\").replace("\\", "\\\\")))
    lines += ["\t.globl _re_pack_id", '_re_pack_id:\t.asciz "%s"' % sha.hexdigest()]
    for i, n in enumerate(names):
        path = os.path.abspath(os.path.join(game, n)).replace("\\", "/")
        lines += ["\t.balign 16", "data%d:" % i, '\t.incbin "%s"' % path, "data%d_end:" % i]
    with open(out, "w", newline="\n") as f:
        f.write("// Made by tools/pack_data.py: the game's data, for RE_EMBED_DATA.\n" + "\n".join(lines) + "\n")
    print("pack_data: %d files from %s" % (len(names), game))


if __name__ == "__main__":
    main()
