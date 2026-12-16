#!/bin/bash
# Mutation check: mut.sh TEST SRCFILE 'sed-expr' [args...]: runs TEST with a mutated copy of SRCFILE (path under src/)
# and reports whether the differential test notices (expected: FAIL / bad > 0).
D=$(cd "$(dirname "$0")/../../.." && pwd)
T=$1; F=$2; E=$3; shift 3
M=$(mktemp -d); mkdir -p "$M/$(dirname "$F")"; sed -E "$E" "$D/src/$F" > "$M/$F"
if cmp -s "$M/$F" "$D/src/$F"; then echo "MUTATION DID NOT CHANGE THE FILE: $E"; rm -rf "$M"; exit 2; fi
# own TMPDIR: runh.sh builds into $TMPDIR, parallel runs would overwrite each other's program
out=$(TMPDIR="$M" EXTRA_CFLAGS="-I$M -iquote $D/src/$(dirname "$F")" timeout ${MUT_TIMEOUT:-400} "$(dirname "$0")/runh.sh" "$T" "$@" 2>&1); rc=$?
# a mutation only counts as caught when the test itself reports bad cases; build errors, crashes and timeouts are listed apart
if echo "$out" | grep -qE "(error:|undefined reference)"; then echo "BUILD ERROR $F: $E"
elif [ $rc = 124 ]; then echo "TIMEOUT   $F: $E"
elif echo "$out" | grep -v " diffs, " | tail -1 | grep -q ", 0 bad$"; then echo "SURVIVED  $F: $E"
elif echo "$out" | grep -qE "(^BAD|[1-9][0-9]* bad)"; then echo "caught    $F: $E"
else echo "CRASH/rc $rc $F: $E"; fi
rm -rf "$M"
