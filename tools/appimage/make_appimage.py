#!/usr/bin/env python3
"""Packs the native Linux build as an AppImage (cmake -DRE_APPIMAGE=ON). Needs mksquashfs, objdump, strip and pefile.
usage: make_appimage.py PROGRAM ORIGINAL_EXE GAME_DIR RUNTIME OUT
ORIGINAL_EXE: for its icon, or "none": the icon of this project
GAME_DIR: the folder with BUNDLE.000 and DATA, to pack the game's data too; "" leaves it out."""
import os, re, shutil, subprocess, sys
from pathlib import Path

try:
    import pefile
except ImportError:
    pefile = None       # only for the icon of an original EXE

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import exe_icon
import licenses
import own_icon

OLDEST_GLIBC = (2, 39)       # SteamOS 3.6
DATA = 'BUNDLE.000 BUNDLE.001 BUNDLE.002 BUNDLE.003 DATA/BUNDLE.000 DATA/BUNDLE.001 DATA/OUT/DATA.HDR DATA/OUT/DATA.DAT'.split()
DESKTOP = """[Desktop Entry]
Type=Application
Name=Rogue Squadron 3D
Exec=rogue_squadron_re
Icon=rogue_squadron_re
Categories=Game;
"""


def check_glibc(f):
    need = subprocess.run(['objdump', '-p', f], check=True, capture_output=True, text=True).stdout
    bad = {v for v in re.findall(r'\bGLIBC_(\S+)', need)
           if not re.fullmatch(r'[\d.]+', v) or tuple(map(int, v.split('.'))) > OLDEST_GLIBC}
    if bad:
        sys.exit('%s needs GLIBC_%s: too new for glibc %d.%d (see src/linux/old_glibc.c)' % (f, ', '.join(sorted(bad)), *OLDEST_GLIBC))


def icon(exe, out):
    pixels = own_icon.rgba(256) if exe == 'none' else exe_icon.rgba(pefile.PE(exe))
    out.write_bytes(exe_icon.png(*pixels, scale=256 // pixels[0]))


def find(folder, path):
    """folder/path, upper and lower case ignored"""
    for part in path.split('/'):
        folder = next((f for f in folder.iterdir() if f.name.upper() == part), None) if folder.is_dir() else None
        if not folder: return None
    return folder


def main():
    program, exe, game, runtime, out = sys.argv[1:]
    app = Path(out).with_suffix('.AppDir')
    shutil.rmtree(app, ignore_errors=True)
    app.mkdir()
    subprocess.run(['strip', '-o', app / 'rogue_squadron_re', program], check=True)
    check_glibc(app / 'rogue_squadron_re')
    shutil.copy(Path(__file__).with_name('AppRun'), app / 'AppRun')
    (app / 'rogue_squadron_re.desktop').write_text(DESKTOP)
    (app / 'LICENSES.txt').write_text(licenses.text())
    icon(exe, app / 'rogue_squadron_re.png')
    (app / '.DirIcon').symlink_to('rogue_squadron_re.png')
    if game:
        for n in DATA:
            src = find(Path(game), n)
            if not src: sys.exit('no %s in %s (RE_APPIMAGE_GAME_DIR)' % (n, game))
            to = app / 'game' / n
            to.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src, to)
    squash = Path(out).with_suffix('.squashfs')
    subprocess.run(['mksquashfs', app, squash, '-root-owned', '-noappend', '-comp', 'zstd', '-quiet', '-no-progress'], check=True)
    with open(out, 'wb') as f:
        f.write(Path(runtime).read_bytes())
        f.write(squash.read_bytes())
    os.chmod(out, 0o755)
    squash.unlink()
    shutil.rmtree(app)
    print('%s: %.0f MB%s' % (out, os.path.getsize(out) / 1e6, ', with the game\'s data: do not publish it' if game else ''))


main()
