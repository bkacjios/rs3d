// Differential test of the database natives (fett_dbs.c: dbs_DatabaseOpen / Close / RecordSeek / IndexCreate and the
// ones that use them) and of FettObject_ReadObjList on real view files: original code vs our C hooked over it, from
// the same snapshot, with an in-memory FILE service (generated text databases, index files, and real game files from
// ../work/extracted when present), the MEMORY service (which can fail or refuse to grow) and tracing stubs.
// Also: prc_SortDatabase 5059bb and prc_FilterDatabase 505c7e (ops 9 and 10: file / string dialog stubs, output files compared).
// Run: tests/fett/run.sh t_dbs [cases]   (SEED=n shifts the seeds)
#include "h.h"
#include <stdarg.h>
#include "Fett/source/fett.h"
#include "Fett/source/fett_dbs.c"

// functions of other files that fett_dbs.c uses: the originals
s32 __cdecl dbs_RecordSize(void *rec) { return ((s32(__cdecl *)(void *))0x504BCC)(rec); }

static uint64_t acc; static uint64_t trb[2][400000]; static int trn[2], trsel = -1;
static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; if (trsel >= 0 && trn[trsel] < 400000) trb[trsel][trn[trsel]++] = v; }
static long cnt[64]; static int counting;
#define ID(n) (counting && cnt[(n) & 63]++, mix(n))
static const char *names[] = {"f0.txt", "f1.txt", "f2.dat", "ab", "nofile.txt"};
static u32 hstr(const char *s) { u32 h = 5381; while (*s) h = h * 33 + (u8)*s++; return h; }
static void mixp(const void *p) { u32 v = (u32)p; mix((v >= 0x400000 && v < 0x7f0000) || (v >= ARENA && v < ARENA + ARENA_SZ) ? v : 1); }

// ---- in-memory file system
typedef struct { char name[96]; unsigned char *data; int len, cap; } Fs;
typedef struct { Fs *f; int pos; int w; } Fh;
static Fs fs[24]; static int nfs; static Fh fh[64]; static int nfh;
static Fs *fs_find(const char *n) { for (int i = 0; i < nfs; i++) if (!strcmp(fs[i].name, n)) return &fs[i]; return 0; }
static Fs *fs_add(const char *n, const unsigned char *d, int len) { Fs *f = fs_find(n); if (!f) f = &fs[nfs++]; strcpy(f->name, n); free(f->data); f->data = malloc(len + 16); memcpy(f->data, d, len); f->len = len; f->cap = len + 16; return f; }
static void fs_reset(void) { for (int i = 0; i < nfs; i++) { free(fs[i].data); fs[i].data = 0; } nfs = 0; nfh = 0; }
static void *__cdecl f_open(const char *n, const char *m) { ID(1); mix(hstr(n)); mix(hstr(m)); Fs *f;
    if (m[0] == 'w') { f = fs_add(n, (const unsigned char *)"", 0); fh[nfh].f = f; fh[nfh].pos = 0; fh[nfh].w = 1; return (void *)(0x7100 + 4 * nfh++); }
    f = fs_find(n); if (!f) { mix(0); return 0; }
    if (nfh >= 60) return 0; fh[nfh].f = f; fh[nfh].pos = 0; fh[nfh].w = 0; return (void *)(0x7100 + 4 * nfh++); }
static Fh *H(void *h) { return &fh[((u32)h - 0x7100) / 4]; }
static void __cdecl f_close(void *h) { ID(2); mix((u32)h); }
static s32 __cdecl f_tell(void *h) { ID(3); mix((u32)h); return H(h)->pos; }
static s32 __cdecl f_seek(void *h, s32 p, s32 w) { ID(4); mix((u32)h); mix(p); mix(w); Fh *x = H(h); int np = w == 0 ? p : w == 1 ? x->pos + p : x->f->len + p; if (np < 0) np = 0; if (np > x->f->len) np = x->f->len; x->pos = np; return 0; }
static s32 __cdecl f_size(void *h) { ID(5); mix((u32)h); return H(h)->f->len; }
static char *__cdecl f_gets(void *h, char *buf, s32 n) { ID(6); mix((u32)h); mix(n); Fh *x = H(h); int i = 0; while (i < n - 1 && x->pos < x->f->len) { char c = x->f->data[x->pos++]; buf[i++] = c; if (c == '\n') break; } buf[i] = 0; mix(hstr(buf)); return i ? buf : 0; }
static s32 __cdecl f_getc(void *h) { ID(7); Fh *x = H(h); s32 c = x->pos < x->f->len ? x->f->data[x->pos++] : -1; mix(c); return c; }
static s32 __cdecl f_printf(void *h, const char *fmt, ...) { ID(8); char tmp[256]; va_list a; va_start(a, fmt); int n = vsnprintf(tmp, sizeof tmp, fmt, a); va_end(a); mix(hstr(tmp)); Fh *x = H(h); Fs *f = x->f; if (f->len + n + 1 > f->cap) { f->cap = f->len + n + 64; f->data = realloc(f->data, f->cap); } memcpy(f->data + f->len, tmp, n); f->len += n; return n; }
static void fs_append(Fh *x, const void *d, int n) { Fs *f = x->f; if (f->len + n + 1 > f->cap) { f->cap = f->len + n + 64; f->data = realloc(f->data, f->cap); } memcpy(f->data + f->len, d, n); f->len += n; }
static s32 __cdecl f_putc(void *h, s32 c) { ID(13); mix((u32)h); mix(c); unsigned char ch = c; fs_append(H(h), &ch, 1); return c; }
static s32 __cdecl f_write(void *h, const void *b, s32 n) { ID(14); mix((u32)h); mix(n); for (int i = 0; i < n; i++) mix(((const unsigned char *)b)[i]); fs_append(H(h), b, n); return n; }
// memory service: a 16 byte header keeps the size; allocation and growing can fail
static int memfail;
static void *__cdecl m_alloc(u32 n, const char *f, s32 l) { ID(10); mix(n); mix(hstr(f)); mix(l); if (n > 0x400000) { mix(97); return 0; }   /* the real allocator fails for sizes like this (a garbage index file asks for gigabytes) */
    if (memfail && rnd() % memfail == 0) { mix(99); return 0; } u32 *p = h_malloc(n + 16, 0); p[0] = n; memset(p + 4, 0xcd, n); return p + 4; }
static void __cdecl m_free(void *p, const char *f, s32 l) { ID(11); mixp(p); mix(hstr(f)); mix(l); }
static void *__cdecl m_realloc(void *p, u32 n, const char *f, s32 l) { ID(12); mixp(p); mix(n); mix(hstr(f)); mix(l); if (memfail && rnd() % memfail == 0) { mix(98); return 0; } u32 *q = h_malloc(n + 16, 0); q[0] = n; u32 o = p ? ((u32 *)p)[-4] : 0; memcpy(q + 4, p, o < n ? o : n); return q + 4; }
static void __cdecl s_err(const char *fmt, ...) { ID(20); mix(hstr(fmt)); va_list ap; va_start(ap, fmt); if (strstr(fmt, "%s line %d")) { mix(hstr(va_arg(ap, const char *))); mix(va_arg(ap, u32)); } va_end(ap); }
static s32 dlgres;
static int cancelled;   // a dialog returned nonzero: the native's result is then the dialog's result
static s32 __cdecl s_dialog(char *d, char *n, s32 *r, s32 *f) { ID(21); mixp(d); mixp(n); mix((u32)r); mix(f != 0); strcpy(d, "A:\\"); strcpy(n, names[rnd() % 3]); if (f) *f = rnd() % 4; if (dlgres) cancelled = 1; return dlgres ? -1 : 0; }
static s32 __cdecl g_filedlg(void *par, const char *title, char *d, char *n, void *masks, char *d2, char *n2) { ID(26); mix(hstr(title)); mixp(d); mixp(n); mix((u32)masks); mixp(d2); mixp(n2); strcpy(d, "A:\\"); strcpy(n, rnd() % 3 ? "out.csv" : "out2.csv"); s32 r = rnd() % 5 == 0; if (r) cancelled = 1; return r; }
static const char *pats[] = {"abc", "12", "", "x y", "name", "7", "q", "ABC", "a"};
static s32 __cdecl g_stringdlg(void *par, const char *title, s32 max, char *buf, char *buf2) { ID(27); mix(hstr(title)); mix(max); mixp(buf); mixp(buf2); strcpy(buf, pats[rnd() % 9]); s32 r = rnd() % 5 == 0; if (r) cancelled = 1; return r; }
static void *__cdecl g_popen(s32 a, const char *t, const char *c, s32 n) { ID(22); mix(a); mix(hstr(t)); mix(hstr(c)); mix(n); return rnd() % 4 ? (void *)0x7777 : 0; }
static void __cdecl g_pupdate(void *d, s32 i, s32 n, const char *fmt, ...) { ID(23); mix((u32)d); mix(i); mix(n); mix(hstr(fmt)); va_list ap; va_start(ap, fmt); mix(va_arg(ap, u32)); mix(va_arg(ap, u32)); if (strstr(fmt, "written")) mix(va_arg(ap, u32)); va_end(ap); }
static void __cdecl g_pclose(void *d) { ID(24); mix((u32)d); }
static void __cdecl sv_del(const char *p) { ID(25); mix(hstr(p)); }
static const struct { u32 a; void *f; } stubtab[] = { {0x550950, s_err}, {0x5085A3, s_dialog} };
static void stubs(void) { for (unsigned i = 0; i < sizeof stubtab / sizeof *stubtab; i++) patch(stubtab[i].a, stubtab[i].f); }
static void **table(u32 addr, int n) { void **t = h_malloc(n * 4, 0); memset(t, 0, n * 4); *(void ***)addr = t; return t; }
static void svc_setup(void) {
    void **t = table(0x708644, 16); t[0] = f_open; t[1] = f_close; t[4] = f_tell; t[5] = f_seek; t[7] = f_size; t[8] = f_gets; t[3] = f_write; t[10] = f_printf; t[11] = f_getc; t[12] = f_putc;
    t = table(0x708658, 4); t[0] = m_alloc; t[1] = m_free; t[2] = m_realloc;
    t = table(0x708640, 48); t[29] = g_filedlg; t[33] = g_stringdlg; t[39] = g_popen; t[40] = g_pupdate; t[41] = g_pclose;
    t = table(0x708604, 16); t[7] = sv_del;
}
// ---- database content
static unsigned char *gen_text(int *len, int style) {
    static const char *fields[] = {"abc", "12", "", "x y", "\"he said \"\"hi\"\"\"", "\"multi\nline\"", "\"a,b\"", "7", "name", "\"q\"", "10", "9", "[a", "2b", "ABC", "a", "]7", "\"\""};
    static const char *eol[] = {"\n", "\r\n", "\r"};
    char *b = malloc(65536 * 2); int k = 0; int recs = style == 0 ? 0 : rnd() % 3 ? rnd() % 70 : 80 + rnd() % 250; const char *e = eol[rnd() % 3];
    for (int r = 0; r < recs && k < 60000; r++) { int nf = 1 + rnd() % 6; for (int f = 0; f < nf; f++) { k += sprintf(b + k, "%s%s", f ? "," : "", fields[rnd() % (rnd() % 3 ? 18 : 10)]); } if (r != recs - 1 || rnd() % 3) k += sprintf(b + k, "%s", e); }
    *len = k; return (unsigned char *)b; }
static unsigned char *real_text(int *len) {
    static const char *paths[] = {"STARTUP.S", "ROGUETITLE2.SLB", "DARKENER.S", "GENERAL_P.SLB", "ROGUETITLE.SLB"};
    static const char *dirs[] = {"/BUNDLE_000/files/SCOUNDREL/DATA/FETT/", "/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/", "/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/SCRIPTS/", "/BUNDLE_002/files/SCOUNDREL/DATA/FETT/ROGUE/CONFIG/", "/DATA_BUNDLE_001/files/SCOUNDREL/DATA/FETT/ROGUE/"};
    int i = rnd() % 5; char p[512]; sprintf(p, "%s/work/extracted%s%s", RE_ROOT, dirs[i], paths[i]);
    FILE *f = fopen(p, "rb"); if (!f) return 0; unsigned char *b = malloc(70000); int n = fread(b, 1, 20000, f); fclose(f); *len = n; return b; }
// positions of the line starts as the scan finds them (a start is a character after a line end, outside quotes)
static int starts(const unsigned char *d, int len, int *out) { int n = 1, quote = 0, prev = 0, cur = 0; out[0] = 0;
    for (int i = 0; i < len; i++) { prev = cur; cur = d[i]; if ((prev == '\n' || prev == '\r') && cur != '\n' && cur != '\r' && !quote) out[n++] = i; if (cur == '"') quote = !quote; } return n; }
static void fs_build(void) {
    fs_reset(); static char big[2][70000];
    for (int i = 0; i < 3; i++) { int len; unsigned char *d = (rnd() % 3 == 0 && (d = real_text(&len))) ? d : gen_text(&len, rnd() % 8);
        char n[96]; sprintf(n, "A:\\%s", names[i]); fs_add(n, d, len);
        int mode = rnd() % 5;   // index file: 0 none, 1 valid, 2 wrong size, 3 short table, 4 garbage
        if (mode) { int *st = malloc(70000 * 4); int cnt_ = starts(d, len, st); char c[96]; sprintf(c, "A:\\%s", names[i]); int l = strlen(c); if (l > 4) { c[l - 4] = 0; strcat(c, ".csi"); char t[200000]; int k = 0;
            if (mode == 4) { k = sprintf(t, "100 %d -3 zz\nzz\n", len + 1 + rnd() % 5); }   /* a wrong size and non numbers after the first fields; fewer than 4 numbers would leave stack garbage in the original (not testable) */ else { int use = mode == 3 ? cnt_ / 2 : cnt_; k = sprintf(t, "100 %d %d %d\n", mode == 2 ? len + 1 : len, use, 5);
              for (int q = 0; q < use; q++) k += sprintf(t + k, "%d\n", st[q]); }
            fs_add(c, (unsigned char *)t, k); } free(st); }
        free(d); }
    (void)big;
}
static void *dbh[8]; static long nsort, nfilter, ncancel;
static void run_ops(uint32_t seed, int nops) {
    for (int i = 0; i < nops; i++) {
        mix(*(u32 *)0x6A6AD8); mix(*(u32 *)0x6A6AC8); mix(*(u32 *)0x6A6ACC); mix(*(u32 *)0x6A6AD0);
        int op = rnd() % 11; void *r;
        *(s32 *)0x6A6AD4 = rnd() % 4 != 0; *(s32 *)0x6A6AD8 = rnd() % 3 == 0 ? 1 + rnd() % 2 : 0;
        switch (op) {
        case 0: case 1: case 2: { int k = rnd() % 8; const char *nm = names[rnd() % 5];
            r = ((void *(__cdecl *)(const char *, const char *))0x504158)("A:\\", nm); mix((u32)r); if (r) { dbh[k] = r; } } break;
        case 3: { int k = rnd() % 8; if (dbh[k]) { ((void(__cdecl *)(void *))0x504529)(dbh[k]); dbh[k] = 0; } } break;
        case 4: case 5: case 6: { int k = rnd() % 8; if (dbh[k]) { u8 *db = dbh[k]; s32 cur = *(s32 *)(db + 0x110), known = *(s32 *)(db + 0x11c); int mode = rnd() % 3, idx;
            int ok = known > 0 && cur >= 0 && cur < known + 3;
            if (!ok) break;
            if (mode == 0) idx = rnd() % 3 ? rnd() % (cur + 12) : rnd() % (cur + 140); else if (mode == 1) idx = (s32)(rnd() % 14) - (cur < 5 ? cur : 5); else idx = -(s32)(rnd() % 3);
            if (mode == 1 && rnd() % 5 == 0) idx = rnd() % 200;
            r = (void *)((s32(__cdecl *)(void *, s32, s32))0x504700)(db, idx, mode); mix((u32)r); } } break;
        case 7: { int k = rnd() % 8; if (dbh[k]) { r = (void *)((s32(__cdecl *)(s32))0x504B3F)((s32)dbh[k]); mix((u32)r); r = (void *)((s32(__cdecl *)(s32))0x504CE6)((s32)dbh[k]); mix((u32)r); } } break;
        case 9: case 10: { const char *dir = rnd() % 5 ? "A:\\" : 0, *nm = rnd() % 6 ? names[rnd() % 5] : 0, *od = rnd() % 5 ? "A:\\" : 0, *on = rnd() % 5 ? (rnd() % 2 ? "o1.csv" : "o2.csv") : 0; s32 field = rnd() % 4;
            cancelled = 0; nsort++;
            if (op == 9) r = (void *)((s32(__cdecl *)(const char *, const char *, const char *, const char *, s32))0x5059BB)(dir, nm, od, on, field);
            else { const char *pat = rnd() % 4 ? pats[rnd() % 9] : 0; r = (void *)((s32(__cdecl *)(const char *, const char *, const char *, const char *, s32, const char *, s32))0x505C7E)(dir, nm, od, on, field, pat, rnd() % 4 ? rnd() % 5 : rnd() % 3 ? 5 + rnd() % 12 : (s32)(0xfffffff0u + rnd() % 16)); nfilter++; }
            if (cancelled) { mix((u32)r); ncancel++; } } break;
        case 8: ((void(__cdecl *)(const char *, const char *))0x504FA7)(rnd() % 4 ? "A:\\" : 0, rnd() % 5 ? names[rnd() % 3] : 0); break;
        }
    }
}
// the original reads uninitialised stack when a garbage index file makes sscanf stop early: the stack below this frame is
// cleared, so both runs see the same (zero) values instead of whatever the previous case left there
static void __attribute__((noinline)) scrub_stack(void) { volatile char b[0x30000]; memset((void *)b, 0, sizeof b); __asm__ volatile("" ::"r"(b) : "memory"); }
static uint64_t run(uint32_t seed) {
    scrub_stack(); rs = seed; acc = 1; svc_setup(); fs_build(); memset(dbh, 0, sizeof dbh); memfail = rnd() % 3 == 0 ? 2 + rnd() % 6 : 0; dlgres = rnd() % 4 == 0;
    *(u32 *)0x6A6AC8 = *(u32 *)0x6A6ACC = *(u32 *)0x6A6AD0 = 0; *(s32 *)0x6A6AD4 = 1; *(s32 *)0x6A6AD8 = 0;
    strcpy((char *)0x6A6AE0, "A:\\"); strcpy((char *)0x6A6BA8, "f1.txt");
    run_ops(seed, 14);
    for (int k = 0; k < 8; k++) if (dbh[k]) { *(s32 *)0x6A6AD8 = 0; ((void(__cdecl *)(void *))0x504529)(dbh[k]); }
    for (int i = 0; i < nfs; i++) { mix(hstr(fs[i].name)); mix(fs[i].len); for (int q = 0; q < fs[i].len; q++) mix(fs[i].data[q]); }
    return 0;
}
int main(int c, char **v) {
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); int n = c > 1 ? atoi(v[1]) : 200; stubs();
    Snap s0 = snap(); int bad = 0;
    for (int sd = 0; sd < n; sd++) {
        if (getenv("ONLY") && sd != atoi(getenv("ONLY"))) continue;
        uint32_t seed = (sd + (getenv("SEED") ? atoi(getenv("SEED")) : 0) * 100000) * 7919 + 11; setcw(0x27f);
        int tr = getenv("TRACE") != 0; trn[0] = trn[1] = 0; trsel = tr ? 0 : -1;
        restore(s0); hooks_off(); stubs(); uint64_t r0 = run(seed), a0 = acc; Snap o = snap();
        trsel = tr ? 1 : -1;
        restore(s0); hooks_on(); stubs(); counting = 1; uint64_t r1 = run(seed), a1 = acc; counting = 0; hooks_off(); stubs(); trsel = -1;
        int d = cmp(o, 0, 3);
        if (r0 != r1 || a0 != a1 || d) { bad++; printf("BAD seed %u: trace %llx/%llx memdiffs %d\n", seed, a0, a1, d);
            { restore(s0); hooks_off(); stubs(); run(seed); unsigned long long b0 = acc; restore(s0); hooks_on(); stubs(); run(seed); unsigned long long b1 = acc; hooks_off(); stubs(); printf("  rerun: orig %llx new %llx\n", b0, b1); }
            if (tr) { int m = trn[0] < trn[1] ? trn[0] : trn[1], i = 0; while (i < m && trb[0][i] == trb[1][i]) i++; printf("  trace: orig %d new %d first diff at %d\n", trn[0], trn[1], i);
                for (int k = i > 12 ? i - 12 : 0; k < i + 6 && k < m; k++) printf("   [%d] %llx %llx %s\n", k, (unsigned long long)trb[0][k], (unsigned long long)trb[1][k], trb[0][k] != trb[1][k] ? "<<" : ""); } }
        free(o.g); free(o.a);
    }
    printf("hooks %d; calls: open %ld close %ld seek %ld getc %ld printf %ld alloc %ld free %ld realloc %ld err %ld dialog %ld progress %ld/%ld\n", nhk, cnt[1], cnt[2], cnt[4], cnt[7], cnt[8], cnt[10], cnt[11], cnt[12], cnt[20], cnt[21], cnt[22], cnt[23]);
    printf("sort/filter calls %ld (filter %ld), cancelled by a dialog %ld; file dialog %ld, string dialog %ld; output putc %ld write %ld\n", nsort, nfilter, ncancel, cnt[26], cnt[27], cnt[13], cnt[14]);
    printf("%d cases, %d bad\n", n, bad); return bad != 0;
}
