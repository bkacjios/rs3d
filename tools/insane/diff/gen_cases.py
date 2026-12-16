#!/usr/bin/env python3
"""Case generator for t_script (see t_script.c for the format).
usage: gen_cases.py OUTDIR [--real EXTRACTED_DIR] [--random N SEED]
Real scripts (game data, never stored in the repo): every FCODE block of the *.SLB views and every
SCRIPTS/*.S file, with the #include lines flattened. Natives and constants that a script uses but does not
define are registered automatically (the natives log their arguments and return a hash)."""
import os, re, sys, random, glob

KEYW = set("for if while break continue do else goto return static public unsigned signed char uchar short ushort "
           "long ulong int uint string pchar pshort plong pint sizeof sleep".split())

def strip_code(t):
    t = re.sub(r'/\*.*?\*/', ' ', t, flags=re.S)
    t = re.sub(r'//[^\n]*', ' ', t)
    t = re.sub(r'"(\\.|[^"\\])*"', '""', t)
    return t

def analyse(text):
    t = strip_code(text)
    defined = set()
    for m in re.finditer(r'(?:^|[;{}\s])(?:public\s+|static\s+|unsigned\s+)*(?:char|uchar|short|ushort|long|ulong|int|uint|string|pchar|pshort|plong|pint|#proc|void)\s+([A-Za-z_]\w*)', t):
        defined.add(m.group(1))
    for m in re.finditer(r'#define\s+([A-Za-z_]\w*)', t): defined.add(m.group(1))
    for m in re.finditer(r'\(([^()]*)\)\s*\{', t):  # parameters
        for p in re.finditer(r'(?:char|uchar|short|ushort|long|ulong|int|uint|string|pchar|pshort|plong|pint)\s+([A-Za-z_]\w*)', m.group(1)): defined.add(p.group(1))
    natives = {}
    for m in re.finditer(r'([A-Za-z_]\w*)\s*\(', t):
        n = m.group(1)
        if n in KEYW or n in defined or n in natives: continue
        # argument count of this call
        i = m.end(); depth = 1; commas = 0; empty = True
        while i < len(t) and depth:
            c = t[i]
            if c == '(': depth += 1
            elif c == ')': depth -= 1
            elif c == ',' and depth == 1: commas += 1
            elif not c.isspace(): empty = False
            i += 1
        natives[n] = 0 if empty else commas + 1
    consts = set()
    for m in re.finditer(r'\b([A-Za-z_]\w*)\b(?!\s*\()', t):
        n = m.group(1)
        if n in KEYW or n in defined or n in natives or n in ('TRUE', 'FALSE', 'BIG'): continue
        if re.fullmatch(r'0[xX][0-9a-fA-F]+|\d+', n): continue
        if n.isupper() or n[0].isupper(): consts.add(n)
    return natives, consts

def case_text(scripts, extra_natives=None, files=None, analysed=None):
    """scripts: list of (name, text, flags); files: {name: text} for @file (in-memory #include targets)"""
    natives = {}; consts = set()
    for _, tx, _ in scripts:
        n, c = analyse(analysed if analysed is not None else tx); natives.update({k: v for k, v in n.items() if k not in natives}); consts |= c
    if extra_natives: natives.update(extra_natives)
    out = []
    for i, (n, a) in enumerate(sorted(natives.items())[:60]):
        out.append("@native %s %d %d" % (n, a, 0))
    for c in sorted(consts)[:240]:
        out.append("@const %s %d" % (c, (hash(c) & 0xffff) if False else (sum(ord(x) * (i + 1) for i, x in enumerate(c)) % 1000)))
    out.append("@native yieldn 0 17")
    for fname, ftx in (files or {}).items():
        out.append("@file %s" % fname); out.append(ftx.rstrip('\n')); out.append("@end")
    for name, tx, fl in scripts:
        out.append("@script %s %d" % (name, fl)); out.append(tx.rstrip('\n')); out.append("@end")
    return "\n".join(out) + "\n"

def flatten(text, sdir):
    def rep(m):
        f = os.path.join(sdir, m.group(1).replace('\\\\', '/').split('/')[-1].upper())
        return open(f, encoding='latin-1').read().replace('\r', '') if os.path.exists(f) else ''
    return re.sub(r'#include\s+"([^"]*)"', rep, text)

def include_files(text, sdir, got=None):
    """{in-memory name: text} for every #include reachable from text (names use '/' for the script's backslash)"""
    got = {} if got is None else got
    for m in re.finditer(r'#include\s+"([^"]*)"', text):
        key = re.sub(r'\\+', '/', m.group(1))
        if key in got: continue
        f = os.path.join(sdir, key.split('/')[-1].upper())
        if not os.path.exists(f): continue
        got[key] = open(f, encoding='latin-1').read().replace('\r', '')
        include_files(got[key], sdir, got)
    return got

def driver(text):
    """statements calling every top-level function of text with dummy arguments"""
    t = strip_code(text); calls = []
    for m in re.finditer(r'(?:^|[;{}\n])\s*(?:public\s+|static\s+)?(?:char|uchar|short|ushort|long|ulong|int|uint|string|pchar|pshort|plong|pint|void)\s+([A-Za-z_]\w*)\s*\(([^()]*)\)\s*\{', t):
        args = []
        for i, p in enumerate([x for x in m.group(2).split(',') if x.strip()]):
            args.append('"arg%d"' % i if re.match(r'\s*(pchar|string|char\s*\*)', p) else str(i * 3 + 1))
        calls.append('%s(%s);' % (m.group(1), ', '.join(args)))
    return "\n{\n" + "\n".join(calls) + "\n}\n"

INC = False

def real(outdir, root):
    n = 0
    sdir = None
    for p in glob.glob(root + '/**/SCRIPTS', recursive=True): sdir = p; break
    for p in sorted(glob.glob(root + '/**/*.S', recursive=True)):
        t = open(p, encoding='latin-1').read().replace('\r', '')
        name = os.path.basename(p)
        ft = flatten(t, sdir); ft = ft + driver(ft)
        if INC:
            raw = t + driver(ft)
            open(os.path.join(outdir, 'real_S_%s.case' % name), 'w').write(case_text([(name[:30], raw, 0), (name[:20] + '_c', raw, 2)], files=include_files(t, sdir), analysed=ft))
        else:
            open(os.path.join(outdir, 'real_S_%s.case' % name), 'w').write(case_text([(name[:30], ft, 0), (name[:20] + '_c', ft, 2)]))
        n += 1
    for p in sorted(glob.glob(root + '/**/*.SLB', recursive=True)):
        t = open(p, encoding='latin-1').read().replace('\r', '')
        blocks = re.findall(r'FCSTART[^\n]*\n(.*?)\n\s*FCEND', t, flags=re.S)
        base = os.path.basename(os.path.dirname(os.path.dirname(os.path.dirname(p)))) if False else p.split('/extracted/')[1].split('/')[0]
        for i, b in enumerate(blocks):
            fb = flatten(b, sdir)
            fn = os.path.join(outdir, 'real_%s_%s_%03d.case' % (base, os.path.basename(p), i))
            if INC:
                open(fn, 'w').write(case_text([('fcode%d' % i, b, 0)], files=include_files(b, sdir), analysed=fb))
            else:
                open(fn, 'w').write(case_text([('fcode%d' % i, fb, 0)]))
            n += 1
    return n

if __name__ == '__main__':
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    a = sys.argv[2:]
    if '--realinc' in a:
        INC = True; a = ['--real', a[a.index('--realinc') + 1]]
    if '--real' in a:
        print("real cases:", real(out, a[a.index('--real') + 1]))

# ---------------------------------------------------------------------------------------------
# synthetic programs
TYPES = ['char', 'uchar', 'short', 'ushort', 'long', 'ulong', 'int', 'uint']
PTRS = ['pchar', 'pshort', 'plong', 'pint']
NATIVES = [('n0', 0, 0), ('n1', 1, 0), ('n2', 2, 0), ('n3', 3, 0), ('ny', 0, 17), ('nr', 1, 33), ('nv', -1, 65),
           ('ns', 1, 4), ('nc', 1, 8), ('np', 1, 1)]
CONSTS = [('K1', 5), ('K2', 77), ('K3', 0x7fff0000), ('KNEG', -3)]
BINOPS = ['*', '/', '%', '+', '-', '<<', '>>', '<', '<=', '>', '>=', '==', '!=', '&', '^', '|', '&&', '||']
ASSIGN = ['=', '+=', '-=', '*=', '/=', '%=', '<<=', '>>=', '&=', '^=', '|=']

class Gen:
    def __init__(s, seed, errors=0.0):
        s.r = random.Random(seed); s.vars = []; s.arrs = []; s.fns = []; s.n = 0; s.errp = errors; s.loopv = 0
    def pick(s, l): return s.r.choice(l)
    def lit(s):
        k = s.r.random()
        if k < .5: return str(s.r.randint(0, 20))
        if k < .6: return str(s.r.randint(-1000, 100000))
        if k < .7: return '0x%x' % s.r.randint(0, 0xffffffff)
        if k < .75: return "'%s'" % s.pick('abz09 ')
        if k < .8: return '0%o' % s.r.randint(0, 80)
        return s.pick(['K1', 'K2', 'K3', 'KNEG', 'TRUE', 'FALSE', 'BIG'])
    def string(s):
        return '"%s"' % s.pick(['hello', 'a\\nb', 'tab\\there', 'q\\\\r', 'x', '', 'abc def', 'oct\\101\\060'])
    def lvalue(s):
        if s.arrs and s.r.random() < .35:
            n, ln = s.pick(s.arrs); return '%s[%s]' % (n, s.idx(ln))
        if s.vars: return s.pick(s.vars)
        return None
    def idx(s, ln):
        if s.r.random() < s.errp: return str(ln + s.r.randint(0, 2))
        return '(%s & %d)' % (s.expr(1), (1 << (ln.bit_length() - 1)) - 1 if ln > 1 else 1) if ln >= 2 else '0'
    def call(s, d):
        k = s.r.random()
        if s.fns and k < .35:
            n, np_ = s.pick(s.fns)
            na = np_ if s.r.random() > s.errp else np_ + s.r.randint(-1, 1)
            return '%s(%s)' % (n, ', '.join(s.expr(d + 1) for _ in range(max(na, 0))))
        n, a, fl = s.pick(NATIVES)
        if a < 0: a = s.r.randint(1, 4)
        elif s.r.random() < s.errp: a += 1
        args = [(s.string() if s.r.random() < .15 else s.expr(d + 1)) for _ in range(a)]
        return '%s(%s)' % (n, ', '.join(args))
    def expr(s, d=0):
        k = s.r.random()
        if d > 3: return s.lit() if (not s.vars or k < .5) else s.pick(s.vars)
        if k < .15: return s.lit()
        if k < .3 and s.vars: return s.pick(s.vars)
        if k < .38 and s.arrs: n, ln = s.pick(s.arrs); return '%s[%s]' % (n, s.idx(ln))
        if k < .5: return '(%s %s %s)' % (s.expr(d + 1), s.pick(BINOPS), s.divisor(d) if False else s.expr(d + 1))
        if k < .55: return '%s%s' % (s.pick(['!', '~', '-']), s.paren(d))
        if k < .6: return '(%s ? %s : %s)' % (s.expr(d + 1), s.expr(d + 1), s.expr(d + 1))
        if k < .72:
            lv = s.lvalue()
            if lv: return '(%s %s %s)' % (lv, s.pick(ASSIGN[:2] * 3 + ASSIGN), s.expr(d + 1))
        if k < .78:
            lv = s.lvalue()
            if lv: return '%s%s' % (s.pick(['++', '--']), lv)
        if k < .82:
            lv = s.lvalue()
            if lv: return '%s%s' % (lv, s.pick(['++', '--']))
        if k < .9: return s.call(d)
        if k < .93 and s.vars: return '&' + s.pick(s.vars)
        if k < .96: return 'sleep()'
        return s.lit()
    def paren(s, d): return '(%s)' % s.expr(d + 1)
    def decl(s, top=False):
        st = s.pick(['', '', 'static ', 'public ']) if True else ''
        t = s.pick(TYPES)
        s.n += 1; name = 'v%d' % s.n
        k = s.r.random()
        if k < .55:
            init = (' = ' + s.expr(2)) if s.r.random() < .6 else ''
            s.vars.append(name); return '%s%s %s%s;' % (st, t, name, init)
        if k < .8:
            ln = s.pick([2, 3, 4, 8, 16]); s.arrs.append((name, ln))
            if s.r.random() < .5:
                return '%s%s %s[%d] = { %s };' % (st, t, name, ln, ', '.join(s.expr(3) for _ in range(s.r.randint(1, ln))))
            return '%s%s %s[%d];' % (st, t, name, ln)
        if k < .9:
            s.arrs.append((name, 16)); return '%schar %s[16] = %s;' % (st, name, s.string())
        if k < .95:
            s.n += 1; n2 = 'v%d' % s.n; s.vars += [name, n2]; return '%s%s %s = %s, %s = %s;' % (st, t, name, s.expr(3), n2, s.expr(3))
        s.vars.append(name); return '%s%s %s = %s;' % (st, s.pick(PTRS), name, s.pick([s.string(), '&' + (s.vars[0] if s.vars else 'K1')]))
    def stmt(s, d=0):
        saved = (list(s.vars), list(s.arrs))
        t = s.stmt1(d)
        if not re.match(r'(static |public )?(char|uchar|short|ushort|long|ulong|int|uint|pchar) ', t) or t.startswith('{'):
            s.vars, s.arrs = saved
        return t
    def stmt1(s, d=0):
        k = s.r.random()
        if d > 3: k = s.r.random() * .4
        if k < .1: return s.decl()
        if k < .4: return s.expr(1) + ';'
        if k < .5: return 'if (%s) %s' % (s.expr(1), s.block(d + 1)) + ((' else ' + s.block(d + 1)) if s.r.random() < .5 else '')
        if k < .6:
            s.n += 1; v = 'w%d' % s.n; s.vars.append(v)
            return '{ int %s = 0; while (%s < %d) { %s %s++; } }' % (v, v, s.r.randint(0, 4), s.stmts(d + 1, 2), v)
        if k < .68:
            s.n += 1; v = 'w%d' % s.n; s.vars.append(v)
            return '{ int %s; for (%s = 0; %s < %d; %s++) %s }' % (v, v, v, s.r.randint(0, 4), v, s.block(d + 1))
        if k < .74:
            s.n += 1; v = 'w%d' % s.n; s.vars.append(v)
            return '{ int %s = 0; do { %s %s++; } while (%s < %d); }' % (v, s.stmts(d + 1, 2), v, v, s.r.randint(1, 3))
        if k < .8: return s.block(d + 1)
        if k < .85: return 'return %s;' % s.expr(1) if s.r.random() < .7 else 'return;'
        if k < .88: return 'sleep();'
        return s.expr(1) + ';'
    def stmts(s, d, n):
        return ' '.join(s.stmt(d) for _ in range(s.r.randint(1, n)))
    def block(s, d): return '{ %s }' % s.stmts(d, 3)
    def func(s):
        s.n += 1; name = 'f%d' % s.n; np_ = s.r.randint(0, 3)
        saved = (list(s.vars), list(s.arrs))
        ps = []
        for i in range(np_):
            s.n += 1; p = 'p%d' % s.n; ps.append('%s %s' % (s.pick(TYPES + ['pchar']), p)); s.vars.append(p)
        body = s.stmts(1, 4) + ' return %s;' % s.expr(2)
        s.vars, s.arrs = saved
        s.fns.append((name, np_))
        return '%s %s(%s) { %s }' % (s.pick(TYPES), name, ', '.join(ps), body)
    def program(s):
        out = []
        for _ in range(s.r.randint(1, 5)): out.append(s.decl(True))
        for _ in range(s.r.randint(0, 3)): out.append(s.func())
        out.append('{')
        for _ in range(s.r.randint(2, 8)): out.append(s.stmt(0))
        out.append('}')
        return '\n'.join(out) + '\n'

def wrap(text, width=60):
    """line-wrap generated code outside string literals: the original's error report writes a caret at
    buf[col] without a bound (char buf[0x68]), so very long source lines overflow its stack frame"""
    out = []; col = 0; instr = False
    for ch in text:
        if ch == '"' : instr = not instr
        if ch == '\n': col = 0
        elif ch == ' ' and not instr and col > width: ch = '\n'; col = 0
        else: col += 1
        out.append(ch)
    return ''.join(out)

TOKENS = [';', '{', '}', '(', ')', ',', '[', ']', '=', '+', '-', '*', '/', '"', "'", '!', '&', '|', '?', ':', '++', '--', '#proc',
          'return', 'break', 'continue', 'goto', 'else', 'while', 'do', 'for', 'if', 'static', 'public', 'unsigned', 'signed',
          'int', 'long', 'pchar', 'string', '#define', 'x', 'v1', '0', '99999', '\\', '\n', '/*', '//', '<<=', '==', '&&', '=;', 'sleep()']

def mutate(text, r, n):
    t = text
    for _ in range(n):
        if not t: break
        k = r.random(); i = r.randrange(len(t))
        if k < .25: t = t[:i] + t[i + 1:]
        elif k < .5: t = t[:i] + ' ' + r.choice(TOKENS) + ' ' + t[i:]
        elif k < .65:
            j = min(len(t), i + r.randint(1, 12)); t = t[:i] + t[j:]
        elif k < .75: t = t[:i]                        # truncated
        elif k < .85: j = r.randrange(len(t)); t = t[:i] + t[j:j + 6] + t[i:]
        else:
            tok = r.choice(TOKENS)
            # replace the identifier/token at i
            m = re.compile(r'\w+|\S').match(t, i)
            if m: t = t[:m.start()] + tok + t[m.end():]
    return t

def random_cases(outdir, count, seed, mut_per=2):
    fixed_natives = ''.join('@native %s %d %d\n' % n for n in NATIVES) + ''.join('@const %s %d\n' % c for c in CONSTS)
    for i in range(count):
        g = Gen(seed * 100000 + i, errors=(0.02 if i % 4 == 3 else 0.0))
        txt = wrap(g.program())
        def emit(name, body, flags=0, two=False):
            sc = '@script %s %d\n%s\n@end\n' % (name, flags, body.rstrip('\n'))
            if two: sc = '@script p %d\npublic long pub1 = 7;\npublic long pubarr[4];\nlong pf(long a) { return a + pub1; }\n@end\n' % 0 + sc
            open(os.path.join(outdir, name + '.case'), 'w').write(fixed_natives + sc)
        emit('rnd_%d_%04d' % (seed, i), txt, 0, two=(i % 5 == 0))
        r = random.Random(seed * 7919 + i)
        for m in range(mut_per):
            emit('rndmut_%d_%04d_%d' % (seed, i, m), mutate(txt, r, r.randint(1, 3)), (2 if m else 0))

def mutate_real(outdir, srcdir, count, seed):
    r = random.Random(seed)
    files = sorted(glob.glob(os.path.join(srcdir, 'real_*.case')))
    for i in range(count):
        f = r.choice(files); t = open(f, encoding='latin-1').read()
        parts = re.split(r'(@script [^\n]*\n)', t)
        # pick a script body
        idx = [k for k in range(2, len(parts), 2)]
        k = r.choice(idx)
        body, tail = parts[k].split('\n@end', 1) if '\n@end' in parts[k] else (parts[k], '')
        parts[k] = wrap(mutate(body, r, r.randint(1, 4)), 70) + '\n@end' + tail
        open(os.path.join(outdir, 'realmut_%d_%04d.case' % (seed, i)), 'w').write(''.join(parts))

if __name__ == '__main__' and '--random' in sys.argv:
    a = sys.argv; i = a.index('--random'); random_cases(sys.argv[1], int(a[i + 1]), int(a[i + 2]))
if __name__ == '__main__' and '--mutreal' in sys.argv:
    a = sys.argv; i = a.index('--mutreal'); mutate_real(sys.argv[1], a[i + 1], int(a[i + 2]), int(a[i + 3]))
