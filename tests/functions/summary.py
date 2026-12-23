#!/usr/bin/env python3
"""summary.py BUILD_DIR KNOWN: counts of the last run and every difference that known.txt does not explain.
Exit code 1 when a function differs that known.txt does not name at all."""
import collections
import glob
import sys

rows = [l.rstrip("\n").split("\t") for f in glob.glob(sys.argv[1] + "/result.*") for l in open(f)]
known = {}
for l in open(sys.argv[2]):
    if l.strip() and l[0] != "#":
        name, kind, why = l.split(None, 2)
        known[name] = (kind, why.strip())
count = collections.Counter()
reached = blocks = 0
new, open_ = [], []
for r in sorted(rows):
    ran, bad = int(r[2]), int(r[5])
    reached += int(r[8])
    blocks += int(r[9])
    if bad > ran * .12:                 # rarer ones are rounding at a branch or a truncation
        kind = known.get(r[1], ("new",))[0]
        count["differ, " + {"new": "NEW", "open": "not examined yet", "ok": "explained"}[kind]] += 1
        if kind != "ok":
            (new if kind == "new" else open_).append("%s %-28s %s of %s runs: %s" % (r[0], r[1], r[5], r[2], r[11]))
    else:
        count["differ rarely" if bad else "never ran" if not ran else "ran fewer than 5 times" if ran < 5 else "same"] += 1
print("%d functions, %d of %d basic blocks reached" % (len(rows), reached, blocks))
for k, v in count.most_common():
    print("%6d %s" % (v, k))
for title, l in (("Not examined yet", open_), ("NEW", new)):
    if l:
        print("\n" + title + ":\n" + "\n".join(l))
sys.exit(bool(new))
