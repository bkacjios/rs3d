// hwd dispatcher (src/musyx/hw.c, 0059a279 .. 0059a9d9) with engine 0, engine 1 and an unknown engine: original against ours.
// Compared: all memory and the results. Run: tests/audio/run_hwd.sh [cases]
#include "hx.h"
#include "musyx/sal_fpu.c"
#define PanLaw hw_PanLaw                // sal_fpu.c has a function of that name too
#include "musyx/hw.c"
static const struct { const char* name; uint32_t a; int ret; } F[] = {
    {"hwdIsActive", 0x59a279, 1}, {"hwdSetADSR", 0x59a2c9, 0}, {"hwdSetRelease", 0x59a372, 0}, {"hwdSetupSample", 0x59a3bc, 0},
    {"hwdSetPitch", 0x59a4d4, 0}, {"hwdStart", 0x59a545, 0}, {"hwdStop", 0x59a594, 0}, {"hwdKeyOff", 0x59a5dc, 0}, {"hwdBreak", 0x59a624, 0},
    {"hwdSetVolume", 0x59a66c, 0}, {"hwdOff", 0x59a999, 0}, {"hwdGetPos", 0x59a9d9, 4}};
static uint32_t one(uint32_t seed, int t)
{
    rs = seed; int eng = rnd() % 5; eng = eng < 3 ? 0 : eng == 3 ? 1 : 2; if (eng == 2 && F[t].ret == 1) eng = 0;   // unset result
    *(uint8_t*)0x6e1b98 = eng; int v = rnd() % 64;
    for (uint32_t p = 0x7c2640; p < 0x7c2640 + 64 * 0x54; p += 4) *(uint32_t*)p = rnd() ^ rnd() << 12;
    if (rnd() % 2) *(uint8_t*)(0x7c2640 + v * 0x54 + 0x16) = 0;
    uint8_t* q = (uint8_t*)(0x7c2640 + v * 0x54);
    int16_t* smp = h_malloc(8192, 0); for (int i = 0; i < 4096; i++) smp[i] = rnd();
    *(int16_t**)q = smp; *(uint32_t*)(q + 4) = 1000; *(int16_t**)(q + 8) = smp + rnd() % 500; *(uint32_t*)(q + 0xc) = rnd() % 400; *(int16_t**)(q + 0x18) = smp + rnd() % 1000;
    *(float*)(q + 0x4c) = frnd(-30000, 30000); *(float*)(q + 0x50) = frnd(-30000, 30000);
    uint32_t* info = h_malloc(64, 0); info[0] = rnd(); info[1] = (uint32_t)smp; info[2] = rnd() % 200; info[3] = 200 + rnd() % 3000; info[4] = rnd() % 900; info[5] = rnd() % 3 ? rnd() % 900 : 0;
    uint16_t* adsr = h_malloc(16, 0); for (int i = 0; i < 4; i++) adsr[i] = rnd() % 4 ? rnd() % 5000 : rnd();
    uint32_t p = rnd() % 4 ? 0x1fff + rnd() % 3 : rnd(), vol = rnd() % 0x7f0001, pan = rnd() % 6 ? rnd() % 0x7f0001 : 0x800000, fl = rnd(); setcw(0x27f);
    uint32_t r = 0, f = F[t].a; typedef uint32_t (__fastcall *F2)(uint32_t, uint32_t);
    if (t == 3) ((uint32_t (__fastcall*)(uint32_t, void*, uint32_t))f)(v, info, fl % 2);
    else if (t == 9) ((uint32_t (__fastcall*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))f)(v, vol, pan, rnd() % 0x7f0001, rnd() % 0x7f0001);
    else r = ((F2)f)(v, t == 1 ? (uint32_t)adsr : t == 5 ? fl & 1 : p);
    return F[t].ret == 4 ? r : F[t].ret ? r & 0xff : 0;
}
int main(int c, char** v)
{
    h_init(); int n = c > 1 ? atoi(v[1]) : 200, all = 0; LSnap s0 = lsnap();
    for (int t = 0; t < 12; t++) { int bad = 0;
        for (int i = 0; i < n; i++) { uint32_t sd = i * 7919 + t * 1009 + 5;
            lrestore(s0); hooks_off(); uint32_t a = one(sd, t); LSnap o = lsnap(); lrestore(s0); hooks_on(); uint32_t b = one(sd, t); hooks_off();
            int d = lcmp(o, bad < 2); if (d || a != b) { if (bad++ < 2) printf("BAD %s case %d: %x %x, %d bytes\n", F[t].name, i, a, b, d); } lfree(o); }
        printf("%-15s %d cases, %d bad\n", F[t].name, n, bad); all += bad; }
    printf("total %d bad\n", all); return all != 0;
}
