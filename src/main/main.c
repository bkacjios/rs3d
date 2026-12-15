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
