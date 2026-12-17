// Object type TankDroid (original src/Objects/Tankdroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004AD4BB: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl TankDroid_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004AD4BB, TankDroid_PlaySfx_21);

// 0x004AD4E3: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl TankDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004AD4E3, TankDroid_PlaySfx_2a);

// 0x004ADD33: signed XZ angle
f32 __cdecl TankDroid_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004ADD33, TankDroid_SignedAngleXZ);

// 0x004ADDD8: signed pitch angle
f32 __cdecl TankDroid_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004ADDD8, TankDroid_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004AD7AE: target selection (actor modes +0xa8 / +0xac); a hit sets the attack flag (+0xf3)
__attribute__((noinline)) void __cdecl TankDroid_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt(u8*, vars, 0x34);
    if (Ai_SelectTarget(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xa8), *(s32*)(actor + 0xac), dt) != 0)
        VarAt(u8, vars, 0xf3) = 1;
}
RE_HOOK(0x004AD7AE, TankDroid_SelectTarget);

// 0x004ADE82: hit flash timer (+0xf8) and its ramp (+0xfc)
__attribute__((noinline)) void __cdecl TankDroid_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt(f32, vars, 0xf8), &VarAt(f32, vars, 0xfc), dt);
}
RE_HOOK(0x004ADE82, TankDroid_UpdateTimers);

// 0x004AD7FE: formation following (pitch +0x58, yaw +0x54). While following, the cannon is updated every frame and a
// second gun once a target is inside 80 units (range value taken from the actor, indexed by difficulty).
__attribute__((noinline)) void __cdecl TankDroid_UpdateFollowLeader(void* vars, f32 dt)
{
    void* ai = VarAt(void*, vars, 0x38);
    if (AiGroup_Leave(ai) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x58), VarAt(f32, vars, 0x54));
        if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) == 1) {
            Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 0);
            f32 range = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xd4);
            if (AiGroup_UpdateRange(VarAt(void*, vars, 0x38), 80.0f, range) == 1)
                Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 1);
        }
        memcpy(vars, saved, sizeof saved);
    }
}
RE_HOOK(0x004AD7FE, TankDroid_UpdateFollowLeader);

// 0x004AD535: tread loop (+0xf1 = running, emitter at +0xac)
__attribute__((noinline)) void __cdecl TankDroid_StartLoopSfx_3b(void* vars)
{
    VarAt(u8, vars, 0xf1) = 1;
    Obj_StartLoopSfx(vars, 0xac, 12.0f, 0.5f, 0xf, 0x3b, 0x78, 0);
}
RE_HOOK(0x004AD535, TankDroid_StartLoopSfx_3b);

// 0x004ADE3B: second loop (+0xf0 = running, emitter at +0x68)
void __cdecl TankDroid_StartLoopSfx_4a(void* vars)
{
    if (VarAt(u8, vars, 0xf0) == 0) {
        VarAt(u8, vars, 0xf0) = 1;
        Obj_StartLoopSfx(vars, 0x68, 8.0f, 0.1f, 7, 0x4a, 0x6e, 0x28);
    }
}
RE_HOOK(0x004ADE3B, TankDroid_StartLoopSfx_4a);

// 0x004AD50B / 0x004AD570: stop the two loops (flag +0xf0 / emitter +0x68, flag +0xf1 / emitter +0xac)
__attribute__((noinline)) void __cdecl TankDroid_StopLoopSfx_A(void* vars) { Obj_StopLoopSfx(vars, 0xf0, 0x68); }
RE_HOOK(0x004AD50B, TankDroid_StopLoopSfx_A);
__attribute__((noinline)) void __cdecl TankDroid_StopLoopSfx_B(void* vars) { Obj_StopLoopSfx(vars, 0xf1, 0xac); }
RE_HOOK(0x004AD570, TankDroid_StopLoopSfx_B);

// 0x004AD59D / 0x004AD797: AI gun callbacks, forward to TankDroid_AimGun with gun index 0 / 1
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 which);
s32 __cdecl TankDroid_AimGunCallback0(GameObj* a, s32 b) { (void)b; return TankDroid_AimGun(a, 0); }
RE_HOOK(0x004AD59D, TankDroid_AimGunCallback0);
s32 __cdecl TankDroid_AimGunCallback1(GameObj* a, s32 b) { (void)b; return TankDroid_AimGun(a, 1); }
RE_HOOK(0x004AD797, TankDroid_AimGunCallback1);

// 0x004AD304: AI reset. The walk turn rate (+0xf4) comes from the actor by difficulty and must be positive.
__attribute__((noinline)) void __cdecl TankDroid_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    u8* actor = VarAt(u8*, vars, 0x34);
    VarAt(u8, vars, 0xf3) = 0;
    VarAt(f32, vars, 0xf8) = 1.0f;
    VarAt(f32, vars, 0xfc) = 0.0f;
    VarAt(f32, vars, 0xf4) = *(f32*)(actor + g_Difficulty * 4 + 0xb8);
    if (VarAt(f32, vars, 0xf4) <= 0.0f)
        Assert_Fail("tdroid->TrackingSpeed > 0.0f", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c", 0xa3);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(void*, vars, 0x34));
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xb0),
                  *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xb4),
                  *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xbc),
                  *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xc0));
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xc4), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc),
                *(s32*)(actor + 0xd0), ((void*)(TankDroid_AimGunCallback0)), 0, 10.0f, 15.0f, 0);
    Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xc4), *(s32*)(actor + 0xc8), *(s32*)(actor + 0xcc),
                *(s32*)(actor + 0xd0), ((void*)(TankDroid_AimGunCallback1)), 1, 10.0f, 15.0f, 0);
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa0));
}
RE_HOOK(0x004AD304, TankDroid_OnAiReset);

// 0x004AD5B4: AI gun callback (`which` 0 = cannon from locator "a", else machine gun from "b").
// The cannon shot gets a message (type 2) whose value (+0x18) is (10 + actor range) / 4, capped at 50, and it resets the
// fire timer +0xf8. The machine gun first turns toward the leader when the actor allows it.
s32 __cdecl TankDroid_AimGun(GameObj* obj, s32 which)
{
    void* vars = obj->mem;
    static const f32 kCannonSpread[3] = {1.0f, 1.0f, 1.5f};
    static const f32 kGunSpread[3] = {0.5f, 0.5f, 0.9f};
    ObjFrame gun;
    f32 delay;
    if (which == 0) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a")), 0, &gun, NULL, 0);
        if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 0, &delay) == 1) {
            ShotInit init;
            memset(&init, 0, sizeof init);
            init.value = (10.0f + *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xc0)) * 0.25f;
            init.flag = 0;
            if (init.value > 50.0f)
                init.value = 50.0f;
            init.type = 2;
            VarAt(f32, vars, 0xf8) = 0.0f;
            u16 shot = Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, kCannonSpread, 1, 10.0f, delay);
            msg_SendToList(shot, 10, &init);
            Obj_PlaySfx3D(((HalVec3*)(vars)), 10.0f, 0.3f, 0xd, 0x7d, 0x28);
        }
    } else {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("b")), 0, &gun, NULL, 0);
        f32 rate = *(f32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0xd4);
        if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
            Ai_TurnToLeader(VarAt(void*, vars, 0x38), &gun, 10.0f, rate);
        if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), &gun, 1, &delay) == 1) {
            Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, kGunSpread, 1, 10.0f, delay);
            Obj_PlaySfx3D(((HalVec3*)(vars)), 10.0f, 0.1f, 0x1d, 0x78, 0x28);
        }
    }
    return 0;
}
RE_HOOK(0x004AD5B4, TankDroid_AimGun);

// 0x004AD8FD: per-frame turning toward the leader / back to straight (see Atst_UpdateMove; yaw +0x54, pitch +0x58, turn
// rate +0xf4, drop +0x5c). The formation branch also limits the pitch to -10..35 degrees.
__attribute__((noinline)) void __cdecl TankDroid_UpdateMove(void* vars, f32 dt)
{
    Obj_SteerBody(vars, dt, 0x54, 0x58, 0xf4, 0x5c, -10.0f, 35.0f, false, 0.0f, TankDroid_StartLoopSfx_4a,
                  TankDroid_StopLoopSfx_A, TankDroid_SignedAngleXZ, TankDroid_SignedAnglePitch);
}
RE_HOOK(0x004AD8FD, TankDroid_UpdateMove);

static const char kTankFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Tankdroid.c";

// 0x004AC490: tank droid (model "tankdroid"; "toptrns" turns with the yaw, "barreltr" with the pitch and recoils).
// Vars: +0x30 ModelInst*, +0x34 actor, +0x38 AiRec*, +0x3c / +0x40 turret / barrel nodes, +0x44 / +0x48 their info
// records, +0x4c draw scale, +0x50 model scale, +0x54 yaw, +0x58 pitch, +0x5c aim drop, +0x60..+0x66 list nodes
// (0xffff = none), +0x68 / +0xac loop emitters (+0xf0 / +0xf1 running), +0xf2 s8 frames out of sight, +0xf3 state
// (0 new, 1 alive, 2 dying), +0xf8 / +0xfc hit flash timer and amplitude (the barrel recoils by the amplitude).
// Always returns 1.
s32 __cdecl TankDroid_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        if (obj->flags & 1)
            Assert_Fail("sizeof(TDROID_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kTankFile, 0x242);
        VarAt(u8*, vars, 0x34) = a;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("tankdroid");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("tdroid->inst != NULL", kTankFile, 0x248);
        VarAt(ModelInst*, vars, 0x30)->lodDist = (f32*)RE_ADDR(0x005FF4A0);
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x24) = 0.0f;
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0x30);
        f32 inv = 1.0f / VarAt(f32, def, 0x34);
        VarAt(f32, vars, 0x50) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x60) = List_Insert(g_ObjLists[0xe], obj);
        s32 cls = *(s32*)(a + 0xa0);
        VarAt(u16, vars, 0x62) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        VarAt(f32, vars, 0x5c) = VarAt(f32, vars, 0x50) / 0.075f * -0.54f;
        VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "toptrns", (void**)((u8*)vars + 0x44));
        if (VarAt(void*, vars, 0x3c) == NULL)
            Assert_Fail("tdroid->tnode_Guns != NULL", kTankFile, 0x265);
        VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "barreltr", (void**)((u8*)vars + 0x48));
        if (VarAt(void*, vars, 0x40) == NULL)
            Assert_Fail("tdroid->tnode_Barrels != NULL", kTankFile, 0x267);
        VarAt(u16, vars, 0x64) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0xa4) != 0)
            VarAt(u16, vars, 0x66) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x66) = 0xffff;
        VarAt(f32, vars, 0x4c) = VarAt(f32, def, 0x44) * VarAt(f32, vars, 0x50);
        VarAt(u32, vars, 0x54) = 0;
        VarAt(u32, vars, 0x58) = 0;
        VarAt(u8, vars, 0xf2) = 0;
        VarAt(u8, vars, 0xf0) = 0;
        VarAt(u8, vars, 0xf1) = 0;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)TankDroid_OnAiReset, NULL);
        const char* pathName = (const char*)a + *(s32*)(a + 0x8c);
        if (pathName[0] != '-') {
            u8* spline = Actor_Find(pathName);
            if (spline == NULL)
                Assert_Fail("Spline != NULL", kTankFile, 0x283);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), spline, *(f32*)(a + 0x90 + g_Difficulty * 4), 0, 0, 0, 0);
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 7, 0);
            TankDroid_StartLoopSfx_3b(vars);
        }
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        TankDroid_StopLoopSfx_A(vars);
        TankDroid_StopLoopSfx_B(vars);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0,
                       (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        TankDroid_UpdateTimers(vars, dt * 4.0f);
        switch (VarAt(u8, vars, 0xf3)) {
        case 0:
            VarAt(u8, vars, 0xf3) = 1;
            // fall through
        case 1:
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            TankDroid_SelectTarget(vars, dt);
            TankDroid_UpdateMove(vars, dt);
            TankDroid_UpdateFollowLeader(vars, dt);
            break;
        case 2: {
            if (1) {   // always true in the original (a disabled #if)
                s32 count = crt_rand() % 2 + 3;
                for (s32 i = 0; i < count; i++) {
                    HalVec3 p, v;
                    Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x4c) / 2.0f, 0x5a, 0, 0);
                    p.x = p.x + VarAt(f32, vars, 0);
                    p.y = p.y + VarAt(f32, vars, 4);
                    p.z = p.z + VarAt(f32, vars, 8);
                    Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(91.42857360839844f)) + 0.6000000238418579));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 27.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
            }
            Sfx_SpawnSmokeEmitter((HalVec3*)vars, -1, 1.0f, 0.7f, 1.2f, 0.5f);
            Shadow_CreateObject(vars, 8.0f * VarAt(f32, vars, 0x50), 10.0f * VarAt(f32, vars, 0x50), 0xc);
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x4c) * 5.0f);
            Shockwave_Spawn((HalVec3*)vars);
            TankDroid_PlaySfx_21((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u8, vars, 0xf2) = 0;
        } else {
            VarAt(u8, vars, 0xf2) = VarAt(u8, vars, 0xf2) + g_FrameTicks;
            if (VarAt(s8, vars, 0xf2) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        // turret yaw
        u8* node = VarAt(u8*, vars, 0x3c);
        u8* info = VarAt(u8*, vars, 0x44);
        HalMatrix* nm = (HalMatrix*)(node + 0x1c);
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxRotateY(nm, VarAt(f32, vars, 0x54));
        Obj_NodeMatrixEnd(nm, info);
        // barrel: recoil along -Z (hit flash amplitude), then pitch
        node = VarAt(u8*, vars, 0x40);
        info = VarAt(u8*, vars, 0x48);
        nm = (HalMatrix*)(node + 0x1c);
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxAddTranslation(nm, 0.0f, 0.0f, -VarAt(f32, vars, 0xfc) * 1.2f);
        hal_MtxRotateX(nm, VarAt(f32, vars, 0x58));
        Obj_NodeMatrixEnd(nm, info);
        if (VarAt(u8, vars, 0xf0) != 0)
            snd3d_SetEmitter((u8*)vars + 0x68, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x64);
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars,
                       VarAt(f32, vars, 0x50));
        Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x4c));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            u8* a = VarAt(u8*, vars, 0x34);
            Sfx_SpawnImpactByType((u8*)hit);
            TankDroid_PlaySfx_2a((HalVec3*)vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(u8, vars, 0xf3) = 2;
                Node_Remove(VarAt(u16, vars, 0x60), obj);
                Node_Remove(VarAt(u16, vars, 0x62), obj);
                Node_Remove(VarAt(u16, vars, 0x64), obj);
                if (VarAt(u16, vars, 0x66) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x66), obj);
                List_Insert(g_ObjLists[10], obj);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                TankDroid_StopLoopSfx_A(vars);
                TankDroid_StopLoopSfx_B(vars);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    case 9: {
        u8* d = (u8*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        switch (d[0x18]) {
        case 1:
            AiMove_SetPathParams(ai, *(u32*)d, d[9], d[0xa], d[8], *(u32*)(d + 4));
            break;
        case 8:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x62), obj);
                VarAt(u16, vars, 0x62) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x64), obj);
                VarAt(u16, vars, 0x64) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x66) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x66), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa4) != 0)
                        VarAt(u16, vars, 0x66) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(ai, (s16)side);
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
RE_HOOK(0x004AC490, TankDroid_Handler);
