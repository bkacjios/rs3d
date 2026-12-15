#!/bin/bash
# Build rs3d_camfix.exe (chase camera fix patcher) into decomp/build/.
# Needs the original EXEs (below) to compute the patches.
set -e
D="$(cd "$(dirname "$0")/../.." && pwd)"
cmake --build "$D/build" --target rogue_camfix iforce2_camfix
mkdir -p "$D/tools/camfix/out"
# Known EXEs: CD / update 1.2 (work/game/original.exe) and GOG/Steam (work/patches/gog/, from
# the GOG installer setup_sw_rogue_squadron3d_2.0.0.3.exe; skipped if absent).
VARIANTS=("CD 1.2=$D/../work/game/original.exe")
GOG="$D/../work/patches/gog/Rogue Squadron.EXE"
[ -f "$GOG" ] && VARIANTS+=("GOG=$GOG")
# Steam: same build, .text encrypted by SteamStub, which refuses a modified EXE: the EXE stays
# unchanged and the fix goes in as an IFORCE2.dll proxy (build/IFORCE2.dll).
STEAM="$D/../work/patches/steam/Rogue Squadron.EXE"
[ -f "$STEAM" ] && VARIANTS+=("proxy:Steam=$STEAM")
VARIANTS+=("--proxy-dll=$D/build/IFORCE2.dll")
python3 "$D/tools/camfix/gen_patch.py" "$D/tools/camfix/out/patch_data.h" "$D/build/rogue_camfix.dll" "${VARIANTS[@]}"
i686-w64-mingw32-gcc -O2 -s -static -o "$D/build/rs3d_camfix.exe" "$D/tools/camfix/patcher.c" \
    -I"$D/tools/camfix"
echo "built $D/build/rs3d_camfix.exe"
