// l3d.c (funcmap 0x004ca9d0..0x004cc990): level actor file, named actor lookup and the spawn
// trigger grid.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "re/hook.h"
#include "simulation/object.h"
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
    return !(d2 > 144.0L);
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
