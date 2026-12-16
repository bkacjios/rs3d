// Differential test of the control creation functions (win_create.c): random argument lists, original code vs our C
// hooked over it; compares the return values, the memory (window tree and control records) and every service call.
// Run: tools/fett/diff/run.sh t_create [cases] [creations per case]
#include "ctl.h"
#include "Libs/insane/source/window/winobj.c"
#include "Libs/insane/source/window/window.c"
#include "Libs/insane/source/window/win_ctrl.c"
#include "Libs/insane/source/window/win_create.c"

#define CALL(addr, ret, args) ((ret(__cdecl *) args)(addr))
static const char *ipool[] = {"Alpha", "Beta", "Gamma", "Delta"};
static u32 rflags(void) { u32 f = 0; static const u32 bits[] = {1, 2, 4, 8, 0x10, 0x40, 0x80, 0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x10000, 0x20000, 0x40000, 0x80000, 0x100000}; int n = rnd() % 5; for (int i = 0; i < n; i++) f |= bits[rnd() % 19]; return f; }
static void run(int kind, uint32_t seed, int n, uint64_t *dig) {
    rs = seed; acc = 1; ctl_services();
    Win_Create((GuiWindow **)0x72b52c, 0, 0, 0, 640, 480, 0, 0, 1, 0, 0);
    GuiWindow *wins[16]; int nw = 0; wins[nw++] = g_guiRoot;
    for (int i = 0; i < n; i++) {
        GuiWindow *par = rnd() % 5 ? wins[rnd() % nw] : 0, *out = 0, **pout = rnd() % 6 ? &out : 0;
        s32 x = rc(), y = rc(), w = rc(), h = rc(), kd = rnd() % 5 == 0 ? rnd() : 0x14 + rnd() % 3, ck = rnd();
        GuiNotifyFn nf = rnd() % 3 ? (GuiNotifyFn)t_notify2 : 0; u32 fl = rflags(); const GuiColors *co = rnd() % 3 ? rcolors() : 0;
        int k = kind >= 0 ? kind : rnd() % 9; s32 r = 0;
        switch (k) {
        case 0: r = CALL(0x565AD0, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32))(pout, kd, par, x, y, w, h, nf, ck, fl); break;
        case 1: r = CALL(0x5645C0, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, s32, s32, s32))(pout, kd, par, x, y, w, h, nf, ck, fl, co, rnd() % 8, rnd() % 8, rnd() % 8); break;
        case 2: r = CALL(0x564CA0, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, const char *, s32))(pout, kd, par, x, y, w, h, nf, ck, fl, co, rnd() % 4 ? rstr() : 0, rnd() % 3 ? 'f' + rnd() % 3 : 0); break;
        case 3: { int cnt = rnd() % 6; const char **it = h_malloc(8 * 4, 0); for (int q = 0; q < 6; q++) it[q] = ipool[q & 3];
            r = CALL(0x563C10, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, const char *, s32, const char **, s32, s32, s32))(pout, kd, par, x, y, w, h, nf, ck, fl, co, rnd() % 3 ? rstr() : 0, rnd(), it, cnt ? cnt : 1, rnd(), (s32)(rnd() % 9) - 2); } break;
        case 4: { u8 *marks = rnd() % 2 ? h_malloc(300, 0) : 0;
            r = CALL(0x563130, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, s32, s32, s32, u8 *))(pout, kd, par, x, y, w, h, nf, ck, fl, co, rnd() % 3 ? rnd() % 50 : 0, rnd() % 260, rnd() % 6, marks); } break;
        case 5: r = CALL(0x5648D0, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, const char *, s32, s32, u32))(pout, kd, par, x, y, w, h, nf, ck, fl, co, rstr(), rnd() % 8, rnd() % 8, rnd() % 8 == 0 ? rnd() : rnd() % 8); break;
        case 6: r = CALL(0x5614D0, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, const char *, s32))(pout, kd, par, x, y, w, h, nf, ck, fl, co, rnd() % 3 ? rstr() : 0, 12 + rnd() % 8); break;
        case 7: { InsaneBitmap *bm = 0; if (rnd() % 3 == 0) { bm = h_malloc(sizeof *bm, 0); memset(bm, 0, sizeof *bm); bm->width = 100; bm->height = 80; }
            r = CALL(0x565C70, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, InsaneBitmap *, const char *))(pout, kd, par, x, y, w, h, nf, ck, fl, co, bm, rnd() % 3 ? rstr() : 0); } break;
        case 8: { int cnt = rnd() % 5; const char **it = h_malloc(8 * 4, 0); s32 *keys = h_malloc(8 * 4, 0); for (int q = 0; q < 6; q++) { it[q] = ipool[q & 3]; keys[q] = rnd() % 3 ? 'a' + q : 0; }
            r = CALL(0x562160, s32, (GuiWindow **, s32, GuiWindow *, s32, s32, s32, s32, GuiNotifyFn, s32, u32, const GuiColors *, const char *, s32, const char **, s32, const s32 *))(pout, kd, par, x, y, w, h, nf, ck, fl, co, rnd() % 4 ? rstr() : 0, rnd() % 3 ? 'f' : 0, it, cnt, rnd() % 3 ? keys : 0); } break;
        }
        mix(r); mix(r == 0 && pout && out != 0); if (out && nw < 16 && rnd() % 2) wins[nw++] = out; mix(nw);
        dig[i] = digest();
    }
    dig[n] = acc;
}
int main(int c, char **v) {
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); softassert = 0; int cases = c > 1 ? atoi(v[1]) : 200, nm = c > 2 ? atoi(v[2]) : 8;
    ctl_patch(); Snap s0 = snap(); int bad = 0, tot = 0; uint64_t *dO = malloc(8 * (nm + 2)), *dN = malloc(8 * (nm + 2));
    static const char *names[] = {"label", "frame", "button", "radiogroup", "palette", "picture", "field", "dialog", "choice", "mixed"};
    for (int k = 0; k < 10; k++) {
        int kb = 0;
        for (int sd = 0; sd < cases; sd++) {
            uint32_t seed = sd * 7919 + k * 131 + 3; setcw(0x27f);
            restore(s0); hooks_off(); run(k < 9 ? k : -1, seed, nm, dO); Snap o = snap(); restore(s0); hooks_on(); counting = 1; run(k < 9 ? k : -1, seed, nm, dN); counting = 0; hooks_off();
            int first = -1; for (int i = 0; i <= nm; i++) if (dO[i] != dN[i]) { first = i; break; } int d = cmp(o, 0, 2); tot++;
            if (first >= 0 || d) { kb++; printf("BAD %s seed %u: first diff at creation %d, final mem diffs %d\n", names[k], seed, first, d); }
            free(o.g); free(o.a);
        }
        printf("%s: %d bad of %d cases\n", names[k], kb, cases); bad += kb;
    }
    printf("hooks %d; calls alloc %ld bmpCreate %ld text %ld\n", nhk, cnt[3], cnt[1], cnt[30] + cnt[31]);
    printf("total %d cases x %d creations, %d bad\n", tot, nm, bad); return bad != 0;
}
