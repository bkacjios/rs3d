// Differential test of the engine-0 (x87) mixer, src/musyx/sal_fpu.c: every salFpu_* function (00598cd9 .. 00599d44)
// with the original code (at its address) and with ours, the same memory. The original's helpers with register arguments
// are called with callfn, ours as C functions. Compared: all memory (globals and arena: voices, buses, output, reverb
// ring), the preserved registers of the cdecl functions, and that the x87 stack is left empty with the same control word.
// salFpu_Mix runs the whole engine (envelopes, both voice mixers, declick, reverb, every output format).
// Run: tests/insane/runh.sh audio/t_salfpu [cases]
#include "hx.h"
#include "musyx/sal_fpu.c"

static int ours;        // 0: the original code, 1: ours

#define VSZ 0x54
#define G32(a) (*(uint32_t*)(a))
#define GF(a) (*(float*)(a))
#define SMPN 3000

static int16_t* smp;
static float rf(float a, float b) { return frnd(a, b); }
static float rgain(void) { switch (rnd() % 6) { case 0: return 0; case 1: return 1; case 2: return -1; default: return rf(-1.5f, 1.5f); } }
static float rlevel(void) { switch (rnd() % 6) { case 0: return 0; case 1: return 1; default: return rf(0, 1.0f); } }
static int16_t rs16(void) { uint32_t r = rnd(); switch (r % 10) { case 0: return 32767; case 1: return -32768; case 2: return 0; case 3: return (int16_t)(r >> 4) / 100; default: return (int16_t)(r >> 4); } }

static void init_globals(void)
{
    static const uint32_t rates[] = {11025, 22050, 44100, 8000, 48000};
    G32(0x6e1b74) = rates[rnd() % 5];
    static const uint32_t fmts[] = {0x10, 0x11, 0x12, 0x13, 8, 9, 0xa, 0xb, 0x14, 1, 0, 2};
    G32(0x6e1b78) = fmts[rnd() % 12];
    *(uint8_t*)0x6e1b90 = rnd() % 3 ? 1 : 0;
    *(uint8_t*)0x6e1b91 = rnd() % 3 == 0;
    GF(0x6e1b7c) = rf(0.5f, 40);
    GF(0x6e1b68) = rnd() % 3 ? rf(-300, 300) : 0; GF(0x6e1b6c) = rnd() % 3 ? rf(-300, 300) : 0;
    if (rnd() % 8 == 0) { GF(0x6e1b68) = 0; GF(0x6e1b6c) = 0; }
    GF(0x6e1b88) = rf(-100, 100); GF(0x6e1b8c) = rf(-100, 100);
}
static void init_reverb(int frames)
{
    int ringn = 64; G32(0x6e19cc) = ringn - 1; G32(0x6e19c8) = rnd() % ringn;
    float* ring = h_malloc(ringn * 8 + 64, 0); for (int i = 0; i < ringn * 2; i++) ring[i] = rf(-3000, 3000);
    G32(0x6e19c4) = (uint32_t)ring;
    int taps = 1 + rnd() % 6; G32(0x6e19c0) = taps;   // the tap loop is a do-while: 0 taps would run 2^32 times
    for (int i = 0; i < taps; i++) { GF(0x6e19e8 + 8 * i) = rf(-0.8f, 0.8f); GF(0x6e19ec + 8 * i) = rf(-0.8f, 0.8f); G32(0x6e1a68 + 8 * i) = rnd() % 100; }
    for (int i = 0; i < 6; i++) GF(0x6e19d0 + 4 * i) = rf(-0.9f, 0.9f);
}
static void mkvoice(uint8_t* v)
{
    memset(v, 0, VSZ); for (int i = 0; i < VSZ; i++) v[i] = rnd();
    int start = rnd() % 200;
    int len = 20 + rnd() % 400;
    *(int16_t**)(v + 0) = smp + start; *(uint32_t*)(v + 4) = len;
    int ls = rnd() % (len / 2); int ll = rnd() % 3 == 0 ? 0 : 1 + rnd() % (len - ls);
    *(int16_t**)(v + 8) = smp + start + ls; *(uint32_t*)(v + 0xc) = ll;
    int32_t tail; switch (rnd() % 4) { case 0: tail = 0; break; case 1: tail = -1; break; case 2: tail = rnd() % 15; break; default: tail = 10 + rnd() % 200; }
    *(int32_t*)(v + 0x10) = tail;
    uint16_t pitch; switch (rnd() % 6) { case 0: pitch = 0x1000; break; case 1: pitch = 0xfff; break; case 2: pitch = 1 + rnd() % 0xfff; break;
        case 3: pitch = 0x1000 + rnd() % 0x3000; break; default: pitch = 0x400 + rnd() % 0x2000; }
    *(uint16_t*)(v + 0x14) = pitch;
    v[0x16] = rnd() % 8 ? 1 : (rnd() % 2 ? 0 : 2);
    v[0x17] = rnd() % 4 == 0 ? 0 : (rnd() % 2 ? 1 : 3);
    int cur = rnd() % 3 == 0 ? 0 : rnd() % len; *(int16_t**)(v + 0x18) = smp + start + cur;
    int remain = rnd() % 4 == 0 ? 1 + rnd() % 3 : 1 + rnd() % (len - cur > 0 ? len - cur : 1);
    *(int32_t*)(v + 0x1c) = remain;
    *(uint32_t*)(v + 0x20) = rnd() % 5 == 0 ? 0xffffffffu : (rnd() << 8) ^ rnd();
    GF((uintptr_t)v + 0x24) = rnd() % 5 == 0 ? 0 : rf(0, 1);
    GF((uintptr_t)v + 0x28) = rgain(); GF((uintptr_t)v + 0x2c) = rgain();
    GF((uintptr_t)v + 0x30) = rlevel(); GF((uintptr_t)v + 0x34) = rnd() % 3 ? rf(-0.01f, 0.01f) : 0; GF((uintptr_t)v + 0x38) = rlevel();
    *(int16_t*)(v + 0x3c) = rnd() % 4 ? rnd() % 300 : 0; *(int16_t*)(v + 0x3e) = rnd() % 4 ? rnd() % 300 : 0;
    GF((uintptr_t)v + 0x40) = rlevel(); *(int16_t*)(v + 0x44) = rnd() % 4 ? rnd() % 300 : 0;
    v[0x46] = rnd() % 8 == 0 ? 4 + rnd() % 3 : rnd() % 4; v[0x47] = rnd() % 3 != 0;
    GF((uintptr_t)v + 0x48) = rnd() % 3 ? rf(-5, 100) : 0;
    GF((uintptr_t)v + 0x4c) = rf(-100, 100); GF((uintptr_t)v + 0x50) = rf(-100, 100);
}
static Regs rregs(void) { Regs r; r.eax = rnd() * 3; r.ecx = rnd() * 5; r.edx = rnd() * 7; r.ebx = rnd() * 11; r.esi = rnd() * 13; r.edi = rnd() * 17; r.ebp = rnd() * 19; r.eflags = 0; return r; }
static void result(const Regs* o) { mixsaved(o); fpu_save(); mixfpu(); }
static void result0(void) { fpu_save(); mixfpu(); }    // register-argument functions

// ---- test cases ----
static void t_calcvolpan(uint32_t seed, int k)
{
    rs = seed; acc = 1; float* g = h_malloc(16, 0); g[0] = g[1] = 0.5f;
    uint32_t vol; switch (rnd() % 5) { case 0: vol = 0x7f0000; break; case 1: vol = 0; break; case 2: vol = rnd() % 0xa00000; break; case 3: vol = 0x7effff; break; default: vol = (rnd() % 128) << 16 | (rnd() % 0x10000); }
    uint32_t pan; switch (rnd() % 6) { case 0: pan = 0x800000; break; case 1: pan = 0; break; case 2: pan = 0x7f0000; break; case 3: pan = 0x3fffff; break; default: pan = rnd() % 0x7f0001; }
    setcw(0x27f); Regs in = rregs(), o; callfn(0x598cd9, in, &o, (uint32_t)&g[0], (uint32_t)&g[1], vol, pan); result(&o);
}
static void t_voice1(uint32_t seed, int which)   // stack arg v: 0 break, 1 setnoaux, 2 stop, 3 keyoff
{
    static const uint32_t a[] = {0x59910c, 0x59911b, 0x59920f, 0x59923e};
    rs = seed; acc = 1; smp = h_malloc(SMPN * 2, 0); init_globals(); uint8_t* v = h_malloc(VSZ + 16, 0); mkvoice(v);
    setcw(0x27f); Regs in = rregs(), o; callfn(a[which], in, &o, (uint32_t)v); result(&o);
}
static void t_init(uint32_t seed, int k)
{
    rs = seed; acc = 1; uint8_t* v = h_malloc(64 * VSZ + 64, 0); for (int i = 0; i < 64 * VSZ; i++) v[i] = rnd();
    setcw(0x27f); Regs in = rregs(), o;
    callfn(0x599126, in, &o, (uint32_t)v, rnd() % 80, 11025 << (rnd() % 3), rnd() % 20, rnd(), rnd() * 16, rnd() * 16); result(&o);
}
static void t_envstart(uint32_t seed, int k)
{
    rs = seed; acc = 1; smp = h_malloc(SMPN * 2, 0); init_globals(); uint8_t* v = h_malloc(VSZ + 16, 0); mkvoice(v);
    setcw(0x27f); Regs in = rregs(), o; if (ours) { salFpu_EnvStart((SalFpuVoice*)v); } else { in.eax = (uint32_t)v; callfn(0x598f60, in, &o); } result0();
}
static void t_envupdate(uint32_t seed, int k)
{
    rs = seed; acc = 1; smp = h_malloc(SMPN * 2, 0); init_globals(); uint8_t* v = h_malloc(VSZ + 16, 0); mkvoice(v);
    if (rnd() % 3 == 0) { v[0x46] = 0; GF((uintptr_t)v + 0x38) = 0.9f + rf(0, 0.1f); GF((uintptr_t)v + 0x34) = rf(0, 0.05f); GF((uintptr_t)v + 0x48) = rf(0, 3); }
    if (rnd() % 3 == 0) { v[0x46] = 1; GF((uintptr_t)v + 0x38) = rf(0.5f, 1); GF((uintptr_t)v + 0x34) = rf(-0.05f, 0.02f); GF((uintptr_t)v + 0x48) = rf(0, 3); }
    if (rnd() % 3 == 0) { v[0x46] = 3; GF((uintptr_t)v + 0x38) = rf(0, 0.2f); GF((uintptr_t)v + 0x34) = rf(-0.05f, 0.02f); GF((uintptr_t)v + 0x48) = rf(0, 3); }
    setcw(0x27f); Regs in = rregs(), o; in.eax = (uint32_t)v; in.ebx = 1 + rnd() % 200;
    if (ours) salFpu_EnvUpdate((SalFpuVoice*)v, in.ebx); else callfn(0x598fa4, in, &o);
    result0();
}
static void t_voicestart(uint32_t seed, int k)
{
    rs = seed; acc = 1; smp = h_malloc(SMPN * 2, 0); for (int i = 0; i < SMPN; i++) smp[i] = rs16(); init_globals();
    uint8_t* v = h_malloc(VSZ + 16, 0); mkvoice(v);
    if (rnd() % 4 == 0) *(uint32_t*)(v + 0xc) = 0;
    if (rnd() % 3 == 0) {   // the tail: samples after the loop end, 0 below 10
        uint32_t le = *(uint32_t*)(v + 0xc) + (uint32_t)(((int16_t*)*(uint32_t*)(v + 8) - (int16_t*)*(uint32_t*)v));
        *(uint32_t*)(v + 4) = le + 8 + rnd() % 5;
    }
    setcw(0x27f); Regs in = rregs(), o; callfn(0x59918a, in, &o, (uint32_t)v, rnd()); result(&o);
}
static void mixsetup(uint8_t** v, float** bus, int n)
{
    smp = h_malloc(SMPN * 2, 0); for (int i = 0; i < SMPN; i++) smp[i] = rs16(); init_globals();
    *v = h_malloc(VSZ * 8 + 16, 0); *bus = h_malloc((n + 8) * 8 + 64, 0);
    for (int i = 0; i < (n + 8) * 2; i++) (*bus)[i] = rnd() % 3 ? rf(-20000, 20000) : 0;
}
static void t_mixvoice(uint32_t seed, int add)
{
    rs = seed; acc = 1; int n = 1 + rnd() % 40; uint8_t* v; float* bus; mixsetup(&v, &bus, n); mkvoice(v);
    v[0x16] = 1; if (rnd() % 4 == 0) { v[0x47] = 0; } if (rnd() % 3 == 0) *(uint32_t*)(v + 0xc) = 0;
    if (rnd() % 5 == 0) *(int32_t*)(v + 0x1c) = 1 + rnd() % 3;
    setcw(0x27f); Regs in = rregs(), o; in.eax = (uint32_t)v; in.ebx = n; in.edx = (uint32_t)bus;
    if (ours) (add ? salFpu_MixVoiceAdd : salFpu_MixVoiceStore)((SalFpuVoice*)v, n, bus); else callfn(add ? 0x5995de : 0x59926d, in, &o);
    result0();
}
static void t_out(uint32_t seed, int which)   // 0 Out16Sum, 1 Out16, 2 Out8Mono, 3 Out8MonoSum, 4 Out8Stereo, 5 Out8StereoSum
{
    static const uint32_t a[] = {0x599987, 0x599a2f, 0x599ad5, 0x599b1a, 0x599b6d, 0x599bf1};
    rs = seed; acc = 1; int n = 1 + rnd() % 30; init_globals();
    float* A = h_malloc(n * 8 + 64, 0); float* B = h_malloc(n * 8 + 64, 0); uint8_t* out = h_malloc(n * 4 + 64, 0); memset(out, 0x5a, n * 4 + 64);
    for (int i = 0; i < n * 2; i++) { for (int c = 0; c < 2; c++) { float x;
        switch (rnd() % 15) { case 10: x = 32766.0f; break; case 11: x = 32766.4f; break; case 12: x = -32767.0f; break; case 13: x = -32768.0f; break; case 14: x = 32767.0f; break; case 0: x = 32767.4f; break; case 1: x = -32768.5f; break; case 2: x = rnd() % 2 ? 40000 : rf(-1e10f, 1e10f); break; case 3: x = -40000; break; case 4: x = 0.5f; break; case 5: x = -0.5f; break; case 6: x = 1.5f; break; case 7: x = 2.5f; break; default: x = rf(-34000, 34000); }
        (c ? B : A)[i] = x; } }
    setcw(0x27f); Regs in = rregs(), o; in.eax = (uint32_t)A; in.ecx = (uint32_t)B; in.edx = (uint32_t)out; in.ebx = n;
    if (!ours) callfn(a[which], in, &o);
    else switch (which) {
    case 0: salFpu_Out16Sum(A, B, (int16_t*)out, n); break;
    case 1: salFpu_Out16(A, (int16_t*)out, n); break;
    case 2: salFpu_Out8Mono(A, out, n); break;
    case 3: salFpu_Out8MonoSum(A, B, out, n); break;
    case 4: salFpu_Out8Stereo(A, out, n); break;
    case 5: salFpu_Out8StereoSum(A, B, out, n); break;
    }
    result0();
}
static void t_reverb(uint32_t seed, int k)
{
    rs = seed; acc = 1; int n = 1 + rnd() % 30; init_globals(); float* bus = h_malloc(n * 8 + 64, 0); for (int i = 0; i < n * 2; i++) bus[i] = rf(-20000, 20000);
    init_reverb(n);
    setcw(0x27f); Regs in = rregs(), o; in.eax = (uint32_t)bus; in.edx = n; if (ours) salFpu_Reverb(bus, n); else callfn(0x599c87, in, &o);
    result0();
}
static void t_declick(uint32_t seed, int k)
{
    rs = seed; acc = 1; int n = 1 + rnd() % 30; init_globals(); float* bus = h_malloc(n * 8 + 64, 0); for (int i = 0; i < n * 2; i++) bus[i] = rf(-20000, 20000);
    setcw(0x27f); Regs in = rregs(), o; in.eax = (uint32_t)bus; in.edx = n; if (ours) salFpu_Declick(bus, n); else callfn(0x599d44, in, &o);
    result0();
}
static void t_mix(uint32_t seed, int k)
{
    rs = seed; acc = 1; int n = 1 + rnd() % 40; int nv = 1 + rnd() % 8;   // the voice loop is a do-while: 0 voices would run 2^32 times
    uint8_t* v; float* dummy; mixsetup(&v, &dummy, n);
    for (int i = 0; i < 8; i++) { mkvoice(v + i * VSZ); if (rnd() % 3 == 0) { v[i * VSZ + 0x17] |= 2; } if (rnd() % 8 == 0) v[i * VSZ + 0x16] = 0; else v[i * VSZ + 0x16] = 1; if (rnd() % 3 == 0) *(uint32_t*)(v + i * VSZ + 0xc) = 0; }
    G32(0x6e1b70) = nv;
    if (getenv("VERB")) for (int i = 0; i < nv; i++) { uint8_t* q = v + i * VSZ; printf("v%d: act %d flags %x pitch %x cur %d remain %d loopStart %d len %d loopLen %d tail %d key %d\n", i, q[0x16], q[0x17], *(uint16_t*)(q+0x14), (int)((int16_t*)*(uint32_t*)(q+0x18) - smp), *(int*)(q+0x1c), (int)((int16_t*)*(uint32_t*)(q+8) - smp), *(int*)(q+4), *(int*)(q+0xc), *(int*)(q+0x10), q[0x47]); }
    float* aux = h_malloc((n + 8) * 8 + 64, 0); float* dry = h_malloc((n + 8) * 8 + 64, 0);
    for (int i = 0; i < (n + 8) * 2; i++) { aux[i] = rf(-1000, 1000); dry[i] = rf(-1000, 1000); }
    G32(0x6e1b80) = (uint32_t)aux; G32(0x6e1b84) = (uint32_t)dry;
    init_reverb(n);
    uint8_t* out = h_malloc(n * 4 + 64, 0); memset(out, 0x5a, n * 4 + 64);
    setcw(0x27f); Regs in = rregs(), o; callfn(0x598dc0, in, &o, (uint32_t)v, n, (uint32_t)out); result(&o);
}

typedef void (*RunFn)(uint32_t, int);
int main(int c, char** v)
{
    setvbuf(stdout, 0, _IOLBF, 0); h_init(); softassert = 0;
    int cases = c > 1 ? atoi(v[1]) : 300;
    struct { const char* name; RunFn f; int arg; } T[] = {
        {"CalcVolPan", t_calcvolpan, 0}, {"EnvStart", t_envstart, 0}, {"EnvUpdate", t_envupdate, 0},
        {"VoiceBreak", t_voice1, 0}, {"VoiceSetNoAux", t_voice1, 1}, {"VoiceStop", t_voice1, 2}, {"VoiceKeyOff", t_voice1, 3},
        {"Init", t_init, 0}, {"VoiceStart", t_voicestart, 0}, {"MixVoiceStore", t_mixvoice, 0}, {"MixVoiceAdd", t_mixvoice, 1},
        {"Out16Sum", t_out, 0}, {"Out16", t_out, 1}, {"Out8Mono", t_out, 2}, {"Out8MonoSum", t_out, 3}, {"Out8Stereo", t_out, 4},
        {"Out8StereoSum", t_out, 5}, {"Reverb", t_reverb, 0}, {"Declick", t_declick, 0}, {"Mix", t_mix, 0}};
    LSnap s0 = lsnap(); int fails = 0;
    for (unsigned t = 0; t < sizeof T / sizeof *T; t++) {
        int bad = 0;
        for (int sd = 0; sd < cases; sd++) {
            uint32_t seed = sd * 7919 + 17 + t * 1000003;
            if (getenv("PSEED")) printf("seed %u\n", seed);
            if (getenv("ONLYSEED") && atoi(getenv("ONLYSEED")) != (int)seed) continue;
            lrestore(s0); hooks_off(); ours = 0; T[t].f(seed, T[t].arg); uint64_t a0 = acc; LSnap o = lsnap();
            lrestore(s0); hooks_on(); ours = 1; T[t].f(seed, T[t].arg); uint64_t a1 = acc; hooks_off();
            int d = lcmp(o, bad < 2);
            if (a0 != a1 || d) { bad++; if (bad <= 3) printf("BAD %s seed %u: regs/fpu %s, memory diffs %d\n", T[t].name, seed, a0 == a1 ? "equal" : "DIFFERENT", d); }
            lfree(o);
        }
        printf("%-16s %d cases, %d bad\n", T[t].name, cases, bad); fails += bad;
    }
    printf("hooks %d\ntotal %d cases, %d bad\n", nhk, cases * (int)(sizeof T / sizeof *T), fails); return fails != 0;
}
