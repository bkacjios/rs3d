// l3d.c (funcmap 0x004ca9d0..0x004cc990): level actor file, named actor lookup and the spawn
// trigger grid.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "re/hook.h"
#include "simulation/object.h"
#include "simulation/extern.h"
#include "world_local.h"

#define g_LevelActorTab   RE_GLOBAL(0x00704040, u8*)     // g_LevelActors (missions/objects.h)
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

enum { L3D_LOOP_FIXED_CAMERA = 0x008 };   // LOOP_FIXED_CAMERA (platform/game.h)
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
