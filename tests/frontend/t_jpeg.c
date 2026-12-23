// Whole-decoder differential test of src/frontend/jpeg.c: every JPEG of the game data (backdrop/*) is
// decoded strip by strip by the original (0x436520 JpegDec_Create, 0x43840b DecodeStrip, 0x436b08 Free)
// and by our C with random modes, flag sets, tile sizes, biases, IDCT constants and x87 precision, and
// sometimes with corrupted headers. Each case runs in two forked children (original, ours) from the
// same fresh process state; they report the error byte, the strip count, a hash of every output byte,
// a hash of the whole used arena and of the globals, and the sequence of frees. A crash or timeout
// on both sides counts as equal. Usage:
// -dump prints the results of the original alone (run_native.sh).
//   tests/frontend/run.sh t_jpeg [cases per file (default 24)] [-v] [-d FILE:K  detailed in-process diff]
// A case that mismatches prints its configuration. Exit status 1 on any mismatch or when no case ran.
#include "h.h"
#include <signal.h>
#include <sys/wait.h>
#include <setjmp.h>
#include <time.h>
#include "files.h"
#ifndef JPEG_C
#define JPEG_C "frontend/jpeg.c"
#endif
#include JPEG_C

#include "jpeg_cases.h"
static Blob g_file;                  // file contents served by the resource stubs (possibly corrupted)
static uint32_t __stdcall t_len(int g, char* n){ return g_file.n + 0x40; }
static int __stdcall t_load(uint32_t t, uint16_t* a, int g, char* n, uint16_t fl){ return 7; }
static uint8_t __stdcall t_get(uint32_t t, uint16_t* a, int s, uint32_t o, uint32_t l, void* d){ memset(d, 0, l); memcpy(d, g_file.d, l < g_file.n ? l : g_file.n); return 0; }
static uint8_t __stdcall t_unload(uint32_t t, int s){ return 1; }

typedef struct { uint32_t ran, err, nonnull, strips, outHash, memHash, freeHash, outBytes; } Res;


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
    g_LevelResGroup = 3;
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

int main(int ac, char** av)
{
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); softassert = 1; h_garbage();
    patch(0x5873f0, t_len); patch(0x586e60, t_load); patch(0x587500, t_get); patch(0x5872d0, t_unload); patch(0x584960, h_freelog);
    g_res = mmap(0, 4096, 3, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    int per = 24, verbose = 0; const char* detail = NULL; int dump = 0;
    for (int i = 1; i < ac; i++) { if (!strcmp(av[i], "-v")) verbose = 1; else if (!strcmp(av[i], "-dump")) dump = 1; else if (!strcmp(av[i], "-d")) detail = av[++i]; else per = atoi(av[i]); }
    find_files();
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
            if (dump) {                              // what the original does, for t_jpeg_native.c
                c.cw = 0x27f; memset(g_res, 0, sizeof(Res));
                int st = run_child(&O, &c, g_res);
                printf("%s:%d status %d err %u strips %u out %08x\n", c.name, k, st, g_res->err, g_res->strips, g_res->outHash);
                free(c.file.d); continue;
            }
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
    if (dump) return 0;
    printf("%d files, %ld cases: %ld decoded fully (%ld strips, output bytes hashed), %ld rejected with an error code, %ld crashed/timed out on both sides, %ld mismatches; %ld corrupted\n",
           g_nname, ncase, nok, nstrips, ncase - nok - ncrash, ncrash, nbad, nmut);
    printf("decoded by mode: 2:%ld 3:%ld 4:%ld 5:%ld; flag bits 0..7:", nmode[2], nmode[3], nmode[4], nmode[5]); for (int i = 0; i < 8; i++) printf(" %ld", nflag[i]);
    printf("\nerror codes:"); for (int i = 0; i < 32; i++) if (nerr[i]) printf(" %#x:%ld", i, nerr[i]); printf("\n");
    return nbad != 0 || nok == 0;
}
