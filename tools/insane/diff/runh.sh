#!/bin/bash
# Differential test with the fett harness (tools/fett/diff/h.h): runh.sh t_text [args]. The original EXE is mapped
# into a 32-bit Linux process; the "original" run uses the untouched code, the "new" run has our C hooked over it by
# address, both from the same snapshot. Needs gcc -m32.
D=$(cd "$(dirname "$0")/../../.." && pwd)
T=${TMPDIR:-/tmp}/re_diff7h_$1
gcc -m32 -std=gnu23 -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w -DRE_ROOT="\"$(dirname "$D")\"" \
    ${EXTRA_CFLAGS} -I"$D/include" -I"$D/types" -I"$D/src" -I"$D/tools/fett/diff" -g "$D/tools/insane/diff/$1.c" -o "$T" -lm && shift && "$T" "$@"
