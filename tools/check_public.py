#!/usr/bin/env python3
"""Is there anything of the original in a program that was built without it (RE_ORIGINAL_EXE=none)?
usage: check_public.py ORIGINAL.exe PROGRAM...
Looks for every run of 24 bytes and more that the original EXE (code, data, resources) and the program share. What the source has
as well (messages, names, tables written in C) is counted apart: it is in the repository. Paths of the home folder are shown too."""
import glob, os, re, sys

N = 24
src = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
text = b"\n".join(open(f, "rb").read() for d in ("src", "third_party/jpeg", "third_party/zlib") for f in glob.glob(os.path.join(src, d, "**/*.[ch]"), recursive=True))
text = re.sub(rb'"\s*\n\s*"', b"", text).replace(b"\\\\", b"\\").replace(b"\\n", b"\n").replace(b"\\\"", b'"').replace(b"\\t", b"\t").replace(b"\\r", b"\r")
original = open(sys.argv[1], "rb").read()
grams = {}
for i in range(0, len(original) - N, 4):        # a shared run of N + 3 bytes has one of these
    g = original[i:i + N]
    if len(set(g)) > 5: grams.setdefault(g, i)
bad = 0
for program in sys.argv[2:]:
    data, i, runs = open(program, "rb").read(), 0, []
    while i < len(data) - N:
        at = grams.get(data[i:i + N])
        if at is None:
            i += 1
            continue
        n = N
        while at + n < len(original) and i + n < len(data) and original[at + n] == data[i + n]: n += 1
        runs.append((data[i:i + n], at))
        i += n
    home = os.path.expanduser("~").encode()
    print("%s: the home folder's path %d times" % (program, data.count(home) + data.count(home.replace(b"/", b"\\"))))
    known = lambda r: all(len(p) < 8 or p in text for p in re.findall(rb"[\t\n\r\x20-\x7e]+", r)) and sum(len(p) for p in re.findall(rb"[\t\n\r\x20-\x7e]{4,}", r)) > len(r) * .5
    other = [r for r in runs if not known(r[0])]
    print("%s: %d bytes shared, %d of them not text of the source" % (program, sum(len(r) for r, _ in runs), sum(len(r) for r, _ in other)))
    for r, at in sorted(other, key=lambda r: -len(r[0]))[:8]: print("   %5d bytes, original file at %#x: %r" % (len(r), at, r[:70]))
