// Libs/insane/source/window/win_radio.c: the radio button group control ("edit" in the GUI service table, created by
// Win_CreateRadioGroup): a title, a frame and `count` rows, each a round-ish bevelled box with a label; the selected
// row has its box filled. Decompiled from ROGUE SQUADRON.EXE v1.0. Record: GuiRadioGroupCtl (src/Libs/insane/source/window/window.h).
#include "re/hook.h"
#include "Libs/insane/source/window/window.h"

// 0056416d: paints the group. The button boxes are drawn with three nested bevels, inset by 0, 1 or 2 pixels
// (`inset`) depending on how big the box is (> 12: 2, > 8: 1). Control flag 2 leaves out the frame and draws the labels
// in another colour. The title is drawn even when it is NULL (the text service is called with it).
static void __cdecl Win_RadioGroupPaint(GuiWindow *win, GuiRadioGroupCtl *ctl, InsaneRect *clip, u32 unused)
{
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    const u8 *c = ctl->colors->c;
    s32 inset;
    if (ctl->boxW > 12 && ctl->boxH > 12)
        inset = 2;
    else
        inset = (ctl->boxW > 8 && ctl->boxH > 8) ? 1 : 0;
    if (!(ctl->flags & 2)) {
        Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
        Bitmap_FillFrame(bm, clip, x + ctl->frameX, y + ctl->frameY, ctl->frameW, ctl->frameH, c[3], c[2], c[0]);
    }
    for (s32 i = 0; i < ctl->count; i++) {
        Bitmap_FillFrame(bm, clip, x + ctl->boxX + inset, y + ctl->boxY + inset + ctl->rowH * i,
                         ctl->boxW - inset - inset, ctl->boxH - inset - inset, c[0], c[1], c[3]);
        Bitmap_FillFrame(bm, clip, x + ctl->boxX + inset + inset, y + ctl->boxY + inset + inset + ctl->rowH * i,
                         ctl->boxW - inset * 4, ctl->boxH - inset * 4, c[3], c[ctl->selected == i ? 3 : 1], c[0]);
        g_svcText->DrawString(g_guiFont, bm, clip, x + ctl->boxX + ctl->boxW + 4,
                              y + ctl->boxY + ctl->boxH / 2 + ctl->rowH * i - g_guiFontH / 2, c[4],
                              c[(ctl->flags & 2) ? 1 : 2], 0, 0, ctl->items[i]);
    }
    g_svcText->DrawString(g_guiFont, bm, clip, x + 5, y + (ctl->headerH - ctl->titleH) / 2 + 2, c[4], c[1], 0, 0,
                          ctl->title);
}
RE_HOOK(0x0056416D, Win_RadioGroupPaint);

// 005644be: mouse down: the row whose box is under (x, y) (coordinates relative to the window) becomes the
// selection; repaints and tells the owner: notify(win, 5, 4, cookie, selected).
static void __cdecl Win_RadioGroupClick(GuiWindow *win, GuiRadioGroupCtl *ctl, s32 x, s32 y, s32 buttons, s32 prev)
{
    x -= win->screenRect.x;
    y -= win->screenRect.y;
    for (s32 i = 0; i < ctl->count; i++) {
        if (x >= ctl->boxX && x < ctl->boxX + ctl->boxW && y - i * ctl->rowH >= ctl->boxY &&
            y - i * ctl->rowH < ctl->boxY + ctl->boxH) {
            ctl->selected = i;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
            if (ctl->notify != 0)
                ctl->notify(win, GMSG_NOTIFY, 4, ctl->cookie, ctl->selected, 0, 0, 0);
            break;
        }
    }
}
RE_HOOK(0x005644BE, Win_RadioGroupClick);

// 00563f3b: class proc of the radio group. Message 4 (reshape) recomputes the row layout for the new rectangle p2
// (the same as Win_CreateRadioGroup; returns the owner callback's value, not 2); message 0xb code 0x15 sets the selection (p1) and the row count (p2).
s32 __cdecl Win_RadioGroupProc(GuiWindow *win, s32 msg, s32 a, intptr_t user, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4)
{
    GuiRadioGroupCtl *ctl = win->classData;
    s32 res = 0;
    if (GuiCtl_Prehook(win, ctl->notify, ctl->cookie, msg, a, p1, p2, p3, p4, &res))
        return 1;
    switch (msg) {
    case GMSG_PAINT:
        Win_RadioGroupPaint(win, ctl, (InsaneRect *)p1, p2);
        if ((ctl->flags & 0x10) != 0 && ctl->notify != 0)
            ctl->notify(win, GMSG_PAINTED, a, ctl->cookie, p1, p2, p3, p4);
        return 2;
    case GMSG_RESHAPE: {
        const InsaneRect *r = (const InsaneRect *)p2;
        s32 w = r->w, h = r->h;
        ctl->rowH = (h - ctl->headerH - 10) / ctl->count;
        ctl->boxX = 5;
        ctl->boxY = ctl->headerH + 5;
        ctl->boxH = ctl->rowH - 1;
        ctl->boxW = ctl->boxH;
        ctl->frameX = 2;
        ctl->frameY = ctl->headerH + 3;
        ctl->frameH = ctl->rowH * ctl->count + 3;
        ctl->frameW = w - 4;
        return res;
    }
    case GMSG_MOUSE_DOWN:
        Win_RadioGroupClick(win, ctl, p1, p2, p3, p4);
        return 2;
    case GMSG_COMMAND:
        if (a != 0x15)
            return 1;
        ctl->selected = p1;
        ctl->count = p2;
        Win_Invalidate(win, 0, 0);
        Win_Update(win, 0, 0);
        return 1;
    default:
        return res;
    }
}
RE_HOOK(0x00563F3B, Win_RadioGroupProc);
