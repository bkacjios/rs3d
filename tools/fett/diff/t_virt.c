// Differential test of the VIRTHERC text screen module (virtherc.c, 5b87d0..5b8c4b): register / startup / the nine service slots
// (called through the original service table at 0x6458f8) / shutdown / unregister, with a host and bitmap service stub, random
// screen sizes, cursor positions (negative included), printf strings with newlines and long lines, rectangle fills.
// Return values, every host call and all memory (screen bitmap, cursor, globals) are compared.
// Run: tools/fett/diff/run.sh t_virt [cases]      (SEED=n shifts the seeds)
#include "h.h"
#include <stdarg.h>
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/insane.h"
#include "Libs/insane/source/virtherc/virtherc.c"

static uint64_t acc;
static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; }
static u32 hstr(const char *s) { u32 h = 5381; while (*s) h = h * 33 + (u8)*s++; return h; }
static int failMode; extern BitmapVtbl bmsvc;
static s32 __cdecl hs_publish(char *n, void *t) { mix(1); mix(hstr(n)); mix((u32)t); return 0; }
static s32 __cdecl hs_unpublish(const char *n) { mix(2); mix(hstr(n)); return 0; }
static void *__cdecl hs_acquire(const char *n, const char *cfg) { mix(3); mix(hstr(n)); mix((u32)cfg);
    if (failMode == 1 && !strncmp(n, "MEMORY", 6)) return 0;
    if (failMode == 2 && !strncmp(n, "BITMAP", 6)) return 0;
    if (!strncmp(n, "BITMAP", 6)) return &bmsvc;
    return (void *)(0x7100 + hstr(n) % 64); }
static s32 __cdecl hs_release(void *t) { mix(4); mix((u32)t); return 0; }
static void __cdecl hs_error(const char *s, ...) { mix(5); mix(hstr(s)); }
static LecShareHost host = {hs_publish, hs_unpublish, hs_acquire, hs_release, 0, 0, 0, 0, hs_error};
static s32 __cdecl bm_create(InsaneBitmap **p, s32 w, s32 h, s32 t) { mix(6); mix(w); mix(h); mix(t);
    if (failMode == 3) return -0x65;
    InsaneBitmap *b = h_malloc(0x54 + 16, 0); memset(b, 0, 0x54); b->width = w; b->height = h; b->bytesPerPixel = 1; b->bitsPerPixel = 8; b->pitch = w;
    b->bits = h_malloc(w * h + 16, 0); for (int i = 0; i < w * h; i++) b->bits[i] = rnd(); *p = b; return 0; }
static void __cdecl bm_free(InsaneBitmap **p) { mix(7); mix(*p ? 1 : 0); }
BitmapVtbl bmsvc = {bm_create, 0, bm_free};

static const char *fm[] = {"hello", "a\nb\nc", "%d:%s", "x\n\n\ny", "", "\n", "%d line one is long %s", "%5d|%s|", "tab\there", "abc\n"};
static const char *av[] = {"", "short", "a fairly long argument to push the text over the right edge of the screen buffer, again and again and again and again"};
static void ops(int n) {
    void **t = (void **)0x6458f8;
    for (int i = 0; i < n; i++) {
        int op = rnd() % 11; s32 r = 0;
        switch (op) {
        case 0: ((void(__cdecl *)(s32, s32))t[0])(rnd() % 4 == 0 ? (s32)rnd() % 300 - 150 : rnd() % 90, rnd() % 4 == 0 ? (s32)rnd() % 100 - 50 : rnd() % 30); break;
        case 1: { s32 x = -7, y = -9; s32 *px = rnd() % 5 ? &x : 0, *py = rnd() % 5 ? &y : 0; ((void(__cdecl *)(s32 *, s32 *))t[1])(px, py); mix(x); mix(y); } break;
        case 2: ((void(__cdecl *)(s32))t[2])(rnd() % 4 == 0 ? rnd() : 0x20 + rnd() % 96); break;
        case 3: case 4: { const char *f = fm[rnd() % 10]; ((void(__cdecl *)(const char *, ...))t[3 + (op == 4)])(f, (s32)rnd() % 1000, av[rnd() % 3]); } break;
        case 5: ((void(__cdecl *)(s32, s32, s32, s32, s32))t[5])((s32)rnd() % 100 - 10, (s32)rnd() % 40 - 5, rnd() % 100, rnd() % 40, rnd() % 4 == 0 ? rnd() : 0x20 + rnd() % 96); break;
        case 6: r = ((s32(__cdecl *)(void))t[6])(); break;
        case 7: r = ((s32(__cdecl *)(void))t[7])(); break;
        case 8: r = (s32)((u8 * (__cdecl *)(s32))t[8])(rnd() % 30) - (s32)g_vhBitmap->bits; break;
        default: ((void(__cdecl *)(s32))t[2])('\n'); ((void(__cdecl *)(s32, s32))t[0])(rnd() % 3 ? 79 : 78, rnd() % 3 ? 24 : 5); ((void(__cdecl *)(s32))t[2])('z'); break;
        }
        mix(r); mix(*(u32 *)0x70311c); mix(*(u32 *)0x703120);
    }
}
static uint64_t run(uint32_t seed) {
    rs = seed; acc = 1; failMode = rnd() % 5 == 0 ? 1 + rnd() % 3 : 0; void **m = (void **)0x6458e8;
    mix(((s32(__cdecl *)(LecShareHost *, void *))m[0])(&host, (void *)(0x5000 + rnd() % 64)));
    if (rnd() % 2) { *(s32 *)0x70310c = 10 + rnd() % 90; *(s32 *)0x703110 = 3 + rnd() % 40; }
    s32 st = ((s32(__cdecl *)(void))m[2])(); mix(st);
    if (!st) ops(80);
    ((void(__cdecl *)(void))m[3])(); ((void(__cdecl *)(void))m[1])();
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
