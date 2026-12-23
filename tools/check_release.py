#!/usr/bin/env python3
"""Stops a release that has anything of the game in it.
usage: check_release.py FILE...                      programs, .zip, .apk, .AppImage (needs unsquashfs)
       check_release.py --make EXE GAME_DIR FILE...   makes game_hashes.bin from the original, without what the clean FILEs have too
game_hashes.bin: short hashes of 64 bytes of every 512 of the original EXE and of every 16384 of its data files. Nothing of the game
can be made from them. Every place of a file is compared. Names of the game's files are looked for as well."""
import hashlib
import os
import re
import subprocess
import sys
import tempfile
import zipfile

HASHES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "game_hashes.bin")
N, SIZE = 64, 6
NAMES = re.compile(r"(^|/)(BUNDLE\.\d+|DATA\.(HDR|DAT)|ROGUE SQUADRON\.EXE|IFORCE2\.DLL|original\.exe)$", re.I)


def digest(b):
    return hashlib.blake2b(b, digest_size=SIZE).digest()


def sample(data, step):
    parts = (data[i:i + N] for i in range(0, len(data) - N, step))
    return {digest(p) for p in parts if len(set(p)) > 12}


def shared(data, hashes):
    return {h for i in range(len(data) - N) if (h := digest(data[i:i + N])) in hashes}


def contents(path):
    """-> (name, bytes) of a file, and of what is packed in it"""
    data = open(path, "rb").read()
    yield path, data
    if path.lower().endswith((".zip", ".apk")):
        with zipfile.ZipFile(path) as z:
            for n in z.namelist():
                yield path + "/" + n, z.read(n)
    elif path.endswith(".AppImage"):
        at = int.from_bytes(data[40:48], "little") + int.from_bytes(data[58:60], "little") * int.from_bytes(data[60:62], "little")
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(["unsquashfs", "-q", "-n", "-no-xattrs", "-o", str(at), "-d", d + "/x", path], check=True, stdout=subprocess.DEVNULL)
            for folder, _, files in os.walk(d + "/x"):
                for n in files:
                    p = os.path.join(folder, n)
                    if not os.path.islink(p):
                        yield path + p[len(d) + 2:], open(p, "rb").read()


def make(exe, game, clean):
    hashes = sample(open(exe, "rb").read(), 512)
    for folder, _, files in os.walk(game):
        for n in files:
            if re.fullmatch(r"BUNDLE\.\d+|DATA\.(HDR|DAT)", n, re.I):
                hashes |= sample(open(os.path.join(folder, n), "rb").read(), 16384)
    known = set()
    for path in clean:
        for name, data in contents(path):
            known |= shared(data, hashes)
    print("%d hashes, %d left out" % (len(hashes), len(known)))
    with open(HASHES, "wb") as f:
        f.write(b"".join(sorted(hashes - known)))


def main():
    if sys.argv[1] == "--make":
        return make(sys.argv[2], sys.argv[3], sys.argv[4:])
    raw = open(HASHES, "rb").read()
    hashes = {raw[i:i + SIZE] for i in range(0, len(raw), SIZE)}
    bad = 0
    for path in sys.argv[1:]:
        for name, data in contents(path):
            found = shared(data, hashes)
            if found or NAMES.search(name):
                bad += 1
                print("%s: from the game (%d places)" % (name, len(found)))
        print("%s: looked through" % path)
    if bad or not hashes:
        sys.exit("NOT to be published")


main()
