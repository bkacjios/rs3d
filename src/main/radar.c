// Radar and HUD targeting display (src/main/radar.c in the original, 0x00475037..0x00477a20).
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
// Only the marker list so far; the rest of the file is still original code.
#include "re/hook.h"
#include "simulation/object.h"

RE_FUNC(0x004CBA48, LevelActor*, __cdecl, rad_ActorFind, (const char* name));   // Actor_Find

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
