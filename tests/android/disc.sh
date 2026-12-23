#!/bin/sh
# Does the Android app read a CD image right (tools/android/java/org/rs3d/game/DiscImage.java)? disc.sh IMAGE.iso
# Compares with bsdtar, also for the same disc with 2352-byte sectors (.bin).
set -e
here=$(cd "$(dirname "$0")" && pwd); java=$here/../../tools/android/java/org/rs3d/game
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
javac -d "$t/c" "$java/Source.java" "$java/DiscImage.java" "$here/DiscTest.java"
mkdir "$t/x"; bsdtar -xf "$1" -C "$t/x" --exclude 'DIRECTX*' --exclude 'INSTALL*'
python3 - "$t" "$1" <<'P'
import os, sys, zlib
t, iso = sys.argv[1:]
with open(t + "/want", "w") as o:
    for d, _, fs in os.walk(t + "/x"):
        for f in fs:
            p = os.path.join(d, f)
            o.write("%08x %s\n" % (zlib.crc32(open(p, "rb").read()), os.path.relpath(p, t + "/x").replace("_", " ").upper()))
with open(iso, "rb") as i, open(t + "/disc.bin", "wb") as o:
    while b := i.read(2048):
        o.write(b"\0" + b"\xff" * 10 + b"\0" + b"\0\0\0\1" + b.ljust(2048, b"\0") + bytes(288))
P
sort "$t/want" -o "$t/want"
for f in "$1" "$t/disc.bin"; do java -cp "$t/c" org.rs3d.game.DiscTest "$f" | sort > "$t/got"; diff "$t/want" "$t/got"; echo "ok $(wc -l < "$t/got") files: $(basename "$f")"; done
