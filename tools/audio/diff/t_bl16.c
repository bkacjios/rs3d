// Differential test of the Bl16 block kernels, src/Libs/insane/source/FLOBJECT/D_bloc16.c: Bl16_Block8x8 (0052e40e),
// Bl16_Block4x4 (0052e7a3), Bl16_Block2x2 (0052e967) called at their original addresses with the original code (hooks off)
// and with ours (hooks on), the same registers (esi = stream, edi = block, ebp = pitch, eax..edx garbage) and the same
// memory (surface, glyph and colour tables, the globals the kernels read). Compared: all registers and eflags after the
// call (the stream pointer the kernel returns in esi included) and all memory. Then Bl16_DecodeBlocks (0052e351, the C
// function that calls the 8x8 kernel for a whole frame) the same way, with ours calling the ported kernel.
// Streams are random bytes whose first opcode is biased to the special range 0xf5..0xff, so every opcode, including the
// nested 0xff splits, the glyph lists with counts 0, small and large, and the 0xf5 / mv table copies are covered.
// Run: tools/insane/diff/runh.sh audio/diff/t_bl16 [cases]
#include "hx.h"
#include "Libs/insane/source/FLOBJECT/D_bloc16.c"

#define SURF 0x40000
#define BLOCK0 0x20000
static uint8_t* surf; static uint8_t* stream; static int16_t* mv; static uint16_t* colors; static uint16_t* params;
static uint8_t* gl4; static uint8_t* gl8;
#define G32(a) (*(uint32_t*)(a))

static uint16_t rpix(void) { return rnd(); }
static void setup(uint32_t seed, int streamlen)
{
    rs = seed; acc = 1;
    surf = h_malloc(SURF + 64, 0); for (int i = 0; i < SURF; i++) surf[i] = rnd();
    stream = h_malloc(streamlen + 64, 0);
    int bias = rnd() % 5;                                   // the share of the special opcode range for the later bytes
    for (int i = 0; i < streamlen; i++) {
        uint32_t r = rnd();
        stream[i] = (r % 5 < (uint32_t)bias + 1) ? 0xf5 + (r >> 8) % 11 : (r >> 8);
    }
    mv = h_malloc(256 * 2 + 64, 0); for (int i = 0; i < 256; i++) mv[i] = rnd() % 8 ? (int)(rnd() % 0x400) - 0x200 : (int)(rnd() % 0x4000) - 0x2000;
    colors = h_malloc(256 * 2 + 64, 0); for (int i = 0; i < 256; i++) colors[i] = rpix();
    params = h_malloc(16, 0); for (int i = 0; i < 8; i++) params[i] = rpix();
    gl4 = h_malloc(256 * 0x80 + 0x800, 0); gl8 = h_malloc(256 * 0x184 + 0x800, 0);
    for (int i = 0; i < 256 * 0x80 + 0x800; i += 2) *(uint16_t*)(gl4 + i) = rnd() % 8 ? rnd() % 0x300 : rnd();
    for (int i = 0; i < 256 * 0x184 + 0x800; i += 2) *(uint16_t*)(gl8 + i) = rnd() % 8 ? rnd() % 0x300 : rnd();
    for (int g = 0; g < 256; g++) {                          // pixel counts: mostly the real range, some 0, some beyond the list
        for (int k = 0; k < 2; k++) {
            uint32_t r = rnd() % 16; int c4 = r == 0 ? 0 : r == 1 ? rnd() % 256 : 1 + rnd() % 16, c8 = r == 0 ? 0 : r == 1 ? rnd() % 256 : 1 + rnd() % 64;
            gl4[g * 0x80 + 0x60 + k] = c4; gl8[g * 0x184 + 0x180 + k] = c8;
        }
    }
    G32(0x708698) = (uint32_t)mv; G32(0x70869c) = (uint32_t)gl8; G32(0x7086a0) = (uint32_t)params - 2 * 0xf9;
    G32(0x7086a4) = (rnd() % 8 ? (int)(rnd() % 0x2000) - 0x1000 : (int)(rnd() % 0x10000) - 0x8000) * 2;
    G32(0x7086b4) = (rnd() % 8 ? (int)(rnd() % 0x2000) - 0x1000 : (int)(rnd() % 0x10000) - 0x8000) * 2;
    G32(0x7086b8) = (uint32_t)colors; G32(0x7086bc) = (uint32_t)gl4;
}
static void t_kernel(uint32_t seed, int which)       // 0 = 8x8, 1 = 4x4, 2 = 2x2
{
    static const uint32_t a[] = {0x52e40e, 0x52e7a3, 0x52e967};
    setup(seed, 400);
    Regs in, o; in.eax = rnd(); in.ebx = rnd(); in.ecx = rnd(); in.edx = rnd(); in.eflags = 0;
    stream[0] = rnd() % 5 ? 0xf5 + rnd() % 11 : rnd() % 0xf5;
    in.esi = (uint32_t)stream; in.edi = (uint32_t)(surf + BLOCK0 + (rnd() % 64) * 2);
    in.ebp = 2 * (4 + rnd() % 124);
    callfn(a[which], in, &o); mixregs(&o);
    mix(o.esi - (uint32_t)stream); mix(o.edi - in.edi); mix(o.ebp - in.ebp);
}
static void t_decode(uint32_t seed, int k)
{
    setup(seed, 4000);
    int w = 1 + rnd() % 40, h = 1 + rnd() % 24;
    typedef void(__cdecl * DecFn)(u16*, const u8*, s32, s32, s32, const s16*, const u16*, s32, s32, Bl16Glyph4*, Bl16Glyph8*, const u16*);
    // the globals are set by the function itself; start from garbage so a missing store shows
    G32(0x708698) = G32(0x70869c) = G32(0x7086a0) = G32(0x7086a4) = G32(0x7086b4) = G32(0x7086b8) = G32(0x7086bc) = rnd();
    s32 prev = (rnd() % 8 ? (int)(rnd() % 0x2000) - 0x1000 : (int)(rnd() % 0x10000) - 0x8000), prev2 = (int)(rnd() % 0x2000) - 0x1000;
    ((DecFn)0x52e351)((u16*)(surf + BLOCK0), stream, prev, prev2, w, mv, params, h, 0, (Bl16Glyph4*)gl4, (Bl16Glyph8*)gl8, colors);
    mix(1);
}

typedef void (*RunFn)(uint32_t, int);
int main(int c, char** v)
{
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); softassert = 0;
    int cases = c > 1 ? atoi(v[1]) : 300;
    struct { const char* name; RunFn f; int arg; } T[] = {
        {"Bl16_Block8x8", t_kernel, 0}, {"Bl16_Block4x4", t_kernel, 1}, {"Bl16_Block2x2", t_kernel, 2}, {"Bl16_DecodeBlocks", t_decode, 0}};
    LSnap s0 = lsnap(); int fails = 0;
    for (unsigned t = 0; t < sizeof T / sizeof *T; t++) {
        int bad = 0;
        for (int sd = 0; sd < cases; sd++) {
            uint32_t seed = sd * 7919 + 17 + t * 1000003;
            lrestore(s0); hooks_off(); T[t].f(seed, T[t].arg); uint64_t a0 = acc; LSnap o = lsnap();
            lrestore(s0); hooks_on(); T[t].f(seed, T[t].arg); uint64_t a1 = acc; hooks_off();
            int d = lcmp(o, bad < 2);
            if (a0 != a1 || d) { bad++; if (bad <= 3) printf("BAD %s seed %u: regs %s, memory diffs %d\n", T[t].name, seed, a0 == a1 ? "equal" : "DIFFERENT", d); }
            lfree(o);
        }
        printf("%-18s %d cases, %d bad\n", T[t].name, cases, bad); fails += bad;
    }
    printf("hooks %d\ntotal %d cases, %d bad\n", nhk, cases * (int)(sizeof T / sizeof *T), fails); return fails != 0;
}
