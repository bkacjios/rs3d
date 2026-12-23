#!/bin/bash
# Differential test: run.sh t_jpeg [args]. Maps the original EXE into a 32-bit Linux process, runs the
# original code and our C from the same state and compares (copy of tests/simulation/run.sh, includes
# from tests/frontend). Needs gcc -m32. EXTRA="-DJPEG_C=\"/path/mutated.c\"" adds compiler flags.
D=$(cd "$(dirname "$0")/../.." && pwd)
T=${TMPDIR:-/tmp}/re_diff6_$1_$$
gcc -m32 -no-pie -fno-pie -std=gnu23 -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w -DRE_ROOT="\"$(dirname "$D")\"" \
    $EXTRA -D_GNU_SOURCE= -include "$D/src/re/prelude.h" -I"$D/tests/frontend" -I"$D/types" -I"$D/src" -g "$D/tests/frontend/$1.c" -o "$T" -lm && shift && "$T" "$@"; r=$?; rm -f "$T"; exit $r
