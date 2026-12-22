#!/bin/sh
# Rogue Squadron 3D (PC decompilation, RE_S30 build) on the PocketGo S30: the program and the game's data (BUNDLE.000-003,
# DATA, PlayerProfiles) in /mnt/sd/home/ports/rs3d, the CD's files in its cd folder. Log in /tmp/rs3d.log.
# Optional debug environment in rs3d.env (VAR=value lines).
[ -f /mnt/sd/home/ports/rs3d/rs3d.env ] && set -a && . /mnt/sd/home/ports/rs3d/rs3d.env && set +a
cd /mnt/sd/home/ports/rs3d && RE_CD_DIR=/mnt/sd/home/ports/rs3d/cd exec ./rogue_squadron_re > /tmp/rs3d.log 2>&1
