#!/bin/bash
# Differential test: run.sh t_jpeg [args]. Maps the original EXE into a 32-bit Linux process, runs the
# original code and our C from the same state and compares (copy of tools/simulation/diff/run.sh, includes
# from tools/frontend/diff). Needs gcc -m32. EXTRA="-DJPEG_C=\"/path/mutated.c\"" adds compiler flags.
D=$(cd "$(dirname "$0")/../../.." && pwd)
T=${TMPDIR:-/tmp}/re_diff6_$1_$$
gcc -m32 -std=gnu23 -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w -DRE_ROOT="\"$(dirname "$D")\"" \
    $EXTRA -I"$D/tools/frontend/diff" -I"$D/include" -I"$D/types" -I"$D/src" -g "$D/tools/frontend/diff/$1.c" -o "$T" -lm && shift && "$T" "$@"; r=$?; rm -f "$T"; exit $r
