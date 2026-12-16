// Radar and HUD targeting display (src/main/radar.c in the original, 0x00475037..0x00477a20).
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "re/hook.h"
#include "simulation/object.h"
#include "simulation/extern.h"
#include "renderer/hal.h"
#include "simulation/craft.h"
#include "simulation/craft_fn.h"       // Viewport_Camera, g_PlayerCtrlFlags, Player_Craft
#include "simulation/cockpit_view.h"   // Cockpit_GetMatrix, Cockpit_FindNamed, Cockpit_GetHideTimer
#include "simulation/sim.h"
#include "simulation/craft_anim.h"     // hal_MtxAddTranslation

RE_FUNC(0x004CBA48, LevelActor*, __cdecl, rad_ActorFind, (const char* name));   // Actor_Find

// ---------------------------------------------------------------------------------------------
// Debug keys and detail level (0x00475037..0x00475533)

RE_FUNC(0x00426D20, void, __cdecl, rad_SaveScreenshot, (const char* prefix));   // Debug_SaveScreenshot
RE_FUNC(0x0046CA7A, s16, __cdecl, rad_ScreenWidth, (void));                     // App_GetScreenWidth
RE_FUNC(0x0046CA85, s16, __cdecl, rad_ScreenHeight, (void));                    // App_GetScreenHeight
RE_FUNC(0x0059EC20, char*, __cdecl, rad_strcat, (char* dst, const char* src));
RE_FUNC(0x0058EE59, u32, __fastcall, rad_FXStart, (u16 fxId, u8 vol, u8 pan));  // sndFXStart
RE_FUNC(0x0056F5C0, void, __fastcall, rad_DebugPrint, (const char* s));         // hal_DebugPrint
RE_FUNC(0x00584580, u16, __fastcall, rad_GetCpuInfo, (u32* out));               // gsys_GetCpuInfo
RE_FUNC(0x004D8AA2, void, __cdecl, rad_SetDetailTable, (const void* table));    // World_SetDetailTable
RE_FUNC(0x005698B0, u32, __fastcall, rad_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00569E30, void, __fastcall, rad_TexGetPixelFormat, (u16 mat, HalPixelFormatDesc* out));
RE_FUNC(0x005697E0, u32, __fastcall, rad_MaterialFree, (u16 mat));

// Key state arrays: [0] is 1 while valid, then one byte per key.
#define g_ScreenshotKeys   RE_GLOBAL(0x005F9930, u8*)
#define g_DebugKeys        RE_GLOBAL(0x005F9934, u8*)
#define g_ScreenSizeDirty  RE_GLOBAL(0x005F9938, u8)
#define g_ScreenshotLatch  RE_GLOBAL(0x0064B9B8, u8)
#define g_DebugKeyLatch    RE_GLOBAL(0x0064B9BC, u8)
#define g_DebugText        RE_ARRAY(0x0064B7A0, char)      // [0x100]
#define g_ScreenW          RE_GLOBAL(0x0064B8A0, s32)
#define g_ScreenAspect     RE_GLOBAL(0x0064B8A4, f32)
#define g_ScreenH          RE_GLOBAL(0x0064B8B0, s32)
#define g_CtrlJoystickEnabled RE_GLOBAL(0x005F7FC8, u8)
#define g_CtrlMouseEnabled RE_GLOBAL(0x005F7FCC, u8)
#define g_SfxVolume        RE_GLOBAL(0x00704251, u8)       // GameInfo byte [I]
#define g_OptCrapLow       RE_GLOBAL(0x005F887C, u8)       // low byte of g_OptCrap (-c)
#define g_OptAllFx         RE_GLOBAL(0x00704CD4, u8)
#define g_OptOpkgGiven     RE_GLOBAL(0x00704CD5, u8)
#define g_OptOpkgType      RE_GLOBAL(0x005F8880, s32)
#define g_OptLodLevel      RE_GLOBAL(0x005F8870, s32)
#define g_ReducedFx        RE_GLOBAL(0x0064AF0C, u8)       // sfx_local.h g_sfxReduced
#define g_DetailLevel      RE_GLOBAL(0x005F99D0, s32)
#define g_DetailTables     ((u8*)0x005F9940)               // 6 x 0x18 bytes

// 0x00475037: screenshot ("snap_NNN.bmp") on the rising edge of key 0x59.
void __cdecl Debug_ScreenshotKey(void)
{
    if (g_ScreenshotKeys[0] == 1 && g_ScreenshotKeys[0x59] && !g_ScreenshotLatch) {
        rad_SaveScreenshot("snap_");
        g_ScreenshotLatch = 1;
    } else {
        g_ScreenshotLatch = 0;
    }
}
RE_HOOK(0x00475037, Debug_ScreenshotKey);

// Toggles an input device: message, confirm or cancel sound.
static inline void Debug_Toggle(u8* enabled, const char* on, const char* off)
{
    g_DebugKeys[0x9e] = 0;
    g_DebugKeys[0x1e] = 0;
    *enabled = *enabled == 0;
    g_DebugKeyLatch = 1;
    if (*enabled) {
        rad_strcat(g_DebugText, on);
        rad_FXStart(0x42, g_SfxVolume, 0x40);
    } else {
        rad_strcat(g_DebugText, off);
        rad_FXStart(0x7c, g_SfxVolume, 0x40);
    }
}

// 0x00475082: refreshes the cached screen size when flagged; screenshot key; key 0x1e or 0x9e
// held with 0x25 toggles the joystick, with 0x33 the mouse. The message is printed unless -c.
void __cdecl Debug_HandleKeys(void)
{
    if (g_ScreenSizeDirty) {
        g_ScreenW = (u16)rad_ScreenWidth();
        g_ScreenH = (u16)rad_ScreenHeight();
        g_ScreenAspect = (f32)((double)g_ScreenW / g_ScreenH);
        g_ScreenSizeDirty = 0;
    }
    u8* keys = g_DebugKeys;
    if (keys[0] == 1) {
        if (keys[0x59])
            Debug_ScreenshotKey();
        if (g_DebugKeys[0x1e] || g_DebugKeys[0x9e]) {
            if (g_DebugKeys[0x25]) {
                if (!g_DebugKeyLatch) {
                    g_DebugKeys[0x25] = 0;
                    Debug_Toggle((u8*)&g_CtrlJoystickEnabled, "Joystick ENABLED\n", "Joystick DISABLED\n");
                }
                goto print;
            }
            if (g_DebugKeys[0x33]) {
                if (!g_DebugKeyLatch) {
                    g_DebugKeys[0x33] = 0;
                    Debug_Toggle((u8*)&g_CtrlMouseEnabled, "Mouse ENABLED\n", "Mouse DISABLED\n");
                }
                goto print;
            }
        }
    }
    g_DebugKeyLatch = 0;
print:
    if (g_DebugKeyLatch && g_OptCrapLow) {
        rad_DebugPrint(g_DebugText);
        g_DebugText[0] = 0;
    }
}
RE_HOOK(0x00475082, Debug_HandleKeys);

// 0x004752ad: detail level 0..5 (-2 one up, -3 one down, other negatives keep it; 6 and more
// are refused with 0). Passes the level's 0x18-byte table to the terrain code. Returns 1.
u8 __cdecl Debug_SetDetail(s32 level)
{
    char unused[0x100];
    (void)unused;
    if (level >= 6)
        return 0;
    if (level > -1)
        g_DetailLevel = level;
    else if (level == -2)
        g_DetailLevel = g_DetailLevel + 1;
    else if (level == -3)
        g_DetailLevel = g_DetailLevel - 1;
    g_DetailLevel = g_DetailLevel < 0 ? 0 : (g_DetailLevel > 5 ? 5 : g_DetailLevel);
    rad_SetDetailTable(g_DetailTables + g_DetailLevel * 0x18);
    return 1;
}
RE_HOOK(0x004752AD, Debug_SetDetail);

// 0x0047542f (was Hud_CreateTempMaterial): 1 when a 32x32 RGBA32 texture gets a pixel format of
// 24 bits or more. Quirk: the 0xc00-byte pixel buffer is never freed.
u8 __cdecl Debug_HasTrueColor(void)
{
    HalMaterial mat;
    HalTexInfo tex;
    HalPixelFormatDesc fmt;
    mat.name[0] = 0;
    void* pixels = gsys_malloc(0xc00, 0);
    tex.mip[0] = pixels;
    if (pixels == NULL)
        return 0;
    tex.name = "tempmat";
    tex.height = 0x20;
    tex.width = tex.height;
    tex.mipCount = 1;
    tex.flags = HALTEX_RGBA32;
    u16 m = (u16)rad_MaterialCreateAuto(&mat, &tex, 1);
    if (m == 0xffff)
        return 0;
    rad_TexGetPixelFormat(m, &fmt);
    u8 ok = fmt.bpp >= 0x18;
    rad_MaterialFree(m);
    return ok;
}
RE_HOOK(0x0047542F, Debug_HasTrueColor);

// 0x00475368: reduced effects below 211 MHz (unless -a), true-colour package when the display
// can (unless -o), and a detail level from the CPU speed unless -l: < 190 MHz 0, < 210 1,
// < 290 5, else 3.
void __cdecl Debug_InitDetail(void)
{
    u32 cpu[2];
    rad_GetCpuInfo(cpu);
    u16 mhz = (u16)cpu[1];
    if (!g_OptAllFx)
        g_ReducedFx = mhz <= 0xd2;
    else
        g_ReducedFx = 0;
    if (!g_OptOpkgGiven)
        g_OptOpkgType = Debug_HasTrueColor() == 0;
    if (g_OptLodLevel < 0) {
        if (mhz < 0xbe)
            Debug_SetDetail(0);
        else if (mhz < 0xd2)
            Debug_SetDetail(1);
        else if (mhz < 0x122)
            Debug_SetDetail(5);
        else
            Debug_SetDetail(3);
    }
}
RE_HOOK(0x00475368, Debug_InitDetail);


// ---------------------------------------------------------------------------------------------
// Level actors shown as radar markers (Radar_CollectBlips and Radar_PlaceBlip read them).
#define g_RadarMarkerCount RE_GLOBAL(0x0064B9C0, s16)
#define g_RadarMarkers     RE_ARRAY(0x0064B9E0, LevelActor*)   // [32]
#define RADAR_MAX_MARKERS  0x20

// Marker actor field this file resolves: +0x2c is first the offset (from the record) of the name
// of a linked actor, and becomes that actor's record, or 0 when the name is "-" or unknown.
#define MarkerLink(a) (*(intptr_t*)((u8*)(a) + 0x2c))

// 0x00477981
void __cdecl Radar_ClearMarkers(void)
{
    g_RadarMarkerCount = 0;
}
RE_HOOK(0x00477981, Radar_ClearMarkers);

// 0x0047798f: adds a level actor to the marker list (at most 32) and resolves its link.
void __cdecl Radar_AddMarker(LevelActor* actor)
{
    if (g_RadarMarkerCount >= RADAR_MAX_MARKERS)
        return;
    g_RadarMarkers[g_RadarMarkerCount] = actor;
    g_RadarMarkerCount++;
    if (MarkerLink(actor) == 0)
        return;
    const char* name = (const char*)actor + MarkerLink(actor);
    if (*name != '-') {
        LevelActor* linked = rad_ActorFind(name);
        if (linked != NULL) {
            MarkerLink(actor) = (intptr_t)linked;
            return;
        }
    }
    MarkerLink(actor) = 0;
}
RE_HOOK(0x0047798F, Radar_AddMarker);

// ---------------------------------------------------------------------------------------------
// Radar display (0x00475533..0x00477981)
//
// The radar is a 64x64 4-bit texture of the terrain around the player (32x32 map cells, two
// texels per cell, scrolled cell by cell), drawn by a HAL object of 16 triangles: 8 for the
// direction pointer (texture ov/ov_rdir) and a fan of 8 that maps the terrain texture. In the
// cockpit view the object takes the cockpit's "ckp_ra" screen vertices.

// Triangle record of the radar object (N64-style packed polygon, 0x24 bytes).
typedef struct RadarTri {
    u32 flags;              // +0x00 4 | 0x82
    u32 offsets;            // +0x04 0x090c8005
    u16 pad08;
    u16 material;           // +0x0a
    u16 vtx[3];             // +0x0c centre (10), ring i, ring i + 1
    u16 pad12;
    s16 uv[3][2];           // +0x14 0x1000 = 1.0
    u8 rgba[4];             // +0x20
} RadarTri;

typedef struct RadarVtx {
    s16 x, y, z;
    s16 pad;
} RadarVtx;

// Texels saved under a blip (restored by Radar_ClearBlips).
typedef struct RadarBlip {
    u16 ofs;                // +0 byte offset in the image
    u8 saved[4];            // +2 bytes at ofs, ofs + 1, ofs + 0x20, ofs + 0x21 (wrapped to 0x800)
} RadarBlip;

typedef struct Radar {
    u8 image[0x800];        // +0x000 64x64 4-bit: byte (x, z) at z * 64 + x and z * 64 + 0x20 + x
    HalMaterial matTmpl;    // +0x800 "radar_disp", scale 0.2 x 1.0
    HalTexInfo tex;         // +0x824 CI4 64x64, clamped, palette 0x5f9a50 (0x5f9a80 with loop flag 0x200)
    u16 material;           // +0x858
    u16 dirMaterial;        // +0x85a "ov/ov_rdir"
    s16 cellX;              // +0x85c map cell at the image centre
    s16 cellZ;              // +0x85e
    HalMatrix screenMtx;    // +0x860 HUD placement (scale 0.2, at 0, -0.25, 1)
    HalNode node;           // +0x890 node.local = screenMtx or the cockpit matrix
    HalObject obj;          // +0x8dc
    HalMesh mesh;           // +0x920
    RadarVtx verts[11];     // +0x930 ring of 8 (radius 0x1000) and the centre (10)
    RadarVtx ckpVerts[11];  // +0x988 the cockpit "ckp_ra" rim sorted by angle (8), centre at [10]
    RadarTri tris[16];      // +0x9e0 [0..7] direction pointer, [8..15] terrain fan
    RadarBlip blips[64];    // +0xc20
    u16 numBlips;           // +0xda0
    u16 pad_da2;
    f32 markerAngle;        // +0xda4 degrees to the nearest marker
    f32 markerSpread;       // +0xda8 pointer half width: 15..160 degrees, wider when nearer
    f32 markerAlpha;        // +0xdac 0 within 8 units
    s16 marker;             // +0xdb0 index in g_RadarMarkers, -1 none
    u16 pad_db2;
    f32 markerFade;         // +0xdb4 0..1 after the marker changes (Radar_FadeIn)
    u8 hasCockpitRim;       // +0xdb8 the cockpit has "ckp_ra"
    u8 pad_db9[3];
} Radar;
_Static_assert(sizeof(Radar) == 0xdbc, "Radar size");

RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, rad_PlayerFrame, (s32 player));    // Player_GetFrame
RE_FUNC(0x004D9D43, ObjFrame*, __cdecl, rad_PlayerFrame2, (s32 player));   // Player_GetFrame2
RE_FUNC(0x00569A20, u32, __fastcall, rad_MaterialReload, (u32 idx, HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x0046C343, u16, __cdecl, rad_LoadTexture, (const char* res, const char* tex, u16 flags));   // Texture_LoadResource
RE_FUNC(0x0056E960, void, __fastcall, rad_ClearObjectViewFlags, (HalObject* obj));
RE_FUNC(0x0059EC10, char*, __cdecl, rad_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));
u8 __cdecl Secondary_GetAmmo(void);         // xwing.c
u8 __cdecl Secondary_IsType4Active(void);   // xwing.c
f32 __stdcall Math_Atan2(f32 y, f32 x);

#define g_Radar            RE_GLOBAL(0x0064B9D8, Radar*)
#define g_RadarLists       RE_ARRAY(0x005F9A38, u8)        // pairs {object list, colour}, 0xff-terminated
#define g_RadarNearCounts  RE_ARRAY(0x0064B9C8, u16)       // per pair: objects within g_RadarNearDist
#define g_RadarNearDist    RE_GLOBAL(0x005F9A30, f32)      // 0.25
#define g_RadarAlpha       RE_GLOBAL(0x00704CC0, f32)      // HUD alpha outside the cockpit
#define g_ObjListIds       RE_ARRAY(0x007071A0, u16)
#define g_GameFlags        RE_ARRAY(0x0070547F, u8)        // indexed 1..0x80
#define g_GameCounters     RE_ARRAY(0x0070525C, s32)       // indexed 1..0x80
#define g_TileMap          RE_GLOBAL(0x00703FA0, u16*)
#define g_TileRecords      RE_GLOBAL(0x00703FA4, u8*)
#define g_MapWidth         RE_GLOBAL(0x00703FD8, u16)
#define g_MapHeight        RE_GLOBAL(0x00703FDA, u16)

void __cdecl Radar_FillColumn(Radar* r, s32 col);
void __cdecl Radar_FillRow(Radar* r, s32 row);

// Two texels of a tile: heights (x 0, 2 of the sample row) as 4-bit palette indices.
static inline u8 Radar_Texels(const u8* rec, s32 i)
{
    return (u8)(((((s8)rec[i] + 0x80) << 4) / 0x16 & 0xf0) | (((s8)rec[i + 2] + 0x80) & 0xff) / 0x16);
}

// 0x00475fb3 (was Radar_ResetBlips): redraws image column col & 31 from map column col (clamped)
// for the 32 rows around cellZ.
void __cdecl Radar_FillColumn(Radar* r, s32 col)
{
    s32 z = r->cellZ - 0x10;
    s32 end = z + 0x20;
    s32 maxZ = g_MapHeight - 1;
    u8* dst = r->image + (col & 0x1f);
    u16* cell;
    if (col < 0)
        cell = g_TileMap;
    else
        cell = col >= g_MapWidth ? g_TileMap + g_MapWidth - 1 : g_TileMap + col;
    if (z > 0) {
        if (z <= maxZ)
            cell += z * g_MapWidth;
        else
            cell += maxZ * g_MapWidth;
    }
    u8* tiles = g_TileRecords;
    while (z < end) {
        u8* rec = tiles + (*cell & 0x1fff) * 0x1e;
        u8* p = dst + ((z & 0x1f) << 6);
        p[0] = Radar_Texels(rec, 5);
        p[0x20] = Radar_Texels(rec, 0xf);
        z++;
        if (z > 0 && z < maxZ)
            cell += g_MapWidth;
    }
}
RE_HOOK(0x00475FB3, Radar_FillColumn);

// 0x0047616d
u8 __cdecl Radar_IsEnabled(Radar* r)
{
    return r->hasCockpitRim;
}
RE_HOOK(0x0047616D, Radar_IsEnabled);

// 0x004764b1 (was Radar_UpdateSweep): redraws image row row & 31 from map row row (clamped)
// for the 32 columns around cellX.
void __cdecl Radar_FillRow(Radar* r, s32 row)
{
    s32 x = r->cellX - 0x10;
    s32 end = x + 0x20;
    s32 maxX = g_MapWidth - 1;
    u8* dst = r->image + (((row & 0x1f) * 2) << 6) / 2;
    u16* cell;
    if (row < 0)
        cell = g_TileMap;
    else
        cell = row >= g_MapHeight ? g_TileMap + (g_MapHeight - 1) * g_MapWidth : g_TileMap + row * g_MapWidth;
    if (x > 0) {
        if (x <= maxX)
            cell += x;
        else
            cell += maxX;
    }
    u8* tiles = g_TileRecords;
    while (x < end) {
        u8* rec = tiles + (*cell & 0x1fff) * 0x1e;
        u8* p = dst + (x & 0x1f);
        p[0] = Radar_Texels(rec, 5);
        p[0x20] = Radar_Texels(rec, 0xf);
        x++;
        if (x > 0 && x < maxX)
            cell++;
    }
}
RE_HOOK(0x004764B1, Radar_FillRow);

// 0x0047696a: puts back the texels under the blips, last first.
void __cdecl Radar_ClearBlips(Radar* r)
{
    for (s32 i = r->numBlips - 1; i >= 0; i--) {
        u16 ofs = r->blips[i].ofs;
        r->image[ofs] = r->blips[i].saved[0];
        r->image[(ofs + 1) & 0x7ff] = r->blips[i].saved[1];
        r->image[(ofs + 0x20) & 0x7ff] = r->blips[i].saved[2];
        r->image[(ofs + 0x21) & 0x7ff] = r->blips[i].saved[3];
    }
    r->numBlips = 0;
}
RE_HOOK(0x0047696A, Radar_ClearBlips);

// 0x00476a58: draws the objects of the radar lists (at most 64) as blips within 28.8 units
// (x and z) of the player: colour 14 as one texel, the others as 2x2. Also counts per list the
// objects within g_RadarNearDist (Radar_CountNear).
void __cdecl Radar_CollectBlips(Radar* r, ObjFrame* player)
{
    s32 minX = (s32)(player->pos.x / 2.0f * 2.0f - 28.8f);
    s32 maxX = (s32)(player->pos.x / 2.0f * 2.0f + 28.8f);
    s32 minZ = (s32)(player->pos.z / 2.0f * 2.0f - 28.8f);
    s32 maxZ = (s32)(player->pos.z / 2.0f * 2.0f + 28.8f);
    s32 i = 0;
    s32 n = 0;
    for (; g_RadarLists[i] != 0xff && n < 0x40; i += 2) {
        u8 colour = g_RadarLists[i + 1];
        ObjListIter it;
        s16 near = 0;
        for (u16 id = List_First(g_ObjListIds[g_RadarLists[i]], &it); id != 0xffff; id = List_Next(&it)) {
            GameObj* o = Obj_Get(id);
            if (o == NULL)
                continue;
            f32* pos = o->frame;
            if (pos == NULL)
                continue;
            s32 x = (s32)(pos[0] / 2.0f * 2.0f - 1.0f);
            s32 z = (s32)(pos[2] / 2.0f * 2.0f - 1.0f);
            if (x <= minX || x >= maxX || z <= minZ || z >= maxZ)
                continue;
            u16 ofs = (u16)((x & 0x3f) / 2 + ((z & 0x3f) << 6) / 2);
            RadarBlip* b = &r->blips[n];
            b->ofs = ofs;
            b->saved[0] = r->image[ofs];
            b->saved[1] = r->image[(ofs + 1) & 0x7ff];
            b->saved[2] = r->image[(ofs + 0x20) & 0x7ff];
            b->saved[3] = r->image[(ofs + 0x21) & 0x7ff];
            if (colour == 0xe) {
                if (x & 1)
                    r->image[ofs] = (r->image[ofs] & 0xf0) | colour;
                else
                    r->image[ofs] = (r->image[ofs] & 0xf) | (u8)(colour << 4);
            } else if (x & 1) {
                r->image[ofs] = (r->image[ofs] & 0xf0) | colour;
                ofs = (ofs + 1) & 0x7ff;
                r->image[ofs] = (r->image[ofs] & 0xf) | (u8)(colour << 4);
                ofs = (ofs + 0x1f) & 0x7ff;
                r->image[ofs] = (r->image[ofs] & 0xf0) | colour;
                ofs = (ofs + 1) & 0x7ff;
                r->image[ofs] = (r->image[ofs] & 0xf) | (u8)(colour << 4);
            } else {
                r->image[ofs] = colour | (u8)(colour << 4);
                r->image[(ofs + 0x20) & 0x7ff] = colour | (u8)(colour << 4);
            }
            n++;
            if (n >= 0x40)
                break;
            if ((pos[0] - player->pos.x) * (pos[0] - player->pos.x) +
                (pos[2] - player->pos.z) * (pos[2] - player->pos.z) < g_RadarNearDist * g_RadarNearDist)
                near++;
        }
        g_RadarNearCounts[i >> 1] = near;
    }
    r->numBlips = (u16)n;
}
RE_HOOK(0x00476A58, Radar_CollectBlips);

// 0x004754d0 (was Debug_LookupKey): Radar_CollectBlips' count of objects near the player for
// object list `list`, 0 when the radar does not show that list.
u16 __cdecl Radar_CountNear(u32 list)
{
    s32 i = 0;
    while (g_RadarLists[i] != 0xff && g_RadarLists[i] != list)
        i += 2;
    if (g_RadarLists[i] != 0xff)
        return g_RadarNearCounts[i >> 1];
    return 0;
}
RE_HOOK(0x004754D0, Radar_CountNear);

// 0x0047666c (was Radar_DrawRing): texture coordinates of the terrain fan: the centre at the
// player's texel, the rim 0.45 of the texture out along the heading (dirX, dirZ), rotated
// 22.5 degrees per triangle; alpha 210 * alpha.
void __cdecl Radar_MapTerrain(Radar* r, ObjFrame* player, f32 dirX, f32 dirZ, f32 alpha)
{
    RadarTri* t = &r->tris[8];
    f32 f = player->pos.x / 2.0f;
    s32 cell = (s32)f;
    f = (f - (f32)cell) * 2.0f;
    u16 cu = (u16)(s32)(f * 4096.0f / 64.0f);
    cu += (u16)(((r->cellX % 32) << 12) / 32);
    cu &= 0xfff;
    cu += 0x1000;
    f = player->pos.z / 2.0f;
    cell = (s32)f;
    f = (f - (f32)cell) * 2.0f;
    u16 cv = (u16)(s32)(f * 4096.0f / 64.0f);
    cv += (u16)(((r->cellZ % 32) << 12) / 32);
    cv &= 0xfff;
    cv += 0x1000;
    f32 s = (f32)crt_sin(-0.39269909262657166);
    f32 c = (f32)crt_cos(-0.39269909262657166);
    s16 u = (s16)(s32)((f32)cu + (s * dirZ + c * dirX) * 0.45f * 4096.0f);
    s16 v = (s16)(s32)((f32)cv - -(c * dirZ - s * dirX) * 0.45f * 4096.0f);
    for (s32 i = 0; i < 8; i++, t++) {
        t->uv[0][0] = (s16)cu;
        t->uv[0][1] = (s16)cv;
        t->uv[1][0] = u;
        t->uv[1][1] = v;
        s = (f32)crt_sin((f32)(i + 1) * 3.1415927f * 2.0f / 8.0f - 0.3926991f);
        c = (f32)crt_cos((f32)(i + 1) * 3.1415927f * 2.0f / 8.0f - 0.3926991f);
        u = (s16)(s32)((f32)cu + (s * dirZ + c * dirX) * 0.45f * 4096.0f);
        t->uv[2][0] = u;
        v = (s16)(s32)((f32)cv - -(c * dirZ - s * dirX) * 0.45f * 4096.0f);
        t->uv[2][1] = v;
        t->rgba[3] = (u8)(s32)(210.0f * alpha);
    }
}
RE_HOOK(0x0047666C, Radar_MapTerrain);

// Whether a level marker is active: its game flag (+0x30) set, counter +0x34 at least +0x38,
// flag +0x3c clear and counter +0x40 below +0x44 (each test skipped when its index is 0).
static inline u8 Radar_MarkerActive(const u8* a)
{
    u8 on = 1;
    if (*(s32*)(a + 0x30) > 0 && !g_GameFlags[*(s32*)(a + 0x30)])
        on = 0;
    if (*(s32*)(a + 0x34) > 0 && g_GameCounters[*(s32*)(a + 0x34)] < *(s32*)(a + 0x38))
        on = 0;
    if (*(s32*)(a + 0x3c) > 0 && g_GameFlags[*(s32*)(a + 0x3c)])
        on = 0;
    if (*(s32*)(a + 0x40) > 0 && g_GameCounters[*(s32*)(a + 0x40)] >= *(s32*)(a + 0x44))
        on = 0;
    return on;
}

// 0x00476f4a (was Radar_PlaceBlip): picks the nearest active level marker (a linked actor's
// object or record moves it along), switching only when another is 0.8 times as far; then the
// direction pointer: angle, spread (15..160 degrees, wider nearer) and alpha (0 within 8 units,
// full beyond 20). fwd is unused.
void __cdecl Radar_UpdateMarker(Radar* r, HalVec3* pos, HalVec3* fwd, f32 alpha)
{
    (void)fwd;
    s32 best = -1;
    f32 bestD;
    for (s32 i = 0; i < g_RadarMarkerCount; i++) {
        LevelActor* a = g_RadarMarkers[i];
        if (Radar_MarkerActive((const u8*)a)) {
            if (MarkerLink(a) != 0) {
                LevelActor* link = (LevelActor*)MarkerLink(a);
                if (link->objId != 0xffff) {
                    ObjFrame* f = Obj_GetFrame(link->objId);
                    if (f != NULL)
                        a->pos = f->pos;
                    else
                        a->pos = link->pos;
                } else {
                    a->pos = link->pos;
                }
            }
            f32 dx = a->pos.x - pos->x;
            f32 dz = a->pos.z - pos->z;
            f32 d = dx * dx + dz * dz;
            if (best < 0 || d < bestD) {
                best = i;
                bestD = d;
            }
        } else if (i == r->marker) {
            r->marker = -1;
        }
    }
    if (r->marker >= 0 && best != r->marker) {
        f32 dx = g_RadarMarkers[r->marker]->pos.x - pos->x;
        f32 dz = g_RadarMarkers[r->marker]->pos.z - pos->z;
        f32 d = (dx * dx + dz * dz) * 1.5625f;
        if (best >= 0 && bestD < d) {
            r->marker = (s16)best;
            r->markerFade = 0.0f;
        }
    } else if (r->marker < 0) {
        r->marker = (s16)best;
        r->markerFade = 0.0f;
    }
    if (r->marker < 0) {
        r->markerAlpha = 0.0f;
        return;
    }
    f32 dx = g_RadarMarkers[r->marker]->pos.x - pos->x;
    f32 dz = g_RadarMarkers[r->marker]->pos.z - pos->z;
    f32 dist = (f32)crt_sqrt(dx * dx + dz * dz);
    if (dist > 8.0f) {
        if (dist > 20.0f)
            dist = 20.0f;
        f32 near = 1.0f - (dist - 8.0f) / 12.0f;
        r->markerAngle = Math_Atan2(dx, dz) * 57.29578f;
        r->markerSpread = 145.0f * near + 15.0f;
        r->markerAlpha = (1.0f - near) * alpha;
    } else {
        r->markerAlpha = 0.0f;
    }
}
RE_HOOK(0x00476F4A, Radar_UpdateMarker);

// 0x00477871: markerFade += dt up to 1.
void __cdecl Radar_FadeIn(Radar* r, f32 dt)
{
    if (r->markerFade < 1.0f)
        r->markerFade = 1.0f * dt + r->markerFade;
}
RE_HOOK(0x00477871, Radar_FadeIn);

// 0x004778b0: recentres the image on the player and redraws it; no marker.
void __cdecl Radar_Reset(void)
{
    Radar* r = g_Radar;
    ObjFrame* f = rad_PlayerFrame(0);
    r->cellX = (s16)(s32)(f->pos.x / 2.0f);
    r->cellZ = (s16)(s32)(f->pos.z / 2.0f);
    for (s32 i = -0x10; i < 0x10; i++)
        Radar_FillColumn(r, r->cellX + i);
    r->numBlips = 0;
    rad_MaterialReload(r->material, &r->matTmpl, &r->tex, 0);
    r->marker = -1;
    r->markerFade = 0.0f;
}
RE_HOOK(0x004778B0, Radar_Reset);

// Point on the ring edge seg .. seg + 1 at t.
static inline void Radar_RingPoint(RadarVtx* v, RadarVtx* out, s32 seg, f32 t)
{
    out->x = (s16)(s32)((f32)v[seg].x + (f32)(v[(seg + 1) % 8].x - v[seg].x) * t);
    out->y = (s16)(s32)((f32)v[seg].y + (f32)(v[(seg + 1) % 8].y - v[seg].y) * t);
    out->z = (s16)(s32)((f32)v[seg].z + (f32)(v[(seg + 1) % 8].z - v[seg].z) * t);
}

// 0x0047730a (was Radar_DrawCompass): the marker pointer, an arc of the ring markerAngle +-
// markerSpread relative to the heading, built from up to 8 pointer triangles (tris[7] down);
// the ends are cut at ring points 8 and 9. Orange, flashing blue-white three times while
// markerFade rises. Sets the mesh to the pointer triangles plus the terrain fan.
void __cdecl Radar_DrawPointer(Radar* r, ObjFrame* player, f32 dirX, f32 dirZ)
{
    (void)player;
    RadarTri* t = &r->tris[7];
    s32 n = 0;
    RadarVtx* v = r->obj.verts;
    if (r->markerAlpha > 0.0f) {
        u8 rgba[4];
        if (r->markerFade < 1.0f) {
            f32 k = (f32)((crt_sin(r->markerFade * 3.0f * 2.0f * 3.1415927f - 1.5707964f) + 1.0) / 2.0);
            rgba[0] = (u8)(s32)(0.0f * k + 255.0f);
            rgba[1] = (u8)(s32)(77.0f * k + 143.0f);
            rgba[2] = (u8)(s32)(188.0f * k + 32.0f);
            k = r->markerFade / 0.33333334f;
            if (k < 1.0f)
                rgba[3] = (u8)(s32)(255.0f * k);
            else
                rgba[3] = 0xff;
        } else {
            rgba[0] = 0xff;
            rgba[1] = 0x8f;
            rgba[2] = 0x20;
            rgba[3] = 0xff;
        }
        rgba[3] = (u8)(s32)((f32)rgba[3] * r->markerAlpha);
        f32 heading;
        if (dirZ > 0.0f)
            heading = Math_Asin(dirX);
        else
            heading = 3.1415927f - Math_Asin(dirX);
        f32 a0 = (f32)crt_fmod((r->markerAngle - r->markerSpread) * 0.017453292f + 12.566371f - heading,
                               6.2831854820251465);
        f32 a1 = (f32)crt_fmod((r->markerAngle + r->markerSpread) * 0.017453292f + 12.566371f - heading,
                               6.2831854820251465);
        if (a1 < a0)
            a1 = a1 + 6.283185f;
        a0 = a0 / 0.7853982f;
        a1 = a1 / 0.7853982f;
        f32 done = 0.0f;
        f32 span = a1 - a0;
        while (a0 < a1) {
            f32 frac = a0 + 0.5f;
            frac = frac - (f32)(s32)frac;
            s32 seg = (s32)(a0 + 0.5f) % 8;
            t->vtx[1] = (u16)seg;
            t->vtx[2] = (u16)((seg + 1) % 8);
            if (n == 0) {
                Radar_RingPoint(v, &v[8], seg, frac);
                t->vtx[1] = 8;
            }
            t->uv[1][0] = (s16)(s32)(done / span * 4096.0f);
            done = 1.0f - frac + done;
            if (done > span)
                done = span;
            t->uv[2][0] = (s16)(s32)(done / span * 4096.0f);
            a0 = 1.0f - frac + a0;
            if (a0 > a1) {
                frac = a1 + 0.5f;
                frac = frac - (f32)(s32)frac;
                Radar_RingPoint(v, &v[9], seg, frac);
                t->vtx[2] = 9;
                a0 = a1;
            }
            __builtin_memcpy(t->rgba, rgba, 4);
            t--;
            n++;
            if (n >= 8)
                break;
        }
    }
    r->mesh.polys = (u32*)(t + 1);
    r->mesh.numPolys = n + 8;
}
RE_HOOK(0x0047730A, Radar_DrawPointer);

// 0x0047617b: scrolls the image one cell per frame toward the player's cell, then places the
// object: in the cockpit view (camera mode 3, cheat bit 0x20, "ckp_ra" found) on the cockpit
// screen, hidden (alpha 0) while the cockpit is hidden or the type-4 secondary has ammo;
// otherwise on the HUD with g_RadarAlpha. Then the terrain fan, marker, pointer and blips.
void __cdecl Radar_Update(Radar* r, f32 dt)
{
    (void)dt;
    ObjFrame* f = rad_PlayerFrame2(0);
    Radar_ClearBlips(r);
    s32 cx = (s32)(f->pos.x / 2.0f);
    s32 cz = (s32)(f->pos.z / 2.0f);
    if (cx != r->cellX || cz != r->cellZ) {
        if (cz < r->cellZ) {
            Radar_FillRow(r, r->cellZ - 0x10);
            r->cellZ--;
        } else if (cz > r->cellZ) {
            Radar_FillRow(r, r->cellZ + 0x10);
            r->cellZ++;
        }
        if (cx < r->cellX) {
            Radar_FillColumn(r, r->cellX - 0x10);
            r->cellX--;
        } else if (cx > r->cellX) {
            Radar_FillColumn(r, r->cellX + 0x10);
            r->cellX++;
        }
    }
    f32 len = (f32)crt_sqrt(f->fwd.x * f->fwd.x + f->fwd.z * f->fwd.z);
    f32 alpha;
    if (Viewport_Camera(0)[2] == 3 && (g_PlayerCtrlFlags[0] & 0x20) && r->hasCockpitRim) {
        Cockpit_GetMatrix(&r->node.local);
        r->obj.verts = r->ckpVerts;
        if ((g_PlayerCtrlFlags[0] & 0x20) && !(Player_Craft(0)->statusFlags & CRAFTST_HIDDEN) &&
            Cockpit_GetHideTimer() == 0.0f && (!Secondary_IsType4Active() || !Secondary_GetAmmo()))
            alpha = 1.0f;
        else
            alpha = 0.0f;
    } else {
        r->obj.verts = r->verts;
        r->node.local = r->screenMtx;
        alpha = g_RadarAlpha;
    }
    Radar_MapTerrain(r, f, f->fwd.x / len, f->fwd.z / len, alpha);
    Radar_UpdateMarker(r, &f->pos, &f->fwd, alpha);
    Radar_DrawPointer(r, f, f->fwd.x / len, f->fwd.z / len);
    Radar_CollectBlips(r, f);
    rad_MaterialReload(r->material, &r->matTmpl, &r->tex, 0);
}
RE_HOOK(0x0047617B, Radar_Update);

#define g_RadarLoopFlags   RE_GLOBAL(0x00704D24, u32)      // g_LoopFlags
#define g_RadarPalette     ((u8*)0x005F9A50)
#define g_RadarPaletteAlt  ((u8*)0x005F9A80)               // with loop flag 0x200

// 0x00475533: creates the radar (g_Radar): terrain image, material "radar_disp", the HAL object
// (ring of radius 256 and 16 triangles), and, when the cockpit has "ckp_ra" (9 vertices), its
// rim sorted by angle around the centre-most vertex (made translucent). *outNode gets the node,
// *outMtx the HUD matrix. Returns the radar (the HUD keeps it at +0x230).
Radar* __cdecl Radar_Load(HalNode** outNode, HalMatrix** outMtx)
{
    Radar* r = gsys_malloc(sizeof(Radar), 0);
    g_Radar = r;
    r->cellZ = 0;
    r->cellX = 0;
    for (s32 i = 0; i < 0x20; i++)
        Radar_FillColumn(r, i);
    r->matTmpl.flags = 1;
    r->matTmpl.scaleU = 0.2f;
    r->matTmpl.scaleV = 1.0f;
    r->matTmpl.unk_0c = 0;
    r->matTmpl.unk_10 = 1;
    rad_strcpy(r->matTmpl.name, "radar_disp");
    r->tex.mip[0] = r->image;
    r->tex.palette = (g_RadarLoopFlags & 0x200) ? g_RadarPaletteAlt : g_RadarPalette;
    r->tex.mipCount = 1;
    r->tex.height = 0x40;
    r->tex.width = 0x40;
    r->tex.flags = 0x300;
    r->tex.name = r->matTmpl.name;
    r->material = (u16)rad_MaterialCreateAuto(&r->matTmpl, &r->tex, 0);
    r->dirMaterial = rad_LoadTexture("ov/ov_rdir", NULL, 0);

    r->node.children = NULL;
    r->node.unk_08 = 0;
    r->node.prev = NULL;
    r->node.next = NULL;
    r->node.objects = &r->obj;
    r->node.unk_14 = 0;
    r->obj.unk_04 = 0;
    r->obj.next = NULL;
    r->obj.source = NULL;
    r->obj.flags = 0x2770000;
    r->obj.fogDist = 0.0f;
    r->obj.lights = NULL;
    r->obj.numVerts = 0xb;
    r->obj.numNormals = 0;
    r->obj.prims = &r->mesh;
    r->obj.verts = r->verts;
    r->obj.normals = NULL;
    rad_ClearObjectViewFlags(&r->obj);
    r->mesh.unk_04 = 0;
    r->mesh.next = NULL;
    r->mesh.polys = (u32*)r->tris;
    r->mesh.numPolys = 8;

    RadarTri* t = r->tris;
    for (s32 i = 0; i < 0x10; i++, t++) {
        t->flags = 4;
        t->offsets = 0x90c8005;
        *(u32*)&t->pad08 = 0;
        t->flags |= 0x82;
        t->vtx[0] = 10;
        t->vtx[1] = (u16)(i % 8);
        t->vtx[2] = (u16)((i + 1) % 8);
        t->uv[0][0] = 0x800;
        t->uv[0][1] = 0x1000;
        t->uv[1][0] = 0;
        t->uv[1][1] = 0;
        t->uv[2][0] = 0x1000;
        t->uv[2][1] = 0;
        if (i >= 8) {
            *(u32*)&t->pad08 = (u32)r->material << 16;
            t->rgba[0] = 0xff;
            t->rgba[1] = 0xff;
            t->rgba[2] = 0xff;
            t->rgba[3] = 0xd2;
        } else {
            *(u32*)&t->pad08 = (u32)r->dirMaterial << 16;
            t->rgba[0] = 0xff;
            t->rgba[1] = 0x8f;
            t->rgba[2] = 0x20;
            t->rgba[3] = 0xff;
        }
    }
    for (s32 i = 0; i < 8; i++) {
        r->verts[i].x = (s16)(s32)(crt_sin((f32)i * 3.1415927f * 2.0f / 8.0f - 0.3926991f) * 256.0);
        r->verts[i].y = (s16)(s32)(-crt_cos((f32)i * 3.1415927f * 2.0f / 8.0f - 0.3926991f) * 256.0);
        r->verts[i].z = 0;
    }
    r->verts[10].x = 0;
    r->verts[10].y = 0;
    r->verts[10].z = 0;

    HalObject** ckp = Cockpit_FindNamed("ckp_ra");
    if (ckp == NULL) {
        r->hasCockpitRim = 0;
    } else {
        r->hasCockpitRim = 1;
        if ((*ckp)->numVerts != 9)
            Assert_Fail("snode->fn->vertex_num==9", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\radar.c", 0x177);
        f32 cz = 0.0f, cy = cz, cx = cy;
        for (u32 i = 0; i < 9; i++) {
            RadarVtx* v = (RadarVtx*)(*ckp)->verts;
            cx = (f32)v[i].x + cx;
            cy = (f32)v[i].y + cy;
            cz = (f32)v[i].z + cz;
        }
        cx = cx / 9.0f;
        cy = cy / 9.0f;
        cz = cz / 9.0f;
        // The vertex nearest the average is the centre.
        RadarVtx* v = (RadarVtx*)(*ckp)->verts;
        r->ckpVerts[10].x = v[0].x;
        r->ckpVerts[10].y = v[0].y;
        r->ckpVerts[10].z = v[0].z;
        f32 dx = (f32)v[0].x - cx;
        f32 dy = (f32)v[0].y - cy;
        f32 dz = (f32)v[0].z - cz;
        f32 bestD = dx * dx + dy * dy + dz * dz;
        u32 centre = 0;
        for (u32 i = 1; i < 9; i++) {
            dx = (f32)((RadarVtx*)(*ckp)->verts)[i].x - cx;
            dy = (f32)((RadarVtx*)(*ckp)->verts)[i].y - cy;
            dz = (f32)((RadarVtx*)(*ckp)->verts)[i].z - cz;
            f32 d = dx * dx + dy * dy + dz * dz;
            if (d < bestD) {
                bestD = d;
                r->ckpVerts[10].x = ((RadarVtx*)(*ckp)->verts)[i].x;
                r->ckpVerts[10].y = ((RadarVtx*)(*ckp)->verts)[i].y;
                r->ckpVerts[10].z = ((RadarVtx*)(*ckp)->verts)[i].z;
                centre = i;
            }
        }
        // The rim, sorted by the angle around the centre (insertion sort).
        f32 angles[8];
        u32 count = 0;
        for (u32 i = 0; i < 9; i++) {
            if (i == centre)
                continue;
            RadarVtx* vv = (RadarVtx*)(*ckp)->verts;
            HalVec3 d;
            d.x = (f32)(vv[i].x - vv[centre].x);
            d.y = (f32)(vv[i].y - vv[centre].y);
            d.z = 0.0f;
            hal_VecNormalize(&d);
            f32 a = Math_Atan2(d.x, -d.y);
            u32 at;
            for (at = 0; at < count; at++) {
                if (!(angles[at] <= a))
                    break;
            }
            for (u32 k = count; k != at; k--) {
                r->ckpVerts[k] = r->ckpVerts[k - 1];
                angles[k] = angles[k - 1];
            }
            r->ckpVerts[at] = ((RadarVtx*)(*ckp)->verts)[i];
            angles[at] = a;
            count++;
        }
        // Rotated by one, so the rim starts at the ring's first vertex angle.
        RadarVtx last = r->ckpVerts[count - 1];
        for (u32 i = count - 1; i != 0; i--)
            r->ckpVerts[i] = r->ckpVerts[i - 1];
        r->ckpVerts[0] = last;
        HalMesh* mesh = (*ckp)->prims;
        u32* p = mesh->polys;
        for (u32 i = 0; i < mesh->numPolys; i++) {
            *p |= 0x100;
            p = (u32*)((u8*)p + ((p[1] & 0x3f000000) >> 0x16));
        }
    }
    *outNode = &r->node;
    *outMtx = &r->screenMtx;
    hal_MtxSetScale(&r->screenMtx, 0.2f, 0.2f, 0.2f);
    hal_MtxAddTranslation(&r->screenMtx, 0.0f, -0.25f, 1.0f);
    r->numBlips = 0;
    r->marker = -1;
    r->markerFade = 2.0f;
    return r;
}
RE_HOOK(0x00475533, Radar_Load);
