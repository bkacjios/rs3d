// Devastator_Handler (0x4B8FA2) against the original. The helpers it calls (UpdateState, UpdateGroundTargets, ...) run as our C in both
// runs (they have their own tests, t_dev_h); every other callee is a logging stub. Args: [runs [first seed]]
#include "stub.h"
#include <stdio.h>
#include "Objects/WorldDevastator.c"
#include "thunks_dev_hd.inc"
static int dev_sprintf(char* dst, const char* fmt, int v) { char* d = dst; const char* f = fmt; while (*f) { if (f[0] == '%' && f[1] == 'd') { d += sprintf(d, "%d", v); f += 2; } else *d++ = *f++; } *d = 0; return d - dst; }
static Spec SP[] = {
#include "specs_dev_hd.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static int iterleft, allmatch;
static const char* const gnames[] = {"spt1", "spt2", "btm1", "sdh1", "tpt1", "btg1", "btg2", "xyz", "sp", "bt", "spx", "bth", "sdx", "tpx", "btz", "tpt", "shldx", "sph"};
static void put_name(char* it) { memset(it, 0, 6); strcpy(it, gnames[rnd() % (allmatch ? 7 : sizeof gnames / sizeof *gnames)]); }
static u32 ov_iterfirst(Spec* s, u32* av) { if (iterleft-- > 0) { put_name((char*)av[1]); return 1; } return 0; }
static u32 ov_iternext(Spec* s, u32* av) { if (iterleft-- > 0) { put_name((char*)av[0]); return 1; } return 0; }
static u32 ov_create(Spec* s, u32* av) { return rnd() % 7 == 0 ? 0xffff : 0x100 + rnd() % 0x600; }
static u32 ov_actor(Spec* s, u32* av) { return rnd() % 8 == 0 ? 0 : (u32)blk(0x100); }
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; *(u32*)(i + 0x18) = (u32)blk(0x20); return (u32)i; }
static u32 ov_locator(Spec* s, u32* av) { f32* o = (f32*)av[3]; if (o) { for (int i = 0; i < 3; i++) o[i] = frnd(-50, 50); for (int i = 3; i < 9; i++) o[i] = frnd(-1, 1); } return rnd() & 1; }
static u32 ov_tframe(Spec* s, u32* av) { f32* f = blk(0x30); for (int i = 0; i < 12; i++) f[i] = frnd(-60, 60); return (u32)f; }
static u32 ov_health2(Spec* s, u32* av) { return rnd() % 4 == 0 ? (u32)-(s32)(rnd() % 5) : rnd() % 50; }
static u32 ov_wm(Spec* s, u32* av) { f32* o = (f32*)av[1]; for (int i = 0; i < 12; i++) o[i] = frnd(-60, 60); return 0; }
static double ov_height(Spec* s, u32* av) { return rnd() % 4 == 0 ? frnd(-200, 200) : frnd(-5, 5); }
static u32 ov_surf(Spec* s, u32* av) { return rnd() & 1; }
static u32 ov_detach(Spec* s, u32* av) { return rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff; }
static u32 ov_node(Spec* s, u32* av) { return (u32)blk(0x100); }
static u32 ov_aisys(Spec* s, u32* av) { u8* ai = blk(0x200); *(u16*)(ai + 0x198) = rnd() % 0x7ff; ai[0x112] = rnd() & 1; *(u32*)av[0] = (u32)ai; return 1; }
static Ov OV[] = {
  {"AiSys_Create", 0, ov_aisys},
  {"Obj_Create", 0, ov_create}, {"Attach_CreateRelative", 0, ov_create}, {"Actor_Find", 0, ov_actor}, {"Model_LocatorIterFirst", 0, ov_iterfirst}, {"Model_LocatorIterNext", 0, ov_iternext},
  {"_rand", 0, ov_rand}, {"Model_CreateInst", 0, ov_inst}, {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Obj_GetFrame", 0, ov_tframe}, {"Ai_GetHealth", 0, ov_health2},
  {"Model_GetLocator", 0, ov_locator}, {"List_Insert", 0, ov_listins}, {"L3d_IsNearViewer", 0, ov_bool}, {"Model_Draw", 0, ov_bool}, {"Object_GetCenter", 2}, {"Sfx_BacktrackPos", 4},
  {"SfxObj_GetWorldMatrix", 0, ov_wm}, {"SfxObj_Detach", 0, ov_detach}, {"Model_FindNode", 0, ov_node}, {"Sfx_GetObjectFace", 14}, {"AiMove_SteerToward", 8}, {"World_GetHeight", 0, 0, ov_height}, {"World_GetSurfaceType", 0, ov_surf},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Devastator_OnAiReset_A, 0x4ba556}, {(void*)Devastator_VortexHandler, 0x4bf9f8}, {(void*)Devastator_ShieldGenHandler, 0x4bf142}, {(void*)Shield_FxHandler, 0x4a7327}, {(void*)Devastator_TurretHandler, 0x4bc67c}, {(void*)Devastator_DebrisHandler, 0x4bc353}};
static u32 vars_at, obj_at, actor_at;
static const char* const secnames[] = {"f_a1", "f_b2", "f_c3", "f_d4", "f_e5", "f_f0", "g_x2", "fx_1", "f_a2", "f_a3", "f_a4"};
static void unitv(f32* v) { do { for (int i = 0; i < 3; i++) v[i] = frnd(-1, 1); } while (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < 0.05f); f32 l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); for (int i = 0; i < 3; i++) v[i] /= l; }
static u16 rid(void) { return rnd() % 3 == 0 ? 0xffff : rnd() % 0x7ff; }
static const char* const pnames[] = {"-", "path", "-x"};
static void fill_actor(u8* actor) {   // the hull's actor record (also the creation data)
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  for (int i = 0x34; i < 0x40; i += 2) *(u16*)(actor + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  for (int i = 0x6c; i < 0xe0; i += 4) *(f32*)(actor + i) = rnd() % 3 ? frnd(0.1f, 100) : 0;
  *(u32*)(actor + 0x88) = rnd() % 3 != 0; *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, pnames[rnd() % 3]);
  *(f32*)(actor + 0x90) = frnd(0.1f, 4); *(u32*)(actor + 0x94) = rnd() % 3; *(u32*)(actor + 0x98) = rnd() % 3; *(f32*)(actor + 0x9c) = frnd(0, 1); *(f32*)(actor + 0xa0) = frnd(0, 1);
  *(u32*)(actor + 0xb4) = rnd() % 3; *(u32*)(actor + 0xb8) = rnd() % 2; *(u32*)(actor + 0xbc) = rnd();
  for (int k = 0; k < 5; k++) *(s32*)(actor + 0xe4 + 4 * k) = 0x100 + 8 * k;
}
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_CurrentLevelId = rnd() % 20; g_InFrontend = rnd() & 1; g_MissionTime = frnd(0, 500);
  g_DevastatorLevelState = rnd() % 3 == 0;
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 6 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x300); u8* actor = blk(0x300); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars; actor_at = (u32)actor;
  fill_actor(actor);
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  unitv((f32*)(vars + 0xc)); unitv((f32*)(vars + 0x18));
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x200); *(u32*)(vars + 0x38) = (u32)ai; *(u16*)(ai + 0x198) = rnd() % 0x7ff; ai[0x112] = rnd() & 1;
  *(f32*)(vars + 0x3c) = frnd(0.5f, 20); *(f32*)(vars + 0x40) = frnd(0.1f, 3); *(f32*)(vars + 0x44) = frnd(0.1f, 3);
  for (int i = 0x4c; i < 0x54; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  vars[0xd9] = rnd() % 4 == 0;
  for (int i = 0; i < 4; i++) *(s32*)(vars + 0xe8 + 4 * i) = rnd() % 5 == 0 ? 0 : rnd() % 4 == 0 ? -(s32)(rnd() % 20) : 1 + rnd() % 300;
  vars[0xf8] = rnd() & 1;
  for (int i = 0; i < 4; i++) { *(u16*)(vars + 0xfc + 2 * i) = rid(); *(u16*)(vars + 0x104 + 2 * i) = rid(); *(u16*)(vars + 0x10c + 2 * i) = rid(); *(u16*)(vars + 0x114 + 2 * i) = rid(); *(u16*)(vars + 0x11c + 2 * i) = rid(); }
  *(s32*)(vars + 0x124) = rnd() % 3 == 0 ? 0x14 : rnd() % 0x18;
  vars[0x1b0] = rnd() % 3 ? rnd() & 1 : 2; vars[0x1b1] = rnd() % 3 ? rnd() & 1 : 2;
  *(s16*)(vars + 0x1b2) = rnd() % 10 == 0 ? 5 : rnd() % 5;
  *(s16*)(vars + 0x1b4) = rnd() % 8 == 0 ? 0x20 : rnd() % 12;
  for (int i = 0; i < 0x20; i++) *(u16*)(vars + 0x1b6 + 2 * i) = rid();
  *(u16*)(vars + 0x1f6) = rid();
  for (int i = 0; i < 12; i++) *(f32*)(vars + 0x1f8 + i * 4) = frnd(-100, 100);
  vars[0x2bc] = rnd() % 3 ? rnd() % 4 : 0xff;
  // UpdateState / DebrisFall / Tilt inputs (our C in both runs, but they read these)
  *(s16*)(vars + 0xfa) = rnd() % 5; { static const u8 m2[] = {3, 5, 6, 9, 10, 12}; vars[0xf9] = *(s16*)(vars + 0xfa) == 2 ? m2[rnd() % 6] : rnd() % 16; }
  vars[0xd8] = rnd() % 4;
  *(f32*)(vars + 0x60) = frnd(-1, 1); *(f32*)(vars + 0x64) = frnd(0.1f, 2); *(f32*)(vars + 0x68) = frnd(1, 40); *(f32*)(vars + 0x6c) = frnd(0, 1);
  for (int q = 0x70; q <= 0x80; q += 0x10) { f32* p = (f32*)(vars + q); do { for (int i = 0; i < 4; i++) p[i] = frnd(-1, 1); } while (p[0]*p[0]+p[1]*p[1]+p[2]*p[2]+p[3]*p[3] < 0.1f); f32 l = sqrtf(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]+p[3]*p[3]); for (int i = 0; i < 4; i++) p[i] /= l; }
  for (int i = 0xa8; i < 0xd8; i += 4) *(f32*)(vars + i) = frnd(-30, 30);
  *(f32*)(vars + 0x54) = frnd(0, 6); *(f32*)(vars + 0x58) = frnd(0, 6); *(s16*)(vars + 0xa4) = rnd() % 5;
  *(s16*)(vars + 0xae) = rnd() % 8 - 2; *(f32*)(vars + 0x94) = frnd(0.1f, 3); *(f32*)(vars + 0x8c) = frnd(-60, 60);
  for (int i = 0x94; i < 0xa0; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  *(f32*)(vars + 0x2b8) = frnd(-0.1f, 1);
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = (u8*)actor_at;
  static const s16 msgs[] = {1, 1, 2, 3, 3, 3, 3, 3, 3, 4, 4, 5, 5, 5, 5, 5, 5, 7, 9, 9, 9, 9, 9, 0xf, 0xf, 0xf, 0xf, 0, 6, 8};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: { u8* a = blk(0x300); fill_actor(a); obj->data = 0; obj->flags |= 0; data = a;
      iterleft = rnd() % 9 == 0 ? 20 + rnd() % 25 : rnd() % 7; allmatch = rnd() % 16 == 0; if (allmatch) iterleft = 40 + rnd() % 12; break; }
    case 3: dt = rnd() % 5 == 0 ? frnd(0.5f, 3) : frnd(0.001f, 0.2f); data = &dt;
      if (rnd() % 3 == 0) *(s16*)(vars + 0x1b2) = 1;
      break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { u8* h = blk(0x40); *(u16*)h = rid(); *(u16*)(h + 6) = rnd() % 4 == 0 ? rnd() % 400 : rnd() % 60;
      if (rnd() % 5) { u8* rec = blk(0x60); for (int i = 0; i < 0x20; i += 4) *(f32*)(rec + i) = frnd(-50, 50); *(const char**)(rec + 0x24) = rnd() % 6 ? secnames[rnd() % 11] : 0; *(u32*)(h + 8) = (u32)rec; }
      else *(u32*)(h + 8) = 0;
      if (rnd() % 2) { for (int i = 0; i < 4; i++) *(s32*)(vars + 0xe8 + 4 * i) = 1 + rnd() % 20; *(s16*)(vars + 0x1b2) = rnd() % 3; if (rnd() % 3) vars[0xf8] = 0; }
      data = h; break; }
    case 9: { u8* d = blk(0x30); static const u8 kinds[] = {1, 1, 0xf, 0xf, 0xf, 0xf, 0x10, 0}; d[0x18] = kinds[rnd() % 8];
      *(u32*)d = rnd(); *(u32*)(d + 4) = rnd(); d[8] = rnd(); d[9] = rnd(); d[0xa] = rnd();
      if (d[0x18] == 0xf) { *(u16*)d = rnd() % 3 ? (rnd() % 2 ? *(u16*)(vars + 0x1b6 + 2 * (rnd() % 12)) : *(u16*)(vars + 0x104 + 2 * (rnd() % 4))) : rnd() % 0x7ff; *(s16*)(d + 2) = rnd() % 8 == 0 ? 3 : rnd() % 3; }
      data = d; break; }
    case 0xf: { u8* d = blk(0x30); *(u16*)d = rnd() % 4 == 0 ? rnd() % 0x7ff : *(u16*)(vars + 0x11c + 2 * (rnd() % 4)); for (int i = 4; i < 0x10; i += 4) *(f32*)(d + i) = frnd(-50, 50); data = d; break; }
    default: data = blk(0x40);
  }
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Devastator_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x4b8fa2)(obj, msg, data);
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = sizeof FM / sizeof *FM; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
  int runs = c > 1 ? atoi(v[1]) : 1000; u32 first = c > 2 ? atoi(v[2]) : 1; int bad = 0; long calls = 0;
  Snap s0 = snap(); u32 sigs[4096]; int nsig = 0; int mcount[16] = {0};
  for (int it = 0; it < runs; it++) { u32 seed = first + it;
    restore(s0); build(seed); Snap pre = snap(); u32 rsave = rs;
    s32 r0 = run(0, seed); Snap o = snap(); restore(pre); rs = rsave; s32 r1 = run(1, seed);
    int d = cmp_logs(0), m = cmpmem(o, 4, 0);
    u32 sig = NL[0]; for (int i = 0; i < NL[0]; i++) sig = sig * 31 + LG[0][i].spec; int k; for (k = 0; k < nsig; k++) if (sigs[k] == sig) break; if (k == nsig && nsig < 4096) sigs[nsig++] = sig;
    calls += NL[0];
    if (d || m || r0 != r1) { bad++; printf("seed %u: logs %s, mem diffs %d, ret %d/%d (vars %08x obj %08x)\n", seed, d ? "DIFFER" : "equal", m, r0, r1, vars_at, obj_at);
      if (bad <= 5) { cmp_logs(1); cmpmem(o, 4, 8); } }
    free(o.g); free(o.a); free(pre.g); free(pre.a); }
  printf("%d runs, %d with differences, %ld stub calls, %d distinct call paths\n", runs, bad, calls, nsig);
  return bad != 0;
}
