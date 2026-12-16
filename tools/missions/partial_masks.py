#!/usr/bin/env python3
"""List byte/word-mask selects in the original EXE: `sbb r32,r32` (0 or -1) followed by `and r8/r16,imm`
and an `add r32,k`. The -1 case is (0xffffff00 | imm) + k, NOT imm + k: a common porting mistake.

    tools/missions/partial_masks.py [START END]     # hex address range (default: whole .text)

Prints: address of the sbb, its function start (from the Ghidra export), and both values the select gives.
Check each hit inside the functions you port against your C.
"""
import bisect, re, subprocess, sys

ROOT = __file__.rsplit('/decomp/', 1)[0]
EXE = ROOT + '/work/bin/rogue_game.exe'
start, end = (sys.argv[1], sys.argv[2]) if len(sys.argv) == 3 else ('0x401000', '0x5b0000')
out = subprocess.run(['objdump', '-d', '-M', 'intel', f'--start-address={start}', f'--stop-address={end}', EXE],
                     capture_output=True, text=True).stdout
lines = [l.split('\t') for l in out.splitlines() if l.count('\t') >= 2]
lines = [(int(l[0].strip().rstrip(':'), 16), l[2].strip()) for l in lines]

funcs = []
for l in open(ROOT + '/analysis/ghidra/export/game/functions.tsv'):
    p = l.split('\t')
    try:
        funcs.append((int(p[0], 16), p[1]))
    except (ValueError, IndexError):
        pass
funcs.sort()
starts = [f[0] for f in funcs]
low = {'eax': ('al', 'ax'), 'ebx': ('bl', 'bx'), 'ecx': ('cl', 'cx'), 'edx': ('dl', 'dx')}

for i, (addr, ins) in enumerate(lines):
    m = re.match(r'sbb\s+(e[abcd]x),\1$', ins)
    if not m:
        continue
    reg, imm, k, width = m.group(1), None, None, 0
    for _, t in lines[i + 1:i + 5]:
        m2 = re.match(r'and\s+(\w+),(0x[0-9a-f]+)$', t)
        if m2 and imm is None and m2.group(1) in low[reg]:
            imm, width = int(m2.group(2), 16), (8 if m2.group(1).endswith('l') else 16)
            continue
        m3 = re.match(r'add\s+' + reg + r',(0x[0-9a-f]+)$', t)
        if m3 and imm is not None:
            k = int(m3.group(1), 16)
            break
    if imm is None:
        continue
    k = k or 0
    minus1 = ((0xffffffff ^ ((1 << width) - 1)) | imm) + k & 0xffffffff
    s = lambda v: hex(v) if v < 0x80000000 else '-' + hex((1 << 32) - v)
    f = funcs[bisect.bisect_right(starts, addr) - 1]
    print(f'{addr:08x}  {f[0]:08x} {f[1]:28}  0 -> {s(k & 0xffffffff)}   -1 -> {s(minus1)}   (wrong reading: {s(imm + k & 0xffffffff)})')
