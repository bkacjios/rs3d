// The level map (World_Load): everything that is known of the ground outside the cached tiles.
#pragma once
#include "re/hook.h"
#include "hal/hal.h"

// Terrain tile record of the map resource (0x1e bytes).
typedef struct TileRec {
    u16 anim;               // +0x00 tile code (index into WorldMap.codes), 0xffff none
    u8  flags;              // +0x02 8 all water, 0x10 partly water; 1 and 2: L3d_MarkTiles*
    s8  minH;               // +0x03
    s8  maxH;               // +0x04
    s8  h[25];              // +0x05 5x5 height samples, row = z
} TileRec;
RE_CHECK_LAYOUT(sizeof(TileRec) == 0x1e, "TileRec");
enum {  // TileRec.flags; 2: ?, more of the tile's heights are interpolated (World_Load)
    TILERECF_SMOOTH = 0x01,     // hardly any height differences
    TILERECF_WATER  = 0x08,     // all water
    TILERECF_SHORE  = 0x10      // partly water
};

// Light on the terrain (and the sun): colour, position or direction, radius.
typedef struct TileLightRec {
    f32     color[3];       // +0x00 0..255 scale
    u8      type;           // +0x0c 0 sun, 1 point light
    u8      negative;       // +0x0d 1: the colour is subtracted (World_Load negates it)
    u8      area;           // +0x0e 1: lights a square of side 2 * radius from above, ignoring height
    u8      unk_0f;
    HalVec3 pos;            // +0x10 (sun: direction)
    f32     radius;         // +0x1c
} TileLightRec;

// Map description at 0x703fa0; Water_Update passes its own 2x2 map (0x652e70).
typedef struct WorldMap {
    u16*          tiles;        // +0x00 per cell: tile record (& 0x1fff), 0x8000/0x4000 area marks
    TileRec*      recs;         // +0x04
    u16*          cells;        // +0x08 per cell: first map node, | 0x8000 = it is a cached tile
    u16*          codes;        // +0x0c pairs {?, material}; 0x8000 in the first redirects
    f32           heightScale;  // +0x10 world height of 256 sample steps
    HalVec3       origin;       // +0x14 world position of cell (0, 0), y = height 0
    f32           boxMinX, boxMaxX, boxSizeX;   // +0x20
    f32           boxMinZ, boxMaxZ, boxSizeZ;   // +0x2c
    u16           width, height;        // +0x38 in cells
    f32           ambient[3];   // +0x3c
    TileLightRec* sun[4];       // +0x48 NULL-terminated; World_Load keeps only the first
} WorldMap;
RE_LAYOUT32(WorldMap, 0x58);

RE_VAR(0x00703FA0, WorldMap, g_WorldMap);
