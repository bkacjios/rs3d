// Differential test of the editor functions: FettObject_ResizeDrag 4efa38 and FettObject_SelectObjectDialog_f74b 4ef74b
// (original code at its address vs our C hooked over it, same snapshot, stub services; return values are not compared where the
// original has none; all memory and the call trace are).
// Run: tests/fett/run.sh t_edit [cases]      (SEED=n shifts the seeds)
#include "h.h"
#include <stdarg.h>
#include "Fett/source/fett.h"
#include "Fett/source/fett_objects.c"

void __cdecl FettObject_Select(FettObject *a, FettObject *b, s32 force, s32 invalidate) { ((void(__cdecl *)(FettObject *, FettObject *, s32, s32))0x4EF997)(a, b, force, invalidate); }
char *__cdecl str_SkipTokens(const char *text, s32 n) { return ((char *(__cdecl *)(const char *, s32))0x505307)(text, n); }

static uint64_t acc;
static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; }
static long cnt[64]; static int counting;
#define ID(n) (counting && cnt[(n) & 63]++, mix(n))
static u32 hstr(const char *s) { u32 h = 5381; while (*s) h = h * 33 + (u8)*s++; return h; }
static void mixp(const void *p) { u32 v = (u32)p; mix((v >= 0x400000 && v < 0x7f0000) || (v >= ARENA && v < ARENA + ARENA_SZ) ? v : 1); }
static void **table(u32 addr, int n) { void **t = h_malloc(n * 4, 0); memset(t, 0, n * 4); *(void ***)addr = t; return t; }

static s32 __cdecl v_query(FettObject *o, s32 h, s32 *dx, s32 *dy, s32 w, s32 hh, s32 apply) { ID(1); mixp(o); mix(h); mix(*dx); mix(*dy); mix(w); mix(hh); mix(apply);
    s32 r = rnd() % 5 == 0 ? (rnd() % 2 ? 1 : -3) : 0; if (rnd() % 6 == 0) { *dx += (s32)(rnd() % 20) - 10; *dy -= (s32)(rnd() % 20) - 10; } return r; }
static void __cdecl s_relayout(FettObject *o, s32 t, s32 inv, s32 force) { ID(2); mixp(o); mix(t); mix(inv); mix(force); }   /* class Layout slot: the real Relayout runs */
static s32 __cdecl g_choose(s32 a, const char *title, s32 count, s32 b, s32 *out, void *fn) { ID(3); mix(a); mix(hstr(title)); mix(count); mix(b); mix((u32)fn); *out = (s32)(rnd() % (count + 2)) - 1; return rnd() % 5 == 0 ? 1 : 0; }

static FettObject *mkobj(int i) { FettObject *o = h_malloc(0x400, 0); memset(o, 0, 0x400); u32 *vt = h_malloc(0x60, 0); memset(vt, 0, 0x60); vt[15] = (u32)v_query; vt[9] = (u32)s_relayout; o->vtbl = (void *)vt; (void)i; return o; }
static uint64_t run_resize(u32 seed) {
    rs = seed; acc = 1; FettObject *o = mkobj(0);
    for (int i = 0; i < 4; i++) (&o->rect.x)[i] = (s32)(rnd() % 400) - 50;
    for (int i = 0; i < 8; i++) (&o->anchors[0][0])[i] = (s32)(rnd() % 400) - 100;
    s32 vw = 100 + rnd() % 600, vh = 100 + rnd() % 400;
    for (int step = 0; step < 30; step++) {
        s32 h = rnd() % 14; s32 apply = rnd() % 5 == 0; s32 dx = (s32)(rnd() % 500) - 250, dy = (s32)(rnd() % 500) - 250;
        if (rnd() % 4 == 0 && !apply) h = 1 + rnd() % 10;
        ((void(__cdecl *)(FettObject *, s32, s32, s32, s32, s32, s32))0x4EFA38)(o, h, dx, dy, vw, vh, apply);
        for (int i = 0; i < 4; i++) mix((&o->rect.x)[i]); for (int i = 0; i < 8; i++) mix((&o->anchors[0][0])[i]);
    }
    return 0;
}
static uint64_t run_select(u32 seed) {
    rs = seed; acc = 1; void **t = table(0x708640, 48); t[37] = g_choose;
    *(u32 *)0x7085F0 = 0; *(u32 *)0x7085F4 = 0x7085F8; *(u32 *)0x7085F8 = 0x7085F0; *(u32 *)0x7085FC = 0;
    int n = rnd() % 7; for (int i = 0; i < n; i++) { FettObject *o = mkobj(i); o->flags = rnd() % 2 ? 4 : 0; ((void(__cdecl *)(void *, void *, s32))0x550ABD)(o, (void *)0x7085F0, 0); }
    *(u32 *)0x659990 = rnd() % 2 ? 0 : *(u32 *)0x7085F4;
    for (int k = 0; k < 6; k++) { ((void(__cdecl *)(s32, s32, s32))0x4EF74B)(rnd() % 100, rnd() % 2, rnd() % 2); mix(*(u32 *)0x659990); mix(*(u32 *)0x659908); for (u32 *p = *(u32 **)0x7085F4; p != (u32 *)0x7085F8; p = (u32 *)p[1]) mix(((FettObject *)p)->flags); }
    return 0;
}
typedef uint64_t (*CaseFn)(u32);
int main(int c, char **v) {
    h_init(); int n = c > 1 ? atoi(v[1]) : 300; int base = getenv("SEED") ? atoi(getenv("SEED")) : 0;
    struct { const char *name; CaseFn f; int cases; } tests[] = {{"resize", run_resize, n}, {"select", run_select, n}};
    Snap s0 = snap(); int bad = 0, total = 0;
    for (unsigned t = 0; t < sizeof tests / sizeof *tests; t++) {
        int tb = 0;
        for (int sd = 0; sd < tests[t].cases; sd++) {
            u32 seed = (sd + base * 100000) * 7919 + 3 + t * 100003; setcw(0x27f);
            restore(s0); hooks_off(); uint64_t r0 = tests[t].f(seed), a0 = acc; Snap o = snap();
            restore(s0); hooks_on(); counting = 1; uint64_t r1 = tests[t].f(seed), a1 = acc; counting = 0; hooks_off();
            int d = cmp(o, 0, 3);
            if (r0 != r1 || a0 != a1 || d) { bad++; tb++; printf("BAD %s seed %u: trace %llx/%llx memdiffs %d\n", tests[t].name, seed, a0, a1, d); }
            free(o.g); free(o.a); total++;
        }
        printf("%s: %d cases, %d bad\n", tests[t].name, tests[t].cases, tb);
    }
    printf("hooks %d; stub calls: query %ld relayout %ld choose %ld\n", nhk, cnt[1], cnt[2], cnt[3]);
    printf("%d cases, %d bad\n", total, bad); return bad != 0;
}
