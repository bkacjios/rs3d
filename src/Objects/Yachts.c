// Object type Yacht (original src/Objects/Yachts.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004C2AFD: one-shot positional sound 0x23
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x23, 0x7D, 0x50);
}
RE_HOOK(0x004C2AFD, Yacht_PlaySfx_23);

// 0x004C2B25: one-shot positional sound 0x4f
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_4f(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.3f, 0x4f, 0x78, 0x28);
}
RE_HOOK(0x004C2B25, Yacht_PlaySfx_4f);

// 0x004C2B4D: one-shot positional sound 0x35
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_35(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.3f, 0x35, 0x7D, 0x50);
}
RE_HOOK(0x004C2B4D, Yacht_PlaySfx_35);

// 0x004C2B75: one-shot positional sound 0x44
__attribute__((noinline)) void __cdecl Yacht_PlaySfx_44(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x44, 0x7E, 0x5A);
}
RE_HOOK(0x004C2B75, Yacht_PlaySfx_44);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004C2B9D: engine loop (+0xc8 = running, emitter at +0x84)
__attribute__((noinline)) void __cdecl Yacht_StartLoopSfx_36(void* vars)
{
    VarAt(u8, vars, 0xc8) = 1;
    Obj_StartLoopSfx(vars, 0x84, 10.0f, 0.1f, 0xf, 0x36, 0x6e, 0x28);
}
RE_HOOK(0x004C2B9D, Yacht_StartLoopSfx_36);

// 0x004C2927: AI reset (also called at spawn: `params` is the MSG_CREATE_ALT block when the yacht is a clone, then
// the clone's difficulty table gives the hit points). +0x50 = max hits, +0x54 = hits left (<1: state 2 = already dead),
// bob phases +0x58 / +0x5c with random rates +0x60 / +0x64, bob amount +0x68; the initial forward / up vectors are
// saved at +0x6c / +0x78 for Yacht_UpdateBob.
void __cdecl Yacht_OnAiReset(GameObj* obj, s32 arg2, SpawnAltParams* params)
{
    (void)arg2;
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(void*, vars, 0x34));
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xa4));
    if ((obj->flags & 0x20) == 0) {
        VarAt(u32, vars, 0x50) = *(u32*)(a + 0x58);
        if (VarAt(s32, vars, 0x50) == 0) {
            VarAt(u32, vars, 0x50) = *(u32*)(a + 0xc8 + g_Difficulty * 4);
            if (VarAt(s32, vars, 0x50) == 0)
                VarAt(u32, vars, 0x50) = 1;
        }
        VarAt(u32, vars, 0x54) = *(u32*)(a + 0xc8 + g_Difficulty * 4);
    } else {
        VarAt(u32, vars, 0x50) = *(u32*)(((u8*)(params->clone)) + 0xc8 + g_Difficulty * 4);
        if (VarAt(s32, vars, 0x50) == 0)
            VarAt(u32, vars, 0x50) = 1;
        VarAt(u32, vars, 0x54) = VarAt(u32, vars, 0x50);
    }
    VarAt(u8, vars, 0xc9) = VarAt(s32, vars, 0x54) < 1 ? 2 : 0;
    VarAt(u32, vars, 0x58) = 0;
    VarAt(f32, vars, 0x60) = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f)));
    VarAt(u32, vars, 0x5c) = 0;
    VarAt(f32, vars, 0x64) = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f)));
    VarAt(u32, vars, 0x68) = 0;
    for (int i = 0; i < 6; i++)
        VarAt(u32, vars, 0x6c + i * 4) = VarAt(u32, vars, 0xc + i * 4);
    VarAt(u8, vars, 0xc8) = 0;
}
RE_HOOK(0x004C2927, Yacht_OnAiReset);

// 0x004C2BD8: gentle bob: two phases (+0x58, +0x5c; -1..1, rate +0x60 / +0x64) tilt the saved orientation (+0x6c fwd,
// +0x78 up) about X and Z by sin(pi * phase) * amount (+0x68, ramping up to 1 at 0.5/s).
__attribute__((noinline)) void __cdecl Yacht_UpdateBob(void* vars, f32 dt)
{
    VarAt(f32, vars, 0x58) = dt * VarAt(f32, vars, 0x60) + VarAt(f32, vars, 0x58);
    if (1.0f < VarAt(f32, vars, 0x58))
        VarAt(f32, vars, 0x58) = VarAt(f32, vars, 0x58) - 2.0f;
    VarAt(f32, vars, 0x5c) = dt * VarAt(f32, vars, 0x60) + VarAt(f32, vars, 0x5c);
    if (1.0f < VarAt(f32, vars, 0x5c))
        VarAt(f32, vars, 0x5c) = VarAt(f32, vars, 0x5c) - 2.0f;
    VarAt(f32, vars, 0x68) = dt * 0.5f + VarAt(f32, vars, 0x68);
    if (1.0f < VarAt(f32, vars, 0x68))
        VarAt(u32, vars, 0x68) = 0x3f800000;
    HalQuat qx, qz, q;
    hal_QuatFromAxisIndex(&qx, 0, ((f32)(crt_sin(VarAt(f32, vars, 0x58) * 3.1415927f) * VarAt(f32, vars, 0x68))));
    hal_QuatFromAxisIndex(&qz, 2, ((f32)(crt_sin(VarAt(f32, vars, 0x5c) * 3.1415927f) * VarAt(f32, vars, 0x68))));
    hal_QuatMul(&qz, &qx, &q);
    HalVec3 out;
    hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0x6c)), &out);
    VarAt(f32, vars, 0xc) = out.x;
    VarAt(f32, vars, 0x10) = out.y;
    VarAt(f32, vars, 0x14) = out.z;
    hal_QuatRotateVector(&q, ((HalVec3*)(((u8*)(vars)) + 0x78)), &out);
    VarAt(f32, vars, 0x18) = out.x;
    VarAt(f32, vars, 0x1c) = out.y;
    VarAt(f32, vars, 0x20) = out.z;
}
RE_HOOK(0x004C2BD8, Yacht_UpdateBob);

// Sfx_FreeGlows takes the model instance as a second argument here (the annotated prototype lists one).
typedef void(__cdecl* SfxFreeGlowsFn)(u8* glow, ModelInst* inst);

static const char kYachtFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Yachts.c";

// 0x004C19D0: yacht (a big ship that follows a path). Vars (0x104 bytes, gsys_malloc'ed): +0x00 ObjFrame, +0x30 ModelInst*,
// +0x34 actor record, +0x38 AiRec*, +0x3c draw scale, +0x40 / +0x42 / +0x44 / +0x46 list nodes (0xffff = none),
// +0x48 (cleared), +0x4c s32 frames out of sight, +0x50 / +0x54 hit points at full health / left, +0x58..+0x68 bob state
// (Yacht_UpdateBob), +0x6c / +0x78 saved forward / up, +0x84 loop emitter, +0xc8 loop running, +0xc9 state (0 new,
// 1 moving, 2 stopped (bobbing), 3 dying), +0xcc glow records (first byte 0xff = none). Always returns 1.
// Messages: 1 / 8 create (8: clone of another yacht, `data` = SpawnAltParams), 2 destroy, 3 update, 4 draw, 5 hit,
// 6 "a shot passed" (random sidestep away from the object whose id is in `data`), 7 forward hit, 9 AI commands.
s32 __cdecl Yacht_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        u8* a = (u8*)data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        vars = gsys_malloc(0x104, 0);
        obj->mem = vars;
        if (obj->mem == NULL)
            Assert_Fail("obj->data", kYachtFile, 0x146);
        if ((obj->flags & 0x20) == 0) {
            VarAt(u8*, vars, 0x34) = a;
            VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
            VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
            VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
            pathName = (const char*)a + *(s32*)(a + 0x8c);
        } else {
            a = (u8*)alt->clone;
            VarAt(u8*, vars, 0x34) = a;
            if (((u8*)alt->appearObj)[2] == 3) {          // appears at a point actor: use its position and the generator's name
                memcpy(vars, alt->appearPos, 12);
                pathName = alt->name;
            } else {
                VarAt(u32, vars, 0) = 0;
                VarAt(u32, vars, 4) = 0;
                VarAt(u32, vars, 8) = 0;
                pathName = "-";
            }
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(*(const char**)(a + 0x5c));
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("yacht->inst != NULL", kYachtFile, 0x167);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x24) = 0.0f;
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, *(f32*)(a + 0x28), *(f32*)(a + 0x2c), *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x40) = List_Insert(g_ObjLists[14], obj);
        s32 cls = *(s32*)(a + 0xa4);
        // list choices as in the original (note: +0x44 uses lists 5 / 0 here but 7 / 9 on a side change)
        VarAt(u16, vars, 0x42) = List_Insert(g_ObjLists[cls == 1 ? 0x17 : 0x16 - (cls != 0)], obj);
        VarAt(u16, vars, 0x44) = List_Insert(g_ObjLists[cls == 1 ? 5 : 0], obj);
        if (*(s32*)(a + 0xa8) != 0)
            VarAt(u16, vars, 0x46) = List_Insert(g_ObjLists[cls == 1 ? 0xd : 0xc], obj);
        else
            VarAt(u16, vars, 0x46) = 0xffff;
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0x30);
        VarAt(f32, vars, 0x3c) = VarAt(f32, def, 0x44) * *(f32*)(a + 0x28) * 1.25f;
        AiSys_Create((AiRec**)((u8*)vars + 0x38), 0, obj, (void*)Yacht_OnAiReset, (u16)msg != 1 ? (u8*)data : NULL);
        if (VarAt(u8, vars, 0xc9) != 2 && pathName[0] != '-') {
            u8* spline = Actor_Find(pathName);
            if (spline == NULL)
                Assert_Fail("Spline != NULL", kYachtFile, 0x18b);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), spline, *(f32*)(a + 0x90), *(f32*)(a + 0x9c),
                              *(u32*)(a + 0x94), *(u32*)(a + 0x98), 0x3f000000);
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 1, 0);
            AiMove_SetSpeed(VarAt(AiRec*, vars, 0x38), (f32)VarAt(s32, vars, 0x54) / (f32)VarAt(s32, vars, 0x50), 0.0f,
                            0.0f, 1);
            VarAt(u8, vars, 0xc9) = 1;
            if (*(s32*)(a + 0xa0) != 0)
                AiMove_ResetBlend(VarAt(AiRec*, vars, 0x38));
            Yacht_StartLoopSfx_36(vars);
        }
        VarAt(u32, vars, 0x4c) = 0;
        VarAt(u32, vars, 0x48) = 0;
        if (VarAt(s32, vars, 0x54) <= 0) {                // created already wrecked: burning wrecks only
            for (s32 i = 0; i < 6; i++)
                Sfx_SpawnBurningWreck(NULL, obj->id, 0.6f, 1);
        }
        Sfx_AttachCraftGlows((u8*)vars + 0xcc, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY: {
        u8* a = VarAt(u8*, vars, 0x34);
        if (VarAt(u8, vars, 0xc8) == 1)
            sndRemoveEmitter((u8*)vars + 0x84);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, a, 0,
                       (s32*)(a + 0x70));
        AiSys_Destroy((AiRec**)((u8*)vars + 0x38));
        ((SfxFreeGlowsFn)Sfx_FreeGlows)((u8*)vars + 0xcc, VarAt(ModelInst*, vars, 0x30));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        L3d_CheckZone((ObjBody*)vars, dt, (u16*)(VarAt(u8*, vars, 0x34) + 0x34));
        switch (VarAt(u8, vars, 0xc9)) {
        case 0: break;
        case 1:
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            break;
        case 3: {
            s32 count = crt_rand() % 5 + 5;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x3c) / 2.0f, 0x5a, 0, 0);
                p.x = p.x + VarAt(f32, vars, 0);
                p.y = p.y + VarAt(f32, vars, 4);
                p.z = p.z + VarAt(f32, vars, 8);
                Sfx_RandomRange(&v.x, 2.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(213.333328f)) + 0.30000001192092896));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(25.6000004f)) + 2.0));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(32.0f) * 5.0f) + 20.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Sfx_SpawnFlashDefault((HalVec3*)vars, NULL, NULL, 2.5f, 1.0f);
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x3c) * 3.0f);
            Yacht_PlaySfx_23((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        }
        case 2:
            Yacht_UpdateBob(vars, dt);
            break;
        default: break;
        }
        if (*(s32*)(VarAt(u8*, vars, 0x34) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u32, vars, 0x4c) = 0;
        } else {
            VarAt(s32, vars, 0x4c) = VarAt(s32, vars, 0x4c) + g_FrameTicks;
            if (VarAt(s32, vars, 0x4c) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (VarAt(u8, vars, 0xcc) != 0xff)
            Sfx_AnimateGlows((u8*)vars + 0xcc, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        Frame_ToMatrixScaled((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars,
                             (HalVec3*)(VarAt(u8*, vars, 0x34) + 0x28));
        if (Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x3c)) != 0 &&
            VarAt(u8, vars, 0xcc) != 0xff)
            Sfx_DrawGlows((u8*)vars + 0xcc, VarAt(ModelInst*, vars, 0x30), (u8*)data);
        if (VarAt(u8, vars, 0xc8) == 1)
            snd3d_SetEmitter((u8*)vars + 0x84, (HalVec3*)vars, (HalVec3*)((u8*)vars + 0x24), 0x6e);
        break;
    }
    case 6: {                                             // data: u16 object id of whoever fired past us
        u16* who = (u16*)data;
        if (*who != 0xffff) {
            ObjFrame* other = Obj_GetFrame(*who);
            HalVec3 v;
            v.x = VarAt(f32, vars, 0) - other->pos.x;
            v.y = VarAt(f32, vars, 4) - other->pos.y;
            v.z = VarAt(f32, vars, 8) - other->pos.z;
            f32 len = hal_VecLength(&v);
            if (len > 0.0f) {
                v.x = v.x / len * 0.2f;
                v.y = v.y / len * 0.2f;
                v.z = v.z / len * 0.2f;
                AiMove_RandomOffset(VarAt(AiRec*, vars, 0x38), &v);
            }
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        AiRec* ai = VarAt(AiRec*, vars, 0x38);
        u8* a = VarAt(u8*, vars, 0x34);
        if (hit->type == 0xc && *(s32*)(a + 0xac) == 0) {   // fire damage: counts down the hit points, no wreck state change
            if (hit->pos != NULL) {
                HalVec3 spot;
                Sfx_BacktrackPos(hit->pos, NULL, &spot.x, 0.2f);
                Fireball_Spawn(&spot, 0.4f);
            }
            if (VarAt(s32, vars, 0x54) > 0) {
                Yacht_PlaySfx_35((HalVec3*)vars);
                if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                    Speech_Stub(0x1f4);
                VarAt(s32, vars, 0x54) = VarAt(s32, vars, 0x54) - hit->damage;
                if (VarAt(s32, vars, 0x54) <= 0) {
                    VarAt(u32, vars, 0x54) = 0;
                    if ((obj->flags & 0x20) == 0) {
                        *(s32*)(a + 0xc8 + g_Difficulty * 4) = VarAt(s32, vars, 0x54);
                        Ai_SaveState(ai, a);
                    }
                    Yacht_PlaySfx_44((HalVec3*)vars);
                    Actor_ApplyFlags(*(s32*)(a + 0xb8), *(s32*)(a + 0xbc), *(s32*)(a + 0xb0), *(s32*)(a + 0xb4),
                                     *(s32*)(a + 0xc0), *(s32*)(a + 0xc4));
                    for (s32 i = 0; i < 6; i++)
                        Sfx_SpawnBurningWreck(NULL, obj->id, 0.6f, 1);
                }
                f32 minSpeed = VarAt(s32, vars, 0x54) > 0 ? 0.1f : 0.0f;
                AiMove_SetSpeed(ai, (f32)VarAt(s32, vars, 0x54) / (f32)VarAt(s32, vars, 0x50), minSpeed, 4.0f, 1);
            }
        } else if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)hit);
            Yacht_PlaySfx_4f((HalVec3*)vars);
            if (Ai_GetMode(ai) == 1 && g_AudioDataStatic == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                VarAt(u8, vars, 0xc9) = 3;
                Node_Remove(VarAt(u16, vars, 0x40), obj);
                Node_Remove(VarAt(u16, vars, 0x42), obj);
                Node_Remove(VarAt(u16, vars, 0x44), obj);
                if (VarAt(u16, vars, 0x46) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x46), obj);
                List_Insert(g_ObjLists[10], obj);
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                Ai_CountMode1(obj);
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
        case 2:                                           // stop and bob on the spot (from the saved orientation)
            if (!(*(f32*)d < 0.0f || *(f32*)d > 0.0f)) {   // x == 0 (also true for NaN: fcomp / test ah,0x40)
                AiMove_Stop(ai);
                VarAt(u8, vars, 0xc9) = 2;
                memcpy((u8*)vars + 0x6c, (u8*)vars + 0xc, 12);
                memcpy((u8*)vars + 0x78, (u8*)vars + 0x18, 12);
            }
            break;
        case 8:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = *(u32*)d;
                Node_Remove(VarAt(u16, vars, 0x42), obj);
                VarAt(u16, vars, 0x42) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(VarAt(u16, vars, 0x44), obj);
                VarAt(u16, vars, 0x44) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (VarAt(u16, vars, 0x46) != 0xffff) {
                    Node_Remove(VarAt(u16, vars, 0x46), obj);
                    if (*(s32*)(VarAt(u8*, vars, 0x34) + 0xa8) != 0)
                        VarAt(u16, vars, 0x46) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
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
RE_HOOK(0x004C19D0, Yacht_Handler);
