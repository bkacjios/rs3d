// Player record getters at the end of the funcmap's world_water.c (0x004d9d30..0x004d9d92).
// g_Players (0x00704d40, 0x2a0 bytes each) holds the player's CraftVars at +4 (Player_Craft in
// craft_fn.h).
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
// Other files reach these through RE_FUNC bindings by address (craft_fn.h, weapons.h, ...), so
// this file includes only the record types: a TU must not see a binding and the definition.
#include "re/hook.h"
#include "simulation/craft.h"

#define g_PlayerBase(p) ((u8*)0x00704D40 + (p) * 0x2A0)
#define PlayerCraft(p)  ((CraftVars*)(g_PlayerBase(p) + 4))
_Static_assert(__builtin_offsetof(CraftVars, zones) == 0x34, "CraftVars.zones");
_Static_assert(__builtin_offsetof(CraftVars, craftSel) == 0x290, "CraftVars.craftSel");

// 0x004d9d30: the craft's position and orientation (CraftVars.body.frame).
ObjFrame* __cdecl Player_GetFrame(s32 player)
{
    return &PlayerCraft(player)->body.frame;
}
RE_HOOK(0x004D9D30, Player_GetFrame);

// 0x004d9d43: the same as Player_GetFrame.
ObjFrame* __cdecl Player_GetFrame2(s32 player)
{
    return &PlayerCraft(player)->body.frame;
}
RE_HOOK(0x004D9D43, Player_GetFrame2);

// 0x004d9d56: the player's craft type 0..8 (CraftVars.craftSel).
u32 __cdecl Player_GetCraftType(s32 player)
{
    return PlayerCraft(player)->craftSel;
}
RE_HOOK(0x004D9D56, Player_GetCraftType);

// 0x004d9d6a: the trigger zones the craft is in (CraftVars.zones, 0xffff-terminated).
u16* __cdecl Player_GetZoneList(s32 player)
{
    return PlayerCraft(player)->zones;
}
RE_HOOK(0x004D9D6A, Player_GetZoneList);

// 0x004d9d7d: the craft's object id (PlayerState +2, just before the CraftVars).
u16 __cdecl Player_GetObjId(s32 player)
{
    return *(u16*)(g_PlayerBase(player) + 2);
}
RE_HOOK(0x004D9D7D, Player_GetObjId);
