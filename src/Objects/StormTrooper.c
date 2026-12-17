// Object type Trooper (original src/Objects/StormTrooper.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004ABCC2: one-shot positional sound 0x4e
__attribute__((noinline)) void __cdecl Trooper_PlaySfx_4e(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x4e, 0x78, 0x3C);
}
RE_HOOK(0x004ABCC2, Trooper_PlaySfx_4e);

// 0x004ABCEA: one-shot positional sound 0xc
__attribute__((noinline)) void __cdecl Trooper_PlaySfx_c(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0xc, 0x78, 0x3C);
}
RE_HOOK(0x004ABCEA, Trooper_PlaySfx_c);

// 0x004AC2E3: signed XZ angle
f32 __cdecl Trooper_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004AC2E3, Trooper_SignedAngleXZ);

// 0x004AC388: signed pitch angle
f32 __cdecl Trooper_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004AC388, Trooper_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004ABDD2: target selection (actor mode +0xa8, second mode 6 = unchanged); a hit sets the attack state (+0x64)
__attribute__((noinline)) void __cdecl Trooper_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt(u8*, vars, 0x34);
    if (Ai_SelectTarget(VarAt(void*, vars, 0x38), *(s32*)(actor + 0xa8), 6, dt) != 0)
        VarAt(u16, vars, 0x64) = 1;
}
RE_HOOK(0x004ABDD2, Trooper_SelectTarget);

// 0x004ABE94: formation following (pitch +0x4c, yaw +0x48). When the group code reports a follow the attack state
// (+0x64) is set to 3. The original also has a never taken else branch calling Trooper_UpdateFollowGun (0x4ABE16):
// the condition is the constant 1 (macro leftover).
void __cdecl Trooper_UpdateFollowGun(void* vars, f32 dt);
__attribute__((noinline)) void __cdecl Trooper_UpdateFollowLeader(void* vars, f32 dt)
{
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x4c), VarAt(f32, vars, 0x48));
        if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) == 1) {
            if (1)
                VarAt(u16, vars, 0x64) = 3;
            else
                Trooper_UpdateFollowGun(vars, dt);
        }
        memcpy(vars, saved, sizeof saved);
    }
}
RE_HOOK(0x004ABE94, Trooper_UpdateFollowLeader);

// 0x004AAA7E: sends message 0xc (reset) to every object in list 30 (the troopers)
void __cdecl Trooper_RespawnAll() { msg_SendToList(g_ObjLists[30], 0xc, NULL); }
RE_HOOK(0x004AAA7E, Trooper_RespawnAll);

static const char kTrooperFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\StormTrooper.c";

// 0x004ABD12: AI gun callback. The shot leaves from the object frame lowered by 2.4 * scale (+0x44), after turning toward
// the leader (45 degrees per second).
s32 __cdecl Trooper_GunCallback(GameObj* obj)
{
    static const f32 kSpread[3] = {0.5f, 0.5f, 0.5f};
    void* vars = obj->mem;
    u8 frameBuf[0x30];   // the original copies 12 dwords of the object body
    memcpy(frameBuf, vars, sizeof frameBuf);
    ObjFrame* gun = ((ObjFrame*)(frameBuf));
    gun->pos.y = gun->pos.y - 2.4f * VarAt(f32, vars, 0x44);
    Ai_TurnToLeader(VarAt(void*, vars, 0x38), gun, 10.0f, 45.0f);
    f32 delay;
    if (AiMove_GunAimSpeed(VarAt(void*, vars, 0x38), gun, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 6, gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(((HalVec3*)(vars)), 12.0f, 0.8f, 0x1d, 0x6e, 0x28);
    }
    return 0;
}
RE_HOOK(0x004ABD12, Trooper_GunCallback);

// 0x004ABB89: AI reset. Move speed (+0x58) comes from the actor; the single gun is only set up while +0x60 is 0.
void __cdecl Trooper_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt(u16, vars, 0x64) = 0;
    VarAt(u32, vars, 0x58) = *(u32*)(VarAt(u8*, vars, 0x34) + 0x90);
    if (VarAt(f32, vars, 0x58) <= 0.0f)
        Assert_Fail("trooper->MoveSpeed > 0.0f", kTrooperFile, 0x9a);
    VarAt(f32, vars, 0x5c) = 10.0f;
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(void*, vars, 0x34));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa0));
    if (VarAt(s16, vars, 0x60) == 0) {
        u8* a = VarAt(u8*, vars, 0x34);
        Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(a + g_Difficulty * 4 + 0xac), *(f32*)(a + g_Difficulty * 4 + 0xb0),
                      *(f32*)(a + g_Difficulty * 4 + 0xb4), *(f32*)(a + g_Difficulty * 4 + 0xb8));
        Ai_SetupGun(VarAt(void*, vars, 0x38), 0x3f800000, 0, 0x3f800000, 0, ((void*)(Trooper_GunCallback)), 0,
                    10.0f, 15.0f, 0);
    }
}
RE_HOOK(0x004ABB89, Trooper_OnAiReset);

// 0x004ABF58: turning like the walkers, without sounds, drop or clamps (yaw +0x48, pitch +0x4c, rate +0x5c)
__attribute__((noinline)) void __cdecl Trooper_UpdateMove(void* vars, f32 dt)
{
    Obj_SteerBody(vars, dt, 0x48, 0x4c, 0x5c, ~0u, -1e30f, 1e30f, false, 0.0f, NULL, NULL, Trooper_SignedAngleXZ,
                  Trooper_SignedAnglePitch);
}
RE_HOOK(0x004ABF58, Trooper_UpdateMove);

// 0x004AC3EB: swaps in the running ("gt_strun") or stand-and-shoot ("gt_stsht", arg 0) model
__attribute__((noinline)) void __cdecl Trooper_SwapModel(void* vars, s32 arg2)
{
    Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
    const char* name = arg2 == 0 ? "gt_stsht" : "gt_strun";
    VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(name);
    if (VarAt(ModelInst*, vars, 0x30) == NULL)
        Assert_Fail("trooper->inst", kTrooperFile, 0x1ab);
    Obj_Get(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198))->inst = VarAt(ModelInst*, vars, 0x30);
    Frame_ToMatrix(((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28)), ((ObjFrame*)(vars)), VarAt(f32, vars, 0x44));
}
RE_HOOK(0x004AC3EB, Trooper_SwapModel);

// 0x004ABE16: the trooper keeps its gun armed while the leader's target is in the player's range: (re)arms gun 0 with
// the fixed timings (1.0, 0, 1.0, 0) and fires through Trooper_GunCallback.
__attribute__((noinline)) void __cdecl Trooper_UpdateFollowGun(void* vars, f32 dt)
{
    if (Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInPlayerRange(VarAt(void*, vars, 0x38)) == 1) {
        Ai_SetupGun(VarAt(void*, vars, 0x38), 0x3f800000, 0, 0x3f800000, 0, ((void*)(Trooper_GunCallback)), 0, 10.0f,
                    15.0f, 0);
        Ai_UpdateGun(VarAt(void*, vars, 0x38), dt, 0, 0);
    }
}
RE_HOOK(0x004ABE16, Trooper_UpdateFollowGun);

// Texture animation bindings of the original (src/main/tex_anim.c prototypes: cdecl, 16-bit index).
RE_FUNC(0x0048C4B3, void, __cdecl, TexAnim_SetSpeed_, (u16 idx, f32 fps));
RE_FUNC(0x0048C4F0, u32, __cdecl, TexAnim_GetFrame_, (u16 idx));
// Texture animation ids (u16 array): [0] / [1] stormtrooper run and shoot sheets, [2] rebel pilot, [4] civilian, [6] imperial worker.
#define g_TrooperAnimIds RE_ARRAY(0x007041B0, u16)

// 0x004AAAA0: stormtrooper and other infantry. Vars (see the Trooper_* helpers): +0x30 ModelInst*, +0x34 actor record,
// +0x38 AiRec*, +0x3c shadow, +0x40 draw scale, +0x44 model scale, +0x48 / +0x4c yaw / pitch, +0x50 / +0x52 / +0x54 /
// +0x56 list nodes (0xffff = none), +0x58 move speed, +0x5c turn rate, +0x60 s16 kind (0 stormtrooper, 1 rebel, 2 civilian,
// 3 imperial worker; from the actor type 0x3b / 0x3c / other / 0x50), +0x62 s16 run animation frame, +0x64 s16 state
// (0 new, 1 walking, 2 dying, 3 stopping to shoot (animation 0x7041b0), 4 shooting (animation 0x7041b2)), +0x66 gun
// armed flag, +0x67 s8 frames out of sight. Always returns 1.
// Messages: 1 / 8 create (8: clone, `data` = SpawnAltParams), 2 destroy, 3 update, 4 draw, 5 hit, 7 forward hit, 9 AI
// commands (1 path params, 8 side change, 9 remove at once).
s32 __cdecl Trooper_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        u8* a = (u8*)data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        const char* modelName;
        obj->flags |= 0x100;
        const f32 animRate = 12.0f;
        if ((obj->flags & 0x20) == 0) {
            VarAt(u8*, vars, 0x34) = a;
            VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
            VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
            VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
            pathName = (const char*)a + *(s32*)(a + 0x8c);
        } else {
            a = (u8*)alt->clone;
            VarAt(u8*, vars, 0x34) = a;
            u8 where = ((u8*)alt->appearObj)[2];
            if (where == 3 || (where > 5 && where <= 7)) {  // point (3) or roam area (6, 7): start at its position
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
        case 0x3b:
            modelName = "gt_strun";
            VarAt(u16, vars, 0x60) = 0;
            TexAnim_SetSpeed_(g_TrooperAnimIds[0], animRate * *(f32*)(a + 0x90));
            TexAnim_SetSpeed_(g_TrooperAnimIds[1], animRate * *(f32*)(a + 0x90));
            break;
        case 0x3c:
            modelName = "gt_rprun";
            VarAt(u16, vars, 0x60) = 1;
            TexAnim_SetSpeed_(g_TrooperAnimIds[2], animRate * *(f32*)(a + 0x90));
            break;
        case 0x50:
            modelName = "gt_iburun";
            VarAt(u16, vars, 0x60) = 3;
            TexAnim_SetSpeed_(g_TrooperAnimIds[6], animRate * *(f32*)(a + 0x90));
            break;
        default:
            modelName = "gt_civrun";
            VarAt(u16, vars, 0x60) = 2;
            TexAnim_SetSpeed_(g_TrooperAnimIds[4], animRate * *(f32*)(a + 0x90));
            break;
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(modelName);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("trooper->inst != NULL", kTrooperFile, 0x211);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x24) = 0.0f;
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0x30);
        f32 inv = 1.0f / VarAt(f32, def, 0x34);
        VarAt(f32, vars, 0x44) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x50) = List_Insert(g_ObjLists[14], obj);
        s32 cls = *(s32*)(a + 0xa0);
        VarAt(u16, vars, 0x52) = List_Insert(g_ObjLists[0x17 - (cls != 1)], obj);
        VarAt(u16, vars, 0x54) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0xa4) != 0)
            VarAt(u16, vars, 0x56) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x56) = 0xffff;
        List_Insert(g_ObjLists[0x11], obj);               // (the node id is not kept)
        VarAt(f32, vars, 0x40) = VarAt(f32, def, 0x44) * VarAt(f32, vars, 0x44);
        VarAt(u32, vars, 0x48) = 0;
        VarAt(u32, vars, 0x4c) = 0;
        VarAt(u16, vars, 0x62) = 0;
        VarAt(u8, vars, 0x67) = 0;
        VarAt(u32, vars, 0x68) = 0;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Trooper_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("LinkObj != NULL", kTrooperFile, 0x242);
            switch (link[2]) {
            case 3:                                       // follows a path
                AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, VarAt(f32, vars, 0x58), *(f32*)(a + 0x9c),
                                  *(u32*)(a + 0x94), *(u32*)(a + 0x98), 0);
                AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 4, 0);
                break;
            case 7:                                       // roams a circle
                AiMove_StartRoam(VarAt(AiRec*, vars, 0x38), link, VarAt(f32, vars, 0x58), 5.0f);
                AiMove_SetRoam(VarAt(AiRec*, vars, 0x38), 4.0f, 3.0f, 22.5f, 180.0f, 1.0f);
                if (obj->flags & 0x20) {                  // clones start at a random spot inside the circle
                    f32 radius = *(f32*)(link + 0x1c);
                    VarAt(f32, vars, 0) = Obj_RandRange((f32*)(link + 0x1c)) + *(f32*)(link + 0x10);
                    VarAt(u32, vars, 4) = *(u32*)(link + 0x14);
                    VarAt(f32, vars, 8) = Obj_RandRange((f32*)(link + 0x1c)) + *(f32*)(link + 0x18);
                    HalVec3 off;
                    // volatile: the original reloads the rounded f32 (GCC would keep the unrounded x87 sum)
                    off.x = VarAt(volatile f32, vars, 0) - *(f32*)(link + 0x10);
                    off.y = VarAt(f32, vars, 4) - *(f32*)(link + 0x14);
                    off.z = VarAt(volatile f32, vars, 8) - *(f32*)(link + 0x18);
                    volatile f32 len = hal_VecLength(&off);
                    if (len > radius) {
                        VarAt(f32, vars, 0) = radius / len * *(volatile f32*)&off.x + *(f32*)(link + 0x10);
                        VarAt(f32, vars, 8) = radius / len * *(volatile f32*)&off.z + *(f32*)(link + 0x18);
                    }
                    VarAt(f32, vars, 4) = World_GetHeight(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache, NULL);
                    VarAt(f32, vars, 0xc) = Obj_RandSigned(64.0f);
                    VarAt(u32, vars, 0x10) = 0;
                    VarAt(f32, vars, 0x14) = Obj_RandSigned(64.0f);
                    hal_VecNormalize((HalVec3*)((u8*)vars + 0xc));
                }
                break;
            case 6:                                       // roams a box
                AiMove_StartRoamBox(VarAt(AiRec*, vars, 0x38), link, VarAt(f32, vars, 0x58), 5.0f);
                AiMove_SetRoamBox(VarAt(AiRec*, vars, 0x38), 4.0f, 3.0f, 22.5f, 180.0f, 1.0f);
                if (obj->flags & 0x20) {                  // clones start at a random spot inside the box (always on the +x / +z side)
                    VarAt(f32, vars, 0) = ((f32)(crt_fabs(Obj_RandRange((f32*)(link + 0x28))) + (double)*(f32*)(link + 0x10)));
                    VarAt(f32, vars, 8) = ((f32)(crt_fabs(Obj_RandRange((f32*)(link + 0x30))) + (double)*(f32*)(link + 0x18)));
                    VarAt(f32, vars, 4) = World_GetHeight(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache, NULL);
                    VarAt(f32, vars, 0xc) = Obj_RandSigned(64.0f);
                    VarAt(u32, vars, 0x10) = 0;
                    VarAt(f32, vars, 0x14) = Obj_RandSigned(64.0f);
                    hal_VecNormalize((HalVec3*)((u8*)vars + 0xc));
                }
                break;
            default:
                Assert_Fail("0", kTrooperFile, 0x284);
                break;
            }
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 4, 0);
        }
        VarAt(void*, vars, 0x3c) = Shadow_Create(1.0f * VarAt(f32, vars, 0x44), 1.0f * VarAt(f32, vars, 0x44), 10);
        VarAt(f32, VarAt(u8*, vars, 0x3c), 0x14) = 1.0f;
        VarAt(u32, VarAt(u8*, vars, 0x3c), 0x10) = 0;
        VarAt(f32, VarAt(u8*, vars, 0x3c), 0x18) = 0.8f;
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        if (VarAt(void*, vars, 0x3c) != NULL)
            gsys_free(VarAt(void*, vars, 0x3c));
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0,
                       (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        switch (VarAt(s16, vars, 0x64)) {
        case 0:
            VarAt(s16, vars, 0x64) = 1;
            // fall through
        case 1:
            VarAt(u16, vars, 0x62) = TexAnim_GetFrame_(((u16*)g_TrooperAnimIds)[VarAt(s16, vars, 0x60) * 2]);
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            // Only the stormtroopers aim and steer; the other kinds just follow their path. The original has a
            // timed alternative (once per second through +0x68) guarded by the constant 1: dead.
            if (VarAt(s16, vars, 0x60) == 0) {
                if (1) {
                    if (VarAt(s16, vars, 0x62) > 1) {
                        Trooper_SelectTarget(vars, dt);
                        Trooper_UpdateMove(vars, dt);
                        Trooper_UpdateFollowLeader(vars, dt);
                    }
                } else {
                    VarAt(f32, vars, 0x68) = VarAt(f32, vars, 0x68) + dt;
                    if (!(VarAt(f32, vars, 0x68) < 1.0f)) {
                        VarAt(f32, vars, 0x68) = VarAt(f32, vars, 0x68) - 1.0f;
                        Trooper_SelectTarget(vars, dt);
                        Trooper_UpdateMove(vars, dt);
                        Trooper_UpdateFollowLeader(vars, dt);
                    }
                }
            }
            break;
        case 3:                                           // stopping to shoot: wait for the first frame of the animation
            VarAt(u16, vars, 0x62) = TexAnim_GetFrame_(g_TrooperAnimIds[0]);
            if (VarAt(s16, vars, 0x62) == 0) {
                Trooper_SwapModel(vars, 0);
                VarAt(s16, vars, 0x64) = 4;
                VarAt(u8, vars, 0x66) = 0;
            } else {
                L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
                AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            }
            break;
        case 4:                                           // shooting: fires on frame 4, back to running on frame 0
            VarAt(u16, vars, 0x62) = TexAnim_GetFrame_(g_TrooperAnimIds[1]);
            if (VarAt(s16, vars, 0x62) == 0 && VarAt(u8, vars, 0x66) == 1) {
                Trooper_SwapModel(vars, 1);
                VarAt(s16, vars, 0x64) = 1;
            } else if (VarAt(s16, vars, 0x62) == 4) {
                Trooper_UpdateFollowGun(vars, dt);
                VarAt(u8, vars, 0x66) = 1;
            }
            break;
        case 2:
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x40) * 3.0f);
            Trooper_PlaySfx_4e((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u8, vars, 0x67) = 0;
        } else {
            VarAt(u8, vars, 0x67) = VarAt(u8, vars, 0x67) + g_FrameTicks;
            if (VarAt(s8, vars, 0x67) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x44));
        Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x40));
        if (VarAt(void*, vars, 0x3c) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x3c));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            u8* a = VarAt(u8*, vars, 0x34);
            Trooper_PlaySfx_c((HalVec3*)vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(s16, vars, 0x64) = 2;
                Node_Remove(VarAt(u16, vars, 0x50), obj);
                Node_Remove(VarAt(u16, vars, 0x52), obj);
                Node_Remove(VarAt(u16, vars, 0x54), obj);
                if (VarAt(u16, vars, 0x56) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x56), obj);
                List_Insert(g_ObjLists[10], obj);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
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
                Node_Remove(VarAt(u16, vars, 0x52), obj);
                VarAt(u16, vars, 0x52) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x54), obj);
                VarAt(u16, vars, 0x54) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x56) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x56), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa4) != 0)
                        VarAt(u16, vars, 0x56) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(ai, (s16)side);
            }
            break;
        case 9: {                                         // removed by the script: effects and delete at once
            u8* a = VarAt(u8*, vars, 0x34);
            Trooper_PlaySfx_4e((HalVec3*)vars);
            Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                             *(s32*)(a + 0x80), *(s32*)(a + 0x84));
            Shadow_CreateObject(vars, 1.0f * VarAt(f32, vars, 0x44), 1.0f * VarAt(f32, vars, 0x44), 0xc);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        break;
    }
    default: break;
    }
    return 1;
}
RE_HOOK(0x004AAAA0, Trooper_Handler);
