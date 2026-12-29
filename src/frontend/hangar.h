// The structures of the hangar screen (select_craft.c).
#pragma once
#include "main/object.h"
#include "main/renderfx.h"
#include "musyx/types.h"

// A path of the camera ("camroute_N", 00648500)
typedef struct HangarRoute {
    HalSpline spline;       // +0x00
    HalVec3 *origin;        // +0x0c the keys count from here
    HalVec3 start;          // +0x10
    f32     time;           // +0x1c
    f32     lean;           // +0x20
} HangarRoute;
RE_LAYOUT32(HangarRoute, 0x24);

// A round or craft-shaped patch on the floor
typedef struct HangarShadow {
    HalNodeObject  hal;     // +0x00
    ShadowPrimList prims;   // +0x90
    HalVec3        verts[9];    // +0xa0
    ShadowPoly     polys[4];    // +0x10c
} HangarShadow;
RE_LAYOUT32(HangarShadow, 0x1ac);

#ifdef RE_ENHANCEMENTS
#include "craft/mod_ships.h"
#ifdef RE_SLAVE1
enum { HANGAR_OWN_SHIPS = 4 };  // those of craft/tie_variants.h and Slave I; before the planet, the mods' after them
#else
enum { HANGAR_OWN_SHIPS = 3 };
#endif
enum { HANGAR_SHIPS_MAX = HANGAR_OWN_SHIPS + MOD_SHIPS_MAX, HANGAR_ENTRIES = 0x30 + HANGAR_SHIPS_MAX };     // room for
#define HANGAR_SHIPS    (HANGAR_OWN_SHIPS + modship_Count())
#define HANGAR_MAX_OBJ  (0x30 + HANGAR_SHIPS)       // used
#else
enum { HANGAR_SHIPS = 0, HANGAR_ENTRIES = 0x38, HANGAR_MAX_OBJ = 0x30 };
#endif

// A model in the hangar. Flags: 1 craft, 2 stands still, 4 floor or sky (drawn first), 8 always visible, 0x10 visible also in front of
// the near plane, 0xc0 has a shadow (0x80 an oval one), 0x100 shadow 2.5 times the size, 0x200 engine glow, 0x400 wobbles,
// 0x800 never drawn here, 0x1000 shadow 0.35 times the size
typedef struct HangarEntry {
    const char *name;           // +0x000 "+name" or "-name#n" of the actor and the model
    ModelInst *Inst;            // +0x004
    StaticActor *actor;         // +0x008 in the level "frontend/hangar"
    HalVec3   pos;              // +0x00c
    HalVec3   rot;              // +0x018 degrees
    HalVec3   vel;              // +0x024 movement since the last frame, for the sound
    HalVec3   prevPos;          // +0x030
    f32       scale;            // +0x03c
    u16       flags;            // +0x040
    u16       pad_042[3];
    HangarShadow shadow;        // +0x048
    struct CraftGlow *glow;     // +0x1f4
    HalSpline route;            // +0x1f8 path it flies ("<name>_route")
    f32       routePos;         // +0x204 seconds
    f32       routeTime;        // +0x208 seconds for the whole path, 0 = none
    f32       routeLean;        // +0x20c
    SND_EMITTER sound;          // +0x210
    u16       pitch;            // +0x254
    u16       slideBack;        // +0x256 g_HangarSlideA: moves to the left
    u8        isCopy;           // +0x258 its name ends in 2..9
    u8        visible;          // +0x259
    u8        unk_25a;
    u8        volume;           // +0x25b
    u8        firstCopy;        // +0x25c entry whose name ends in 1
    u8        unk_25d[3];
} HangarEntry;
RE_LAYOUT32(HangarEntry, 0x260);
enum {  // HangarEntry.flags; 0x20: ?, set for the crafts, transports, planet and stars, never tested
    HANGARF_CRAFT     = 0x001,
    HANGARF_STATIC    = 0x002,      // stands still
    HANGARF_FIRST     = 0x004,      // floor or sky, drawn first
    HANGARF_ALWAYS    = 0x008,      // always visible
    HANGARF_NO_NEAR   = 0x010,      // visible also in front of the near plane
    HANGARF_SHADOW    = 0x040,
    HANGARF_SHADOW_OVAL = 0x080,
    HANGARF_SHADOW_BIG = 0x100,     // 2.5 times the size
    HANGARF_GLOW      = 0x200,      // engine glow
    HANGARF_WOBBLE    = 0x400,
    HANGARF_NOT_DRAWN = 0x800,      // not drawn with the others
    HANGARF_SHADOW_SMALL = 0x1000   // 0.35 times the size
};
