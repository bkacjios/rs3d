// Differential test of the live mixer kernels (src/musyx/sal_mix.c): salMixVoiceMMX / Q0..Q3 (0059b9c9 ..), salBusInitMMX
// (0059bca4), salOutMMX (0059ae19) and salOutFloat (0059ae89). The original code at its address (hooks off) against our
// code (hooks on), same registers, same memory. Compared: all memory (globals, arena: parameter block, sample data, buses,
// output), the returned and the preserved registers and eflags, and the x87 / MMX state left behind (fnsave image).
// Run: tools/insane/diff/runh.sh audio/diff/t_salmix [cases]
#include "hx.h"
#include "musyx/sal_mix.c"

#define MP_SIZE 0xd0
static void fill_tabs(void)
{
    // g_salInterpTabF (007bf220) is built by salInit from the Q15 table: s16 * 2^-15
    int16_t* q = (int16_t*)0x641574; float* f = (float*)0x7bf220;
    for (int i = 0; i < 256; i++) f[i] = q[i] * (1.0f / 32768.0f);
}
static int16_t rs16(void)
{
    uint32_t r = rnd();
    switch (r % 12) { case 0: return 32767; case 1: return -32768; case 2: return 0; case 3: return (int16_t)(r >> 4) / 64; default: return (int16_t)(r >> 4); }
}
static float rgain(void)
{
    switch (rnd() % 8) { case 0: return 0.0f; case 1: return 1.0f; case 2: return -1.0f; case 3: return frnd(-30000, 30000); default: return frnd(-1.5f, 1.5f); }
}

static void run_kernel(uint32_t seed, int kind)   // 0 MMX, 1..4 = Q0..Q3 (floats), addresses in order
{
    static const uint32_t addr[5] = {0x59b9c9, 0x59c530, 0x59cdd5, 0x59c8fd, 0x59cbe6};
    rs = seed; acc = 1; fill_tabs();
    int mmx = kind == 0;
    int n = 4 * (1 + rnd() % 16); if (rnd() % 5 == 0) n = 4;
    int stepInt = rnd() % 5, stepFrac = (rnd() % 4 == 0) ? 0 : (int)(rnd() << 16 | (rnd() % 4 == 0 ? rnd() << 3 : 0));
    uint32_t posInt = rnd() % 300, posFrac = (rnd() % 5 == 0) ? 0xffffffffu : (rnd() << 8) ^ rnd();
    uint32_t wrapAt, wrapTo;
    switch (rnd() % 4) {
    case 0: wrapAt = posInt + n * (stepInt + 2) + 40; wrapTo = wrapAt; break;               // one shot, no wrap
    case 1: wrapAt = posInt + rnd() % (n * (stepInt + 1) + 1); wrapTo = rnd() % (wrapAt + 1); break;   // loop inside the block
    case 2: wrapAt = posInt + rnd() % 6; wrapTo = posInt - rnd() % (posInt + 1); break;    // wraps at once / very short loop
    default: wrapAt = posInt - rnd() % (posInt + 1); wrapTo = rnd() % 200; break;          // already past wrapAt
    }
    int16_t* smp = h_malloc(4400 * 2, 0); for (int i = 0; i < 4400; i++) smp[i] = rs16();
    uint8_t* p = h_malloc(MP_SIZE + 16, 0); memset(p, 0xa5, MP_SIZE);
    int bw = mmx ? 2 : 4, nb = n + 16;
    void* bus[4]; for (int b = 0; b < 4; b++) { uint8_t* m = h_malloc(nb * bw + 64, 0); for (int i = 0; i < nb * bw + 64; i++) m[i] = (rnd() % 3) ? rnd() : 0; bus[b] = m;
        if (!mmx) for (int i = 0; i < nb; i++) ((float*)m)[i] = (rnd() % 4) ? frnd(-20000, 20000) : 0.0f; }
    if (mmx) for (int b = 0; b < 4; b++) for (int k = 0; k < 4; k++) {
        uint32_t g = (rnd() % 5 == 0) ? 0x7fff0000u : rnd() << 8; ((uint32_t*)p)[b * 4 + k] = g; ((uint32_t*)p)[16 + b * 4 + k] = (rnd() % 3) ? (int32_t)(rnd() % 400000) - 200000 : rnd() << 6; }
    else for (int k = 0; k < 4; k++) { ((float*)p)[k] = rgain(); ((float*)p)[4 + k] = (rnd() % 3) ? frnd(-0.4f, 0.4f) : 0.0f; }
    *(void**)(p + 0x80) = smp;
    for (int b = 0; b < 4; b++) *(void**)(p + 0x84 + 4 * b) = (uint8_t*)bus[b] + 8 * (rnd() % 3 == 0);
    *(uint32_t*)(p + 0x94) = wrapAt; *(uint32_t*)(p + 0x98) = wrapTo; *(uint32_t*)(p + 0x9c) = stepInt; *(uint32_t*)(p + 0xa0) = stepFrac;
    *(uint32_t*)(p + 0xa4) = posInt; *(uint32_t*)(p + 0xa8) = posFrac; *(uint32_t*)(p + 0xac) = n;
    setcw(0x27f);
    Regs in = {0}, out; callfn((void*)addr[kind], in, &out, (uint32_t)p, 0, 0, 0, 0, 0); fpu_save();
    mixregs(&out); mixbuf(fpu_img, sizeof fpu_img);
}

static void run_businit(uint32_t seed, int dummy)
{
    rs = seed; acc = 1;
    int n = 4 * (1 + rnd() % 20), nb = n + 16;
    for (int i = 0; i < 2; i++) { int16_t* m = h_malloc(nb * 2 + 64, 0); for (int k = 0; k < nb; k++) m[k] = rs16(); *(void**)(0x7c162c + 4 * i) = m; }
    for (int i = 0; i < 64; i++) *(void**)(0x7c1634 + 4 * i) = h_malloc(nb * 2 + 64, 0);
    *(void**)0x7c1624 = h_malloc(nb * 2 + 64, 0); *(void**)0x7c1628 = h_malloc(nb * 2 + 64, 0);
    *(uint8_t*)0x7c1738 = rnd() & 1; *(uint8_t*)0x7c1739 = rnd() % 64;
    for (int i = 0; i < 4; i++) { int32_t v; switch (rnd() % 6) { case 0: v = 0x7fff; break; case 1: v = -0x8000; break; case 2: v = 0x7fffffff; break; case 3: v = (int32_t)0x80000000; break; case 4: v = 0; break; default: v = (int32_t)(rnd() << 8) >> (rnd() % 20); }
        ((int32_t*)0x7c1750)[i] = v; }
    setcw(0x27f);
    Regs in = {0}, out; callfn((void*)0x59bca4, in, &out, n, 0, 0, 0, 0, 0); fpu_save();
    mixsaved(&out); mixfpuw();
}

static void run_out(uint32_t seed, int kind)   // 0 salOutMMX (fastcall), 1 salOutFloat (cdecl)
{
    rs = seed; acc = 1;
    int n = (kind == 0 && rnd() % 10 == 0) ? 0 : 1 + rnd() % 40;
    int16_t* out = h_malloc(n * 4 + 64, 0); memset(out, 0x5a, n * 4 + 64);
    void* l = h_malloc(n * 4 + 64, 0); void* r = h_malloc(n * 4 + 64, 0);
    for (int i = 0; i < n; i++) {
        if (kind == 0) { ((int16_t*)l)[i] = rs16(); ((int16_t*)r)[i] = rs16(); continue; }
        for (int c = 0; c < 2; c++) {
            float v; uint32_t bits;
            switch (rnd() % 14) {
            case 0: v = 32767.0f; break; case 1: v = -32767.0f; break; case 2: v = 32767.5f; break; case 3: v = -32768.0f; break;
            case 4: v = (float)(rnd() % 40000) + 0.5f; break; case 5: v = -(float)(rnd() % 40000) - 0.5f; break; case 6: v = 1e20f; break;
            case 7: v = -1e20f; break; case 8: bits = 0x7fc00000u | (rnd() % 2 ? 0x80000000u : 0); memcpy(&v, &bits, 4); break;
            case 9: bits = 0x7f800000u | (rnd() % 2 ? 0x80000000u : 0); memcpy(&v, &bits, 4); break; case 10: v = 0.5f; break; case 11: v = -1.5f; break;
            default: v = frnd(-33000, 33000);
            }
            ((float*)(c ? r : l))[i] = v;
        }
    }
    *(void**)0x7c1628 = l; *(void**)0x7c1624 = r;
    setcw(0x27f);
    Regs in = {0}, o;
    if (kind == 0) { in.ecx = (uint32_t)out; in.edx = n; callfn((void*)0x59ae19, in, &o, 0, 0, 0, 0, 0, 0); }
    else callfn((void*)0x59ae89, in, &o, (uint32_t)out, n, 0, 0, 0, 0);
    fpu_save(); mixsaved(&o); mixfpuw();
}

typedef void (*RunFn)(uint32_t, int);
int main(int c, char** v)
{
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); softassert = 0;
    int cases = c > 1 ? atoi(v[1]) : 300;
    struct { const char* name; RunFn f; int arg; } T[] = {
        {"salMixVoiceMMX", run_kernel, 0}, {"salMixVoiceQ0", run_kernel, 1}, {"salMixVoiceQ1", run_kernel, 2}, {"salMixVoiceQ2", run_kernel, 3},
        {"salMixVoiceQ3", run_kernel, 4}, {"salBusInitMMX", run_businit, 0}, {"salOutMMX", run_out, 0}, {"salOutFloat", run_out, 1}};
    LSnap s0 = lsnap(); int fails = 0;
    for (unsigned t = 0; t < sizeof T / sizeof *T; t++) {
        int bad = 0;
        for (int sd = 0; sd < cases; sd++) {
            uint32_t seed = sd * 7919 + 17 + t * 1000003;
            lrestore(s0); hooks_off(); T[t].f(seed, T[t].arg); uint64_t a0 = acc; LSnap o = lsnap();
            lrestore(s0); hooks_on(); T[t].f(seed, T[t].arg); uint64_t a1 = acc; hooks_off();
            int d = lcmp(o, bad < 2);
            if (a0 != a1 || d) { bad++; if (bad <= 3) printf("BAD %s seed %u: regs/fpu %s, memory diffs %d\n", T[t].name, seed, a0 == a1 ? "equal" : "DIFFERENT", d); }
            lfree(o);
        }
        printf("%-16s %d cases, %d bad\n", T[t].name, cases, bad); fails += bad;
    }
    printf("hooks %d\ntotal %d cases, %d bad\n", nhk, cases * (int)(sizeof T / sizeof *T), fails); return fails != 0;
}
