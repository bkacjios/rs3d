#!/bin/bash
# Mutation check: mut.sh TEST SRCFILE(relative to src) 'FUNC' 'old' 'new' [runs]
# Output: a line with 'with differences' = caught; SURVIVED; or NOT COUNTED (compile error / crash: fix the mutation).
# Copies src/SRCFILE into a scratch dir, replaces the first occurrence of `old` after the line starting with FUNC, runs the test with MUT.
D=$(cd "$(dirname "$0")/../../.." && pwd)
M=${TMPDIR:-/tmp}/re_missionsmut_$1_$$
mkdir -p "$M/$(dirname "$2")"; cp "$D/src/$2" "$M/$2"
python3 - "$M/$2" "$3" "$4" "$5" <<'E' || { rm -rf "$M"; exit 2; }
import sys
p, fn, a, b = sys.argv[1:5]
s = open(p).read(); i = s.rfind(fn)
if i < 0 or a not in s[i:]: print("mutation text not found:", a); sys.exit(1)
open(p, 'w').write(s[:i] + s[i:].replace(a, b, 1))
E
echo "MUT [$4] -> [$5]"
MUT=$M "$D/tools/missions/diff/run.sh" "$1" "${6:-3000}" 1 2>&1 | awk '/ [1-9][0-9]* with differences/ { print; f = 1 } / runs, 0 with differences/ { ok = 1 } /error:|Segmentation|core dumped/ { bad = 1; last = $0 } END { if (bad) print "NOT COUNTED (compile error or crash): " last; else if (!f && ok) print "SURVIVED (no differences)"; else if (!f) print "NOT COUNTED (no result lines)" }'
rm -rf "$M"
