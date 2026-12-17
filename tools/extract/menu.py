#!/usr/bin/env python3
"""The menus' sounds (.SAD) -> .wav and animated backgrounds (.SNM) -> .mkv, .mp4. Needs ffmpeg with the sanm decoder.
usage: menu.py EXTRACTED_FILES_DIR OUT_DIR      (the files of BUNDLE.000)"""
import shutil, struct, subprocess, sys, wave
from pathlib import Path


def chunks(b, o, end):
    while o + 8 <= end:
        tag, n = struct.unpack_from('>4sI', b, o)
        yield tag, b[o + 8:o + 8 + n]
        o += 8 + n + (n & 1)


def sound(src, dst):
    """SAUD: a list of chunks; SD6M holds unsigned 16-bit mono samples, SHDR the rate"""
    b = src.read_bytes()
    assert b[:4] == b'SAUD', src
    c = dict(chunks(b, 8, len(b)))
    pcm = bytearray(c[b'SD6M'])
    pcm[1::2] = bytes(x ^ 0x80 for x in pcm[1::2])
    with wave.open(str(dst), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(struct.unpack_from('<H', c[b'SHDR'])[0])
        w.writeframes(pcm)


def ffmpeg(src, dst, *args):
    subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-y', '-i', str(src), '-fps_mode', 'passthrough', *args, str(dst)], check=True)


def main():
    src, out = Path(sys.argv[1]), Path(sys.argv[2])
    sads, snms = sorted(src.rglob('*.SAD')), sorted(src.rglob('*.SNM'))
    (out / 'sounds/launcher').mkdir(parents=True, exist_ok=True); (out / 'videos').mkdir(parents=True, exist_ok=True)
    for f in sads: sound(f, out / 'sounds/launcher' / (f.stem + '.wav'))
    for f in snms:
        v = out / 'videos' / (f.stem.lower() + '.snm')
        shutil.copyfile(f, v)
        ffmpeg(f, v.with_suffix('.mkv'), '-c:v', 'libx264rgb', '-crf', '0', '-preset', 'slow')      # lossless
        ffmpeg(f, v.with_suffix('.mp4'), '-vf', 'pad=ceil(iw/2)*2:ceil(ih/2)*2', '-c:v', 'libx264', '-crf', '12',
               '-preset', 'slow', '-pix_fmt', 'yuv420p', '-movflags', '+faststart')
    print(len(sads), 'menu sounds,', len(snms), 'videos')


main()
