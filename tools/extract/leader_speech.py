#!/usr/bin/env python3
"""Hangar descriptions for the ships this game says nothing about, out of your own Rogue Leader disc (GameCube, USA).
usage: leader_speech.py DISC.iso|.gcm|.gcz GAME_DIR [REBEL_STRIKE_DISC]
With your own Rebel Strike disc (USA) also the TIE Bomber's, which needs ffmpeg or Blender on the PATH.
Writes .wav files into the folders of the ships' mods, GAME_DIR/mods/<ship>/hangar, and for the Naboo Starfighter, which is the game's
own, into GAME_DIR/mods/naboo_speech/speech (docs/mods.md, Sounds). They sound as compressed as this game's own lines.
They are copyrighted game data: never publish them. The editor leaves them out of a mod package."""
import math, os, re, shutil, struct, subprocess, sys, tempfile, zlib
from operator import mul

# Entries of audio/voiceDir (their bytes are in r2voice.vdy), and where they go
LINES = {'slave1/hangar': (1921, 1922), 'naboo_speech/speech': (1924, 1925), 'tie_fighter/hangar': (1942,),
         'tie_advanced/hangar': (1919, 1920)}
STRIKE_LINES = {'tie_bomber/hangar': (b'nar00t180', b'nar00t181')}      # on the disc of Rebel Strike
VOICES = 3947               # of the USA disc
RMS = 8000.0                # of the voiced frames; this game's hangar lines

class Disc:
    def __init__(self, path):
        self.f = open(path, 'rb')
        head = self.f.read(32)
        self.gcz = struct.unpack_from('<I', head)[0] == 0xB10BC001
        if self.gcz:
            self.packed, _, self.size, blocks = struct.unpack('<QQII', head[8:])
            self.at = struct.unpack('<%dQ' % blocks, self.f.read(8 * blocks))
            self.base = 32 + 12 * blocks
        if self.read(0x1c, 4) != bytes.fromhex('c2339f3d'):
            sys.exit('not a GameCube disc image (.iso, .gcm or .gcz)')

    def block(self, i):
        mask = (1 << 63) - 1
        start = self.at[i] & mask
        end = self.at[i + 1] & mask if i + 1 < len(self.at) else self.packed
        self.f.seek(self.base + start)
        data = self.f.read(end - start)
        return data if self.at[i] >> 63 else zlib.decompress(data)

    def read(self, offset, n):
        if not self.gcz:
            self.f.seek(offset)
            return self.f.read(n)
        first, last = offset // self.size, (offset + n - 1) // self.size
        data = b''.join(self.block(i) for i in range(first, last + 1))
        return data[offset - first * self.size:][:n]

    def files(self):        # name without its folder -> offset, size
        offset, size = struct.unpack('>II', self.read(0x424, 8))
        fst = self.read(offset, size)
        n, found = struct.unpack_from('>I', fst, 8)[0], {}
        for i in range(1, n):
            name, start, length = struct.unpack_from('>III', fst, 12 * i)
            if name >> 24 == 0:
                at = n * 12 + name
                found[fst[at:fst.index(b'\0', at)].decode('latin1').lower()] = start, length
        return found

def dsp_decode(data, coef):         # the GameCube's DSP-ADPCM: 14 samples in 8 bytes
    out, h1, h2 = [], 0, 0
    for at in range(0, len(data) - 7, 8):
        c1, c2 = coef[2 * (data[at] >> 4 & 7)], coef[2 * (data[at] >> 4 & 7) + 1]
        shift = (data[at] & 15) + 11
        for b in data[at + 1:at + 8]:
            for x in (b >> 4, b & 15):
                y = (((x - 16 if x > 7 else x) << shift) + 1024 + c1 * h1 + c2 * h2) >> 11
                h1, h2 = max(-32768, min(32767, y)), h1
                out.append(h1)
    return out

# ---- GSM 06.10, there and back: what is left of the sound is as src/musyx/gsm.c would play it.
LAR_A = (20, 20, 20, 20, 13.637, 15, 8.334, 8.824)
LAR_B = (0, 0, 4, -5, 0.184, -3.5, -0.666, -2.235)
LAR_MIN = (-32, -32, -16, -16, -8, -8, -4, -4)
LAR_OFFSET = (0, 0, -0x1000, 0x1400, -0xbc, 0xe00, 0x2aa, 0x8f0)
LAR_INV = (0x3333, 0x3333, 0x3333, 0x3333, 0x4b17, 0x4444, 0x7ade, 0x740c)
QLB = (3277, 11469, 21299, 32767)
NRFAC = (29128, 26215, 23832, 21846, 20165, 18725, 17476, 16384)
H = [h / 8192 for h in (-134, -374, 0, 2054, 5741, 8192, 5741, 2054, 0, -374, -134)]
EXP, MANT = (-4, -3, -2, -2, -1, -1, -1, -1), (7, 7, 3, 7, 1, 3, 5, 7)
SEGMENTS = ((0, 13, 3, 1), (13, 27, 2, 2), (27, 40, 1, 3), (40, 160, 0, 4))

def lar_decode(code):
    return [((((c + m) * 1024 + o) * inv + 0x4000) >> 15) << 1 for c, m, o, inv in zip(code, LAR_MIN, LAR_OFFSET, LAR_INV)]

def reflection(lar):
    out = []
    for v in lar:
        a = abs(v)
        a = a << 1 if a < 0x2b33 else a + 0x2b33 if a < 0x4e66 else (a >> 2) + 0x6600
        out.append(max(-1, min(1, (-1 if v < 0 else 1) * min(a, 0x7fff) / 32768)))
    return out

def pulses(xmaxc, codes):
    exp, mant = (EXP[xmaxc], MANT[xmaxc]) if xmaxc < 8 else ((xmaxc - 8) >> 3, xmaxc & 7)
    half = 1 << 5 - exp if exp < 6 else 0
    return [((c * 0x2000 - 0x7000) * (mant * 0x800 + 0x47ff) + 0x4000 >> 15) + half >> 6 - exp for c in codes]

class Coder:
    def __init__(self):
        self.so = self.sof = self.pre = 0.0
        self.u = [0.0] * 8
        self.old = [0] * 8
        self.dp = [0] * 120
        self.v = [0.0] * 9
        self.post = 0.0

    def frame(self, pcm):
        s = []
        for x in pcm:               # half scale, without DC, highs raised
            x *= 0.5
            self.sof = x - self.so + 0.999 * self.sof
            self.so = x
            s.append(self.sof - self.pre * 28180 / 32768)
            self.pre = self.sof
        acf = [sum(map(mul, s[k:], s)) for k in range(9)]
        r = [0.0] * 8
        if acf[0] > 0:              # Schur
            p, k = acf[:], acf[:8]
            for n in range(8):
                if p[0] < abs(p[1]) or p[0] <= 0: break
                r[n] = -p[1] / p[0]
                if n == 7: break
                p[0] += p[1] * r[n]
                for m in range(1, 8 - n):
                    p[m], k[m] = p[m + 1] + k[m] * r[n], k[m] + p[m + 1] * r[n]
        code = []
        for i, v in enumerate(r):
            a = abs(v)
            a = a if a < 0.675 else 2 * a - 0.675 if a < 0.95 else 8 * a - 6.375
            q = math.floor(LAR_A[i] * (-a if v < 0 else a) + LAR_B[i] + 0.5)
            code.append(max(0, min(-2 * LAR_MIN[i] - 1, q - LAR_MIN[i])))
        lar, d, u, filters = lar_decode(code), [], self.u, []
        for start, end, a, b in SEGMENTS:
            now = lar if a == 0 else [(o * a + n * b) >> 2 for o, n in zip(self.old, lar)]
            rp = reflection(now)
            filters.append((start, end, rp))
            for x in s[start:end]:
                save = x
                for i in range(8):
                    t = u[i]
                    u[i], save, x = save, t + rp[i] * x, x + rp[i] * t
                d.append(x)
        self.old = lar
        got = []
        for j in range(0, 160, 40):
            sub, dp = d[j:j + 40], self.dp
            best, lag = max((sum(map(mul, sub, dp[120 - n:160 - n])), -n) for n in range(40, 121))
            lag = -lag
            back = dp[120 - lag:160 - lag]
            power = sum(map(mul, back, back))
            gain = best / power if power and best > 0 else 0
            bc = 0 if gain <= 0.2 else 1 if gain <= 0.5 else 2 if gain <= 0.8 else 3
            guess = [(QLB[bc] * x + 0x4000) >> 15 for x in back]
            e = [0.0] * 5 + [x - g for x, g in zip(sub, guess)] + [0.0] * 5
            x = [sum(map(mul, e[k:k + 11], H)) for k in range(40)]
            grid = max(range(4), key=lambda m: sum(v * v for v in x[m:m + 37:3]))
            x = [max(-32767, min(32767, int(v))) for v in x[grid:grid + 37:3]]
            top, exp = max(map(abs, x)), 0
            while exp < 6 and top >> 9 + exp: exp += 1
            xmaxc = (top >> exp + 5) + (exp << 3)
            exp = (xmaxc >> 3) - 1 if xmaxc > 15 else 0
            mant = xmaxc - (exp << 3)
            if mant == 0: exp, mant = -4, 7
            else:
                while mant <= 7: mant, exp = mant << 1 | 1, exp - 1
                mant -= 8
            codes = [max(0, min(7, ((v << 6 - exp) * NRFAC[mant] >> 27) + 4)) for v in x]
            erp = [0] * 40
            erp[grid:grid + 37:3] = pulses(xmaxc, codes)
            self.dp = dp[40:] + [a + b for a, b in zip(erp, guess)]
            got += self.dp[80:]
        out, v = [], self.v         # the decoder: the filter turned round, the highs lowered again
        for start, end, rp in filters:
            for x in got[start:end]:
                for i in range(7, -1, -1):
                    x -= rp[i] * v[i]
                    v[i + 1] = v[i] + rp[i] * x
                v[0] = x
                self.post = x + self.post * 28180 / 32768
                out.append(max(-32768, min(32767, int(self.post * 2))))
        return out

def compressed(pcm):                # as this game's lines sound; quiet frames are silent
    pcm, coder, out = pcm + [0] * (-len(pcm) % 160), Coder(), []
    for at in range(0, len(pcm), 160):
        frame = pcm[at:at + 160]
        out += coder.frame(frame) if max(map(abs, frame)) >= 48 else [0] * 160
    return out

MARK = b'From a game disc: never publish'      # src/editor/mod_package.cpp looks for it
def wav(pcm, rate):
    info = b'INFOICOP' + struct.pack('<I', len(MARK) + 1) + MARK + b'\0'
    data = struct.pack('<%dh' % len(pcm), *pcm)
    body = b'WAVE' + b'LIST' + struct.pack('<I', len(info)) + info
    body += b'fmt ' + struct.pack('<IHHIIHH', 16, 1, 1, rate, rate * 2, 2, 16) + b'data' + struct.pack('<I', len(data)) + data
    return b'RIFF' + struct.pack('<I', len(body)) + body

def write(game, place, sounds):     # sounds: rate, samples
    mod = place.split('/')[0]
    if mod != 'naboo_speech' and not os.path.isdir(os.path.join(game, 'mods', mod)):
        print('mods/%s is not there: left out' % mod)
        return
    folder = os.path.join(game, 'mods', *place.split('/'))
    os.makedirs(folder, exist_ok=True)
    for i, (rate, pcm) in enumerate(sounds, 1):
        name = os.path.join(folder, ('naboo_%d.wav' if mod == 'naboo_speech' else '%d.wav') % i)
        with open(name, 'wb') as f: f.write(wav(compressed(level(pcm)), rate))
        print('%s: %.1f s' % (name, len(pcm) / rate))

def loudness(pcm):                  # of the frames with a voice in them
    power = sorted((sum(x * x for x in pcm[i:i + 160]) / 160 for i in range(0, len(pcm) - 159, 160)), reverse=True)
    power = [p for p in power if p > power[0] / 1000] if power else [1]
    return (sum(power) / len(power)) ** 0.5

CUT = 4100                          # Hz: this game's lines have next to nothing above, though they are stored at 16 kHz
def muffle(pcm, rate):
    tap = [2 * CUT / rate * (math.sin(x) / x if x else 1) * (0.54 + 0.46 * math.cos(math.pi * i / 40))
           for i in range(-40, 41) for x in [2 * math.pi * CUT / rate * i]]
    pcm = [0] * 40 + pcm + [0] * 40
    return [sum(map(mul, pcm[i:i + 81], tap)) for i in range(len(pcm) - 80)]

def level(pcm):                     # as loud as this game's, with the peaks pressed together above KNEE as theirs are
    gain = 1.0
    for _ in range(6):
        out = [limit(x * gain) for x in pcm]
        gain *= RMS / loudness(out)
    return [int(limit(x * gain)) for x in pcm]

KNEE = 14000.0
def limit(x):
    a = abs(x)
    return x if a <= KNEE else math.copysign(KNEE + (31000 - KNEE) * math.tanh((a - KNEE) / (31000 - KNEE)), x)

# ---- Rebel Strike: Ogg Vorbis without the Ogg, in chunks of its own ("VID1")
def chunks(b, at, end):             # tag, where, size
    while at + 8 <= end:
        size = struct.unpack_from('>I', b, at + 4)[0]
        if size < 8: return
        yield b[at:at + 4], at, size
        at += size

def packets(b, at, end):            # each after its size: 4 bits with the number of bits - 1, then those
    while at + 1 < end:
        x = int.from_bytes(b[at:at + 4], 'little')
        width = (x & 15) + 1
        size = x >> 4 & (1 << width) - 1
        at += (4 + width + 7) // 8
        if size == 0 or at + size > end: return
        yield b[at:at + size]
        at += size

def ogg_page(packet, granule, number, flags):
    page = struct.pack('<4sBBqIII', b'OggS', 0, flags, granule, 1, number, 0)
    page += bytes([len(packet) // 255 + 1]) + b'\xff' * (len(packet) // 255) + bytes([len(packet) % 255]) + packet
    crc = 0
    for x in page:
        crc ^= x << 24
        for _ in range(8): crc = (crc << 1 ^ (0x104c11db7 if crc >> 31 else 0)) & 0xffffffff
    return page[:22] + struct.pack('<I', crc) + page[26:]

def strike_ogg(b):                  # rate, Ogg Vorbis file
    top = {}
    for tag, at, size in chunks(b, 0, len(b)): top.setdefault(tag, []).append((at, size))
    (head, size), info = top[b'HEAD'][0], b.index(b'VAUD')
    rate, total = struct.unpack_from('>I', b, info + 4)[0], struct.unpack_from('>I', b, info + 32)[0]
    first, setup = packets(b, info + 36, head + size)
    audio = []
    for at, size in top[b'FRAM']:
        for tag, a, _ in chunks(b, at + 32, at + size):
            if tag == b'AUDD': audio += packets(b, a + 20, a + 16 + struct.unpack_from('>I', b, a + 12)[0])
    comment = b'\x03vorbis' + struct.pack('<IIB', 0, 0, 1)
    out = [ogg_page(first, 0, 0, 2), ogg_page(comment, 0, 1, 0), ogg_page(setup, 0, 2, 0)]
    for i, p in enumerate(audio, 1): out.append(ogg_page(p, total * i // len(audio), i + 2, 4 if i == len(audio) else 0))
    return rate, b''.join(out)

BLENDER = "import aud; open(%r, 'wb').write((aud.Sound(%r).data()[:, 0].clip(-1, 1) * 32767).astype('<i2').tobytes())"
def vorbis_decode(ogg):             # 16 bit, mono
    with tempfile.TemporaryDirectory() as folder:
        src, dst = os.path.join(folder, 'line.ogg'), os.path.join(folder, 'line.raw')
        with open(src, 'wb') as f: f.write(ogg)
        if shutil.which('ffmpeg'):
            run = ['ffmpeg', '-v', 'error', '-i', src, '-ac', '1', '-f', 's16le', dst]
        elif shutil.which('blender'):
            run = ['blender', '-b', '--factory-startup', '--python-expr', BLENDER % (dst, src)]
        else: sys.exit('Rebel Strike needs ffmpeg or Blender on the PATH')
        subprocess.run(run, check=True, stdout=subprocess.DEVNULL)
        with open(dst, 'rb') as f: raw = f.read()
    return list(struct.unpack('<%dh' % (len(raw) // 2), raw))

def resample(pcm, rate, to):        # and nothing above CUT, as muffle
    out, step, cut, reach = [], rate / to, 2 * CUT / rate, 40
    pcm = [0] * reach + pcm + [0] * (reach + 1)
    for n in range(int((len(pcm) - 2 * reach - 1) / step)):
        at = n * step
        i = int(at)
        y = 0.0
        for k in range(1, 2 * reach):
            d = i + k - reach - at
            x = math.pi * cut * d
            y += pcm[i + k] * cut * (math.sin(x) / x if x else 1) * (0.54 + 0.46 * math.cos(math.pi * d / reach))
        out.append(y)
    return out

def strike_lines(path):
    disc = Disc(path)
    files = disc.files()
    if not {'data.dir', 'data.dat', 'r3voice_eng_all.vdy'} <= files.keys(): sys.exit('not a USA disc of Rebel Strike')
    row = re.search(rb'audio/voiceDir_eng_all\s+(\d+)\s+(\d+)', disc.read(*files['data.dir']))
    voices = disc.read(files['data.dat'][0] + int(row[1]), int(row[2]))
    names, _, _, count = struct.unpack_from('>4I', voices)
    found = {}
    for i in range(count):
        entry, name = struct.unpack_from('>II', voices, 16 + 8 * i)
        found[voices[names + name:voices.index(b'\0', names + name)]] = struct.unpack_from('>II', voices, entry + 4)
    for place, names in STRIKE_LINES.items():
        sounds = []
        for name in names:
            offset, size = found[name]
            rate, ogg = strike_ogg(disc.read(files['r3voice_eng_all.vdy'][0] + offset, size))
            sounds.append((16000, resample(vorbis_decode(ogg), rate, 16000)))
        yield place, sounds

def main():
    disc, game = Disc(sys.argv[1]), sys.argv[2]
    files = disc.files()
    if not {'data.dir', 'data.dat', 'r2voice.vdy'} <= files.keys(): sys.exit('not a disc of Rogue Leader')
    row = re.search(rb'audio/voiceDir\s+(\d+)\s+(\d+)', disc.read(*files['data.dir']))
    voices = disc.read(files['data.dat'][0] + int(row[1]), int(row[2]))
    first, end = struct.unpack_from('>II', voices, 4)
    if (end - first) // 56 != VOICES: sys.exit('only the USA disc is known')
    for place, entries in LINES.items():
        sounds = []
        for i in entries:
            rate, offset, _, size = struct.unpack_from('>2xHIII', voices, first + 56 * i)
            coef = struct.unpack_from('>16h', voices, first + 56 * i + 24)
            sounds.append((rate, muffle(dsp_decode(disc.read(files['r2voice.vdy'][0] + offset, size), coef), rate)))
        write(game, place, sounds)
    for place, sounds in strike_lines(sys.argv[3]) if len(sys.argv) > 3 else ():
        write(game, place, sounds)

if __name__ == '__main__':
    if len(sys.argv) not in (3, 4): sys.exit(__doc__)
    main()