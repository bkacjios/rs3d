#!/usr/bin/env python3
"""samples and speech -> .wav.   usage: sounds.py EXTRACTED_FILES_DIR OUT_DIR"""
import ctypes, re, struct, sys, wave
from pathlib import Path
src, out = Path(sys.argv[1]) / 'data', Path(sys.argv[2])
def wav(p, rate, pcm):
    p.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(p), 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(pcm)

sdir, samp = (src / 'sound/sdir_SND').read_bytes(), (src / 'sound/samp_SND').read_bytes()
o = n = 0; secs = []; cut = 0
while struct.unpack_from('<H', sdir, o)[0] != 0xffff:
    i, _, off, r, ln, ls, ll = struct.unpack_from('<HHIIIII', sdir, o); o += 24
    r &= 0xffffff; ln &= 0xffffff; d = samp[off:off + ln * 2]; cut += len(d) != ln * 2
    wav(out / 'sounds' / ('sample_%03d%s.wav' % (i, '_loop' if ll else '')), r, d); n += 1; secs.append(ln / r)
print(n, 'samples, %.2f-%.1f s, cut %d' % (min(secs), max(secs), cut))

def texts():
    b = (src / 'voice_TXT').read_bytes(); langs, cnt = struct.unpack_from('<HH', b)
    lo = struct.unpack_from('<%dI' % (langs + 1), b, 4); s = lo[0]; r = []
    for i in range(cnt):
        p, k, t = s + struct.unpack_from('<H', b, s + 2 * i)[0], 0xF5, bytearray()
        while p < len(b):
            c = b[p] ^ k; k = b[p]; p += 1
            if not c: break
            t.append(c)
        r.append(t.decode('cp1252', 'replace'))
    return r

g = ctypes.CDLL('libgsm.so.1'); g.gsm_create.restype = ctypes.c_void_p
g.gsm_decode.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_void_p]; g.gsm_destroy.argtypes = [ctypes.c_void_p]
W = [6, 6, 5, 5, 4, 4, 3, 3] + ([7, 2, 2, 6] + [3] * 13) * 4
b = (src / 'speech').read_bytes(); cnt = struct.unpack_from('>I', b)[0]; tx = texts(); bad = 0; total = 0
print(cnt, 'speech entries,', len(tx), 'subtitles'); lst = []
for e, v in enumerate(struct.unpack_from('>%dI' % cnt, b, 4)):
    off, rate = v & 0xffffff, 16000 if v >> 24 else 8000
    mag, frames, hr, dw = struct.unpack_from('>4sHHI', b, off); assert mag == b'MORT'; dw &= 0xffffff
    # words are big-endian with the bits taken lowest first: one long little-endian number
    bits = int.from_bytes(b''.join(b[off + i:off + i + 4][::-1] for i in range(12, dw * 4, 4)), 'little'); pos = 0
    def get(k):
        global pos
        r = (bits >> pos) & ((1 << k) - 1); pos += k; return r
    d = g.gsm_create(); pcm = bytearray(); buf = ctypes.create_string_buffer(320); run = voiced = 0
    for _ in range(frames):
        if not run: voiced = not get(1); run = get(7 if voiced else 4) + 1
        run -= 1
        if voiced:
            x = 0xD
            for k in W: x = x << k | get(k)
            bad += g.gsm_decode(d, x.to_bytes(33, 'big'), buf) != 0; pcm += buf.raw
        else: pcm += bytes(320)
    bad += pos > (dw - 3) * 32; g.gsm_destroy(d); total += frames * 160 / rate
    t = re.sub(r'\s+', ' ', tx[e]) if e < len(tx) else ''
    name = 'speech_%03d %s' % (e, re.sub(r"[^\w' -]", '', t)[:60].strip()); wav(out / 'speech' / (name.strip() + '.wav'), rate, bytes(pcm)); lst.append('%03d\t%s' % (e, t))
(out / 'speech' / 'subtitles.txt').write_text('\n'.join(lst) + '\n')
print('speech total %.0f s, errors %d' % (total, bad))
