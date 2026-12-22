#!/bin/sh
# On the device: runs the game for SECONDS with the launcher stopped (/bin/true bind-mounted over it keeps the frontend
# from restarting it), then brings the launcher back. Log in /tmp/rs3d.log.
# Usage: run-test.sh SECONDS
. /etc/profile.d/s30.sh
D=/mnt/sd/home/ports/rs3d
trap 'umount /usr/bin/s30-launcher' EXIT
mount --bind /bin/true /usr/bin/s30-launcher
while pidof s30-launcher >/dev/null; do killall s30-launcher 2>/dev/null; sleep 0.5; done
sleep 1
cd $D
[ -f rs3d.env ] && set -a && . ./rs3d.env && set +a
RE_CD_DIR=$D/cd LD_PRELOAD=/usr/lib/s30/libs30lease.so timeout "$1" ./rogue_squadron_re > /tmp/rs3d.log 2>&1
echo "exit=$?" >> /tmp/rs3d.log
