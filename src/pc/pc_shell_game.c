// src/?pc/?pc_shell.c (file assignment per function map): small leaf functions
// of the shell / GAME module table and the passcode helpers.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "frontend/cheats.h"

#include <string.h>

RE_FUNC(0x004D9F40, u8, __cdecl, PcRegistry_ReadValue, (u8* buf, const char* name, u32 size));

#define g_ShellLeave      RE_GLOBAL(0x00703529, u8)   // leave the front end loop
#define g_ShellQuitToggle RE_GLOBAL(0x0070352A, u8)
#define g_ShellExit       RE_GLOBAL(0x00703564, u8)
#define g_ShellResult     RE_GLOBAL(0x00605464, u16)  // FettMain_FruteLoop result
#define g_ShellQuitState  RE_GLOBAL(0x00653004, u8)   // 3 = quit confirmed
#define g_VideoModeCount  RE_GLOBAL(0x00703DBC, u32)
#define g_VideoDeviceName RE_ARRAY(0x00652FB0, char)  // registry VDEVICE, 64 bytes
#define g_ReadVdevice     RE_GLOBAL(0x0060359C, u8)   // 1 until the registry was read
#define g_ProgressFlags   RE_GLOBAL(0x00704248, u32)  // GameInfo.progressFlags
#define g_PasscodeTexts   RE_ARRAY(0x00703624, char)  // 35 entries of 11 bytes
#define g_PasscodeMask    RE_ARRAY(0x00704248, u32)

// 004dbb95: registry VDEVICE, read once on first use.
char* __cdecl Shell_GetVideoDeviceName()
{
    if (g_ReadVdevice) {
        g_ReadVdevice = 0;
        PcRegistry_ReadValue((u8*)g_VideoDeviceName, "VDEVICE", 0x40);
    }
    return g_VideoDeviceName;
}
RE_HOOK(0x004DBB95, Shell_GetVideoDeviceName);

#ifdef RE_ENHANCEMENTS
u32 __cdecl Shell_CountResolutions(void);   // pc_shell_fett.c
#endif

// 004dbc42
u32 __cdecl Shell_GetVideoModeCount()
{
#ifdef RE_ENHANCEMENTS
    return Shell_CountResolutions();
#else
    return g_VideoModeCount;
#endif
}
RE_HOOK(0x004DBC42, Shell_GetVideoModeCount);

// 004dbcff: text of the index-th unlocked passcode. The mask is the 35 bit
// progress mask at 0x704248 (GameInfo.progressFlags + next word).
// Quirk kept: the output is a plain copy of entry (n - 1) of 11 byte slots,
// even when the loop ran off the end (n == 35).
u32 __cdecl Passcode_GetText(s32 index, char* out)
{
    int found = 0;
    int bit = 0;
    while (bit < 0x23 && found <= index) {
        if (g_PasscodeMask[bit >> 5] & (1u << (bit & 0x1f)))
            found++;
        bit++;
    }
    strcpy(out, g_PasscodeTexts + (bit - 1) * 11);
    return 0;
}
RE_HOOK(0x004DBCFF, Passcode_GetText);

u8 __cdecl Shell_IsQuitPending() { return g_ShellQuitState == 3; }   // 004dc5d7
RE_HOOK(0x004DC5D7, Shell_IsQuitPending);

// 004dca3a, GAME[1]: toggle "quit" and leave the shell; state 3 when set.
s32 __cdecl Game_ToggleQuit()
{
    g_ShellQuitToggle = 1 - (g_ShellQuitToggle != 0);
    g_ShellLeave = 1;
    if (g_ShellQuitToggle != 0)
        g_ShellQuitState = 3;
    return 0;
}
RE_HOOK(0x004DCA3A, Game_ToggleQuit);

// 004dd0c4, GAME[9]
s32 __cdecl Game_RequestExit()
{
    g_ShellExit = 1;
    return 0;
}
RE_HOOK(0x004DD0C4, Game_RequestExit);

// 004dd400: lower-cases every letter except the first of each word.
void __cdecl Str_TitleCase(char* s)
{
    bool wordStart = true;
    for (; *s != '\0'; s++) {
        if (*s == ' ') {
            wordStart = true;
        } else if (*s > '@' && *s < '[') {
            if (wordStart)
                wordStart = false;
            else
                *s += ' ';
        }
    }
}
RE_HOOK(0x004DD400, Str_TitleCase);

// 004dd47a / 004dd498 / 004dd4b6: leave the shell with a result code.
s32 __cdecl Shell_RequestResult9()
{
    g_ShellResult = 9;
    g_ShellQuitToggle = 0;
    g_ShellLeave = 1;
    return 0;
}
RE_HOOK(0x004DD47A, Shell_RequestResult9);

s32 __cdecl Shell_RequestResult13()
{
    g_ShellResult = 13;
    g_ShellQuitToggle = 0;
    g_ShellLeave = 1;
    return 0;
}
RE_HOOK(0x004DD498, Shell_RequestResult13);

// Result 12, or 11 when progress bit 0x80000 or 0x100000 is set.
s32 __cdecl Shell_RequestResult12()
{
    g_ShellResult = 12;
    g_ShellQuitToggle = 0;
    g_ShellLeave = 1;
    if ((g_ProgressFlags & CHEAT_BIT(CHEAT_CONCERT_HALL)) || (g_ProgressFlags & CHEAT_BIT(CHEAT_MOVIES)))
        g_ShellResult = 11;
    return 0;
}
RE_HOOK(0x004DD4B6, Shell_RequestResult12);
