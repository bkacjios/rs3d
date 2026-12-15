#!/bin/bash
# Build rs3d_camfix.exe (chase camera fix patcher) into decomp/build/.
# Needs the original v1.0 EXE at work/game/original.exe to compute the patch.
set -e
D="$(cd "$(dirname "$0")/../.." && pwd)"
cmake --build "$D/build" --target rogue_camfix
mkdir -p "$D/tools/camfix/out"
python3 "$D/tools/camfix/gen_patch.py" "$D/../work/game/original.exe" "$D/build/rogue_camfix.dll" \
    "$D/tools/camfix/out/patch_data.h"
i686-w64-mingw32-gcc -O2 -s -static -o "$D/build/rs3d_camfix.exe" "$D/tools/camfix/patcher.c" \
    -I"$D/tools/camfix"
echo "built $D/build/rs3d_camfix.exe"
