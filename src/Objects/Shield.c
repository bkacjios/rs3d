// Object type Shield (original src/Objects/Shield.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/objects.h"
#include "main/frame_step.h"

// 0x004A5EC5: signed XZ angle
f32 __cdecl Shield_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004A5EC5, Shield_SignedAngleXZ);

// 0x004A5F6A: signed pitch angle
f32 __cdecl Shield_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004A5F6A, Shield_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A5FCD: loop (+0xb0 = running, emitter at +0x6c)
void __cdecl Shield_StartLoopSfx_4b(void* vars)
{
    if (VarAt(u8, vars, 0xb0) == 0) {
        VarAt(u8, vars, 0xb0) = 1;
        Obj_StartLoopSfx(vars, 0x6c, 8.0f, 0.1f, 7, 0x4b, 0x64, 0x28);
    }
}
RE_HOOK(0x004A5FCD, Shield_StartLoopSfx_4b);

static const char kShieldFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";
#define g_ShieldPalette RE_GLOBAL(0x0064C3F4, void*)

// 0x004A79E2: loads the shield colour palette "shield_PAL" (asserts it exists)
void __cdecl Shield_LoadPalette()
{
    g_ShieldPalette = Data_Load("shield_PAL");
    if (g_ShieldPalette == NULL)
        Assert_Fail("shield_col != NULL", kShieldFile, 0x358);
}
RE_HOOK(0x004A79E2, Shield_LoadPalette);

// 0x004A7181: frees the effect block (the first field of the shield vars)
void __cdecl Shield_FxFree(void* vars) { gsys_free(VarAt(void*, vars, 0)); }
RE_HOOK(0x004A7181, Shield_FxFree);

// 0x004A7191: finds an idle ripple slot (4 slots of 0x3c bytes from +8, free when the u16 at slot+0x20 is 0); NULL if
// all are busy
void* __cdecl Shield_FxFindFreeRipple(void* vars)
{
    for (int i = 0; i < 4; i++) {
        if (VarAt(u16, vars, i * 0x3c + 0x28) == 0)
            return ((u8*)(vars)) + i * 0x3c + 8;
    }
    return NULL;
}
RE_HOOK(0x004A7191, Shield_FxFindFreeRipple);

// 0x004A2B81 (PowerGen, vars layout of the generator: actor at +0x68, AI at +0x6c): resets the eight armour slots
// (+0xd4[i]) to the actor's hit points for the difficulty, the state byte +0x125 and the AI.
__attribute__((noinline)) void __cdecl PowerGen_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt(u8, vars, 0x125) = 0;
    for (int i = 0; i < 8; i++)
        VarAt(u32, vars, 0xd4 + i * 4) = *(u32*)(VarAt(u8*, vars, 0x68) + 0x6c + g_Difficulty * 4);
    Ai_InitHealth(VarAt(void*, vars, 0x6c), ((s32*)(VarAt(u8*, vars, 0x68) + 0x6c)), VarAt(void*, vars, 0x68));
    Ai_SetMode(VarAt(AiRec*, vars, 0x6c), *(s16*)(VarAt(u8*, vars, 0x68) + 0x8c));
}
RE_HOOK(0x004A2B81, PowerGen_OnAiReset);

// 0x004A2C13: one of the eight generator armour plates (index `arg2`, position at vars+0x10c + 12 * index, object id
// at +0x108, +0x104) is shot off: 12 sparks flying out of it (every second one with a small explosion), four flashes,
// then the plate object is deleted and the destroyed-plate counter (+0x124) goes up.
__attribute__((noinline)) void __cdecl PowerGen_SpawnEffects(void* vars, u32 arg2)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    u8 color[4] = {0xff, 0xff, 0xff, 0x80};
    u32 idx = arg2 & 0xff;
    HalVec3* at = ((HalVec3*)(((u8*)(vars)) + idx * 0xc + 0x10c));
    for (u8 i = 0; i < 0xc; i++) {
        HalVec3 p, v;
        Sfx_RandomConeDir(&p, &v, 1.5f, 0x78, 0, 0);
        p.x = at->x + p.x;
        p.y = at->y + p.y;
        p.z = at->z + p.z;
        Sfx_RandomRange(&v.x, 2.0f, 4.0f);
        f32 scale = ((f32)((crt_fabs(Obj_RandSigned(320.0f)) + 0.6000000238418579) * 1.5));
        f32 life = ((f32)((crt_fabs(Obj_RandSigned(128.0f)) + 1.0) * 3.0 + 6.0));
        f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
        Sfx_SpawnDebris(&p, &v, spin, life, scale);
        if ((i & 1) != 0) {
            Sfx_RandomConeDir(&p, &v, 5.0f, 0x78, 0, 0);
            Sfx_RandomRange(&p.x, 0.25f, 1.5f);
            p.x = at->x + p.x;
            p.y = at->y + p.y;
            p.z = at->z + p.z;
            Explosion_Spawn(&p, Obj_RandSigned(16.0f) + 10.0f);
        }
    }
    Sfx_SpawnExplosionFlash(0, at, &up, color, 0.5f, 15.0f, 1.5f, 0.5f);
    Sfx_SpawnExplosionFlash(0, at, &up, color, 0.5f, 14.0f, 1.5f, 1.0f);
    Sfx_SpawnExplosionFlash(0, at, &up, color, 0.5f, 13.0f, 1.5f, 1.5f);
    Sfx_SpawnExplosionFlash(2, at, &up, color, 0.5f, 12.0f, 0.75f, 0.25f);
    Obj_Delete(VarAt(u16, vars, idx * 2 + 0x108));
    VarAt(u16, vars, idx * 2 + 0x108) = 0xffff;
    VarAt(u16, vars, idx * 2 + 0x104) = 0xffff;
    VarAt(u8, vars, 0x124) = VarAt(u8, vars, 0x124) + 1;
}
RE_HOOK(0x004A2C13, PowerGen_SpawnEffects);

// ---- PowerGen_Handler ---------------------------------------------------------------------------------------------

static const char kPowerGenFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\PowerGenerator.c";
void __cdecl Model_SetDrawFlags(ModelInst* inst, void* objList, u32 set, u32 clear);   // src/main/object.c
RE_FUNC(0x0059EC10, char*, __cdecl, PowerGen_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059E470, int, __cdecl, PowerGen_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059E3D0, double, __cdecl, PowerGen_fmod, (double x, double y));
RE_FUNC(0x004876B9, u16, __cdecl, PowerGen_Detach, (void* params, GameObj* obj, const void* node));   // returns the new object id
f32 __cdecl Math_SmoothStep(f32 t);   // src/frontend/math_utility.c
typedef void(__cdecl* PowerGenFreeGlowsFn)(u8* glow, ModelInst* inst);   // (the original takes the model as well)

// Parameters of SfxObj_Detach (0x30 bytes): +8 velocity, +0x14 gravity, +0x18 life, +0x20 offset, +0x2c spin
typedef struct PowerGenDetach {
    u8 head[8];
    HalVec3 vel;
    f32 gravity;
    f32 life;
    f32 drag;
    HalVec3 offset;
    f32 spin;
} PowerGenDetach;

// Rebuilds the matrix of one node of the generator from its info record. step 0: rotation about Y by angle, step 1:
// translation up by angle (the top part lifts off).
static inline void PowerGen_PoseNode(u8* node, u8* info, int lift, f32 v)
{
    HalMatrix* m = (HalMatrix*)(node + 0x1c);
    Obj_NodeMatrixBegin(m, info);
    if (lift)
        hal_MtxAddTranslation(m, 0.0f, v, 0.0f);
    else
        hal_MtxRotateY(m, v);
    Obj_NodeMatrixEnd(m, info);
}

// 0x004A10E0: message handler of the Imperial power generators (a tower with a spinning core, seven armour plates
// "cb_trns1".."cb_trns7" and the energy beam "engybeam" between its parts).
// Vars: +0x30 model, +0x34 beam model (+0x64), +0x68 actor, +0x6c AI, +0x70/+0x74/+0x78 nodes "base", "maintrns", "top_top"
// (infos +0x9c/+0xa0/+0xa4), +0x7c nodes of the plates (infos +0xa8), +0xc8 / +0xcc / +0xd0 beam size, +0xd4[8] plate
// hit points, +0xf4[8] plate attachment objects, +0xf0 set when the plates are gone, +0x104..+0x10a the two flying
// parts "maintrns" and "base" (+0x104/+0x106 their objects, +0x108/+0x10a released ids), +0x10c positions of them,
// +0x124 flying parts released, +0x125 state (0 intact, 1 all plates down, the top lifts off), +0x126 plates destroyed,
// +0x128 draw radius, +0x12c scale, +0x130/+0x134/+0x138 spin angles, +0x13c lift time, +0x140 lift, +0x144..+0x14a
// object list nodes, +0x14c frames out of sight, +0x150 loop emitter (+0x1d8 running), +0x1dc glows.
s32 __cdecl PowerGen_Handler(GameObj* obj, s16 msg, void* data)
{
    u8* vars = (u8*)obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        vars = (u8*)gsys_malloc(0x214, 0);
        obj->mem = vars;
        obj->flags |= 0x100;
        VarAt(u8*, vars, 0x68) = a;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(*(const char**)(a + 0x5c));
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("pgen->inst != NULL", kPowerGenFile, 0xca);
        VarAt(ModelInst*, vars, 0x64) = Model_CreateInst("engybeam");
        if (VarAt(ModelInst*, vars, 0x64) == NULL)
            Assert_Fail("pgen->binst != NULL", kPowerGenFile, 0xcc);
        Model_SetDrawFlags(VarAt(ModelInst*, vars, 0x64), NULL, 0x10000, 0);
        VarAt(u32, vars, 0) = *(u32*)(a + 0x10);
        VarAt(u32, vars, 4) = *(u32*)(a + 0x14);
        VarAt(u32, vars, 8) = *(u32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x12c) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = (ObjFrame*)vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(void*, vars, 0x70) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "base", (void**)(vars + 0x9c));
        VarAt(void*, vars, 0x74) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "maintrns", (void**)(vars + 0xa0));
        VarAt(void*, vars, 0x78) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), "top_top", (void**)(vars + 0xa4));
        char name[8];
        PowerGen_strcpy(name, "cb_trns1");
        for (s32 i = 0; i < 8; i++) {
            VarAt(void*, vars, 0x7c + i * 4) =
                Model_FindNode(VarAt(ModelInst*, vars, 0x30), name, (void**)(vars + 0xa8 + i * 4));
            name[7]++;
        }
        PowerGen_strcpy(name, "cb1");
        for (s32 i = 0; i < 8; i++) {
            VarAt(u16, vars, 0xf4 + i * 2) = Attach_CreateAtLocator(obj->id, name, NULL);
            name[2]++;
        }
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), "03", 0, (ObjFrame*)(vars + 0x34), NULL, 0);
        VarAt(f32, vars, 0x4c) = -VarAt(f32, vars, 0x4c);
        VarAt(f32, vars, 0x50) = -VarAt(f32, vars, 0x50);
        VarAt(f32, vars, 0x54) = -VarAt(f32, vars, 0x54);
        VarAt(f32, vars, 0xc8) = 1.8f * VarAt(f32, vars, 0x12c);
        VarAt(u32, vars, 0xcc) = 0x3fc00000;
        VarAt(f32, vars, 0xd0) = 1.8f * VarAt(f32, vars, 0x12c);
        u32 side = *(u32*)(a + 0x8c);
        VarAt(u16, vars, 0x148) = List_Insert(g_ObjLists[((side != 1) ? 2 : 0) + 7], obj);
        if (*(s32*)(a + 0x90) != 0)
            VarAt(u16, vars, 0x14a) = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
        else
            VarAt(u16, vars, 0x14a) = 0xffff;
        VarAt(u16, vars, 0x144) = List_Insert(g_ObjLists[14], obj);
        s32 list = side == 1 ? 0x13 : (side != 0) + 0x14;
        VarAt(u16, vars, 0x146) = List_Insert(g_ObjLists[list], obj);
        VarAt(f32, vars, 0x128) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x12c);
        VarAt(u32, vars, 0x130) = 0;
        VarAt(u32, vars, 0x134) = 0;
        VarAt(u32, vars, 0x138) = 0;
        VarAt(u32, vars, 0x13c) = 0;
        VarAt(u32, vars, 0x140) = 0;
        VarAt(u16, vars, 0x106) = 0xffff;
        VarAt(u16, vars, 0x104) = 0xffff;
        VarAt(u16, vars, 0x10a) = 0xffff;
        VarAt(u16, vars, 0x108) = 0xffff;
        VarAt(u8, vars, 0x124) = 0;
        VarAt(u16, vars, 0x126) = 0;
        VarAt(u32, vars, 0x14c) = 0;
        VarAt(u8, vars, 0x1d8) = 1;
        Obj_StartLoopSfx(vars, 0x150, 14.0f, 0.6f, 7, 0x14, 0x7f, 0x3c);
        if (g_AudioDataStatic == 0) {
            AiSys_Create((AiRec**)(vars + 0x6c), 0, obj, (void*)PowerGen_OnAiReset, NULL);
        } else {
            VarAt(u8, vars, 0x125) = 0;
            if (RE_GLOBAL(0x00704200, u8) != 0) {           // cutscene: the plates are already gone
                for (s32 i = 0; i < 7; i++) {
                    VarAt(s32, vars, 0xd4 + i * 4) = -1;
                    PowerGenDetach p;
                    SfxObj_InitDetachParams((f32*)&p);
                    p.life = 0.0f;
                    char node[16];
                    PowerGen_sprintf(node, "cb_trns%d", i + 1);
                    PowerGen_Detach(&p, obj, node);
                    Obj_Delete(VarAt(u16, vars, 0xf4 + i * 2));
                    VarAt(u16, vars, 0xf4 + i * 2) = 0xffff;
                }
                VarAt(u32, vars, 0xf0) = 1;
                VarAt(u16, vars, 0x126) = 7;
            }
        }
        Sfx_AttachCraftGlows(vars + 0x1dc, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY:
        Obj_StopLoopSfx(vars, 0x1d8, 0x150);
        if (g_AudioDataStatic == 0) {
            u8* a = VarAt(u8*, vars, 0x68);
            Ai_OnDestroyed(VarAt(AiRec*, vars, 0x6c), VarAt(u8, vars, 0x125) == 1, a, 0, (s32*)(a + 0x70));
            AiSys_Destroy((AiRec**)(vars + 0x6c));
        }
        ((PowerGenFreeGlowsFn)Sfx_FreeGlows)(vars + 0x1dc, VarAt(ModelInst*, vars, 0x30));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Sfx_UpdateLevelStrikes();
        u8 state = VarAt(u8, vars, 0x125);
        if (state == 0) {                                   // intact: the three parts spin against each other
            volatile f32 rot = VarAt(f32, *(u8**)(vars + 0x68), 0x94) * dt * 30.0f;
            VarAt(f32, vars, 0x134) = (f32)PowerGen_fmod(VarAt(f32, vars, 0x134) + rot, 360.0);
            VarAt(f32, vars, 0x130) = (f32)PowerGen_fmod(VarAt(f32, vars, 0x130) - rot, 360.0);
            VarAt(f32, vars, 0x138) = (f32)PowerGen_fmod(2.0f * rot + VarAt(f32, vars, 0x138), 360.0);
        } else if (state == 1) {                            // the top lifts off, the spin runs down
            VarAt(f32, vars, 0x13c) = dt / 1.5f + VarAt(f32, vars, 0x13c);
            if (VarAt(f32, vars, 0x13c) > 1.0f)
                VarAt(u32, vars, 0x13c) = 0x3f800000;
            VarAt(f32, vars, 0x140) = Math_SmoothStep(VarAt(f32, vars, 0x13c));
            volatile f32 rot = VarAt(f32, *(u8**)(vars + 0x68), 0x94) * dt * 30.0f * (1.0f - VarAt(f32, vars, 0x140));
            VarAt(f32, vars, 0x134) = (f32)PowerGen_fmod(VarAt(f32, vars, 0x134) + rot, 360.0);
            VarAt(f32, vars, 0x130) = (f32)PowerGen_fmod(VarAt(f32, vars, 0x130) - rot, 360.0);
            if (VarAt(u16, vars, 0x108) != 0xffff) {
                VarAt(f32, vars, 0x110) = VarAt(f32, vars, 0x110) - 6.0f;
                PowerGen_SpawnEffects(vars, 0);
            }
            if (VarAt(u16, vars, 0x10a) != 0xffff)
                PowerGen_SpawnEffects(vars, 1);
            if (VarAt(u8, vars, 0x124) == 2) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (*(s32*)(VarAt(u8*, vars, 0x68) + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(u32, vars, 0x14c) = 0;
        } else {
            VarAt(s32, vars, 0x14c) = VarAt(s32, vars, 0x14c) + g_FrameTicks;
            if (VarAt(s32, vars, 0x14c) > 0x14) {           // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (VarAt(u8, vars, 0x1dc) != 0xff)
            Sfx_AnimateGlows(vars + 0x1dc, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        if (g_AudioDataStatic == 0)
            Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x6c));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        PowerGen_PoseNode(VarAt(u8*, vars, 0x70), VarAt(u8*, vars, 0x9c), 0, VarAt(f32, vars, 0x134));
        PowerGen_PoseNode(VarAt(u8*, vars, 0x74), VarAt(u8*, vars, 0xa0), 0, VarAt(f32, vars, 0x130));
        PowerGen_PoseNode(VarAt(u8*, vars, 0x78), VarAt(u8*, vars, 0xa4), 1, VarAt(f32, vars, 0x140) * 2.0f);
        for (s32 i = 0; i < 8; i++) {
            if (VarAt(s32, vars, 0xd4 + i * 4) > 0)
                PowerGen_PoseNode(VarAt(u8*, vars, 0x7c + i * 4), VarAt(u8*, vars, 0xa8 + i * 4), 0, VarAt(f32, vars, 0x138));
        }
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x12c));
        if (Model_Draw(args[0], VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, VarAt(f32, vars, 0x128)) != 0 &&
            VarAt(u8, vars, 0x1dc) != 0xff)
            Sfx_DrawGlows(vars + 0x1dc, VarAt(ModelInst*, vars, 0x30), (u8*)data);
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), "03", 0, (ObjFrame*)(vars + 0x34), NULL, 0);
        VarAt(f32, vars, 0x4c) = -VarAt(f32, vars, 0x4c);
        VarAt(f32, vars, 0x50) = -VarAt(f32, vars, 0x50);
        VarAt(f32, vars, 0x54) = -VarAt(f32, vars, 0x54);
        HalVec3 beam;                                       // the energy beam shrinks while the top lifts off
        beam.x = (1.0f - VarAt(f32, vars, 0x140)) * VarAt(f32, vars, 0xc8);
        beam.y = (1.0f - VarAt(f32, vars, 0x140)) * VarAt(f32, vars, 0xcc);
        beam.z = (1.0f - VarAt(f32, vars, 0x140)) * VarAt(f32, vars, 0xd0);
        if (beam.y > 0.0f) {
            Frame_ToMatrixScaled((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x64) + 0x28), (ObjFrame*)(vars + 0x34), &beam);
            Model_Draw(args[0], VarAt(ModelInst*, vars, 0x64), (ObjFrame*)(vars + 0x34), VarAt(f32, vars, 0x128));
        }
        for (s32 i = 0; i < 2; i++) {                       // the flying parts draw themselves
            if (VarAt(u16, vars, 0x104 + i * 2) != 0xffff)
                msg_SendToList(VarAt(u16, vars, 0x104 + i * 2), 0xe, data);
        }
        if (VarAt(u8, vars, 0x1d8) != 0)
            snd3d_SetEmitter(vars + 0x150, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 0x7f);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        bool alive = g_AudioDataStatic == 0 ? Ai_GetHealth(VarAt(AiRec*, vars, 0x6c)) > 0 : true;
        if (alive) {
            Sfx_SpawnImpactByType((u8*)data);
            const char* part = hit->pos != NULL ? *(const char**)((u8*)hit->pos + 0x24) : NULL;
            if (part != NULL && part[0] == 'c' && part[1] == 'b' && part[2] == '_') {   // an armour plate "cb_trnsN"
                s32 i = part[7] - '1';
                if (VarAt(s32, vars, 0xd4 + i * 4) > 0) {
                    Obj_PlaySfx3D((HalVec3*)vars, 24.0f, 0.4f, 0x2a, 0x78, 0x3c);
                    VarAt(s32, vars, 0xd4 + i * 4) = VarAt(s32, vars, 0xd4 + i * 4) - (u16)hit->damage;
                    if (VarAt(s32, vars, 0xd4 + i * 4) <= 0) {      // the plate blows off
                        char locator[4] = {'c', 'b', (char)(i + '1'), 0};
                        ObjFrame at;
                        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), locator, 0, &at, NULL, 0);
                        f32 scale = VarAt(f32, vars, 0x12c);
                        Sfx_SpawnExplosionFlash(2, &at.pos, NULL, NULL, scale * 1.3f, scale * 1.9f, 0.8f, 0.6f);
                        Sfx_SpawnExplosionFlash(2, &at.pos, NULL, NULL, scale * 1.1f, scale * 2.0f, 0.8f, 0.5f);
                        Sfx_SpawnExplosionFlash(3, &at.pos, NULL, NULL, scale * 0.9f, scale * 2.2f, 0.8f, 0.45f);
                        Explosion_Spawn(&at.pos, scale * 4.0f);
                        Obj_PlaySfx3D((HalVec3*)vars, 24.0f, 0.6f, 0x23, 0x7d, 0x50);
                        if (VarAt(u16, vars, 0xf4 + i * 2) != 0xffff)
                            Obj_Delete(VarAt(u16, vars, 0xf4 + i * 2));
                        VarAt(u16, vars, 0xf4 + i * 2) = 0xffff;
                        PowerGenDetach p;
                        SfxObj_InitDetachParams((f32*)&p);
                        p.life = 0.0f;
                        PowerGen_Detach(&p, obj, part);
                        VarAt(u16, vars, 0x126) = VarAt(u16, vars, 0x126) + 1;
                        if (VarAt(s16, vars, 0x126) == 8) {          // all plates down: the top and the base break off
                            VarAt(u8, vars, 0x125) = 1;
                            SfxObj_InitDetachParams((f32*)&p);
                            p.offset.z = 0.0f;
                            p.offset.y = 0.0f;
                            p.offset.x = 0.0f;
                            p.vel.x = -0.5f;
                            p.vel.y = -2.8f;
                            p.vel.z = 0.5f;
                            p.gravity = 2.4f;
                            p.spin = 5.0f;
                            p.life = 2.5f;
                            VarAt(u16, vars, 0x104) = PowerGen_Detach(&p, obj, "maintrns");
                            p.vel.x = 0.2f;
                            p.vel.y = 0.2f;
                            p.vel.z = 0.9f;
                            p.gravity = 1.3f;
                            p.spin = 45.0f;
                            p.life = 3.4f;
                            VarAt(u16, vars, 0x106) = PowerGen_Detach(&p, obj, "base");
                            if (g_AudioDataStatic == 0) {
                                u8* ac = VarAt(u8*, vars, 0x68);
                                Node_Remove(VarAt(u16, vars, 0x146), obj);
                                Node_Remove(VarAt(u16, vars, 0x148), obj);
                                if (VarAt(u16, vars, 0x14a) != 0xffff)
                                    Node_Remove(VarAt(u16, vars, 0x14a), obj);
                                List_Insert(g_ObjLists[10], obj);
                                Actor_ApplyFlags(*(s32*)(ac + 0x78), *(s32*)(ac + 0x7c), *(s32*)(ac + 0x70), *(s32*)(ac + 0x74),
                                                 *(s32*)(ac + 0x80), *(s32*)(ac + 0x84));
                                Ai_CountMode1(obj);
                                Obj_SetFlag10(obj);
                            }
                            Obj_StopLoopSfx(vars, 0x1d8, 0x150);
                        }
                    }
                }
            } else {
                Obj_PlaySfx3D((HalVec3*)vars, 18.0f, 0.4f, 0x2a, 0x78, 0x3c);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        if (g_AudioDataStatic == 0)
            Ai_ForwardHit(obj, data);
        break;
    case 0xf: {                                             // a flying part reports its position
        u8* d = (u8*)data;
        for (s32 i = 0; i < 2; i++) {
            if (VarAt(u16, vars, 0x104 + i * 2) == *(u16*)d) {
                VarAt(u16, vars, 0x108 + i * 2) = VarAt(u16, vars, 0x104 + i * 2);
                VarAt(u32, vars, 0x10c + i * 0xc) = *(u32*)(d + 4);
                VarAt(u32, vars, 0x110 + i * 0xc) = *(u32*)(d + 8);
                VarAt(u32, vars, 0x114 + i * 0xc) = *(u32*)(d + 0xc);
                *(u16*)d = 0xffff;
                return 1;
            }
        }
        break;
    }
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x004A10E0, PowerGen_Handler);

// ---- Shield effect block (vars+0x38 of the shield objects): hand decompiled, checked against the disassembly ----------
// Layout: +0 list of vertex colour pointers (per mesh, 0 terminated), +4 the mesh data of the model instance,
// +8 four ripples of 0x3c bytes:
//   +0x00 u8 rgb start colour, +0x03 pad, +0x04 f32[3] colour delta (end - start), +0x10 f32 fade value (255 at the start),
//   +0x14 f32 threshold (dot product 0..65536 where the ripple begins), +0x18 s16[3] direction (x256),
//   +0x20 u16 flags (0 = slot free, 1 active, 2 point source, 4 band along the Y axis), +0x24 f32[3] spin rates (X, Y, Z deg/s),
//   +0x30 f32 age, +0x34 f32 age rate, +0x38 f32 fade amplitude.

// 0x004A69E5: allocates the colour pointer list (for every mesh vertex of the model the pointers to the vertex colours
// that belong to it) and clears the four ripple slots. The model gets flags 0x9010008.
void __cdecl Shield_FxInit(void* vars, void* inst)
{
    u8* mdl = *(u8**)(*(u8**)((u8*)inst + 0x1c) + 8);
    VarAt(u8*, vars, 4) = mdl;
    u8* mesh = *(u8**)(mdl + 0x20);
    u32** list = gsys_malloc((*(u32*)(mdl + 0x14) + *(s32*)(mesh + 0xc) * 4) * 4, 0);
    VarAt(u32**, vars, 0) = list;
    if (list == NULL)
        Assert_Fail("ilist != NULL", kShieldFile, 0x71);
    for (u32 i = 0; i < *(u32*)(mdl + 0x14); i++) {
        u32* rec = *(u32**)(mesh + 8);
        for (s32 n = *(s32*)(mesh + 0xc); n > 0; n--) {
            if ((rec[0] & 8) != 0 && (rec[0] & 0x10) != 0) {
                u16* idx = (u16*)((u8*)rec + ((rec[1] & 0xfc0000) >> 0x10));
                for (s32 j = 0; j < 4; j++) {
                    if (idx[j] == i)
                        *list++ = (u32*)((u8*)rec + j * 4 + ((rec[1] & 0x3f000) >> 10));
                }
            }
            rec = (u32*)((u8*)rec + ((rec[1] & 0x3f000000) >> 0x16));
        }
        *list++ = NULL;
    }
    for (s32 i = 0; i < 4; i++)
        VarAt(u16, vars, i * 0x3c + 0x28) = 0;
    VarAt(u32, mdl, 0xc) |= 0x9010008;
}
RE_HOOK(0x004A69E5, Shield_FxInit);

// 0x004A6B8A: recolours the model: for every vertex the colours of the active ripples are summed up (each ripple weighs
// by how far the vertex normal (s16 x, y, z at 8 byte steps in mdl+0x24) lies past the ripple's threshold) and written to
// every colour slot of the vertex.
void __cdecl Shield_FxDraw(void* vars)
{
    u8* mdl = VarAt(u8*, vars, 4);
    s16* normal = *(s16**)(mdl + 0x24);
    u32** list = VarAt(u32**, vars, 0);
    for (s32 n = *(s32*)(mdl + 0x14); n > 0; n--, normal += 4, list++) {
        f32 r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
        u8* rip = ((u8*)vars) + 8;
        for (s32 k = 0; k < 4; k++, rip += 0x3c) {
            u16 flags = *(u16*)(rip + 0x20);
            if (flags == 0)
                continue;
            s16* dir = (s16*)(rip + 0x18);
            f32 d;
            if (flags & 2) {
                d = (f32)crt_sqrt((double)(normal[0] * normal[0] + normal[2] * normal[2]));
                if (d > 0.0f)
                    d = (f32)(dir[0] * normal[0] + dir[2] * normal[2]) * 256.0f / d;
            } else if (flags & 4) {
                if (normal[1] < dir[1])
                    d = (256.0f - (f32)(dir[1] - normal[1])) * 256.0f;
                else
                    d = (256.0f - (f32)(normal[1] - dir[1])) * 256.0f;
            } else {
                d = (f32)(dir[0] * normal[0] + dir[1] * normal[1] + dir[2] * normal[2]);
            }
            d = d - *(f32*)(rip + 0x14);
            if (d <= 0.0f)
                continue;
            d = d / (65536.0f - *(f32*)(rip + 0x14));
            r = (f32)((double)rip[0] + *(f32*)(rip + 4) * d + r);
            g = (f32)((double)rip[1] + *(f32*)(rip + 8) * d + g);
            b = (f32)((double)rip[2] + *(f32*)(rip + 0xc) * d + b);
            a = (f32)((double)rip[3] + *(f32*)(rip + 0x10) * d + a);
        }
        r = r < 0.0f ? 0.0f : (r > 255.0f ? 255.0f : r);
        g = g < 0.0f ? 0.0f : (g > 255.0f ? 255.0f : g);
        b = b < 0.0f ? 0.0f : (b > 255.0f ? 255.0f : b);
        a = a < 0.0f ? 0.0f : (a > 255.0f ? 255.0f : a);
        u32 color = ((u32)(s32)a << 24) | ((u32)(s32)b << 16) | ((u32)(s32)g << 8) | (u32)(s32)r;
        for (; *list != NULL; list++)
            **list = color;
    }
    VarAt(u32, mdl, 0xc) |= 0x20;
    VarAt(u32, mdl, 0xc) &= 0xfffffe7f;
}
RE_HOOK(0x004A6B8A, Shield_FxDraw);

// 0x004A6FBE: ages the ripples (age += rate * dt). While a ripple is young its direction turns by the spin rates and the
// fade amplitude follows sin(pi * age); at age 1 the slot is released.
void __cdecl Shield_FxUpdate(void* vars, f32 dt)
{
    u8* rip = ((u8*)vars) + 8;
    for (s32 k = 0; k < 4; k++, rip += 0x3c) {
        if (*(u16*)(rip + 0x20) == 0)
            continue;
        *(f32*)(rip + 0x30) = *(f32*)(rip + 0x34) * dt + *(f32*)(rip + 0x30);
        if (*(f32*)(rip + 0x30) < 1.0f) {
            HalMatrix m;
            hal_MtxSetRotX(&m, *(f32*)(rip + 0x24) * dt);
            if (*(f32*)(rip + 0x28) != 0.0f)
                hal_MtxRotateY(&m, *(f32*)(rip + 0x28) * dt);
            if (*(f32*)(rip + 0x2c) != 0.0f)
                hal_MtxRotateZ(&m, *(f32*)(rip + 0x2c) * dt);
            s16* dir = (s16*)(rip + 0x18);
            HalVec3 in = {(f32)dir[0], (f32)dir[1], (f32)dir[2]};
            HalVec3 out;
            hal_MtxRotateVector(&m, &in, &out);
            f32 len = (f32)(crt_sqrt((double)(out.x * out.x + out.y * out.y + out.z * out.z)) / 256.0);
            if (len > 0.0f) {
                dir[0] = (s16)(s32)(out.x / len);
                dir[1] = (s16)(s32)(out.y / len);
                dir[2] = (s16)(s32)(out.z / len);
            }
            *(f32*)(rip + 0x10) = (f32)(crt_sin((double)(*(f32*)(rip + 0x30) * 3.14159274f)) * (double)*(f32*)(rip + 0x38));
        } else {
            *(u16*)(rip + 0x20) = 0;
        }
    }
}
RE_HOOK(0x004A6FBE, Shield_FxUpdate);

// 0x004A71D8: starts a ripple in a free slot. `colors` is a table of colour pairs (8 bytes: start rgba, end rgba), one
// of `count` pairs is chosen at random. Original bug: the random direction is written three times to the same s16
// (+0x18) instead of x, y, z, so y and z keep their old values; the callers overwrite the direction afterwards anyway
// (except the 4 band ripples that only use y, which stays stale).
void __cdecl Shield_FxStartRipple(void* rip, const u8* colors, s32 count)
{
    HalMatrix m;
    hal_MtxSetRotY(&m, (f32)crt_rand());
    colors += (crt_rand() % count) * 8;
    VarAt(s16, rip, 0x18) = (s16)(s32)(m.m[0] * 256.0f);
    VarAt(s16, rip, 0x18) = (s16)(s32)(m.m[3] * 256.0f);
    VarAt(s16, rip, 0x18) = (s16)(s32)(m.m[6] * 256.0f);
    VarAt(u8, rip, 0) = colors[0];
    VarAt(u8, rip, 1) = colors[1];
    VarAt(u8, rip, 2) = colors[2];
    VarAt(u8, rip, 3) = 0;
    VarAt(f32, rip, 4) = (f32)(colors[4] - colors[0]);
    VarAt(f32, rip, 8) = (f32)(colors[5] - colors[1]);
    VarAt(f32, rip, 0xc) = (f32)(colors[6] - colors[2]);
    VarAt(f32, rip, 0x10) = 255.0f;
    VarAt(f32, rip, 0x14) = 0.0f;
    VarAt(u16, rip, 0x20) = 1;
    VarAt(f32, rip, 0x24) = 0.0f;
    VarAt(f32, rip, 0x28) = 0.0f;
    VarAt(f32, rip, 0x2c) = 0.0f;
    VarAt(f32, rip, 0x30) = 0.0f;
    VarAt(f32, rip, 0x34) = 1.0f;
    VarAt(f32, rip, 0x38) = 128.0f;
}
RE_HOOK(0x004A71D8, Shield_FxStartRipple);

// Shield object variables (0x180 bytes, gsys_malloc): +0 ModelInst, +4 actor (Shield_Handler) or parent frame setup,
// +8 ObjBody, +0x38 effect block (see above, ends at +0x130), +0x130 f32 ripple timer, +0x138 f32 draw radius,
// +0x13c f32 scale (Shield_FxHandler: +0x13c..0x144 f32[3] scale), +0x17a s16 unseen counter, +0x17c u8 state.
// Message 5 (hit) of both shield handlers: flash and sound at the impact, then a ripple that runs away from the hit.
// `hit` is the ObjHitMsg; the ripple (if requested) is started toward the impact direction in model space.
static inline void Shield_OnHit(void* vars, ObjHitMsg* hit, bool ripple)
{
    ModelInst* inst = VarAt(ModelInst*, vars, 0);
    if (hit->type != 7 && hit->pos != NULL) {
        s32 palIdx = 0xc;
        const u8* color;
        switch (hit->type) {
        case 0: case 1: case 3: case 5: case 6: color = ((const u8*)(RE_ADDR(0x005FEBF8))); break;
        case 2: case 4: color = ((const u8*)(RE_ADDR(0x005FEBFC))); palIdx = 0xe; break;
        default: color = NULL; break;
        }
        Fireball_SpawnEx(((HalVec3*)(hit->pos)), 0.2f, 1.4f, color);
        sndAddEmitter(NULL, ((HalVec3*)(((u8*)(vars)) + 8)), ((HalVec3*)(((u8*)(vars)) + 0x2c)), 16.0f, 0.8f, 0, 0xc,
                      0x7f, 0x50);
        if (ripple) {
            void* rip = Shield_FxFindFreeRipple(((u8*)(vars)) + 0x38);
            if (rip != NULL) {
                HalMatrix inv;
                HalVec3 dir;
                hal_MtxInverse(&inv, ((HalMatrix*)(((u8*)(inst)) + 0x28)));
                hal_MtxRotateVector(&inv, ((HalVec3*)(((u8*)(hit->pos)) + 0xc)), &dir);
                hal_VecNormalize(&dir);
                Shield_FxStartRipple(rip, ((u8*)(g_ShieldPalette)) + palIdx * 4, 1);
                VarAt(f32, rip, 0x14) = 60000.0f;
                VarAt(s16, rip, 0x18) = (s16)(s32)(dir.x * -256.0f);
                VarAt(s16, rip, 0x1a) = (s16)(s32)(dir.y * -256.0f);
                VarAt(s16, rip, 0x1c) = (s16)(s32)(dir.z * -256.0f);
            }
        }
    }
    if (hit->sourceId != -1)
        Obj_Delete((u16)hit->sourceId);
}

// Links the model at the head of the view's draw list (data[0] points to the list head).
static inline void Shield_LinkDraw(ModelInst* inst, void* data)
{
    void** list = *(void***)data;
    inst->drawNext = *list;
    if (inst->drawNext != NULL)
        ((void**)inst->drawNext)[1] = &inst->drawNext;
    inst->drawPrev = NULL;
    *list = &inst->drawNext;
}

// 0x004A7327: shield effect object that is attached to another object (data: ObjFrame, velocity, scale f32[3] at +0x30,
// parent object id u16 at +0x3c, model name at +0x40). Always returns 1.
s32 __cdecl Shield_FxHandler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* d = (u8*)data;
        vars = gsys_malloc(0x180, 0);
        obj->mem = vars;
        if (vars == NULL)
            Assert_Fail("shield != NULL", kShieldFile, 0x28c);
        obj->frame = ((u8*)(vars)) + 8;
        memcpy(((u8*)(vars)) + 8, d, 0x30);
        VarAt(u8, vars, 0x17c) = 0;
        VarAt(ModelInst*, vars, 0) = Model_CreateInst(*(const char**)(d + 0x40));
        obj->inst = VarAt(ModelInst*, vars, 0);
        if (VarAt(ModelInst*, vars, 0) == NULL)
            Assert_Fail("shield->inst != NULL", kShieldFile, 0x294);
        Shield_FxInit(((u8*)(vars)) + 0x38, VarAt(ModelInst*, vars, 0));
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0);
        VarAt(u32, def, 0x58) = 0;
        f32 inv = 1.0f / VarAt(f32, def, 0x34);
        VarAt(f32, vars, 0x13c) = inv * *(f32*)(d + 0x30);
        VarAt(f32, vars, 0x140) = inv * *(f32*)(d + 0x34);
        VarAt(f32, vars, 0x144) = inv * *(f32*)(d + 0x38);
        f32 big = VarAt(f32, vars, 0x13c);
        if (VarAt(f32, vars, 0x140) > big)
            big = VarAt(f32, vars, 0x140);
        if (VarAt(f32, vars, 0x144) > big)
            big = VarAt(f32, vars, 0x144);
        VarAt(f32, vars, 0x138) = VarAt(f32, def, 0x44) * big;
        List_Insert(g_ObjLists[6], obj);
        List_Insert(g_ObjLists[14], obj);
        VarAt(u16, vars, 0x178) = *(u16*)(d + 0x3c);
        ObjFrame* parent = Obj_GetFrame(*(u16*)(d + 0x3c));
        HalMatrix pm, pinv;
        Frame_ToMatrix(&pm, parent, 1.0f);
        pm.t.x = 0.0f;
        pm.t.y = 0.0f;
        pm.t.z = 0.0f;
        hal_MtxInverse(&pinv, &pm);
        HalVec3 rel = {VarAt(f32, vars, 8) - parent->pos.x, VarAt(f32, vars, 0xc) - parent->pos.y,
                       VarAt(f32, vars, 0x10) - parent->pos.z};
        ObjFrame local;
        hal_MtxTransformPoint(&pinv, &rel, &local.pos);
        hal_MtxTransformPoint(&pinv, ((HalVec3*)(((u8*)(vars)) + 0x14)), &local.fwd);
        hal_MtxTransformPoint(&pinv, ((HalVec3*)(((u8*)(vars)) + 0x20)), &local.up);
        Frame_ToMatrix(((HalMatrix*)(((u8*)(vars)) + 0x148)), &local, 1.0f);
        break;
    }
    case MSG_DESTROY:
        Shield_FxFree(((u8*)(vars)) + 0x38);
        Model_FreeInst(VarAt(ModelInst*, vars, 0));
        break;
    case MSG_UPDATE: {
        f32 dt = *((f32*)(data));
        ObjFrame* parent = Obj_GetFrame(VarAt(u16, vars, 0x178));
        HalMatrix pm, world;
        Frame_ToMatrix(&pm, parent, 1.0f);
        hal_MtxMul(&pm, ((HalMatrix*)(((u8*)(vars)) + 0x148)), &world);
        Frame_FromMatrix(((ObjFrame*)(((u8*)(vars)) + 8)), &world);
        memcpy(((u8*)(vars)) + 0x2c, ((u8*)(parent)) + 0x24, 12);
        Shield_FxUpdate(((u8*)(vars)) + 0x38, dt);
        break;
    }
    case MSG_DRAW: {
        s32 i;
        for (i = 0; i < 4; i++) {
            if (VarAt(u16, vars, i * 0x3c + 0x60) != 0)
                break;
        }
        if (i >= 4)
            break;
        ModelInst* inst = VarAt(ModelInst*, vars, 0);
        if (Model_IsVisible(*(void**)data, inst, ((ObjFrame*)(((u8*)(vars)) + 8)), VarAt(f32, vars, 0x138))) {
            Frame_ToMatrixScaled(((HalMatrix*)(((u8*)(inst)) + 0x28)), ((ObjFrame*)(((u8*)(vars)) + 8)),
                                 ((HalVec3*)(((u8*)(vars)) + 0x13c)));
            Shield_FxDraw(((u8*)(vars)) + 0x38);
            Shield_LinkDraw(inst, data);
        }
        break;
    }
    case MSG_HIT:
        Shield_OnHit(vars, ((ObjHitMsg*)(data)), true);
        break;
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x004A7327, Shield_FxHandler);

// Actor record of the shield (type 0x32): +0x06 object id, +0x10 position, +0x28 scale, +0x6c nonzero = delete when far
// from the viewer, +0x74 counter index / +0x78 value, +0x7c flag index / +0x80 flag value (either one triggers the
// collapse of the shield).

// 0x004A6020: shield generator field. States (vars+0x17c): 0 intact (random ripples), 1 collapse triggered (a ripple
// band runs down), 2 band running, 3 fading until the last ripple is gone, then the object deletes itself.
s32 __cdecl Shield_Handler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        vars = gsys_malloc(0x180, 0);
        obj->mem = vars;
        if (vars == NULL)
            Assert_Fail("shield != NULL", kShieldFile, 0x152);
        obj->frame = ((u8*)(vars)) + 8;
        VarAt(u8*, vars, 4) = a;
        VarAt(f32, vars, 8) = *(f32*)(a + 0x10);
        VarAt(f32, vars, 0xc) = *(f32*)(a + 0x14);
        VarAt(f32, vars, 0x10) = *(f32*)(a + 0x18);
        VarAt(f32, vars, 0x20) = 0.0f;
        VarAt(f32, vars, 0x24) = 1.0f;
        VarAt(f32, vars, 0x28) = 0.0f;
        VarAt(f32, vars, 0x14) = 0.0f;
        VarAt(f32, vars, 0x18) = 0.0f;
        VarAt(f32, vars, 0x1c) = 1.0f;
        VarAt(f32, vars, 0x34) = 0.0f;
        VarAt(f32, vars, 0x30) = 0.0f;
        VarAt(f32, vars, 0x2c) = 0.0f;
        VarAt(u16, vars, 0x17a) = 0;
        VarAt(u8, vars, 0x17c) = 0;
        VarAt(ModelInst*, vars, 0) = Model_CreateInst("shield");
        obj->inst = VarAt(ModelInst*, vars, 0);
        if (VarAt(ModelInst*, vars, 0) == NULL)
            Assert_Fail("shield->inst != NULL", kShieldFile, 0x165);
        Shield_FxInit(((u8*)(vars)) + 0x38, VarAt(ModelInst*, vars, 0));
        u8* def = *(u8**)VarAt(ModelInst*, vars, 0);
        VarAt(u32, def, 0x58) = 0;
        VarAt(f32, def, 0x48) = 1.0f;
        VarAt(f32, def, 0x54) = 0.0f;
        VarAt(f32, def, 0x50) = 0.0f;
        VarAt(f32, def, 0x4c) = 0.0f;
        void* rip = Shield_FxFindFreeRipple(((u8*)(vars)) + 0x38);
        Shield_FxStartRipple(rip, ((u8*)(g_ShieldPalette)) + 0x18, 1);
        VarAt(f32, rip, 0x14) = 40000.0f;
        VarAt(s16, rip, 0x18) = 0x100;
        VarAt(s16, rip, 0x1c) = 0;
        VarAt(s16, rip, 0x1a) = 0;
        VarAt(f32, rip, 0x2c) = 180.0f;
        VarAt(f32, rip, 0x28) = 0.0f;
        VarAt(f32, rip, 0x24) = 0.0f;
        VarAt(u16, rip, 0x20) |= 4;
        VarAt(f32, rip, 0x34) = 0.0f;
        VarAt(f32, rip, 0x30) = 0.5f;
        VarAt(f32, vars, 0x130) = 0.0f;
        VarAt(f32, vars, 0x13c) = (1.0f / VarAt(f32, def, 0x34)) * *(f32*)(a + 0x28);
        VarAt(f32, vars, 0x138) = VarAt(f32, def, 0x44) * *(f32*)(a + 0x28);
        Frame_ToMatrix(((HalMatrix*)(((u8*)(VarAt(ModelInst*, vars, 0))) + 0x28)), ((ObjFrame*)(((u8*)(vars)) + 8)),
                       VarAt(f32, vars, 0x13c));
        List_Insert(g_ObjLists[6], obj);
        List_Insert(g_ObjLists[14], obj);
        break;
    }
    case MSG_DESTROY:
        Shield_FxFree(((u8*)(vars)) + 0x38);
        VarAt(u16, VarAt(u8*, vars, 4), 6) = 0xffff;
        if (VarAt(u8, vars, 0x17c) == 0)
            Map_AllocNode(VarAt(void*, vars, 4), ((ObjFrame*)(VarAt(u8*, vars, 4) + 0x10)));
        Model_FreeInst(VarAt(ModelInst*, vars, 0));
        break;
    case MSG_UPDATE: {
        f32 dt = *((f32*)(data));
        u8* a = VarAt(u8*, vars, 4);
        s32 i;
        u8 state = VarAt(u8, vars, 0x17c);
        if (state == 0) {
            if (*(s32*)(a + 0x6c) != 0) {
                if (L3d_IsNearViewer(((HalVec3*)(((u8*)(vars)) + 8))) != 0) {
                    VarAt(u16, vars, 0x17a) = 0;
                } else {
                    VarAt(u16, vars, 0x17a) = VarAt(u16, vars, 0x17a) + g_FrameTicks;
                    if (VarAt(s16, vars, 0x17a) > 0x14) {
                        Obj_Delete(obj->id);
                        return 1;
                    }
                }
            }
            if (*(s32*)(a + 0x7c) != 0 && g_GameFlags[*(s32*)(a + 0x7c)] == *(u32*)(a + 0x80))
                VarAt(u8, vars, 0x17c) = 1;
            if (*(s32*)(a + 0x74) != 0 && g_GameCounters[*(s32*)(a + 0x74)] >= *(s32*)(a + 0x78))
                VarAt(u8, vars, 0x17c) = 1;
            VarAt(f32, vars, 0x130) = VarAt(f32, vars, 0x130) - dt;
            if (VarAt(f32, vars, 0x130) < 0.0f) {
                void* rip = Shield_FxFindFreeRipple(((u8*)(vars)) + 0x38);
                if (rip != NULL) {
                    Shield_FxStartRipple(rip, g_ShieldPalette, 3);
                    VarAt(f32, rip, 0x14) = 40000.0f;
                    VarAt(f32, rip, 0x28) = (f32)(0xb4 - crt_rand() % 0x168);
                    if (crt_fabs(VarAt(f32, rip, 0x28)) < 90.0)
                        VarAt(f32, rip, 0x28) = VarAt(f32, rip, 0x28) + (VarAt(f32, rip, 0x28) < 0.0f ? -90.0f : 90.0f);
                    VarAt(u16, rip, 0x20) |= 2;
                    VarAt(f32, vars, 0x130) = (f32)(crt_rand() & 0xff) * 1.0f / 255.0f + 1.0f;
                }
            }
        } else if (state == 1) {
            for (i = 0; i < 4; i++) {
                if (VarAt(u16, vars, i * 0x3c + 0x60) != 0 && VarAt(f32, vars, i * 0x3c + 0x74) == 0.0f)
                    VarAt(f32, vars, i * 0x3c + 0x74) = 1.0f;
            }
            void* rip = Shield_FxFindFreeRipple(((u8*)(vars)) + 0x38);
            if (rip != NULL) {
                Shield_FxStartRipple(rip, ((u8*)(g_ShieldPalette)) + 0x18, 1);
                VarAt(s16, rip, 0x1c) = 0;
                VarAt(s16, rip, 0x18) = 0;
                VarAt(s16, rip, 0x1a) = -256;
                VarAt(f32, rip, 0x38) = 255.0f;
                VarAt(u16, rip, 0x20) |= 4;
                VarAt(f32, rip, 0x14) = 50000.0f;
                VarAt(f32, rip, 0x30) = 0.5f;
                VarAt(f32, rip, 0x34) = 0.0f;
                VarAt(f32, vars, 0x130) = 1.0f;
                VarAt(u8, vars, 0x17c) = 2;
            }
        } else if (state == 2) {
            for (i = 0; i < 4; i++) {
                if (VarAt(u16, vars, i * 0x3c + 0x60) != 0 && VarAt(s16, vars, i * 0x3c + 0x5a) == -256) {
                    VarAt(f32, vars, i * 0x3c + 0x54) = VarAt(f32, vars, 0x130) * 50000.0f;
                    break;
                }
            }
            VarAt(f32, vars, 0x130) = VarAt(f32, vars, 0x130) - dt;
            if (VarAt(f32, vars, 0x130) < -1.0f) {
                // Original quirk: when no ripple matched, i == 4 and this writes past the ripple array (vars+0x164).
                VarAt(f32, vars, i * 0x3c + 0x74) = 0.5f;
                VarAt(u8, vars, 0x17c) = 3;
            }
        } else {
            for (i = 0; i < 4; i++) {
                if (VarAt(u16, vars, i * 0x3c + 0x60) != 0)
                    break;
            }
            if (i >= 4) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Shield_FxUpdate(((u8*)(vars)) + 0x38, dt);
        break;
    }
    case MSG_DRAW: {
        ModelInst* inst = VarAt(ModelInst*, vars, 0);
        if (Model_IsVisible(*(void**)data, inst, ((ObjFrame*)(((u8*)(vars)) + 8)), VarAt(f32, vars, 0x138))) {
            Shield_FxDraw(((u8*)(vars)) + 0x38);
            Shield_LinkDraw(inst, data);
        }
        break;
    }
    case MSG_HIT:
        Shield_OnHit(vars, ((ObjHitMsg*)(data)), VarAt(u8, vars, 0x17c) == 0);
        break;
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x004A6020, Shield_Handler);
