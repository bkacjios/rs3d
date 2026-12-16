#!/bin/bash
# Differential test with the fett harness (tools/fett/diff/h.h): runh.sh t_text [args] (a file in tools/insane/diff, or a path
# like platform/diff/t_ctrl relative to tools/). The original EXE is mapped into a 32-bit Linux process; the "original" run
# uses the untouched code, the "new" run has our C hooked over it by address, both from the same snapshot. Needs gcc -m32.
D=$(cd "$(dirname "$0")/../../.." && pwd)
SRC=$1; case "$SRC" in */*) ;; *) SRC=insane/diff/$SRC;; esac
T=${TMPDIR:-/tmp}/re_diff7h_$(basename "$SRC")
gcc -m32 -std=gnu23 -I"$D/tools/insane/diff/win" -O2 -fno-strict-aliasing -fwrapv -march=pentiumpro -mfpmath=387 -w -DRE_ROOT="\"$(dirname "$D")\"" \
    ${EXTRA_CFLAGS} -I"$D/include" -I"$D/types" -I"$D/src" -I"$D/tools/fett/diff" -g "$D/tools/$SRC.c" -o "$T" -lm && shift && "$T" "$@"
