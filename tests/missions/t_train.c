// Train_Handler (0x4906CF) against the original. Args: [runs [first seed]]
#include "stub.h"
#include "Objects/Train.c"
#include "thunks_train.inc"
static Spec SP[] = {
#include "specs_train.inc"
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
static u32 ov_texanim(Spec* s, u32* av) { return rnd() % 10 == 0 ? 0xffff : rnd() % 0x7ff; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_health}, {"Ai_SubHealth", 0, ov_smallg}, {"Ai_GetMode", 0, ov_modeg}, {"L3d_IsNearViewer", 0, ov_bool},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Actor_Find", 0, ov_find}, {"Model_FindNode", 0, ov_findnode},
  {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Sfx_BacktrackPos", 4}, {"Player_GetObjId", 0, ov_player}, {"Model_IsVisible", 0, ov_bool}, {"World_LineOfSight", 0, ov_bool},
  {"Shadow_Create", 0, ov_block}, {"Attach_CreateOffset", 0, ov_listins}, {"TexAnim_Load", 0, ov_texanim}, {"Sfx_GetObjectExtents", 6}, {"Obj_Get", 0, ov_block}, {"Object_GetCenter", 2},
  {"AiMove_GunAimSpeed", 8, ov_bool}, {"Ai_GetTargetFrame", 2}, {"AiMove_SteerToward", 8}, {"Ai_HasTarget", 0, ov_bool}, {"Ai_TargetInRange", 0, ov_bool}, {"Ai_FireWeapon", 0, ov_listins}, {"Ai_GetTargetId", 0, ov_listins}, {"Ai_TargetInPlayerRange", 0, ov_bool},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Train_OnAiReset, 0x4b2421}};
static u32 vars_at, obj_at, alt_at, actor_at;
static const char* names[] = {"path", "-", "x"};
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_CurrentLevelId = rnd() % 20; *(u8*)0x7041cf = rnd() & 1;
  for (int i = 0; i < 0x81; i++) { *(u8*)(0x70547f + i) = rnd() % 3 == 0 ? 0 : 1 + rnd() % 3; *(s32*)(0x70525c + i * 4) = rnd() % 5; }
  *(u32*)0x705004 = (u32)blk(0x100);
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 6 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x200); u8* actor = blk(0x200); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars; actor_at = (u32)actor;
  *(u16*)actor = (u16[]){0x2f, 0x30, 0x31, 0x34, 0x35, 0x32}[rnd() % 6];
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, names[rnd() % 3]);
  *(u32*)(actor + 0x88) = rnd() & 1; *(u32*)(actor + 0xa4) = rnd() % 3; *(u32*)(actor + 0xa8) = rnd() & 1;
  *(f32*)(actor + 0x9c) = frnd(0, 1); *(u32*)(actor + 0x94) = rnd() % 3; *(u32*)(actor + 0x98) = rnd() % 3;
  for (int i = 0x6c; i < 0x88; i += 4) *(s32*)(actor + i) = rnd() % 3 == 0 ? 0 : rnd() % 9 - 2;
  for (int i = 0xac; i < 0xd8; i += 4) *(s32*)(actor + i) = rnd() % 3 == 0 ? 0 : rnd() % 5;
  *(s32*)(actor + 0x11c) = rnd() % 3 ? rnd() % 4 : 0; *(s32*)(actor + 0x120) = rnd() % 3 ? rnd() % 4 : 0; *(s32*)(actor + 0x124) = rnd() % 5;
  for (int i = 0xd8; i < 0x134; i += 4) *(s32*)(actor + i) = rnd() % 3 == 0 ? 0 : rnd() % 6;
  *(s32*)(actor + 0x134) = rnd() % 3 == 0 ? 0 : (rnd() % 8 ? 1 : 2); *(s32*)(actor + 0x138) = 0x1e0 - 0x134;
  *(s32*)(actor + 0xd4) = rnd() % 3 == 0 ? 0 : (rnd() % 8 ? 1 : 2); *(s32*)(actor + 0xd8) = 0x1e0 - 0xd4;
  *(u32*)(actor + 0x1e0) = 0;
  { u8* tbl = blk(0x40); u8* rec = blk(0x300); u8* la = blk(0x20); *(u32*)(la + 4) = (u32)tbl; *(u32*)tbl = (u32)rec; *(u32*)(0x704040) = (u32)la; memset(rec + 0x1e0, 0, 0x100); memset(tbl, 0, 0x40); *(u32*)tbl = (u32)rec;
    *(u16*)(rec + 6) = rnd() % 8 ? rnd() % 0x7ff : 0xffff; *(u16*)rec = (u16[]){0x2f, 0x30, 0x31, 0x34, 0x35, 0x32}[rnd() % 6];
    static const int ofs[] = {0x134, 0x11c, 0xc8, 0xd4, 0xc8}; for (int k = 0; k < 5; k++) { *(s32*)(rec + ofs[k]) = rnd() % 3 == 0; *(s32*)(rec + ofs[k] + 4) = 0x200 - ofs[k]; } }
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x400); *(u32*)(vars + 0x38) = (u32)ai; u8* user = blk(0x200); *(u32*)(ai + 0x1a8) = (u32)user;
  user[0xb0] = rnd() & 1; user[0xb1] = rnd() & 1; user[0xb2] = rnd() % 0x80;
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  for (int i = 0xc; i < 0x24; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  for (int i = 0x3c; i < 0x60; i += 4) *(u32*)(vars + i) = rnd() % 5 ? (u32)blk(0x100) : 0;
  for (int i = 0x60; i < 0x84; i += 4) *(u32*)(vars + i) = (u32)mkinfo();
  *(f32*)(vars + 0x84) = frnd(0.1f, 9); *(f32*)(vars + 0x88) = frnd(0.1f, 2);
  for (int i = 0x8c; i < 0xa4; i += 4) *(f32*)(vars + i) = frnd(-2, 2);
  *(u32*)(vars + 0xa4) = rnd() % 4 ? (u32)blk(0x40) : 0;
  for (int i = 0xa8; i < 0xb0; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  vars[0xb0] = rnd() % 5 == 0 ? 0x13 + rnd() % 2 : rnd() % 3; vars[0xb1] = rnd() % 3 == 0; vars[0xb2] = rnd() % 5;
  vars[0xb3] = rnd() % 3 == 0 ? 0x80 + rnd() % 4 : rnd() % 5;
  *(s16*)(vars + 0xb4) = rnd() % 10 == 0 ? 5 : rnd() % 5;
  *(u32*)(vars + 0xb8) = rnd() % 3; *(u32*)(vars + 0xbc) = rnd() % 3;
  *(f32*)(vars + 0xc0) = rnd() % 3 == 0 ? frnd(-0.1f, 0.05f) : frnd(0, 0.5f); vars[0xc4] = rnd() % 6; vars[0xc5] = rnd() & 1; vars[0xc6] = rnd() % 3 == 0;
  *(u16*)(vars + 0xc8) = rnd() % 0x7ff;
  for (int i = 0; i < 16; i++) { *(u16*)(vars + 0xca + i * 2) = rnd() % 0x7ff; vars[0xea + i] = rnd() % 3 != 0; }
  *(s16*)(vars + 0xfa) = rnd() % 18; vars[0xfc] = rnd() % 4; vars[0xfd] = rnd() % 3 != 0;
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = (u8*)actor_at;
  static const s16 msgs[] = {1, 1, 8, 2, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 5, 5, 5, 5, 6, 7, 9, 9, 9, 9, 0xa, 0};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: data = actor; break;
    case 3: dt = frnd(0.001f, 0.2f); data = &dt; break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { ObjHitMsg* h = blk(sizeof *h); h->sourceId = rnd() & 1 ? -1 : rnd() % 100; hitgood = rnd() % 2; h->shooterId = rnd() % 2 ? obj->id : 5; want_player = 5; h->type = (u16[]){0xc, 0xb, 0xb, 10, 10, 13}[rnd() % 6]; h->damage = rnd() % 5; h->pos = rnd() % 3 ? blk(0x10) : 0; data = h; break; }
    case 9: { u8* d = blk(0x30); d[0x18] = (u8[]){1, 1, 5, 5, 5, 8, 8, 8, 10, 4, 0xff, 0x80, 2}[rnd() % 13];
      if (d[0x18] == 8) *(u32*)d = rnd() % 3;
      if (d[0x18] == 5) for (int k = 4; k < 0x10; k += 4) *(f32*)(d + k) = frnd(-5, 5);
      data = d; break; }
    default: data = blk(0x20);
  }
  if (msg != 5) hitgood = 0;
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Train_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x4b0c10)(obj, msg, data);
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = 1; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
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
