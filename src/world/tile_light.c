// tile_light.c (funcmap 0x004d0920..0x004d4fc5): terrain tile lighting and the tile area flags.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
// Not decompiled yet: TileLight_* (point, spot, directional and shadow lighting, precalc, fade).
#include "re/hook.h"
#include "platform/base.h"

// ---------------------------------------------------------------------------------------------
// Tile area flags set by L3d_Load from level records (0x004d4c90, 0x004d4e2b; were
// L3d_ReadRecordA/B). The world rectangle x0..x1, z0..z1 is converted to map cells (2 units
// each, clamped to the map) and every cell gets a map bit and a bit in its tile record's flag
// byte (+2). Note the record flag is shared by every cell using that tile.

#define l3d_TileMap      RE_GLOBAL(0x00703FA0, u16*)
#define l3d_TileRecords  RE_GLOBAL(0x00703FA4, u8*)
#define l3d_BoxMinX      RE_GLOBAL(0x00703FC0, f32)
#define l3d_BoxMinZ      RE_GLOBAL(0x00703FCC, f32)
#define l3d_MapWidth     RE_GLOBAL(0x00703FD8, u16)
#define l3d_MapHeight    RE_GLOBAL(0x00703FDA, u16)

static void L3d_MarkTiles(f32 x0, f32 x1, f32 z0, f32 z1, u16 mapBit, u8 recBit)
{
    s32 cx0 = (s32)((x0 - l3d_BoxMinX) / 2.0f);
    if (cx0 < 0)
        cx0 = 0;
    s32 cx1 = (s32)((x1 - l3d_BoxMinX) / 2.0f);
    if (cx1 >= (s32)l3d_MapWidth)
        cx1 = l3d_MapWidth - 1;
    s32 cz0 = (s32)((z0 - l3d_BoxMinZ) / 2.0f);
    if (cz0 < 0)
        cz0 = 0;
    s32 cz1 = (s32)((z1 - l3d_BoxMinZ) / 2.0f);
    if (cz1 >= (s32)l3d_MapHeight)
        cz1 = l3d_MapHeight - 1;
    for (s32 z = cz0; z <= cz1; z++) {
        for (s32 x = cx0; x <= cx1; x++) {
            u16* cell = &l3d_TileMap[x + z * l3d_MapWidth];
            *cell |= mapBit;
            l3d_TileRecords[(*cell & 0x1fff) * 0x1e + 2] |= recBit;
        }
    }
}

// 0x004d4c90: map bit 0x8000, record flag 1.
void __cdecl L3d_MarkTiles8000(f32 x0, f32 x1, f32 z0, f32 z1)
{
    L3d_MarkTiles(x0, x1, z0, z1, 0x8000, 1);
}
RE_HOOK(0x004D4C90, L3d_MarkTiles8000);

// 0x004d4e2b: map bit 0x4000, record flag 2.
void __cdecl L3d_MarkTiles4000(f32 x0, f32 x1, f32 z0, f32 z1)
{
    L3d_MarkTiles(x0, x1, z0, z1, 0x4000, 2);
}
RE_HOOK(0x004D4E2B, L3d_MarkTiles4000);
