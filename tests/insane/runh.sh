#!/bin/bash
# Differential test with the harness tests/fett/h.h: runh.sh t_text [args] (a file in tests/insane, or a path
# like platform/t_ctrl relative to tests/). The original EXE is mapped into a 32-bit Linux process; the "original" run
# uses the untouched code, the "new" run has our C hooked over it by address, both from the same snapshot. Needs gcc -m32.
D=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$1; case "$SRC" in */*) ;; *) SRC=insane/$SRC;; esac
T=${TMPDIR:-/tmp}/re_diff7h_$(basename "$SRC")
gcc -m32 -no-pie -fno-pie -std=gnu23 ${EXTRA_CFLAGS} -I"$D/tests/insane/win" -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w -DRE_ROOT="\"$(dirname "$D")\"" \
    -D_GNU_SOURCE= -include "$D/src/re/prelude.h" -I"$D/types" -I"$D/src" -I"$D/tests/fett" -g "$D/tests/$SRC.c" -o "$T" -lm && shift && "$T" "$@"
