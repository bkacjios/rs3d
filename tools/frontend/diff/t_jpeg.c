// Whole-decoder differential test of src/frontend/jpeg.c: every JPEG of the game data (backdrop/*) is
// decoded strip by strip by the original (0x436520 JpegDec_Create, 0x43840b DecodeStrip, 0x436b08 Free)
// and by our C with random modes, flag sets, tile sizes, biases, IDCT constants and x87 precision, and
// sometimes with corrupted headers. Each case runs in two forked children (original, ours) from the
// same fresh process state; they report the error byte, the strip count, a hash of every output byte,
// a hash of the whole used arena and of the globals, and the sequence of frees. A crash or timeout
// on both sides counts as equal. Usage:
//   tools/frontend/diff/run.sh t_jpeg [cases per file (default 24)] [-v] [-d FILE:K  detailed in-process diff]
// A case that mismatches prints its configuration. Exit status 1 on any mismatch or when no case ran.
#include "h.h"
#include <dirent.h>
#include <signal.h>
#include <sys/wait.h>
#include <setjmp.h>
#include <time.h>
#include "files.h"
#ifndef JPEG_C
#define JPEG_C "frontend/jpeg.c"
#endif
#include JPEG_C

typedef struct { uint8_t* d; uint32_t n; } Blob;
static Blob g_file;                  // file contents served by the resource stubs (possibly corrupted)
static uint32_t __stdcall t_len(int g, char* n){ return g_file.n + 0x40; }
static int __stdcall t_load(uint32_t t, uint16_t* a, int g, char* n, uint16_t fl){ return 7; }
static uint8_t __stdcall t_get(uint32_t t, uint16_t* a, int s, uint32_t o, uint32_t l, void* d){ memset(d, 0, l); memcpy(d, g_file.d, l < g_file.n ? l : g_file.n); return 0; }
static uint8_t __stdcall t_unload(uint32_t t, int s){ return 1; }

typedef struct {
    char name[64]; Blob file; int mut;
    uint32_t mode, allocFlags, thread; uint16_t flags, tileW, tileH, offX, offY; int16_t bias[3]; float idct[4];
    uint16_t cw; uint32_t width, height, ncomp;
} Case;

typedef struct { uint32_t ran, err, nonnull, strips, outHash, memHash, freeHash, outBytes; } Res;

static void parse_sof(Blob b, uint32_t* w, uint32_t* h, uint32_t* nc)
{
    for (uint32_t i = 2; i + 9 < b.n && i < 1000; i++)
        if (b.d[i] == 0xff && b.d[i + 1] == 0xc0) { *h = b.d[i + 5] << 8 | b.d[i + 6]; *w = b.d[i + 7] << 8 | b.d[i + 8]; *nc = b.d[i + 9]; return; }
}
static uint32_t fnv(uint32_t h, const void* p, size_t n){ const uint8_t* b = p; while (n--) h = (h ^ *b++) * 16777619u; return h; }

typedef struct { JpegDec*(__cdecl*create)(const char*, const JpegInfo*, char*, uint32_t); uint32_t(__cdecl*strip)(JpegDec*, void*); void(__cdecl*free_)(JpegDec*); } Api;
static Api O = { (void*)0x436520, (void*)0x43840b, (void*)0x436b08 }, N = { JpegDec_Create, JpegDec_DecodeStrip, JpegDec_Free };

static void run_side(Api* a, const Case* c, Res* r, uint8_t** outFull, uint32_t* outLen)
{
    g_file = c->file; H = 0x811c9dc5; h_rs = 1;
    setcw(c->cw);
    JpegInfo ji; memset(&ji, 0x5a, sizeof ji);
    ji.tileW = c->tileW; ji.tileH = c->tileH; ji.flags = c->flags; ji.mode = c->mode; ji.allocFlags = c->allocFlags;
    for (int i = 0; i < 3; i++) ji.bias[i] = c->bias[i];
    for (int i = 0; i < 4; i++) ji.idctConst[i] = c->idct[i];
    ji.offX = c->offX; ji.offY = c->offY;
    g_JpegResGroup = 3;
    char err = 0x77;
    JpegDec* d = a->create("backdrop/x", &ji, &err, c->thread);
    r->err = (uint8_t)err; r->nonnull = d != NULL;
    uint32_t outH = 0x811c9dc5, strips = 0, total = 0; uint8_t* full = NULL;
    if (d) {
        uint32_t bpp = c->mode == 3 ? 3 : c->mode == 2 ? 2 : 1;
        uint32_t sz = c->tileW * c->tileH * bpp + 64;
        uint8_t* dest = h_malloc(sz, 0);
        memset(dest, 0xcd, sz);
        if (outFull) full = malloc(64u << 20);
        // the decoder never reports the end (its stripX == width test cannot be true): count the strips
        uint32_t want = (d->stripW && d->stripH) ? ((d->width + d->stripW - 1) / d->stripW) * ((d->height + d->stripH - 1) / d->stripH) : 0;
        for (; strips < want && strips < 5000;) {
            uint32_t rv = a->strip(d, dest);
            if (!(rv & 0xff)) break;
            strips++;
            outH = fnv(outH, dest, sz);
            if (full && total + sz < (64u << 20)) { memcpy(full + total, dest, sz); total += sz; }
            memset(dest, 0xcd, sz);
        }
        a->free_(d);
    }
    r->strips = strips; r->outHash = outH; r->outBytes = total; r->freeHash = H;
    uint32_t m = 0x811c9dc5;
    m = fnv(m, (void*)GLO, GHI - GLO);
    m = fnv(m, (void*)ARENA, *brk_ - ARENA + 64);
    r->memHash = m; r->ran = 1;
    if (outFull) { *outFull = full; *outLen = total; }
}

static Res* g_res;
static int run_child(Api* a, const Case* c, Res* r)
{
    pid_t p = fork();
    if (p == 0) { alarm(6); run_side(a, c, r, NULL, NULL); _exit(0); }
    int st; waitpid(p, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

static const char* g_names[128]; static int g_nname;
static uint8_t* load_file(const char* name, uint32_t* n)
{
    char p[900]; snprintf(p, 900, DATADIR "backdrop/%s", name);
    FILE* f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0);
    uint8_t* b = malloc(*n + 16); fread(b, 1, *n, f); fclose(f); return b;
}
static uint32_t divisor(uint32_t v, int pick)
{
    uint32_t ds[64]; int nd = 0;
    for (uint32_t k = 1; k <= v && nd < 64; k++) if (v % k == 0 && k <= 192) ds[nd++] = k;
    if (pick == 0) return ds[nd - 1];
    return ds[rnd() % nd];
}

static void make_case(Case* c, int fileIdx, int k)
{
    rs = fileIdx * 7919 + k * 104729 + 1;
    memset(c, 0, sizeof *c);
    snprintf(c->name, 64, "%s", g_names[fileIdx]);
    uint32_t n; uint8_t* b = load_file(g_names[fileIdx], &n);
    c->file.d = b; c->file.n = n;
    parse_sof(c->file, &c->width, &c->height, &c->ncomp);
    if (k % 5 == 4) {                                  // corrupt a header byte (or two)
        for (int t = 0, nm = 1 + rnd() % 2; t < nm; t++) { uint32_t pos = rnd() % (n < 760 ? n : 760); b[pos] = rnd() % 4 ? rnd() : b[pos] ^ (1 << (rnd() % 8)); }
        c->mut = 1;
        uint32_t w = 0, h = 0, nc = 0; parse_sof(c->file, &w, &h, &nc);
        if (w && h && w * h < 400000 && (nc == 1 || nc == 3)) { c->width = w; c->height = h; c->ncomp = nc; }
        else { c->file.d = load_file(g_names[fileIdx], &n); c->file.n = n; free(b); }   // unusable size: keep the file intact
    }
    uint32_t nc = c->ncomp;
    static const uint32_t m3[] = { 2, 3, 2, 3, 4, 5, 3, 2, 6, 3 };
    static const uint32_t m1[] = { 4, 5, 4, 5, 5 };
    c->mode = nc == 3 ? m3[rnd() % 10] : m1[rnd() % 5];
    if (k % 13 == 12) c->mode = 7;                       // bad mode
    static const uint16_t fb[] = { 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80 };
    for (int i = 0; i < 8; i++) if (rnd() % 3 == 0) c->flags |= fb[i];
    if (k % 3 == 0) c->flags = (c->flags & ~0x18) | 0x10;   // smoothing is the real game's case
    if (k % 7 == 1) c->flags = 0x50;
    if (c->flags & 0x80) c->flags |= 0x40;               // the real game uses 0xd0: scaled implies the size need not divide
    int scaled = !!(c->flags & 0x80);
    c->allocFlags = rnd() % 4 ? 0 : 4; if (rnd() % 40 == 0) c->allocFlags = 1 + rnd() % 3 * 2;
    for (int i = 0; i < 3; i++) { c->bias[i] = (int)(rnd() % 120) - 60; if (rnd() % 30 == 0) c->bias[i] = rnd() % 2 ? 300 : -300; if (rnd() % 8 == 0) c->bias[i] = rnd() % 600 - 300; if (rnd() % 12 == 0) { static const int edge[] = { 256, -256, 257, -257, 255 }; c->bias[i] = edge[rnd() % 5]; } }
    static const float cf[4] = { 1.402f, 1.772f, 0.71414f, 0.34414f };
    for (int i = 0; i < 4; i++) c->idct[i] = cf[i] * frnd(0.8f, 1.2f);
    static const uint16_t cws[] = { 0x27f, 0x37f, 0x7f };
    c->cw = cws[rnd() % 3];
    uint32_t w = c->width ? c->width : 64, h = c->height ? c->height : 64;
    if (!scaled) {
        c->tileW = divisor(w, rnd() % 4 == 0 ? 0 : 1); c->tileH = divisor(h, rnd() % 4 == 0 ? 0 : 1);
        if (rnd() % 25 == 0) { c->tileW = w - 1; c->flags &= ~0x40; }   // size not a multiple of the tile: error 0x15
        if (c->tileW == 0) c->tileW = 1;
        c->offX = rnd(); c->offY = rnd();
    } else {
        c->tileW = 4 + rnd() % 60; c->tileH = 4 + rnd() % 60;
        uint32_t nx = divisor(w, 1), ny = divisor(h, 1);                // strips per row / column
        c->offX = c->tileW * nx; c->offY = c->tileH * ny;
        if (c->offX > 60000 || c->offY > 60000 || w * c->tileW / c->offX != w / nx) { c->tileW = 8; c->tileH = 8; c->offX = 8 * nx; c->offY = 8 * ny; }
    }
    if (c->tileW * c->tileH > 40000) { c->tileW = 16; c->tileH = 16; }
    if (scaled && (c->tileW * c->tileH > 4096)) { c->tileW = 16; c->tileH = 16; c->offX = 16; c->offY = 16; }
    c->thread = 0;
}

static void describe(const Case* c, int fi, int k)
{
    printf("  %s case %d mode %u flags %04x tile %ux%u off %ux%u alloc %u bias %d %d %d cw %04x%s size %ux%u/%u\n", c->name, k, c->mode, c->flags, c->tileW, c->tileH,
           c->offX, c->offY, c->allocFlags, c->bias[0], c->bias[1], c->bias[2], c->cw, c->mut ? " MUT" : "", c->width, c->height, c->ncomp);
}

int main(int ac, char** av)
{
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); softassert = 1; h_garbage();
    patch(0x5873f0, t_len); patch(0x586e60, t_load); patch(0x587500, t_get); patch(0x5872d0, t_unload); patch(0x584960, h_freelog);
    g_res = mmap(0, 4096, 3, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    int per = 24, verbose = 0; const char* detail = NULL;
    for (int i = 1; i < ac; i++) { if (!strcmp(av[i], "-v")) verbose = 1; else if (!strcmp(av[i], "-d")) detail = av[++i]; else per = atoi(av[i]); }
    DIR* dd = opendir(DATADIR "backdrop"); struct dirent* e;
    while ((e = readdir(dd))) if (e->d_name[0] != '.' && g_nname < 128) {
        uint32_t n; uint8_t* b = load_file(e->d_name, &n);
        if (b && n > 4 && b[0] == 0xff && b[1] == 0xd8) g_names[g_nname++] = strdup(e->d_name);
        free(b); }
    closedir(dd);
    for (int i = 0; i < g_nname; i++) for (int j = i + 1; j < g_nname; j++) if (strcmp(g_names[i], g_names[j]) > 0) { const char* t = g_names[i]; g_names[i] = g_names[j]; g_names[j] = t; }
    if (detail) {                                    // in-process comparison of one case with a memory diff
        char nm[64]; int k; sscanf(detail, "%63[^:]:%d", nm, &k); int fi = 0; while (strcmp(g_names[fi], nm)) fi++;
        Case c; make_case(&c, fi, k); describe(&c, fi, k);
        Snap s0 = snap(); Res ro, rn; uint8_t *fo, *fn; uint32_t lo, ln;
        restore(s0); run_side(&O, &c, &ro, &fo, &lo); Snap so = snap();
        restore(s0); run_side(&N, &c, &rn, &fn, &ln);
        printf("orig: err %u strips %u out %08x mem %08x free %08x | new: err %u strips %u out %08x mem %08x free %08x\n", ro.err, ro.strips, ro.outHash, ro.memHash, ro.freeHash, rn.err, rn.strips, rn.outHash, rn.memHash, rn.freeHash);
        for (uint32_t i = 0; i < lo && i < ln; i++) if (fo[i] != fn[i]) { printf("first output diff at %u: %02x vs %02x\n", i, fo[i], fn[i]); break; }
        cmp(so, 0, 20); return 0;
    }
    long ncase = 0, nbad = 0, ncrash = 0, nerr[32] = {0}, nok = 0, nstrips = 0, nmut = 0; long nmode[8] = {0}, nflag[8] = {0};
    for (int fi = 0; fi < g_nname; fi++)
        for (int k = 0; k < per; k++) {
            Case c; make_case(&c, fi, k);
            Res* ro = g_res; Res* rn = g_res + 1; memset(g_res, 0, 2 * sizeof(Res));
            int so = run_child(&O, &c, ro), sn = run_child(&N, &c, rn);
            ncase++; nmut += c.mut;
            int bad = 0;
            if (so != sn) bad = 1;
            else if (so != 0) ncrash++;
            else if (memcmp(ro, rn, sizeof(Res))) bad = 1;
            else { if (ro->nonnull) { nok++; nstrips += ro->strips; nmode[c.mode & 7]++; for (int i = 0; i < 8; i++) nflag[i] += !!(c.flags & (1 << i)); } else nerr[ro->err & 31]++; }
            if (bad) { nbad++; printf("MISMATCH (status %d/%d)\n", so, sn); describe(&c, fi, k);
                printf("    orig: err %u strips %u out %08x mem %08x free %08x\n    new:  err %u strips %u out %08x mem %08x free %08x\n", ro->err, ro->strips, ro->outHash, ro->memHash, ro->freeHash, rn->err, rn->strips, rn->outHash, rn->memHash, rn->freeHash); }
            else if (verbose) describe(&c, fi, k);
            free(c.file.d);
        }
    printf("%d files, %ld cases: %ld decoded fully (%ld strips, output bytes hashed), %ld rejected with an error code, %ld crashed/timed out on both sides, %ld mismatches; %ld corrupted\n",
           g_nname, ncase, nok, nstrips, ncase - nok - ncrash, ncrash, nbad, nmut);
    printf("decoded by mode: 2:%ld 3:%ld 4:%ld 5:%ld; flag bits 0..7:", nmode[2], nmode[3], nmode[4], nmode[5]); for (int i = 0; i < 8; i++) printf(" %ld", nflag[i]);
    printf("\nerror codes:"); for (int i = 0; i < 32; i++) if (nerr[i]) printf(" %#x:%ld", i, nerr[i]); printf("\n");
    return nbad != 0 || nok == 0;
}
