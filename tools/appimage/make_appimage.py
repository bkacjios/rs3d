#!/usr/bin/env python3
"""Packs the native Linux build as an AppImage (cmake -DRE_APPIMAGE=ON). Needs mksquashfs, objdump, strip, pefile and Pillow.
usage: make_appimage.py PROGRAM ORIGINAL_EXE GAME_DIR RUNTIME OUT
GAME_DIR: the folder with BUNDLE.000 and DATA, to pack the game's data too; "" leaves it out."""
import io, os, re, shutil, struct, subprocess, sys
from pathlib import Path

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
    import pefile
    from PIL import Image
    pe = pefile.PE(str(exe), fast_load=True)
    pe.parse_data_directories([pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE']])
    res = {}
    for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        for e in t.directory.entries if t.id in (3, 14) else ():
            d = e.directory.entries[0].data.struct
            res[t.id, e.id] = pe.get_data(d.OffsetToData, d.Size)
    group = next(v for (t, _), v in sorted(res.items()) if t == 14)
    n = struct.unpack_from('<H', group, 4)[0]
    head, body = bytearray(struct.pack('<3H', 0, 1, n)), b''
    for i in range(n):
        entry = group[6 + 14 * i:20 + 14 * i]
        head += entry[:12] + struct.pack('<I', 6 + 16 * n + len(body))
        body += res[3, struct.unpack_from('<H', entry, 12)[0]]
    im = Image.open(io.BytesIO(bytes(head) + body))
    im.size = max(im.info['sizes'])
    im.convert('RGBA').resize((256, 256), Image.Resampling.NEAREST).save(out)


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
