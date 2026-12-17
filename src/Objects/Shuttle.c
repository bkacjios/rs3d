// Object type Shuttle (original src/Objects/Shuttle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004A9BB7: one-shot positional sound 0x50
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_50_A(HalVec3* pos)
{
    if (*((const u8*)pos + 0xC5) == 3)   // original: no sound in this state (byte at vars+0xC5)
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BB7, Shuttle_PlaySfx_50_A);

// 0x004A9BEF: one-shot positional sound 0x50
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_50_B(HalVec3* pos)
{
    if (*((const u8*)pos + 0xC5) == 3)   // original: no sound in this state (byte at vars+0xC5)
        return;
    Obj_PlaySfx3D(pos, 10.0f, 0.1f, 0x50, 0x78, 0x28);
}
RE_HOOK(0x004A9BEF, Shuttle_PlaySfx_50_B);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A9B34: engine loop (+0xc4 = running, emitter at +0x80); +0xc5 == 3 selects the heavier sound 0x53
__attribute__((noinline)) void __cdecl Shuttle_StartLoopSfx_39(void* vars)
{
    VarAt(u8, vars, 0xc4) = 1;
    if (VarAt(u8, vars, 0xc5) != 3)
        Obj_StartLoopSfx(vars, 0x80, 14.0f, 0.4f, 0xf, 0x39, 0x78, 0x28);
    else
        Obj_StartLoopSfx(vars, 0x80, 18.0f, 0.6f, 0xf, 0x53, 0x7f, 0x28);
}
RE_HOOK(0x004A9B34, Shuttle_StartLoopSfx_39);

// 0x004A9A7A: one-shot 0x22; kind +0xc5 == 3 is louder and closer
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_22(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    if (VarAt(u8, vars, 0xc5) != 3)
        Obj_PlaySfx3D(pos, 24.0f, 0.3f, 0x22, 0x7d, 0x50);
    else
        Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x22, 0x7f, 0x50);
}
RE_HOOK(0x004A9A7A, Shuttle_PlaySfx_22);

// 0x004A9AD7: one-shot 0x4f by kind
__attribute__((noinline)) void __cdecl Shuttle_PlaySfx_4f(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    if (VarAt(u8, vars, 0xc5) != 3)
        Obj_PlaySfx3D(pos, 18.0f, 0.1f, 0x4f, 0x78, 0x50);
    else
        Obj_PlaySfx3D(pos, 20.0f, 0.3f, 0x4f, 0x78, 0x50);
}
RE_HOOK(0x004A9AD7, Shuttle_PlaySfx_4f);


// 0x004A955E: AI gun callback of the Imperial shuttle kind 0 (also used by kind 1/2's first guns): fires only while the
// opening animation value (+0x60) is >= 90. The barrel locator alternates by +0x5c: "a_c"/"b_d" pairs, `which` 0 aims
// (re-arms the AI target), 1 flips the barrel.
__attribute__((noinline)) s32 __cdecl Shuttle_AimGun_A(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {0.4f, 0.4f, 0.8f};
    void* vars = obj->mem;
    if (VarAt(f32, vars, 0x60) >= 90.0f) {
        ObjFrame gun;
        const char* name;
        if (VarAt(s16, vars, 0x5c) == 0)
            name = "a_c";
        else
            name = "b_d";
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)(name)), which == 0 ? 0 : 1, &gun, NULL, 0);
        if (which == 0)
            Ai_SetGunTarget(VarAt(void*, vars, 0x38), 1.0f / 6.0f, 0);
        else
            VarAt(u16, vars, 0x5c) ^= 1;
        f32 rate = *(f32*)(VarAt(u8*, vars, 0x34) + 0xe0 + g_Difficulty * 4);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, 10.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
            Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, kSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(((HalVec3*)(vars)), 18.0f, 0.3f, 0x48, 0x6e, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004A955E, Shuttle_AimGun_A);

// 0x004A971F: second kind of shuttle gun callback: needs the opening value >= 70, locators "a_b" / "c_d" by +0x5c; the turn rate
// comes from actor +0xe0 for kind 1 and +0x100 otherwise.
__attribute__((noinline)) s32 __cdecl Shuttle_AimGun_B(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {1.0f, 1.0f, 1.0f};
    void* vars = obj->mem;
    if (VarAt(f32, vars, 0x60) >= 70.0f) {
        ObjFrame gun;
        const char* name = VarAt(s16, vars, 0x5c) == 0 ? "a_b" : "c_d";
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)(name)), which == 0 ? 0 : 1, &gun, NULL, 0);
        if (which == 0)
            Ai_SetGunTarget(VarAt(void*, vars, 0x38), 1.0f / 6.0f, 0);
        else
            VarAt(u16, vars, 0x5c) ^= 1;
        f32 rate;
        if (VarAt(u8, vars, 0xc5) == 1)
            rate = *(f32*)(VarAt(u8*, vars, 0x34) + 0xe0 + g_Difficulty * 4);
        else
            rate = *(f32*)(VarAt(u8*, vars, 0x34) + 0x100 + g_Difficulty * 4);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, 10.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
            Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, kSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(((HalVec3*)(vars)), 18.0f, 0.3f, 0x48, 0x6e, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004A971F, Shuttle_AimGun_B);

// 0x004A990E: heavy gun of the kind 2 shuttle ("scnd" locator, sub index +0x5c which flips every call). Fires a shell
// (weapon 0xb) and tells it who leads the group.
__attribute__((noinline)) s32 __cdecl Shuttle_AimGun_C(GameObj* obj)
{
    static const f32 kSpread[3] = {1.0f, 1.0f, 1.0f};
    void* vars = obj->mem;
    if (VarAt(f32, vars, 0x60) >= 70.0f) {
        ObjFrame gun;
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("scnd")), VarAt(s16, vars, 0x5c), &gun, NULL, 0);
        VarAt(u16, vars, 0x5c) ^= 1;
        f32 rate = *(f32*)(VarAt(u8*, vars, 0x34) + 0x100 + g_Difficulty * 4);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, 5.0f, rate);
        f32 delay;
        if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 1, &delay) == 1) {
            u16 shell = Ai_FireWeapon(VarAt(void*, vars, 0x38), 0xb, &gun, kSpread, 0, 5.0f, delay);
            ShellInit init;
            init.type = 0;
            init.p8 = 0.0f;
            init.life = 0.0f;
            init.pC = 0.0f;
            init.minusOne = -1.0f;
            init.mode = 1;
            init.leader = AiGroup_GetLeader(VarAt(void*, vars, 0x38));
            msg_SendToList(shell, 10, &init);
            Obj_PlaySfx3D(((HalVec3*)(vars)), 18.0f, 0.3f, 0x30, 0x78, 0x50);
        }
    }
    return 0;
}
RE_HOOK(0x004A990E, Shuttle_AimGun_C);

// 0x004A9295: AI reset by kind (+0xc5): 0 uses gun A, 1 gun B, 2 gun B plus the heavy gun C on slot 1.
__attribute__((noinline)) void __cdecl Shuttle_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt(u16, vars, 0x5e) = 0;
    VarAt(u16, vars, 0x5c) = 0;
    u8* a = VarAt(u8*, vars, 0x34);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(a + 0x6c)), a);
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xbc));
    u8 kind = VarAt(u8, vars, 0xc5);
    void* ai = VarAt(void*, vars, 0x38);
    if (kind == 0 || kind == 1) {
        Ai_InitWander(ai, *(f32*)(a + g_Difficulty * 4 + 0xc8), *(f32*)(a + g_Difficulty * 4 + 0xcc),
                      *(f32*)(a + g_Difficulty * 4 + 0xc8), *(f32*)(a + g_Difficulty * 4 + 0xcc));
        Ai_SetupGun(ai, *(s32*)(a + 0xd0), *(s32*)(a + 0xd4), *(s32*)(a + 0xd8), *(s32*)(a + 0xdc),
                    ((void*)(kind == 0 ? Shuttle_AimGun_A : Shuttle_AimGun_B)), 0, 10.0f, 15.0f, 0);
    } else if (kind == 2) {
        Ai_InitWander(ai, *(f32*)(a + g_Difficulty * 4 + 0xcc), *(f32*)(a + g_Difficulty * 4 + 0xd0),
                      *(f32*)(a + g_Difficulty * 4 + 0xcc), *(f32*)(a + g_Difficulty * 4 + 0xd0));
        Ai_SetupGun(ai, *(s32*)(a + 0xd4), *(s32*)(a + 0xd8), *(s32*)(a + 0xdc), *(s32*)(a + 0xe0),
                    ((void*)(Shuttle_AimGun_B)), 0, 10.0f, 15.0f, 0);
        Ai_SetupGun(ai, *(s32*)(a + 0xf0), *(s32*)(a + 0xf4), *(s32*)(a + 0xf8), *(s32*)(a + 0xfc),
                    ((void*)(Shuttle_AimGun_C)), 1, 5.0f, 50.0f, 0);
    }
}
RE_HOOK(0x004A9295, Shuttle_OnAiReset);

// 0x004A9C27: eased opening timer: +0x68 is the rate (positive opens, negative closes), +0x64 the phase 0..1 and
// +0x60 the opening angle = (1 - (cos(pi * phase) + 1) / 2) * 110 degrees. The rate clears when a limit is reached.
__attribute__((noinline)) void __cdecl Shuttle_UpdateTimers(void* vars, f32 dt)
{
    f32* rate = &VarAt(f32, vars, 0x68);
    f32* phase = &VarAt(f32, vars, 0x64);
    if ((*rate) <= 0.0f) {
        if ((*rate) < 0.0f) {
            (*phase) = (*rate) * dt + (*phase);
            if ((*phase) < 0.0f) {
                (*phase) = 0.0f;
                (*rate) = 0.0f;
            }
            VarAt(f32, vars, 0x60) = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 110.0));
        }
    } else {
        (*phase) = (*rate) * dt + (*phase);
        if (1.0f < (*phase)) {
            (*phase) = 1.0f;
            (*rate) = 0.0f;
        }
        VarAt(f32, vars, 0x60) = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 110.0));
    }
}
RE_HOOK(0x004A9C27, Shuttle_UpdateTimers);

// 0x004AA13E: state 2 (falling wreck): moves by the velocity, ends (state 3) near a target or on the ground, gains 2.2/s
// downward speed and tumbles about the axis +0x70 at +0x7c.
__attribute__((noinline)) void __cdecl Shuttle_UpdateDying(void* vars, f32 dt)
{
    if (VarAt(s16, vars, 0x5e) != 2)
        return;
    VarAt(f32, vars, 0) = VarAt(f32, vars, 0x24) * dt + VarAt(f32, vars, 0);
    VarAt(f32, vars, 4) = VarAt(f32, vars, 0x28) * dt + VarAt(f32, vars, 4);
    VarAt(f32, vars, 8) = VarAt(f32, vars, 0x2c) * dt + VarAt(f32, vars, 8);
    if (Ai_FindTargetNear(VarAt(void*, vars, 0x38), dt, 100) == 1)
        VarAt(u16, vars, 0x5e) = 3;
    VarAt(f32, vars, 0x28) = 2.2f * dt + VarAt(f32, vars, 0x28);
    f32 ground = World_GetHeight(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache, NULL);
    if (ground < VarAt(f32, vars, 4)) {
        VarAt(f32, vars, 4) = ground;
        VarAt(u16, vars, 0x5e) = 3;
    }
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, ((HalVec3*)(((u8*)(vars)) + 0x70)), -VarAt(f32, vars, 0x7c));
    HalVec3 out;
    hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0xc)), &out);
    VarAt(f32, vars, 0xc) = out.x;
    VarAt(f32, vars, 0x10) = out.y;
    VarAt(f32, vars, 0x14) = out.z;
    hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0x18)), &out);
    VarAt(f32, vars, 0x18) = out.x;
    VarAt(f32, vars, 0x1c) = out.y;
    VarAt(f32, vars, 0x20) = out.z;
}
RE_HOOK(0x004AA13E, Shuttle_UpdateDying);

// 0x004A9D3F: effects when the shuttle is hit (arg4 == 0xc: only the tumble): the kill (state 0) starts the tumble state
// +0x5e = 4, with an explosion, a ring shockwave (smaller when +0xc5 is set), smoke and 5..9 debris pieces; mode 1 (damaged)
// sets +0x5e = 2 and starts a smoke / fire trail. Both then pick a random tumble axis (+0x70) and rate (+0x7c).
__attribute__((noinline)) void __cdecl Shuttle_SpawnEffects(void* vars, s32 arg2, s32 arg3, s32 arg4)
{
    (void)arg2;
    (void)arg3;
    s32 mode = 0;
    if (arg4 == 0xc)
        mode = 2;
    if (mode == 0) {
        f32 size = VarAt(f32, vars, 0x4c);
        Explosion_Spawn(((HalVec3*)(vars)), size * 4.0f);
        VarAt(u16, vars, 0x5e) = 4;
        u8 frame[0x30];
        hal_MemCopy(frame, vars, 0x30);
        f32 velScale = VarAt(u8, vars, 0xc5) == 0 ? 1.0f : 0.6f;
        *(f32*)(frame + 0x24) = size * velScale;
        *(f32*)(frame + 0x28) = size * velScale;
        *(f32*)(frame + 0x2c) = size * velScale;
        Sfx_SpawnShockwave(2, frame, NULL, size * 0.8f, size * 1.2f, 0.5f);
        Sfx_SpawnSmokeEmitter(((HalVec3*)(vars)), 0xffff, 1.0f, 0.7f, 1.2f, 0.5f);
        s32 count = crt_rand() % 5 + 5;
        for (s32 i = 0; i < count; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x4c) / 2.0f, 0x87, 0, 0);
            p.x = p.x + VarAt(f32, vars, 0);
            p.y = p.y + VarAt(f32, vars, 4);
            p.z = p.z + VarAt(f32, vars, 8);
            Sfx_RandomRange(&v.x, 3.0f, 4.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 1.0));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 40.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
    } else if (mode == 1) {
        VarAt(u16, vars, 0x5e) = 2;
        Obj_SpawnCrippleTrail(vars);
    } else {
        VarAt(u16, vars, 0x5e) = 2;
    }
    Obj_RandomTumble(vars, 0x70, 0x7c, 16.0f, 4.0);
}
RE_HOOK(0x004A9D3F, Shuttle_SpawnEffects);

// ---- round 10: the message handler -----------------------------------------------------------------------------

static const char kShuttleFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shuttle.c";
typedef void(__cdecl* ShuttleFreeGlowsFn)(u8* glow, ModelInst* inst);   // Sfx_FreeGlows takes the instance (the annotated prototype lists one)

// The wing nodes rock about Z by the opening angle (+0x60), the second wing the other way. (Obj_NodeMatrixBegin / End
// are the common pivot / scale / quaternion and offset parts.)
static inline void Shuttle_PoseWing(u8* node, u8* info, f32 angle)
{
    HalMatrix* m = (HalMatrix*)(node + 0x1c);
    Obj_NodeMatrixBegin(m, info);
    hal_MtxRotateZ(m, angle);
    Obj_NodeMatrixEnd(m, info);
}

// 0x004A7A20: message handler of the Imperial shuttles. The actor type picks the kind (+0xc5): 0x24 shuttle ("imp_shuttle"),
// 0x2c "v_hls_hi" (1), 0x48 "mshuttle" (2), 0x4d "raptor" (3, no wing nodes).
// Vars: +0x30 model, +0x34 actor, +0x38 AI, +0x3c/+0x40 wing nodes (infos +0x44/+0x48), +0x4c draw radius, +0x50 scale,
// +0x54/+0x56/+0x58/+0x5a object list nodes, +0x5c gun flip, +0x5e state (0 parked, 1 flying, 2 falling wreck, 3 gone with
// an explosion, 4 gone), +0x60 opening angle, +0x64 / +0x68 opening phase / rate, +0x6c frames out of sight, +0x70 tumble
// axis, +0x7c tumble rate, +0x80 engine loop emitter (+0xc4 running), +0xc5 kind, +0xc8 glows.
s32 __cdecl Shuttle_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        u8* a = (u8*)data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        s32 kind = 0;
        if (obj->flags & 1)
            Assert_Fail("sizeof(SHUTTLE_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kShuttleFile, 0x2d4);
        if (!(obj->flags & 0x20)) {
            VarAt(u8*, vars, 0x34) = a;
            VarAt(u32, vars, 0) = *(u32*)(a + 0x10);
            VarAt(u32, vars, 4) = *(u32*)(a + 0x14);
            VarAt(u32, vars, 8) = *(u32*)(a + 0x18);
            pathName = (const char*)a + *(s32*)(a + 0x8c);
        } else {
            a = (u8*)alt->clone;
            VarAt(u8*, vars, 0x34) = a;
            if (((u8*)alt->appearObj)[2] == 3) {
                memcpy(vars, alt->appearPos, 12);
                pathName = alt->name;
            } else {
                VarAt(u32, vars, 0) = 0;
                VarAt(u32, vars, 4) = 0;
                VarAt(u32, vars, 8) = 0;
                pathName = "-";
            }
        }
        switch (*(u16*)a) {
        case 0x24:
            kind = 0;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("imp_shuttle");
            break;
        case 0x2c:
            kind = 1;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("v_hls_hi");
            break;
        case 0x48:
            kind = 2;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("mshuttle");
            break;
        case 0x4d:
            kind = 3;
            VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("raptor");
            break;
        default: break;
        }
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("shuttle->inst != NULL", kShuttleFile, 0x306);
        *(u16*)((u8*)VarAt(ModelInst*, vars, 0x30) + 8) |= 0x40;
        *(u32*)((u8*)VarAt(ModelInst*, vars, 0x30) + 4) = RE_ADDR(0x005FEDD8);
        VarAt(u8, vars, 0xc5) = (u8)kind;
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0x38d1b717;                // 1e-4 in each velocity component
        VarAt(u32, vars, 0x28) = 0x38d1b717;
        VarAt(u32, vars, 0x24) = 0x38d1b717;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x50) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        if (VarAt(u8, vars, 0xc5) != 3) {
            VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "wngrot_a", (void**)((u8*)vars + 0x44));
            if (VarAt(void*, vars, 0x3c) == NULL)
                Assert_Fail("shuttle->tnode_Wing1 != NULL", kShuttleFile, 0x31d);
            VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "wngrot_b", (void**)((u8*)vars + 0x48));
            if (VarAt(void*, vars, 0x40) == NULL)
                Assert_Fail("shuttle->tnode_Wing2 != NULL", kShuttleFile, 0x31f);
        }
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        s32 cls = *(s32*)(a + 0xbc);
        VarAt(u16, vars, 0x54) = List_Insert(g_ObjLists[14], obj);
        VarAt(u16, vars, 0x56) = List_Insert(g_ObjLists[0x19 - (cls != 1)], obj);
        VarAt(u16, vars, 0x58) = List_Insert(g_ObjLists[5 - 5 * (cls != 1)], obj);
        if (*(s32*)(a + 0xc0) != 0)
            VarAt(u16, vars, 0x5a) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x5a) = 0xffff;
        VarAt(f32, vars, 0x4c) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * *(f32*)(VarAt(u8*, vars, 0x34) + 0x28);
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Shuttle_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        if (pathName[0] == '+') {                           // follow the "+area" a leader pointed at
            u16 flags = 0;
            AiMove_StartFollow(VarAt(AiRec*, vars, 0x38), (char*)pathName + 1, *(f32*)(VarAt(u8*, vars, 0x34) + 0x90),
                               *(f32*)(VarAt(u8*, vars, 0x34) + 0xac), *(s32*)(VarAt(u8*, vars, 0x34) + 0xa8));
            if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa0) != 0)
                flags |= 0x40;
            if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa4) != 0)
                flags |= 0x80;
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), flags, (u16)~flags);
        } else if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kShuttleFile, 0x34b);
            u8* act = VarAt(u8*, vars, 0x34);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, *(f32*)(act + 0x90), *(f32*)(act + 0x9c),
                              *(u32*)(act + 0x94), *(u32*)(act + 0x98), 0x3f000000);   // (last argument is the float 0.5)
            VarAt(u16, vars, 0x5e) = 1;
            u32 flags = 2;
            if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xb8) != 0)
                flags |= 8;
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), (u16)flags, 0);
            if (*(s32*)((u8*)VarAt(u8*, vars, 0x34) + 0xb4) != 0)
                AiMove_ResetBlend(VarAt(AiRec*, vars, 0x38));
        }
        VarAt(u32, vars, 0x6c) = 0;
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xb0) != 0) {      // starts with the wings open
            VarAt(f32, vars, 0x60) = 110.0f;
            VarAt(f32, vars, 0x64) = 1.0f;
        } else {
            VarAt(u32, vars, 0x60) = 0;
            VarAt(u32, vars, 0x64) = 0;
        }
        VarAt(u32, vars, 0x68) = 0;
        Shuttle_StartLoopSfx_39(vars);
        Sfx_AttachCraftGlows((u8*)vars + 0xc8, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY: {
        if (VarAt(u8, vars, 0xc4) == 1)                     // (the running flag stays set)
            sndRemoveEmitter((u8*)vars + 0x80);
        u8* a = VarAt(u8*, vars, 0x34);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0, (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        ((ShuttleFreeGlowsFn)Sfx_FreeGlows)((u8*)vars + 0xc8, VarAt(ModelInst*, vars, 0x30));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
        switch (VarAt(s16, vars, 0x5e)) {
        case 0:
            Shuttle_UpdateTimers(vars, dt);
            break;
        case 1:
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            Shuttle_UpdateTimers(vars, dt);
            switch (VarAt(u8, vars, 0xc5)) {
            case 0:
            case 1:
                Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(VarAt(u8*, vars, 0x34) + 0xc4), 6, dt);
                if (Ai_TargetInPlayerRange(VarAt(AiRec*, vars, 0x38)) == 1)
                    Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
                break;
            case 2: {
                u8* a = VarAt(u8*, vars, 0x34);
                Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0xc4), *(s32*)(a + 0xc8), dt);
                if (Ai_TargetInPlayerRange(VarAt(AiRec*, vars, 0x38)) == 1)
                    Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
                if (Ai_TargetInCone(VarAt(AiRec*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xec),
                                    *(f32*)(a + g_Difficulty * 4 + 0xe8)) == 1)
                    Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 1);
                break;
            }
            default: break;
            }
            break;
        case 2:
            Shuttle_UpdateDying(vars, dt);
            break;
        case 3: {                                           // landed wreck: debris, smoke, flash, shockwave and a big explosion
            s32 count = crt_rand() % 5 + 5;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x4c) / 2.0f, 0x5a, 0, 0);
                p.x = p.x + VarAt(f32, vars, 0);
                p.y = p.y + VarAt(f32, vars, 4);
                p.z = p.z + VarAt(f32, vars, 8);
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 1.0));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 40.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Sfx_SpawnSmokeEmitter((HalVec3*)vars, 0xffff, 2.0f, 1.5f, 1.2f, 0.8f);
            Sfx_SpawnFlashDefault((HalVec3*)vars, NULL, NULL, 2.5f, 1.0f);
            u8 frame[0x30];
            hal_MemCopy(frame, vars, 0x30);
            f32 velScale = VarAt(u8, vars, 0xc5) == 0 ? 1.0f : 0.6f;
            *(f32*)(frame + 0x24) = VarAt(f32, vars, 0x4c) * velScale;
            *(f32*)(frame + 0x28) = VarAt(f32, vars, 0x4c) * velScale;
            *(f32*)(frame + 0x2c) = VarAt(f32, vars, 0x4c) * velScale;
            Sfx_SpawnShockwave(2, frame, NULL, VarAt(f32, vars, 0x4c) * 0.8f, VarAt(f32, vars, 0x4c) * 1.2f, 0.5f);
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x4c) * 4.0f);
            Shuttle_PlaySfx_22(vars);
            Obj_Delete(obj->id);
            return 1;
        }
        case 4:
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u32, vars, 0x6c) = 0;
        } else {
            VarAt(s32, vars, 0x6c) = VarAt(s32, vars, 0x6c) + g_FrameTicks;
            if (VarAt(s32, vars, 0x6c) > 0x14) {            // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        if (VarAt(u8, vars, 0xc8) != 0xff)
            Sfx_AnimateGlows((u8*)vars + 0xc8, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        if (VarAt(u8, vars, 0xc5) != 3) {
            Shuttle_PoseWing(VarAt(u8*, vars, 0x3c), VarAt(u8*, vars, 0x44), VarAt(f32, vars, 0x60));
            Shuttle_PoseWing(VarAt(u8*, vars, 0x40), VarAt(u8*, vars, 0x48), -VarAt(f32, vars, 0x60));
        }
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x50));
        if (Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x4c)) != 0 &&
            VarAt(u8, vars, 0xc8) != 0xff)
            Sfx_DrawGlows((u8*)vars + 0xc8, VarAt(ModelInst*, vars, 0x30), (u8*)data);
        if (VarAt(u8, vars, 0xc4) == 1)
            snd3d_SetEmitter((u8*)vars + 0x80, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x6e);
        break;
    }
    case 6: {                                               // collision with another object: nudge the AI away from it
        u16* other = (u16*)data;
        if (*other != 0xffff) {
            f32* at = (f32*)Obj_GetFrame(*other);
            HalVec3 away;
            away.x = VarAt(f32, vars, 0) - at[0];
            away.y = VarAt(f32, vars, 4) - at[1];
            away.z = VarAt(f32, vars, 8) - at[2];
            f32 len = hal_VecLength(&away);
            if (len > 0.0f) {
                away.x = away.x / len * 0.2f;
                away.y = away.y / len * 0.2f;
                away.z = away.z / len * 0.2f;
                AiMove_RandomOffset(VarAt(AiRec*, vars, 0x38), &away);
            }
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            if (hit->pos != NULL) {
                f32 at[3];
                Sfx_BacktrackPos(hit->pos, NULL, at, 0.2f);
                if (hit->type != 0xc) {
                    Sfx_SpawnSmokePuff((HalVec3*)at, 0.05f, 0.2f);
                    Explosion_Spawn((HalVec3*)at, 0.2f);
                } else {
                    Fireball_Spawn((HalVec3*)at, 0.4f);
                }
            }
            Shuttle_PlaySfx_4f(vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Shuttle_SpawnEffects(vars, (u16)hit->sourceId, hit->unk_02, hit->type);
                Node_Remove(VarAt(u16, vars, 0x54), obj);
                Node_Remove(VarAt(u16, vars, 0x56), obj);
                Node_Remove(VarAt(u16, vars, 0x58), obj);
                if (VarAt(u16, vars, 0x5a) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x5a), obj);
                List_Insert(g_ObjLists[10], obj);             // (the node id is dropped)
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
    case 9: {
        u8* d = (u8*)data;
        switch ((s8)d[0x18]) {
        case 0:                                             // user event: param 1 picks closing (0) / opening, param 2 the time
            if (*(u32*)d == 1) {
                if ((s32)*(f32*)(d + 4) == 0) {
                    if (!(*(f32*)(d + 8) > 0.0f))
                        Assert_Fail("ev->Kind.User.Param2 > 0.0f", kShuttleFile, 0x4ab);
                    VarAt(f32, vars, 0x68) = -1.0f / *(f32*)(d + 8);
                    Shuttle_PlaySfx_50_B((HalVec3*)vars);
                } else {
                    if (!(*(f32*)(d + 8) > 0.0f))
                        Assert_Fail("ev->Kind.User.Param2 > 0.0f", kShuttleFile, 0x4b2);
                    VarAt(f32, vars, 0x68) = 1.0f / *(f32*)(d + 8);
                    Shuttle_PlaySfx_50_A((HalVec3*)vars);
                }
            }
            break;
        case 1:                                             // new path parameters
            AiMove_SetPathParams(VarAt(AiRec*, vars, 0x38), *(u32*)d, d[9], d[0xa], d[8], *(u32*)(d + 4));
            break;
        case 6:                                             // a fatal hit (type 7) for the object, unless it is the heavy kind
            if (VarAt(u8, vars, 0xc5) != 2) {
                ObjHitMsg hit;
                hit.sourceId = *(s16*)d;
                hit.unk_02 = 0xffff;
                hit.type = 7;
                hit.damage = *(u16*)(d + 2);
                hit.pos = NULL;
                msg_SendToList(obj->id, 5, &hit);
            }
            break;
        case 7: {                                           // follow a "+area" at the current speed
            const char* name = *(const char**)d;
            if (name[0] == '+') {
                u16 flags = 0;
                AiMove_StartFollow(VarAt(AiRec*, vars, 0x38), (char*)name + 1, AiMove_GetSpeed(VarAt(AiRec*, vars, 0x38)),
                                   *(f32*)(VarAt(u8*, vars, 0x34) + 0xac), *(s32*)(VarAt(u8*, vars, 0x34) + 0xa8));
                if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa0) != 0)
                    flags |= 0x40;
                if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa4) != 0)
                    flags |= 0x80;
                AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), flags, (u16)~flags);
            }
            break;
        }
        case 8:                                             // side change
            if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x56), obj);
                VarAt(u16, vars, 0x56) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x58), obj);
                VarAt(u16, vars, 0x58) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x5a) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x5a), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xc0) != 0)
                        VarAt(u16, vars, 0x5a) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(VarAt(AiRec*, vars, 0x38), (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004A7A20, Shuttle_Handler);
