// frontend/title.c: title screen, save slots, menus, tally, credits, ending. Only the small
// helpers are ported so far; Title_Run, Tally_Run, Credits_Run, Ending_Run are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\title.c.
#include "frontend/common.h"
#include "frontend/fonts.h"

#define g_PasscodeState ((u8*)0x0064AA18)   // [0] [1] flags, +4 dword
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x0048CD2A, const char*, __cdecl, TextRes_GetString, (s32 index));
RE_FUNC(0x0044F489, void, __cdecl, SaveSlots_Refresh, (u32 slot, s32 arg, f32 t));
RE_FUNC(0x004533A8, void*, __cdecl, Starfield_Create, (void));
RE_FUNC(0x00453549, void, __cdecl, Starfield_BuildMesh, (f32* s));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
RE_FUNC(0x00428A72, void, __cdecl, Frontend_NoOp2, (void));

// 0045d066, 0045d06b
void __cdecl Title_NoOp6(void) {}
RE_HOOK(0x0045D066, Title_NoOp6);
void __cdecl Title_NoOp7(void) {}
RE_HOOK(0x0045D06B, Title_NoOp7);

// 0045b1dc: text of the front-end string table (message index + 0x92)
const char* __cdecl Frontend_LookupString(s32 idx)
{
    return TextRes_GetString(idx + 0x92);
}
RE_HOOK(0x0045B1DC, Frontend_LookupString);

// 0044f472: select a save slot (SaveSlots_Refresh with t = 0)
void __cdecl SaveSlots_Select(u8 slot, s32 arg)
{
    SaveSlots_Refresh(slot, arg, 0.0f);
}
RE_HOOK(0x0044F472, SaveSlots_Select);

// 0045032d: leave the title; optionally stop the speech
void __cdecl Title_Shutdown(s8 stopSpeech)
{
    Frontend_NoOp2();
    if (stopSpeech)
        Speech_Shutdown();
}
RE_HOOK(0x0045032D, Title_Shutdown);

// 004521b7: clear the menu's pending/confirm state (byte +0x95, word +0x98)
void __cdecl Menu_Reset(Menu* m)
{
    m->unk_00[0x95] = 0;
    *(u16*)&m->unk_00[0x98] = 0;
}
RE_HOOK(0x004521B7, Menu_Reset);

// 0045286e: record the pending selection while the menu is idle (timer at +0xa4 == 0)
void __cdecl Menu_SetPending(Menu* m, u32 v)
{
    if (*(f32*)&m->unk_00[0xa4] == 0.0f)
        *(u32*)&m->unk_00[0xac] = v;
}
RE_HOOK(0x0045286E, Menu_SetPending);

// 00455dc8: clear the passcode entry state; returns it
void* __cdecl Passcode_Reset(void)
{
    g_PasscodeState[0] = 0;
    g_PasscodeState[1] = 0;
    *(u32*)(g_PasscodeState + 4) = 0;
    return g_PasscodeState;
}
RE_HOOK(0x00455DC8, Passcode_Reset);

// 0045aeb4: free the credits' text buffers (pointers at +0x18..+0x54)
void __cdecl Credits_Free(u8* c)
{
    gsys_free(*(void**)(c + 0x18));
    gsys_free(*(void**)(c + 0x1c));
    for (u8 i = 2; i < 0x10; i++)
        gsys_free(*(void**)(c + 0x18 + (u32)i * 4));
}
RE_HOOK(0x0045AEB4, Credits_Free);

// 00452fa4: 0x18 byte star with its mesh (+0x14)
void* __cdecl Star_Alloc(void)
{
    u8* s = (u8*)gsys_malloc(0x18, 0);
    FRONTEND_ASSERT(s != NULL, "swap", "title.c", 0xf83);
    *(void**)(s + 0x14) = Starfield_Create();
    return s;
}
RE_HOOK(0x00452FA4, Star_Alloc);

// 00452fe3: star with random bit +0xc, start time 0, two parameters and 0xcdcd marker
void __cdecl Star_Init(u32* s, u32 a, u32 b, u32 c)
{
    (void)a;
    *(u8*)(s + 3) = (u8)(crt_rand() & 1);
    s[0] = 0;
    s[1] = b;
    s[2] = c;
    s[4] = 0xcdcd;
    Starfield_BuildMesh((f32*)s);
}
RE_HOOK(0x00452FE3, Star_Init);
