// Object type Destroyable (original src/Objects/Destroyable.c, actor handler 0x0049B430).
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"
#ifndef g_CurrentLevel
#define g_CurrentLevel RE_GLOBAL(0x00704264, u32)
#endif

// 0x0049C36E: one-shot positional sound `fxId` at the object (vars starts with the frame)
__attribute__((noinline)) void __cdecl Destroyable_PlaySfx(void* vars, u16 fxId)
{
    Obj_PlaySfx3D(((HalVec3*)(vars)), 24.0f, 0.8f, fxId, 0x7f, 0x50);
}
RE_HOOK(0x0049C36E, Destroyable_PlaySfx);

// 0x0049C399: swaps a building to its wreck model: the instance is freed and a new one created by the actor's type (+0x90:
// 1..3 "bld_a/b/c_dst", 4 "fueltnk_dst", 5 none (returns 0), else the actor's own model name at +0x5c); the node matrix is
// rebuilt from the actor (scale +0x94/+0x98/+0x9c as 0.25 * value, or the model radius * +0x28/+0x2c/+0x30, rotations
// +0x1c/+0x20/+0x24, translation = vars position), and the object is put in the draw list.
__attribute__((noinline)) u8 __cdecl Destroyable_SwapModel(GameObj* obj, void* vars)
{
    u8* a = VarAt(u8*, vars, 0x34);
    f32 radius = *(f32*)(*(u8**)VarAt(void*, vars, 0x30) + 0x34);
    Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
    const char* name;
    switch (*(u32*)(a + 0x90) - 1) {
    case 0: name = "bld_a_dst"; break;
    case 1: name = "bld_b_dst"; break;
    case 2: name = "bld_c_dst"; break;
    case 3: name = "fueltnk_dst"; break;
    case 4: VarAt(u32, vars, 0x30) = 0; return 0;
    default: name = *(const char**)(a + 0x5c);
    }
    obj->inst = NULL;
    VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(((char*)(name)));
    if (VarAt(ModelInst*, vars, 0x30) == NULL)
        Assert_Fail("generic->inst != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericDestroyable.c", 0x5b);
    f32 sz = *(f32*)(a + 0x9c) != 0.0f ? *(f32*)(a + 0x9c) * 0.25f : 1.0f * *(f32*)(a + 0x30) * radius;
    f32 sy = *(f32*)(a + 0x98) != 0.0f ? *(f32*)(a + 0x98) * 0.25f : 1.0f * *(f32*)(a + 0x2c) * radius;
    f32 sx = *(f32*)(a + 0x94) != 0.0f ? *(f32*)(a + 0x94) * 0.25f : 1.0f * *(f32*)(a + 0x28) * radius;
    HalMatrix* m = ((HalMatrix*)(VarAt(u8*, vars, 0x30) + 0x28));
    hal_MtxSetScale(m, sx, sy, sz);
    hal_MtxRotateX(m, *(f32*)(a + 0x1c));
    hal_MtxRotateY(m, *(f32*)(a + 0x20));
    hal_MtxRotateZ(m, *(f32*)(a + 0x24));
    hal_MtxAddTranslation(m, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
    List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
    return 1;
}
RE_HOOK(0x0049C399, Destroyable_SwapModel);

u8 __cdecl Cutscene_CreateTurret(const char* name, char* dst, void* obj, u8 c);   // src/frontend/cutscene.c
static const char kDestroyableFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\GenericDestroyable.c";

// 0x0049B430: generic destroyable object (buildings, tanks, turrets placed by the level: the model comes from the actor
// record). Vars: ObjBody at +0, +0x30 ModelInst*, +0x34 actor, +0x38 draw scale, +0x3c / +0x3e / +0x40 / +0x42 list
// nodes (0xffff = none), +0x44 u8 frames out of sight, +0x45 u8 wreck already swapped (the map node is gone), +0x46 u8
// glows are valid, +0x48 glow records. The actor's health table (by difficulty) sits at +0x6c.
// Quirk of the original: message 9 (type 8 changes the side) falls through into message 0xb, so it also overwrites the
// message block at +2 / +4 with 0x14 and the health. Always returns 1.
s32 __cdecl Destroyable_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        obj->frame = vars;
        VarAt(u8*, vars, 0x34) = a;
        VarAt(f32, vars, 0) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 4) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 8) = *(f32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x24) = 0.0f;
        VarAt(u8, vars, 0x44) = 0;
        VarAt(u8, vars, 0x45) = 0;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(*(const char**)(a + 0x5c));
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("generic->inst != NULL", kDestroyableFile, 0x9c);
        // the largest actor scale; the model gets the flag of the axis that is largest when it is Y or Z
        f32 big;
        ModelInst* inst = VarAt(ModelInst*, vars, 0x30);
        if (*(f32*)(a + 0x28) < *(f32*)(a + 0x2c)) {
            if (*(f32*)(a + 0x30) < *(f32*)(a + 0x2c)) {
                inst->flags |= 0x400;
                big = *(f32*)(a + 0x2c);
            } else {
                inst->flags |= 0x800;
                big = *(f32*)(a + 0x30);
            }
        } else if (*(f32*)(a + 0x28) < *(f32*)(a + 0x30)) {
            inst->flags |= 0x800;
            big = *(f32*)(a + 0x30);
        } else {
            big = *(f32*)(a + 0x28);
        }
        VarAt(f32, vars, 0x38) = VarAt(f32, *(u8**)inst, 0x44) * big;
        u8 swap;
        if (g_AudioDataStatic != 0)
            swap = Cutscene_CreateTurret(*(const char**)(a + 0x5c), NULL, a + 0x10, (u8) * (s32*)(a + 0x90));
        else
            swap = *(s32*)(a + g_Difficulty * 4 + 0x6c) <= 0;
        if (swap == 0) {
            s32 cls = *(s32*)(a + 0x88);
            Frame_ToMatrixScaled((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars,
                                 (HalVec3*)(a + 0x28));
            VarAt(u16, vars, 0x40) = List_Insert(g_ObjLists[6 + 2 * (cls != 1)], obj);
            if (*(s32*)(a + 0xa4) == 0) {
                VarAt(u16, vars, 0x3e) = List_Insert(g_ObjLists[cls == 1 ? 0x13 : 0x14 + (cls != 0)], obj);
            } else {
                VarAt(u16, vars, 0x3e) = 0xffff;
                obj->flags |= 0x100;
            }
            if (*(s32*)(a + 0x8c) != 0)
                VarAt(u16, vars, 0x42) = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
            else
                VarAt(u16, vars, 0x42) = 0xffff;
            VarAt(u16, vars, 0x3c) = List_Insert(g_ObjLists[0xe], obj);
            obj->inst = VarAt(ModelInst*, vars, 0x30);
            VarAt(ModelInst*, vars, 0x30)->flags |= 0x20;
        } else {
            Destroyable_SwapModel(obj, vars);
        }
        Sfx_AttachCraftGlows((u8*)vars + 0x48, VarAt(ModelInst*, vars, 0x30));
        VarAt(u8, vars, 0x46) = 1;
        break;
    }
    case MSG_DESTROY:
        *(u16*)(VarAt(u8*, vars, 0x34) + 6) = 0xffff;
        if (VarAt(u8, vars, 0x45) == 0)
            Map_AllocNode(VarAt(void*, vars, 0x34), (ObjFrame*)(VarAt(u8*, vars, 0x34) + 0x10));
        ((void(__cdecl*)(u8*, ModelInst*))Sfx_FreeGlows)((u8*)vars + 0x48, VarAt(ModelInst*, vars, 0x30));
        if (VarAt(ModelInst*, vars, 0x30) != NULL)
            Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    case MSG_UPDATE:
        if (L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u8, vars, 0x44) = 0;
        } else {
            VarAt(u8, vars, 0x44) = VarAt(u8, vars, 0x44) + g_FrameTicks;
            if (VarAt(u8, vars, 0x44) > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (VarAt(u8, vars, 0x46) != 0 && VarAt(u8, vars, 0x48) != 0xff)
            Sfx_AnimateGlows((u8*)vars + 0x48, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        break;
    case MSG_DRAW: {
        void** args = (void**)data;
        VarAt(u8, vars, 0x46) =
            Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x38));
        if (VarAt(u8, vars, 0x46) != 0 && VarAt(u8, vars, 0x48) != 0xff)
            Sfx_DrawGlows((u8*)vars + 0x48, VarAt(ModelInst*, vars, 0x30), (u8*)data);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        u8* a = VarAt(u8*, vars, 0x34);
        s32* health = (s32*)(a + 0x6c);
        if (health[g_Difficulty] > 0) {
            // actors flagged +0xa0 only take damage that was not caused by the player
            if (*(s32*)(a + 0xa0) == 0 || hit->unk_02 != (u16)Player_GetObjId(0))
                health[g_Difficulty] = health[g_Difficulty] - hit->damage;
            if (hit->pos != NULL) {
                u8 debris = 0;
                HalVec3 p;
                if (g_AudioDataStatic == 0) {
                    if (g_LoopMode == 0)
                        Sfx_BacktrackPos(hit->pos, NULL, &p.x, 0.2f);
                    else
                        p = *(HalVec3*)hit->pos;
                } else {
                    p = *(HalVec3*)hit->pos;
                }
                switch (hit->type) {
                case 8: case 9: break;
                case 10: case 11: case 13: case 14:
                    Explosion_Spawn(&p, 0.6f);
                    debris = 1;
                    break;
                case 12:
                    Sfx_SpawnBurningWreck(&p, 0xffff, 0.4f, 0);
                    break;
                default:
                    Explosion_Spawn(&p, 0.2f);
                    Sfx_SpawnSmokePuff(&p, 0.05f, 0.2f);
                    debris = 1;
                    break;
                }
                if (debris && crt_rand() % 100 < 5) {
                    HalVec3 v;
                    Sfx_RandomDirFromCamera(NULL, &v, 0.0f, 0x14, 5, 1);
                    Sfx_RandomRange(&v.x, -0.7f, -1.5f);
                    f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                    f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 0.6000000238418579));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                    Sfx_SpawnDebris(&p, &v, spin, life, scale);
                }
            }
            Destroyable_PlaySfx(vars, 0xc);
            if (health[g_Difficulty] <= 0) {
                HalVec3 center;
                f32 v = ((f32)crt_sqrt((double)VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x48)));
                Object_GetCenter(VarAt(void*, vars, 0x30), &center);
                Explosion_Spawn(&center, v);
                // the hit record's float at +0x20 scales the blast (default 1)
                v = hit->pos != NULL ? *(f32*)((u8*)hit->pos + 0x20) : 1.0f;
                if (v > 3.0f) {
                    f32 frame[12];
                    hal_MemCopy(frame, vars, 0x30);
                    Sfx_GetObjectExtents(obj->id, &frame[9], NULL);   // the extents replace the velocity
                    Sfx_SpawnShockwave(2, frame, NULL, 0.8f, 1.0f, 0.4f);
                }
                if (v > 6.0f)
                    v = 6.0f;
                f32 big = v > 3.0f ? 3.0f : (v < 1.0f ? 1.0f : v);
                f32 half = v / 2.0f;
                f32 atLeast1 = v < 1.0f ? 1.0f : v;
                s32 count = (s32)((f32)(crt_rand() % 3 + 4) * atLeast1);
                // The original has a dead cap of 12 pieces on levels 3, 6, 9 and 0xd (the test `0 &&` never passes).
                if (g_CurrentLevel == 3 || g_CurrentLevel == 6 || g_CurrentLevel == 9 || g_CurrentLevel == 0xd) {
                    if (0 && count > 12)
                        count = 12;
                }
                for (s32 i = 0; i < count; i++) {
                    HalVec3 p, vel;
                    Sfx_RandomConeDir(&p, &vel, VarAt(f32, vars, 0x38) / 2.0f, 0x3c, 0, 0);
                    p.x = p.x + VarAt(f32, vars, 0);
                    p.y = p.y + VarAt(f32, vars, 4);
                    p.z = p.z + VarAt(f32, vars, 8);
                    Sfx_RandomRange(&vel.x, 2.0f, 3.5f);
                    f32 scale = ((f32)((crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224) * half));
                    f32 life = ((f32)((crt_fabs(Obj_RandSigned(128.0f)) + 1.0) * big));
                    f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                    Sfx_SpawnDebris(&p, &vel, spin, life, scale);
                }
                v = 2.5f * half;
                if (v < 1.0f)
                    v = 1.0f;
                if (v > 3.0f)
                    v = 3.0f;
                Object_GetCenter(VarAt(void*, vars, 0x30), &center);
                center.y = World_GetHeight(center.x, center.z, g_HeightCache, NULL);   // the smoke starts on the ground
                f32 size = (RE_GLOBAL(0x00704240, u32) & 1) ? v / 1.5f : v;
                Sfx_SpawnSmokeEmitter(&center, -1, size, 0.8f * big, 0.8f * big,
                                      ((f32)(crt_fabs(Obj_RandSigned(64.0f)) + 1.5)));
                Destroyable_PlaySfx(vars, 0x22);
                Node_Remove(VarAt(u16, vars, 0x3c), obj);
                Node_Remove(VarAt(u16, vars, 0x40), obj);
                if (VarAt(u16, vars, 0x42) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x42), obj);
                if (VarAt(u16, vars, 0x3e) != 0xffff)
                    Node_Remove(VarAt(u16, vars, 0x3e), obj);
                if (g_AudioDataStatic == 0) {
                    Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74),
                                     *(s32*)(a + 0x80), *(s32*)(a + 0x84));
                    Ai_CountMode1(obj);
                    Obj_SetFlag10(obj);
                }
                if (Destroyable_SwapModel(obj, vars) == 0) {
                    VarAt(u8, vars, 0x45) = 1;
                    if (hit->sourceId != -1)
                        Obj_Delete((u16)hit->sourceId);
                    Obj_Delete(obj->id);
                    return 1;
                }
                ((void(__cdecl*)(u8*, ModelInst*))Sfx_FreeGlows)((u8*)vars + 0x48, VarAt(ModelInst*, vars, 0x30));
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 9: {
        u8* d = (u8*)data;
        u8* a = VarAt(u8*, vars, 0x34);
        if (d[0x18] == 8 && *(s32*)(a + g_Difficulty * 4 + 0x6c) > 0) {
            u32 side = *(u32*)d;
            if (VarAt(u16, vars, 0x3e) != 0xffff)
                Node_Remove(VarAt(u16, vars, 0x3e), obj);
            if (*(s32*)(a + 0xa4) == 0)
                VarAt(u16, vars, 0x3e) = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
            Node_Remove(VarAt(u16, vars, 0x40), obj);
            VarAt(u16, vars, 0x40) = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
            if (VarAt(u16, vars, 0x42) != 0xffff) {
                Node_Remove(VarAt(u16, vars, 0x42), obj);
                if (*(s32*)(a + 0x8c) != 0)
                    VarAt(u16, vars, 0x42) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
            }
            obj->flags |= (u16)((3 - side) << 6);
        }
        // falls through into message 0xb
    }
    // fall through
    case 0xb:
        *(u16*)((u8*)data + 2) = 0x14;
        *(s32*)((u8*)data + 4) = *(s32*)(VarAt(u8*, vars, 0x34) + g_Difficulty * 4 + 0x6c);
        return 1;
    default: break;
    }
    return 1;
}
RE_HOOK(0x0049B430, Destroyable_Handler);
