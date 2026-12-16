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

// ---------------------------------------------------------------------------------------------
// Animated terrain textures (0x004d99bc..0x004d9ceb). An animation record in the tile code table
// (u16 pairs at map +0xc, g_WorldCodes) is three pairs of header, u16 [0] = the animated tile
// code, [2] = frame count n, [4] = rate (frames per second, 0 = 2, at most 8), then n frame pairs
// (texture number, material id). The animated code's pair gets 0x8000 | index of the current
// frame's pair; bit 14 of it (set elsewhere) asks for an update.

#define g_WorldCodes     RE_GLOBAL(0x00703FAC, u16*)
#define g_TexAnimCount   RE_GLOBAL(0x00652EC8, s32)
#define g_TexAnimOrder   RE_ARRAY(0x00652E60, u8)       // [16] update order (indices into g_TexAnims)

typedef struct TexAnim {
    u16* rec;               // +0x00 header in g_WorldCodes
    u16  first;             // +0x04 pair index of frame 0
    u16  count;             // +0x06 frames
    u16  code;              // +0x08 the animated tile code
    u16  pad_0a;
    f32  phase;             // +0x0c frames elapsed
    f32  rate;              // +0x10 frames per second
} TexAnim;
_Static_assert(sizeof(TexAnim) == 0x14, "TexAnim");
#define g_TexAnims       RE_ARRAY(0x00652908, TexAnim)  // [16]

// Body of World_InitTexAnims after its early return (dead code in the PC build, kept for the
// record format): reads up to 16 animation records starting at pair index `start` (map header
// +0x1a, after the tile codes) until a code of 0xffff. Phases start 1/15 frame apart.
static void World_InitTexAnimsDead(u32 start)
{
    f32 phase = 0.0f;
    s32 i;
    for (i = 0; i < 0x10; i++)
        g_TexAnimOrder[i] = (u8)i;
    u32 frame = start + 3;
    u16* rec = g_WorldCodes + start * 2;
    for (i = 0; i < 0x10 && rec[0] != 0xffff; i++) {
        TexAnim* a = &g_TexAnims[i];
        a->rec = rec;
        a->phase = phase;
        f32 rate = rec[4] > 0 ? (f32)rec[4] : 2.0f;
        a->rate = rate;
        if (rate > 8.0f)
            a->rate = 8.0f;
        a->first = (u16)frame;
        a->count = rec[2];
        a->code = rec[0];
        g_WorldCodes[rec[0] * 2] = (u16)(frame | 0x8000);
        s32 n;
        for (n = 0; n < rec[2]; n++)
            rec[6 + n * 2 + 1] = 0xffff;
        frame = frame + n + 3;
        rec = rec + 6 + n * 2;
        phase = phase + 0.06666667f;
    }
    g_TexAnimCount = i;
}

// 0x004d99bc (was WorldPc_ResetTextures): the PC build jumps straight to the end after clearing
// the count (0x4d99d3), so no terrain texture animates: World_GetTexAnim finds nothing and
// World_UpdateTexAnims does nothing. The rest of the original body is World_InitTexAnimsDead.
// Not hooked: the original stays in use (same effect), because the hook audit measures the
// function by Ghidra's 0x20-byte extent, which has no ret.
static void World_InitTexAnims(u32 start)
{
    (void)start;
    g_TexAnimCount = 0;
}

// 0x004d9b71 (was Water_Animate): per frame after drawing. Advances every animation; at most 4
// whose code asks for an update (bit 14) and shows another frame are switched to the new frame
// (which clears bit 14) and move to the end of the update order. As in the original, a later
// move uses the order position recorded before the earlier moves shifted it.
void __cdecl World_UpdateTexAnims(f32 dt)
{
    u8 changed[4];
    s32 nChanged = 0;
    for (s32 i = 0; i < g_TexAnimCount; i++) {
        TexAnim* a = &g_TexAnims[g_TexAnimOrder[i]];
        a->phase = a->rate * dt + a->phase;
        u16 frame = (u16)(((s32)a->phase % (s32)a->count + a->first) | 0x8000);
        u16* code = &g_WorldCodes[a->code * 2];
        if (nChanged < 4 && (*code & 0x4000) && (*code & 0xbfff) != frame) {
            changed[nChanged++] = (u8)i;
            *code = frame;
        }
    }
    for (s32 k = 0; k < nChanged; k++) {
        u8 moved = g_TexAnimOrder[changed[k]];
        s32 j;
        for (j = changed[k]; j < g_TexAnimCount - 1; j++)
            g_TexAnimOrder[j] = g_TexAnimOrder[j + 1];
        g_TexAnimOrder[j] = moved;
    }
}
RE_HOOK(0x004D9B71, World_UpdateTexAnims);

// 0x004d9ceb (was WorldPc_GetTexture): frame count of animation i (0 past the last) and its
// frame pairs in *frames. Returns a zero-extended u16 in eax (WorldPc_LoadTextures tests eax).
u32 __cdecl World_GetTexAnim(s32 i, u16** frames)
{
    if (i < 0 || i >= g_TexAnimCount)
        return 0;
    *frames = g_TexAnims[i].rec + 6;
    return g_TexAnims[i].count;
}
RE_HOOK(0x004D9CEB, World_GetTexAnim);
