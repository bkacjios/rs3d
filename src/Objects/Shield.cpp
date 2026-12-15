// Object type Shield (original src/Objects/Shield.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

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
    if (VarAt<u8>(vars, 0xb0) == 0) {
        VarAt<u8>(vars, 0xb0) = 1;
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
    if (g_ShieldPalette == nullptr)
        Assert_Fail("shield_col != NULL", kShieldFile, 0x358);
}
RE_HOOK(0x004A79E2, Shield_LoadPalette);

// 0x004A7181: frees the effect block (the first field of the shield vars)
void __cdecl Shield_FxFree(void* vars) { gsys_free(VarAt<void*>(vars, 0)); }
RE_HOOK(0x004A7181, Shield_FxFree);

// 0x004A7191: finds an idle ripple slot (4 slots of 0x3c bytes from +8, free when the u16 at slot+0x20 is 0); NULL if
// all are busy
void* __cdecl Shield_FxFindFreeRipple(void* vars)
{
    for (int i = 0; i < 4; i++) {
        if (VarAt<u16>(vars, i * 0x3c + 0x28) == 0)
            return static_cast<u8*>(vars) + i * 0x3c + 8;
    }
    return nullptr;
}
RE_HOOK(0x004A7191, Shield_FxFindFreeRipple);

// 0x004A2B81 (PowerGen, vars layout of the generator: actor at +0x68, AI at +0x6c): resets the eight armour slots
// (+0xd4[i]) to the actor's hit points for the difficulty, the state byte +0x125 and the AI.
void __cdecl PowerGen_OnAiReset(GameObj* obj)
{
    void* vars = obj->mem;
    VarAt<u8>(vars, 0x125) = 0;
    for (int i = 0; i < 8; i++)
        VarAt<u32>(vars, 0xd4 + i * 4) = *(u32*)(VarAt<u8*>(vars, 0x68) + 0x6c + g_Difficulty * 4);
    Ai_InitHealth(VarAt<void*>(vars, 0x6c), reinterpret_cast<s32*>(VarAt<u8*>(vars, 0x68) + 0x6c), VarAt<void*>(vars, 0x68));
    Ai_SetMode(VarAt<AiRec*>(vars, 0x6c), *(s16*)(VarAt<u8*>(vars, 0x68) + 0x8c));
}
RE_HOOK(0x004A2B81, PowerGen_OnAiReset);

// 0x004A2C13: one of the eight generator armour plates (index `arg2`, position at vars+0x10c + 12 * index, object id
// at +0x108, +0x104) is shot off: 12 sparks flying out of it (every second one with a small explosion), four flashes,
// then the plate object is deleted and the destroyed-plate counter (+0x124) goes up.
void __cdecl PowerGen_SpawnEffects(void* vars, u32 arg2)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    u8 color[4] = {0xff, 0xff, 0xff, 0x80};
    u32 idx = arg2 & 0xff;
    HalVec3* at = reinterpret_cast<HalVec3*>(static_cast<u8*>(vars) + idx * 0xc + 0x10c);
    for (u8 i = 0; i < 0xc; i++) {
        HalVec3 p, v;
        Sfx_RandomConeDir(&p, &v, 1.5f, 0x78, 0, 0);
        p.x = at->x + p.x;
        p.y = at->y + p.y;
        p.z = at->z + p.z;
        Sfx_RandomRange(&v.x, 2.0f, 4.0f);
        f32 scale = static_cast<f32>((crt_fabs(Obj_RandSigned(320.0f)) + 0.6000000238418579) * 1.5);
        f32 life = static_cast<f32>((crt_fabs(Obj_RandSigned(128.0f)) + 1.0) * 3.0 + 6.0);
        f32 spin = static_cast<f32>(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0);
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
    Obj_Delete(VarAt<u16>(vars, idx * 2 + 0x108));
    VarAt<u16>(vars, idx * 2 + 0x108) = 0xffff;
    VarAt<u16>(vars, idx * 2 + 0x104) = 0xffff;
    VarAt<u8>(vars, 0x124) = VarAt<u8>(vars, 0x124) + 1;
}
RE_HOOK(0x004A2C13, PowerGen_SpawnEffects);
