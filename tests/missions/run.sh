#!/bin/bash
# Differential test of an object handler against the original EXE .
#   tests/missions/run.sh t_yacht [runs] [first seed]
#   tests/missions/run.sh                              all of them, JOBS at once (4)
# Maps the original EXE into a 32-bit Linux process (needs gcc -m32), replaces the callees of the handler by logging
# stubs (gen_stubs.py tables in specs_*.inc), runs the original handler and our C from the same random state and compares
# the call logs (callee, arguments, order), the return value and all memory.
D=$(cd "$(dirname "$0")/../.." && pwd)
if [ $# = 0 ]; then
    one() { o=$(bash "$1" "$2" 2>&1); c=$?; [ $c = 0 ] && echo "ok   $2: $(tail -n 1 <<<"$o")" || { echo "BAD  $2 (exit $c)"; head -n 12 <<<"$o"; exit 1; }; }
    export -f one
    basename -a -s .c "$D"/tests/missions/t_*.c | xargs -P"${JOBS:-4}" -I{} bash -c 'one "$0" {}' "$D/tests/missions/run.sh"
    exit
fi
T=${TMPDIR:-/tmp}/re_diff_$1
gcc -m32 -no-pie -fno-pie -std=gnu23 -O2 -march=pentiumpro -mfpmath=387 -fno-strict-aliasing -fwrapv -w -DRE_ROOT="\"$(dirname "$D")\"" \
    ${MUT:+-I"$MUT"} -D_GNU_SOURCE= -include "$D/src/re/prelude.h" -I"$D/types" -I"$D/src" -I"$D/tests/missions" -g "$D/tests/missions/$1.c" -o "$T" -lm && shift && "$T" "$@"
