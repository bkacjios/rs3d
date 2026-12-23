// Libs/insane/source/window/win_create.c: control creation entry points of the GUI service table. Each builds the
// Win_Create flags from the control flags, creates a window with a control class proc and fills its class record
// (src/Libs/insane/source/window/window.h). Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW).
//
// The class procs and owner callbacks are stored by their ORIGINAL addresses (GUI_PROC_* below): that is what the
// original code stores, and the hooks redirect calls through them.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/dialog.h"
#include "Libs/insane/source/window/window.h"

#define GUI_PROC_LABEL ((GuiWinProc)RE_CODE(0x00565C1D))
#define GUI_PROC_FRAME ((GuiWinProc)RE_CODE(0x00564739))
#define GUI_PROC_BUTTON ((GuiWinProc)RE_CODE(0x00564E23))
#define GUI_PROC_PICTURE ((GuiWinProc)RE_CODE(0x00564A99))
#define GUI_PROC_DIALOG ((GuiWinProc)RE_CODE(0x00565F4F))
#define GUI_PROC_FIELD ((GuiWinProc)RE_CODE(0x005616B6))
#define GUI_PROC_CHOICE ((GuiWinProc)RE_CODE(0x00562486))
#define GUI_PROC_PALETTE ((GuiWinProc)RE_CODE(0x00563388))
#define GUI_PROC_RADIOGROUP ((GuiWinProc)RE_CODE(0x00563F3B))
#define GUI_NOTIFY_CHOICE_BUTTON ((GuiNotifyFn)RE_CODE(0x00562740))
#define GUI_NOTIFY_DIALOG_CLOSE ((GuiNotifyFn)RE_CODE(0x00566112))
#define GUI_PROC_SCROLLBAR ((GuiWinProc)RE_CODE(0x0055DC3A))
#define GUI_PROC_FILELIST ((GuiWinProc)RE_CODE(0x0055C2C4))
#define GUI_NOTIFY_FILELIST_SCROLL ((GuiNotifyFn)RE_CODE(0x0055D679))
#define GUI_NOTIFY_FILELIST_DRIVES ((GuiNotifyFn)RE_CODE(0x0055D6D2))
#define GUI_NOTIFY_FILELIST_GOTO ((GuiNotifyFn)RE_CODE(0x0055D7E0))
#define GUI_NOTIFY_FILELIST_FILTER ((GuiNotifyFn)RE_CODE(0x0055D8A4))

// Control flag bits and the window flag bits they turn into (the same mapping in every Win_Create* function).
static inline __attribute__((always_inline)) u32 Win_MapControlFlags(GuiWindow *parent, u32 f)
{
    u32 r = parent != 0 ? GWF_IN_PARENT : 0;
    r |= (f & 0x4000) ? GWF_IN_CLIENT : 0;
    r |= (f & 0x40) ? GWF_X_PERCENT : 0;
    r |= (f & 0x80) ? GWF_Y_PERCENT : 0;
    r |= (f & 0x100) ? GWF_W_PERCENT : 0;
    r |= (f & 0x200) ? GWF_H_PERCENT : 0;
    r |= (f & 0x400) ? GWF_W_ADD_PARENT : 0;
    r |= (f & 0x800) ? GWF_H_ADD_PARENT : 0;
    r |= (f & 0x1000) ? GWF_X_FROM_RIGHT : 0;
    r |= (f & 0x2000) ? GWF_Y_FROM_BOTTOM : 0;
    return r;
}

// 00565ad0: label control (record 0x10 bytes, class proc 00565c1d).
s32 __cdecl Win_CreateLabel(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                            intptr_t cookie, u32 flags)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_LABEL, 0, Win_MapControlFlags(parent, flags), 0, sizeof(GuiLabelCtl));
    if (r != 0)
        return r;
    GuiLabelCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->kind = kind;
    ctl->cookie = cookie;
    return 0;
}
RE_HOOK(0x00565AD0, Win_CreateLabel);

// 005645c0: frame control (record 0x24 bytes, class proc 00564739), window flag GWF_BACK always set. The owner
// callback and cookie arguments are not stored (the frame proc reads the callback at +4, which stays 0).
s32 __cdecl Win_CreateFrame(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                            intptr_t cookie, u32 flags, const GuiColors *colors, s32 lightIdx, s32 midIdx, s32 darkIdx)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_FRAME, 0, Win_MapControlFlags(parent, flags) | GWF_BACK, 0, sizeof(GuiFrameCtl));
    if (r != 0)
        return r;
    GuiFrameCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->flags = flags;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ctl->lightIdx = lightIdx;
    ctl->midIdx = midIdx;
    ctl->darkIdx = darkIdx;
    return 0;
}
RE_HOOK(0x005645C0, Win_CreateFrame);

// 00564ca0: button control (record 0x28 bytes, class proc 00564e23). `text` / `key` go through Win_ButtonSetText.
s32 __cdecl Win_CreateButton(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                             intptr_t cookie, u32 flags, const GuiColors *colors, const char *text, s32 key)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_BUTTON, 0, Win_MapControlFlags(parent, flags), 0, sizeof(GuiButtonCtl));
    if (r != 0)
        return r;
    GuiButtonCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->cookie = cookie;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    Win_ButtonSetText(win, ctl, text, key);
    return 0;
}
RE_HOOK(0x00564CA0, Win_CreateButton);

// 00563c10: radio group (record 0x58 bytes, class proc 00563f3b): `count` rows; `selected` is clamped to count - 1
// first, then to 0 from below (a count of 0 gives -1). The row layout is the one Win_RadioGroupProc recomputes on
// reshape; the title height comes from the TEXT service (0 without a title).
s32 __cdecl Win_CreateRadioGroup(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                                 intptr_t cookie, u32 flags, const GuiColors *colors, const char *title, s32 v28,
                                 const char **items, s32 count, intptr_t v24, s32 selected)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_RADIOGROUP, 0, Win_MapControlFlags(parent, flags), 0, sizeof(GuiRadioGroupCtl));
    if (r != 0)
        return r;
    GuiRadioGroupCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->cookie = cookie;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ctl->title = title;
    ctl->v24 = v24;
    ctl->v28 = v28;
    ctl->items = items;
    ctl->selected = selected > count - 1 ? count - 1 : (selected < 0 ? 0 : selected);
    ctl->count = count;
    w = win->surfaceRect.w;
    h = win->surfaceRect.h;
    ctl->titleH = 0;
    if (title != 0)
        ctl->titleH = g_svcText->GetHeight(g_guiFont, ctl->title);
    s32 pad = (g_guiRoot->screenRect.w * 8) / 0x140;
    if (pad < 0x10)
        pad = 0x10;
    ctl->headerH = ctl->titleH > pad ? ctl->titleH : pad;
    ctl->rowH = (h - ctl->headerH - 10) / ctl->count;
    ctl->boxX = 5;
    ctl->boxY = ctl->headerH + 5;
    ctl->boxH = ctl->rowH - 1;
    ctl->boxW = ctl->boxH;
    ctl->frameX = 2;
    ctl->frameY = ctl->headerH + 3;
    ctl->frameH = ctl->rowH * ctl->count + 3;
    ctl->frameW = w - 4;
    return 0;
}
RE_HOOK(0x00563C10, Win_CreateRadioGroup);

// 00563130: colour grid (record 0x134 bytes, class proc 00563388). `marks` is the flag array (NULL = the record's own
// array, addressed so that colour n is at inlineMarks[n]: the pointer is inlineMarks + first, and the paint indexes
// it with n - first). The cell size and position are those of Win_PaletteProc's reshape, except that the cell size
// is not raised to 1 here.
s32 __cdecl Win_CreatePalette(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                              intptr_t cookie, u32 flags, const GuiColors *colors, s32 first, s32 count, s32 maxMarked, u8 *marks)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_PALETTE, 0, Win_MapControlFlags(parent, flags), 0, sizeof(GuiPaletteCtl));
    if (r != 0)
        return r;
    GuiPaletteCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->cookie = cookie;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ctl->marks = marks != 0 ? marks : ctl->inlineMarks + first;
    ctl->first = first;
    ctl->count = count;
    ctl->maxMarked = maxMarked;
    x = win->surfaceRect.x;
    y = win->surfaceRect.y;
    w = win->surfaceRect.w;
    h = win->surfaceRect.h;
    ctl->cellW = (w - 8) / 16;
    ctl->cellH = (h - 8) / 16;
    ctl->gridX = x + (w - ctl->cellW * 16) / 2;
    ctl->gridY = y + (h - ctl->cellH * 16) / 2;
    return 0;
}
RE_HOOK(0x00563130, Win_CreatePalette);

// 005648d0: picture control (record 0x2c bytes, class proc 00564a99). Size comes from the TEXT service on `text`
// unless textFlags bit 4 is set; textFlags bit 1 centres on x, bit 2 right-aligns on x. The rectangle goes through
// Win_ResolveRect with only the five relative-position flags mapped. Quirk kept: the window itself gets only the
// "has parent" flag, the control flags go to the record only.
s32 __cdecl Win_CreatePicture(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                              intptr_t cookie, u32 flags, const GuiColors *colors, const char *text, s32 fgIdx, s32 bgIdx,
                              u32 textFlags)
{
    u32 wflags = parent != 0 ? GWF_IN_PARENT : 0;
    s32 ox = x, oy = y;
    if ((textFlags & 4) == 0) {
        w = g_svcText->GetWidth(g_guiFont, text);
        h = g_svcText->GetHeight(g_guiFont, text);
    }
    u32 rf = ((flags & 0x4000) ? GWF_IN_CLIENT : 0) | ((flags & 0x40) ? GWF_X_PERCENT : 0) |
             ((flags & 0x80) ? GWF_Y_PERCENT : 0) | ((flags & 0x1000) ? GWF_X_FROM_RIGHT : 0) |
             ((flags & 0x2000) ? GWF_Y_FROM_BOTTOM : 0);
    Win_ResolveRect(&x, &y, &w, &h, parent, rf);
    if ((textFlags & 1) != 0)
        x -= w / 2;
    else if ((textFlags & 2) != 0)
        x -= w;
    GuiWindow *win;
    s32 ret = Win_Create(&win, parent, x, y, w, h, GUI_PROC_PICTURE, 0, wflags, 0, sizeof(GuiPictureCtl));
    if (ret == 0) {
        GuiPictureCtl *ctl = win->classData;
        if (out != 0)
            *out = win;
        ctl->flags = flags;
        ctl->kind = kind;
        ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
        ctl->text = text;
        ctl->fgIdx = fgIdx;
        ctl->bgIdx = bgIdx;
        ctl->textFlags = textFlags;
        ctl->x0 = ox;
        ctl->y0 = oy;
    }
    return ret;
}
RE_HOOK(0x005648D0, Win_CreatePicture);

// 005614d0: text field (record userSize + 0x28 bytes, class proc 005616b6): `str` is copied to the text at +0x24, the
// capacity is `userSize` characters. With control flag 1 the field takes the focus (and starts with everything
// selected unless it is empty).
s32 __cdecl Win_CreateField(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                            intptr_t cookie, u32 flags, const GuiColors *colors, const char *str, s32 userSize)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_FIELD, 0, Win_MapControlFlags(parent, flags), 0, userSize + sizeof(GuiFieldCtl) + 4);
    if (r != 0)
        return r;
    GuiFieldCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->cookie = cookie;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ctl->textX = win->surfaceRect.x + 5;
    ctl->maxLen = userSize;
    ctl->caret = -1;
    if (str != 0)
        strcpy(ctl->text, str);
    if ((flags & 1) != 0) {
        ctl->caret = (s8)ctl->text[0] != 0 ? -1 : 0;
        Win_ActivatePrevious(win);
    }
    return 0;
}
RE_HOOK(0x005614D0, Win_CreateField);

// 00565c70: dialog window (record 0x30 bytes, class proc 00565f4f). `bitmap` is the window's bitmap argument and, when
// set, flag 1 (GWF_SURFACE_GIVEN). Margins 4+2; flag 0x80000 adds a close button.
s32 __cdecl Win_CreateDialog(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                             intptr_t cookie, u32 flags, const GuiColors *colors, InsaneBitmap *bitmap, const char *title)
{
    u32 wf = bitmap != 0 ? GWF_SURFACE_GIVEN : 0;
    wf |= (flags & 0x4000) ? GWF_IN_CLIENT : 0;
    wf |= (flags & 8) ? GWF_CAPTURE : 0;
    wf |= (flags & 0x40) ? GWF_X_PERCENT : 0;
    wf |= (flags & 0x80) ? GWF_Y_PERCENT : 0;
    wf |= (flags & 0x100) ? GWF_W_PERCENT : 0;
    wf |= (flags & 0x200) ? GWF_H_PERCENT : 0;
    wf |= (flags & 0x400) ? GWF_W_ADD_PARENT : 0;
    wf |= (flags & 0x800) ? GWF_H_ADD_PARENT : 0;
    wf |= (flags & 0x1000) ? GWF_X_FROM_RIGHT : 0;
    wf |= (flags & 0x2000) ? GWF_Y_FROM_BOTTOM : 0;
    wf |= (flags & 0x40000) ? GWF_BACK : 0;
    GuiWindow *win;
    s32 ret = Win_Create(&win, parent, x, y, w, h, GUI_PROC_DIALOG, 0, wf, bitmap, sizeof(GuiDialogCtl));
    if (ret != 0)
        return ret;
    GuiDialogCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->cookie = cookie;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ctl->title = title;
    ctl->titleBarH = g_guiFontH + 8;
    if (title != 0) {
        s32 base = g_guiFontH + 8;
        ctl->titleTextH = g_svcText->GetHeight(g_guiFont, ctl->title);
        s32 v;
        if (base > ctl->titleTextH) {
            v = g_guiFontH + 8;
        } else {
            ctl->titleTextH = g_svcText->GetHeight(g_guiFont, ctl->title);
            v = ctl->titleTextH;
        }
        ctl->titleBarH = v + 5;
    }
    ctl->borderBottom = 4;
    ctl->borderLeft = 4;
    ctl->borderRight = 4;
    Win_SetMargins(win, ctl->titleBarH + 2, ctl->borderBottom + 2, ctl->borderLeft + 2, ctl->borderRight + 2);
    if ((flags & 1) != 0)
        Win_ActivatePrevious(win);
    if ((flags & 0x80000) != 0)
        Win_CreateButton(&ctl->closeButton, GCK_PUSH_BUTTON, win, -6, 5, ctl->titleBarH - 9, ctl->titleBarH - 9,
                         GUI_NOTIFY_DIALOG_CLOSE, (intptr_t)win, 0x1010, colors, (const char *)RE_ADDR(0x006D00FC), 0);
    return ret;
}
RE_HOOK(0x00565C70, Win_CreateDialog);

// 00562160: choice control (record 0x30 bytes, class proc 00562486), created with `extra` as the window's user data.
// `items` is an array of `count` strings, `keys` the optional hotkeys; the record keeps the tallest label + 4 (at least
// 10 scaled pixels) as the row height of the popup and creates one button (kind 0x14, owner callback 00562740, the
// choice as cookie) next to it: for kind 0x1f flags 0x1002 and a width computed from the button text, else 0xc00 with
// size 0 (the layout does it). The button gets `buttonText` and `buttonKey`.
s32 __cdecl Win_CreateChoice(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                             intptr_t cookie, u32 flags, const GuiColors *colors, const char *buttonText, s32 buttonKey,
                             const char **items, s32 count, const s32 *keys)
{
    u32 wf = Win_MapControlFlags(parent, flags) | ((flags & 8) ? GWF_CAPTURE : 0);
    GuiWindow *win;
    s32 ret = Win_Create(&win, parent, x, y, w, h, GUI_PROC_CHOICE, cookie, wf, 0, sizeof(GuiChoiceCtl));
    if (ret != 0)
        return ret;
    GuiChoiceCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->cookie = cookie;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ctl->selected = -1;
    ctl->items = items;
    ctl->count = count;
    ctl->keys = keys;
    ctl->itemH = (g_guiRoot->screenRect.w * 8) / 0x140 < 10 ? 10 : (g_guiRoot->screenRect.w * 8) / 0x140;
    for (s32 i = 0; i < ctl->count; i++) {
        s32 t = g_svcText->GetHeight(g_guiFont, ctl->items[i]) + 4;
        if (t > ctl->itemH)
            ctl->itemH = t;
    }
    w = win->surfaceRect.w;
    h = win->surfaceRect.h;
    if (kind == GCK_SCROLL_TEXT) {
        s32 t = g_svcText->GetWidth(g_guiFont, buttonText) + 3;
        s32 bw = t > w ? w : (t < h ? h : t);
        ctl->buttonW = bw;
        return Win_CreateButton(&ctl->button, GCK_PUSH_BUTTON, win, 0, 0, bw, h, GUI_NOTIFY_CHOICE_BUTTON, (intptr_t)win, 0x1002,
                                colors, buttonText, buttonKey);
    }
    return Win_CreateButton(&ctl->button, GCK_PUSH_BUTTON, win, 0, 0, 0, 0, GUI_NOTIFY_CHOICE_BUTTON, (intptr_t)win, 0xc00, colors,
                            buttonText, buttonKey);
}
RE_HOOK(0x00562160, Win_CreateChoice);

// 0055da60 (GUI +0x6c, was Dlg_Slot27): scroll bar control, record DlgScrollCtl (0x74 bytes), class proc 0055dc3a.
// kind 0x28 horizontal / 0x29 vertical; `value` is clamped into 0 .. max (a value above max wins over a negative max);
// the thumb is track * pageNum / pageDen long; an arrow click changes the value by `step`.
s32 __cdecl Win_CreateScrollBar(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                                intptr_t cookie, u32 flags, const GuiColors *colors, s32 value, s32 max, s32 pageNum, s32 pageDen,
                                s32 step)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_SCROLLBAR, 0, Win_MapControlFlags(parent, flags), 0, sizeof(DlgScrollCtl));
    if (r != 0)
        return r;
    DlgScrollCtl *ctl = win->classData;
    if (out != 0)
        *out = win;
    ctl->notify = notify;
    ctl->flags = flags;
    ctl->cookie = cookie;
    ctl->kind = kind;
    ctl->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ctl->value = value > max ? max : (value < 0 ? 0 : value);
    ctl->range = max;
    ctl->pageNum = pageNum;
    ctl->pageDen = pageDen;
    ctl->step = step;
    ctl->thumbPressed = 0;
    ctl->arrow1Pressed = 0;
    ctl->arrow2Pressed = 0;
    return 0;
}
RE_HOOK(0x0055DA60, Win_CreateScrollBar);

// 0055ba90 (GUI +0x70, was Dlg_FileRequester): file list control, record DlgFileList (0x8144 bytes), class proc 0055c2c4,
// kind 0x46 in the file dialog. `filter` = patterns for the file names. The window holds a vertical scroll bar, the buttons
// "Drives" and "Goto..." and a filter choice in a row below the grid; the grid size follows from the window size and the
// size of the font (cell = 18 characters wide).
s32 __cdecl Win_CreateFileList(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify,
                               intptr_t cookie, u32 flags, const GuiColors *colors, DlgFileFilter *filter)
{
    GuiWindow *win;
    s32 r = Win_Create(&win, parent, x, y, w, h, GUI_PROC_FILELIST, 0, Win_MapControlFlags(parent, flags), 0, sizeof(DlgFileList));
    if (r != 0)
        return r;
    DlgFileList *l = win->classData;
    if (out != 0)
        *out = win;
    l->notify = notify;
    l->flags = flags;
    l->cookie = cookie;
    l->kind = kind;
    l->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    l->filter = filter;
    l->cellH = g_guiFontH;
    l->cellW = g_guiFontW * 0x12;
    s32 m = (g_guiRoot->screenRect.w * 8) / 0x140;
    s32 m16 = m < 0x10 ? 0x10 : m, m10 = m < 0xa ? 0xa : m;
    l->gridW = win->surfaceRect.w - m16 - 12;
    l->gridH = win->surfaceRect.h - (m10 + m16 + 2) - 8;
    l->cols = l->gridW / l->cellW;
    l->rows = l->gridH / l->cellH;
    if (l->rows < 1)
        l->rows = 1;
    if (l->cols < 1)
        l->cols = 1;
    Win_CreateScrollBar(&l->vscroll, 0x29, win, -2, m10 + m16 + 2, m16, -(m10 + m16 + 2) - 2, GUI_NOTIFY_FILELIST_SCROLL,
                        (intptr_t)win, 0x1800, colors, 0, 0x64, 0xa, 0x64, 1);
    Win_CreateButton(&l->drivesButton, GCK_PUSH_BUTTON, win, 0, m10, 0x14d, m16, GUI_NOTIFY_FILELIST_DRIVES, (intptr_t)win, 0x140,
                     colors, "Drives", 0x4064);
    Win_CreateButton(&l->gotoButton, GCK_PUSH_BUTTON, win, 0x14e, m10, 0x14d, m16, GUI_NOTIFY_FILELIST_GOTO, (intptr_t)win, 0x140,
                     colors, "Goto...", 0x4067);
    Win_CreateChoice(&l->filterChoice, GCK_SCROLL_TEXT, win, 0x29b, m10, 0x14d, m16, GUI_NOTIFY_FILELIST_FILTER, (intptr_t)win,
                     0x140, colors, "\x1c", 0x4066, filter->patterns, filter->count, 0);
    GuiWindow *choice = l->filterChoice;
    if (choice->proc != 0)
        choice->proc(choice, GMSG_COMMAND, 0x14, 0, filter->selected, 0, 0, 0);
    g_svcDirectory->GetCwd(l->path, 0xc7);
    l->started = 0;
    return 0;
}
RE_HOOK(0x0055BA90, Win_CreateFileList);
