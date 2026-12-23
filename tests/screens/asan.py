#!/usr/bin/env python3
"""Sums up the AddressSanitizer reports of a run: count, kind, place, the memory it hit, the screens."""
import collections, glob, re, sys

found = collections.OrderedDict()
for path in glob.glob(sys.argv[1] + "/*/asan*"):
    for block in re.split(r"(?m)^=+$", open(path, errors="replace").read()):
        kind = re.search(r"ERROR: AddressSanitizer:? (\S+)", block)
        if not kind:
            continue
        frames = [(f, re.sub(r".*/src/", "", at)) for f, at in re.findall(r"#\d+ 0x\w+ in (\S+) (\S+)", block.split("\n\n")[0])]
        access = re.search(r"(READ|WRITE) of size \d+", block)
        where = re.search(r"is located .*", block)
        entry = found.setdefault((kind.group(1), access.group(0) if access else "", tuple(frames[:3])), [0, set(), where.group(0) if where else ""])
        entry[0] += 1
        entry[1].add(path.split("/")[-2])
for (kind, access, frames), (count, screens, where) in sorted(found.items(), key=lambda x: -x[1][0]):
    print(count, kind, access, " < ".join("%s %s" % f for f in frames), "|", where, "|", " ".join(sorted(screens))[:80])
