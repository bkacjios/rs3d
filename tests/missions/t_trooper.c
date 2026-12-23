// Trooper_Handler (0x4AAAA0) against the original. Args: [runs [first seed]]
#include "stub.h"
#include "Objects/StormTrooper.c"
#include "thunks_trooper.inc"
static Spec SP[] = {
#include "specs_trooper.inc"
};
#define NSP ((int)(sizeof SP / sizeof *SP))
static u32 ov_create(Spec* s, u32* av) {                    // AiSys_Create: AI block, and the reset sets state and speed
  u8* vars = (u8*)av[0] - 0x38; *(u32*)av[0] = (u32)blk(0x200);
  *(u16*)(vars + 0x64) = 0; *(f32*)(vars + 0x58) = frnd(0.5f, 3); *(f32*)(vars + 0x5c) = 10; return 1; }
static u32 ov_inst(Spec* s, u32* av) { u8* i = blk(0x100); u8* d = blk(0x100); *(f32*)(d + 0x34) = frnd(0.5f, 3); *(f32*)(d + 0x44) = frnd(0.5f, 9); *(u32*)i = (u32)d; return (u32)i; }
static u32 ov_link(Spec* s, u32* av) { u8* b = blk(0x100); b[2] = (u8[]){3, 6, 7, 4, 7, 6}[rnd() % 6];
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(b + i) = frnd(-100, 100);
  *(f32*)(b + 0x1c) = frnd(0.5f, 40); *(f32*)(b + 0x28) = frnd(0.5f, 40); *(f32*)(b + 0x30) = frnd(0.5f, 40); return (u32)b; }
static u32 ov_anim(Spec* s, u32* av) { return rnd() % 6; }
static Ov OV[] = {
  {"_rand", 0, ov_rand}, {"Ai_GetHealth", 0, ov_small}, {"Ai_GetMode", 0, ov_mode}, {"Ai_SubHealth", 0, ov_small}, {"L3d_IsNearViewer", 0, ov_bool},
  {"List_Insert", 0, ov_listins}, {"Model_CreateInst", 0, ov_inst}, {"Actor_Find", 0, ov_link}, {"Model_Draw", 0, ov_bool}, {"TexAnim_GetFrame", 0, ov_anim},
  {"AiSys_Create", 0, ov_create}, {"Ai_GetTargetFrame", 2},
};
static void ah(const char* e, const char* f, int l) { Rec* r = &LG[cur][NL[cur]++]; r->spec = NSP - 1; r->n = 1; r->fm = 0; r->w[0] = l; }
static FnMap FM[] = {{(void*)Trooper_OnAiReset, 0x4abb89}, {(void*)Trooper_GunCallback, 0x4abd12}, {(void*)Trooper_SignedAngleXZ, 0x4ac2e3}, {(void*)Trooper_SignedAnglePitch, 0x4ac388}};
static u32 vars_at, obj_at;
static void build(u32 seed) {
  rs = seed * 2654435761u + 1; setcw(seed & 1 ? 0x7f : 0x27f);
  for (int i = 0; i < 0x20; i++) g_ObjListIds[i] = 0x100 + i;
  for (int i = 0; i < 8; i++) g_TrooperAnimIds[i] = 0x40 + i;
  g_Difficulty = rnd() % 3; g_InFrontend = rnd() & 1;
  GameObj* obj = h_malloc(sizeof *obj, 0); memset(obj, 0, sizeof *obj);
  obj->flags = (rnd() % 3 == 0 ? 0x20 : 0); obj->id = 1 + rnd() % 0x7ff;
  u8* vars = blk(0x110); u8* actor = blk(0x200); obj->data = vars; obj_at = (u32)obj; vars_at = (u32)vars;
  *(u16*)actor = (u16[]){0x3b, 0x3c, 0x50, 0x10}[rnd() % 4];
  for (int i = 0x10; i < 0x1c; i += 4) *(f32*)(actor + i) = frnd(-80, 80);
  for (int i = 0x1c; i < 0x28; i += 4) *(f32*)(actor + i) = frnd(-3, 3);
  for (int i = 0x28; i < 0x34; i += 4) *(f32*)(actor + i) = frnd(0.3f, 3);
  *(u32*)(actor + 0x8c) = 0x1c0; strcpy((char*)actor + 0x1c0, rnd() % 4 ? "path" : "-");
  *(f32*)(actor + 0x90) = frnd(0.5f, 3); *(u32*)(actor + 0x88) = rnd() & 1; *(u32*)(actor + 0xa0) = rnd() % 3; *(u32*)(actor + 0xa4) = rnd() & 1;
  for (int i = 0x70; i < 0x88; i += 4) *(u32*)(actor + i) = rnd() % 4;
  *(u32*)(vars + 0x30) = (u32)ov_inst(0, 0); *(u32*)(vars + 0x34) = (u32)actor; *(u32*)(vars + 0x38) = (u32)blk(0x200);
  *(u32*)(vars + 0x3c) = rnd() % 4 ? (u32)blk(0x40) : 0;
  for (int i = 0; i < 3; i++) *(f32*)(vars + i * 4) = frnd(-100, 100);
  *(f32*)(vars + 0x40) = frnd(0.5f, 6); *(f32*)(vars + 0x44) = frnd(0.5f, 6);
  for (int i = 0x50; i < 0x58; i += 2) *(u16*)(vars + i) = rnd() % 4 == 0 ? 0xffff : rnd() % 0x7ff;
  *(s16*)(vars + 0x60) = rnd() % 4; *(s16*)(vars + 0x62) = rnd() % 6; *(s16*)(vars + 0x64) = rnd() % 6; vars[0x66] = rnd() & 1;
  vars[0x67] = rnd() % 4 == 0 ? 0x14 : rnd() % 0x16;
  obj->frame = vars; obj->inst = *(void**)(vars + 0x30);
}
static s32 run(int which, u32 seed) {
  GameObj* obj = (GameObj*)obj_at; u8* vars = (u8*)vars_at; u8* actor = *(u8**)(vars + 0x34);
  static const s16 msgs[] = {1, 2, 3, 3, 3, 3, 4, 5, 5, 6, 7, 8, 9, 9, 9, 0xa, 0};
  s16 msg = msgs[rnd() % (sizeof msgs / sizeof *msgs)];
  void* data = 0; static f32 dt; static void* dargs[4];
  switch (msg) {
    case 1: data = actor; break;
    case 8: { SpawnAltParams* p = blk(0x18); p->name = rnd() & 1 ? "tpath" : "-"; p->AppearObj = blk(0x10); ((u8*)p->AppearObj)[2] = (u8[]){3, 6, 7, 1, 5, 2}[rnd() % 6]; p->appearPos = (HalVec3*)blk(12); p->l3dCloneParam = actor; data = p; obj->flags |= 0x20; break; }
    case 3: dt = frnd(0.001f, 0.2f); data = &dt; break;
    case 4: for (int i = 0; i < 4; i++) dargs[i] = blk(0x40); data = dargs; break;
    case 5: { ObjHitMsg* h = blk(sizeof *h); h->sourceId = rnd() & 1 ? -1 : rnd() % 100; h->damage = rnd() % 5; data = h; break; }
    case 7: data = blk(0x20); break;
    case 9: { u8* d = blk(0x20); d[0x18] = (u8[]){1, 8, 9, 2}[rnd() % 4]; if (rnd() & 1) *(u32*)d = rnd() % 3; data = d; break; }
    default: data = blk(0x20);
  }
  if (msg == 1) obj->flags &= ~0x20u;
  rs = seed * 31 + 7; cur = which; NL[which] = 0;
  return which ? Trooper_Handler(obj, msg, data) : ((s32(__cdecl*)(GameObj*, s16, void*))0x4aaaa0)(obj, msg, data);
}
int main(int c, char** v) {
  h_init(); fnmap = FM; nfnmap = 4; softassert = 1; assert_hook = ah; install_stubs(SP, NSP, OV, sizeof OV / sizeof *OV);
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
