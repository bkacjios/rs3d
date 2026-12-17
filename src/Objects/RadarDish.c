// Object type RadarDish (original src/Objects/RadarDish.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004A5BC0: one-shot positional sound 0x26
__attribute__((noinline)) void __cdecl RadarDish_PlaySfx_26(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x26, 0x7F, 0x50);
}
RE_HOOK(0x004A5BC0, RadarDish_PlaySfx_26);

// 0x004A5BE8: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl RadarDish_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x7F, 0x50);
}
RE_HOOK(0x004A5BE8, RadarDish_PlaySfx_2a);

// 0x004A5C10: stops the looping sound emitter
__attribute__((noinline)) void __cdecl RadarDish_StopLoopSfx(void* vars)
{
    Obj_StopLoopSfx(vars, 0xb0, 0x6c);
}
RE_HOOK(0x004A5C10, RadarDish_StopLoopSfx);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A4CC9: rotation of the dish. +0x4c is the angular step, +0x48 the angle fraction and +0x50 the acceleration
// factor. While spinning up (step > 0) and past half a turn the factor decays by 0.98 (floor 1.0); the step grows by
// the factor and the angle follows it; the spin stops when the factor reached 1.0 or the angle passed one full turn.
// While stopped (step <= 0) the angle shrinks by 0.9 per call and restarts the cycle (step 0.05, factor 1.1) below 0.05.
// `frames`: the length of the step in frames, 1 in the original (src/main/frame_step.h).
void RadarDish_StepSpin(void* vars, f32 frames)
{
    f32* angle = &VarAt(f32, vars, 0x48);
    f32* step = &VarAt(f32, vars, 0x4c);
    f32* accel = &VarAt(f32, vars, 0x50);
    if ((*step) > 0.0f) {
        if ((*angle) > 0.5f) {
            (*accel) = (*accel) * Frame_Factor(0.98f, frames);
            if ((*accel) < 1.0f)
                (*accel) = 1.0f;
        }
        (*step) = (*step) * Frame_Factor(*accel, frames);
        (*angle) = 1.0f * (*step);
        if ((*accel) == 1.0f || !((*angle) < 1.0f))
            (*step) = 0.0f;
    } else {
        (*angle) = (*angle) * Frame_Factor(0.9f, frames);
        if ((*angle) < 0.05f) {
            (*step) = 0.05f;
            (*accel) = 1.1f;
        }
    }
}

void __cdecl RadarDish_UpdateSpin(void* vars)
{
    RadarDish_StepSpin(vars, 1.0f);
}
RE_HOOK(0x004A4CC9, RadarDish_UpdateSpin);

f32 __cdecl Shield_SignedAngleXZ(HalVec3* a, HalVec3* b);
f32 __cdecl Shield_SignedAnglePitch(HalVec3* a, HalVec3* b);
void __cdecl Shield_StartLoopSfx_4b(void* vars);

static const char kRadarFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\RadarDish.c";

// 0x004A5B00: init (state +0xb1 = 1); tracking speed (+0x60) comes from the actor and must be positive
__attribute__((noinline)) void __cdecl RadarDish_InitVars(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt(u8, vars, 0xb1) = 1;
    VarAt(u32, vars, 0x60) = *(u32*)(VarAt(u8*, vars, 0x34) + 0x94);
    if (VarAt(f32, vars, 0x60) <= 0.0f)
        Assert_Fail("rdish->TrackingSpeed > 0.0f", kRadarFile, 0x8b);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(void*, vars, 0x34));
    Ai_InitWander(VarAt(void*, vars, 0x38), *(f32*)(VarAt(u8*, vars, 0x34) + 0xa0), *(f32*)(VarAt(u8*, vars, 0x34) + 0xa4),
                  0.0f, 0.0f);
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0x8c));
}
RE_HOOK(0x004A5B00, RadarDish_InitVars);

// 0x004A5C3A: the dish turns toward the target (frame of Ai_GetTargetFrame, lowered by +0x5c) when one is in range:
// yaw +0x54, pitch +0x58 (limited to -50..24 degrees, sign flipped), rate +0x60; the model faces -Z. Otherwise it
// idles, spinning its yaw by dt * 30 * rate degrees (mod 360).
__attribute__((noinline)) void __cdecl RadarDish_UpdateMove(void* vars, f32 dt)
{
    HalVec3* const kBack = ((HalVec3*)(RE_ADDR(0x005FEA28)));   // (0, 0, -1)
    if (Ai_HasTarget(VarAt(void*, vars, 0x38)) == 1 && Ai_TargetInRange(VarAt(void*, vars, 0x38)) == 1) {
        f32* target = Ai_GetTargetFrame(VarAt(void*, vars, 0x38), NULL);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(target)), &local);
        local.y = local.y - VarAt(f32, vars, 0x5c);
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, VarAt(f32, vars, 0x58));
        hal_MtxRotateY(&m, VarAt(f32, vars, 0x54));
        hal_MtxTransformPoint(&m, kBack, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (angle <= 0.001f) {
            RadarDish_StopLoopSfx(vars);
            return;
        }
        if (10.0f < angle)
            Shield_StartLoopSfx_4b(vars);
        if (dt * 30.0f * VarAt(f32, vars, 0x60) < angle)
            angle = dt * 30.0f * VarAt(f32, vars, 0x60);
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Shield_SignedAngleXZ(kBack, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        VarAt(f32, vars, 0x54) = angle;
        VarAt(f32, vars, 0x58) = -Shield_SignedAnglePitch(kBack, &axis);
        if (VarAt(f32, vars, 0x58) > 24.0f)
            VarAt(f32, vars, 0x58) = 24.0f;
        else if (VarAt(f32, vars, 0x58) < -50.0f)
            VarAt(f32, vars, 0x58) = -50.0f;
    } else {
        VarAt(f32, vars, 0x54) = ((f32)(crt_fmod(dt * 30.0f * VarAt(f32, vars, 0x60) + VarAt(f32, vars, 0x54), 360.0)));
    }
}
RE_HOOK(0x004A5C3A, RadarDish_UpdateMove);

#define g_ScriptBytes RE_ARRAY(0x007041C0, u8)   // level script bytes (Script_SetByte7041c0); [3] enables the dishes

// Sfx_FreeGlows takes the model instance as a second argument in this caller (the annotated prototype lists one).
typedef void(__cdecl* SfxFreeGlowsFn)(u8* glow, ModelInst* inst);

// 0x004A4DC0: radar dish (model "b_lrsp"; the "top_tran" node turns with the yaw, the "dish" node tilts). Vars:
// +0x30 ModelInst*, +0x34 actor, +0x38 AiRec*, +0x3c / +0x40 dish / antenna nodes, +0x44 / +0x48 their info records,
// +0x4c draw scale, +0x50 model scale, +0x54 yaw, +0x58 pitch, +0x5c aim drop, +0x60 turn speed, +0x64..+0x6a list
// nodes (0xffff = none), +0x6c loop emitter, +0xb0 loop running, +0xb1 state (1 alive, 2 dying), +0xb2 s16 frames out
// of sight, +0xb4 glow records (0xff = none). Always returns 1.
s32 __cdecl RadarDish_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        if (obj->flags & 1)
            Assert_Fail("sizeof(RDISH_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kRadarFile, 0x169);
        VarAt(u8*, vars, 0x34) = a;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("b_lrsp");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("rdish->inst != NULL", kRadarFile, 0x16f);
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20) + 180.0f, *(f32*)(a + 0x24));
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x24) = 0.0f;
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0x30);
        f32 inv = 1.0f / VarAt(f32, def, 0x34);
        VarAt(f32, vars, 0x50) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20) + 180.0f);
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x64) = List_Insert(g_ObjLists[0xe], obj);
        s32 cls = *(s32*)(a + 0x8c);
        VarAt(u16, vars, 0x66) = List_Insert(g_ObjLists[cls == 1 ? 0x13 : 0x14 + (cls != 0)], obj);
        VarAt(f32, vars, 0x5c) = VarAt(f32, vars, 0x50) / 0.05f * -4.0f;
        VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "top_tran", (void**)((u8*)vars + 0x44));
        if (VarAt(void*, vars, 0x3c) == NULL)
            Assert_Fail("rdish->tnode_Dish != NULL", kRadarFile, 0x18b);
        VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "dish", (void**)((u8*)vars + 0x48));
        if (VarAt(void*, vars, 0x40) == NULL)
            Assert_Fail("rdish->tnode_Antenna != NULL", kRadarFile, 0x18d);
        VarAt(u16, vars, 0x68) = List_Insert(g_ObjLists[7 + 2 * (cls != 1)], obj);
        if (*(s32*)(a + 0x90) != 0)
            VarAt(u16, vars, 0x6a) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
        else
            VarAt(u16, vars, 0x6a) = 0xffff;
        VarAt(f32, vars, 0x4c) = VarAt(f32, def, 0x44) * VarAt(f32, vars, 0x50);
        VarAt(u32, vars, 0x54) = 0;
        VarAt(u32, vars, 0x58) = 0;
        VarAt(u16, vars, 0xb2) = 0;
        VarAt(u8, vars, 0xb0) = 0;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)RadarDish_InitVars, NULL);
        Sfx_AttachCraftGlows((u8*)vars + 0xb4, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        RadarDish_StopLoopSfx(vars);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0,
                       (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        ((SfxFreeGlowsFn)Sfx_FreeGlows)((u8*)vars + 0xb4, VarAt(ModelInst*, vars, 0x30));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        u8* a = VarAt(u8*, vars, 0x34);
        switch (VarAt(u8, vars, 0xb1)) {
        case 1:
            if (g_ScriptBytes[3] == 1) {
                if (*(s32*)(a + 0x98) != 0) {
                    VarAt(f32, vars, 0x54) =
                        ((f32)(crt_fmod(dt * 30.0f * VarAt(f32, vars, 0x60) + VarAt(f32, vars, 0x54), 360.0)));
                } else {
                    Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0x9c), 6, dt);
                    RadarDish_UpdateMove(vars, dt);
                }
            }
            break;
        case 2: {
            HalVec3 center;
            Object_GetCenter(VarAt(void*, vars, 0x30), &center);
            f32 size = VarAt(f32, vars, 0x50) * 20.0f;
            Explosion_Spawn(&center, VarAt(f32, vars, 0x4c) * 3.0f);
            Shockwave_Spawn((HalVec3*)vars);
            Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * size, 1.2f * size, 1.0f, 0.4f);
            Sfx_SpawnSmokeEmitter(&center, -1, 1.6f, 2.5f * size, 1.5f, 1.0f);
            s32 count = crt_rand() % 3 + 7;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x4c) / 3.0f, 0x3c, 0, 0);
                p.x = p.x + center.x;
                p.y = p.y + center.y;
                p.z = p.z + center.z;
                Sfx_RandomRange(&v.x, 1.5f, 3.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(42.66666793823242f)) + 2.5));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Shadow_CreateObject(vars, 35.0f * VarAt(f32, vars, 0x50), 35.0f * VarAt(f32, vars, 0x50), 0xc);
            RadarDish_PlaySfx_26((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u16, vars, 0xb2) = 0;
        } else {
            VarAt(u16, vars, 0xb2) = VarAt(u16, vars, 0xb2) + g_FrameTicks;
            if (VarAt(s16, vars, 0xb2) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        if (VarAt(u8, vars, 0xb4) != 0xff)
            Sfx_AnimateGlows((u8*)vars + 0xb4, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        // dish yaw
        u8* node = VarAt(u8*, vars, 0x3c);
        u8* info = VarAt(u8*, vars, 0x44);
        HalMatrix* nm = (HalMatrix*)(node + 0x1c);
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxRotateY(nm, VarAt(f32, vars, 0x54));
        Obj_NodeMatrixEnd(nm, info);
        // antenna pitch
        node = VarAt(u8*, vars, 0x40);
        info = VarAt(u8*, vars, 0x48);
        nm = (HalMatrix*)(node + 0x1c);
        Obj_NodeMatrixBegin(nm, info);
        hal_MtxRotateX(nm, VarAt(f32, vars, 0x58));
        Obj_NodeMatrixEnd(nm, info);
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars,
                       VarAt(f32, vars, 0x50));
        if (Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x4c)) != 0 &&
            VarAt(u8, vars, 0xb4) != 0xff)
            Sfx_DrawGlows((u8*)vars + 0xb4, VarAt(ModelInst*, vars, 0x30), (u8*)data);
        if (VarAt(u8, vars, 0xb0) != 0)
            snd3d_SetEmitter((u8*)vars + 0x6c, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x64);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        if (Ai_GetHealth(ai) > 0) {
            u8* a = VarAt(u8*, vars, 0x34);
            Sfx_SpawnImpactByType((u8*)hit);
            RadarDish_PlaySfx_2a((HalVec3*)vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(u8, vars, 0xb1) = 2;
                Node_Remove(VarAt(u16, vars, 0x64), obj);
                Node_Remove(VarAt(u16, vars, 0x66), obj);
                Node_Remove(VarAt(u16, vars, 0x68), obj);
                if (VarAt(u16, vars, 0x6a) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x6a), obj);
                List_Insert(g_ObjLists[10], obj);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                RadarDish_StopLoopSfx(vars);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004A4DC0, RadarDish_Handler);
