// frontend/main_frontend.c: front-end helpers (cheat session flags, craft availability per level,
// attract demo cycling, next-state table). Frontend_Run itself (0043c230) stays original for now.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\main_frontend.c.
#include "frontend/common.h"
#include <stdio.h>

#define g_SavedCheatFlags RE_GLOBAL(0x00704948, u32)
#define g_HighestLevel    RE_GLOBAL(0x0070495F, u8)
#define g_LevelDefaultCraft RE_ARRAY(0x005F8498, u32)    // [19] craft a level normally uses

RE_FUNC(0x00584570, u8, __cdecl, gsys_GetMemoryModel, (void));
RE_FUNC(0x0048CD2A, const char*, __cdecl, TextRes_GetString, (s32 index));

// Cheat flag bits that a pilot's unlocks may set (not the session toggles): 0xfffc00
// 0043bf08: remember them when the frontend is entered
void __cdecl Cheat_SaveSessionFlags(void)
{
    g_SavedCheatFlags = g_GameInfo.cheatFlags & 0xfffc00;
}
RE_HOOK(0x0043BF08, Cheat_SaveSessionFlags);

// 0043bf1c: keep only the flags that were already set at Cheat_SaveSessionFlags time
void __cdecl Cheat_RestoreSessionFlags(void)
{
    g_GameInfo.cheatFlags = (g_GameInfo.cheatFlags & 0xfffc00 & g_SavedCheatFlags) |
                            (g_GameInfo.cheatFlags & 0xff0003ff);
}
RE_HOOK(0x0043BF1C, Cheat_RestoreSessionFlags);

// 0043bf5a: finishing certain missions unlocks a craft / feature (4 -> 0x2000, 9 -> 0x800)
void __cdecl Cheat_NoteUnlock(s8 which)
{
    if (which == 4)
        g_GameInfo.cheatFlags |= 0x2000;
    if (which == 9)
        g_GameInfo.cheatFlags |= 0x800;
}
RE_HOOK(0x0043BF5A, Cheat_NoteUnlock);

// 0043bf96: text announcing the cheat flags set since Cheat_SaveSessionFlags ("<head> <what>").
// Returns the shared buffer, or NULL when nothing new. Only the last flag's text survives.
char* __cdecl Cheat_GetUnlockMessage(s8 which)
{
    char* buf = (char*)0x00647C50;
    u32 added = g_GameInfo.cheatFlags & 0xfffc00 & ~g_SavedCheatFlags;
    bool special = (which == 4 || which == 9);
    const char* head = TextRes_GetString(0xd6 - (special ? 0 : 1));
    if (added & 0x400)   sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x4d));
    if (added & 0x800)   sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x50));
    if (added & 0x1000)  sprintf(buf, "%s %s", head, TextRes_GetString(0x51));
    if (added & 0x2000)  sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x53));
    if (added & 0x4000)  sprintf(buf, "%s %s", head, TextRes_GetString(0x55));
    if (added & 0x8000)  sprintf(buf, "%s %s", head, TextRes_GetString(0x56));
    if (added & 0x10000) sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x52));
    if (added & 0x20000) sprintf(buf, "%s %s%s", head, TextRes_GetString(0x4b), TextRes_GetString(0x4c));
    return added ? buf : nullptr;
}
RE_HOOK(0x0043BF96, Cheat_GetUnlockMessage);

// 0043c1c2
bool __cdecl Frontend_IsLowMemory(void)
{
    return gsys_GetMemoryModel() == 1;
}
RE_HOOK(0x0043C1C2, Frontend_IsLowMemory);

// 0043c1d9: attract-mode demo sequencing. demoIndex counts 0..4 (5 demos of a set), the set
// counter (GameInfo+0x25) counts 0..4 sets. The return value is the number of the demo to play
// (or the set number when a set just wrapped).
u32 __cdecl Demo_NextIndex(void)
{
    u32 r = (u32)(g_GameInfo.demoIndex + 1) / 6;
    g_GameInfo.demoIndex = (u8)((g_GameInfo.demoIndex + 1) % 6);
    if (g_GameInfo.demoIndex == 5) {
        r = g_GameInfo.unk_25;
        if (g_GameInfo.unk_25 < 4) {
            g_GameInfo.unk_25++;
            g_GameInfo.demoIndex = 0;
        } else {
            g_GameInfo.unk_25 = 0;
        }
    }
    return r;
}
RE_HOOK(0x0043C1D9, Demo_NextIndex);

// Craft selection mask of the hangar: bit n = craft n selectable (0 xwing .. 6 tie? 7, 8 extra),
// 0x100 = replay of a finished level. Cheats add craft; some levels restrict the set.
static u32 CraftMaskLevelRestrictions(u32 m, u32 level)
{
    if (level == 10) m &= 0xffffffe7u;
    if (level == 0x11) m &= 0x101;
    if (level == 8) m &= 3;
    if (level == 3 || level == 6 || level == 0xb || level == 0x12) m &= 0x10;
    if (level == 0x10) m &= 0x80;
    return m;
}

// 0043cec8
u32 __cdecl Level_GetCraftMask(u32 level)
{
    u32 m = 1u << (g_LevelDefaultCraft[level] & 0x1f);
    if (g_HighestLevel > 4 && level < g_HighestLevel && (m & 0xd)) m |= 4;
    if (g_HighestLevel > 9 && level < g_HighestLevel && (m & 0xd)) m |= 8;
    if (g_HighestLevel > 0xe && level < g_HighestLevel && (m & 0xd)) m |= 1;
    if (g_GameInfo.cheatFlags & 0x100000) m |= 0x7f;
    if ((g_ProgressWords[0] & 4) || (g_GameInfo.cheatFlags & 0x40000)) m |= 0x20;
    if ((g_ProgressWords[0] & 8) || (g_GameInfo.cheatFlags & 0x80000)) m |= 0x40;
    if (level < g_HighestLevel) m |= 0x100;
    return CraftMaskLevelRestrictions(m, level);
}
RE_HOOK(0x0043CEC8, Level_GetCraftMask);

// 0043d04a: same without the progress based craft (used when the level is not yet reached)
u32 __cdecl Level_GetCraftMaskBasic(s32 level)
{
    u32 m = 1u << (g_LevelDefaultCraft[level] & 0x1f);
    if (m & 0xd) m |= 0xd;
    if (g_GameInfo.cheatFlags & 0x100000) m |= 0x7f;
    if ((g_ProgressWords[0] & 4) || (g_GameInfo.cheatFlags & 0x40000)) m |= 0x20;
    if ((g_ProgressWords[0] & 8) || (g_GameInfo.cheatFlags & 0x80000)) m |= 0x40;
    if (m & 1) m |= 0x100;
    return CraftMaskLevelRestrictions(m, (u32)level);
}
RE_HOOK(0x0043D04A, Level_GetCraftMaskBasic);

// 0043d15c: first level of each chapter -> chapter number, else 0xff
u32 __cdecl Frontend_LevelToChapter(u8 level)
{
    switch (level) {
        case 0: return 0;
        case 5: return 1;
        case 10: return 2;
        case 15: return 3;
    }
    return 0xff;
}
RE_HOOK(0x0043D15C, Frontend_LevelToChapter);

// 0043d1bd: Frontend_Run state to enter after the state `lastState` finished with `result`
// (result 8 after state 0 -> 1). The extra tests read dwords at 0070423c + index*4 (cheatFlags and
// the GameInfo words after it), which is only meaningful for index 0.
u32 __cdecl Frontend_NextState(s8 result, s8 lastState, u32 index)
{
    s8 next = -1;
    switch (lastState) {
        case 0: next = 5; break;
        case 1: next = 4; break;
        case 2: next = 2; break;
        case 3: next = 7; break;
        case 4: next = 6; break;
        case 5: next = 8; break;
        case 6: next = -1; break;
        case 7: next = -1; break;
        case 8: next = 8; break;
    }
    if (result == 8 && lastState == 0)
        next = 1;
    const u32* flags = (const u32*)0x0070423C;
    u32 f = flags[index & 0xff];
    if (next == 2 && (f & 0x1000)) next = 3;
    if (next == 5 && (f & 0x4000)) next = 8;
    if (next == 7 && (f & 0x8000)) next = 9;
    return (u32)(u8)next;
}
RE_HOOK(0x0043D1BD, Frontend_NextState);

// 0043d2e0
u32 __cdecl Frontend_GetDifficulty(u8 level)
{
    return level < 5 ? 4 : 5;
}
RE_HOOK(0x0043D2E0, Frontend_GetDifficulty);
