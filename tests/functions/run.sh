#!/bin/bash
# Compare every function with the original (README.md).   run.sh [-n iterations] [-v] [address...]
set -e
cd "$(dirname "$0")/../.."
B=${BUILD:-build-fn}; EXE=${ORIGINAL_EXE:-../work/game/original.exe}; J=${JOBS:-$(( $(nproc) > 2 ? $(nproc) - 2 : 1 ))}
F="-fno-inline -fno-ipa-sra -fno-ipa-cp -fno-ipa-ra -fno-ipa-icf -fno-ipa-pure-const -fno-ipa-vrp -fno-ipa-modref -fno-partial-inlining"
F="$F -fno-optimize-sibling-calls -maccumulate-outgoing-args -fno-schedule-insns2"
cmake -S . -B "$B" -DCMAKE_TOOLCHAIN_FILE=cmake/i686-w64-mingw32.cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DRE_STANDALONE=OFF \
    -DRE_FIXES=OFF -DRE_ENHANCEMENTS=OFF -DRE_GOG=OFF -DRE_SDL=OFF -DRE_MODERN_RENDERER=OFF "-DCMAKE_C_FLAGS=$F" >/dev/null
cmake --build "$B" -j"$J" --target rogue_re >/dev/null
gcc -m32 -O2 -g -no-pie -fno-pie -fcf-protection=none -mno-sse -mfpmath=387 -fno-stack-protector -Wl,-Ttext-segment=0x60000000 \
    -o "$B/runner" tests/functions/runner.c -lm
python3 tests/functions/table.py "$EXE" "$B/rogue_re.dll" "$B/table.txt"
rm -f "$B"/result.*
nice "$B/runner" "$B/table.txt" "$EXE" "$B/rogue_re.dll" "$B/result" -j "$J" "$@"
python3 tests/functions/summary.py "$B" tests/functions/known.txt
