#!/bin/sh
# Copies the S30 build and the game's data to the PocketGo S30 over its USB network (root@10.42.0.2).
#   tools/s30/deploy.sh [build dir]          program and launcher
#   tools/s30/deploy.sh [build dir] data     also the game's data from ../work/game and ../work/cd (once)
# The data is your copy of the game: it stays on your card.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/../.."
BUILD="${1:-$ROOT/build-s30}"
DEV="${S30_HOST:-root@10.42.0.2}"
DIR=/mnt/sd/home/ports/rs3d
OBJCOPY="$(command -v llvm-objcopy || command -v arm-none-eabi-objcopy)"
"$OBJCOPY" --strip-debug "$BUILD/rogue_squadron_re" "$BUILD/rogue_squadron_re.stripped"
ssh "$DEV" "mkdir -p $DIR"
if [ "$2" = data ]; then
    GAME="$ROOT/../work/game"
    scp -r "$GAME/BUNDLE.000" "$GAME/BUNDLE.001" "$GAME/BUNDLE.002" "$GAME/BUNDLE.003" "$GAME/DATA" "$DEV:$DIR/"
    ssh "$DEV" "[ -d $DIR/PlayerProfiles ]" || scp -r "$GAME/PlayerProfiles" "$DEV:$DIR/"
    scp -r "$ROOT/../work/cd" "$DEV:$DIR/"
fi
scp "$BUILD/rogue_squadron_re.stripped" "$DEV:$DIR/rogue_squadron_re.new"
ssh "$DEV" "mv $DIR/rogue_squadron_re.new $DIR/rogue_squadron_re && chmod +x $DIR/rogue_squadron_re"
scp "$HERE/Rogue Squadron 3D.sh" "$DEV:/mnt/sd/games/"
scp -q "$(dirname "$0")/Rogue Squadron 3D.png" "$DEV:/mnt/sd/games/"
echo "deployed to $DEV:$DIR"
