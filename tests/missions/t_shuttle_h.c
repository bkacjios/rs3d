// Direct test of the Shuttle helpers (original code at its address against our C, same state, no handler). Args: [runs [first seed]]
#include "stub.h"
#include "Objects/Shuttle.c"
#include "thunks_shuttle_h.inc"
static Spec SP[] = {
#include "specs_shuttle_h.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 want_player; static int hitgood;      // hit message that leaves the shuttle alive with mode 0 (reaches the speech code)
static u32 ov_modeg(Spec* s, u32* av) { return rnd() % 2 ? 1 : rnd() % 4; }
static u32 ov_smallg(Spec* s, u32* av) { return hitgood ? 1 + rnd() % 3 : rnd() % 7 - 2; }
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; return (u32)i; }
static u8* mkinfo(void) { u8* i = blk(0x90); *(u32*)(i + 0x4c) = rnd() % 16; return i; }
static u32 ov_findnode(Spec* s, u32* av) { u8* n = blk(0x100); *(u32*)av[2] = (u32)mkinfo(); return rnd() % 14 == 0 ? 0 : (u32)n; }
static u32 ov_find(Spec* s, u32* av) { return rnd() % 8 == 0 ? 0 : (u32)blk(0x200); }
static u32 ov_health(Spec* s, u32* av) { if (hitgood) return 1 + rnd() % 3; return rnd() % 5 == 0 ? 0 : rnd() % 7 - 2; }
static u32 ov_aim(Spec* s, u32* av) { *(f32*)av[3] = frnd(0, 3); return rnd() % 3 != 0; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_health}, {"Ai_SubHealth", 0, ov_smallg}, {"Ai_GetMode", 0, ov_modeg}, {"L3d_IsNearViewer", 0, ov_bool},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Actor_Find", 0, ov_find}, {"Model_FindNode", 0, ov_findnode},
  {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Sfx_BacktrackPos", 4}, {"Model_Draw", 0, ov_bool}, {"Obj_GetFrame", 0, ov_frame},
  {"AiMove_GunAimSpeed", 0, ov_aim}, {"Ai_TargetInPlayerRange", 0, ov_bool}, {"Ai_TargetInCone", 0, ov_bool}, {"Ai_FireWeapon", 0, ov_listins}, {"Ai_FindTargetNear", 0, ov_bool}, {"Ai_ForwardHit", 0, ov_bool},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Shuttle_OnAiReset, 0x4a9295}, {(void*)Shuttle_AimGun_A, 0x4a955e}, {(void*)Shuttle_AimGun_B, 0x4a971f}, {(void*)Shuttle_AimGun_C, 0x4a990e}};
static u32 vars_at, obj_at, alt_at, actor_at;
static const char* names[] = {"path", "-", "x", "+area", "+x"};
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_CurrentLevelId = rnd() % 20; *(u8*)0x7041cf = rnd() & 1;
  *(u32*)0x705004 = (u32)blk(0x100);
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 6 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x200); u8* actor = blk(0x300); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars; actor_at = (u32)actor;
  *(u16*)actor = (u16[]){0x24, 0x2c, 0x48, 0x4d, 0x24, 0x2c, 0x48, 0x4d, 0x25}[rnd() % 9];
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, names[rnd() % 5]);
  for (int i = 0x6c; i < 0x88; i += 4) *(s32*)(actor + i) = rnd() % 3 == 0 ? 0 : rnd() % 9 - 2;
  *(u32*)(actor + 0x88) = rnd() & 1;
  *(f32*)(actor + 0x90) = frnd(0.1f, 4); *(f32*)(actor + 0x9c) = frnd(0, 1); *(u32*)(actor + 0x94) = rnd() % 3; *(u32*)(actor + 0x98) = rnd() % 3;
  *(u32*)(actor + 0xa0) = rnd() % 3 == 0; *(u32*)(actor + 0xa4) = rnd() % 3 == 0; *(u32*)(actor + 0xa8) = rnd() % 3; *(f32*)(actor + 0xac) = frnd(0.1f, 4);
  *(u32*)(actor + 0xb0) = rnd() & 1; *(u32*)(actor + 0xb4) = rnd() & 1; *(u32*)(actor + 0xb8) = rnd() & 1; *(u32*)(actor + 0xbc) = rnd() % 4 == 0 ? 2 : rnd() & 1; *(u32*)(actor + 0xc0) = rnd() & 1;
  *(u32*)(actor + 0xc4) = rnd() % 5; *(u32*)(actor + 0xc8) = rnd() % 5;
  for (int i = 0xe8; i < 0xf4; i += 4) *(f32*)(actor + i) = frnd(1, 300);
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x200); *(u32*)(vars + 0x38) = (u32)ai;
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  for (int i = 0xc; i < 0x24; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  for (int i = 0x3c; i < 0x44; i += 4) *(u32*)(vars + i) = (u32)blk(0x100);
  for (int i = 0x44; i < 0x4c; i += 4) *(u32*)(vars + i) = (u32)mkinfo();
  *(f32*)(vars + 0x4c) = frnd(0.1f, 9); *(f32*)(vars + 0x50) = frnd(0.1f, 2);
  for (int i = 0x54; i < 0x5c; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  *(u16*)(vars + 0x5c) = rnd() & 1;
  *(s16*)(vars + 0x5e) = rnd() % 8 == 0 ? 5 : rnd() % 5;
  *(f32*)(vars + 0x60) = frnd(0, 110); *(f32*)(vars + 0x64) = rnd() % 3 == 0 ? 0.0f : frnd(0, 1); *(f32*)(vars + 0x68) = rnd() % 3 == 0 ? 0.0f : frnd(-1, 1);
  *(s32*)(vars + 0x6c) = rnd() % 4 == 0 ? 0x14 : rnd() % 0x16;
  for (int i = 0x70; i < 0x7c; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  *(f32*)(vars + 0x7c) = frnd(-3, 3);
  vars[0xc4] = rnd() & 1; vars[0xc5] = rnd() % 4; vars[0xc8] = rnd() % 3 == 0 ? 0xff : rnd() % 4;
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
  u8* alt = blk(0x20); u8* ap = blk(0x20); u8* appear = blk(0x20); appear[2] = rnd() % 2 ? 3 : 1 + rnd() % 2;
  *(u32*)alt = (u32)names[rnd() % 5]; *(u32*)(alt + 4) = (u32)appear; *(u32*)(alt + 8) = (u32)ap; *(u32*)(alt + 0xc) = (u32)actor; alt_at = (u32)alt;
  if (rnd() % 8 == 0) obj->flags |= 0x20;
}

typedef struct { const char* name; u32 orig; void* ours; int kind; } Helper;
static Helper H[] = {
  {"OnAiReset", 0x4a9295, (void*)Shuttle_OnAiReset, 0}, {"AimGun_A", 0x4a955e, (void*)Shuttle_AimGun_A, 1}, {"AimGun_B", 0x4a971f, (void*)Shuttle_AimGun_B, 1},
  {"AimGun_C", 0x4a990e, (void*)Shuttle_AimGun_C, 2}, {"PlaySfx_22", 0x4a9a7a, (void*)Shuttle_PlaySfx_22, 3}, {"PlaySfx_4f", 0x4a9ad7, (void*)Shuttle_PlaySfx_4f, 3},
  {"StartLoopSfx_39", 0x4a9b34, (void*)Shuttle_StartLoopSfx_39, 3}, {"PlaySfx_50_A", 0x4a9bb7, (void*)Shuttle_PlaySfx_50_A, 3}, {"PlaySfx_50_B", 0x4a9bef, (void*)Shuttle_PlaySfx_50_B, 3},
  {"UpdateTimers", 0x4a9c27, (void*)Shuttle_UpdateTimers, 4}, {"SpawnEffects", 0x4a9d3f, (void*)Shuttle_SpawnEffects, 5}, {"UpdateDying", 0x4aa13e, (void*)Shuttle_UpdateDying, 4},
};
#define NH ((int)(sizeof H / sizeof *H))
static s32 callh(Helper* h, int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at;
  void* fn = which ? h->ours : (void*)h->orig;
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  static f32 dt; static u32 a0, a1, a2; u32 sr = rs;
  switch (h->kind) {
    case 0: ((void(__cdecl*)(GameObj*))fn)(obj); return 0;
    case 1: return ((s32(__cdecl*)(GameObj*, s32))fn)(obj, sr & 1);
    case 2: return ((s32(__cdecl*)(GameObj*))fn)(obj);
    case 3: ((void(__cdecl*)(void*))fn)(vars); return 0;
    case 4: dt = frnd(0.001f, 0.3f); ((void(__cdecl*)(void*, f32))fn)(vars, dt); return 0;
    case 5: ((void(__cdecl*)(void*, s32, s32, s32))fn)(vars, sr >> 3, sr >> 5, (sr & 4) ? 0xc : (sr >> 9) % 14); return 0;
  }
  return 0;
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = 4; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
  int runs = c > 1 ? atoi(v[1]) : 1000; u32 first = c > 2 ? atoi(v[2]) : 1; long calls = 0; int total = 0;
  Snap s0 = snap();
  for (int hi = 0; hi < NH; hi++) { int bad = 0; u32 sigs[512]; int nsig = 0;
    for (int it = 0; it < runs; it++) { u32 seed = first + it;
      restore(s0); build(seed); hitgood = 0; Snap pre = snap(); u32 rsave = rs;
      s32 r0 = callh(&H[hi], 0, seed); Snap o = snap(); restore(pre); rs = rsave; s32 r1 = callh(&H[hi], 1, seed);
      int d = cmp_logs(0), m = cmpmem(o, 4, 0);
      u32 sig = NL[0]; for (int i = 0; i < NL[0]; i++) sig = sig * 31 + LG[0][i].spec; int k; for (k = 0; k < nsig; k++) if (sigs[k] == sig) break; if (k == nsig && nsig < 512) sigs[nsig++] = sig;
      calls += NL[0];
      if (d || m || r0 != r1) { bad++; if (bad <= 3) { printf("%s seed %u: logs %s, mem diffs %d, ret %d/%d\n", H[hi].name, seed, d ? "DIFFER" : "equal", m, r0, r1); cmp_logs(1); cmpmem(o, 4, 8); } }
      free(o.g); free(o.a); free(pre.g); free(pre.a); }
    printf("%-16s %d runs, %d with differences, %d distinct call paths\n", H[hi].name, runs, bad, nsig); total += bad; fflush(stdout); }
  return total != 0;
}
