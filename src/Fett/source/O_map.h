// Fett/source/O_map.h: class data (32-bit layout; saved as text, see FettObject).
#pragma once
#include "Fett/source/fett.h"

#define MAPNODE_MAX_LINKS 8

// MAPNODE: a place on the navigation map.
typedef struct FettMapNode {
    FettObject base;
    LecNode mapLink;                  // +0x1e0 link in g_mapNodeList
    char title[0x32];                 // +0x1e8
    char alias[0x32];                 // +0x21a
    s32 options;                      // +0x24c 1 label on the left, 2 centred; set by the NAVMAP: 0x100 centre node,
                                      // 0x200 inside the shown part, 0x400 linked to the centre node
    s32 labelColor;                   // +0x250
    s32 nodeColor;                    // +0x254
    s32 lineColor;                    // +0x258
    s32 radius;                       // +0x25c
    s32 labelX;                       // +0x260 from the centre of the node
    s32 labelY;                       // +0x264
    s32 unk_268[4];                   // +0x268
    s32 linkCount;                    // +0x278
    char linkNames[MAPNODE_MAX_LINKS][0x32]; // +0x27c
    s32 linkX[MAPNODE_MAX_LINKS];     // +0x40c centre of the linked node, -1 = none
    s32 linkY[MAPNODE_MAX_LINKS];     // +0x42c
    s32 laidOut;                      // +0x44c 0: Layout marks the rectangle dirty
} FettMapNode;
RE_LAYOUT32(FettMapNode, 0x450);

// The node that an entry of g_mapNodeList belongs to
#define MAPNODE_OF(n) ((FettMapNode *)((u8 *)(n) - __builtin_offsetof(FettMapNode, mapLink)))

// NAVMAP: a view of the map nodes around one of them.
typedef struct FettNavMap {
    FettObject base;
    LecNode navLink;                  // +0x1e0 link in g_navmapList
    char dir[0xc8];                   // +0x1e8 view file with the nodes
    char file[0x40];                  // +0x2b0
    char centerName[0x34];            // +0x2f0 title of the node in the centre
    s32 labelColor;                   // +0x324
    s32 centerLabelColor;             // +0x328
    s32 nodeColor;                    // +0x32c
    s32 centerNodeColor;              // +0x330
    s32 lineColor;                    // +0x334
    s32 unk_338;                      // +0x338
    s32 slideX;                       // +0x33c where it slides in from
    s32 slideY;                       // +0x340
    s32 alphaFrom;                    // +0x344 opacity 0..255 at the start of the slide
    s32 alphaTo;                      // +0x348 at the end
    s32 unk_34c;                      // +0x34c only read and written with the script
    s32 centerX;                      // +0x350 of the shown part, in node coordinates
    s32 centerY;                      // +0x354
    s32 unk_358;                      // +0x358 only read and written with the script
    s32 linkActive;                   // +0x35c the cursor is on one of its links
    s32 linkHandle;                   // +0x360 FettLink.handle of its links
    s32 laidOut;                      // +0x364 0: Layout marks the rectangle dirty
    s32 offsetX;                      // +0x368 offset it is drawn at now
    s32 offsetY;                      // +0x36c
    s32 alpha;                        // +0x370 opacity now
    s32 style;                        // +0x374 1 = selected, 2 = pressed
} FettNavMap;
RE_LAYOUT32(FettNavMap, 0x378);
