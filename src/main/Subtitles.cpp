// main/Subtitles.c: subtitle state for spoken lines. Original source path
// D:\Scoundrel\Code\RoguePC\src\main\Subtitles.c.
//
// Only the small state functions are decompiled here. Subtitles_Init (0048bb70), Subtitles_Draw
// (0048bd5c) and Subtitles_Update (0048be89, text wrapping and scrolling) drive the text-window
// library (0043xxxx, not owned by audio) and stay original for now.
#include "re/hook.h"
#include "audio/gsys_decl.h"

#include <stdint.h>

struct SubtitleState {          // 0x20 bytes, gsys_malloc'd by Subtitles_Init, pointer at 007041c8
    uint16_t textIndex;         // 0xffff = none
    uint8_t  unk02;             // layout done (set by Update)
    uint8_t  unk03;             // text visible/started
    uint8_t  unk04;             // line count
    uint8_t  fontHeight;
    uint8_t  pad06[2];
    int32_t  speechId;          // speech player id of the line shown
    uint8_t  pad0c[6];          // scroll offset / first line / line count (u16 each)
    int16_t  x;                 // (x+0x18)*screenW/640
    int16_t  y;                 // y*screenH/480
    int16_t  width;             // screenW*0x128/640 - x
    uint8_t  pad18[8];          // timers
};
static_assert(sizeof(SubtitleState) == 0x20, "SubtitleState");

#define g_subtitle       RE_GLOBAL(0x007041C8, SubtitleState*)
#define g_subtitleWindow RE_GLOBAL(0x007041CC, uint16_t)

RE_FUNC(0x0046CA7A, int16_t, __cdecl, App_GetScreenWidth, (void));
RE_FUNC(0x0046CA85, int16_t, __cdecl, App_GetScreenHeight, (void));
RE_FUNC(0x0048CD69, void, __cdecl, TextRes_DecodeSay, (int index));
RE_FUNC(0x00433C1B, void, __cdecl, TextWindow_Destroy, (uint16_t id));

// 0048bc6e: window placement, scaled from 640x480 to the screen.
void __cdecl Subtitles_SetPosition(int16_t x, int16_t y)
{
    uint16_t w = (uint16_t)App_GetScreenWidth();
    g_subtitle->x = (int16_t)((int)(w * (x + 0x18)) / 0x280);
    uint16_t h = (uint16_t)App_GetScreenHeight();
    g_subtitle->y = (int16_t)((int)(h * (int)y) / 0x1E0);
    w = (uint16_t)App_GetScreenWidth();
    g_subtitle->width = (int16_t)((int)(w * 0x128) / 0x280) - g_subtitle->x;
}
RE_HOOK(0x0048BC6E, Subtitles_SetPosition);

// 0048bcec: destroy the text window and free the state.
void __cdecl Subtitles_Shutdown()
{
    TextWindow_Destroy(g_subtitleWindow);
    gsys_free(g_subtitle);
}
RE_HOOK(0x0048BCEC, Subtitles_Shutdown);

// 0048bd0c: show voice_TXT line textIndex while speech id speechHandle plays.
void __cdecl Subtitles_Show(uint16_t textIndex, int speechHandle)
{
    g_subtitle->textIndex = textIndex;
    TextRes_DecodeSay(textIndex);
    g_subtitle->speechId = speechHandle;
    g_subtitle->unk03 = 0;
    g_subtitle->unk02 = 0;
}
RE_HOOK(0x0048BD0C, Subtitles_Show);

// 0048bd4d (Ghidra attributes it to the next function)
void __cdecl Subtitles_Clear()
{
    g_subtitle->textIndex = 0xFFFF;
}
RE_HOOK(0x0048BD4D, Subtitles_Clear);
