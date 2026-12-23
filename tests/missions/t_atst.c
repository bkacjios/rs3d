// Atst_Handler (0x4906CF) against the original. Args: [runs [first seed]]
#include "stub.h"
#include "Objects/ATST.c"
#include "thunks_atst.inc"
static Spec SP[] = {
#include "specs_atst.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 want_player; static int hitgood;      // hit message that leaves the walker alive with mode 0 (reaches the speech code)
static u32 ov_modeg(Spec* s, u32* av) { return rnd() % 2 ? 1 : rnd() % 4; }
static u32 ov_smallg(Spec* s, u32* av) { return hitgood ? 1 + rnd() % 3 : rnd() % 7 - 2; }
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; return (u32)i; }
static u8* mkinfo(void) { u8* i = blk(0x90); *(u32*)(i + 0x4c) = rnd() % 16; return i; }
static u32 ov_findnode(Spec* s, u32* av) { u8* n = blk(0x100); *(u32*)av[2] = (u32)mkinfo(); return rnd() % 14 == 0 ? 0 : (u32)n; }
static u32 ov_player(Spec* s, u32* av) { return want_player; }
static u32 ov_find(Spec* s, u32* av) { return rnd() % 8 == 0 ? 0 : (u32)blk(0x200); }
static u32 ov_health(Spec* s, u32* av) { if (hitgood) return 1 + rnd() % 3; return rnd() % 5 == 0 ? 0 : rnd() % 7 - 2; }
static u32 ov_anim(Spec* s, u32* av) { return rnd() % 14 == 0 ? 0 : (u32)blk(0x20); }
static u32 ov_handle(Spec* s, u32* av) { return rnd() % 14 == 0 ? 0 : 1 + rnd() % 0x7ff; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_health}, {"Ai_SubHealth", 0, ov_smallg}, {"Ai_GetMode", 0, ov_modeg}, {"L3d_IsNearViewer", 0, ov_bool},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Actor_Find", 0, ov_find}, {"Model_FindNode", 0, ov_findnode},
  {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Player_GetObjId", 0, ov_player}, {"Model_IsVisible", 0, ov_bool}, {"World_LineOfSight", 0, ov_bool},
  {"Shadow_Create", 0, ov_block}, {"Attach_CreateOffset", 0, ov_listins}, {"AnimSystem_Load", 0, ov_anim}, {"asys_Create", 0, ov_handle}, {"asys_EnableTrack", 0, ov_handle}, {"Object_GetCenter", 2},
  {"AiMove_GunAimSpeed", 8, ov_bool}, {"Ai_GetTargetFrame", 2}, {"AiMove_SteerToward", 8}, {"Ai_HasTarget", 0, ov_bool}, {"Ai_TargetInRange", 0, ov_bool}, {"Ai_FireWeapon", 0, ov_listins}, {"Ai_GetTargetId", 0, ov_listins}, {"Ai_TargetInPlayerRange", 0, ov_bool},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Atst_OnAiReset, 0x494365}, {(void*)Atst_AimGun, 0x4946b7}};
static u32 vars_at, obj_at, alt_at, actor_at;
static const char* names[] = {"path", "-", "x"};
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_CurrentLevelId = rnd() % 20; *(u8*)0x7041cf = rnd() & 1;
  *(u32*)0x705004 = (u32)blk(0x100);
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 6 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x200); u8* actor = blk(0x200); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars; actor_at = (u32)actor;
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, names[rnd() % 3]);
  *(u32*)(actor + 0x88) = rnd() & 1; *(u32*)(actor + 0xa0) = rnd() % 3; *(u32*)(actor + 0xa4) = rnd() & 1; *(u32*)(actor + 0xa8) = rnd() % 3;
  *(f32*)(actor + 0x90) = rnd() % 8 == 0 ? 0.0f : frnd(0.1f, 4); *(f32*)(actor + 0x9c) = frnd(0, 1); *(u32*)(actor + 0x94) = rnd() % 3; *(u32*)(actor + 0x98) = rnd() % 3;
  for (int i = 0x6c; i < 0x88; i += 4) *(s32*)(actor + i) = rnd() % 3 == 0 ? 0 : rnd() % 9 - 2;
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x200); *(u32*)(vars + 0x38) = (u32)ai;
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  for (int i = 0xc; i < 0x24; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  for (int i = 0x3c; i < 0x44; i += 4) *(u32*)(vars + i) = (u32)blk(0x100);
  for (int i = 0x44; i < 0x4c; i += 4) *(u32*)(vars + i) = (u32)mkinfo();
  *(u32*)(vars + 0x4c) = rnd() % 4 ? (u32)blk(0x40) : 0;
  *(f32*)(vars + 0x50) = frnd(0.1f, 9); *(f32*)(vars + 0x54) = frnd(0.1f, 2);
  for (int i = 0x58; i < 0x70; i += 4) *(f32*)(vars + i) = frnd(-2, 2);
  for (int i = 0x70; i < 0x7c; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  *(s16*)(vars + 0x7e) = rnd() % 8 == 0 ? 3 : rnd() % 3;
  for (int i = 0x80; i < 0x8c; i += 4) *(u32*)(vars + i) = rnd() % 5 ? (u32)blk(0x20) : 0;
  *(s32*)(vars + 0x8c) = 1 + rnd() % 0x7ff; *(s32*)(vars + 0x90) = 1 + rnd() % 0x7ff;
  *(f32*)(vars + 0x94) = rnd() % 4 == 0 ? frnd(0.9f, 1.1f) : rnd() % 4 == 0 ? frnd(0.2f, 0.3f) : frnd(0, 1.5f); *(f32*)(vars + 0x98) = frnd(0.05f, 2); *(f32*)(vars + 0x9c) = frnd(0.01f, 2);
  *(u32*)(vars + 0xa0) = rnd() % 3; *(u32*)(vars + 0xa4) = rnd() % 4; vars[0xa8] = rnd() % 3; vars[0xa9] = rnd() % 3; vars[0xaa] = rnd() % 3;
  vars[0xab] = rnd() % 3 == 0 ? 0 : rnd() % 5 == 0 ? 0x80 + rnd() % 4 : rnd() % 5;
  vars[0xf8] = rnd() & 1; vars[0xf9] = rnd() % 5 == 0 ? 0x13 + rnd() % 2 : rnd() % 3; vars[0xfa] = rnd() % 8 == 0 ? 3 : rnd() % 8 == 0 ? 2 : rnd() % 2 ? 1 : 0;
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
  u8* alt = blk(0x20); u8* ap = blk(0x20); u8* appear = blk(0x20); appear[2] = rnd() % 2 ? 3 : 1 + rnd() % 2;
  *(u32*)alt = (u32)names[rnd() % 3]; *(u32*)(alt + 4) = (u32)appear; *(u32*)(alt + 8) = (u32)ap; *(u32*)(alt + 0xc) = (u32)actor; alt_at = (u32)alt;
  if (rnd() % 8 == 0) obj->flags |= 0x20;
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = (u8*)actor_at;
  static const s16 msgs[] = {1, 8, 8, 2, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 5, 5, 5, 6, 7, 9, 9, 9, 9, 0xa, 0};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: data = obj->flags & 0x20 ? (void*)alt_at : actor; break;
    case 8: obj->flags |= 0x20; data = (void*)alt_at; break;
    case 3: dt = frnd(0.001f, 0.2f); data = &dt; break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { ObjHitMsg* h = blk(sizeof *h); h->sourceId = rnd() & 1 ? -1 : rnd() % 100; hitgood = rnd() % 2; h->shooterId = !hitgood && rnd() % 3 == 0 ? 0xffff : 5 + rnd() % 3; want_player = rnd() % 4 ? h->shooterId : 5; h->type = rnd() % 3 == 0 ? 0xc : 10; h->damage = rnd() % 5; h->pos = rnd() % 3 ? blk(0x10) : 0; data = h; break; }
    case 9: { u8* d = blk(0x30); d[0x18] = (u8[]){1, 1, 2, 2, 3, 8, 8, 8, 0, 4, 0xff, 0x80}[rnd() % 12];
      if (d[0x18] == 2) *(f32*)d = rnd() % 6 == 0 ? 0.0f : frnd(0.1f, 3);
      if (d[0x18] == 8) *(u32*)d = rnd() % 3;
      data = d; break; }
    default: data = blk(0x20);
  }
  if (msg != 5) hitgood = 0;
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Atst_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x492bc0)(obj, msg, data);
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
