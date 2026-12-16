// Differential test of the 8-bit bitmap helpers in the CRT address range (bitdraw.c, rle_encode.c): FillFrame 5b8d30, XorRect 5b8df0,
// FillTiled 5b9050, FillPattern 5b90f6, Rle_Encode 5bacf0 (with its three helpers), the three lines (below). Generated bitmaps (random content), clip
// rectangles (about half NULL; also larger than the bitmap and empty), rectangles that are partly or fully outside. The original code
// (called by its address) and our C hooked over it run from the same snapshot; return values and all memory (pixels, guard areas,
// encoder state) are compared.
// Lines: PatternLine 5ba440, DrawPatternLine 5b9190, XorLine 5b9b50 (random end points, partly or fully outside the clip).
// Run: tools/fett/diff/run.sh t_bitd [cases]      (SEED=n shifts the seeds)
#include "h.h"
#include <stdarg.h>
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/window/bitdraw.h"
#include "Libs/insane/source/image/bitdraw.c"
#include "Libs/insane/source/memory/rle_encode.c"

static uint64_t acc;
static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; }
#define GUARD 2048
static InsaneBitmap *mkbm(int w, int h) {
    InsaneBitmap *b = h_malloc(0x54 + 16, 0); memset(b, 0, 0x54); u8 *mem = h_malloc(w * h + 2 * GUARD, 0);
    for (int i = 0; i < w * h + 2 * GUARD; i++) mem[i] = rnd();
    b->bits = mem + GUARD; b->width = w; b->height = h; b->bytesPerPixel = 1; b->bitsPerPixel = 8; b->pitch = w; b->kind = 0; return b; }
static InsaneRect *mkclip(InsaneBitmap *b) {
    if (rnd() % 2) return 0;
    InsaneRect *r = h_malloc(16, 0);
    switch (rnd() % 4) { case 0: r->x = 0; r->y = 0; r->w = b->width; r->h = b->height; break;
    case 1: r->x = (s32)rnd() % 6 - 3; r->y = (s32)rnd() % 6 - 3; r->w = rnd() % (b->width + 6); r->h = rnd() % (b->height + 6); break;
    default: r->x = rnd() % b->width; r->y = rnd() % b->height; r->w = rnd() % (b->width - r->x + 1); r->h = rnd() % (b->height - r->y + 1); }
    if (r->w < 1) r->w = 1; if (r->h < 1) r->h = 1; /* an empty clip makes the line clipper divide by zero (original too) */
    return r; }
static s32 rc(int m) { return rnd() % 9 == 0 ? (s32)(rnd() % (4 * m)) - 2 * m : (s32)(rnd() % (m + 8)) - 4; }
static void gen_rle(void) {
    int n = rnd() % 3 == 0 ? rnd() % 6 : rnd() % 400; u8 *src = h_malloc(n + 16, 0); int k = 0, alpha = 1 + rnd() % 5;
    while (k < n) { int run = rnd() % 3 == 0 ? 1 + rnd() % 200 : 1 + rnd() % 4; u8 v = rnd() % alpha * 17; while (run-- && k < n) src[k++] = v; }
    int max = rnd() % 4 == 0 ? rnd() % (n + 4) : rnd() % 2 ? n + rnd() % 8 : n * 2 + 8; u8 *dst = h_malloc(max + 2 * GUARD + 600, 0); memset(dst, 0xa5, max + 600);
    s32 r = ((s32(__cdecl *)(void *, const void *, s32, s32))0x5bacf0)(dst, src, n, max); mix(r); mix(n); mix(max); for (int i = 0; i < max + 8; i++) mix(dst[i]); }
static uint64_t run(uint32_t seed) {
    rs = seed; acc = 1;
    for (int i = 0; i < 12; i++) {
        int op = rnd() % 9; int W = 1 + rnd() % 40, H = 1 + rnd() % 30; InsaneBitmap *bm = mkbm(W, H); InsaneRect *clip = mkclip(bm);
        s32 x = rc(W), y = rc(H), w = rnd() % 5 == 0 ? (s32)rnd() % 5 - 2 : rc(W), h = rnd() % 5 == 0 ? (s32)rnd() % 5 - 2 : rc(H);
        if (op >= 2 && op <= 4 && h < 0) h = -h; /* h counts down to zero: a negative h would loop 2^32 times (original too) */
        switch (op) {
        case 0: ((void(__cdecl *)(InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32, s32, s32))0x5b8d30)(bm, clip, x, y, w, h, rnd() & 0xff, rnd() & 0xff, rnd() & 0xff); break;
        case 1: ((void(__cdecl *)(InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32))0x5b8df0)(bm, clip, x, y, w, h, rnd() % 4 == 0 ? rnd() : rnd() & 0xff); break;
        case 2: { int tw = 1 + rnd() % 8, th = 1 + rnd() % 8; InsaneBitmap *t = mkbm(tw + rnd() % 4, th + rnd() % 4); int tx = rnd() % (t->width - tw + 1), ty = rnd() % (t->height - th + 1); if (rnd() % 8 == 0) { tx = rnd() % 3; ty = rnd() % 3; }
            ((void(__cdecl *)(InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, InsaneBitmap *, s32, s32, s32, s32))0x5b9050)(bm, clip, x, y, w, h, t, tx, ty, tw, th); } break;
        case 3: case 4: { int pw = rnd() % 3 == 0 ? 2 : 1 + rnd() % 6, ph = rnd() % 3 == 0 ? 2 : 1 + rnd() % 6; u8 *pat = h_malloc(pw * ph + 8, 0); for (int q = 0; q < pw * ph; q++) pat[q] = rnd();
            ((void(__cdecl *)(InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, const u8 *, s32, s32))0x5b90f6)(bm, clip, x, y, w, h, pat, pw, ph); } break;
        case 5: gen_rle(); break;
        default: { s32 x0 = rc(W), y0 = rc(H), x1 = rc(W), y1 = rc(H); if (rnd() % 8 == 0) { x1 = x0; } if (rnd() % 8 == 0) { y1 = y0; } if (rnd() % 12 == 0) { x1 = x0 + 1; y1 = y0 + 1; }
            int pl = rnd() % 3 == 0 ? 1 : 1 + rnd() % 6; u8 *pat = h_malloc(pl + 8, 0); for (int q = 0; q < pl; q++) pat[q] = rnd() % 4 == 0 ? 0x55 : rnd();
            if (op == 6) ((void(__cdecl *)(InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32, const u8 *))0x5ba440)(bm, clip, x0, y0, x1, y1, pl, pat);
            else if (op == 7) ((void(__cdecl *)(InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32, const u8 *, s32))0x5b9190)(bm, clip, x0, y0, x1, y1, pl, pat, rnd() % 3 ? 0x55 : rnd());
            else ((void(__cdecl *)(InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32))0x5b9b50)(bm, clip, x0, y0, x1, y1, rnd() % 5 == 0 ? rnd() : rnd() & 0xff); } break;
        }
    }
    return acc;
}
int main(int c, char **v) {
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); int n = c > 1 ? atoi(v[1]) : 300; int base = getenv("SEED") ? atoi(getenv("SEED")) : 0;
    Snap s0 = snap(); int bad = 0;
    for (int sd = 0; sd < n; sd++) {
        uint32_t seed = (sd + base * 100000) * 7919 + 11; setcw(0x27f);
        restore(s0); hooks_off(); uint64_t r0 = run(seed), a0 = acc; Snap o = snap();
        restore(s0); hooks_on(); uint64_t r1 = run(seed), a1 = acc; hooks_off();
        int d = cmp(o, 0, 3);
        if (r0 != r1 || a0 != a1 || d) { bad++; printf("BAD seed %u: trace %llx/%llx memdiffs %d\n", seed, a0, a1, d); }
        free(o.g); free(o.a);
    }
    printf("hooks %d\n%d cases, %d bad\n", nhk, n, bad); return bad != 0;
}
