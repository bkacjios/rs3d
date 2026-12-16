// Differential test of the property dialogs of the SCROLL and TEXT classes: FettScroll_EditOptions 4f5250, FettScroll_EditRects
// 4f55f7, FettText_EditOptions 4fe67c, FettText_EditRects 4feb63. The dialog service (GUI slot 0x98) is a stub that reads the
// value cells of the template (pointers patched by the function to its locals), then writes random values (and sometimes
// returns "cancelled"); the object memory and the call trace are compared.
// Run: tools/fett/diff/run.sh t_opts [cases]      (SEED=n shifts the seeds)
#include "h.h"
#include "Fett/source/fett.h"
#include "Fett/source/O_scroll_edit.c"
#include "Fett/source/O_text_edit.c"

static uint64_t acc;
static void mix(uint64_t v) { acc = (acc ^ v) * 0x100000001b3ull + 0x9e37; }
static long cnt[8];
static const u32 cells[4][20] = {
    {0x60FB54, 0x60FBB0, 0x60FC0C, 0x60FD20, 0x60FD7C, 0x60FDD8, 0x60FE34, 0x60FE90, 0x610170, 0x6101CC, 0x610228, 0x60FFA4, 0x610000, 0x61005C},   // scroll options
    {0x6102B4, 0x610310, 0x610538, 0x6104DC, 0x6105F0, 0x61064C, 0x6103C8, 0x610424},                                                               // scroll rects
    {0x615EB4, 0x615F10, 0x615F6C, 0x615FC8, 0x6160DC, 0x616138, 0x616194, 0x6162A8, 0x616304, 0x616360, 0x616418, 0x6163BC, 0x616474, 0x6164D0, 0x61652C, 0x616588, 0x61669C, 0x6166F8, 0x616754, 0x6167B0},   // text options
    {0x61683C, 0x616898, 0x616AC0, 0x616A64, 0x616B78, 0x616BD4, 0x616950, 0x6169AC}};                                                              // text rects
static const u32 tmpl[4] = {0x610280, 0x610700, 0x616808, 0x616C88};
static s32 __cdecl g_run(s32 parent, void *t) {
    mix(parent); mix((u32)t);
    for (int k = 0; k < 4; k++) if ((u32)t == tmpl[k]) {
        cnt[k]++;
        for (int i = 0; cells[k][i]; i++) { s32 *p = *(s32 **)cells[k][i]; mix(*p); *p = rnd() % 3 ? (s32)(rnd() % 300) - 20 : (s32)(rnd() % 4); }
        // the cells are in the original's frame: the pointers are not part of the trace (stack addresses)
    }
    s32 r = rnd() % 4 == 0; cnt[4] += r; return r;
}
static void **table(u32 addr, int n) { void **t = h_malloc(n * 4, 0); memset(t, 0, n * 4); *(void ***)addr = t; return t; }
static uint64_t run(u32 seed, int which) {
    rs = seed; acc = 1; void **t = table(0x708640, 48); t[38] = g_run;
    u32 *o = h_malloc(0xc00, 0); for (int i = 0; i < 0xc00 / 4; i++) o[i] = rnd() % 3 ? rnd() : rnd() % 64;
    static const u32 fn[4] = {0x4F5250, 0x4F55F7, 0x4FE67C, 0x4FEB63};
    ((void(__cdecl *)(void *))fn[which])(o);
    for (int i = 0; i < 0xc00 / 4; i++) mix(o[i]);
    for (int k = 0; k < 4; k++) for (int i = 0; cells[k][i]; i++) *(u32 *)cells[k][i] = 0;   // the cells keep stack addresses (differ between the runs)
    return 0;
}
int main(int c, char **v) {
    h_init(); int n = c > 1 ? atoi(v[1]) : 300; int base = getenv("SEED") ? atoi(getenv("SEED")) : 0;
    Snap s0 = snap(); int bad = 0, total = 0;
    for (int w = 0; w < 4; w++) {
        int tb = 0;
        for (int sd = 0; sd < n; sd++) {
            u32 seed = (sd + base * 100000) * 7919 + 3 + w * 100003; setcw(0x27f);
            restore(s0); hooks_off(); uint64_t r0 = run(seed, w), a0 = acc; Snap o = snap();
            restore(s0); hooks_on(); uint64_t r1 = run(seed, w), a1 = acc; hooks_off();
            int d = cmp(o, 0, 3);
            if (r0 != r1 || a0 != a1 || d) { bad++; tb++; printf("BAD fn %d seed %u: trace %llx/%llx memdiffs %d\n", w, seed, a0, a1, d); }
            free(o.g); free(o.a); total++;
        }
        printf("function %d: %d cases, %d bad\n", w, n, tb);
    }
    printf("hooks %d; dialogs run: %ld %ld %ld %ld, cancelled %ld\n", nhk, cnt[0], cnt[1], cnt[2], cnt[3], cnt[4]);
    printf("%d cases, %d bad\n", total, bad); return bad != 0;
}
