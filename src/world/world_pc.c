// world_pc.c (funcmap 0x004d8a8c..0x004d8e50): PC terrain textures and the view distance.
// World_SetDetail and World_SetDetailTable (same range) are in world.c.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "re/hook.h"
#include "main/extern.h"
#if defined(RE_MODERN_RENDERER) && defined(RE_ENHANCEMENTS)
#include <math.h>
#include "world/tile_local.h"
int modern_FarView(void);   // bgfx_glue/modern_options.c: the video page's Far view, or the editor's
#endif

RE_FUNC(0x0059E470, int, __cdecl, wpc_sprintf, (char* out, const char* fmt, ...));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x005873F0, u32, __stdcall, gsys_GetResourceLength, (int group, const char* name));
RE_FUNC(0x00586E60, int, __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, int group, const char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, gsys_UnloadResource, (u32 thread, int slot));

#define g_LevelResGroup  RE_GLOBAL(0x007051F0, s32)
#define g_GameThreadId   RE_GLOBAL(0x00704FF0, u32)
#define wpc_Viewport0Cam RE_GLOBAL(0x00705004, u8*)     // g_Viewports[0].camera
#define wpc_CurrentLevel RE_GLOBAL(0x00704264, u32)     // g_CurrentLevel
#define g_WorldViewDist  RE_GLOBAL(0x00602710, f32)     // view distance in tiles (14.5 at start)
#define g_WorldDistNear  RE_GLOBAL(0x00650744, f32)     // World_SetDetail a
#define g_WorldDistFar   RE_GLOBAL(0x00650748, f32)     // World_SetDetail b
#define g_WorldLodHighY  RE_GLOBAL(0x006507F0, f32)
#define g_WorldLodLowY   RE_GLOBAL(0x0065074C, f32)
#define g_WorldFogBase   RE_GLOBAL(0x00703F44, f32)
#define g_WorldFogDist2  RE_GLOBAL(0x006528E4, f32)

u32 __cdecl World_GetTexAnim(s32 i, u16** frames);     // world_water.c

// 0x004d8aaf: picks the view distance from the camera height (view matrix t.y) and sets the
// view's far plane (+0x28) from it. Above g_WorldLodHighY, or when HighY > LowY: the near
// setting; below LowY: the far one; otherwise interpolated (as written this only happens when
// HighY == LowY == height). Level 10 always uses 22. The fog distance squared is 0 on levels
// 2 and 19.
#if defined(RE_MODERN_RENDERER) && defined(RE_ENHANCEMENTS)
// Far view (the video page, or the level editor's toggle): the longest view distance (in cells) whose pyramid still fits the grid (GRID_PITCH) and whose
// cells the tile cache can hold, as World_Draw builds it (world_draw.c): edges of reach = dist * g_ViewScale /
// cos(fov / 2), the sides widened by the aspect ratio. Never more than the map's diagonal.
static f32 FarDist(const void* view)
{
    const double fov = (*(const f32*)((const u8*)view + 0x20) + 4.0) * 3.14159265 / 180.0;
    const double wide = RE_GLOBAL(0x007907e8, f32) * 0.75 > 1.0 ? RE_GLOBAL(0x007907e8, f32) * 0.75 : 1.0;   // g_halAspect
    const double side = 4.0 * g_ViewScale * wide * tan(fov / 2) / 3.0;   // tan of the half width
    double reach = (GRID_PITCH - 8) / (2.0 * wide);          // the corners lie within reach * wide of the eye
    const double byTiles = sqrt(0.5 * g_WorldMaxTiles / (side > 0.1 ? side : 0.1));
    if (byTiles < reach)
        reach = byTiles;
    const double diag = sqrt((double)g_WorldMap.width * g_WorldMap.width + (double)g_WorldMap.height * g_WorldMap.height);
    if (diag > 0 && diag < reach)
        reach = diag;
    const f32 dist = (f32)(reach * cos(fov / 2) / (g_ViewScale > 0 ? g_ViewScale : 1.0f));
    return dist > g_WorldViewDist ? dist : g_WorldViewDist;
}
#endif

void __cdecl World_UpdateLod(void* view)
{
    f32 y = *(f32*)(wpc_Viewport0Cam + 0x50);
    if (y > g_WorldLodHighY || g_WorldLodHighY > g_WorldLodLowY) {
        g_WorldViewDist = g_WorldDistNear;
    } else if (!(y >= g_WorldLodLowY)) {
        g_WorldViewDist = g_WorldDistFar;
    } else {
        g_WorldViewDist = (f32)(((long double)g_WorldDistFar - g_WorldDistNear)
                                * ((long double)y - g_WorldLodHighY)
                                / ((long double)g_WorldLodLowY - g_WorldLodHighY)
                                + g_WorldDistNear);
    }
    if (wpc_CurrentLevel == 10)
        g_WorldViewDist = 22.0f;
#if defined(RE_MODERN_RENDERER) && defined(RE_ENHANCEMENTS)
    if (modern_FarView() && wpc_CurrentLevel != 10)
        g_WorldViewDist = FarDist(view);
#endif
    if (wpc_CurrentLevel == 2 || wpc_CurrentLevel == 0x13) {
        g_WorldFogDist2 = 0.0f;
    } else {
        long double f = (long double)g_WorldFogBase * 0.7f;
        g_WorldFogDist2 = (f32)f;
        g_WorldFogDist2 = (f32)(f * g_WorldFogDist2 * g_WorldViewDist * g_WorldViewDist);
    }
    *(f32*)((u8*)view + 0x28) =
        (f32)((((long double)g_WorldViewDist - (long double)g_WorldViewDist / 4.0f) + 1.0f) * 2.0f);
}
RE_HOOK(0x004D8AAF, World_UpdateLod);

// Texture description and material template, laid out as on the original's stack: the material's
// name field is the "pcworld%d" buffer that the texture's name points to.
typedef struct WorldPcMatLocals {
    HalTexInfo  tex;        // ebp-0x58
    HalMaterial tmpl;       // ebp-0x24; tmpl.name = ebp-0x10
} WorldPcMatLocals;
_Static_assert(sizeof(HalTexInfo) == 0x34, "HalTexInfo");
_Static_assert(sizeof(WorldPcMatLocals) == 0x58, "WorldPcMatLocals");

// 0x004d8bc0: creates material ids[i] from texture i of the pcworld_d resource (0x830-byte
// blocks: 64x64 4-bit pixels, then the 16-colour palette) unless it exists. Returns ids[i].
// The original leaves the unused texture fields (mip[1..7], alphaPlaneShift, colourKey) and the
// template uninitialised; hal_MaterialCreate's reset sets every template field it reads.
u16 __cdecl WorldPc_CreateMaterial(u8* textures, u16* ids, s32 i)
{
    if (ids[i] == 0xffff) {
        u8* blk = textures + i * 0x830;
        WorldPcMatLocals l = {0};
        wpc_sprintf(l.tmpl.name, "pcworld%d", i);
        l.tex.mipCount = 1;
        l.tex.mip[0] = blk;
        l.tex.palette = blk + 0x800;
        l.tex.height = 0x40;
        l.tex.width = 0x40;
        l.tex.flags = 0;
        l.tex.name = l.tmpl.name;
        ids[i] = (u16)hal_MaterialCreateAuto(&l.tmpl, &l.tex, 1);
        if (ids[i] == 0xffff)
            Assert_Fail("mat_ids[num]!=0xFFFF", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_pc.c", 0x35);
    }
    return ids[i];
}
RE_HOOK(0x004D8BC0, WorldPc_CreateMaterial);

// 0x004d8c87: loads the level's terrain texture resource and creates the materials used by the
// `count` tile codes (map->codes: pairs of texture number & 0x3fff, material id) and by the
// animated textures' frames (same pairs). Ghidra gave it one argument; it takes the map header
// (0x703fa0), the code count and the resource name.
void __cdecl WorldPc_LoadTextures(u8* map, u32 count, const char* name)
{
    u16* ids = gsys_malloc(0x258, 0);
    if (ids == NULL)
        Assert_Fail("mat_ids != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_pc.c", 0x45);
    for (u32 i = 0; i < 0x12c; i++)
        ids[i] = 0xffff;
    u32 len = gsys_GetResourceLength(g_LevelResGroup, name);
    u8* buffer = gsys_malloc(len, 0);
    if (buffer == NULL)
        Assert_Fail("buffer!=NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\world_pc.c", 0x4d);
    int slot = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, name, 0);
    gsys_GetData(g_GameThreadId, NULL, slot, 0, len, buffer);
    gsys_UnloadResource(g_GameThreadId, slot);

    u16* codes = *(u16**)(map + 0xc);
    for (u32 i = 0; i < count; i++)
        codes[i * 2 + 1] = WorldPc_CreateMaterial(buffer, ids, codes[i * 2] & 0x3fff);

    u16* frames;
    u32 n;
    for (s32 a = 0; (n = World_GetTexAnim(a, &frames)) != 0; a++) {
        for (u32 j = 0; j < n; j++)
            frames[j * 2 + 1] = WorldPc_CreateMaterial(buffer, ids, frames[j * 2] & 0x3fff);
    }
    gsys_free(buffer);
    gsys_free(ids);
}
RE_HOOK(0x004D8C87, WorldPc_LoadTextures);
