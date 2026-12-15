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
