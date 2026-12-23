// Convoy_Handler (0x49882F) against the original. Args: [runs [first seed]]
#include "stub.h"
#include "Objects/Convoy.c"
#include "thunks_convoy.inc"
static Spec SP[] = {
#include "specs_convoy.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 want_player;
static u32 ov_create(Spec* s, u32* av) {                    // AiSys_Create: AI block with its +0x1a8 block, the reset sets state and speed
  u8* vars = (u8*)av[0] - 0x38; u8* ai = blk(0x200); u8* blk2 = blk(0x100); *(u32*)(ai + 0x1a8) = (u32)blk2; *(u32*)av[0] = (u32)ai;
  vars[0xd1] = 0; *(f32*)(vars + 0xd8) = frnd(0.5f, 3); return 1; }
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; return (u32)i; }
static u32 ov_player(Spec* s, u32* av) { return want_player; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_small}, {"Ai_SubHealth", 0, ov_small}, {"Ai_GetMode", 0, ov_mode}, {"L3d_IsNearViewer", 0, ov_bool},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Actor_Find", 0, ov_block}, {"Model_Draw", 0, ov_bool},
  {"AiSys_Create", 0, ov_create}, {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Ai_GetTargetFrame", 2}, {"AiMove_SteerToward", 8}, {"Player_GetObjId", 0, ov_player},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Convoy_OnAiReset, 0x499ae0}, {(void*)Convoy_AimGun_A, 0x49a06d}, {(void*)Convoy_AimGun_B, 0x49a199}, {(void*)Convoy_AimGun_C, 0x49a2c5}, {(void*)Convoy_AimGun_D, 0x49a445}};
static u32 vars_at, obj_at;
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjLists[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_AudioDataStatic = rnd() & 1;
  *(f32*)0x64c3f0 = frnd(0, 50); *(f32*)0x704268 = frnd(0, 50);
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = rnd() % 5 == 0 ? 1 : 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x100); u8* actor = blk(0x200); obj->mem = vars; obj_at = (u32)obj; vars_at = (u32)vars;
  *(u16*)actor = (u16[]){0x2b, 0x2d, 0x2e, 0x2b, 0x2d, 0x2e, 0x30}[rnd() % 7];
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, rnd() % 4 ? "path" : "-");
  *(f32*)(actor + 0xa0) = frnd(0.5f, 3); *(u32*)(actor + 0x88) = rnd() & 1; *(u32*)(actor + 0xa8) = rnd() % 3; *(u32*)(actor + 0xac) = rnd() & 1;
  for (int i = 0x90; i < 0xa0; i += 4) *(f32*)(actor + i) = frnd(0, 2);
  for (int i = 0x70; i < 0x88; i += 4) *(u32*)(actor + i) = rnd() % 4;
  for (int i = 0xb0; i < 0xf0; i += 4) *(f32*)(actor + i) = frnd(0, 2);
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor;
  u8* ai = blk(0x200); u8* blk2 = blk(0x100); *(u32*)(ai + 0x1a8) = (u32)blk2; *(u32*)(vars + 0x38) = (u32)ai;
  blk2[0x46] = rnd() & 1; blk2[0x48] = rnd() % 3 ? 0xff : rnd() % 5; for (int i = 0xdc; i < 0xec; i += 4) *(f32*)(blk2 + i) = frnd(0, 1);
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  for (int i = 0xc; i < 0x24; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  for (int i = 0x3c; i < 0x4c; i += 4) *(u32*)(vars + i) = rnd() % 3 ? (u32)blk(0x80) : 0;
  for (int i = 0x4c; i < 0x5c; i += 4) *(u32*)(vars + i) = (u32)blk(0x80);
  *(f32*)(vars + 0x5c) = frnd(0.5f, 6); *(f32*)(vars + 0x60) = frnd(0.5f, 6);
  for (int i = 0x64; i < 0x74; i += 4) *(f32*)(vars + i) = frnd(-2, 2);
  for (int i = 0x74; i < 0x7c; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  *(u32*)(vars + 0x7c) = rnd() % 4 ? (u32)blk(0x40) : 0;
  for (int i = 0x80; i < 0x88; i += 4) *(f32*)(vars + i) = frnd(-2, 2);
  vars[0xce] = rnd() & 1; vars[0xcf] = rnd() % 4 == 0 ? 3 : rnd() % 3; vars[0xd0] = rnd() % 4 == 0 ? 0x14 : rnd() % 0x16; vars[0xd1] = rnd() % 4; *(f32*)(vars + 0xd8) = frnd(0.5f, 3);
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = *(u8**)(vars + 0x34);
  static const s16 msgs[] = {1, 2, 3, 3, 3, 3, 3, 3, 4, 5, 5, 5, 7, 9, 9, 9, 6, 8, 0xa, 0};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: data = actor; break;
    case 3: dt = frnd(0.001f, 0.2f); data = &dt; break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { ObjHitMsg* h = blk(sizeof *h); h->sourceId = rnd() & 1 ? -1 : rnd() % 100; h->shooterId = rnd() % 3 == 0 ? 0xffff : 5 + rnd() % 3; want_player = rnd() % 3 == 0 ? h->shooterId : 5; h->type = 10 + rnd() % 4; h->damage = rnd() % 5; h->pos = 0; data = h; break; }
    case 7: data = blk(0x20); break;
    case 9: { u8* d = blk(0x20); d[0x18] = (u8[]){1, 8, 5, 2}[rnd() % 4]; for (int i = 0; i < 0x14; i += 4) *(u32*)(d + i) = rnd() % 3 == 0 ? rnd() % 3 : (u32)(f32){frnd(-3, 3)}; data = d; break; }
    default: data = blk(0x20);
  }
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Convoy_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x49882f)(obj, msg, data);
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = 5; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
  int runs = c > 1 ? atoi(v[1]) : 1000; u32 first = c > 2 ? atoi(v[2]) : 1; int bad = 0; long calls = 0;
  Snap s0 = snap(); u32 sigs[1024]; int nsig = 0;
  for (int it = 0; it < runs; it++) { u32 seed = first + it;
    restore(s0); build(seed); Snap pre = snap(); u32 rsave = rs;
    s32 r0 = run(0, seed); Snap o = snap(); restore(pre); rs = rsave; s32 r1 = run(1, seed);
    int d = cmp_logs(0), m = cmpmem(o, 4, 0);
    u32 sig = NL[0]; for (int i = 0; i < NL[0]; i++) sig = sig * 31 + LG[0][i].spec; int k; for (k = 0; k < nsig; k++) if (sigs[k] == sig) break; if (k == nsig && nsig < 1024) sigs[nsig++] = sig;
    calls += NL[0];
    if (d || m || r0 != r1) { bad++; printf("seed %u: logs %s, mem diffs %d, ret %d/%d (vars %08x obj %08x)\n", seed, d ? "DIFFER" : "equal", m, r0, r1, vars_at, obj_at);
      if (bad <= 5) { cmp_logs(1); cmpmem(o, 4, 8); } }
    free(o.g); free(o.a); free(pre.g); free(pre.a); }
  printf("%d runs, %d with differences, %ld stub calls, %d distinct call paths\n", runs, bad, calls, nsig);
  return bad != 0;
}
