// Libs/insane/source/window/dlg_value.c: owner callbacks of the dialogs that Dlg_Run (item table dialogs) and the value
// dialog (Dlg_Slot30, GUI +0x78) build: number rows with a scroll bar and a field, radio rows, a list box.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW).
//
// Callbacks are called as GuiNotifyFn: (window, message, a, cookie, p1..p4); the cookie is the record the dialog code
// passed to the Win_Create* function. Names marked (guess) are roles read from the code, not from a string.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Libs/insane/source/window/dialog.h"

// Sends a message to a control's window proc when it has one (the original tests the proc pointer first, and
// always passes 0 as the user data).
#define DLG_SEND(w, msg, a, p1, p2, p3, p4) \
    ((w)->proc != 0 ? (w)->proc((w), (msg), (a), 0, (intptr_t)(p1), (intptr_t)(p2), (intptr_t)(p3), (intptr_t)(p4)) : 0)

// The labels of a radio row are cut from the row text at every TAB into 11 strings of at most 99 characters at 0x6cfc98
// (Win_CreateRadioGroup is given the first as title and the table 0x63a860 for the other ones).
#define g_dlgSplitText ((char(*)[0x64])RE_ADDR(0x006CFC98))

// 0055abc2: reads the row's number field, clamps it into [lo, hi], writes the clamped text back and moves the scroll bar.
void __cdecl Dlg_ValueApply(DlgValueRow *row)
{
    char text[0x30];
    GuiWindow *field = row->field;
    DLG_SEND(field, GMSG_COMMAND2, 0x18, text, 0, 0, 0);        // text out of the field
    Dlg_Sscanf(text, "%ld", &row->value);
    row->value = row->value > row->hi ? row->hi : (row->value < row->lo ? row->lo : row->value);
    Dlg_Sprintf(text, "%ld", row->value);
    DLG_SEND(row->field, GMSG_COMMAND, 0x17, text, 0, 0, 0);    // text into the field
    DLG_SEND(row->scroll, GMSG_COMMAND, 0xf, row->value - row->lo, row->hi - row->lo, 0, 0);
}
RE_HOOK(0x0055ABC2, Dlg_ValueApply);

// 0055ae7e: key handler of the number field of a value row: Enter or Tab applies the value and passes the focus on
// to the next row's field (or the dialog). Returns 2 when it handled the key.
s32 __cdecl Dlg_ValueFieldNotify(GuiWindow *win, s32 msg, s32 a, DlgValueRow *row, s32 key)
{
    if (g_guiFocus == win && msg == GMSG_KEY && (key == 0xd || key == 9)) {
        Dlg_ValueApply(row);
        GuiWindow *next = row->next;
        DLG_SEND(next, 0xe, 0, 0, 0, 0, 0);
        return 2;
    }
    return 0;
}
RE_HOOK(0x0055AE7E, Dlg_ValueFieldNotify);

// 0055ad8c: radio row. Message 5: the value is lo + the selected entry. Message 0 (paint): cuts the row text at the TABs
// into g_dlgSplitText (the radio group reads its labels from there). Returns 2 for the paint, 0 otherwise.
s32 __cdecl Dlg_ValueRadioNotify(GuiWindow *win, s32 msg, s32 a, DlgValueRow *row, intptr_t p1)
{
    (void)win; (void)a;
    if (msg == GMSG_NOTIFY) {
        row->value = row->lo + p1;
        return 0;
    }
    if (msg != GMSG_PAINT)
        return 0;
    s32 n = 0;
    const char *start = row->text;
    for (const char *p = start;; p++) {
        if (*p == 9 || *p == 0) {
            s32 len = (s32)(p - start) >= 0x63 ? 0x63 : (s32)(p - start);
            for (s32 i = 0; i < len; i++)
                g_dlgSplitText[n][i] = start[i];
            g_dlgSplitText[n][len] = 0;
            n++;
            if (n >= 0xb)
                break;
            start = p + 1;
            if (*p == 0)
                break;
        }
    }
    return 2;
}
RE_HOOK(0x0055AD8C, Dlg_ValueRadioNotify);

// 00558229: scroll bar of a slider item of Dlg_Run. Message 5: *value = min + position, reported to the template's
// callback (template +0x1c) as (surface, surfaceRect, item index). Message 0xa (painted): draws the item's text with the
// value ("%ld"-style format) next to the bar and updates that area. Returns 1 for the paint, 0 otherwise.
s32 __cdecl Dlg_RunSliderNotify(GuiWindow *win, s32 msg, s32 a, DlgItem *item, s32 position)
{
    (void)a;
    if (msg == GMSG_NOTIFY) {
        DlgTemplate *tpl = item->owner;
        *item->value = position + item->min;
        if (tpl->callback != 0)
            tpl->result = tpl->callback(win->surface, &win->surfaceRect, ((intptr_t)item - (intptr_t)tpl->items) / (s32)sizeof(DlgItem));
        return 0;
    }
    if (msg != GMSG_PAINTED)
        return 0;
    InsaneBitmap *bmp = win->surface;
    if (item->text != 0) {
        GuiWindow *dlg = item->owner->window;
        InsaneRect r;
        r.x = item->labelX + dlg->clientSurface.x + dlg->screenRect.x;
        r.y = item->labelY + dlg->clientSurface.y + dlg->screenRect.y;
        r.w = g_svcText->GetWidth(g_guiFont, item->text);
        r.h = g_svcText->GetHeight(g_guiFont, item->text);
        g_svcText->DrawStringF(g_guiFont, bmp, 0, item->labelX + dlg->clientSurface.x, item->labelY + dlg->clientSurface.y,
                               item->colors->c[4], item->colors->c[1], 0x10, 0, item->text, *item->value);
        Win_Update(0, &r, 0);
    }
    return 1;
}
RE_HOOK(0x00558229, Dlg_RunSliderNotify);

// 005583c2: button next to a slider item of Dlg_Run. Message 5: asks for the number ("Set Number"), clamps it into
// [min, max], reports it to the template callback and moves the slider. Returns 0.
s32 __cdecl Dlg_RunSetNumberNotify(GuiWindow *win, s32 msg, s32 a, DlgItem *item)
{
    (void)a;
    if (msg != GMSG_NOTIFY)
        return 0;
    DlgTemplate *tpl = item->owner;
    char text[10];
    Dlg_Sprintf(text, "%ld", *item->value);
    if (Dlg_GetStringNumber(0, "Set Number", 10, text, text) == 0) {
        Dlg_Sscanf(text, "%ld", item->value);
        *item->value = *item->value > item->max ? item->max : (*item->value < item->min ? item->min : *item->value);
        if (tpl->callback != 0)
            tpl->result = tpl->callback(win->surface, &win->surfaceRect, ((intptr_t)item - (intptr_t)tpl->items) / (s32)sizeof(DlgItem));
        GuiWindow *bar = item->control;
        DLG_SEND(bar, GMSG_COMMAND, 0xf, *item->value - item->min, item->max - item->min, 0, 0);
        s32 pg = item->max - item->min + 1;
        DLG_SEND(bar, GMSG_COMMAND, 0x10, 1, pg > 10 ? 10 : pg, 0, 0);
        Win_Invalidate(item->control, 0, 0);
    }
    return 0;
}
RE_HOOK(0x005583C2, Dlg_RunSetNumberNotify);

// 00558c88: the list of Dlg_ChooseFromListEx (a label control with the record DlgListBox as cookie). Paint (0): a framed
// area with the visible rows (text from getText(index)), the selected row in the highlight colours. Mouse down (1):
// selects the row under the pointer. Returns 2 when handled.
s32 __cdecl Dlg_ListBoxNotify(GuiWindow *win, s32 msg, s32 a, DlgListBox *list, s32 x, s32 y)
{
    (void)a; (void)x;
    if (msg == GMSG_PAINT) {
        s32 off = 4;
        Bitmap_FillFrame(win->surface, &win->surfaceRect, win->surfaceRect.x, win->surfaceRect.y, win->surfaceRect.w,
                         win->surfaceRect.h, list->colors[3], list->colors[0], list->colors[0]);
        if (list->getText != 0) {
            for (s32 i = list->first; i < list->count && i < list->first + list->visible; i++) {
                if (i == list->selected)
                    Bitmap_FillRect(win->surface, &win->surfaceRect, win->surfaceRect.x + 2, win->surfaceRect.y + off + 2,
                                    win->surfaceRect.w, list->rowH, list->colors[2]);
                const char *text = list->getText(i);
                if (text != 0) {
                    if (i == list->selected)
                        g_svcText->DrawStringF(g_guiFont, win->surface, &win->surfaceRect, win->surfaceRect.x + 4,
                                               win->surfaceRect.y + off + 4, list->colors[7], list->colors[2], 0, 0, text);
                    else
                        g_svcText->DrawStringF(g_guiFont, win->surface, &win->surfaceRect, win->surfaceRect.x + 4,
                                               win->surfaceRect.y + off + 4, list->colors[4], list->colors[1], 0, 0, text);
                }
                off += list->rowH;
            }
        }
        return 2;
    }
    if (msg == GMSG_MOUSE_DOWN) {
        s32 row = (y - win->screenRect.y - 4) / list->rowH + list->first;
        if (row >= list->first && row < list->count && row < list->first + list->visible) {
            list->selected = row;
            Win_Invalidate(list->window, 0, 0);
            Win_Update(list->window, 0, 0);
        }
        return 2;
    }
    return 0;
}
RE_HOOK(0x00558C88, Dlg_ListBoxNotify);
