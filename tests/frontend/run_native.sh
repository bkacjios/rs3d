#!/bin/bash
# Is the code portable? run_native.sh t_jpeg [cases per file]: compiles it as plain C for this machine (t_jpeg_native.c)
# and compares every decoded picture with what the original code makes (t_jpeg -dump). CC and EXTRA choose the compiler and flags.
# With some of the random settings the original reads or writes beyond its buffers, or uses memory that it never set. What
# comes of that depends on what is in memory, so those cases are counted but not compared: the address sanitizer finds the
# former, two runs with different contents of fresh memory the latter.
D=$(cd "$(dirname "$0")/../.." && pwd)
N=${2:-6}
T=$(mktemp -d) && trap 'rm -rf "$T"' EXIT
${CC:-gcc} -std=gnu23 -O2 -fsanitize=address -fno-strict-aliasing -fwrapv -w -DRE_ROOT="\"$(dirname "$D")\"" -DRE_STANDALONE $EXTRA \
    -include "$D/src/re/prelude.h" -I"$D/tests/frontend" -I"$D/src" -g "$D/tests/frontend/$1_native.c" -o "$T/native" -lm || exit 1
export ASAN_OPTIONS=detect_leaks=0
"$D/tests/frontend/run.sh" "$1" "$N" -dump > "$T/original" & a=$!
"$T/native" "$N" 165 > "$T/one" 2> "$T/log" & b=$!
"$T/native" "$N" 60 > "$T/two" 2> /dev/null & c=$!
wait $a && wait $b && wait $c || exit 1
tail -1 "$T/log"
[ -n "$KEEP" ] && cp "$T/one" "$KEEP"
paste -d'|' "$T/original" "$T/one" "$T/two" | awk -F'|' '
    $2 !~ / status 0 / { beyond++; next }
    $2 != $3 { unset++; next }
    { n++ } $1 != $2 { bad++; print "original: " $1; print "native:   " $2 }
    END { printf "%d cases compared, %d differ; not compared: %d beyond a buffer, %d with unset memory\n", n, bad, beyond, unset
          exit bad > 0 || n == 0 }'
