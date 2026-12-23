// Atat_Handler (0x48D0B2) against the original. Args: [runs [first seed]]
#include "stub.h"
#include "Objects/ATAT.c"
#include "thunks_atat.inc"
static Spec SP[] = {
#include "specs_atat.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 want_player; static int hitgood;      // hit message that leaves the walker alive (reaches the kill code)
static u32 ov_modeg(Spec* s, u32* av) { return rnd() % 2 ? 1 : rnd() % 4; }
static u32 ov_smallg(Spec* s, u32* av) { return hitgood ? 1 + rnd() % 3 : rnd() % 7 - 2; }
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; *(u32*)(i + 0x18) = (u32)blk(0x20); return (u32)i; }
static u8* mkinfo(void) { u8* i = blk(0x90); *(u32*)(i + 0x4c) = rnd() % 16; return i; }
static u32 ov_findnode(Spec* s, u32* av) { u8* n = blk(0x100); *(u32*)av[2] = (u32)mkinfo(); return rnd() % 14 == 0 ? 0 : (u32)n; }
static u32 ov_find(Spec* s, u32* av) { return rnd() % 8 == 0 ? 0 : (u32)blk(0x200); }
static u32 ov_health(Spec* s, u32* av) { if (hitgood) return 1 + rnd() % 3; return rnd() % 5 == 0 ? 0 : rnd() % 7 - 2; }
static u32 ov_anim(Spec* s, u32* av) { return rnd() % 14 == 0 ? 0 : (u32)blk(0x20); }
static u32 ov_handle(Spec* s, u32* av) { return rnd() % 14 == 0 ? 0 : 1 + rnd() % 0x7ff; }
static u32 ov_listnext(Spec* s, u32* av) { return rnd() % 3 == 0 ? 0xffff : rnd() % 0x7ff; }
static u32 ov_subhealth(Spec* s, u32* av) { return rnd() % 3 == 0 ? 0 : rnd() % 700 - 100; }
static u32 ov_locator(Spec* s, u32* av) { f32* o = (f32*)av[3]; if (o) for (int i = 0; i < 9; i++) o[i] = frnd(-50, 50); return rnd() & 1; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_health}, {"Ai_SubHealth", 0, ov_smallg}, {"Ai_GetMode", 0, ov_modeg}, {"L3d_IsNearViewer", 0, ov_bool},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Actor_Find", 0, ov_find}, {"Model_FindNode", 0, ov_findnode},
  {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Sfx_GetObjectFace", 14}, {"Model_IsVisible", 0, ov_bool}, {"World_LineOfSight", 0, ov_bool}, {"Shadow_Create", 0, ov_block},
  {"AnimSystem_Load", 0, ov_anim}, {"asys_Create", 0, ov_handle}, {"asys_EnableTrack", 0, ov_handle}, {"Obj_GetFrame", 0, ov_frame}, {"List_First", 0, ov_listnext}, {"List_Next", 0, ov_listnext},
  {"AiMove_GunAimSpeed", 8, ov_bool}, {"Ai_GetTargetFrame", 2}, {"AiMove_SteerToward", 8}, {"Ai_HasTarget", 0, ov_bool}, {"Ai_TargetInRange", 0, ov_bool}, {"Ai_FireWeapon", 0, ov_listins}, {"Ai_GetTargetId", 0, ov_listins},
  {"Ai_TargetInPlayerRange", 0, ov_bool}, {"Attach_CreateAtLocator", 0, ov_listins}, {"Ai_InitHealth", 0, ov_smallg}, {"Ai_ForwardHit", 0, ov_bool}, {"Model_GetLocator", 0, ov_locator},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Atat_OnAiReset, 0x48ee89}, {(void*)Atat_AimGun, 0x48f280}};
static u32 vars_at, obj_at, alt_at, actor_at;
static const char* names[] = {"path", "-", "x"};
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_CurrentLevelId = rnd() % 20; *(u8*)0x7041cf = rnd() & 1; *(u32*)0x704d38 = rnd();
  *(u32*)0x705004 = (u32)blk(0x100);
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 6 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x200); u8* actor = blk(0x300); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars; actor_at = (u32)actor;
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  *(u32*)(actor + 0x4c) = (rnd() % 3 == 0 ? 0x40000000 : 0) | (rnd() % 3 == 0 ? 0x80000000 : 0) | (rnd() & 0xff);
  for (int i = 0x6c; i < 0x88; i += 4) *(s32*)(actor + i) = rnd() % 4 == 0 ? 0 : rnd() % 9 - 2;
  *(u32*)(actor + 0x88) = rnd() & 1; *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, names[rnd() % 3]);
  *(f32*)(actor + 0x90) = rnd() % 10 == 0 ? 0.0f : frnd(0.1f, 4); *(u32*)(actor + 0x94) = rnd() % 3; *(u32*)(actor + 0x98) = rnd() % 3; *(f32*)(actor + 0x9c) = frnd(0, 1);
  *(u32*)(actor + 0xa0) = rnd() % 4 == 0 ? 2 : rnd() & 1; *(u32*)(actor + 0xa4) = rnd() % 3 == 0; *(u32*)(actor + 0xa8) = rnd() % 5; *(u32*)(actor + 0xac) = rnd() % 5;
  *(f32*)(actor + 0xdc) = rnd() % 4 == 0 ? 0.0f : rnd() % 6 == 0 ? 1.0f : rnd() % 6 == 0 ? frnd(-3, 0) : rnd() % 5 == 0 ? frnd(1, 300) : frnd(0, 1);
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x200); *(u32*)(vars + 0x38) = (u32)ai;
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  for (int i = 0xc; i < 0x24; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  for (int i = 0x3c; i < 0x44; i += 4) *(u32*)(vars + i) = (u32)blk(0x100);
  for (int i = 0x44; i < 0x4c; i += 4) *(u32*)(vars + i) = (u32)mkinfo();
  *(u32*)(vars + 0x4c) = rnd() % 4 ? (u32)blk(0x40) : 0;
  *(f32*)(vars + 0x50) = frnd(0.1f, 9); *(f32*)(vars + 0x54) = frnd(0.1f, 2);
  *(f32*)(vars + 0x58) = frnd(-30, 30); *(f32*)(vars + 0x5c) = frnd(-40, 40);
  for (int i = 0x60; i < 0x6c; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  vars[0x6c] = rnd() % 3 == 0; vars[0x6d] = rnd() % 8 == 0 ? 4 : rnd() % 4; vars[0x6e] = rnd() % 4; vars[0x6f] = rnd() % 3 == 0;
  *(u32*)(vars + 0x70) = rnd() % 8 ? (u32)blk(0x20) : 0; *(u32*)(vars + 0x74) = (u32)blk(0x20);
  *(s32*)(vars + 0x78) = rnd() % 10 ? 1 + rnd() % 0x7ff : 0; *(s32*)(vars + 0x7c) = 1 + rnd() % 0x7ff;
  { f32 ph[] = {0.1f, 0.41f, 0.43f, 0.67f, 0.69f, 0.74f, 0.76f, 0.91f, 0.93f, 0.99f, 1.5f, 0.2f}; *(f32*)(vars + 0x80) = rnd() % 3 ? ph[rnd() % 12] : frnd(0, 1.2f); }
  *(f32*)(vars + 0x84) = rnd() % 4 == 0 ? frnd(1, 4) : frnd(0.2f, 1.1f); *(f32*)(vars + 0x88) = frnd(0.05f, 2);
  vars[0x90] = rnd() % 3 == 0; vars[0x91] = rnd() % 3 == 0; vars[0x92] = rnd() & 1; vars[0x93] = rnd() & 1;
  *(f32*)(vars + 0xdc) = frnd(0, 5);
  *(u16*)(vars + 0xe0) = rnd() % 3 ? rnd() % 0x7ff : 0xffff; *(u16*)(vars + 0xe2) = rnd() % 3 ? rnd() % 0x7ff : 0xffff;
  *(s16*)(vars + 0xe4) = rnd() % 4 == 0 ? 0x14 : rnd() % 0x16;
  vars[0xe6] = rnd() % 10 == 0 ? 6 : rnd() % 6; vars[0xe7] = rnd() % 9;
  *(u16*)(vars + 0xe8) = rnd() % 0x7ff; *(u32*)(vars + 0xec) = rnd();
  *(f32*)(vars + 0xf0) = frnd(0, 1); *(f32*)(vars + 0xf4) = frnd(0, 1); *(f32*)(vars + 0xf8) = rnd() % 5 == 0 ? frnd(-1, 0) : frnd(0, 2);
  *(f32*)(vars + 0xfc) = rnd() % 3 == 0 ? 0.0f : rnd() % 5 == 0 ? frnd(-2, 0) : frnd(0, 3);
  if (rnd() % 10 == 0) { static const int nano[] = {0x58, 0x5c, 0x80, 0x84, 0x88, 0xf0, 0xf4, 0xf8, 0xfc, 0x54, 0x50}; *(u32*)(vars + nano[rnd() % 11]) = 0x7fc00000; }
  if (rnd() % 14 == 0) { static const int nana[] = {0x90, 0x9c, 0xdc, 0x28}; *(u32*)(actor + nana[rnd() % 4]) = 0x7fc00000; }
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
  u8* alt = blk(0x20); u8* ap = blk(0x20); u8* appear = blk(0x20); appear[2] = rnd() % 2 ? 3 : 1 + rnd() % 2;
  *(u32*)alt = (u32)names[rnd() % 3]; *(u32*)(alt + 4) = (u32)appear; *(u32*)(alt + 8) = (u32)ap; *(u32*)(alt + 0xc) = (u32)actor; alt_at = (u32)alt;
  if (rnd() % 8 == 0) obj->flags |= 0x20;
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = (u8*)actor_at;
  static const s16 msgs[] = {1, 8, 8, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 5, 5, 5, 5, 5, 7, 9, 9, 9, 9, 9, 9, 0xa, 0, 6};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: data = obj->flags & 0x20 ? (void*)alt_at : actor; break;
    case 8: obj->flags |= 0x20; data = (void*)alt_at; break;
    case 3: dt = rnd() % 5 == 0 ? frnd(0.5f, 3) : frnd(0.001f, 0.2f); data = &dt;
      if (vars[0xe6] == 2 && rnd() % 3 != 0) {          // dying clip: land the phase on one of the sound thresholds
        static const f32 thr[] = {0.42f, 0.68f, 0.75f, 0.92f, 1.0f};
        *(f32*)(vars + 0x80) = thr[rnd() % 5] - dt / *(f32*)(vars + 0x84) + frnd(-0.004f, 0.004f); vars[0x6d] = rnd() % 4;
      }
      break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { ObjHitMsg* h = blk(sizeof *h); h->sourceId = rnd() & 1 ? -1 : rnd() % 100; hitgood = rnd() % 3 == 0; h->shooterId = rnd() % 5; h->type = rnd() % 3 == 0 ? 0xc : 10; h->damage = rnd() % 4 == 0 ? rnd() % 4000 : rnd() % 20;
      { u8* rec = blk(0x40); static const char* parts[] = {"body", "head", "neck", "leg", 0}; *(const char**)(rec + 0x24) = parts[rnd() % 5]; h->pos = rnd() % 5 ? (f32*)rec : 0; } data = h; break; }
    case 9: { u8* d = blk(0x30); d[0x18] = (u8[]){8, 8, 8, 0xc, 0xd, 0xe, 0xe, 0x9, 0xa, 0xb, 1, 0xff, 0x80}[rnd() % 13];
      if (d[0x18] == 8) *(u32*)d = rnd() % 3;
      data = d; break; }
    default: data = blk(0x20);
  }
  if (msg != 5) hitgood = 0;
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Atat_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x48d0b2)(obj, msg, data);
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
