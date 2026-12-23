// Direct test of the Devastator helpers (original code at its address against our C, same state, no handler). Args: [runs [first seed]]
#include "stub.h"
#include <stdio.h>
#include "Objects/WorldDevastator.c"
#include "thunks_dev_h.inc"
static int dev_sprintf(char* dst, const char* fmt, int v) { char* d = dst; const char* f = fmt; while (*f) { if (f[0] == '%' && f[1] == 'd') { d += sprintf(d, "%d", v); f += 2; } else *d++ = *f++; } *d = 0; return d - dst; }
static Spec SP[] = {
#include "specs_dev_h.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(u32*)i = (u32)d; *(u32*)(i + 0x18) = (u32)blk(0x20); return (u32)i; }
static u32 ov_locator(Spec* s, u32* av) { f32* o = (f32*)av[3]; if (o) { for (int i = 0; i < 3; i++) o[i] = frnd(-50, 50); for (int i = 3; i < 9; i++) o[i] = frnd(-1, 1); } return rnd() & 1; }
static u32 ov_look(Spec* s, u32* av) { return rnd() % 3 != 0; }
static u32 ov_pframe(Spec* s, u32* av) { f32* f = blk(0x30); for (int i = 0; i < 3; i++) f[i] = frnd(-60, 60); return (u32)f; }
static u32 ov_tframe(Spec* s, u32* av) { f32* f = blk(0x30); for (int i = 0; i < 12; i++) f[i] = frnd(-60, 60); return (u32)f; }
static double ov_height(Spec* s, u32* av) { return rnd() % 4 == 0 ? frnd(-200, 200) : frnd(-5, 5); }
static u32 ov_surf(Spec* s, u32* av) { return rnd() & 1; }
static u32 ov_health(Spec* s, u32* av) { return rnd() % 5 == 0 ? 0 : rnd() % 900 - 100; }
static u32 ov_id(Spec* s, u32* av) { return rnd() % 3 == 0 ? 0xffff : rnd() % 0x7ff; }
static u32 ov_health2(Spec* s, u32* av) { return rnd() % 4 == 0 ? (u32)-(s32)(rnd() % 5) : rnd() % 50; }
static int iterleft;
static const char* const gnames[] = {"spt1", "spt2", "btm1", "sdh1", "tpt1", "btg1", "btg2", "xyz", "sp", "bt", "spx", "bth", "sdx", "tpx", "btz", "tpt", "shldx", "sph"};
static int allmatch;
static void put_name(char* it) { memset(it, 0, 6); strcpy(it, gnames[rnd() % (allmatch ? 7 : sizeof gnames / sizeof *gnames)]); }
static u32 ov_iterfirst(Spec* s, u32* av) { if (iterleft-- > 0) { put_name((char*)av[1]); return 1; } return 0; }
static u32 ov_iternext(Spec* s, u32* av) { if (iterleft-- > 0) { put_name((char*)av[0]); return 1; } return 0; }
static u32 ov_create(Spec* s, u32* av) { return rnd() % 7 == 0 ? 0xffff : 0x100 + rnd() % 0x600; }
static u32 ov_actor(Spec* s, u32* av) { return rnd() % 8 == 0 ? 0 : (u32)blk(0x100); }
static Ov OV[] = {
  {"Obj_Create", 0, ov_create}, {"Attach_CreateRelative", 0, ov_create}, {"Actor_Find", 0, ov_actor}, {"Model_LocatorIterFirst", 0, ov_iterfirst}, {"Model_LocatorIterNext", 0, ov_iternext},
  {"_rand", 0, ov_rand}, {"Model_CreateInst", 0, ov_inst}, {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Obj_GetFrame", 0, ov_tframe}, {"Ai_GetHealth", 0, ov_health2}, {"Ai_SubHealth", 0, ov_small}, {"Model_GetLocator", 0, ov_locator}, {"AiMove_Lookahead", 0, ov_look}, {"Player_GetFrame", 0, ov_pframe}, {"Ai_GetTargetFrame", 2, ov_tframe},
  {"World_GetHeight", 0, 0, ov_height}, {"World_GetSurfaceType", 0, ov_surf}, {"Ai_InitHealth", 0, ov_health}, {"Ai_FireWeapon", 0, ov_listins}, {"Ai_GetTargetId", 0, ov_id},
  {"Sfx_GetObjectFace", 14}, {"AiMove_SteerToward", 8}, {"Ai_HasTarget", 0, ov_bool}, {"Ai_TargetInRange", 0, ov_bool}, {"Particle_CreateEmitter", 0, ov_listins},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
#define FMN(n, a) {(void*)Devastator_##n, a}
static FnMap FM[] = {FMN(AimGun_A, 0x4be329), FMN(AimGun_B, 0x4be4dc), FMN(AimGun_C, 0x4be68f), FMN(AimGun_D, 0x4be7a7), FMN(AimGun_E, 0x4be8a4), FMN(DebrisHandler, 0x4bc353), FMN(OnTurretAiReset, 0x4bf9a0), FMN(VortexHandler, 0x4bf9f8), FMN(ShieldGenHandler, 0x4bf142), {(void*)Shield_FxHandler, 0x4a7327}, {(void*)Devastator_TurretHandler, 0x4bc67c}};
static u32 vars_at, obj_at, actor_at;
static void unitv(f32* v) { do { for (int i = 0; i < 3; i++) v[i] = frnd(-1, 1); } while (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < 0.05f); f32 l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); for (int i = 0; i < 3; i++) v[i] /= l; }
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

typedef struct { const char* name; u32 orig; void* ours; int kind; } Helper;
#define HP(n, a, k) {#n, a, (void*)Devastator_##n, k}
// kind: 0 void(obj), 1 s32(obj), 2 s32(obj, which), 3 void(vars), 4 void(vars, dt), 5 void(obj, a, b)
static Helper H[] = {
  HP(DebrisHandler, 0x4bc353, 6), HP(VortexHandler, 0x4bf9f8, 7), HP(ShieldGenHandler, 0x4bf142, 8), HP(UpdateState, 0x4bae1b, 4), HP(UpdateVacuumPull, 0x4bad35, 3), HP(UpdateTilt, 0x4bbb40, 4), HP(UpdateDebrisFall, 0x4bb603, 4), HP(SpawnEffects_A, 0x4bb82d, 3), HP(SpawnEffects_B, 0x4bb9dc, 3),
  HP(SpawnEffects_C, 0x4bbca5, 3), HP(OnAiReset_A, 0x4ba556, 0), HP(OnAiReset_B, 0x4bdf56, 0), HP(AimGun_A, 0x4be329, 1), HP(AimGun_B, 0x4be4dc, 1), HP(AimGun_C, 0x4be68f, 2),
  HP(AimGun_D, 0x4be7a7, 2), HP(AimGun_E, 0x4be8a4, 1), HP(UpdateMove, 0x4beb1d, 4), HP(OnTurretAiReset, 0x4bf9a0, 5),
  HP(SplitDebris, 0x4b8b6c, 9), HP(UpdateGroundTargets, 0x4ba75e, 10),
};
#define NH ((int)(sizeof H / sizeof *H))
static __attribute__((noinline)) void scrub(void) { volatile u8 pad[8192]; for (int i = 0; i < 8192; i++) pad[i] = 0; }
static s32 callh(Helper* h, int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at;
  void* fn = which ? h->ours : (void*)h->orig;
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  static f32 dt; u32 sr = rs; scrub();
  switch (h->kind) {
    case 0: ((void(__cdecl*)(GameObj*))fn)(obj); return 0;
    case 1: return ((s32(__cdecl*)(GameObj*))fn)(obj);
    case 2: return ((s32(__cdecl*)(GameObj*, s32))fn)(obj, sr & 1 ? 2 : (sr >> 1) & 1);
    case 3: ((void(__cdecl*)(void*))fn)(vars); return 0;
    case 4: dt = sr % 5 == 0 ? frnd(0.5f, 3) : frnd(0.001f, 0.3f); ((void(__cdecl*)(void*, f32))fn)(vars, dt); return 0;
    case 5: ((void(__cdecl*)(GameObj*, s32, s32))fn)(obj, 0, (s32)blk(0x80)); return 0;
    case 9: ((void(__cdecl*)(void*, void*))fn)(vars, (void*)ov_inst(0, 0)); return 0;
    case 10: { u8* actor = *(u8**)(vars + 0x34); for (int k = 0; k < 5; k++) *(s32*)(actor + 0xe4 + 4 * k) = 0x100 + 8 * k + (sr & 3) * 0; iterleft = (sr >> 3) % 9 == 0 ? 20 + (sr >> 8) % 25 : (sr >> 3) % 7; allmatch = (sr >> 12) % 16 == 0; if (allmatch) iterleft = 40 + (sr >> 16) % 12;
      ((void(__cdecl*)(void*))fn)(vars); return 0; }
    case 6: { // DebrisHandler: messages 1, 2, 4 and a few others
      static const s16 ms[] = {1, 2, 4, 4, 3, 5};
      s16 m = ms[sr % 6]; u8* em = blk(0x100); u8* pa = blk(0x40); u32* d = (u32*)blk(0x20);
      for (int i = 0; i < 0x80; i += 4) *(f32*)(em + i) = frnd(-50, 50);
      *(u16*)(em + 0x70) = rnd() % 4 == 0 ? 0 : rnd(); *(u16*)(em + 0x72) = rnd() % 4 == 0 ? 0 : rnd();
      for (int i = 0; i < 0x20; i += 4) *(f32*)(pa + i) = frnd(-5, 5);
      if (rnd() % 4 == 0) *(f32*)(pa + 0x1c) = 0; else if (rnd() % 12 == 0) { u32 q = 0x7fc00000; memcpy(pa + 0x1c, &q, 4); }
      d[0] = (u32)em; d[1] = (u32)pa; *(f32*)&d[2] = rnd() % 5 == 0 ? 0.0f : f_or_nan(frnd(-2, 8), 20); d[3] = (u32)blk(0x20); *(u32*)d[3] = (u32)blk(0x20);
      if (m == 4 && rnd() % 3) { u32 keepi = *(u32*)(vars + 0x30), keepa = *(u32*)(vars + 0x34); memset(vars, 0, 0x60); *(u32*)(vars + 0x30) = keepi; unitv((f32*)(vars + 0xc)); unitv((f32*)(vars + 0x18)); unitv((f32*)(vars + 0x3c)); *(f32*)(vars + 0x34) = frnd(-1, 2); *(f32*)(vars + 0x38) = frnd(-1, 1); *(f32*)(vars + 0x48) = frnd(-5, 5); (void)keepa; }
      return ((s32(__cdecl*)(GameObj*, s32, void*))fn)(obj, m, d); }
    case 8: { // ShieldGenHandler: creation data 0x48 bytes, hit record, draw data
      static const s16 ms[] = {1, 1, 2, 3, 3, 3, 4, 5, 5, 5, 7, 6};
      s16 m = ms[sr % 12]; u8* d = blk(0x80); for (int i = 0; i < 0x48; i += 4) *(f32*)(d + i) = frnd(-5, 5);
      *(f32*)(d + 0x30) = frnd(0.3f, 3); *(u16*)(d + 0x44) = rnd() % 0x7ff;
      if (m == 4) { u32* view = (u32*)blk(0x20); *(u32*)d = (u32)view; }
      if (m == 5) { *(u16*)d = rnd() % 3 ? rnd() % 0x7ff : 0xffff; *(u16*)(d + 4) = rnd() % 2 ? 7 : rnd() % 7; *(u16*)(d + 6) = rnd() % 100; }
      if (m != 1) { memset(vars, 0, 0x100); for (int i = 0; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-30, 30); unitv((f32*)(vars + 0xc)); unitv((f32*)(vars + 0x18));
        *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)blk(0x20); *(f32*)(vars + 0x38) = frnd(0.3f, 3); *(f32*)(vars + 0x3c) = frnd(0.3f, 3);
        for (int i = 0x40; i < 0x70; i += 4) *(f32*)(vars + i) = frnd(-3, 3);
        *(u16*)(vars + 0x70) = rnd() % 0x7ff; *(u16*)(vars + 0x78) = rnd() % 0x7ff; *(u16*)(vars + 0x7a) = rnd() % 0x7ff; *(s16*)(vars + 0x7c) = rnd() % 3 == 0 ? rnd() % 3 : 1 - (rnd() & 1);
        *(u8*)(vars + 0xc4) = rnd() % 4 ? rnd() & 1 : 2; obj->frame = vars; obj->inst = *(void**)(vars + 0x30); }
      return ((s32(__cdecl*)(GameObj*, s32, void*))fn)(obj, m, d); }
    case 7: { // VortexHandler: every message; the creation data is 0x44 bytes
      static const s16 ms[] = {1, 2, 3, 3, 3, 4, 5, 9, 9, 6};
      s16 m = ms[sr % 10]; u8* d = blk(0x80); for (int i = 0; i < 0x30; i += 4) *(f32*)(d + i) = frnd(-5, 5);
      *(f32*)(d + 0x30) = frnd(0.3f, 3); *(f32*)(d + 0x34) = frnd(0.3f, 3); *(f32*)(d + 0x38) = frnd(0.3f, 3);
      *(u16*)(d + 0x3c) = rnd() % 0x7ff; *(u16*)(d + 0x3e) = rnd() % 8 - 1; *(u32*)(d + 0x40) = (u32)ov_inst(0, 0);
      if (m == 3) { *(f32*)d = rnd() % 4 ? frnd(0.01f, 0.4f) : frnd(0.5f, 2); }
      if (m == 4) { u32* view = (u32*)blk(0x20); *(u32*)d = (u32)view; *view = rnd() & 1 ? (u32)blk(0x40) : 0; }
      if (m == 5) { *(u16*)d = rnd() % 3 ? rnd() % 0x7ff : 0xffff; *(u32*)(d + 8) = rnd() & 1 ? (u32)blk(0x20) : 0; }
      if (m == 9) { static const u8 kinds[] = {0x10, 0x10, 0xf, 0x11, 0x20, 0}; d[0x18] = kinds[rnd() % 6]; }
      if (m != 1) { memset(vars, 0, 0xa0); for (int i = 0; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-30, 30); unitv((f32*)(vars + 0xc)); unitv((f32*)(vars + 0x18));
        *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(f32*)(vars + 0x34) = frnd(0.3f, 3); *(f32*)(vars + 0x38) = 1; *(f32*)(vars + 0x3c) = rnd() % 3 ? frnd(-1, 4) : frnd(0, 0.4f); *(f32*)(vars + 0x40) = 1;
        *(f32*)(vars + 0x48) = rnd() % 8 ? frnd(0, 360) : frnd(-400, 800); *(u16*)(vars + 0x4c) = rnd() % 0x7ff; *(s16*)(vars + 0x52) = rnd() % 8 - 1; *(u8*)(vars + 0x98) = rnd() % 4 != 0 ? 1 : rnd() % 3; *(u8*)(vars + 0x99) = rnd() & 1; *(u16*)(vars + 0x9a) = rnd() % 3 ? rnd() % 0x7ff : 0xffff; *(u32*)(vars + 0x9c) = (u32)ov_inst(0, 0); obj->frame = vars; obj->inst = *(void**)(vars + 0x30); }
      return ((s32(__cdecl*)(GameObj*, s32, void*))fn)(obj, m, d); }
  }
  return 0;
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = sizeof FM / sizeof *FM; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
  int runs = c > 1 ? atoi(v[1]) : 1000; u32 first = c > 2 ? atoi(v[2]) : 1; long calls = 0; int total = 0;
  Snap s0 = snap();
  for (int hi = 0; hi < NH; hi++) { if (getenv("HSEL") && !strstr(H[hi].name, getenv("HSEL"))) continue; int bad = 0; u32 sigs[512]; int nsig = 0;
    for (int it = 0; it < runs; it++) { u32 seed = first + it;
      restore(s0); build(seed); if (H[hi].kind >= 6) { g_InFrontend = rnd() & 1; g_MissionTime = frnd(0, 500); } Snap pre = snap(); u32 rsave = rs;
      s32 r0 = callh(&H[hi], 0, seed); Snap o = snap(); restore(pre); rs = rsave; s32 r1 = callh(&H[hi], 1, seed);
      int d = cmp_logs(0), m = cmpmem(o, 4, 0);
      u32 sig = NL[0]; for (int i = 0; i < NL[0]; i++) sig = sig * 31 + LG[0][i].spec; int k; for (k = 0; k < nsig; k++) if (sigs[k] == sig) break; if (k == nsig && nsig < 512) sigs[nsig++] = sig;
      calls += NL[0];
      if (d || m || (H[hi].kind != 3 && H[hi].kind != 4 && H[hi].kind != 0 && H[hi].kind != 5 && H[hi].kind != 9 && H[hi].kind != 10 && r0 != r1)) { bad++; if (bad <= 3) { printf("[vars %x actor %x obj %x] ", vars_at, actor_at, obj_at); printf("%s seed %u: logs %s, mem diffs %d, ret %d/%d\n", H[hi].name, seed, d ? "DIFFER" : "equal", m, r0, r1); cmp_logs(1); cmpmem(o, 4, 8); } }
      free(o.g); free(o.a); free(pre.g); free(pre.a); }
    printf("%-20s %d runs, %d with differences, %d distinct call paths\n", H[hi].name, runs, bad, nsig); total += bad; fflush(stdout); }
  return total != 0;
}
