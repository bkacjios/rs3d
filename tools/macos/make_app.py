#!/usr/bin/env python3
"""On a Mac: packs the program without the original's data as "Rogue Squadron 3D.app", in a zip.
usage: make_app.py PROGRAM OUT.zip [VERSION]    needs Apple's Command Line Tools and the submodules
The signature is an ad hoc one, which Macs with an Apple chip need to run a program at all. It names nobody, and there is no
notarization by Apple: a downloaded app has to be allowed once in the system settings.
       make_app.py --icon    makes ../icon/rs3d.icns from rs3d.svg, on any system with rsvg-convert"""
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ICON = os.path.join(HERE, "..", "icon", "rs3d.icns")
NAME = "Rogue Squadron 3D"


def icon():
    body = b""
    for kind, size in ((b"ic11", 32), (b"ic12", 64), (b"ic07", 128), (b"ic08", 256), (b"ic09", 512)):
        png = subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), ICON[:-4] + "svg"], check=True, capture_output=True).stdout
        body += kind + (len(png) + 8).to_bytes(4, "big") + png
    with open(ICON, "wb") as f:
        f.write(b"icns" + (len(body) + 8).to_bytes(4, "big") + body)


def main():
    if sys.argv[1] == "--icon":
        return icon()
    program, out = sys.argv[1], os.path.abspath(sys.argv[2])
    version = sys.argv[3] if sys.argv[3:] else "1.0"
    sys.path.insert(0, os.path.join(HERE, ".."))
    import licenses
    with tempfile.TemporaryDirectory() as work:
        app = os.path.join(work, NAME + ".app")
        os.makedirs(app + "/Contents/MacOS")
        os.makedirs(app + "/Contents/Resources")
        exe = app + "/Contents/MacOS/rogue_squadron_re"
        shutil.copy(program, exe)
        shutil.copy(ICON, app + "/Contents/Resources/rs3d.icns")
        with open(app + "/Contents/Resources/LICENSES.txt", "w", encoding="utf-8") as f:
            f.write(licenses.text())
        with open(app + "/Contents/Info.plist", "wb") as f:
            plistlib.dump({
                "CFBundleName": NAME, "CFBundleDisplayName": NAME, "CFBundleIdentifier": "org.rs3d.game",
                "CFBundleExecutable": "rogue_squadron_re", "CFBundleIconFile": "rs3d", "CFBundlePackageType": "APPL",
                "CFBundleInfoDictionaryVersion": "6.0", "CFBundleShortVersionString": version, "CFBundleVersion": version,
                "LSMinimumSystemVersion": "12.0", "LSApplicationCategoryType": "public.app-category.action-games",
                "NSHighResolutionCapable": True, "NSPrincipalClass": "NSApplication",
            }, f)
        subprocess.run(["strip", "-x", exe], check=True)
        subprocess.run(["codesign", "--force", "--sign", "-", app], check=True)
        subprocess.run(["codesign", "--verify", "--strict", "--verbose", app], check=True)
        if os.path.exists(out):
            os.remove(out)
        subprocess.run(["ditto", "-c", "-k", "--keepParent", app, out], check=True)
    print("%s: %.1f MB" % (out, os.path.getsize(out) / 1e6))


main()
