#!/bin/bash
# Differential test for the Glide backend: run.sh t_gtex [args]. Maps the original EXE into a 32-bit Linux process; the
# "original" run uses the untouched code, the "new" run has our C hooked over it by address (as in the game), both from the
# same snapshot. The Glide entry points (table at 006d1330) point at logging stubs. Needs gcc -m32.
D=$(cd "$(dirname "$0")/../.." && pwd)
T=${TMPDIR:-/tmp}/re_diffg_$1
gcc -m32 -no-pie -fno-pie -std=gnu23 -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w -DRE_ROOT="\"$(dirname "$D")\"" \
    ${EXTRA_CFLAGS} -D_GNU_SOURCE= -include "$D/src/re/prelude.h" -I"$D/types" -I"$D/src" -g "$D/tests/renderer/$1.c" -o "$T" -lm && shift && "$T" "$@"
