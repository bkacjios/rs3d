// Libs/insane/source/window/dlg_small.c: small window procedures of the dialog module.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"

#define F(p, off) (*(s32 *)((u8 *)(p) + (off)))

RE_FUNC(0x00566EE7, void, __cdecl, Win_Invalidate_d, (void *win, void *rect, s32 flag));
RE_FUNC(0x00567119, void, __cdecl, Win_Update_d, (void *win, void *clip, s32 flag));

typedef s32(__cdecl * WinCb)(void *, s32, s32, s32, s32, s32, s32, s32);

// 00558bfc: list scroll bar callback (msg 5): stores the new first item and clamps the selection into view.
s32 __cdecl Dlg_ListScrollProc(void *win, s32 msg, s32 code, u8 *list, s32 value)
{
    if (msg != 5)
        return 0;
    F(list, 4) = value;
    if (F(list, 0) >= F(list, 4) + F(list, 8))
        F(list, 0) = F(list, 4) + F(list, 8) - 1;
    if (F(list, 0) < F(list, 4))
        F(list, 0) = F(list, 4);
    Win_Invalidate_d((void *)F(list, 0x1c), 0, 0);
    Win_Update_d((void *)F(list, 0x1c), 0, 0);
    return 1;
}
RE_HOOK(0x00558BFC, Dlg_ListScrollProc);

// 00558137: list item selected (msg 5): reports the item index through the list callback (+0x1c) and
// forwards a notification 0xc/0x18 to the window's own callback (+0x50). Returns 0.
s32 __cdecl Dlg_ListSelectProc(u8 *win, s32 msg, s32 code, u8 *item)
{
    if (msg == 5) {
        u8 *list = *(u8 **)(item + 0x50);
        if (F(list, 0x1c) != 0)
            F(list, 0x2c) = ((s32(__cdecl *)(s32, void *, s32))F(list, 0x1c))(F(win, 8), win + 0xc,
                                                                          ((s32)item - F(list, 0x24)) / 0x5c);
        if (F(win, 0x50) != 0)
            ((WinCb)F(win, 0x50))(win, 0xC, 0x18, 0, F(item, 4), 0, 0, 0);
    }
    return 0;
}
RE_HOOK(0x00558137, Dlg_ListSelectProc);
