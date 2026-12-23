// Turret_Handler (0x49D9A0) against the original. Args: [runs [first seed]]
#include "stub.h"
#include "Objects/GunTurret.c"
#include "thunks_turret.inc"
static Spec SP[] = {
#include "specs_turret.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; return (u32)i; }
static u8* mkinfo(void) { u8* i = blk(0x90); *(u32*)(i + 0x4c) = rnd() % 16; return i; }
static u32 ov_findnode(Spec* s, u32* av) { u8* n = blk(0x100); *(u32*)av[2] = (u32)mkinfo(); return (u32)n; }
static u32 vars_at, obj_at, actor_at;
static u32 ov_tipr(Spec* s, u32* av) { return (u32)(s32)(*(f32*)(vars_at + 0xc) * 1000.0f) & 1; }   // depends on the (temporarily rotated) forward vector
static u32 ov_health(Spec* s, u32* av) { return rnd() % 5 == 0 ? 0 : rnd() % 7 - 2; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_health}, {"Ai_SubHealth", 0, ov_small}, {"L3d_IsNearViewer", 0, ov_bool}, {"Ai_TargetInPlayerRange", 0, ov_tipr},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Model_FindNode", 0, ov_findnode},
  {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"AiMove_GunAimSpeed", 8, ov_bool}, {"Ai_GetTargetFrame", 2}, {"AiMove_SteerToward", 8},
  {"Ai_HasTarget", 0, ov_bool}, {"Ai_TargetInRange", 0, ov_bool}, {"Ai_FireWeapon", 0, ov_listins}, {"Ai_GetTargetId", 0, ov_listins},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Turret_OnAiReset, 0x49efde}, {(void*)Turret_AimGun_A, 0x49f345}, {(void*)Turret_AimGun_B, 0x49f4a4}, {(void*)Turret_AimGun_C, 0x49f557}, {(void*)Turret_AimGun_D, 0x49f97a}};
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_CurrentLevelId = rnd() % 4 == 0 ? 0x11 : rnd() % 20;
  for (int i = 0; i < 8; i++) g_ScriptBytes[i] = rnd() % 4 ? 1 : rnd() % 3;
  *(f32*)0x64c3f0 = frnd(0, 50); *(f32*)0x704268 = frnd(0, 50);
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 6 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x100); u8* actor = blk(0x200); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars; actor_at = (u32)actor;
  *(u16*)actor = (u16[]){0x1e, 0x28, 0x41, 0x42, 0xd, 0x1f, 0x20}[rnd() % 7];
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  for (int i = 0x6c; i < 0x78; i += 4) *(s32*)(actor + i) = rnd() % 3 == 0 ? 0 : rnd() % 9 - 2;
  *(u32*)(actor + 0x8c) = rnd() % 3; *(u32*)(actor + 0x90) = rnd() & 1; *(u32*)(actor + 0x94) = rnd() % 5;
  for (int i = 0xc0; i < 0xe0; i += 4) *(f32*)(actor + i) = frnd(0, 6);
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x200); *(u32*)(vars + 0x38) = (u32)ai;
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  for (int i = 0xc; i < 0x24; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  for (int i = 0x3c; i < 0x48; i += 4) *(u32*)(vars + i) = (u32)blk(0x100);
  for (int i = 0x48; i < 0x54; i += 4) *(u32*)(vars + i) = (u32)mkinfo();
  *(f32*)(vars + 0x54) = frnd(0.1f, 2); *(f32*)(vars + 0x58) = frnd(0.1f, 2); *(f32*)(vars + 0x5c) = frnd(-90, 90); *(f32*)(vars + 0x60) = frnd(-45, 45);
  for (int i = 0x64; i < 0x6c; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  *(s32*)(vars + 0x6c) = rnd() % 6 == 0 ? 0x14 : rnd() % 0x16;
  *(s16*)(vars + 0x70) = rnd() % 5; *(s16*)(vars + 0x72) = rnd() % 8 == 0 ? 4 : rnd() % 4;
  *(f32*)(vars + 0x74) = frnd(0, 1); *(f32*)(vars + 0x78) = frnd(0, 1); *(f32*)(vars + 0x7c) = frnd(0, 1.5f); *(f32*)(vars + 0x80) = frnd(0, 1);
  *(f32*)(vars + 0x84) = rnd() % 3 == 0 ? frnd(-1, 0.05f) : frnd(0, 2); *(s32*)(vars + 0x88) = rnd() % 4;
  *(u16*)(vars + 0xd0) = rnd() % 0x4000; vars[0xd2] = rnd() & 1;
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = (u8*)actor_at;
  static const s16 msgs[] = {1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 5, 5, 5, 7, 9, 9, 9, 0xb, 6, 0};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: data = actor; break;
    case 3: dt = frnd(0.001f, 0.2f); data = &dt; break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { ObjHitMsg* h = blk(sizeof *h); h->sourceId = rnd() & 1 ? -1 : rnd() % 100; h->shooterId = 5; h->type = 10; h->damage = rnd() % 5; h->pos = 0; data = h; break; }
    case 9: { u8* d = blk(0x30); d[0x18] = (u8[]){8, 8, 8, 1, 0, 0xff}[rnd() % 6]; *(u32*)d = rnd() % 3; data = d; break; }
    default: data = blk(0x20);
  }
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Turret_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x49d9a0)(obj, msg, data);
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = 5; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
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
