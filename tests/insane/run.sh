#!/bin/bash
# clami differential test. usage: run.sh [-C] t_script CASEFILE...   (see t_script.c for options)
# Maps the original EXE into a 32-bit Linux process, runs whole scripts through the original code and
# through our C sources (all their RE_HOOKs written over the originals) and compares, after every
# interpreter step, the return codes, log (native calls, error texts, allocations), symbol tables,
# threads and heap. Needs gcc -m32. Case files: gen_cases.py. Env SRCDIR overrides the source dir
# (used by mutate.sh), OUT the output binary prefix.
D=$(cd "$(dirname "$0")/../.." && pwd)
W=$D/tests/insane
SRC=${SRCDIR:-$D/src/Libs/insane/source/clami}
COV=
if [ "$1" = "-C" ]; then COV=--coverage; shift; fi
T=${OUT:-${TMPDIR:-/tmp}/re_diff7}_$1
N=$1; shift
CF="-m32 -fno-pie -include $D/src/re/prelude.h -std=gnu23 ${OPT:--O1} -fno-strict-aliasing -fwrapv -w -DRE_ROOT=\"$(dirname "$D")\" -I$D/include -I$D/types -I$D/src -g $COV"
OBJ=$(mktemp -d)
EXTRA=${EXTRA_SRC:-}
for f in Code Exec Symbol $EXTRA; do
  [ -f "$SRC/$f.c" ] || continue
  gcc $CF -include "$W/sys.h" -c "$SRC/$f.c" -o "$OBJ/$f.o" || exit 1
done
gcc ${CF/-O1/-O0} -I"$W" -c "$W/$N.c" -o "$OBJ/$N.o" || exit 1
gcc -m32 -no-pie -fno-pie $COV "$OBJ"/*.o -o "$T" -lm || exit 1
if [ -n "$COV" ]; then mkdir -p "$OBJ/cov"; fi
JOBS=${JOBS:-1}
if [ "$JOBS" -gt 1 ]; then
  for ((i=0;i<JOBS;i++)); do "$T" -T $i/$JOBS "$@" > "$OBJ/out.$i" 2>&1 & done; wait
  cat "$OBJ"/out.* | grep -v "^SUMMARY\|^STATES\|^hooks registered"
  cat "$OBJ"/out.* | awk '/^SUMMARY/{r+=$3;f+=$5;i+=$7;x+=$9;s+=$11} /^STATES/{for(k=2;k<=NF;k++){split($k,a,":");st[a[1]]+=a[2]}} END{printf "runs %d failed %d inconclusive %d, %d records compared, %d dead stale words (poke-verified) ignored\n",r,f,i,x,s; printf "interpreter states reached (nest top, per step):"; n=0; for(k in st){n++; l=l" "k"("st[k]")"} print l; print n" distinct"}'
  rc=0; grep -q "^FAIL\|^INCONC" "$OBJ"/out.* && rc=1
else
  GCOV_PREFIX_STRIP=0 "$T" "$@"; rc=$?
fi
if [ -n "$COV" ]; then
  # line/branch coverage of our C (identical logic runs on the new side only); .gcov files go to $COVDIR
  mkdir -p "${COVDIR:-$OBJ/cov}"
  (cd "$OBJ" && gcov -b -c *.o 2>/dev/null | grep -A3 "File '.*clami" | grep -v "^--"; cp *.c.gcov "${COVDIR:-$OBJ/cov}"/ 2>/dev/null)
fi
rm -rf "$OBJ"
exit $rc
