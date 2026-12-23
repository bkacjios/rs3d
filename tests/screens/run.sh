#!/bin/bash
# Opens every screen of the front end and every mission of the 64-bit Linux build (README.md).   run.sh [screens|missions]
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$HERE/../..; export HERE
export BIN=$(realpath "${BIN:-$ROOT/build-linux64/rogue_squadron_re}") GAME=$(realpath "${GAME:-$ROOT/../work/game}")
export OUT=$(realpath -m "${OUT:-$ROOT/build-screens}"); mkdir -p "$OUT"
{   # no blanks at the end: xargs would join the next line
    [ "$1" = missions ] || sed 's/#.*//; s/ *$//; /^$/d' "$HERE/screens.txt"
    [ "$1" = screens ] || for i in $(seq 1 19); do echo "mission 0 $i ${SECONDS_EACH:-20} none"; done
} > "$OUT/list.txt"
xargs -P"${JOBS:-8}" -L1 "$HERE/one.sh" < "$OUT/list.txt" | tee "$OUT/result.txt"
ls "$OUT"/*/asan* >/dev/null 2>&1 && python3 "$HERE/asan.py" "$OUT"
ok=$(grep -c '^ok' "$OUT/result.txt"); all=$(wc -l < "$OUT/list.txt"); echo "$ok of $all"
[ "$ok" = "$all" ]
