#!/bin/bash
# The fonts and layers: run_fonts.sh [cases, default 240]. Runs the same random calls with the original code, with our C in
# its place (32 bit, on the EXE's data, as in the hook DLL) and with our C as a plain program for this machine, and compares
# what they leave behind. The last runs with the address sanitizer. "run_fonts.sh -v CASE" shows the first difference.
# CC and EXTRA choose the compiler and flags of the plain program.
D=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d) && trap 'rm -rf "$T"' EXIT
F="-std=gnu23 -O2 -fno-strict-aliasing -fwrapv -w -g -D_GNU_SOURCE= -DRE_ROOT=\"$(dirname "$D")\" -include $D/src/re/prelude.h -I$D/tests/frontend -I$D/src"
gcc -m32 -no-pie -fno-pie -march=pentiumpro -mfpmath=387 $F "$D/tests/frontend/t_fonts.c" -o "$T/t32" -lm & a=$!
${CC:-gcc} -DRE_STANDALONE -fsanitize=address $EXTRA $F "$D/tests/frontend/t_fonts_native.c" -o "$T/native" -lm & b=$!
wait $a && wait $b || exit 1
export ASAN_OPTIONS=detect_leaks=0
if [ "$1" = -v ]; then
    "$T/t32" original "$2" 1 -v > "$T/o"; "$T/t32" ours "$2" 1 -v > "$T/u"; "$T/native" "$2" 1 -v > "$T/n"
    cmp "$T/o" "$T/u"; cmp "$T/o" "$T/n"
    diff "$T/o" "$T/u" | cut -c1-300 | head -8; diff "$T/o" "$T/n" | cut -c1-300 | head -8
    [ -n "$KEEP" ] && cp "$T"/[oun] "$KEEP"
    exit
fi
N=${1:-240}; J=4; P=()
for ((i = 0; i < J; i++)); do
    s=$((N * i / J)); c=$((N * (i + 1) / J - s))
    "$T/t32" original $s $c > "$T/o$i" & P+=($!)
    "$T/t32" ours $s $c > "$T/u$i" & P+=($!)
    "$T/native" $s $c > "$T/n$i" 2> "$T/e$i" & P+=($!)
done
for p in "${P[@]}"; do wait $p || exit 1; done
head -1 "$T/e0"; grep -hm1 ERROR "$T"/e?
paste -d'|' <(cat "$T"/o?) <(cat "$T"/u?) <(cat "$T"/n?) | awk -F'|' '
    { n++ } $1 ~ / status / { crash++; print $1 }
    $1 != $2 { bad++; print "original: " $1; print "ours:     " $2 }
    $1 != $3 { worse++; print "original: " $1; print "native:   " $3 }
    END { printf "%d cases (%d crashed in the original): %d differ in 32 bits, %d in the plain program\n", n, crash, bad, worse; exit bad + worse + crash > 0 || n == 0 }'
