#!/bin/bash
# Mutation check: mut.sh TEST SRCFILE 'sed-expr' [args...]: runs TEST with a mutated copy of SRCFILE (path under src/)
# and reports whether the differential test notices (expected: FAIL / bad > 0).
D=$(cd "$(dirname "$0")/../../.." && pwd)
T=$1; F=$2; E=$3; shift 3
M=$(mktemp -d); mkdir -p "$M/$(dirname "$F")"; sed -E "$E" "$D/src/$F" > "$M/$F"
if cmp -s "$M/$F" "$D/src/$F"; then echo "MUTATION DID NOT CHANGE THE FILE: $E"; rm -rf "$M"; exit 2; fi
out=$(EXTRA_CFLAGS="-I$M" timeout ${MUT_TIMEOUT:-400} "$(dirname "$0")/run.sh" "$T" "$@" 2>&1 | grep -v " diffs, " | tail -1)
if echo "$out" | grep -q ", 0 bad$"; then echo "SURVIVED  $F: $E"; else echo "caught    $F: $E"; fi
rm -rf "$M"
