// Object type Tie (original src/Objects/TIE_Fighter.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004AFD28: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Tie_PlaySfx_21_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7F, 0x50);
}
RE_HOOK(0x004AFD28, Tie_PlaySfx_21_A);

// 0x004AFD50: one-shot positional sound 0x73
__attribute__((noinline)) void __cdecl Tie_PlaySfx_73_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x73, 0x7F, 0x50);
}
RE_HOOK(0x004AFD50, Tie_PlaySfx_73_A);

// 0x004AFD78: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Tie_PlaySfx_21_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7F, 0x50);
}
RE_HOOK(0x004AFD78, Tie_PlaySfx_21_B);

// 0x004AFDA0: one-shot positional sound 0x73
__attribute__((noinline)) void __cdecl Tie_PlaySfx_73_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x73, 0x7F, 0x50);
}
RE_HOOK(0x004AFDA0, Tie_PlaySfx_73_B);

// 0x004AFDC8: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Tie_PlaySfx_2a_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x5A);
}
RE_HOOK(0x004AFDC8, Tie_PlaySfx_2a_A);

// 0x004AFDF0: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Tie_PlaySfx_2a_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.5f, 0x2a, 0x6E, 0x50);
}
RE_HOOK(0x004AFDF0, Tie_PlaySfx_2a_B);

// 0x004B031C: one-shot positional sound 0xb
__attribute__((noinline)) void __cdecl Tie_PlaySfx_b(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 10.0f, 0.4f, 0xb, 0x6E, 0x3C);
}
RE_HOOK(0x004B031C, Tie_PlaySfx_b);

// 0x004B0344: one-shot positional sound 0x31
__attribute__((noinline)) void __cdecl Tie_PlaySfx_31(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 15.0f, 0.2f, 0x31, 0x6E, 0x3C);
}
RE_HOOK(0x004B0344, Tie_PlaySfx_31);

// 0x004B071F: one-shot positional sound 0x30
__attribute__((noinline)) void __cdecl Tie_PlaySfx_30(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.8f, 0x30, 0x6E, 0x3C);
}
RE_HOOK(0x004B071F, Tie_PlaySfx_30);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004AFCA0: engine loop (+0x86 = running, +0x84 = 0x2000, emitter at +0x40)
__attribute__((noinline)) void __cdecl Tie_StartLoopSfx_7(void* vars)
{
    VarAt(u8, vars, 0x86) = 1;
    VarAt(u16, vars, 0x84) = 0x2000;
    Obj_StartLoopSfx(vars, 0x40, 21.0f, 0.6f, 0xf, 7, 0x7f, 0x28);
}
RE_HOOK(0x004AFCA0, Tie_StartLoopSfx_7);

// 0x004AFCE4: same state, other sound (0x51)
__attribute__((noinline)) void __cdecl Tie_StartLoopSfx_51(void* vars)
{
    VarAt(u8, vars, 0x86) = 1;
    VarAt(u16, vars, 0x84) = 0x2000;
    Obj_StartLoopSfx(vars, 0x40, 12.0f, 0.6f, 0xf, 0x51, 0x7f, 0x3c);
}
RE_HOOK(0x004AFCE4, Tie_StartLoopSfx_51);

// Vars (round 5): +0x84 u16 engine loop volume / death spin, +0x86 loop running, +0x87 state (2 falling, 3/4 down),
// +0x8a u16 variant, +0xa8 timer, +0xba / +0xbb bomb flags.
#define g_TieTargetWord RE_GLOBAL(0x0070406C, u32)   // a game-wide dword copied into the shot message
static const f32 kTieSpread[3] = {1.0f, 1.0f, 1.0f};

// Message 10 of the Tie's laser bolts: +2 = the target the shooter has, +0xc / +0x10 are raw dwords.
typedef struct TieShotMsg TieShotMsg;
struct TieShotMsg {
    u16 type;
    u16 target;
    u8 pad[8];
    u32 word;       // +0x0c copy of g_TieTargetWord
    u32 damage;     // +0x10 actor field +0xe0 (by difficulty), raw
    u8 pad2[0x10];
};

// 0x004AFE18: AI reset
__attribute__((noinline)) void __cdecl Tie_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    VarAt(u8, vars, 0x87) = 0;
    VarAt(u8, vars, 0xba) = 0;
    VarAt(u16, vars, 0x88) = 0;
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(a + 0x6c)), a);
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xc0), *(f32*)(a + g_Difficulty * 4 + 0xc4),
                  *(f32*)(a + g_Difficulty * 4 + 0xc8), *(f32*)(a + g_Difficulty * 4 + 0xcc));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(a + 0xb4));
    extern s32 __cdecl Tie_AimGun(GameObj * obj, s32 which);
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8), *(s32*)(a + 0xdc),
                ((void*)(Tie_AimGun)), 0, 10.0f, 15.0f, 0);
}
RE_HOOK(0x004AFE18, Tie_OnAiReset);

static void Tie_SendShotMsg(void* vars, u16 shot, TieShotMsg* msg)
{
    (void)vars;
    msg_SendToList(shot, 10, msg);
}

// 0x004AFF2D: AI gun callback by variant (+0x8a): 0/2/3 one gun "a_b" (two locators by `which`, the first also re-arms the AI
// target), 1 both barrels of a pair ("a_b" or "c_d"), 4 the heavy gun (weapon 0, no message).
__attribute__((noinline)) s32 __cdecl Tie_AimGun(GameObj* obj, s32 which)
{
    void* vars = obj->mem;
    void* ai = VarAt(void*, vars, 0x38);
    ModelInst* inst = VarAt(ModelInst*, vars, 0x30);
    TieShotMsg msg;
    memset(&msg, 0, sizeof msg);
    msg.type = 0;
    msg.target = Ai_GetTargetId(ai);
    msg.word = g_TieTargetWord;
    ObjFrame f1, f2;
    HalMatrix m;
    switch (VarAt(s16, vars, 0x8a)) {
    case 0:
    case 2:
    case 3:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 30.0f, 0);
            Model_GetLocator(inst, ((char*)("a_b")), 0, &f1, NULL, 0);
        } else {
            Model_GetLocator(inst, ((char*)("a_b")), 1, &f1, NULL, 0);
        }
        msg.damage = *(u32*)(VarAt(u8*, vars, 0x34) + 0xe0 + g_Difficulty * 4);
        if (AiMove_GunAimSpeed(ai, &f1, 0, NULL) == 1) {
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, 4, &f1, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_PlaySfx_b(((HalVec3*)(vars)));
        }
        break;
    case 1:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 6.0f, 0);
            Model_GetLocator(inst, ((char*)("a_b")), 0, &f1, &m, 0);
            Model_GetLocator(inst, ((char*)("a_b")), 1, &f2, &m, 1);
        } else {
            Model_GetLocator(inst, ((char*)("c_d")), 0, &f1, &m, 0);
            Model_GetLocator(inst, ((char*)("c_d")), 1, &f2, &m, 1);
        }
        msg.damage = *(u32*)(VarAt(u8*, vars, 0x34) + 0xe0 + g_Difficulty * 4);
        if (AiMove_GunAimSpeed(ai, &f1, 0, NULL) == 1) {
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, 4, &f1, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_SendShotMsg(vars, Ai_FireWeapon(ai, 4, &f2, kTieSpread, 1, 10.0f, -1.0f), &msg);
            Tie_PlaySfx_b(((HalVec3*)(vars)));
        }
        break;
    case 4:
        if (which == 0) {
            Ai_SetGunTarget(ai, 1.0f / 15.0f, 0);
            Model_GetLocator(inst, ((char*)("a_b")), 0, &f1, NULL, 0);
        } else {
            Model_GetLocator(inst, ((char*)("a_b")), 1, &f1, NULL, 0);
        }
        if (AiMove_GunAimSpeed(ai, &f1, 0, NULL) == 1) {
            Ai_FireWeapon(ai, 0, &f1, kTieSpread, 1, 10.0f, -1.0f);
            Tie_PlaySfx_31(((HalVec3*)(vars)));
        }
        break;
    }
    return 0;
}
RE_HOOK(0x004AFF2D, Tie_AimGun);

// 0x004B036C: state 2 (shot down): falls with the velocity, ends (3, or 4 over a surface other than type 0) near a
// target / on the ground, tumbles about the axis +0x98 at +0xa4; the loop volume word (+0x84) grows with time.
__attribute__((noinline)) void __cdecl Tie_UpdateDying(void* vars, f32 dt)
{
    if (VarAt(u8, vars, 0x87) != 2)
        return;
    VarAt(f32, vars, 0) = VarAt(f32, vars, 0x24) * dt + VarAt(f32, vars, 0);
    VarAt(f32, vars, 4) = VarAt(f32, vars, 0x28) * dt + VarAt(f32, vars, 4);
    VarAt(f32, vars, 8) = VarAt(f32, vars, 0x2c) * dt + VarAt(f32, vars, 8);
    if (Ai_FindTargetNear(VarAt(void*, vars, 0x38), dt, 100) == 1)
        VarAt(u8, vars, 0x87) = 3;
    VarAt(f32, vars, 0x28) = 2.2f * dt + VarAt(f32, vars, 0x28);
    f32 ground = World_GetHeight(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache, NULL);
    if (ground < VarAt(f32, vars, 4)) {
        VarAt(f32, vars, 4) = ground;
        VarAt(u8, vars, 0x87) =
            ((u8)((World_GetSurfaceType(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache) != 0) + 3));
    }
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, ((HalVec3*)(((u8*)(vars)) + 0x98)), -VarAt(f32, vars, 0xa4));
    HalVec3 out;
    hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0xc)), &out);
    VarAt(f32, vars, 0xc) = out.x;
    VarAt(f32, vars, 0x10) = out.y;
    VarAt(f32, vars, 0x14) = out.z;
    hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0x18)), &out);
    VarAt(f32, vars, 0x18) = out.x;
    VarAt(f32, vars, 0x1c) = out.y;
    VarAt(f32, vars, 0x20) = out.z;
    VarAt(s16, vars, 0x84) = ((s16)(VarAt(s16, vars, 0x84) + ((s16)(((s32)(dt * 2497.56103515625f))))));
    if (VarAt(u16, vars, 0x84) > 0x3fff)
        VarAt(u16, vars, 0x84) = 0x3fff;
}
RE_HOOK(0x004B036C, Tie_UpdateDying);

// 0x004B0520: gun update; plus the bomb run: while +0xba is set a bomb (weapon 9) drops every +0xac seconds from locator
// "c" as long as the actor's bomb count (+0xe4 by difficulty) lasts (and +0xb8 bombs per run); bombs carry the actor's
// damage scale (+0xb0) and a message (type 6, value +0xb4).
__attribute__((noinline)) void __cdecl Tie_UpdateGuns(void* vars, f32 dt)
{
    void* ai = VarAt(void*, vars, 0x38);
    if (Ai_TargetInPlayerRange(ai) == 1)
        Ai_UpdateGun(ai, dt, 0, 0);
    if (VarAt(u8, vars, 0xba) == 0)
        return;
    VarAt(f32, vars, 0xa8) = VarAt(f32, vars, 0xa8) - dt;
    if (VarAt(f32, vars, 0xa8) > 0.0f)
        return;
    s32* bombs = ((s32*)(VarAt(u8*, vars, 0x34) + 0xe4 + g_Difficulty * 4));
    if (*bombs < 1) {
        VarAt(u8, vars, 0xba) = 0;
        return;
    }
    *bombs = *bombs - 1;
    VarAt(f32, vars, 0xa8) = VarAt(f32, vars, 0xac);
    ObjBody bomb;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("c")), 0, &bomb.frame, NULL, 0);
    if (VarAt(u8, vars, 0xbb) == 1) {
        bomb.vel.x = 0.0f;
        bomb.vel.y = 4.0f;
        bomb.vel.z = 0.0f;
    } else {
        bomb.vel.x = VarAt(f32, vars, 0x24);
        bomb.vel.y = VarAt(f32, vars, 0x28) + 4.0f;
        bomb.vel.z = VarAt(f32, vars, 0x2c);
    }
    f32 savedScale = Ai_GetDamageScale(ai);
    Ai_SetDamageScale(ai, *(u32*)&VarAt(f32, vars, 0xb0));
    u16 shot = Ai_FireWeapon(ai, 9, &bomb.frame, NULL, 0, 0.0f, -1.0f);
    Ai_SetDamageScale(ai, *(u32*)&savedScale);
    u8 msg[0x20];
    memset(msg, 0, sizeof msg);
    *(u16*)msg = 6;
    *(u32*)(msg + 0x18) = VarAt(u32, vars, 0xb4);
    msg_SendToList(shot, 10, msg);
    Tie_PlaySfx_30(((HalVec3*)(vars)));
    VarAt(s16, vars, 0xb8) = VarAt(s16, vars, 0xb8) - 1;
    if (VarAt(s16, vars, 0xb8) < 1)
        VarAt(u8, vars, 0xba) = 0;
}
RE_HOOK(0x004B0520, Tie_UpdateGuns);

RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, Player_GetFrame, (s32 player));
void __cdecl Train_PlaySfx_0(void* vars);   // 0x004B0BB9 (lives in Train.c, called from Tie code)

// 0x004B0747: effects when a Tie is hit. Mode 0 (killed at close range by the player: arg4 == 0, shooter id3 is the player,
// closer than 3 and nearly head-on to shooter id2's forward vector): explosion, flash, state 5 (vanish), 3..4 debris
// pieces half the time. Mode 1 (damaged): falling state 2 (+0xbc = 1) with a smoke / fire trail; arg4 == 0xc: falling only.
// Then random tumble axis (+0x98) / rate (+0xa4), and a sound unless the variant (+0x8a) is 4.
__attribute__((noinline)) void __cdecl Tie_SpawnEffects(void* vars, u16 id2, u16 id3, s32 arg4)
{
    s32 mode = 1;
    if (arg4 == 0 && id3 == Player_GetObjId(0)) {
        ObjFrame* pf = Player_GetFrame(0);
        HalVec3 d = {pf->pos.x - VarAt(f32, vars, 0), pf->pos.y - VarAt(f32, vars, 4), pf->pos.z - VarAt(f32, vars, 8)};
        if (hal_VecLength(&d) < 3.0f) {
            ObjFrame* shooter = Obj_GetFrame(id2);
            if (hal_VecDot(&shooter->fwd, ((HalVec3*)(((u8*)(vars)) + 0xc))) < -0.9396926f)
                mode = 0;
        }
    }
    if (arg4 == 0xc)
        mode = 2;
    if (mode == 0) {
        Explosion_Spawn(((HalVec3*)(vars)), VarAt(f32, vars, 0x8c) * 4.0f);
        HalVec3 dir;
        Sfx_RandomDirFromCamera(NULL, &dir, 0.0f, 0, 5, 1);
        Sfx_SpawnExplosionFlash(1, ((HalVec3*)(vars)), &dir, NULL, 0.1f, 0.7f, 0.15f, 1.0f);
        VarAt(u8, vars, 0x87) = 5;
        if ((crt_rand() & 1) != 0) {
            s32 count = (crt_rand() & 1) + 3;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x8c) / 2.0f, 0x87, 0, 0);
                p.x = p.x + VarAt(f32, vars, 0);
                p.y = p.y + VarAt(f32, vars, 4);
                p.z = p.z + VarAt(f32, vars, 8);
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(106.66666412353516f)) + 0.8999999761581421));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 16.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
        }
    } else if (mode == 1) {
        VarAt(u8, vars, 0x87) = 2;
        VarAt(u8, vars, 0xbc) = 1;
        Obj_SpawnCrippleTrail(vars);
    } else {
        VarAt(u8, vars, 0x87) = 2;
        VarAt(u8, vars, 0xbc) = 1;
    }
    Obj_RandomTumble(vars, 0x98, 0xa4, 6.400000095367432f, 8.0);
    if (VarAt(s16, vars, 0x8a) != 4)
        Train_PlaySfx_0(vars);
}
RE_HOOK(0x004B0747, Tie_SpawnEffects);

static const char kTieFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TIE_Fighter.c";
RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 voice, u16 pitch));

// Starts the follow-a-formation behaviour named by `name` (without the '+') and sets the AI's move flags from the actor
// record: +0xa4 -> 0x40, +0xa8 -> 0x80. Inlined twice in Tie_Handler (create and the follow command).
#define TIE_FOLLOW_FLAGS(vars, a)                                                           \
    u16 flags = 0;                                                                          \
    if (*(s32*)((a) + 0xa4) != 0)                                                           \
        flags |= 0x40;                                                                      \
    if (*(s32*)((a) + 0xa8) != 0)                                                           \
        flags |= 0x80;                                                                      \
    AiMove_SetFlags(VarAt(AiRec*, (vars), 0x38), flags, ~flags)

// 0x004AE850: TIE fighter family (actor types 0x12 interceptor, 0x13 bomber, 0x29 TIE defender, 0x43 Victory-class-style
// "v_tcc_hi" model, everything else the plain fighter). Vars: +0..0x2b ObjBody, +0x30 ModelInst*, +0x34 actor record,
// +0x38 AiRec*, +0x3c shadow, +0x40 engine emitter, +0x84 engine pitch / spin, +0x86 engine loop running, +0x87 state
// (0 new, 1 flying, 2 falling, 3 / 4 crashed on land / water, 5 vanish), +0x88 u16, +0x8a s16 variant (0 fighter, 1 interceptor,
// 2 bomber, 3 defender, 4 v_tcc_hi), +0x8c model scale, +0x90 / +0x92 / +0x94 / +0x96 list nodes (0xffff = none, +0x96 only
// when actor +0xb8 is set), +0x98 tumble axis, +0xa4 tumble rate, +0xa8..+0xbd gun state (Tie_UpdateGuns), +0xbc 1 = was hit,
// +0xbd s8 frames out of sight. obj->mem is allocated by the caller (the size assert only fires when obj->flags & 1).
// Messages: 1 / 8 create (8: clone of another TIE, `data` = SpawnAltParams), 2 destroy, 3 update, 4 draw, 5 hit,
// 6 "a shot passed" (random sidestep away from the shooter whose id is in `data`), 7 forward hit, 9 AI commands
// (0 shot parameters of the bomber, 6 relay a hit to the list with this object's id, 7 follow, 8 side change). Always returns 1.
s32 __cdecl Tie_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        u8* a = (u8*)data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        s16 variant;
        if (obj->flags & 1)
            Assert_Fail("sizeof(TIE_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTieFile, 0x2b4);
        if (obj->flags & 0x20) {
            a = (u8*)alt->clone;
            VarAt(u8*, vars, 0x34) = a;
        } else {
            VarAt(u8*, vars, 0x34) = a;
        }
        switch (*(u16*)a) {
        case 0x13:
            variant = 2;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("tie_bomber");
            break;
        case 0x12:
            variant = 1;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("tie_inter");
            break;
        case 0x29:
            variant = 3;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("tie_d");
            break;
        case 0x43:
            variant = 4;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("v_tcc_hi");
            break;
        default:
            variant = 0;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("tie_fighter");
            break;
        }
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("tie->inst != NULL", kTieFile, 0x2d5);
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FF7A0);
        if ((u16)msg == 1) {
            VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
            VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
            VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
            pathName = (const char*)a + *(s32*)(a + 0x8c);
        } else if (((u8*)alt->appearObj)[2] == 3) {      // appears at a point actor: its position and the generator's name
            memcpy(vars, alt->appearPos, 12);
            pathName = alt->name;
        } else {
            pathName = (const char*)a + *(s32*)(a + 0x8c);
            if (pathName != NULL && pathName[0] == '+') {
                memcpy(vars, alt->appearPos, 12);
            } else {
                VarAt(u32, vars, 0) = 0;
                VarAt(u32, vars, 4) = 0;
                VarAt(u32, vars, 8) = 0;
                pathName = "-";
            }
        }
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0x38d1b717;                // 1e-4: the velocity starts at (almost) zero
        VarAt(u32, vars, 0x28) = 0x38d1b717;
        VarAt(u32, vars, 0x24) = 0x38d1b717;
        Frame_ToMatrixScaled((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, (HalVec3*)(a + 0x28));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x90) = List_Insert(g_ObjLists[14], obj);
        s32 cls = *(s32*)(a + 0xb4);
        VarAt(u16, vars, 0x92) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        VarAt(u16, vars, 0x94) = List_Insert(g_ObjLists[cls != 1 ? 0 : 5], obj);
        if (*(s32*)(a + 0xb8) != 0)
            VarAt(u16, vars, 0x96) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x96) = 0xffff;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Tie_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        VarAt(s16, vars, 0x8a) = variant;
        VarAt(u8, vars, 0x86) = 0;
        if (pathName[0] == '+') {                           // follow a formation
            u8* act = VarAt(u8*, vars, 0x34);
            AiMove_StartFollow(VarAt(AiRec*, vars, 0x38), (char*)pathName + 1, *(f32*)(act + g_Difficulty * 4 + 0x90),
                               *(f32*)(act + 0xb0), *(s32*)(act + 0xac));
            TIE_FOLLOW_FLAGS(vars, VarAt(u8*, vars, 0x34));
        } else if (pathName[0] != '-') {                    // follow a spline
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kTieFile, 0x32f);
            u8* act = VarAt(u8*, vars, 0x34);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, *(f32*)(act + g_Difficulty * 4 + 0x90), *(f32*)(act + 0xa0),
                              *(u32*)(act + 0x98), *(u32*)(act + 0x9c), 0x40000000);
            AiMove_SetVariance(VarAt(AiRec*, vars, 0x38), *(f32*)(VarAt(u8*, vars, 0x34) + 0x94), 2.0f, 10.0f);
        }
        if (pathName[0] != '-') {                          // engine loop for both follow modes
            if (variant != 4)
                Tie_StartLoopSfx_7(vars);
            else
                Tie_StartLoopSfx_51(vars);
        }
        switch (VarAt(s16, vars, 0x8a)) {
        case 1: VarAt(void*, vars, 0x3c) = Shadow_Create(0.22f, 0.35f, 9); break;
        case 2: VarAt(void*, vars, 0x3c) = Shadow_Create(0.35f, 0.23f, 0xd); break;
        case 3: VarAt(void*, vars, 0x3c) = Shadow_Create(0.22f, 0.35f, 9); break;
        case 4: VarAt(void*, vars, 0x3c) = NULL; break;
        default: VarAt(void*, vars, 0x3c) = Shadow_Create(0.24f, 0.24f, 9); break;
        }
        if (VarAt(void*, vars, 0x3c) != NULL) {
            VarAt(f32, VarAt(u8*, vars, 0x3c), 0x14) = 7.0f;
            VarAt(f32, VarAt(u8*, vars, 0x3c), 0x10) = 1.0f;
        }
        VarAt(u8, vars, 0xbd) = 0;
        VarAt(f32, vars, 0x8c) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * *(f32*)(VarAt(u8*, vars, 0x34) + 0x28);
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0, (s32*)(a + 0x70));
        if (VarAt(u8, vars, 0x86) != 0)
            sndRemoveEmitter((u8*)vars + 0x40);
        if (VarAt(void*, vars, 0x3c) != NULL)
            gsys_free(VarAt(void*, vars, 0x3c));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
        switch (VarAt(u8, vars, 0x87)) {
        case 0:
            VarAt(u8, vars, 0x87) = 1;
            // fall through
        case 1:
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(VarAt(u8*, vars, 0x34) + 0xbc), 6, dt);
            Tie_UpdateGuns(vars, dt);
            break;
        case 2:
            Tie_UpdateDying(vars, dt);
            break;
        case 3:                                             // crashed on land: debris (if it was hit before), flash, bang
            if (VarAt(u8, vars, 0xbc) != 0) {
                s32 count = crt_rand() % 2 + 3;
                for (s32 i = 0; i < count; i++) {
                    HalVec3 p, v;
                    Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x8c) / 2.0f, 0x5a, 0, 0);
                    p.x = p.x + VarAt(f32, vars, 0);
                    p.y = p.y + VarAt(f32, vars, 4);
                    p.z = p.z + VarAt(f32, vars, 8);
                    Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.20000000298023224));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(160.0f)) + 0.5));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 27.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
            }
            Sfx_SpawnFlashDefault((HalVec3*)vars, NULL, NULL, 1.0f, 1.0f);
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x8c) * 4.0f);
            Shockwave_Spawn((HalVec3*)vars);
            if (VarAt(s16, vars, 0x8a) != 4)
                Tie_PlaySfx_21_A((HalVec3*)vars);
            else
                Tie_PlaySfx_21_B((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        case 4: {                                           // crashed on water: debris, smoke, splash
            s32 count = crt_rand() % 3 + 5;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x8c) / 2.0f, 0x50, 0, 0);
                p.x = p.x + VarAt(f32, vars, 0);
                p.y = p.y + VarAt(f32, vars, 4);
                p.z = p.z + VarAt(f32, vars, 8);
                Sfx_RandomRange(&v.x, 1.5f, 3.5f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.0));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
                Sfx_SpawnSmokePuff(&p, 0.1f, 0.4f);
            }
            Sfx_SpawnWaterSplash((HalVec3*)vars, 0.2f, 2.0f, 2.0f, 4.0f, 1.0f);
            Shockwave_Spawn((HalVec3*)vars);
            if (VarAt(s16, vars, 0x8a) != 4)
                Tie_PlaySfx_73_A((HalVec3*)vars);
            else
                Tie_PlaySfx_73_B((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        }
        case 5:
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u8, vars, 0xbd) = 0;
        } else {
            VarAt(u8, vars, 0xbd) = VarAt(u8, vars, 0xbd) + g_FrameTicks;
            if (VarAt(s8, vars, 0xbd) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        u8 state = VarAt(u8, vars, 0x87);
        if (state == 2) {                                   // falling: the engine pitch drops with the spin
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, *(f32*)(VarAt(u8*, vars, 0x34) + 0x28));
            if (VarAt(u8, vars, 0x86) != 0) {
                snd3d_SetEmitter((u8*)vars + 0x40, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x7f);
                u16 pitch = VarAt(u16, vars, 0x84);
                sndFXPitchBend(sndCheckEmitter((u8*)vars + 0x40), pitch);
            }
        } else if (state != 3) {
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, *(f32*)(VarAt(u8*, vars, 0x34) + 0x28));
            if (VarAt(u8, vars, 0x86) != 0)
                snd3d_SetEmitter((u8*)vars + 0x40, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x7f);
        }
        Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x8c));
        if (VarAt(void*, vars, 0x3c) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x3c));
        break;
    }
    case 6: {
        u16* other = (u16*)data;
        if (*other != 0xffff) {
            ObjFrame* of = Obj_GetFrame(*other);
            HalVec3 d;
            d.x = VarAt(f32, vars, 0) - of->pos.x;
            d.y = VarAt(f32, vars, 4) - of->pos.y;
            d.z = VarAt(f32, vars, 8) - of->pos.z;
            f32 len = hal_VecLength(&d);
            if (len > 0.0f) {
                d.x = d.x / len * 0.5f;
                d.y = d.y / len * 0.5f;
                d.z = d.z / len * 0.5f;
                AiMove_RandomOffset(VarAt(AiRec*, vars, 0x38), &d);
            }
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            if (VarAt(s16, vars, 0x8a) != 4)
                Tie_PlaySfx_2a_A((HalVec3*)vars);
            else
                Tie_PlaySfx_2a_B((HalVec3*)vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Node_Remove(VarAt(u16, vars, 0x90), obj);
                Node_Remove(VarAt(u16, vars, 0x92), obj);
                Node_Remove(VarAt(u16, vars, 0x94), obj);
                if (VarAt(u16, vars, 0x96) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x96), obj);
                List_Insert(g_ObjLists[10], obj);           // (the node id is dropped)
                Tie_SpawnEffects(vars, (u16)hit->sourceId, hit->unk_02, hit->type);
                u8* a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        return 1;
    case 9: {
        u8* d = (u8*)data;
        switch ((s8)d[0x18]) {
        case 0:                                             // bomber shot parameters
            if (*(u32*)d == 0 && VarAt(s16, vars, 0x8a) == 2) {
                f32 x = *(f32*)(d + 0xc);
                VarAt(u8, vars, 0xba) = 1;
                VarAt(u8, vars, 0xbb) = (x < 0.0f || x > 0.0f) ? 0 : 1;   // (the original tests x == 0 with the unordered case set)
                VarAt(u32, vars, 0xa8) = 0;
                VarAt(u32, vars, 0xac) = *(u32*)(d + 8);
                VarAt(u16, vars, 0xb8) = (u16)(s32)*(f32*)(d + 4);
                VarAt(u32, vars, 0xb0) = *(u32*)(d + 0x10);
                VarAt(u32, vars, 0xb4) = *(u32*)(d + 0x14);
            }
            break;
        case 6: {                                           // relay a fatal-looking hit (type 7) to the list with this object's id
            ObjHitMsg hit;
            hit.sourceId = *(u16*)d;
            hit.unk_02 = 0xffff;
            hit.type = 7;
            hit.damage = *(u16*)(d + 2);
            hit.pos = NULL;
            msg_SendToList(obj->id, 5, &hit);
            break;
        }
        case 7: {                                           // follow a formation
            const char* name = *(const char**)d;
            if (name[0] == '+') {
                u8* act = VarAt(u8*, vars, 0x34);
                AiMove_StartFollow(VarAt(AiRec*, vars, 0x38), (char*)name + 1, AiMove_GetSpeed(VarAt(AiRec*, vars, 0x38)),
                                   *(f32*)(act + 0xb0), *(s32*)(act + 0xac));
                TIE_FOLLOW_FLAGS(vars, VarAt(u8*, vars, 0x34));
            }
            break;
        }
        case 8:                                             // side change
            if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x92), obj);
                VarAt(u16, vars, 0x92) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x94), obj);
                VarAt(u16, vars, 0x94) = List_Insert(g_ObjLists[side != 1 ? 9 : 7], obj);
                if (VarAt(u16, vars, 0x96) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x96), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xb8) != 0)
                        VarAt(u16, vars, 0x96) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(VarAt(AiRec*, vars, 0x38), (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    default: break;
    }
    return 1;
}
RE_HOOK(0x004AE850, Tie_Handler);
