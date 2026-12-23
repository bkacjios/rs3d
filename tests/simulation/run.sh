#!/bin/bash
# Differential test: run.sh t_world [args]. Maps the original EXE into a 32-bit Linux process, runs
# the original functions and our C from the same state and compares all globals and heap (h.h).
# Needs gcc -m32. Windows, HAL and file calls are patched to stubs; the game itself is not started.
D=$(cd "$(dirname "$0")/../.." && pwd)
T=${TMPDIR:-/tmp}/re_diff_$1
gcc -m32 -no-pie -fno-pie -std=gnu23 -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w -DRE_ROOT="\"$(dirname "$D")\"" \
    -D_GNU_SOURCE= -include "$D/src/re/prelude.h" -I"$D/types" -I"$D/src" -g "$D/tests/simulation/$1.c" -o "$T" -lm && shift && "$T" "$@"
