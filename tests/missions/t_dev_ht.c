// Devastator_TurretHandler (0x4BC67C) against the original. UpdateTimers / UpdateMove / UpdateFollowLeader run as our C in both runs (t_dev_h
// tests them); every other callee is a logging stub. Args: [runs [first seed]]
#include "stub.h"
#include <stdio.h>
#include "Objects/WorldDevastator.c"
#include "thunks_dev_ht.inc"
static Spec SP[] = {
#include "specs_dev_ht.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(u32*)i = (u32)d; *(u32*)(i + 0x18) = (u32)blk(0x20); return (u32)i; }
static u32 ov_locator(Spec* s, u32* av) { f32* o = (f32*)av[3]; if (o) { for (int i = 0; i < 3; i++) o[i] = frnd(-50, 50); for (int i = 3; i < 9; i++) o[i] = frnd(-1, 1); } return rnd() & 1; }
static u32 ov_pframe(Spec* s, u32* av) { f32* f = blk(0x30); for (int i = 0; i < 3; i++) f[i] = frnd(-60, 60); return (u32)f; }
static u32 ov_tframe(Spec* s, u32* av) { f32* f = blk(0x30); for (int i = 0; i < 12; i++) f[i] = frnd(-60, 60); return (u32)f; }
static double ov_height(Spec* s, u32* av) { return rnd() % 4 == 0 ? frnd(-200, 200) : frnd(-5, 5); }
static u32 ov_surf(Spec* s, u32* av) { return rnd() & 1; }
static u32 ov_health(Spec* s, u32* av) { return rnd() % 5 == 0 ? 0 : rnd() % 900 - 100; }
static u32 ov_id(Spec* s, u32* av) { return rnd() % 3 == 0 ? 0xffff : rnd() % 0x7ff; }
static u32 ov_health2(Spec* s, u32* av) { return rnd() % 4 == 0 ? (u32)-(s32)(rnd() % 5) : rnd() % 50; }
static u8* mkinfo(void) { u8* i = blk(0x90); for (int k = 0x50; k < 0x90; k += 4) *(f32*)(i + k) = frnd(-3, 3); *(u32*)(i + 0x4c) = rnd() % 16; return i; }
static u32 ov_findnode(Spec* s, u32* av) { *(u32*)av[2] = (u32)mkinfo(); return (u32)blk(0x100); }
static u32 ov_aisys(Spec* s, u32* av) { u8* ai = blk(0x200); *(u16*)(ai + 0x198) = rnd() % 0x7ff; ai[0x112] = rnd() & 1; *(u32*)av[0] = (u32)ai; return 1; }
static u32 ov_listins2(Spec* s, u32* av) { return rnd() % 0x7ff; }
static u32 ov_subh(Spec* s, u32* av) { return rnd() % 3 == 0 ? rnd() % 5 : (u32)-(s32)(rnd() % 5); }
void unitv(f32* v);
static u32 ov_hull(Spec* s, u32* av) { f32* f = blk(0x40); for (int i = 0; i < 12; i++) f[i] = frnd(-60, 60); unitv(f + 3); unitv(f + 6); return (u32)f; }
static u32 ov_look(Spec* s, u32* av) { return rnd() % 3 != 0; }
static Ov OV[] = {
  {"AiSys_Create", 0, ov_aisys}, {"Model_FindNode", 0, ov_findnode}, {"Model_CreateInst", 0, ov_inst}, {"Obj_GetFrame", 0, ov_hull}, {"List_Insert", 0, ov_listins2},
  {"Ai_GetHealth", 0, ov_health2}, {"Ai_SubHealth", 0, ov_subh}, {"_rand", 0, ov_rand}, {"Ai_GetTargetFrame", 2, ov_pframe}, {"AiMove_SteerToward", 8},
  {"Ai_HasTarget", 0, ov_bool}, {"Ai_TargetInRange", 0, ov_bool}, {"Ai_TargetInPlayerRange", 0, ov_bool}, {"Model_Draw", 0, ov_bool},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Devastator_OnAiReset_B, 0x4bdf56}};
static u32 vars_at, obj_at, actor_at;
void unitv(f32* v) { do { for (int i = 0; i < 3; i++) v[i] = frnd(-1, 1); } while (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < 0.05f); f32 l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); for (int i = 0; i < 3; i++) v[i] /= l; }
static f32 f_or_nan(f32 f, int nanrate) { if (rnd() % nanrate == 0) { u32 q = 0x7fc00000; memcpy(&f, &q, 4); } return f; }
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_CurrentLevelId = rnd() % 20;
  for (int i = 0; i <= 0x80; i++) { g_ScriptFlags[i] = rnd() & 1; g_GameCounters[i] = rnd() % 12 - 2; }
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 6 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x300); u8* actor = blk(0x200); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars; actor_at = (u32)actor;
  // actor record (hull: tilt, health table +0x6c, cone / range / rate by difficulty; gun: wander cones, tracking, flags)
  for (int i = 0x6c; i < 0xd0; i += 4) { if (rnd() % 3) *(f32*)(actor + i) = frnd(0.1f, 100); }
  for (int i = 0x84; i < 0x98; i += 4) *(f32*)(actor + i) = rnd() % 4 == 0 ? frnd(-1, 0.1f) : frnd(0.1f, 100);
  for (int d = 0; d < 3; d++) *(f32*)(actor + 0x88 + 4 * d) = f_or_nan(rnd() % 4 == 0 ? frnd(-1, 0) : frnd(0.05f, 3), 12);
  *(f32*)(actor + 0xb0) = f_or_nan(rnd() % 4 == 0 ? frnd(-1, 0) : frnd(0.1f, 5), 12);
  *(u32*)(actor + 0xac) = rnd() % 3 != 0 ? rnd() % 2 : 0x3f800000; *(f32*)(actor + 0xb4) = f_or_nan(frnd(-30, 80), 14);
  for (int i = 0; i < 3; i++) { *(f32*)(actor + 0xdc + 4 * i) = frnd(-90, 90); *(f32*)(actor + 0xd8 + 4 * i * 0) = frnd(1, 150); }
  *(u32*)(actor + 0xbc) = rnd() % 3 == 0 ? 0 : 1 + rnd() % 0x40; *(u32*)(actor + 0xc0) = rnd() % 3 == 0 ? 0 : 1 + rnd() % 0x40; *(s32*)(actor + 0xc4) = rnd() % 10 - 2;
  *(u32*)(actor + 0xb8) = rnd();
  if (rnd() % 2) for (int d = 0; d < 3; d++) *(s32*)(actor + 0xb0 + 4 * d) = rnd() % 4 ? (s32)(rnd() % 400) : (s32)(rnd() % 10);   // (the gun layout: shell life ints; else the hull layout: float tilt time)
  *(f32*)(actor + 0xb4) = f_or_nan(frnd(-30, 80), 14);
  *(u32*)(actor + 0xa8) = rnd(); *(f32*)(actor + 0xa8) = frnd(0.1f, 3);
  for (int d = 0; d < 3; d++) *(s32*)(actor + 0xa8 + 4 * d) = 1 + rnd() % 5;
  // vars: body frame, model, actor, AI
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  unitv((f32*)(vars + 0xc)); unitv((f32*)(vars + 0x18));
  if (rnd() % 3 == 0) { f32* up = (f32*)(vars + 0x18); up[0] = frnd(-0.03f, 0.03f); up[1] = 1; up[2] = frnd(-0.03f, 0.03f); f32 l = sqrtf(up[0] * up[0] + 1 + up[2] * up[2]); for (int i = 0; i < 3; i++) up[i] /= l; }
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x200); *(u32*)(vars + 0x38) = (u32)ai; *(u16*)(ai + 0x198) = rnd() % 0x7ff;
  *(f32*)(vars + 0x40) = frnd(0, 3); *(f32*)(vars + 0x44) = frnd(0, 3); *(f32*)(vars + 0x48) = frnd(0, 3);
  for (int i = 0x70; i < 0x80; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  *(f32*)(vars + 0x84) = frnd(0.3f, 3); *(f32*)(vars + 0x8c) = frnd(-60, 60); *(f32*)(vars + 0x90) = frnd(-30, 30);
  for (int i = 0x94; i < 0xa0; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  *(f32*)(vars + 0x94) = f_or_nan(rnd() % 8 == 0 ? 0.0f : frnd(0.1f, 3), 14);
  *(s32*)(vars + 0xa0) = rnd() % 2 ? 1 : 1 + rnd() % 3; *(s16*)(vars + 0xa4) = rnd() % 12 == 0 ? (rnd() & 1 ? 5 : -1) : rnd() % 5;
  *(s16*)(vars + 0xae) = rnd() % 8 - 2;
  *(f32*)(vars + 0xdc) = frnd(-1, 1); *(f32*)(vars + 0xe0) = frnd(1, 150); *(f32*)(vars + 0xe4) = frnd(0, 2);
  for (int i = 0; i < 4; i++) *(u16*)(vars + 0x114 + i * 2) = rnd() % 3 == 0 ? 0xffff : rnd() % 0x7ff;
  *(s16*)(vars + 0x1b4) = rnd() % 10 == 0 ? -1 : rnd() % 9;
  for (int i = 0; i < 12; i++) *(u16*)(vars + 0x1b6 + i * 2) = rnd() % 3 == 0 ? 0xffff : rnd() % 0x7ff;
  for (int i = 0; i < 12; i++) *(f32*)(vars + 0x1f8 + i * 4) = frnd(-100, 100);
  *(f32*)(vars + 0x2b8) = rnd() % 3 == 0 ? frnd(0.034f, 1) : frnd(-0.1f, 0.0334f);
  if (rnd() % 12 == 0) { static const int nano[] = {0x40, 0x44, 0x48, 0x84, 0x8c, 0x90, 0x94, 0xdc, 0xe0, 0xe4, 0x2b8, 0x28}; *(u32*)(vars + nano[rnd() % 12]) = 0x7fc00000; }
  // UpdateState: state, corner mask (only the defined values in state 2), blend, quaternions, corner points
  *(s16*)(vars + 0xfa) = rnd() % 8 == 0 ? 7 : rnd() % 5;
  { static const u8 m2[] = {3, 5, 6, 9, 10, 12}; vars[0xf9] = *(s16*)(vars + 0xfa) == 2 ? m2[rnd() % 6] : rnd() % 16; }
  vars[0xd8] = rnd() % 4; vars[0xd9] = rnd() % 2;
  *(f32*)(vars + 0x60) = rnd() % 3 == 0 ? frnd(0.3f, 0.6f) : frnd(-1, 1); *(f32*)(vars + 0x64) = frnd(0.1f, 2); *(f32*)(vars + 0x68) = frnd(1, 40);
  *(f32*)(vars + 0x6c) = rnd() % 4 == 0 ? frnd(0.9f, 1.2f) : frnd(0, 1);
  for (int q = 0x70; q <= 0x80; q += 0x10) { f32* p = (f32*)(vars + q); do { for (int i = 0; i < 4; i++) p[i] = frnd(-1, 1); } while (p[0]*p[0]+p[1]*p[1]+p[2]*p[2]+p[3]*p[3] < 0.1f); f32 l = sqrtf(p[0]*p[0]+p[1]*p[1]+p[2]*p[2]+p[3]*p[3]); for (int i = 0; i < 4; i++) p[i] /= l; }
  for (int i = 0xa8; i < 0xd8; i += 4) *(f32*)(vars + i) = frnd(-30, 30);
  *(s16*)(vars + 0xae) = rnd() % 8 - 2;
  if (*(s16*)(vars + 0xfa) == 7) *(s16*)(vars + 0xfa) = rnd() % 2 ? -1 : 5;   // (out-of-range states: nothing happens)
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
}

static u16 rid(void) { return rnd() % 3 == 0 ? 0xffff : rnd() % 0x7ff; }
static void tbuild(u32 seed) {
  build(seed); g_InFrontend = rnd() & 1; g_MissionTime = frnd(0, 500);
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = *(u8**)(vars + 0x34);
  *(s16*)(vars + 0xa4) = rnd() % 5; obj->flags = rnd() % 8 == 0 ? 1 : 0;
  *(u16*)(vars + 0xa6) = rnd() % 0x7ff; *(u16*)(vars + 0xa8) = rnd() % 0x7ff; *(u16*)(vars + 0xaa) = rnd() % 0x7ff;
  *(s16*)(vars + 0xac) = rnd() % 4 == 0 ? 2 : rnd() % 2;
  *(f32*)(vars + 0xb0) = rnd() % 3 == 0 ? frnd(-0.1f, 0.03f) : rnd() % 20 == 0 ? 0.0f : frnd(0, 0.07f);
  if (rnd() % 30 == 0) *(u32*)(vars + 0xb0) = 0x7fc00000;
  *(s16*)(vars + 0xb4) = rnd() % 4 == 0 ? 1 : rnd() % 6 - 1;
  *(u16*)(vars + 0xae) = 0; *(u16*)(vars + 0xb6) = 0;   // (small integer stores next to float noise would pass the memory compare as a 1 ulp difference)
  *(f32*)(vars + 0x88) = frnd(0.1f, 6); *(f32*)(vars + 0x84) = frnd(0.1f, 3); *(f32*)(vars + 0x9c) = frnd(-2, 2);
  *(f32*)(vars + 0x8c) = frnd(-90, 90); *(f32*)(vars + 0x90) = frnd(-90, 90);
  for (int i = 0x48; i < 0x54; i += 4) *(u32*)(vars + i) = (u32)mkinfo();
  for (int i = 0x3c; i < 0x48; i += 4) *(u32*)(vars + i) = (u32)blk(0x100);
  for (int i = 0x54; i < 0x84; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  for (int i = 0x64; i < 0x84; i += 4) *(s32*)(actor + i) = rnd() % 3 ? rnd() % 6 : -1;
  *(s32*)(actor + 0x7c) = rnd() % 4; *(s32*)(actor + 0x80) = rnd() % 4;
  if (rnd() % 25 == 0) { static const int nano[] = {0x84, 0x88, 0x8c, 0x90, 0x9c, 0xb0}; *(u32*)(vars + nano[rnd() % 6]) = 0x7fc00000; }
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at;
  static const s16 msgs[] = {1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 7, 0, 6, 8};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: { u8* a = blk(0x80); *(u32*)a = (u32)blk(0x100); for (int i = 0x64; i < 0x84; i += 4) *(s32*)(*(u8**)a + i) = rnd() % 6;
      for (int i = 4; i < 0x30; i += 4) *(f32*)(a + i) = frnd(-30, 30);
      *(f32*)(a + 0x34) = frnd(0.3f, 3); *(u16*)(a + 0x38) = rnd() % 0x7ff; *(s16*)(a + 0x3a) = rnd() % 5; unitv((f32*)(a + 0xc)); unitv((f32*)(a + 0x18)); data = a; break; }
    case 3: dt = rnd() % 5 == 0 ? frnd(0.3f, 3) : frnd(0.001f, 0.2f); data = &dt;
      if (*(s16*)(vars + 0xac) == 1 && rnd() % 2) *(f32*)(vars + 0xb0) = frnd(0, 1) * dt; break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { u8* h = blk(0x40); *(u16*)h = rid(); *(u16*)(h + 6) = rnd() % 20; data = h; break; }
    default: data = blk(0x40);
  }
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Devastator_TurretHandler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x4bc67c)(obj, msg, data);
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = sizeof FM / sizeof *FM; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
  int runs = c > 1 ? atoi(v[1]) : 1000; u32 first = c > 2 ? atoi(v[2]) : 1; int bad = 0; long calls = 0;
  Snap s0 = snap(); u32 sigs[4096]; int nsig = 0; int mcount[16] = {0};
  for (int it = 0; it < runs; it++) { u32 seed = first + it;
    restore(s0); tbuild(seed); Snap pre = snap(); u32 rsave = rs;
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
