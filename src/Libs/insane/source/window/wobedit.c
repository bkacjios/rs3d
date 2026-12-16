// Libs/insane/source/window/wobedit.c (F:\btm\INSANE\source\WINDOW\Wob_edit.c): the multi-line text editor
// control of the GUI module. The editor state `ed` (reached through window +0x4c) holds, among others:
//   +0x04 event callback, +0x0c parent, +0x10 id, +0x14 scroll bar window, +0x1c max rows, +0x20 used rows,
//   +0x24 visible columns, +0x28 visible rows, +0x2c / +0x30 scroll x / y, +0x34 / +0x38 cursor relative to the
//   view, +0x3c / +0x40 selection anchor (absolute), +0x5c text rows of 256 bytes each.
// The clipboard is a pair of globals: 0x72b538 rows (256 bytes each) and 0x72b53c row count.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/window/dialog.h"
#include "Libs/insane/source/window/bitdraw.h"

#define F(p, off) (*(s32 *)((u8 *)(p) + (off)))
#define ROW(ed, x, y) ((char *)(ed) + 0x5c + ((y) << 8) + (x))

RE_FUNC(0x00566EE7, void, __cdecl, Win_Invalidate_w, (void *win, void *rect, s32 flag));
RE_FUNC(0x00567119, void, __cdecl, Win_Update_w, (void *win, void *clip, s32 flag));
RE_FUNC(0x0055A1F0, s32, __cdecl, Dlg_Slot30_w,
        (void *parent, const char *title, s32 a, const char *label, s32 *value, s32 lo, s32 hi));
s32 __cdecl WobEdit_StrLen(const char *s);
void __cdecl WobEdit_PadRow(u8 *ed, s32 n, s32 row);

typedef struct WobMemSvc {
    void *(*Alloc)(u32 size, const char *file, s32 line);
    void (*Free)(void *p, const char *file, s32 line);
} WobMemSvc;
#define g_wobMem RE_GLOBAL(0x0072B54C, WobMemSvc *)
#define g_clipRows RE_GLOBAL(0x0072B538, char *)
#define g_clipCount RE_GLOBAL(0x0072B53C, s32)

// 00560b45: scrolls the view so the cursor (col, row) is visible, then recomputes the cursor position.
void __cdecl WobEdit_ScrollToCursor(u8 *ed, s32 col, s32 row)
{
    if (F(ed, 0x30) > row - 1)
        F(ed, 0x30) = row - 1;
    else if (F(ed, 0x30) < row + 1 - F(ed, 0x28))
        F(ed, 0x30) = row + 1 - F(ed, 0x28);
    if (F(ed, 0x2c) > col - 1)
        F(ed, 0x2c) = col - 1;
    else if (F(ed, 0x2c) < col + 1 - F(ed, 0x24))
        F(ed, 0x2c) = col + 1 - F(ed, 0x24);
    if (F(ed, 0x2c) < 0)
        F(ed, 0x2c) = 0;
    if (F(ed, 0x30) < 0)
        F(ed, 0x30) = 0;
    F(ed, 0x34) = col - F(ed, 0x2c);
    F(ed, 0x38) = row - F(ed, 0x30);
    F(ed, 0x3c) = F(ed, 0x34) + F(ed, 0x2c);
    F(ed, 0x40) = F(ed, 0x38) + F(ed, 0x30);
}
RE_HOOK(0x00560B45, WobEdit_ScrollToCursor);

// 005611e1: updates the two range controls of the scroll bar window (vertical, then horizontal).
void __cdecl WobEdit_UpdateScrollBars(void *win, u8 *ed)
{
    s32 rows = F(ed, 0x20) > F(ed, 0x30) + F(ed, 0x28) ? F(ed, 0x20) : F(ed, 0x30) + F(ed, 0x28);
    u8 *bar = *(u8 **)(ed + 0x14);
    typedef s32(__cdecl * BarFn)(void *, s32, s32, s32, s32, s32, s32, s32);
    BarFn fn = *(BarFn *)(bar + 0x50);
    if (fn) {
        s32 v = rows - F(ed, 0x28);
        fn(bar, 0xB, 0xF, 0, F(ed, 0x30), v < 0 ? 0 : v, 0, 0);
    }
    fn = *(BarFn *)(bar + 0x50);
    if (fn)
        fn(bar, 0xB, 0x10, 0, F(ed, 0x28), rows > F(ed, 0x28) ? rows : F(ed, 0x28), 0, 0);
}
RE_HOOK(0x005611E1, WobEdit_UpdateScrollBars);

// 005610e5: opens `n` blank rows at `row` (shifting the rows below down). Returns -1 if they do not fit.
s32 __cdecl WobEdit_InsertRows(u8 *ed, s32 row, s32 n)
{
    if (row >= F(ed, 0x20) && row < F(ed, 0x1c)) {
        while (F(ed, 0x20) <= row && F(ed, 0x20) < F(ed, 0x1c)) {
            *ROW(ed, 0, F(ed, 0x20)) = 0;
            F(ed, 0x20)++;
        }
    }
    if (F(ed, 0x20) + n > F(ed, 0x1c))
        return -1;
    memmove(ROW(ed, 0, row + n), ROW(ed, 0, row), (F(ed, 0x20) - row) << 8);
    F(ed, 0x20) += n;
    return 0;
}
RE_HOOK(0x005610E5, WobEdit_InsertRows);

// 00560aa0: pastes the clipboard rows at the cursor row.
void __cdecl WobEdit_Paste(u8 *ed)
{
    if (g_clipCount == 0 || g_clipRows == 0)
        return;
    if (WobEdit_InsertRows(ed, F(ed, 0x30) + F(ed, 0x38), g_clipCount) != 0)
        return;
    memcpy(ROW(ed, 0, F(ed, 0x38) + F(ed, 0x30)), g_clipRows, g_clipCount << 8);
    WobEdit_ScrollToCursor(ed, F(ed, 0x2c) + F(ed, 0x34), F(ed, 0x30) + F(ed, 0x38) + g_clipCount);
}
RE_HOOK(0x00560AA0, WobEdit_Paste);

// 00560c36: copy and/or cut the selection (anchor 0x3c/0x40 .. cursor). extend: an empty selection means
// the whole current line.
void __cdecl WobEdit_CopyCut(u8 *ed, s32 copy, s32 cut, s32 extend)
{
    s32 x1, y1, x2, y2;
    s32 curX = F(ed, 0x34) + F(ed, 0x2c);
    s32 curY = F(ed, 0x38) + F(ed, 0x30);
    if (F(ed, 0x40) < curY) {
        x1 = F(ed, 0x3c);
        y1 = F(ed, 0x40);
        x2 = curX;
        y2 = curY;
    } else if (F(ed, 0x40) > curY) {
        x2 = F(ed, 0x3c);
        y2 = F(ed, 0x40);
        x1 = curX;
        y1 = curY;
    } else {
        x1 = curX < F(ed, 0x3c) ? curX : F(ed, 0x3c);
        x2 = curX > F(ed, 0x3c) ? curX : F(ed, 0x3c);
        y1 = F(ed, 0x40);
        y2 = y1;
    }
    if (extend && x1 == x2 && y1 == y2) {
        x1 = 0;
        x2 = 0;
        y2++;
    }
    if (x2 > WobEdit_StrLen(ROW(ed, 0, y2))) {
        x2 = 0;
        y2++;
    }
    if (y2 >= F(ed, 0x20)) {
        y2 = F(ed, 0x20) - 1;
        x2 = WobEdit_StrLen(ROW(ed, 0, y2));
    }
    WobEdit_PadRow(ed, x1, y1);
    char *p1 = ROW(ed, x1, y1);
    char *p2 = ROW(ed, x2, y2);
    if (!((u32)p2 > (u32)p1 && strlen(p1) + strlen(p2) < 0x100))
        return;
    if (copy) {
        if (g_clipRows != 0) {
            if (g_clipRows != 0)
                g_wobMem->Free(g_clipRows, (const char *)RE_ADDR(0x0063AA54), 0x3E2);
            g_clipRows = 0;
        }
        g_clipRows = g_wobMem->Alloc((y2 - y1 + 1) << 8, (const char *)RE_ADDR(0x0063AA7C), 0x3E4);
        if (g_clipRows != 0) {
            memset(g_clipRows, 0, (y2 - y1 + 1) << 8);
            g_clipCount = (y2 - y1) + (x2 != 0);
            if (y1 == y2) {
                strncpy(g_clipRows, p1, p2 - p1);
                g_clipRows[p2 - p1] = 0;
            } else {
                strcpy(g_clipRows, ROW(ed, x1, y1));
                for (s32 i = 1; i <= y2 - y1; i++)
                    strcpy(g_clipRows + (i << 8), ROW(ed, 0, y1 + i));
                g_clipRows[(u32)p2 + ((y2 - y1) << 8) - (u32)ROW(ed, 0, y2)] = 0;
            }
        }
    }
    if (cut) {
        // the original CRT strcpy (copies forwards, the regions overlap: glibc's strcpy would not give the same bytes)
        Dlg_Strcpy(p1, p2);
        if (y2 > y1) {
            memmove(ROW(ed, 0, y1 + 1), ROW(ed, 0, y2 + 1), (F(ed, 0x20) - y2 - 1) << 8);
            F(ed, 0x20) -= y2 - y1;
        }
        WobEdit_ScrollToCursor(ed, x1, y1);
    }
}
RE_HOOK(0x00560C36, WobEdit_CopyCut);

// 005612dd: scroll bar event callback (msg 5): stores the new top row and refreshes.
s32 __cdecl WobEdit_ScrollBarProc(void *win, s32 msg, s32 code, u8 *bar, s32 value)
{
    if (msg != 5)
        return 2;
    u8 *ed = *(u8 **)(bar + 0x4c);
    s32 moved = !(F(ed, 0x3c) == F(ed, 0x34) + F(ed, 0x2c) && F(ed, 0x40) == F(ed, 0x38) + F(ed, 0x30));
    F(ed, 0x30) = value;
    if (!moved)
        F(ed, 0x40) = F(ed, 0x38) + F(ed, 0x30);
    if (code != 7)
        WobEdit_UpdateScrollBars(bar, *(u8 **)(bar + 0x4c));
    Win_Invalidate_w(bar, 0, 0);
    Win_Update_w(bar, 0, 0);
    return 1;
}
RE_HOOK(0x005612DD, WobEdit_ScrollBarProc);

// 0056139e: editor command callback (msg 5): 0 copy+cut, 1 copy, 2 paste, 4 goto line.
s32 __cdecl WobEdit_CommandProc(void *win, s32 msg, s32 unused, u8 *bar, s32 cmd)
{
    u8 *ed = *(u8 **)(bar + 0x4c);
    if (msg != 5)
        return 2;
    switch (cmd) {
    case 0:
        WobEdit_CopyCut(ed, 1, 1, 1);
        break;
    case 1:
        WobEdit_CopyCut(ed, 1, 0, 1);
        break;
    case 2:
        WobEdit_Paste(ed);
        break;
    case 4: {
        s32 line = F(ed, 0x38) + F(ed, 0x30) + 1;
        if (Dlg_Slot30_w(*(void **)(ed + 0xC), "Goto Line...", 1, "Line", &line, 1, F(ed, 0x20)) == 0)
            WobEdit_ScrollToCursor(ed, 0, line - 1);
        break;
    }
    }
    Win_Invalidate_w(bar, 0, 0);
    Win_Update_w(bar, 0, 0);
    typedef s32(__cdecl * EdCb)(void *, s32, s32, s32, s32, s32, s32, s32);
    if (*(EdCb *)(ed + 4))
        (*(EdCb *)(ed + 4))(bar, 8, 0xD, F(ed, 0x10), 0, 0, 0, 0);
    return 1;
}
RE_HOOK(0x0056139E, WobEdit_CommandProc);

// ======================= the control itself (WobEditCtl, src/Libs/insane/source/window/dialog.h) =======================

// Bitmap_OutlineRect (005b8f90, Libs/insane/source/window/bitdraw.h): XOR outline of a rectangle (the cursor when it is past the end of a line)
RE_FUNC(0x005A2850, void *, __cdecl, WobEdit_Memmove, (void *dst, const void *src, u32 n));
RE_FUNC(0x00550B60, void, __cdecl, WobEdit_MemSet, (void *dst, u8 value, u32 n));
RE_FUNC(0x0059EC20, char *, __cdecl, WobEdit_Strcat, (char *dst, const char *src));

// The three keys that decide Home / End: the previous two key codes the editor handled (shared by every editor)
#define g_wobKeyPrev RE_GLOBAL(0x006D00E8, s32)
#define g_wobKeyPrev2 RE_GLOBAL(0x006D00EC, s32)
#define g_wobKeyRepeat RE_GLOBAL(0x006D00F0, s32) // counts keys that were already waiting: only every 4th one repaints

static inline s32 WobEdit_Unit(s32 min)
{
    s32 m = (g_guiRoot->screenRect.w * 8) / 0x140;
    return m < min ? min : m;
}

// 0055eb00 (GUI +0x68): creates the editor: a window with the record, a vertical scroll bar at the right edge and an
// "Edit" menu button (Cut / Copy / Paste / Goto, items at 0063a988, keys at 0063a9a0) in the top left corner. `text`
// (CR LF or LF separated, may be NULL) fills the rows, at most `maxRows` rows of 255 characters (more characters of a
// line are dropped; CR is skipped). The rows are only cleared when there is text. Returns 0 or the Win_Create error.
s32 __cdecl Dlg_TextEditor(GuiWindow **out, s32 kind, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiNotifyFn notify, s32 cookie,
                           u32 flags, const GuiColors *colors, const char *text, s32 maxRows)
{
    GuiWindow *win;
    u32 wf = parent != 0 ? GWF_IN_PARENT : 0;
    wf |= (flags & 0x4000) ? GWF_IN_CLIENT : 0;
    wf |= (flags & 0x40) ? GWF_X_PERCENT : 0;
    wf |= (flags & 0x80) ? GWF_Y_PERCENT : 0;
    wf |= (flags & 0x100) ? GWF_W_PERCENT : 0;
    wf |= (flags & 0x200) ? GWF_H_PERCENT : 0;
    wf |= (flags & 0x400) ? GWF_W_ADD_PARENT : 0;
    wf |= (flags & 0x800) ? GWF_H_ADD_PARENT : 0;
    wf |= (flags & 0x1000) ? GWF_X_FROM_RIGHT : 0;
    wf |= (flags & 0x2000) ? GWF_Y_FROM_BOTTOM : 0;
    s32 res = Win_Create(&win, parent, x, y, w, h, (GuiWinProc)RE_CODE(0x0055F150), 0, wf, 0, (maxRows << 8) + 0x60);
    if (res != 0)
        return res;
    WobEditCtl *ed = win->classData;
    if (out != 0)
        *out = win;
    ed->notify = notify;
    ed->flags = flags;
    ed->cookie = cookie;
    ed->kind = kind;
    ed->colors = colors != 0 ? colors : GUI_DEFAULT_COLORS;
    ed->maxRows = maxRows;
    ed->textX = win->surfaceRect.x + 4;
    ed->textY = win->surfaceRect.y + WobEdit_Unit(0x10) + 3;
    ed->textW = win->surfaceRect.w - WobEdit_Unit(0x10) - 10;
    ed->textH = win->surfaceRect.h - WobEdit_Unit(0x10) - 7;
    ed->scrollX = 0;
    ed->scrollY = 0;
    ed->anchorX = 0;
    ed->anchorY = 0;
    ed->curX = 0;
    ed->curY = 0;
    ed->cols = ed->textW / g_guiFontW;
    ed->rows = ed->textH / g_guiFontH;
    ed->inText = 1;
    ed->focused = 0;
    ed->usedRows = 0;
    if (text != 0 && text[0] != 0) {
        s32 col = 0;
        const char *src = text;
        WobEdit_MemSet(ed->text, 0, maxRows << 8);
        ed->usedRows = 0;
        for (; ed->usedRows < maxRows && *src != 0; ed->usedRows++) {
            char *dst = ed->text[ed->usedRows];
            for (;;) {
                u8 c = *src;
                if (c == 0)
                    break;
                src++;
                if (c == 0xa)
                    break;
                if (c != 0xd && col < 0xff) {
                    *dst++ = c;
                    col++;
                }
            }
            col = 0;
        }
    }
    s32 u = WobEdit_Unit(0x10);
    Win_CreateScrollBar(&ed->vscroll, 0x29, win, ((win->surfaceRect.w - u - 2) - win->surfaceRect.w) + u, u + 1, u,
                        (win->surfaceRect.h - u - 4) - win->surfaceRect.h, (GuiNotifyFn)RE_CODE(0x005612DD), (s32)win, 0x1800, colors, 0,
                        maxRows, ed->rows, maxRows, ed->rows);
    Win_CreateChoice(&ed->menu, 0x1e, win, 4, 1, u << 2, u, (GuiNotifyFn)RE_CODE(0x0056139E), (s32)win, 0, colors, (const char *)RE_ADDR(0x0063AA04),
                     0x4065, (const char **)RE_ADDR(0x0063A988), 5, (const s32 *)RE_ADDR(0x0063A9A0));
    if ((flags & 1) != 0)
        Win_ActivatePrevious(win);
    WobEdit_UpdateScrollBars(win, (u8 *)ed);
    return 0;
}
RE_HOOK(0x0055EB00, Dlg_TextEditor);

// 0055f56f: paints the editor: bevelled background, a sunken text area, the status "Line: n, Col: n" right of the menu
// button, the visible part of every row, the selection (XOR) and the cursor (XOR block, or a dotted box when it is past
// the end of a line). Quirks kept: the filled bar behind the status line starts at y + 3 (the others at y + 2); a row is
// only drawn when scrollX < its length (unsigned compare).
static void __cdecl WobEdit_Paint(GuiWindow *win, WobEditCtl *ed, InsaneRect *clip, u32 flags)
{
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    const u8 *c = ed->colors->c;
    Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
    Bitmap_FillFrame(bm, clip, ed->textX - 2, ed->textY - 2, ed->textW + 4, ed->textH + 4, c[3], c[0], c[0]);
    ed->focused = flags & 4;
    if (ed->focused != 0)
        Bitmap_FillRect(bm, clip, x + 2, y + 3, w - 4, WobEdit_Unit(0x10) - 4, c[2]);
    g_svcText->DrawStringF(g_guiFont, bm, clip, x + WobEdit_Unit(0x10) + WobEdit_Unit(0x10) * 4 + 4, y + 5, c[4], c[2], 0x10, 0,
                           "Line: %3d, Col: %3d   ", ed->scrollY + ed->curY + 1, ed->scrollX + ed->curX + 1);
    InsaneRect area = {ed->textX, ed->textY, ed->textW, ed->textH};
    if (clip != 0 && Rect_Intersect_w(&area, &area, clip) != 0)
        return;
    clip = &area;
    s32 shown = ed->usedRows - ed->scrollY < ed->rows ? ed->usedRows - ed->scrollY : ed->rows;
    for (s32 i = 0; i < shown; i++) {
        const char *row = ed->text[ed->scrollY + i];
        if ((u32)ed->scrollX < (u32)strlen(row))
            g_svcText->DrawString(g_guiFont, bm, clip, ed->textX, ed->textY + i * g_guiFontH, c[4], c[0], 0x90, 0,
                                  row + ed->scrollX);
    }
    s32 curAbsX = ed->curX + ed->scrollX, curAbsY = ed->curY + ed->scrollY;
    s32 sx, sy, ex, ey; // selection from (sx, sy) to (ex, ey)
    if (ed->anchorY < curAbsY) {
        sx = ed->anchorX;
        sy = ed->anchorY;
        ex = curAbsX;
        ey = curAbsY;
    } else if (ed->anchorY > curAbsY) {
        ex = ed->anchorX;
        ey = ed->anchorY;
        sx = curAbsX;
        sy = curAbsY;
    } else {
        ey = ed->anchorY;
        sy = ey;
        sx = ed->anchorX < curAbsX ? ed->anchorX : curAbsX;
        ex = ed->anchorX > curAbsX ? ed->anchorX : curAbsX;
    }
    s32 mark = c[0] ^ c[2];
    if (sy < ey) {
        Bitmap_XorRect(bm, clip, ed->textX + (sx - ed->scrollX) * g_guiFontW, ed->textY + (sy - ed->scrollY) * g_guiFontH, ed->textW,
                       g_guiFontH, mark);
        Bitmap_XorRect(bm, clip, ed->textX, ed->textY + (ey - ed->scrollY) * g_guiFontH, (ex - ed->scrollX) * g_guiFontW, g_guiFontH,
                       mark);
        for (s32 r = sy + 1; r < ey; r++)
            Bitmap_XorRect(bm, clip, ed->textX, ed->textY + (r - ed->scrollY) * g_guiFontH, ed->textW, g_guiFontH, mark);
    } else {
        Bitmap_XorRect(bm, clip, ed->textX + (sx - ed->scrollX) * g_guiFontW, ed->textY + (ey - ed->scrollY) * g_guiFontH,
                       (ex - sx) * g_guiFontW, g_guiFontH, mark);
    }
    if (ed->inText != 0)
        Bitmap_XorRect(bm, clip, ed->textX + ed->curX * g_guiFontW, ed->textY + ed->curY * g_guiFontH, g_guiFontW, g_guiFontH,
                       c[0] ^ c[6]);
    else
        Bitmap_OutlineRect(bm, clip, ed->textX + ed->curX * g_guiFontW, ed->textY + ed->curY * g_guiFontH, g_guiFontW, g_guiFontH,
                           c[0] ^ c[6]);
}
RE_HOOK(0x0055F56F, WobEdit_Paint);

// 0055fc5f: mouse (x, y are screen coordinates): activates the window; a click inside the text area moves the cursor
// to the character cell (the anchor too when the button went down just now: buttons != 0 and prev == 0), and
// recomputes the cursor style. Always repaints.
static void __cdecl WobEdit_Click(GuiWindow *win, WobEditCtl *ed, s32 x, s32 y, s32 buttons, s32 prev)
{
    Win_ActivatePrevious(win);
    x -= win->screenRect.x - win->surfaceRect.x;
    y -= win->screenRect.y - win->surfaceRect.y;
    if (x >= ed->textX && x < ed->textX + ed->textW && y >= ed->textY && y < ed->textY + ed->textH) {
        ed->curX = (x - ed->textX) / g_guiFontW;
        ed->curY = (y - ed->textY) / g_guiFontH;
        if (buttons != 0 && prev == 0) {
            ed->anchorX = ed->curX + ed->scrollX;
            ed->anchorY = ed->curY + ed->scrollY;
        }
        ed->inText = ed->scrollY + ed->curY < ed->usedRows &&
                     ed->scrollX + ed->curX < WobEdit_StrLen(ed->text[ed->scrollY + ed->curY]) + 1;
    }
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
}
RE_HOOK(0x0055FC5F, WobEdit_Click);

// The cursor one column to the right; at the right edge the view scrolls by a quarter of its width (at most up to
// column 256).
static void WobEdit_CursorRight(WobEditCtl *ed)
{
    if (ed->curX < ed->cols - 1) {
        ed->curX++;
        return;
    }
    s32 room = (0x100 - ed->cols) - ed->scrollX;
    s32 quarter = ed->cols / 4;
    s32 step = room < quarter ? room : quarter;
    ed->scrollX += step;
    ed->curX -= step - 1;
}

// The cursor one column to the left; at the left edge the view scrolls by a third of its width, and at the start of a
// line the cursor goes to the end of the line above.
static void WobEdit_CursorLeft(WobEditCtl *ed)
{
    if (ed->curX > 0) {
        ed->curX--;
    } else if (ed->scrollX != 0) {
        s32 third = ed->cols / 3;
        s32 step = ed->scrollX < third ? ed->scrollX : third;
        ed->scrollX -= step;
        ed->curX += step - 1;
    } else if (ed->scrollY + ed->curY != 0) {
        if (ed->curY > 0)
            ed->curY--;
        else if (ed->scrollY > 0)
            ed->scrollY--;
        ed->scrollX = 0;
        ed->curX = WobEdit_StrLen(ed->text[ed->scrollY + ed->curY]);
        if (ed->curX > ed->cols - 1) {
            ed->scrollX = ed->curX - ed->cols + 1;
            ed->curX = ed->cols - 1;
        }
    }
}

// Delete (also the second half of Backspace): without a selection the cursor steps right and the character it passed
// is cut out (not copied); with a selection it is cut to the clipboard.
static void WobEdit_Delete(WobEditCtl *ed)
{
    if (ed->anchorX != ed->curX + ed->scrollX || ed->anchorY != ed->curY + ed->scrollY) {
        WobEdit_CopyCut((u8 *)ed, 1, 1, 0);
    } else {
        WobEdit_CursorRight(ed);
        WobEdit_CopyCut((u8 *)ed, 0, 1, 0);
    }
}

// 0055fdca: key press. Shift (0x164 / 0x165) keeps the anchor when an arrow / Home / End / Page key moves the cursor
// (selecting); every other key puts it at the cursor. Keys: Enter splits the row (dropped when the rows are full),
// Backspace / Delete, Insert = paste, arrows, Home / End (pressed again: top of the view, top / bottom of the text; the
// two keys before this one are in g_wobKeyPrev / g_wobKeyPrev2), PageUp / PageDown (scrolls the view without moving
// the cursor, PageDown is not limited), F1..F10 do nothing, Tab inserts spaces up to the next multiple of 3. Every
// other code is inserted as the character (code & 0xfff stored in a byte; also 0x145, 0x146, 0x14a, 0x14c, 0x14e and
// control codes such as Escape: original quirk). Afterwards the scroll bar is refreshed when the first row or the row
// count changed, the window is repainted (when more keys are waiting only on every 4th, original quirk) and the owner
// callback gets message 8, code 0xd.
static void __cdecl WobEdit_Key(GuiWindow *win, WobEditCtl *ed, s32 key)
{
    s32 oldScrollY = ed->scrollY, oldUsed = ed->usedRows;
    s32 shift = g_svcKeyboard->IsKeyDown(0x164) != 0 || g_svcKeyboard->IsKeyDown(0x165) != 0;
    char *row = ed->text[ed->curY + ed->scrollY];
    switch (key) {
    case 0xd: // Enter
        if (WobEdit_InsertRows((u8 *)ed, ed->scrollY + ed->curY, 1) == 0) {
            char *tail = row + (ed->scrollX + ed->curX);
            Dlg_Strcpy(row + 0x100, tail);
            *tail = 0;
            if (ed->curY < ed->rows - 1)
                ed->curY++;
            else if (ed->scrollY < ed->maxRows - 1)
                ed->scrollY++;
            ed->scrollX = 0;
            ed->curX = 0;
        }
        break;
    case 8: // Backspace
        if (ed->scrollX + ed->curX + ed->curY + ed->scrollY == 0)
            break;
        WobEdit_CursorLeft(ed);
        row = ed->text[ed->curY + ed->scrollY];
        ed->anchorX = ed->curX + ed->scrollX;
        ed->anchorY = ed->curY + ed->scrollY;
        WobEdit_Delete(ed);
        break;
    case 0x153: // Delete
        WobEdit_Delete(ed);
        break;
    case 0x152: // Insert
        WobEdit_Paste((u8 *)ed);
        break;
    case 0x147: // Home
        if (g_wobKeyPrev != 0x147) {
            ed->scrollX = 0;
            ed->curX = 0;
        } else if (g_wobKeyPrev2 != 0x147) {
            ed->curY = 0;
        } else {
            ed->scrollY = 0;
        }
        break;
    case 0x14f: // End
        if (g_wobKeyPrev == 0x14f) {
            if (g_wobKeyPrev2 != 0x14f) {
                ed->scrollY = ed->usedRows - ed->rows < 0 ? 0 : ed->usedRows - ed->rows;
                ed->curY = ed->usedRows - ed->scrollY - 1;
            } else {
                ed->curY = ed->rows - 1;
            }
        }
        ed->scrollX = 0;
        ed->curX = WobEdit_StrLen(ed->text[ed->curY + ed->scrollY]);
        if (ed->curX > ed->cols - 1) {
            ed->scrollX = ed->curX - ed->cols + 1;
            ed->curX = ed->cols - 1;
        }
        break;
    case 0x148: // Up
        if (ed->curY > 0)
            ed->curY--;
        else if (ed->scrollY > 0)
            ed->scrollY--;
        break;
    case 0x150: // Down
        if (ed->curY < ed->rows - 1)
            ed->curY++;
        else if (ed->scrollY < ed->maxRows - 1)
            ed->scrollY++;
        break;
    case 0x14b: // Left
        WobEdit_CursorLeft(ed);
        break;
    case 0x14d: // Right
        WobEdit_CursorRight(ed);
        break;
    case 0x149: // Page Up
        ed->scrollY = ed->scrollY - ed->rows < 0 ? 0 : ed->scrollY - ed->rows;
        break;
    case 0x151: // Page Down
        ed->scrollY += ed->rows;
        break;
    case 0x13b: case 0x13c: case 0x13d: case 0x13e: case 0x13f: case 0x140: case 0x141: case 0x142: case 0x143: case 0x144:
        break;
    default: {
        key &= 0xfff;
        if (ed->scrollY + ed->curY >= ed->usedRows && ed->scrollY + ed->curY < ed->maxRows) {
            while (ed->usedRows <= ed->scrollY + ed->curY && ed->usedRows < ed->maxRows) {
                ed->text[ed->usedRows][0] = 0;
                ed->usedRows++;
            }
        }
        WobEdit_PadRow((u8 *)ed, ed->scrollX + ed->curX, ed->scrollY + ed->curY);
        if (key == 9) {
            s32 pad = 3 - ((ed->scrollX + ed->curX) % 3);
            if ((u32)(strlen(row) + pad) < 0x100) {
                char *dst = row + (ed->scrollX + ed->curX) + pad;
                char *src = row + (ed->scrollX + ed->curX);
                WobEdit_Memmove(dst, src, WobEdit_StrLen(src) + 1);
                WobEdit_MemSet(src, 0x20, pad);
                while (pad-- != 0)
                    WobEdit_CursorRight(ed);
            }
        } else if ((u32)(strlen(row) + 2) < 0x100) {
            char *at = row + (ed->scrollX + ed->curX);
            WobEdit_Memmove(at + 1, at, WobEdit_StrLen(at) + 1);
            *at = (char)key;
            WobEdit_CursorRight(ed);
        }
        break;
    }
    }
    if (!shift || (key != 0x148 && key != 0x150 && key != 0x14b && key != 0x14d && key != 0x147 && key != 0x14f && key != 0x149 &&
                   key != 0x151)) {
        ed->anchorX = ed->curX + ed->scrollX;
        ed->anchorY = ed->curY + ed->scrollY;
    }
    ed->inText = ed->scrollY + ed->curY < ed->usedRows &&
                 ed->scrollX + ed->curX < WobEdit_StrLen(ed->text[ed->scrollY + ed->curY]) + 1;
    g_wobKeyPrev2 = g_wobKeyPrev;
    g_wobKeyPrev = key;
    if (oldScrollY != ed->scrollY || oldUsed != ed->usedRows)
        WobEdit_UpdateScrollBars(win, (u8 *)ed);
    if (g_svcKeyboard->GetKey(0) == 0 || (g_wobKeyRepeat++ & 3) == 0) {
        Win_Invalidate(win, 0, 0);
        Win_Update(win, 0, 0);
    }
    if (ed->notify != 0)
        ed->notify(win, 8, 0xd, ed->cookie, 0, 0, 0, 0);
}
RE_HOOK(0x0055FDCA, WobEdit_Key);

// 0055f150: class proc. Message 0xd (get the text): *(char **)p1 = a new string of every row followed by LF
// (allocated with the memory service, to be freed by the caller); returns 0, or -0x65 when the text is empty or
// the allocation failed. Message 4 (reshape, p2 = new rectangle) recomputes the text area like the creator but keeps
// the scroll position; mouse move reports a drag only while the button is down and the editor is the active window.
s32 __cdecl WobEdit_Proc(GuiWindow *win, s32 msg, s32 a, s32 user, s32 p1, s32 p2, s32 p3, s32 p4)
{
    WobEditCtl *ed = win->classData;
    s32 res = 0;
    if (GuiCtl_Prehook(win, ed->notify, ed->cookie, msg, a, p1, p2, p3, p4, &res))
        return 1;
    switch (msg) {
    case GMSG_PAINT:
        WobEdit_Paint(win, ed, (InsaneRect *)p1, p2);
        if ((ed->flags & 0x10) != 0 && ed->notify != 0)
            ed->notify(win, GMSG_PAINTED, a, ed->cookie, p1, p2, p3, p4);
        return 2;
    case GMSG_MOUSE_MOVE: {
        s32 buttons;
        if (ed->focused == 0)
            return res;
        g_svcMouse->GetState(0, 0, &buttons, 0);
        if (buttons != 0)
            WobEdit_Click(win, ed, p1, p2, 1, 1);
        return 1;
    }
    case GMSG_MOUSE_DOWN:
        WobEdit_Click(win, ed, p1, p2, p3, p4);
        return 1;
    case GMSG_KEY:
        if (ed->focused != 0) {
            WobEdit_Key(win, ed, p1);
            return 1;
        }
        return res;
    case 0xd: {
        s32 total = 0;
        for (s32 i = 0; i < ed->usedRows; i++)
            total += strlen(ed->text[i]) + strlen("\n");
        if (total == 0)
            return -0x65;
        char **out = (char **)p1;
        *out = g_wobMem->Alloc(total + 1, (const char *)RE_ADDR(0x0063AA10), 0x14b);
        if (*out == 0)
            return -0x65;
        **out = 0;
        for (s32 i = 0; i < ed->usedRows; i++) {
            WobEdit_Strcat(*out, ed->text[i]);
            WobEdit_Strcat(*out, (const char *)RE_ADDR(0x0063AA38));
        }
        return 0;
    }
    case GMSG_RESHAPE: {
        const InsaneRect *r = (const InsaneRect *)p2;
        ed->textX = r->x + 4;
        ed->textY = r->y + WobEdit_Unit(0x10) + 3;
        ed->textW = r->w - WobEdit_Unit(0x10) - 10;
        ed->textH = r->h - WobEdit_Unit(0x10) - 7;
        ed->anchorX = 0;
        ed->anchorY = 0;
        ed->curX = 0;
        ed->curY = 0;
        ed->cols = ed->textW / g_guiFontW;
        ed->rows = ed->textH / g_guiFontH;
        ed->inText = 1;
        return 2;
    }
    default:
        return res;
    }
}
RE_HOOK(0x0055F150, WobEdit_Proc);
