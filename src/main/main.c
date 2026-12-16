// src/main/main.c (platform): per-level parameter accessors, application descriptor
// getters and small helpers of the game executable's main module.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/gsys.h"
#include "platform/game.h"

#define g_GameInfo       RE_GLOBAL(0x00704220, GameInfo)
#define g_LevelParams    RE_ARRAY(0x005F8EB0, LevelParams)
#define g_AppDescriptor  RE_GLOBAL(0x005F8898, AppDescriptor)

// Parameters of the level being played (g_GameInfo.level indexes g_LevelParams).
#define CUR_LEVEL (g_LevelParams[g_GameInfo.level])

// 0046c925: GameInfo.flags bit 0 zeroes this on levels 6, 7 and 13.
u32 __cdecl Level_GetParam04()
{
    u8 level = g_GameInfo.level;
    if ((g_GameInfo.flags & 1) && (level == 13 || level == 6 || level == 7))
        return 0;
    return g_LevelParams[level].unk_04;
}
RE_HOOK(0x0046C925, Level_GetParam04);

// 0046c971: same, but only levels 6 and 13 are zeroed.
u32 __cdecl Level_GetParam04b()
{
    u8 level = g_GameInfo.level;
    if ((g_GameInfo.flags & 1) && (level == 13 || level == 6))
        return 0;
    return g_LevelParams[level].unk_04;
}
RE_HOOK(0x0046C971, Level_GetParam04b);

u32 __cdecl Level_GetParam0C() { return CUR_LEVEL.unk_0c; }   // 0046c9b0
RE_HOOK(0x0046C9B0, Level_GetParam0C);

u32 __cdecl Level_GetParam10() { return CUR_LEVEL.unk_10; }   // 0046c9c5
RE_HOOK(0x0046C9C5, Level_GetParam10);

f32 __cdecl Level_GetParam14() { return CUR_LEVEL.unk_14; }   // 0046c9da
RE_HOOK(0x0046C9DA, Level_GetParam14);

f32 __cdecl Level_GetParam18() { return CUR_LEVEL.unk_18; }   // 0046c9ef
RE_HOOK(0x0046C9EF, Level_GetParam18);

// 0046ca04
void __cdecl Level_GetRGB20(u8* rgb)
{
    rgb[0] = CUR_LEVEL.rgb20[0];
    rgb[1] = CUR_LEVEL.rgb20[1];
    rgb[2] = CUR_LEVEL.rgb20[2];
}
RE_HOOK(0x0046CA04, Level_GetRGB20);

// 0046ca4a
void __cdecl Level_GetColor1C(u32* color) { *color = CUR_LEVEL.color1C; }
RE_HOOK(0x0046CA4A, Level_GetColor1C);

// 0046ca64: sign-extended 16 bit value.
s32 __cdecl Level_GetParam24() { return CUR_LEVEL.unk_24; }
RE_HOOK(0x0046CA64, Level_GetParam24);

// 0046ca7a / 0046ca85: video size from the application descriptor.
s16 __cdecl App_GetScreenWidth() { return (s16)g_AppDescriptor.video.width; }
RE_HOOK(0x0046CA7A, App_GetScreenWidth);

s16 __cdecl App_GetScreenHeight() { return (s16)g_AppDescriptor.video.height; }
RE_HOOK(0x0046CA85, App_GetScreenHeight);

// 0046ca90: true for craft 1 (Y-Wing), 2 (A-Wing) and 5 (Millennium Falcon).
s32 __cdecl Craft_IsFlag(s32 craft)
{
    return craft == 1 || craft == 2 || craft == 5;
}
RE_HOOK(0x0046CA90, Craft_IsFlag);

// 0046caf9 / 0046cb62: the original had a per-level switch that the build
// compiled out ("if (1)"): constants for every level.
u32 __cdecl Level_GetConst800() { return 0x800; }
RE_HOOK(0x0046CAF9, Level_GetConst800);

u32 __cdecl Level_GetConst2000() { return 2000; }
RE_HOOK(0x0046CB62, Level_GetConst2000);

// 0046c257: copies the next blank/tab separated token of a command line to
// `token` (NUL terminated) and returns the position after it.
char* __cdecl CmdLine_NextToken(char* src, char* token)
{
    while (*src == ' ' || *src == '\t')
        src++;
    while (*src != ' ' && *src != '\t' && *src != '\0')
        *token++ = *src++;
    *token = '\0';
    return src;
}
RE_HOOK(0x0046C257, CmdLine_NextToken);

// 0046c2d0: turns file offsets into addresses in a bitmap header: the 8 mip
// pointers at +0x00..0x1c and the pointers at +0x20 and +0x24, when nonzero.
void __cdecl Bitmap_Relocate(void* header, s32 base)
{
    u32* p = ((u32*)(header));
    for (int i = 0; i < 8; i++) {
        if (p[i] != 0)
            p[i] += base;
    }
    if (p[8] != 0)
        p[8] += base;
    if (p[9] != 0)
        p[9] += base;
}
RE_HOOK(0x0046C2D0, Bitmap_Relocate);

// ---- object helpers (00466142, 00466160) --------------------------------
typedef struct PLATFORM_HalVec3 { f32 x, y, z; } PLATFORM_HalVec3;
RE_FUNC(0x00568950, void, __fastcall, PLATFORM_hal_MtxTransformPoint, (void* m, PLATFORM_HalVec3* in, PLATFORM_HalVec3* out));
RE_FUNC(0x0046D35C, u16, __cdecl, PLATFORM_List_Create, (void* owner));

// 00466142: world position of the object's mesh centre: object matrix (+0x28) applied to
// the mesh header's centre (+0x4c of the pointer stored at +0).
void __cdecl Object_GetCenter(void* obj, f32* out)
{
    PLATFORM_hal_MtxTransformPoint((u8*)obj + 0x28, (PLATFORM_HalVec3*)(*(u8**)obj + 0x4c), (PLATFORM_HalVec3*)out);
}
RE_HOOK(0x00466142, Object_GetCenter);

// 00466160: creates the 32 object lists (OBJLIST_*), ids stored in g_ObjLists (0x7071a0).
void __cdecl ObjLists_Create()
{
    u16* lists = RE_ARRAY(0x007071A0, u16);
    for (int i = 0; i < 0x20; i++)
        lists[i] = PLATFORM_List_Create(0);
}
RE_HOOK(0x00466160, ObjLists_Create);

// ---- object geometry (00465e03, 00465e74, 00465feb) ------------------------
// Scene objects here are ModelInst-style records: +0x00 pointer to the model (bounding sphere
// centre at +0x4c, radius at +0x48), +0x08 u16 flags, +0x0b u8 sphere cache slot, +0x08 of a
// node = parent link, +0x1c of a node = local matrix, +0x28 of an object = world matrix.
RE_FUNC(0x005682E0, void, __fastcall, PLATFORM_hal_MtxMul, (void* a, void* b, void* out));
RE_FUNC(0x0059E274, double, __cdecl, PLATFORM_crt_sqrt, (double x));

#define g_SphereFreeCount RE_GLOBAL(0x007079E0, u16)
#define g_SphereSlotStack RE_ARRAY(0x00707A00, u8)
#define g_SphereCache     RE_ARRAY(0x007071E0, f32)    // 64 slots of {x, y, z, radius^2}
#define g_SphereOverflow  RE_ARRAY(0x0064AEB0, f32)    // used when all slots are taken

// Round every f32 local when it is assigned, as the original's stores to stack slots do.
#pragma GCC push_options
#pragma GCC optimize("excess-precision=standard")

// 00465e03: world matrix of a node: its matrix composed with all parents (link at +8). The
// partial products alternate between the two 0x30-byte matrices in `scratch`. Returns the last
// one written, or the node's own matrix (+0x1c) when it has no parent.
void* __cdecl Object_GetWorldMatrix(void* node, void* scratch)
{
    u8* n = node;
    if (*(u8**)(n + 8) == NULL)
        return n + 0x1c;
    u32 depth = 0;
    u8* acc = n + 0x1c;
    u8* out = NULL;
    while ((n = *(u8**)(n + 8)) != NULL) {
        depth++;
        out = (u8*)scratch + (depth & 1) * 0x30;
        PLATFORM_hal_MtxMul(n + 0x1c, acc, out);
        acc = out;
    }
    return out;
}
RE_HOOK(0x00465E03, Object_GetWorldMatrix);

// 00465e74: bounding sphere {centre xyz, radius^2} of an object in world space, cached in a
// 16 byte slot of g_SphereCache (slot index in obj+0x0b, taken from the free stack
// g_SphereSlotStack[1..g_SphereFreeCount]). When no slot is free the result goes to a single
// static sphere that the next call overwrites. radius^2 = model radius (x4 with flag 0x40)
// times the sum of three squared matrix entries (+0x2c, +0x38, +0x44).
f32* __cdecl Object_GetBoundingSphere(s32* obj)
{
    u8* o = (u8*)obj;
    if (o[0xb] != 0)
        return g_SphereCache + (o[0xb] - 1) * 4;

    f32* sphere;
    if (g_SphereFreeCount > 0) {
        o[0xb] = g_SphereSlotStack[g_SphereFreeCount];
        g_SphereFreeCount--;
        sphere = g_SphereCache + (o[0xb] - 1) * 4;
    } else {
        sphere = g_SphereOverflow;
    }
    u8* model = *(u8**)o;
    PLATFORM_hal_MtxTransformPoint(o + 0x28, (PLATFORM_HalVec3*)(model + 0x4c), (PLATFORM_HalVec3*)sphere);
    f32 radius;
    if (*(u16*)(o + 8) & 0x40)
        radius = *(f32*)(model + 0x48) * 4.0f;
    else
        radius = *(f32*)(model + 0x48);
    f32* m = (f32*)o;
    sphere[3] = (m[0xb] * m[0xb] + m[0xe] * m[0xe] + m[0x11] * m[0x11]) * radius;
    return sphere;
}
RE_HOOK(0x00465E74, Object_GetBoundingSphere);

// 00465feb: ray (origin, direction) against the bounding sphere. Returns the distance to the
// entry point in units of |dir| (so 0..1 along a segment dir long), or -1.0 for a miss. A
// ray starting inside the sphere or pointing at it is tested; one starting outside and
// pointing away misses. Result 0xffffffff/-1.0f constant is read from 0x5c02f0.
f32 __cdecl Object_RaySphereHit(s32* obj, f32* origin, f32* dir)
{
    f32* sphere = Object_GetBoundingSphere(obj);
    f32 dx = sphere[0] - origin[0];
    f32 dy = sphere[1] - origin[1];
    f32 dz = sphere[2] - origin[2];
    f32 along = dx * dir[0] + dy * dir[1] + dz * dir[2];   // projection of centre on the ray
    f32 dist2 = dx * dx + dy * dy + dz * dz;
    if (!(dist2 > sphere[3]) || along >= 0.0f) {
        f32 t = (sphere[3] - dist2) + along * along / (dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (t > 0.0f) {
            // the original divides by the unrounded sqrt but compares and divides the result
            // by the f32 copy of it
            double lenExact = PLATFORM_crt_sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
            f32 len = lenExact;
            double a = along / lenExact;
            double h = a - PLATFORM_crt_sqrt(t);
            f32 hit = h;
            if (!(h > len))
                return hit / len;
        }
    }
    return -1.0f;
}
RE_HOOK(0x00465FEB, Object_RaySphereHit);

#pragma GCC pop_options
