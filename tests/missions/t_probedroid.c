// ProbeDroid_Handler (0x4A2FD0) against the original. Args: [runs [first seed]]
#include "stub.h"
#include "Objects/ProbeDroid.c"
#include "thunks_probedroid.inc"
// RadarDish.c: ours, with the length of the step; the original calls RadarDish_UpdateSpin, which is one step
void __cdecl RadarDish_UpdateSpin(ProbeVars* vars);
void RadarDish_StepSpin(ProbeVars* vars, f32 frames) { (void)frames; RadarDish_UpdateSpin(vars); }
static Spec SP[] = {
#include "specs_probedroid.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 ov_create(Spec* s, u32* av) {                    // AiSys_Create: AI block, the reset sets the state
  u8* vars = (u8*)av[0] - 0x38; *(u32*)av[0] = (u32)blk(0x200);
  *(u16*)(vars + 0xe2) = 0; return 1; }
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; return (u32)i; }
static u32 ov_link(Spec* s, u32* av) { if (rnd() % 4 == 0) return 0; u8* b = blk(0x100); for (int i = 0x10; i < 0x20; i += 4) *(f32*)(b + i) = frnd(-100, 100); *(f32*)(b + 0x1c) = frnd(-2, 30); return (u32)b; }
static u32 ov_center(Spec* s, u32* av) { return 0; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_small}, {"Ai_SubHealth", 0, ov_small}, {"L3d_IsNearViewer", 0, ov_bool},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Actor_Find", 0, ov_link}, {"Model_DrawGrowing", 0, ov_bool}, {"Obj_GetFrame", 0, ov_frame},
  {"AiSys_Create", 0, ov_create}, {"Sfx_RandomConeDir", 3}, {"Sfx_RandomRange", 1}, {"Sfx_RandomDirFromCamera", 3}, {"Ai_GetTargetFrame", 2}, {"AiMove_SteerToward", 8},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)ProbeDroid_OnAiReset, 0x4a4394}, {(void*)ProbeDroid_FollowLeader, 0x4a44f8}};
static u32 vars_at, obj_at;
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  g_Difficulty = rnd() % 3; g_InFrontend = rnd() & 1;
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = 0; obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x120); u8* actor = blk(0x200); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars;
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, rnd() % 4 ? "path" : "-");
  *(u32*)(actor + 0x90) = rnd() % 3; *(u32*)(actor + 0x94) = rnd() & 1;
  for (int i = 0x6c; i < 0x88; i += 4) *(u32*)(actor + i) = rnd() % 4;
  for (int i = 0x98; i < 0xc8; i += 4) *(u32*)(actor + i) = rnd() % 3;
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor; *(u32*)(vars + 0x38) = (u32)blk(0x200);
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  for (int i = 0x24; i < 0x30; i += 4) *(f32*)(vars + i) = frnd(-5, 5);
  *(f32*)(vars + 0x40) = frnd(0.5f, 6); *(f32*)(vars + 0x44) = frnd(0.3f, 6); *(f32*)(vars + 0x48) = frnd(0, 2);
  *(f32*)(vars + 0x54) = frnd(0, 3); *(f32*)(vars + 0x58) = frnd(0.2f, 3);
  for (int i = 0x5c; i < 0x90 - 0x8; i += 4) *(f32*)(vars + i) = frnd(-20, 20);
  *(f32*)(vars + 0x68) = rnd() % 4 ? frnd(0.1f, 9) : 0; *(f32*)(vars + 0x78) = frnd(0.2f, 1);
  for (int i = 0x7c; i < 0x8c; i += 4) *(f32*)(vars + i) = frnd(-1, 1);
  *(u32*)(vars + 0x3c) = rnd() % 4 ? (u32)blk(0x40) : 0;
  for (int i = 0x8c; i < 0x94; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  *(s32*)(vars + 0x94) = rnd() % 4 == 0 ? 0x14 : rnd() % 0x16;
  *(f32*)(vars + 0xdc) = frnd(-1, 5); vars[0xe0] = rnd() & 1; vars[0xe1] = rnd() % 3; *(s16*)(vars + 0xe2) = rnd() % 7; vars[0xe4] = rnd() % 3 ? 0xff : rnd() % 5;
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = *(u8**)(vars + 0x34);
  static const s16 msgs[] = {1, 2, 3, 3, 3, 3, 3, 3, 4, 5, 5, 5, 6, 6, 7, 8, 9, 0xa, 0};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: data = actor; break;
    case 3: dt = frnd(0.001f, 0.2f); data = &dt; break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { ObjHitMsg* h = blk(sizeof *h); h->sourceId = rnd() & 1 ? -1 : rnd() % 100; h->type = rnd() & 1 ? 0xc : 10 + rnd() % 4; h->damage = rnd() % 5; h->pos = rnd() & 1 ? 0 : (f32*)blk(24); if (h->pos) for (int i = 0; i < 6; i++) h->pos[i] = frnd(-9, 9); data = h; break; }
    case 6: { u16* o = blk(8); *o = rnd() % 4 == 0 ? 0xffff : rnd() % 100; data = o; break; }
    default: data = blk(0x20);
  }
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? ProbeDroid_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x4a2fd0)(obj, msg, data);
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = 2; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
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
