// Libs/insane/source/window/dlg_small.c: small window procedures of the dialog module.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/dialog.h"

RE_FUNC(0x00566EE7, void, __cdecl, Win_Invalidate_d, (void *win, void *rect, s32 flag));
RE_FUNC(0x00567119, void, __cdecl, Win_Update_d, (void *win, void *clip, s32 flag));

// 00558bfc: list scroll bar callback (msg 5): stores the new first item and clamps the selection into view.
s32 __cdecl Dlg_ListScrollProc(void *win, s32 msg, s32 code, DlgListBox *list, s32 value)
{
    if (msg != 5)
        return 0;
    list->first = value;
    if (list->selected >= list->first + list->visible)
        list->selected = list->first + list->visible - 1;
    if (list->selected < list->first)
        list->selected = list->first;
    Win_Invalidate_d(list->window, 0, 0);
    Win_Update_d(list->window, 0, 0);
    return 1;
}
RE_HOOK(0x00558BFC, Dlg_ListScrollProc);

// 00558137: list item selected (msg 5): reports the item index through the callback of the dialog and
// forwards a notification 0xc/0x18 to the window's own procedure. Returns 0.
s32 __cdecl Dlg_ListSelectProc(GuiWindow *win, s32 msg, s32 code, DlgItem *item)
{
    if (msg == 5) {
        DlgTemplate *dlg = item->owner;
        if (dlg->callback != 0)
            dlg->result = dlg->callback(win->surface, &win->surfaceRect, item - dlg->items);
        if (win->proc != 0)
            win->proc(win, 0xC, 0x18, 0, (intptr_t)item->value, 0, 0, 0);
    }
    return 0;
}
RE_HOOK(0x00558137, Dlg_ListSelectProc);
