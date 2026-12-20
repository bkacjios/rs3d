// l3d.c (funcmap 0x004ca9d0..0x004cc990): level actor file, named actor lookup and the spawn
// trigger grid.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly (differential test
// tests/simulation/t_l3d.c).
#include "re/hook.h"
#include "main/object.h"
#include "main/extern.h"
#include "main/sim.h"
#include "main/sfx.h"
#include "main/frame_step.h"
#include "world_local.h"
#include <string.h>

#define g_LevelActorTab   RE_GLOBAL(0x00704040, u8*)     // g_LevelActors (Objects/objects.h)
#define g_TrigGridX       RE_GLOBAL(0x00704044, f32)     // world x of cell column 0
#define g_TrigGridZ       RE_GLOBAL(0x00704048, f32)     // world z of cell row 0
#define g_TrigGridW       RE_GLOBAL(0x00704054, s32)     // cells along x
#define g_TrigGridH       RE_GLOBAL(0x00704058, s32)     // cells along z
#define g_TrigGrid        RE_GLOBAL(0x0070405C, u16*)    // first map node per cell, 0xffff none
#define g_FixedCamPos     RE_GLOBAL(0x00704060, f32)     // viewer position in fixed-camera mode
#define g_PendingActors   RE_GLOBAL(0x0064C72C, void**)  // actors waiting for their spawn condition
#define g_PendingCount    RE_GLOBAL(0x0064C730, s32)
#define l3d_LoopFlags     RE_GLOBAL(0x00704D24, u32)     // g_LoopFlags
#define l3d_FrontendMode  RE_GLOBAL(0x007041CF, u8)      // g_audioDataStatic: set in the frontend

enum { L3D_LOOP_FIXED_CAMERA = 0x008 };   // LOOP_FIXED_CAMERA (main/game.h)
enum { MAPNODE_TRIGGER = 3 };
#define TRIG_CELL   4.0f                  // trigger grid cell size
#define TRIG_REACH  10.0f                 // cells scanned on each side of the viewer

// Bucket entry of an actor name table: the bucket ends at actor == (void*)-1.
typedef struct ActorNameEntry {
    void*       actor;
    const char* name;
} ActorNameEntry;

ObjFrame* __cdecl Player_GetFrame(s32 player);             // world_water.c
u32 __cdecl Cutscene_NoOp(void);                           // frontend/cutscene.c
u16 __cdecl Actor_Spawn(void* actor);                      // Objects/WorldObjects.c
s32 __cdecl Actor_CheckSpawnCondition(void* actor);        // Objects/WorldObjects.c
s32 __cdecl Actor_GetStageCount(void* actor);              // Objects/WorldObjects.c
void __cdecl Actor_ApplyEventResult(void* actor, u8 success); // Objects/WorldObjects.c
void __cdecl Radar_ClearMarkers(void);                     // main/radar.c
void __cdecl Radar_AddMarker(void* actor);                 // main/radar.c
u16* __cdecl Player_GetZoneList(s32 player);               // world_water.c
RE_FUNC(0x0056F5C0, void, __fastcall, l3d_DebugPrint, (const char* text));   // hal_DebugPrint

// 0x004cba60: hash = h * 33 + c over the signed chars (start 0xffff, kept to 16 bits); the low
// byte picks one of 256 buckets at table +0x44. NULL if the bucket is empty or has no match.
void* __cdecl Actor_FindIn(void* table, const char* name)
{
    u16 h = 0xffff;
    for (const char* p = name; *p != 0; p++)
        h = (u16)(h * 0x21 + *p);
    ActorNameEntry* e = (*(ActorNameEntry***)((u8*)table + 0x44))[h & 0xff];
    if (e == NULL)
        return NULL;
    for (; e->actor != (void*)-1; e++) {
        const char* a = name;
        const char* b = e->name;
        while (*a == *b && *a != 0) {
            a++;
            b++;
        }
        if (*a == 0 && *b == 0)
            return e->actor;
    }
    return NULL;
}
RE_HOOK(0x004CBA60, Actor_FindIn);

// 0x004cba48: named actor of the current level.
void* __cdecl Actor_Find(const char* name)
{
    return Actor_FindIn(g_LevelActorTab, name);
}
RE_HOOK(0x004CBA48, Actor_Find);

// 0x004cbb36: finds the actor and copies something into out. The original copies the dwords at
// +0x1c and +0x20 (the euler x and y floats of a LevelActor) as integers and writes
// [0x1c] * 12 + [0x20] (integer arithmetic on the float bits) as the third: not a position.
// Its only users (frontend, 0x441029/0x44226c/0x4426ea) read the returned record, not out.
void* __cdecl Actor_GetPosition(void* table, u32* out, const char* name)
{
    u8* actor = Actor_FindIn(table, name);
    if (actor != NULL && out != NULL) {
        u32 a = *(u32*)(actor + 0x1c);
        u32 b = *(u32*)(actor + 0x20);
        out[0] = a;
        out[1] = b;
        out[2] = a * 0xc + b;
    }
    return actor;
}
RE_HOOK(0x004CBB36, Actor_GetPosition);

// 0x004cc0a3: 1 if b lies within 12 grid cells (48 units) of a in x/z (NaN counts as near).
// Ghidra typed it u8; the original sets all of eax and its callers test eax.
s32 __cdecl L3d_InRange2D(const f32* a, const f32* b)
{
    f32 dx = (a[0] - b[0]) / TRIG_CELL;
    f32 dz = (a[2] - b[2]) / TRIG_CELL;
    long double d2 = (long double)dx * dx + (long double)dz * dz;
    return !(d2 > 144.00002f);  // 0x43100001: not exactly 12 * 12
}
RE_HOOK(0x004CC0A3, L3d_InRange2D);

// The viewer: the fixed camera's position in fixed-camera mode, else player 0's craft.
static const f32* L3d_ViewerPos(void)
{
    if (l3d_LoopFlags & L3D_LOOP_FIXED_CAMERA)
        return &g_FixedCamPos;
    return (const f32*)Player_GetFrame(0);
}

// 0x004cc03b: in the frontend the viewer position comes from the frontend camera
// (Cutscene_NoOp returns its pointer).
s32 __cdecl L3d_IsNearViewer(const f32* pos)
{
    if (l3d_FrontendMode == 0)
        return L3d_InRange2D(L3d_ViewerPos(), pos);
    return L3d_InRange2D((const f32*)Cutscene_NoOp(), pos);
}
RE_HOOK(0x004CC03B, L3d_IsNearViewer);

// Grid cell of a coordinate, clamped to 0..n-1.
static s32 L3d_Cell(long double v, s32 n)
{
    s32 c = (s32)v;
    if (c < 0)
        c = 0;
    else if (c >= n)
        c = n - 1;
    return c;
}

// 0x004cbbcc: spawns the trigger actors (map node kind 3) within 12 cells of pos whose spawn
// condition holds (in the frontend: without the condition). A triggered node leaves its cell
// and goes back to the free list. Then the pending actors whose condition now holds spawn.
// The scanned cells are [pos - 10, pos + 10) with the upper bound clamped to n - 1, so the last
// row and column of the grid are never scanned (as in the original).
void __cdecl L3d_UpdateTriggersAt(const f32* pos)
{
    f32 reach = TRIG_REACH;
    f32 gx = (pos[0] - g_TrigGridX) / TRIG_CELL;
    f32 gz = (pos[2] - g_TrigGridZ) / TRIG_CELL;
    s32 x0 = L3d_Cell((long double)gx - reach, g_TrigGridW);
    s32 z0 = L3d_Cell((long double)gz - reach, g_TrigGridH);
    s32 x1 = L3d_Cell((long double)gx + reach, g_TrigGridW);
    s32 z1 = L3d_Cell((long double)gz + reach, g_TrigGridH);

    for (s32 z = z0; z < z1; z++) {
        u16 cell = (u16)(z * g_TrigGridW + x0);
        for (s32 x = x0; x < x1; x++, cell++) {
            u16 n = g_TrigGrid[cell];
            while (n != 0xffff) {
                MapNode* node = &g_MapNodes[n];
                u32 type = *(u16*)node->data;
                u8 fire;
                if (l3d_FrontendMode == 0)
                    fire = node->kind == MAPNODE_TRIGGER
                        && L3d_InRange2D(pos, (const f32*)((u8*)node->data + 0x10))
                        && Actor_CheckSpawnCondition(node->data);
                else
                    fire = node->kind == MAPNODE_TRIGGER
                        && L3d_InRange2D(pos, (const f32*)((u8*)node->data + 0x10));
                if (!fire) {
                    n = node->next;
                    continue;
                }
                u16 next = node->next;
                u16 prev = node->prev;
                if (next != 0xffff)
                    g_MapNodes[next].prev = prev;
                if (prev != 0xffff)
                    g_MapNodes[prev].next = next;
                else
                    g_TrigGrid[cell] = next;
                if (type != 0xffff)
                    Actor_Spawn(g_MapNodes[n].data);
                g_MapNodes[n].next = g_MapNodeFree;
                if (g_MapNodeFree != 0xffff)
                    g_MapNodes[g_MapNodeFree].prev = n;
                g_MapNodes[n].prev = 0xffff;
                g_MapNodeFree = n;
                n = next;
            }
        }
    }

    for (s32 i = 0; i < g_PendingCount; i++) {
        if (g_PendingActors[i] != NULL && Actor_CheckSpawnCondition(g_PendingActors[i])) {
            Actor_Spawn(g_PendingActors[i]);
            g_PendingActors[i] = NULL;
        }
    }
}
RE_HOOK(0x004CBBCC, L3d_UpdateTriggersAt);

// 0x004cbb8e: per frame, around the viewer.
void __cdecl L3d_UpdateTriggers(void)
{
    L3d_UpdateTriggersAt(L3d_ViewerPos());
}
RE_HOOK(0x004CBB8E, L3d_UpdateTriggers);

// Grid cell index of a world x/z position (clamped to the grid).
static s32 L3d_CellOf(const f32* pos)
{
    s32 x = L3d_Cell((pos[0] - g_TrigGridX) / TRIG_CELL, g_TrigGridW);
    s32 z = L3d_Cell((pos[2] - g_TrigGridZ) / TRIG_CELL, g_TrigGridH);
    return z * g_TrigGridW + x;
}

// 0x004ca9d0: takes a node from the free list and puts it at the head of the grid cell under
// frame->pos as a spawn trigger (kind 3) for the actor. The original returns nothing useful (eax
// holds the node index in its low word); no caller reads it.
void __cdecl Map_AllocNode(void* actor, const ObjFrame* frame)
{
    s32 cell = L3d_CellOf(&frame->pos.x);
    u16 n = g_MapNodeFree;
    if (n == 0xffff) {
        l3d_DebugPrint("PANIC: running out of map nodes");
        return;
    }
    MapNode* node = &g_MapNodes[n];
    g_MapNodeFree = node->next;
    if (g_MapNodeFree != 0xffff)
        g_MapNodes[g_MapNodeFree].prev = 0xffff;
    node->next = g_TrigGrid[cell];
    if (node->next != 0xffff)
        g_MapNodes[node->next].prev = n;
    node->prev = 0xffff;
    node->unk_06 = (u16)cell;
    node->kind = MAPNODE_TRIGGER;
    node->data = actor;
    g_TrigGrid[cell] = n;
}
RE_HOOK(0x004CA9D0, Map_AllocNode);

// 0x004cba16
void __cdecl L3d_Free(void)
{
    gsys_free(g_PendingActors);
    g_PendingActors = NULL;
    gsys_free(g_LevelActorTab);
    gsys_free(g_TrigGrid);
}
RE_HOOK(0x004CBA16, L3d_Free);

// 0x004cc520: enter/leave test of the trigger zones in `zones` (0xffff-terminated) for the body's
// position one step ahead (pos + vel * dt). An entry is the zone actor's index (& 0xfff) into the
// level's zone table (actor table +0x3c), bit 14 = test x/z only, bit 15 = inside. A zone is a
// sphere (cylinder with bit 14) of radius actor +0x1c; leaving needs the distance to exceed the
// radius by a little (r^2 + 0.01). Zone actors of types 0x18/0x19 fire their event on enter (1) and
// leave (0). Always returns 0.
s32 __cdecl L3d_CheckZone(const ObjBody* body, f32 dt, u16* zones)
{
    if (*zones == 0xffff)
        return 0;
    u8** table = *(u8***)(g_LevelActorTab + 0x3c);
    f32 px = body->vel.x * dt + body->frame.pos.x;
    f32 py = body->vel.y * dt + body->frame.pos.y;
    f32 pz = body->vel.z * dt + body->frame.pos.z;
    for (; *zones != 0xffff; zones++) {
        u16 id = *zones;
        u8* zone = table[id & 0xfff];
        const f32* zpos = (const f32*)(zone + 0x10);
        // As in the original: each difference is squared as (exact) * (rounded to f32).
        long double dx = (long double)px - zpos[0];
        long double dz = (long double)pz - zpos[2];
        f32 d2;
        if (id & 0x4000) {
            d2 = (f32)(dx * (f32)dx + dz * (f32)dz);
        } else {
            long double dy = (long double)py - zpos[1];
            d2 = (f32)(dx * (f32)dx + dy * (f32)dy + dz * (f32)dz);
        }
        f32 r = *(f32*)(zone + 0x1c);
        f32 r2 = r * r;
        u16 type = *(u16*)zone;
        if (id & 0x8000) {
            r2 = (f32)((long double)r2 + 0.010000000000000002);
            if (d2 > r2) {
                *zones = id & 0x7fff;
                if (type >= 0x18 && type <= 0x19)
                    Actor_ApplyEventResult(zone, 0);
            }
        } else if (!(d2 >= r2)) {
            *zones = id | 0x8000;
            if (type >= 0x18 && type <= 0x19)
                Actor_ApplyEventResult(zone, 1);
        }
    }
    return 0;
}
RE_HOOK(0x004CC520, L3d_CheckZone);

// Appends id to a 0xffff-terminated list of `max` + 1 entries; does nothing when full.
static void L3d_AddZone(u16* list, s32 max, u16 id)
{
    for (s32 i = 0; i < max; i++) {
        if (list[i] == 0xffff) {
            list[i] = id;
            list[i + 1] = 0xffff;
            return;
        }
    }
}

// 0x004cc6f5: after loading the level (L3d_Load): fills the radar markers (actor type 0x3a) and
// hands each trigger zone (types 0x18 and 0x19 with one outcome block) to the actors it watches.
// The zone's watcher list is a '|'-separated name string after a one-character prefix; "ply" is
// player 0 (its CraftVars.zones), other names get the zone in their actor +0x34 list (11 entries).
// The names are cut in place in the level data. A type 0x19 zone also sets bit 2 of the +0x4c
// flags of the actor named at its +0x80 offset. Ghidra gave it one argument; it takes the actor
// list and its count, and passes g_Difficulty to Actor_GetStageCount, which ignores it.
void __cdecl L3d_LinkZones(u8** actors, s32 count)
{
    Radar_ClearMarkers();
    u16* plyZones = Player_GetZoneList(0);
    plyZones[0] = 0xffff;
    for (; count > 0; actors++, count--) {
        u8* a = *actors;
        u32 flat = 0;
        char* names;
        switch (*(u16*)a) {
        case 0x18:
            names = (char*)a + *(s32*)(a + 0x58);
            flat = *(u32*)(a + 0x34);
            break;
        case 0x19: {
            flat = *(u32*)(a + 0x44);
            names = (char*)a + *(s32*)(a + 0x68);
            u8* t = Actor_Find((char*)a + *(s32*)(a + 0x80));
            if (t != NULL)
                *(u32*)(t + 0x4c) |= 4;
            break;
        }
        case 0x3a:
            Radar_AddMarker(a);
            names = NULL;
            break;
        default:
            names = NULL;
            break;
        }
        if (names == NULL || Actor_GetStageCount(a) != 1)
            continue;
        u16 id = *(u16*)(a + 4);
        if (flat != 0)
            id |= 0x4000;
        if (*names != 0)
            names++;
        while (*names != 0) {
            char* end = names;
            while (*end != 0 && *end != '|')
                end++;
            if (*end == 0)
                end--;
            else
                *end = 0;
            if (names[0] == 'p' && names[1] == 'l' && names[2] == 'y' && names[3] == 0) {
                L3d_AddZone(plyZones, 0x3f, id);
            } else {
                u8* t = Actor_Find(names);
                if (t != NULL)
                    L3d_AddZone((u16*)(t + 0x34), 0xb, id);
            }
            names = end + 1;
        }
    }
}
RE_HOOK(0x004CC6F5, L3d_LinkZones);

// ---- level actor file "<level>/dat" ------------------------------------------------------------

// Offset in the file (from the record or table that holds it) until L3d_Load makes it a pointer.
#define FILE_PTR(T) union { u32 ofs; T* ptr; }

// Header of every record.
typedef struct ActorRec {
    u16     type;               // +0x00 0xffff = disabled
    u8      unk_02[2];
    u16     id;                 // +0x04 index in its table
    u16     objId;              // +0x06 spawned object, 0xffff none
    u32     unk_08;
    FILE_PTR(const char) name;  // +0x0c
    HalVec3 pos;                // +0x10
} ActorRec;
_Static_assert(sizeof(ActorRec) == 0x1c, "ActorRec");

typedef struct ObjectActor {    // table `actors`
    ActorRec rec;
    HalVec3  euler;             // +0x1c degrees
    HalVec3  scale;             // +0x28
    u16      zones[12];         // +0x34 trigger zones watched (L3d_LinkZones), 0xffff-terminated
    u32      flags;             // +0x4c OBJACTOR_*
    u8       unk_50[4];
    u32      stateFlags;        // +0x54 [I]
    u8       unk_58[4];
    FILE_PTR(const char) model; // +0x5c
} ObjectActor;
_Static_assert(offsetof(ObjectActor, model) == 0x5c, "ObjectActor");

enum {  // ObjectActor.flags
    OBJACTOR_NO_MODEL = 2,      // +0x5c is not a name offset
    OBJACTOR_NO_SPAWN = 4       // not put on the map; a type 0x19 zone controls it
};

typedef struct PathActor {      // table `paths` (and splines: positions count for the bounds only)
    ActorRec rec;
    u32      unk_1c;
    FILE_PTR(void) data20;      // +0x20
    u32      unk_24;
    u32      count28;           // +0x28
    FILE_PTR(void) data2c;      // +0x2c, when count28 != 0
} PathActor;

typedef struct AreaActor {      // table `areas`
    ActorRec rec;
    u8       unk_1c[0xc];
    HalVec3  size;              // +0x28
    u32      flags;             // +0x34 0x80 = spawn at once
} AreaActor;

typedef struct ZoneActor {      // table `zones`
    ActorRec rec;
    f32      radius;            // +0x1c
    u32      flags;             // +0x20 4 = not put on the map
} ZoneActor;

// Entry of a name table bucket in the file: kind -1 ends the bucket.
typedef union NameEntry {
    struct { s32 kind; u32 index; } file;
    ActorNameEntry mem;
} NameEntry;

typedef struct LevelFile {
    u32 numActors;                          // +0x00
    FILE_PTR(FILE_PTR(ObjectActor)) actors; // +0x04
    u32 unk_08[2];
    u32 numPoints;                          // +0x10
    FILE_PTR(FILE_PTR(ActorRec)) points;    // +0x14
    u32 numPaths;                           // +0x18
    FILE_PTR(FILE_PTR(PathActor)) paths;    // +0x1c
    u32 unk_20[4];
    u32 numAreas;                           // +0x30
    FILE_PTR(FILE_PTR(AreaActor)) areas;    // +0x34
    u32 numZones;                           // +0x38
    FILE_PTR(FILE_PTR(ZoneActor)) zones;    // +0x3c
    u32 unk_40;
    FILE_PTR(FILE_PTR(NameEntry)) names;    // +0x44 256 buckets by hash (Actor_FindIn)
} LevelFile;
_Static_assert(sizeof(LevelFile) == 0x48, "LevelFile");

#define g_LevelBoxMinX      RE_GLOBAL(0x00703FC0, f32)  // the map's box (WorldMap.boxMinX...)
#define g_LevelBoxMaxX      RE_GLOBAL(0x00703FC4, f32)
#define g_LevelBoxMinZ      RE_GLOBAL(0x00703FCC, f32)
#define g_LevelBoxMaxZ      RE_GLOBAL(0x00703FD0, f32)
#define g_TrigGridMaxX      RE_GLOBAL(0x0070404C, f32)
#define g_TrigGridMaxZ      RE_GLOBAL(0x00704050, f32)
#define l3d_LevelActors     RE_GLOBAL(0x00704040, LevelFile*)
#define l3d_CurrentLevel    RE_GLOBAL(0x00704264, s32)
#define l3d_FrontendActive  RE_GLOBAL(0x007041E0, u8)   // Frontend_Run is running
#define l3d_HideType32      RE_GLOBAL(0x00704200, u8)   // set by the frontend for cutscene kind 1 [I]
#define l3d_ObjectTint      RE_ARRAY(0x00704000, f32)   // rgb 0..1: the map's object light
#define l3d_ObjLists        RE_ARRAY(0x007071A0, u16)   // object list ids

#define L3D_C "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\l3d.c"

RE_FUNC(0x00469116, void*, __cdecl, l3d_DataLoad, (const char* name));
RE_FUNC(0x0059E470, int, __cdecl, l3d_sprintf, (char* out, const char* fmt, ...));
RE_FUNC(0x0059E3D0, double, __cdecl, l3d_fmod, (double x, double y));
RE_FUNC(0x0046FA6C, void, __cdecl, l3d_ModelLoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004706D7, ModelInst*, __cdecl, l3d_ModelCreateInst, (const char* name));
RE_FUNC(0x004710E0, void, __cdecl, l3d_ModelFreeInst, (ModelInst* inst));
RE_FUNC(0x004715B2, s32, __cdecl, l3d_ModelDraw, (void* view, ModelInst* inst, ObjFrame* frame, f32 scale));
RE_FUNC(0x005685F0, void, __thiscall, l3d_MtxPreScale, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00568580, void, __thiscall, l3d_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x004C0100, s32, __cdecl, l3d_ActorLoadModels, (void));     // Actor_LoadModels
const char* __cdecl Frontend_GetTurretModelName(u8 objType);        // frontend/cutscene.c
u8 __cdecl Cutscene_CreateTurret(const char* name, char* dst, void* obj, s32 c);    // frontend/cutscene.c
void __cdecl L3d_MarkTiles4000(f32 x0, f32 x1, f32 z0, f32 z1);     // tile_light.c
void __cdecl L3d_MarkTiles8000(f32 x0, f32 x1, f32 z0, f32 z1);

// Bounds of the level in x and z.
typedef struct LevelBounds {
    f32 minX, maxX, minZ, maxZ;
} LevelBounds;

static void Bounds_Add(LevelBounds* b, const HalVec3* pos)
{
    if (!(pos->x >= b->minX))
        b->minX = pos->x;
    else if (pos->x > b->maxX)
        b->maxX = pos->x;
    if (!(pos->z >= b->minZ))
        b->minZ = pos->z;
    else if (pos->z > b->maxZ)
        b->maxZ = pos->z;
}

// Turns a table's offset and the offsets in it into pointers.
#define FIX_TABLE(file, count, table) \
    ((count) == 0 ? (void)((table).ptr = NULL) : \
     (void)((table).ofs += (u32)(file), L3d_FixOffsets(&(table).ptr->ofs, (count))))

static void L3d_FixOffsets(u32* table, u32 count)
{
    for (u32 i = 0; i < count; i++)
        table[i] += (u32)table;
}

static void L3d_FixName(ActorRec* a)
{
    if (a->name.ofs != 0)
        a->name.ofs += (u32)a;
}

// The actor types that the frontend's scenes keep.
static bool L3d_IsFrontendType(u16 type)
{
    switch (type) {
    case 0x00: case 0x0d: case 0x14: case 0x21: case 0x28: case 0x2a: case 0x2b: case 0x2e:
    case 0x33: case 0x41: case 0x42: case 0x44: case 0x4a: case 0x4b:
        return true;
    case 0x32:
        return l3d_HideType32 == 0;
    default:
        return false;
    }
}

// Replaces kind and index of every name table entry by the record and its name.
static void L3d_FixNames(LevelFile* f)
{
    if (f->names.ofs == 0)
        return;
    f->names.ofs += (u32)f;
    for (s32 i = 0; i < 256; i++) {
        FILE_PTR(NameEntry)* bucket = (void*)&f->names.ptr[i];
        if (bucket->ofs == 0)
            continue;
        bucket->ofs += (u32)f->names.ptr;
        for (NameEntry* e = bucket->ptr; e->file.kind != -1; e++) {
            u32 n = e->file.index;
            ActorRec* a;
            switch (e->file.kind) {
            case 0: a = &f->actors.ptr[n].ptr->rec; break;
            case 2: a = f->points.ptr[n].ptr; break;
            case 3: a = &f->paths.ptr[n].ptr->rec; break;
            case 6: a = &f->areas.ptr[n].ptr->rec; break;
            case 7: a = &f->zones.ptr[n].ptr->rec; break;
            default: a = NULL; break;
            }
            e->mem.actor = a;
            e->mem.name = a != NULL ? a->name.ptr : NULL;
        }
    }
}

// Multiple of the grid cell size outside v (quirk kept: one cell too far when v is a multiple).
static f32 L3d_CellBelow(f32 v)
{
    double rem = l3d_fmod(v, 4.0);
    return (f32)(v >= 0.0f ? v - rem : v - 4.0f - rem);
}

static f32 L3d_CellAbove(f32 v)
{
    double rem = l3d_fmod(v, 4.0);
    return (f32)(v >= 0.0f ? v + 4.0f - rem : v - rem);
}

// How an actor gets into the level: 1 = when the viewer comes near, 2 = on a condition only.
static s32 L3d_SpawnKind(const ObjectActor* a)
{
    return Actor_GetStageCount((void*)a);
}

// 0x004cab56: loads the actor file of a level ("level/lv_0") or frontend scene. Makes its offsets
// pointers, marks the area actors on the map, lays the spawn trigger grid over the level and puts
// the actors in it, then loads the level's model packages. While Frontend_Run is active only the
// first step is done and the file is returned (the result is 0 otherwise).
// Dropped: code for level 3 that would make type 0xc actors type 0x13, behind a constant 0.
void* __cdecl L3d_Load(const char* level)
{
    char path[64];
    l3d_sprintf(path, "%s/dat", level);
    LevelFile* f = l3d_DataLoad(path);
    LevelBounds b = {g_LevelBoxMinX, g_LevelBoxMaxX, g_LevelBoxMinZ, g_LevelBoxMaxZ};

    FIX_TABLE(f, f->numActors, f->actors);
    for (u32 i = 0; i < f->numActors; i++) {
        ObjectActor* a = f->actors.ptr[i].ptr;
        if (a->rec.name.ofs != 0) {
            L3d_FixName(&a->rec);
            a->zones[0] = 0xffff;
            a->rec.objId = 0xffff;
            a->stateFlags = 0x80000000;
        }
        if ((a->flags & OBJACTOR_NO_MODEL) == 0 && a->model.ofs != 0)
            a->model.ofs += (u32)a;
        if (l3d_FrontendMode != 0) {
            if (!L3d_IsFrontendType(a->rec.type))
                a->rec.type = 0xffff;
        } else if (RE_GLOBAL(0x00704264, s32) == 3 && 0 && a->rec.type == 0xc) {
            a->rec.type = 0x13;     // constant false in the original: TIE bombers for the TIE fighters of level 3
        }
        Bounds_Add(&b, &a->rec.pos);
    }

    FIX_TABLE(f, f->numPoints, f->points);
    for (u32 i = 0; i < f->numPoints; i++) {
        ActorRec* a = f->points.ptr[i].ptr;
        L3d_FixName(a);
        Bounds_Add(&b, &a->pos);
    }

    FIX_TABLE(f, f->numPaths, f->paths);
    for (u32 i = 0; i < f->numPaths; i++) {
        PathActor* a = f->paths.ptr[i].ptr;
        L3d_FixName(&a->rec);
        if (a->data20.ofs != 0)
            a->data20.ofs += (u32)a;
        if (a->count28 != 0)
            a->data2c.ofs += (u32)a;
    }

    FIX_TABLE(f, f->numAreas, f->areas);
    for (u32 i = 0; i < f->numAreas; i++) {
        AreaActor* a = f->areas.ptr[i].ptr;
        if (a->rec.name.ofs != 0) {
            L3d_FixName(&a->rec);
            a->rec.objId = 0xffff;
        }
        const HalVec3* p = &a->rec.pos;
        if (a->rec.type == 4)
            L3d_MarkTiles4000(p->x, p->x + a->size.x, p->z, p->z + a->size.z);
        else if (a->rec.type == 5)
            L3d_MarkTiles8000(p->x, p->x + a->size.x, p->z, p->z + a->size.z);
    }

    FIX_TABLE(f, f->numZones, f->zones);
    for (u32 i = 0; i < f->numZones; i++) {
        ZoneActor* a = f->zones.ptr[i].ptr;
        if (a->rec.name.ofs != 0) {
            L3d_FixName(&a->rec);
            a->rec.objId = 0xffff;
        }
    }

    L3d_FixNames(f);
    if (l3d_FrontendActive == 1)
        return f;
    l3d_LevelActors = f;

    // spawn trigger grid
    f32 minX = AsF32(L3d_CellBelow(b.minX));
    f32 minZ = AsF32(L3d_CellBelow(b.minZ));
    f32 maxX = AsF32(L3d_CellAbove(b.maxX));
    f32 maxZ = AsF32(L3d_CellAbove(b.maxZ));
    g_TrigGridW = Ftol((maxX - minX) / TRIG_CELL);
    if (g_TrigGridW <= 0)
        g_TrigGridW = 1;
    g_TrigGridH = Ftol((maxZ - minZ) / TRIG_CELL);
    if (g_TrigGridH <= 0)
        g_TrigGridH = 1;
    g_TrigGridX = minX;
    g_TrigGridZ = minZ;
    g_TrigGridMaxX = maxX;
    g_TrigGridMaxZ = maxZ;

    if (l3d_FrontendMode == 0)
        L3d_LinkZones((u8**)f->zones.ptr, (s32)f->numZones);
    l3d_ActorLoadModels();

    if (l3d_FrontendMode != 0) {
        // the frontend shows everything else as a plain model (WorldActor_Handler)
        for (u32 i = 0; i < f->numActors; i++) {
            ObjectActor* a = f->actors.ptr[i].ptr;
            u16 type = a->rec.type;
            if (type == 0xffff || type == 0x14 || type == 0x32 || type == 0x4a)
                continue;
            if (a->model.ptr == NULL)
                a->model.ptr = Frontend_GetTurretModelName((u8)type);
            a->rec.type = 0;
        }
    }

    g_TrigGrid = gsys_malloc((u32)(g_TrigGridW * g_TrigGridH) * 2, 0);
    if (g_TrigGrid == NULL)
        Assert_Fail("l3d.map != NULL", L3D_C, 0x1b5);
    for (s32 i = 0; i < g_TrigGridW * g_TrigGridH; i++)
        g_TrigGrid[i] = 0xffff;

    g_PendingCount = 0;
    for (u32 i = 0; i < f->numActors; i++) {
        ObjectActor* a = f->actors.ptr[i].ptr;
        if (a->flags & OBJACTOR_NO_SPAWN)
            continue;
        s32 kind = l3d_FrontendMode == 0 ? L3d_SpawnKind(a) : 1;
        if (kind == 1)
            Map_AllocNode(a, (const ObjFrame*)&a->rec.pos);
        else if (kind == 2)
            g_PendingCount++;
    }
    if (g_PendingCount != 0) {
        g_PendingActors = gsys_malloc((u32)g_PendingCount * sizeof(void*), 0);
        if (g_PendingActors == NULL)
            Assert_Fail("NonGridObjects != NULL", L3D_C, 0x1d3);
        s32 n = 0;
        for (u32 i = 0; i < f->numActors; i++) {
            ObjectActor* a = f->actors.ptr[i].ptr;
            if ((a->flags & OBJACTOR_NO_SPAWN) == 0 && L3d_SpawnKind(a) == 2)
                g_PendingActors[n++] = a;
        }
    } else {
        g_PendingActors = NULL;
    }

    if (l3d_FrontendMode == 0) {
        for (u32 i = 0; i < f->numZones; i++) {
            ZoneActor* a = f->zones.ptr[i].ptr;
            if ((a->flags & 4) == 0)
                Map_AllocNode(a, (const ObjFrame*)&a->rec.pos);
        }
        for (u32 i = 0; i < f->numAreas; i++) {
            AreaActor* a = f->areas.ptr[i].ptr;
            if (a->flags & 0x80)
                Actor_Spawn(a);
        }
    }

    l3d_sprintf(path, "%s/opkg", level);
    l3d_ModelLoadPackage(path, l3d_ObjectTint, 1, 0);
    l3d_sprintf(path, "%s/opkg2", level);
    l3d_ModelLoadPackage(path, l3d_ObjectTint, 1, 0);

    if (l3d_CurrentLevel == 10) {
        ModelInst* inst = l3d_ModelCreateInst("b_tsp_hi");
        if (inst != NULL) {
            ((ModelDef*)inst->def)->sphereScale *= 1.5f;
            l3d_ModelFreeInst(inst);
        }
    }
    return NULL;
}
RE_HOOK(0x004CAB56, L3d_Load);

// ---- plain level model ---------------------------------------------------------------------------

typedef struct WorldActorVars {
    ModelInst*   inst;          // +0x00
    ObjectActor* actor;         // +0x04
    ObjFrame     frame;         // +0x08 only pos is set: the instance's matrix holds the rotation
    u8           unk_2c[0xc];
    s32          farFrames;     // +0x38 updates in a row without the viewer near
    f32          radius;        // +0x3c scale of the bounding sphere
    u8           glow[0x40];    // +0x40 (Sfx_AttachCraftGlows), [0] = 0xff none
} WorldActorVars;
_Static_assert(offsetof(WorldActorVars, glow) == 0x40, "WorldActorVars");

enum { OBJLIST_WORLD_ACTORS = 0x0a };
enum {  // ModelInst.flags
    INSTF_KEEP_SPHERE = 0x20, INSTF_SCALE_Y = 0x400, INSTF_SCALE_Z = 0x800
};

// Largest of the actor's scales; the axis goes into the instance flags (none = x).
static f32 WorldActor_MaxScale(ModelInst* inst, const HalVec3* s)
{
    if (s->x < s->y) {
        if (s->z < s->y) {
            inst->flags |= INSTF_SCALE_Y;
            return s->y;
        }
    } else if (!(s->x < s->z)) {
        return s->x;
    }
    inst->flags |= INSTF_SCALE_Z;
    return s->z;
}

// 0x004cc0fc: level actors without a behaviour of their own (buildings, rocks; in the frontend
// everything): a model at a fixed place that goes back to a spawn trigger once the viewer has
// been away for 21 updates. Hits only clear the sender's id.
s32 __cdecl WorldActor_Handler(GameObj* obj, s16 msg, void* data)
{
    WorldActorVars* v = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        ObjectActor* a = data;
        const char* model = a->model.ptr;
        char wreck[16];
        if (l3d_FrontendMode == 1 && Cutscene_CreateTurret(model, wreck, &a->rec.pos, 0) != 0)
            model = wreck;
        ModelInst* inst = l3d_ModelCreateInst(model);
        v->inst = inst;
        if (inst == NULL) {
            Obj_Delete(obj->id);
            return 0;
        }
        if (inst == NULL)       // never true here, as in the original
            Assert_Fail("sv->inst != NULL", L3D_C, 0x321);
        inst->flags |= INSTF_KEEP_SPHERE;
        v->frame.pos = a->rec.pos;
        HalMatrix* m = (HalMatrix*)((u8*)inst + 0x28);      // the root node's matrix
        hal_MtxSetRotX(m, a->euler.x);
        hal_MtxRotateY(m, a->euler.y);
        hal_MtxRotateZ(m, a->euler.z);
        l3d_MtxPreScale(m, a->scale.x, a->scale.y, a->scale.z);
        l3d_MtxAddTranslation(m, v->frame.pos.x, v->frame.pos.y, v->frame.pos.z);
        obj->frame = &v->frame;
        obj->inst = inst;
        List_Insert(l3d_ObjLists[OBJLIST_WORLD_ACTORS], obj);
        v->farFrames = 0;
        v->actor = a;
        v->radius = ((ModelDef*)inst->def)->sphereScale * WorldActor_MaxScale(inst, &a->scale);
        Sfx_AttachCraftGlows(v->glow, inst);
        break;
    }

    case MSG_DESTROY:
        if (v->inst != NULL) {
            Map_AllocNode(v->actor, (const ObjFrame*)&v->actor->rec.pos);
            Sfx_FreeGlows(v->glow);
            l3d_ModelFreeInst(v->inst);
        }
        obj->id = 0xffff;
        break;

    case MSG_UPDATE:
        if (L3d_IsNearViewer(&v->frame.pos.x)) {
            v->farFrames = 0;
        } else if ((v->farFrames += g_FrameTicks) > 20) {
            Obj_Delete(obj->id);
            return 1;
        }
        if (v->glow[0] != 0xff)
            Sfx_AnimateGlows(v->glow, v->inst, *(f32*)data);
        break;

    case MSG_HIT: {
        ObjHitMsg* hit = data;
        if (hit->sourceId != -1)
            hit->sourceId = -1;
        break;
    }

    case MSG_DRAW:
        if (l3d_ModelDraw(*(void**)data, v->inst, &v->frame, v->radius) && v->glow[0] != 0xff)
            Sfx_DrawGlows(v->glow, v->inst, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004CC0FC, WorldActor_Handler);

// ---- Far view: scenery beyond the spawn range ----------------------------------------------------------------------
//
// RE_ENHANCEMENTS, RE_MODERN_RENDERER: the level's actors exist only within 12 trigger cells (48 units) of the viewer
// (L3d_InRange2D); the game's view ends about there. With Far view (bgfx_glue/modern_options.c) the terrain reaches
// further, and the scenery waiting in the trigger grid out there (buildings, rocks: Actor_IsScenery, with its spawn
// condition holding) is drawn as models alone, as its handler would place them. Nothing is created: no objects, no
// collisions, nothing in the game changes. Nearer, the actor spawns as always and its node leaves the grid.
#if defined(RE_ENHANCEMENTS) && defined(RE_MODERN_RENDERER)
int modern_FarView(void);                                   // bgfx_glue/modern_options.c
s32 Actor_IsScenery(void* actor);                           // Objects/WorldObjects.c

typedef struct FarModel {
    void*      actor;                   // NULL: free slot
    ModelInst* inst;                    // NULL: no model
    ObjFrame   frame;                   // pos only, as WorldActor_Handler
    f32        radius;
} FarModel;
enum { FAR_SLOTS = 4096 };              // open addressing on the actor's address
static FarModel s_farModels[FAR_SLOTS];

// The model of an actor as its handler makes it: WorldActor_Handler, or Frame_SetRotation and Frame_ToMatrixScaled
// for Destroyable_Handler and NonDestructible_Handler.
static void FarMake(FarModel* f, ObjectActor* a)
{
    const u16 type = *(u16*)a;
    const int placed = type == 0x14 || type == 0x33 || type == 0x36 || type == 0x44 || type == 0x4b || type == 0x4f;
    f->actor = a;
    f->inst = NULL;
    if ((!placed && (a->flags & OBJACTOR_NO_MODEL)) || a->model.ptr == NULL)
        return;
    ModelInst* inst = l3d_ModelCreateInst(a->model.ptr);
    if (inst == NULL)
        return;
    inst->flags |= INSTF_KEEP_SPHERE;
    memset(&f->frame, 0, sizeof f->frame);
    f->frame.pos = a->rec.pos;
    HalMatrix* m = (HalMatrix*)((u8*)inst + 0x28);
    if (placed) {
        Frame_SetRotation(&f->frame, a->euler.x, a->euler.y, a->euler.z);
        Frame_ToMatrixScaled(m, &f->frame, &a->scale);
    } else {
        hal_MtxSetRotX(m, a->euler.x);
        hal_MtxRotateY(m, a->euler.y);
        hal_MtxRotateZ(m, a->euler.z);
        l3d_MtxPreScale(m, a->scale.x, a->scale.y, a->scale.z);
        l3d_MtxAddTranslation(m, f->frame.pos.x, f->frame.pos.y, f->frame.pos.z);
    }
    f->radius = ((ModelDef*)inst->def)->sphereScale * WorldActor_MaxScale(inst, &a->scale);
    f->inst = inst;
}

static FarModel* FarFind(void* actor)
{
    u32 h = ((u32)(uintptr_t)actor >> 2) * 2654435761u;
    for (u32 i = 0; i < FAR_SLOTS; i++) {
        FarModel* f = &s_farModels[(h + i) % FAR_SLOTS];
        if (f->actor == actor)
            return f;
        if (f->actor == NULL) {
            FarMake(f, actor);
            return f;
        }
    }
    return NULL;                        // full: not drawn
}

// GameLoop_Run, the draw phase, after the objects: `draw` is the viewport's draw message.
void L3d_DrawFarScenery(void* draw)
{
    if (!modern_FarView() || l3d_FrontendMode != 0 || g_TrigGrid == NULL)
        return;
    void* view = *(void**)draw;
    const f32 zFar = *(f32*)((u8*)view + 0x28);
    const f32* eye = L3d_ViewerPos();
    const f32 reach = zFar / TRIG_CELL + 1.0f;
    const f32 gx = (eye[0] - g_TrigGridX) / TRIG_CELL, gz = (eye[2] - g_TrigGridZ) / TRIG_CELL;
    const s32 x0 = L3d_Cell((long double)gx - reach, g_TrigGridW), x1 = L3d_Cell((long double)gx + reach, g_TrigGridW);
    const s32 z0 = L3d_Cell((long double)gz - reach, g_TrigGridH), z1 = L3d_Cell((long double)gz + reach, g_TrigGridH);
    // The cells L3d_UpdateTriggersAt scans, [-10, +10) around the viewer: only there does an actor within range spawn.
    // Beyond them it waits in the grid even within L3d_InRange2D's 12 cells, and is drawn here.
    const s32 sx0 = L3d_Cell((long double)gx - TRIG_REACH, g_TrigGridW), sx1 = L3d_Cell((long double)gx + TRIG_REACH, g_TrigGridW);
    const s32 sz0 = L3d_Cell((long double)gz - TRIG_REACH, g_TrigGridH), sz1 = L3d_Cell((long double)gz + TRIG_REACH, g_TrigGridH);
    for (s32 z = z0; z <= z1; z++) {
        for (s32 x = x0; x <= x1; x++) {
            const int scanned = x >= sx0 && x < sx1 && z >= sz0 && z < sz1;
            for (u16 n = g_TrigGrid[z * g_TrigGridW + x]; n != 0xffff; n = g_MapNodes[n].next) {
                MapNode* node = &g_MapNodes[n];
                void* actor = node->data;
                if (node->kind != MAPNODE_TRIGGER || *(u16*)actor == 0xffff)
                    continue;
                const f32* pos = (const f32*)((u8*)actor + 0x10);
                if ((scanned && L3d_InRange2D(eye, pos)) || !Actor_IsScenery(actor) || !Actor_CheckSpawnCondition(actor))
                    continue;                // it spawns this frame
                FarModel* f = FarFind(actor);
                if (f != NULL && f->inst != NULL)
                    l3d_ModelDraw(view, f->inst, &f->frame, f->radius);
            }
        }
    }
}

// GameLoop_Shutdown, before the models go.
void L3d_FreeFarScenery(void)
{
    for (u32 i = 0; i < FAR_SLOTS; i++) {
        if (s_farModels[i].inst != NULL)
            l3d_ModelFreeInst(s_farModels[i].inst);
        s_farModels[i].actor = NULL;
        s_farModels[i].inst = NULL;
    }
}
#endif
