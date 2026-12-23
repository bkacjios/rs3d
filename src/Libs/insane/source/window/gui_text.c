// Libs/insane/source/window/gui_text.c: text size helpers of the GUI module. The GUI keeps a text service
// pointer (0x72b554) and the current font (0x72b520); slot 3 measures one dimension, slot 2 the other.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/window.h"
RE_VAR(0x0072B520, TextFont *, g_guiFont);

RE_VAR(0x0072B52C, GuiWindow *, g_guiRoot);
RE_VAR(0x0072B554, TextVtbl *, g_svcText);
#define g_svcText_slots RE_VIEW(void**, g_svcText)

// 00567f40: larger of `current` and the width of `text` (as measured by text service slot 3).
s32 __cdecl Gui_MaxTextWidth(s32 current, const char *text)
{
    if (text != 0) {
        s32 w = ((s32(__cdecl *)(TextFont *, const char *))g_svcText_slots[3])(g_guiFont, text);
        if (w > current)
            return w;
    }
    return current;
}
RE_HOOK(0x00567F40, Gui_MaxTextWidth);

// 00567f78: larger of `current` and the height of `text` (slot 2) plus a margin of 1/40 of the root window's
// width (at least 16).
s32 __cdecl Gui_MaxTextHeight(s32 current, const char *text)
{
    if (text != 0) {
        s32 pad = (g_guiRoot->screenRect.w * 8) / 0x140;
        if (pad < 0x10)
            pad = 0x10;
        s32 h = ((s32(__cdecl *)(TextFont *, const char *))g_svcText_slots[2])(g_guiFont, text) + pad;
        if (h > current)
            return h;
    }
    return current;
}
RE_HOOK(0x00567F78, Gui_MaxTextHeight);
