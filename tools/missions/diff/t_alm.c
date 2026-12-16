// Actor_LoadModels (0x4C0100) against the original. Args: [runs [first seed]]
#include "stub.h"
#include <stdarg.h>
static int alm_sprintf(char* dst, const char* fmt, ...) { va_list ap; va_start(ap, fmt); int n = vsprintf(dst, fmt, ap); va_end(ap); return n; }
// (the spawn half of the file is not part of this test)
__asm__(".text\n.globl msg_SendToList\nmsg_SendToList: ret\n.globl Obj_Create\nObj_Create: ret\n.globl Obj_CreateAlt\nObj_CreateAlt: ret\n");
#include "Objects/WorldObjects.c"
#include "thunks_alm.inc"
static Spec SP[] = {
#include "specs_alm.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 ov_craft(Spec* s, u32* av) { return rnd() & 1; }
static u32 ov_tex(Spec* s, u32* av) { return rnd() & 0xffff; }
static u32 ov_exists(Spec* s, u32* av) { return rnd() & 1 ? 0x100 : rnd() & 0xff; }
static Ov OV[] = {{"Craft_IsFlag", 0, ov_craft}, {"TexAnim_Load", 0, ov_tex}, {"Model_Exists", 0, ov_exists}};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{0, 0}};
static u32 vars_at, obj_at;
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  static const int types[] = {0xc, 0xd, 0xe, 0xf, 0x12, 0x13, 0x14, 0x1e, 0x1f, 0x24, 0x25, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36,
    0x37, 0x3b, 0x3c, 0x3d, 0x3e, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x47, 0x48, 0x4a, 0x4c, 0x4d, 0x50, 0x10, 0x18, 0x38, 0x46, 0x4b, 0x52, 0x1, 0x0, 0xc, 0x24, 0x3b, 0x27, 0x27};
  *(u32*)0x704264 = rnd() % 5 == 0 ? 0xf : rnd() % 0x14;
  u32 n = rnd() % 14; u8* tab = blk(0x40); u8** recs = blk(64 * 4);
  *(u32*)tab = n; *(u8***)(tab + 4) = recs; *(u32*)0x704040 = (u32)tab;
  for (u32 i = 0; i < n; i++) { u8* r = blk(0x100); *(u16*)r = types[rnd() % (sizeof types / sizeof *types)]; r[3] = rnd() % 4 == 0; *(s32*)(r + 0x70) = rnd() & 1; *(s32*)(r + 0x8c) = rnd() % 10; recs[i] = r; }
  s8* loaded = (s8*)0x64c408; for (int i = 0; i < 0x53; i++) loaded[i] = rnd() % 8 == 0 ? rnd() % 3 : 0;
  *(u16*)0x7041b0 = rnd(); *(u16*)0x7041b2 = rnd(); *(u16*)0x7041b4 = rnd(); *(u16*)0x7041b8 = rnd(); *(u16*)0x7041bc = rnd();
}
static s32 run(int which, u32 seed) {
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  s32 r = which ? Actor_LoadModels() : ((s32(__cdecl*)(void))0x4c0100)();
  return r & 0xff;
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = 2; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
  int runs = c > 1 ? atoi(v[1]) : 1000; u32 first = c > 2 ? atoi(v[2]) : 1; int bad = 0; long calls = 0;
  Snap s0 = snap(); u32 sigs[2048]; int nsig = 0;
  for (int it = 0; it < runs; it++) { u32 seed = first + it;
    restore(s0); build(seed); Snap pre = snap(); u32 rsave = rs;
    s32 r0 = run(0, seed); Snap o = snap(); restore(pre); rs = rsave; s32 r1 = run(1, seed);
    int d = cmp_logs(0), m = cmpmem(o, 4, 0);
    u32 sig = NL[0]; for (int i = 0; i < NL[0]; i++) sig = sig * 31 + LG[0][i].spec; int k; for (k = 0; k < nsig; k++) if (sigs[k] == sig) break; if (k == nsig && nsig < 2048) sigs[nsig++] = sig;
    calls += NL[0];
    if (d || m || r0 != r1) { bad++; printf("seed %u: logs %s, mem diffs %d, ret %d/%d (vars %08x obj %08x)\n", seed, d ? "DIFFER" : "equal", m, r0, r1, vars_at, obj_at);
      if (bad <= 5) { cmp_logs(1); cmpmem(o, 4, 8); } }
    free(o.g); free(o.a); free(pre.g); free(pre.a); }
  printf("%d runs, %d with differences, %ld stub calls, %d distinct call paths\n", runs, bad, calls, nsig);
  return bad != 0;
}
