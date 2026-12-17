// Object type Vehicle (original src/Objects/GenericVehicle.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x0049D404: stops the looping sound emitter
__attribute__((noinline)) void __cdecl Vehicle_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xa4, 0x60);
}
RE_HOOK(0x0049D404, Vehicle_StopLoopSfx);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------
// The vehicle kind is the s16 at vars +0x3c.

// 0x0049D0E9: one-shot sound by kind 0..4 (anything else is silent)
__attribute__((noinline)) void __cdecl Vehicle_PlaySfx_21_23_22_24(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    switch (VarAt(s16, vars, 0x3c)) {
    case 0: Obj_PlaySfx3D(pos, 20.0f, 0.8f, 0x21, 0x7f, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x23, 0x7f, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x22, 0x7f, 0x50); break;
    case 3: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x21, 0x7f, 0x50); break;
    case 4: Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x24, 0x7f, 0x50); break;
    }
}
RE_HOOK(0x0049D0E9, Vehicle_PlaySfx_21_23_22_24);

// 0x0049D1DD: one-shot sound 0x2a by kind 0..4
__attribute__((noinline)) void __cdecl Vehicle_PlaySfx_2a(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    switch (VarAt(s16, vars, 0x3c)) {
    case 0: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 1: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7d, 0x50); break;
    case 2: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 3: Obj_PlaySfx3D(pos, 12.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    case 4: Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x6e, 0x50); break;
    }
}
RE_HOOK(0x0049D1DD, Vehicle_PlaySfx_2a);

// 0x0049D2D1: engine loop by kind 0..3 (+0xa4 = running, +0xa5 = volume, emitter at +0x60)
__attribute__((noinline)) void __cdecl Vehicle_StartLoopSfx_52_3d_6b_6c(void* vars)
{
    switch (VarAt(s16, vars, 0x3c)) {
    case 0:
        VarAt(u8, vars, 0xa4) = 1; VarAt(u8, vars, 0xa5) = 0x78;
        Obj_StartLoopSfx(vars, 0x60, 9.0f, 0.6f, 0xf, 0x52, 0x78, 0);
        break;
    case 1:
        VarAt(u8, vars, 0xa4) = 1; VarAt(u8, vars, 0xa5) = 0x7d;
        Obj_StartLoopSfx(vars, 0x60, 18.0f, 0.8f, 0xf, 0x3d, 0x7d, 0);
        break;
    case 2:
        VarAt(u8, vars, 0xa4) = 1; VarAt(u8, vars, 0xa5) = 0x78;
        Obj_StartLoopSfx(vars, 0x60, 15.0f, 0.6f, 0xf, 0x6b, 0x78, 0);
        break;
    case 3:
        VarAt(u8, vars, 0xa4) = 1; VarAt(u8, vars, 0xa5) = 0x7c;
        Obj_StartLoopSfx(vars, 0x60, 15.0f, 0.6f, 0xf, 0x6c, 0x7c, 0);
        break;
    }
}
RE_HOOK(0x0049D2D1, Vehicle_StartLoopSfx_52_3d_6b_6c);

// 0x0049D42E: hover bob (phase +0x48, rate +0x4c, amplitude actor +0xa8)
__attribute__((noinline)) void __cdecl Vehicle_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x48, 0x4c, 0xa8); }
RE_HOOK(0x0049D42E, Vehicle_UpdateSpin);

// 0x0049D057: init; move speed (+0x50) comes from the actor (+0x94) and must be positive
__attribute__((noinline)) void __cdecl Vehicle_InitVars(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt(u16, vars, 0x3e) = 0;
    VarAt(u32, vars, 0x50) = *(u32*)(VarAt(u8*, vars, 0x34) + 0x94);
    if (VarAt(f32, vars, 0x50) <= 0.0f)
        Assert_Fail("genv->MoveSpeed > 0.0f", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c", 0x93);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(void*, vars, 0x34));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xac));
}
RE_HOOK(0x0049D057, Vehicle_InitVars);

// 0x0049D510: effects when a vehicle dies; by death kind (+0x3c): 0 explosion + shockwave + 5..7 debris + shadow, 1 big
// (ring shockwave around the model centre with the model extents as its velocity, explosion, 15 pieces), 2..4 explosion.
__attribute__((noinline)) void __cdecl Vehicle_SpawnEffects(void* vars)
{
    f32 extents[3];
    HalVec3 center;
    Sfx_GetObjectExtents(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198), extents, NULL);
    Object_GetCenter(VarAt(void*, vars, 0x30), &center);
    f32 size = VarAt(f32, vars, 0x40);
    switch (VarAt(u16, vars, 0x3c)) {
    case 0: {
        Shockwave_Spawn(((HalVec3*)(vars)));
        Explosion_Spawn(((HalVec3*)(vars)), size * 1.2000000476837158f);
        s32 count = crt_rand() % 3 + 5;
        for (s32 i = 0; i < count; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x40) / 4.0f, 0x46, 0, 0);
            p.x = p.x + VarAt(f32, vars, 0);
            p.y = p.y + VarAt(f32, vars, 4);
            p.z = p.z + VarAt(f32, vars, 8);
            Sfx_RandomRange(&v.x, 1.0f, 2.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(213.3333282470703f)) + 0.6000000238418579));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(vars, 1.0f * VarAt(f32, vars, 0x44), 1.5f * VarAt(f32, vars, 0x44), 0xc);
        break;
    }
    case 1: {
        f32 frame[12];   // pos (model centre), forward and up of the vehicle, extents as velocity
        frame[0] = center.x;
        frame[1] = center.y;
        frame[2] = center.z;
        for (int i = 0; i < 6; i++)
            frame[3 + i] = VarAt(f32, vars, 0xc + i * 4);
        frame[9] = extents[0];
        frame[10] = extents[1];
        frame[11] = extents[2];
        Sfx_SpawnShockwave(2, frame, NULL, 0.8f, 1.2f, 0.6f);
        Explosion_Spawn(((HalVec3*)(vars)), size * 5.0f);
        Shockwave_Spawn(((HalVec3*)(vars)));
        for (s32 i = 0; i < 0xf; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x40) / 4.0f, 0x32, 0, 0);
            p.x = p.x + VarAt(f32, vars, 0);
            p.y = p.y + VarAt(f32, vars, 4);
            p.z = p.z + VarAt(f32, vars, 8);
            Sfx_RandomRange(&v.x, 1.5f, 4.0f);
            f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
            f32 life = ((f32)(crt_fabs(Obj_RandSigned(25.600000381469727f)) + 2.5));
            f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(vars, 6.0f * VarAt(f32, vars, 0x44), 10.0f * VarAt(f32, vars, 0x44), 0xc);
        break;
    }
    case 2:
    case 3:
    case 4: Explosion_Spawn(((HalVec3*)(vars)), size * 3.0f); break;
    }
}
RE_HOOK(0x0049D510, Vehicle_SpawnEffects);

// Per kind shadow parameters (0x5FE000, 0x1c bytes each, kinds 0..4). A zero first field means no shadow.
typedef struct VehicleShadowDef VehicleShadowDef;
struct VehicleShadowDef {
    f32 enable;   // +0x00 nonzero: the vehicle has a shadow; copied to shadow+0x14
    u32 raw4;     // +0x04 copied to shadow+0x10
    f32 length;   // +0x08 scaled by the vehicle scale: Shadow_Create halfLength
    f32 width;    // +0x0c scaled: Shadow_Create halfWidth
    f32 depth;    // +0x10 scaled, copied to shadow+0x04
    u32 raw14;    // +0x14 copied to shadow+0x18
    u16 type;     // +0x18 Shadow_Create type
    u16 pad1a;
};
_Static_assert(sizeof(VehicleShadowDef) == 0x1c, "VehicleShadowDef");
#define g_VehicleShadowDefs RE_ARRAY(0x005FE000, VehicleShadowDef)

static const char kVehicleFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericVehicle.c";

// 0x0049C5F0: generic vehicle (speeders, shuttles, transports that follow a path). Vars (see the offsets used here):
// +0x00 ObjFrame, +0x30 ModelInst*, +0x34 actor record, +0x38 AiRec*, +0x3c kind, +0x3e state (0 new, 1 running,
// 2 dying), +0x40 draw scale, +0x44 model scale, +0x48 / +0x4c hover phase and rate, +0x50 move speed, +0x54 shadow,
// +0x58 / +0x5a / +0x5c / +0x5e list nodes (0xffff = none), +0x60 loop emitter, +0xa4 loop running, +0xa5 loop
// volume, +0xa6 s16 frames out of sight. Always returns 1.
s32 __cdecl Vehicle_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        if (obj->flags & 1)
            Assert_Fail("sizeof(GENV_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kVehicleFile, 0x1d4);
        VarAt(u8*, vars, 0x34) = a;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(*(const char**)(a + 0x5c));
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("genv->inst != NULL", kVehicleFile, 0x1da);
        VarAt(s16, vars, 0x3c) = *(s16*)(a + 0x8c);
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x24) = 0.0f;
        f32 one = 1.0f;
        VarAt(f32, vars, 0x44) = one * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, one * *(f32*)(a + 0x28), one * *(f32*)(a + 0x2c), one * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0x30);
        VarAt(f32, vars, 0x40) = VarAt(f32, def, 0x44) * VarAt(f32, vars, 0x44);
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0xa6) = 0;
        VarAt(f32, vars, 0x48) = ((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0640640258789f;
        VarAt(f32, vars, 0x4c) = 1.0f;
        VarAt(u16, vars, 0x58) = List_Insert(g_ObjLists[0xe], obj);
        s32 cls = *(s32*)(a + 0xac);
        VarAt(u16, vars, 0x5a) = List_Insert(g_ObjLists[cls == 1 ? 0x17 : 0x16 - (cls != 0)], obj);
        VarAt(u16, vars, 0x5c) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0xb0) != 0)
            VarAt(u16, vars, 0x5e) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x5e) = 0xffff;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Vehicle_InitVars, NULL);
        VarAt(u8, vars, 0xa4) = 0;
        const char* pathName = (const char*)a + *(s32*)(a + 0x90);
        if (pathName[0] != '-') {
            u8* spline = Actor_Find(pathName);
            if (spline == NULL)
                Assert_Fail("Spline != NULL", kVehicleFile, 0x20d);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), spline, VarAt(f32, vars, 0x50), *(f32*)(a + 0xa0),
                              *(u32*)(a + 0x98), *(u32*)(a + 0x9c), 0);
            switch (VarAt(s16, vars, 0x3c)) {
            case 0: case 1: case 3: case 4:
                AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 0x14, 0);
                AiMove_SetVar40(VarAt(AiRec*, vars, 0x38), *(f32*)(a + 0xa4));
                break;
            default: break;
            }
            Vehicle_StartLoopSfx_52_3d_6b_6c(vars);
        }
        VehicleShadowDef* sd = &g_VehicleShadowDefs[VarAt(s16, vars, 0x3c)];
        if (sd->enable != 0.0f) {
            f32 scale = VarAt(f32, vars, 0x44);
            u8* sh = Shadow_Create(sd->width * scale, sd->length * scale, sd->type);
            VarAt(void*, vars, 0x54) = sh;
            VarAt(f32, sh, 0x14) = sd->enable;
            VarAt(f32, sh, 4) = sd->depth * VarAt(f32, vars, 0x44);
            VarAt(u32, sh, 0x10) = sd->raw4;
            VarAt(u32, sh, 0x18) = sd->raw14;
        } else {
            VarAt(void*, vars, 0x54) = NULL;
        }
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        Vehicle_StopLoopSfx(vars);
        if (VarAt(void*, vars, 0x54) != NULL)
            gsys_free(VarAt(void*, vars, 0x54));
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0,
                       (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        u8* a = VarAt(u8*, vars, 0x34);
        switch (VarAt(s16, vars, 0x3e)) {
        case 0:
            VarAt(s16, vars, 0x3e) = 1;
            // fall through
        case 1:
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(a + 0x34));
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars,
                           VarAt(f32, vars, 0x44));
            Vehicle_UpdateSpin(vars, dt);
            break;
        case 2:
            Vehicle_SpawnEffects(vars);
            Vehicle_PlaySfx_21_23_22_24(vars);
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (*(s32*)(a + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u16, vars, 0xa6) = 0;
        } else {
            VarAt(u16, vars, 0xa6) = VarAt(u16, vars, 0xa6) + g_FrameTicks;
            if (VarAt(s16, vars, 0xa6) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        if (VarAt(u8, vars, 0xa4) != 0)
            snd3d_SetEmitter((u8*)vars + 0x60, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), VarAt(u8, vars, 0xa5));
        Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x40));
        if (VarAt(void*, vars, 0x54) != NULL)
            Shadow_Draw(args[2], args[0], (ObjFrame*)vars, VarAt(void*, vars, 0x54));
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            u8* a = VarAt(u8*, vars, 0x34);
            Sfx_SpawnImpactByType((u8*)hit);
            Vehicle_PlaySfx_2a(vars);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(s16, vars, 0x3e) = 2;
                Node_Remove(VarAt(u16, vars, 0x58), obj);
                if (VarAt(u16, vars, 0x5e) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x5e), obj);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                Vehicle_StopLoopSfx(vars);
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
        case 5:
            AiMove_SetSpeed(ai, *(f32*)(d + 4), *(f32*)(d + 8), *(f32*)(d + 0xc), d[0x10]);
            break;
        case 8:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x5a), obj);
                VarAt(u16, vars, 0x5a) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x5c), obj);
                VarAt(u16, vars, 0x5c) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x5e) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x5e), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xb0) != 0)
                        VarAt(u16, vars, 0x5e) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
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
RE_HOOK(0x0049C5F0, Vehicle_Handler);
