// Differential test of the text link functions (fett_link.c): FettLink_LoadIndex 4f1564, FettLink_Add 4f1aae,
// FettLink_HitTest 4f1fc1. The original code (called by its address) and our C hooked over it run from the same
// snapshot with an in-memory FILE service, a MEMORY service that fails allocations, a console service and tracing
// stubs for the error / cursor functions. Index files and texts are generated (keys and local link markup); the
// hit rectangles are set by the test. Return values, trace of every call and argument (strings included) and all
// memory (hash table, lists, records) are compared.
// Run: tests/fett/run.sh t_link [cases]      (SEED=n shifts the seeds)
#include "h.h"
#include <stdarg.h>
#include "Fett/source/fett.h"
#include "Fett/source/fett_link.c"

// functions of other files that fett_link.c uses: the originals
char *__cdecl str_SkipTokens(const char *text, s32 n) { return ((char *(__cdecl *)(const char *, s32))0x505307)(text, n); }

static uint64_t acc; static uint64_t trb[2][400000]; static int trn[2], trsel = -1;
static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; if (trsel >= 0 && trn[trsel] < 400000) trb[trsel][trn[trsel]++] = v; }
static long cnt[64]; static int counting;
#define ID(n) (counting && cnt[(n) & 63]++, mix(n))
static u32 hstr(const char *s) { u32 h = 5381; while (*s) h = h * 33 + (u8)*s++; return h; }
static void mixp(const void *p) { u32 v = (u32)p; mix((v >= 0x400000 && v < 0x7f0000) || (v >= ARENA && v < ARENA + ARENA_SZ) ? v : 1); }

// ---- in-memory file system
typedef struct { char name[96]; unsigned char *data; int len; } Fs;
typedef struct { Fs *f; int pos; } Fh;
static Fs fs[8]; static int nfs; static Fh fh[16]; static int nfh;
static void fs_reset(void) { for (int i = 0; i < nfs; i++) free(fs[i].data); nfs = 0; nfh = 0; }
static void *__cdecl f_open(const char *n, const char *m) { ID(1); mix(hstr(n)); mix(hstr(m));
    for (int i = 0; i < nfs; i++) if (!strcmp(fs[i].name, n)) { fh[nfh].f = &fs[i]; fh[nfh].pos = 0; return (void *)(0x7100 + 4 * nfh++); }
    return 0; }
static Fh *H(void *h) { return &fh[((u32)h - 0x7100) / 4]; }
static void __cdecl f_close(void *h) { ID(2); mix((u32)h); }
static char *__cdecl f_gets(void *h, char *buf, s32 n) { ID(6); mix((u32)h); mix(n); Fh *x = H(h); int i = 0;
    while (i < n - 1 && x->pos < x->f->len) { char c = x->f->data[x->pos++]; buf[i++] = c; if (c == '\n') break; } buf[i] = 0; mix(hstr(buf)); return i ? buf : 0; }
// memory service
static int memfail;
static void *__cdecl m_alloc(u32 n, const char *f, s32 l) { ID(10); mix(n); mix(hstr(f)); mix(l); if (memfail && rnd() % memfail == 0) { mix(99); return 0; } u32 *p = h_malloc(n + 16, 0); memset(p, 0xcd, n + 16); return p + 4; }
static void __cdecl m_free(void *p, const char *f, s32 l) { ID(11); mixp(p); mix(hstr(f)); mix(l); }
static void __cdecl s_err(const char *fmt, ...) { ID(20); mix(hstr(fmt)); va_list ap; va_start(ap, fmt); if (strstr(fmt, "%s")) mix(hstr(va_arg(ap, const char *))); va_end(ap); }
static s32 __cdecl s_cursor(s32 c) { ID(21); mix(c); return c + 3; }
// console service (0x708618): slot 0 (2 args), 3 printf, 5 (3 args), 6 and 7 return a value
static s32 __cdecl d_s6(s32 a) { ID(30); mix(a); return rnd() % 100; }
static s32 __cdecl d_s7(s32 a) { ID(31); mix(a); return rnd() % 100; }
static void __cdecl d_s5(s32 a, s32 b, s32 c) { ID(32); mix(a); mix(b); mix(c); }
static void __cdecl d_s0(s32 a, s32 b) { ID(33); mix(a); mix(b); }
static void __cdecl d_print(const char *fmt, ...) { ID(34); mix(hstr(fmt)); if (strstr(fmt, "%ld")) { va_list ap; va_start(ap, fmt); for (int i = 0; i < 9; i++) mix(va_arg(ap, u32)); va_end(ap); } }
static void **table(u32 addr, int n) { void **t = h_malloc(n * 4, 0); memset(t, 0, n * 4); *(void ***)addr = t; return t; }
static void svc_setup(void) {
    void **t = table(0x708644, 16); t[0] = f_open; t[1] = f_close; t[8] = f_gets;
    t = table(0x708658, 4); t[0] = m_alloc; t[1] = m_free;
    t = table(0x708618, 16); t[0] = d_s0; t[3] = d_print; t[5] = d_s5; t[6] = d_s6; t[7] = d_s7;
}
static void stubs(void) { patch(0x550950, s_err); patch(0x507178, s_cursor); }

// ---- generated data
static const char *keys[] = {"luke", "Luke Skywalker", "ROGUE", "x-wing", "a", "Hoth", "hoth", "ab", "Z", "AB", "Ab", "z", "", "Star Wars", "[x", "9lives", "~tilde", "lA"};
static const char *words[] = {"the", "luke", "Luke", "ROGUE", "rogue", "x-wing", "a", "I", "Hoth", "hotham", "ab", "AB", "aB", "Z", "zz", "Star Wars", "starwars", "lA", "la", "Skywalker", "9lives", "tilde", "[x", "~tilde", ",", ".", "1", "A", "z", "Z", "`", "{", "@@", "[", "Ab"};
static void gen_index(void) {
    static unsigned char b[8000]; int k = 0, lines = rnd() % 12;
    for (int i = 0; i < lines && k < 7000; i++) {
        int style = rnd() % 10;
        if (style == 0) k += sprintf((char *)b + k, "\n");
        else if (style == 1) k += sprintf((char *)b + k, "   \t\n");
        else if (style == 2) k += sprintf((char *)b + k, "t%d 2", i);               // no key text at all (and no newline when last)
        else if (style == 3) k += sprintf((char *)b + k, "  t%d 1 %s\n", i, keys[rnd() % 18]);
        else { const char *key = keys[rnd() % 18]; if (rnd() % 7 == 0) k += sprintf((char *)b + k, "t%d 5 %s and %s\n", i, key, keys[rnd() % 18]); else k += sprintf((char *)b + k, "t%d 3 %s\n", i, key); }
        if (style == 2 && i != lines - 1) b[k++] = '\n';
    }
    if (rnd() % 20 == 0) { for (int i = 0; i < 300 && k < 7900; i++) b[k++] = 'q'; b[k++] = '\n'; }   // longer than the line buffer
    if (k > 0 && rnd() % 2 == 0 && b[k - 1] == '\n') k--;   // the last line without a line end
    Fs *f = &fs[nfs++]; strcpy(f->name, "A:\\links.idx"); f->data = malloc(k + 16); memcpy(f->data, b, k); f->len = k;
}
static char *gen_text(void) {
    char t[900]; int k = 0, n = 1 + rnd() % 14;
    for (int i = 0; i < n && k < 700; i++) {
        int s = rnd() % 8;
        if (s == 0) k += sprintf(t + k, "<tag%d@%s %s>", i, words[rnd() % 34], words[rnd() % 34]);
        else if (s == 1) k += sprintf(t + k, "\n");
        else if (s == 2) { static const char *suf[] = {"\n", "\n", "z", "Z", "a", "A", "", " ", "_"}; k += sprintf(t + k, " %s%s", keys[rnd() % 18], suf[rnd() % 9]); }
        else k += sprintf(t + k, "%s%s", words[rnd() % 34], rnd() % 3 ? " " : "");
    }
    char *p = h_malloc(k + 8, 0); memset(p, 0, k + 8); memcpy(p, t, k); return p;
}
static void set_rects(void) {   // the draw code gives each local record its rectangles; the test makes them up
    for (u32 *n = *(u32 **)0x6599d8; n != (u32 *)0x6599d0; n = (u32 *)n[0]) {
        s32 c = rnd() % 3; if (rnd() % 8 == 0) c = 0; n[0x2c / 4] = c;   // the record has room for two rectangles (+8..+0x27)
        for (int i = 0; i < 2; i++) { n[2 + i * 4] = rnd() % 40 - 5; n[3 + i * 4] = rnd() % 40 - 5; n[4 + i * 4] = rnd() % 30 - 3; n[5 + i * 4] = rnd() % 30 - 3; }
        n[0x30 / 4] = rnd() % 4 ? rnd() : 0; }
}
static long nhit, nmiss, nidx, nrec, nloc;
// ---- FettLink_DrawGlyph (AnimRes hook): the original glyph services are stubs, the link records are made up
static s32 __cdecl a_height(s32 f) { ID(40); mix(f); return f & 1 ? 0x120 : 0x40; }
static s32 __cdecl a_w(s32 f, s32 c) { ID(41); mix(f); mix(c); return 4 + (c & 7); }
static s32 __cdecl a_below(s32 f, s32 c) { ID(42); mix(f); mix(c); return 9 + (f & 3); }
static s32 __cdecl a_draw(s32 f, InsaneBitmap *b, InsaneRect *c, s32 x, s32 y, s32 col, s32 a20, s32 ch, s32 a28, u32 p) { ID(43); mix(f); mixp(b); mixp(c); mix(x); mix(y); mix(col); mix(a20); mix(ch); mix(a28); mix(p); return 0; }
static void __cdecl s_hline(InsaneBitmap *b, InsaneRect *c, s32 x, s32 y, s32 l, s32 col) { ID(44); mixp(b); mixp(c); mix(x); mix(y); mix(l); mix(col); }
static void run_glyphs(void) {
    void **t = table(0x708664, 16); t[2] = a_draw; t[5] = a_w; t[6] = a_below; t[7] = a_height; patch(0x531bee, s_hline);
    for (u32 a = 0x6599d0; a; a = 0) ((void(__cdecl *)(u32))0x550a90)(a);
    char *text = h_malloc(64, 0); memset(text, 'x', 64);
    int nrec = rnd() % 4; for (int i = 0; i < nrec; i++) { u32 *r = h_malloc(0x48, 0); memset(r, 0, 0x48); ((void(__cdecl *)(void *, void *, s32))0x550abd)(r, (void *)0x6599d0, 0);
        u32 st = (u32)text + rnd() % 30; r[0x34 / 4] = st; r[0x38 / 4] = st + 1 + rnd() % 20; r[0x3c / 4] = rnd(); r[0x40 / 4] = rnd(); r[0x30 / 4] = rnd() % 2; r[0x2c / 4] = rnd() % 3; }
    InsaneBitmap *bm = h_malloc(64, 0); memset(bm, 0, 64); ((u32 *)bm)[2] = rnd() % 200; InsaneRect *clip = rnd() % 2 ? 0 : h_malloc(16, 0); if (clip) { clip->x = 0; clip->y = rnd() % 30 - 10; clip->w = 100; clip->h = rnd() % 200; }
    *(u32 *)0x669a24 = (u32)text + rnd() % 40; *(s32 *)0x669a28 = rnd() % 3 ? 0 : 0x100; *(s32 *)0x60e8f4 = rnd() % 60; *(s32 *)0x60e8f8 = rnd() % 3 ? 20 : -1;
    int y = 20, x = rnd() % 40;
    for (int i = 0; i < 40; i++) {
        s32 font = rnd() % 5 == 0 ? 0 : 1 + rnd() % 4; s32 ch = rnd() % 12 == 0 ? (rnd() % 2 ? 0x7b : 0x7d) : rnd() % 8 == 0 ? 0x20 : rnd() % 10 == 0 ? rnd() % 0x20 : 0x30 + rnd() % 60;
        u32 pos = (u32)text + (rnd() % 8 == 0 ? rnd() % 64 : (i % 50));
        x += rnd() % 4 == 0 ? (s32)(rnd() % 80) : 6; if (rnd() % 7 == 0) { y += rnd() % 2 ? 12 : 0; x = rnd() % 30; }
        s32 r = ((s32(__cdecl *)(s32, InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32, s32, u32))0x4f2265)(font, bm, clip, x, y + (rnd() % 20 == 0 ? -40 : 0), rnd(), rnd() % 9, ch, rnd() % 5, pos);
        mix(r); mix(*(u32 *)0x669a24); mix(*(u32 *)0x669a28); mix(*(u32 *)0x60e8f4); mix(*(u32 *)0x60e8f8);
    }
}
static void run_ops(int nops) {
    for (int i = 0; i < nops; i++) {
        int op = rnd() % 9; memfail = rnd() % 4 == 0 ? 2 + rnd() % 5 : 0; s32 r;
        mix(*(u32 *)0x669a18); mix(*(u32 *)0x669a1c); mix(*(u32 *)0x669a20);
        switch (op) {
        case 0: case 1: r = ((s32(__cdecl *)(const char *, const char *))0x4f1564)("A:\\", rnd() % 6 ? "links.idx" : "none.idx"); mix(r); break;
        case 2: case 3: case 4: { char *t = gen_text(); r = ((s32(__cdecl *)(const char *, s32, s32, s32, void *))0x4f1aae)(t, rnd() % 100, rnd() % 100, rnd() % 1000, (void *)(rnd() % 5)); if(counting){ for (u32 *q = *(u32 **)0x6599f0; q != (u32 *)0x6599e8; q = (u32 *)q[0]) nidx++; for (u32 *q = *(u32 **)0x6599d8; q != (u32 *)0x6599d0; q = (u32 *)q[0]) nrec++; } mix(r); mix(hstr(t)); for (int q = 0; q < 24; q++) mix((u8)t[q]); } break;
        default: { set_rects(); *(u32 *)0x669a10 = rnd() % 3 ? 0 : (rnd() % 2 ? 0xc0000000 : 0x40000000 | (rnd() & 0xffff));
            for (int q = 0; q < 6; q++) { s32 ox = -1; s32 *po = rnd() % 3 ? (s32 *)&ox : 0; char *rr = ((char *(__cdecl *)(s32, s32, s32 *))0x4f1fc1)(rnd() % 50 - 4, rnd() % 50 - 4, po); mixp(rr); if(counting){ if(rr) nhit++; else nmiss++; } mix(ox); mix(*(u32 *)0x669a18); mix(*(u32 *)0x669a1c); mix(*(u32 *)0x669a20); } } break;
        }
    }
}
static uint64_t run(uint32_t seed) {
    rs = seed; acc = 1; svc_setup(); fs_reset(); gen_index();
    for (u32 a = 0x6599e8; ; a = a == 0x6599e8 ? 0x669a00 : a == 0x669a00 ? 0x6599d0 : 0) { if (!a) break; ((void(__cdecl *)(u32))0x550a90)(a); }
    memset((void *)0x659a00, 0, 0x10000); *(u32 *)0x669a10 = *(u32 *)0x669a18 = *(u32 *)0x669a1c = *(u32 *)0x669a20 = 0;
    if (rnd() % 3 == 0) run_glyphs(); else run_ops(9);
    for (int q = 0; q < 0x10000; q += 4) mix(*(u32 *)(0x659a00 + q) + q);
    return acc;
}
static void trace_report(void) { int m = trn[0] < trn[1] ? trn[0] : trn[1], i = 0; while (i < m && trb[0][i] == trb[1][i]) i++; printf("  trace: orig %d new %d first diff at %d\n", trn[0], trn[1], i);
    for (int k = i > 12 ? i - 12 : 0; k < i + 6 && k < m; k++) printf("   [%d] %llx %llx %s\n", k, (unsigned long long)trb[0][k], (unsigned long long)trb[1][k], trb[0][k] != trb[1][k] ? "<<" : ""); }
int main(int c, char **v) {
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); int n = c > 1 ? atoi(v[1]) : 200; int base = getenv("SEED") ? atoi(getenv("SEED")) : 0; stubs();
    Snap s0 = snap(); int bad = 0;
    for (int sd = 0; sd < n; sd++) {
        uint32_t seed = (sd + base * 100000) * 7919 + 11; setcw(0x27f);
        restore(s0); hooks_off(); stubs(); uint64_t r0 = run(seed), a0 = acc; Snap o = snap();
        restore(s0); hooks_on(); stubs(); counting = 1; uint64_t r1 = run(seed), a1 = acc; counting = 0; hooks_off(); stubs();
        int d = cmp(o, 0, 3);
        if (r0 != r1 || a0 != a1 || d) { bad++; printf("BAD seed %u: trace %llx/%llx memdiffs %d\n", seed, a0, a1, d);
            if (getenv("TRACE") && bad == 1) { trn[0] = trn[1] = 0; trsel = 0; restore(s0); hooks_off(); stubs(); run(seed); trsel = 1; restore(s0); hooks_on(); stubs(); run(seed); trsel = -1; hooks_off(); stubs(); trace_report(); } }
        free(o.g); free(o.a);
    }
    printf("hooks %d; calls: open %ld close %ld gets %ld alloc %ld free %ld err %ld cursor %ld console %ld/%ld/%ld/%ld/%ld glyph hook slots %ld/%ld/%ld/%ld hline %ld\n", nhk, cnt[1], cnt[2], cnt[6], cnt[10], cnt[11], cnt[20], cnt[21], cnt[30], cnt[31], cnt[32], cnt[33], cnt[34], cnt[40], cnt[41], cnt[42], cnt[43], cnt[44]);
    printf("hit %ld miss %ld, index entries seen %ld, local records seen %ld\n", nhit, nmiss, nidx, nrec);
    printf("%d cases, %d bad\n", n, bad); return bad != 0;
}
