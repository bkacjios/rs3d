#!/usr/bin/env python3
"""Packs the Android app: make_apk.py SDK ABI LIBRARY STRIP OUT.apk [ICON.png]
Uses the SDK's build-tools and platform (the newest ones) and a JDK, without Gradle. Signed with the debug key of Android's tools
(~/.android/debug.keystore, made if there is none): good for installing it on one's own devices. For a release, in the environment:
RE_ANDROID_KEYSTORE (a file with one key), RE_ANDROID_KEYSTORE_PASSWORD, RE_VERSION (1.0) and RE_VERSION_CODE (a number that grows).
ICON.png: square, fills the icon's whole shape; the launcher cuts off up to a sixth on each side."""
import glob
import os
import re
import shutil
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import licenses
import own_icon


def newest(pattern):
    # only finished versions: 35.0.0, android-36
    found = [d for d in glob.glob(pattern) if re.fullmatch(r"[\d.]+", os.path.basename(d).replace("android-", ""))]
    if not found:
        sys.exit("%s: none installed" % pattern)
    return max(found, key=lambda d: [int(n) for n in re.findall(r"\d+", os.path.basename(d))])


def main():
    sdk, abi, lib, strip, out = sys.argv[1:6]
    tools, jar = newest(sdk + "/build-tools/*"), newest(sdk + "/platforms/*") + "/android.jar"
    work = out + ".dir"
    shutil.rmtree(work, ignore_errors=True)
    for d in ("res/mipmap-xxhdpi", "classes", "dex"):
        os.makedirs(os.path.join(work, d))
    run = lambda *a: subprocess.run([str(x) for x in a], check=True)
    shutil.copyfile(sys.argv[6] if sys.argv[6:] else own_icon.ANDROID, work + "/res/mipmap-xxhdpi/icon_full.png")
    os.makedirs(work + "/res/mipmap-anydpi-v26")
    with open(work + "/res/mipmap-anydpi-v26/icon.xml", "w") as f:
        f.write('<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">'
                '<background android:drawable="@mipmap/icon_full"/>'
                '<foreground android:drawable="@android:color/transparent"/></adaptive-icon>')
    release = os.environ.get("RE_ANDROID_KEYSTORE")
    with open(HERE + "/AndroidManifest.xml") as f:
        manifest = f.read()
    if os.environ.get("RE_VERSION"):
        manifest = re.sub(r'versionCode="\d+" android:versionName="[^"]*"', 'versionCode="%d" android:versionName="%s"' %
                          (int(os.environ["RE_VERSION_CODE"]), os.environ["RE_VERSION"]), manifest)
    if release:
        manifest = manifest.replace('android:debuggable="true" ', "")
    with open(work + "/AndroidManifest.xml", "w") as f:
        f.write(manifest)
    run(tools + "/aapt2", "compile", "--dir", work + "/res", "-o", work + "/res.zip")
    run(tools + "/aapt2", "link", "-I", jar, "--manifest", work + "/AndroidManifest.xml", "-o", work + "/base.apk", work + "/res.zip")
    java = glob.glob(HERE + "/java/**/*.java", recursive=True) + \
        glob.glob(ROOT + "/third_party/SDL/android-project/app/src/main/java/**/*.java", recursive=True)
    run("javac", "-nowarn", "-Xlint:none", "--release", "11", "-cp", jar, "-d", work + "/classes", *java)
    run(tools + "/d8", "--release", "--min-api", "28", "--lib", jar, "--output", work + "/dex",
        *glob.glob(work + "/classes/**/*.class", recursive=True))
    run(strip, "--strip-unneeded", "-o", work + "/libmain.so", lib)
    with zipfile.ZipFile(work + "/base.apk", "a", zipfile.ZIP_DEFLATED) as z:
        z.write(work + "/dex/classes.dex", "classes.dex")
        z.write(work + "/libmain.so", "lib/%s/libmain.so" % abi)
        z.writestr("assets/LICENSES.txt", licenses.text())
    run(tools + "/zipalign", "-f", "4", work + "/base.apk", work + "/aligned.apk")
    key = release or os.path.expanduser("~/.android/debug.keystore")
    if not os.path.exists(key):
        if release:
            sys.exit("no " + key)
        os.makedirs(os.path.dirname(key), exist_ok=True)
        run("keytool", "-genkeypair", "-keystore", key, "-storepass", "android", "-keypass", "android", "-alias", "androiddebugkey",
            "-dname", "CN=Android Debug,O=Android,C=US", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000")
    signer = ["--ks-pass", "env:RE_ANDROID_KEYSTORE_PASSWORD"] if release else \
        ["--ks-pass", "pass:android", "--key-pass", "pass:android", "--ks-key-alias", "androiddebugkey"]
    run(tools + "/apksigner", "sign", "--ks", key, *signer, "--v4-signing-enabled", "false", "--out", out, work + "/aligned.apk")
    shutil.rmtree(work)
    print("%s: %.1f MB" % (out, os.path.getsize(out) / 1e6))


main()
