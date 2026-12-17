#!/bin/sh
# Unpacks the game's archives and converts models, textures, sounds, speech and videos.
# usage: extract.sh GAME_DIR OUT_DIR [--fbx]
#   GAME_DIR  the folder with BUNDLE.000 and DATA/ (on the CD: ROGUE)
#   --fbx     also convert the models to .fbx (needs Blender)
# The output is copyrighted game data: never publish it.
set -eu
[ $# -ge 2 ] || { sed -n '2,7s/^# //p' "$0" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
game=$1 out=$2 fbx=${3:-}
[ -z "$fbx" ] || [ "$fbx" = --fbx ] || { echo "unknown option: $fbx" >&2; exit 2; }
[ -f "$game/BUNDLE.000" ] && [ -f "$game/DATA/OUT/DATA.HDR" ] || { echo "no BUNDLE.000 and DATA/OUT/DATA.HDR in $game" >&2; exit 1; }

build=$here/../../build-rsarc
cmake -S "$here/rsarc" -B "$build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$build" >/dev/null

arc=$out/archives
mkdir -p "$arc"
for f in BUNDLE.000 BUNDLE.001 BUNDLE.002 BUNDLE.003 DATA/BUNDLE.000 DATA/BUNDLE.001; do
    [ ! -f "$game/$f" ] || "$build/rsarc" extract "$game/$f" "$arc/$(echo "$f" | tr /. __)"
done
"$build/rsarc" extract "$game/DATA/OUT/DATA.HDR" "$arc/DATA_OUT"

python3 "$here/models.py" "$arc/DATA_OUT/files" "$out"
python3 "$here/sounds.py" "$arc/DATA_OUT/files" "$out"
python3 "$here/menu.py" "$arc/BUNDLE_000/files" "$out"
[ -z "$fbx" ] || blender -b -P "$here/to_fbx.py" -- "$out/models_glb" "$out/models_fbx"
