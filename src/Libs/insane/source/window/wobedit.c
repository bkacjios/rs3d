// Libs/insane/source/window/wobedit.c (F:\btm\INSANE\source\WINDOW\Wob_edit.c): the multi-line text editor
// control of the GUI module. The editor state `ed` (reached through window +0x4c) holds, among others:
//   +0x04 event callback, +0x0c parent, +0x10 id, +0x14 scroll bar window, +0x1c max rows, +0x20 used rows,
//   +0x24 visible columns, +0x28 visible rows, +0x2c / +0x30 scroll x / y, +0x34 / +0x38 cursor relative to the
//   view, +0x3c / +0x40 selection anchor (absolute), +0x5c text rows of 256 bytes each.
// The clipboard is a pair of globals: 0x72b538 rows (256 bytes each) and 0x72b53c row count.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <string.h>

#include "re/hook.h"
#include "insane/insane.h"
#include "fett/fett.h"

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
                g_wobMem->Free(g_clipRows, (const char *)0x0063AA54, 0x3E2);
            g_clipRows = 0;
        }
        g_clipRows = g_wobMem->Alloc((y2 - y1 + 1) << 8, (const char *)0x0063AA7C, 0x3E4);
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
        strcpy(p1, p2);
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
