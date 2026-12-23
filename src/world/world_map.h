// The level map (World_Load): everything that is known of the ground outside the cached tiles.
#pragma once
#include "re/hook.h"
#include "hal/hal.h"

// Terrain tile record of the map resource (0x1e bytes).
typedef struct TileRec {
    u16 anim;               // +0x00 tile code (index into WorldMap.tcache), 0xffff none
    u8  flags;              // +0x02 TILERECF_*
    s8  minH;               // +0x03
    s8  maxH;               // +0x04
    s8  h[25];              // +0x05 5x5 height samples, row = z
} TileRec;
RE_CHECK_LAYOUT(sizeof(TileRec) == 0x1e, "TileRec");
enum {  // TileRec.flags
    TILERECF_SMOOTH = 0x01,     // hardly any height differences, or in an area of type 5 (L3d_MarkTiles8000)
    TILERECF_AREA4  = 0x02,     // in an area of type 4: more of the heights are interpolated (World_FlattenTiles)
    TILERECF_WATER  = 0x08,     // all water
    TILERECF_SHORE  = 0x10      // partly water
};

enum {  // WorldMap.tiles
    TILECELL_REC   = 0x1fff,    // the tile record
    TILECELL_WATER = 0x2000,    // a copy of the record that the water changes (Water_Init)
    TILECELL_AREA4 = 0x4000,    // in an area of type 4
    TILECELL_AREA8 = 0x8000     // in an area of type 5, or a smooth tile
};
enum {  // WorldMap.cells
    MAPCELL_NODE   = 0x7fff,    // the first map node
    MAPCELL_CACHED = 0x8000     // it is a cached tile
};
enum {  // the first word of a pair in WorldMap.codes
    TILECODE_INDEX    = 0x7fff,
    TILECODE_REDIRECT = 0x8000  // animated: the pair to use instead
};
enum { TILELIGHT_SUN = 0, TILELIGHT_POINT = 1 };    // TileLightRec.type

// Light on the terrain (and the sun): colour, position or direction, radius.
typedef struct TileLightRec {
    f32     color[3];       // +0x00 0..255 scale
    u8      type;           // +0x0c TILELIGHT_*
    u8      negative;       // +0x0d 1: the colour is subtracted (World_Load negates it)
    u8      area;           // +0x0e 1: lights a square of side 2 * radius from above, ignoring height
    u8      unk_0f;
    HalVec3 pos;            // +0x10 (sun: direction)
    f32     radius;         // +0x1c
} TileLightRec;

// Map description at 0x703fa0; Water_Update passes its own 2x2 map (0x652e70).
typedef struct WorldMap {
    u16*          tiles;        // +0x00 per cell: TILECELL_*
    TileRec*      recs;         // +0x04
    u16*          omap;         // +0x08 per cell: first map node, MAPCELL_*
    u16*          tcache;       // +0x0c pairs {TILECODE_*, material}
    f32           heightScale;  // +0x10 world height of 256 sample steps
    HalVec3       origin;       // +0x14 world position of cell (0, 0), y = height 0
    f32           boxMinX, boxMaxX, boxSizeX;   // +0x20
    f32           boxMinZ, boxMaxZ, boxSizeZ;   // +0x2c
    u16           width, height;        // +0x38 in cells
    f32           ambient[3];   // +0x3c
    TileLightRec* sun[4];       // +0x48 NULL-terminated; World_Load keeps only the first
} WorldMap;
RE_LAYOUT32(WorldMap, 0x58);

RE_VAR(0x00703FA0, WorldMap, world_hmap);
