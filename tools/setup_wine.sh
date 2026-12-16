#!/usr/bin/env bash
# Build the Wine runtime for Rogue Squadron 3D (idempotent).
#   work/wineprefix  dedicated prefix (Wine WoW64: runs the 32-bit game)
#   work/game        writable copy of ROGUE/ROGUE (C:\Rogue in the prefix)
#   work/cd          read-only mirror of the CD's \ROGUE dir (D:, type cdrom,
#                    label ROGUE_1_000) so the game's CD check passes
# The original install under ROGUE/ is only read.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$ROOT/work"
ORIG="$ROOT/ROGUE/ROGUE"
export WINEPREFIX="$WORK/wineprefix" WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="

mkdir -p "$WORK/logs"
[ -f "$WINEPREFIX/system.reg" ] || wineboot -i

if [ ! -d "$WORK/game" ]; then
    mkdir -p "$WORK/game"
    cp -r "$ORIG/." "$WORK/game/"
    chmod -R u+w "$WORK/game"
fi
# The installer created PlayerProfiles; the game only creates it on profile save.
mkdir -p "$WORK/game/PlayerProfiles/Backup"
[ -f "$WORK/game/original.exe" ] || cp "$ORIG/ROGUE SQUADRON.EXE" "$WORK/game/original.exe"

if [ ! -d "$WORK/cd/ROGUE" ]; then
    mkdir -p "$WORK/cd/ROGUE"
    cp -r "$ORIG/DATA" "$WORK/cd/ROGUE/DATA"
    cp "$ORIG"/BUNDLE.00? "$WORK/cd/ROGUE/"
    # The CD check fopen()s <CD>\Rogue\Data\bundle.000 with "w" and fails if
    # that succeeds (it would also truncate the file): keep the mirror read-only.
    chmod -R a-w "$WORK/cd/ROGUE"
fi
printf 'ROGUE_1_000\n' > "$WORK/cd/.windows-label"

ln -sfn ../../game "$WINEPREFIX/drive_c/Rogue"
ln -sfn ../../cd   "$WINEPREFIX/dosdevices/d:"
wine regedit /S "$(winepath -w "$ROOT/decomp/tools/rogue.reg")"
# No default virtual desktop: run_game.sh runs the hooked game in a plain window (RE_WINDOWED) and
# starts `explorer /desktop=` itself when one is needed (--original, --shot, --desktop).
wineserver -w
echo "runtime ready: $WINEPREFIX"
