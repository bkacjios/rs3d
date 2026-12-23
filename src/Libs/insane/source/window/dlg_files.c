// Libs/insane/source/window/dlg_files.c: the file list control of the file dialog (record DlgFileList, 0x8144 bytes) and
// the owner callbacks of the file dialog (GUI +0x74, Dlg_Slot29). The control shows the entries of a directory in a grid
// (first a row of "- PARENT -", then the directories, then the files that match the filter) with a vertical scroll bar,
// a "Drives" and a "Goto..." button and a filter choice. Decompiled from ROGUE SQUADRON.EXE v1.0
// (assert path F:\btm\INSANE\source\WINDOW).
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Libs/insane/source/window/dialog.h"

#define DLG_SEND(w, msg, a, p1, p2, p3, p4) \
    ((w)->proc != 0 ? (w)->proc((w), (msg), (a), 0, (intptr_t)(p1), (intptr_t)(p2), (intptr_t)(p3), (intptr_t)(p4)) : 0)

// The file dialog keeps its two controls in globals: the file list window and the name field.
RE_VAR(0x0072B500, GuiWindow *, g_dlgFileListWin);
RE_VAR(0x0072B504, GuiWindow *, g_dlgFileNameWin);

#define GUI_TIMER_GETTICKS(svc) (((s32(__cdecl *)(void))((void **)(svc))[6])())

// 0055d483: brings the selected entry into view (scroll = a multiple of cols) and reports the new position and page of
// the scroll bar (message 0xb: 0xf = position / range, 0x10 = page / total). Returns the result of the last send.
s32 __cdecl FileList_ScrollIntoView(GuiWindow *win, DlgFileList *l)
{
    (void)win;
    s32 totalRows = (l->count + l->cols - 1) / l->cols;
    if (l->selected >= 0 && l->selected < l->count) {
        if (l->selected < l->scroll) {
            l->scroll = l->selected - (l->selected % l->cols);
        } else if (l->selected > l->scroll + l->cols * l->rows - 1) {
            l->scroll = (l->selected - (l->selected % l->cols)) - l->cols * (l->rows - 1);
            if (l->scroll < 0)
                l->scroll = 0;
        }
    }
    GuiWindow *bar = l->vscroll;
    DLG_SEND(bar, GMSG_COMMAND, 0xf, l->scroll / l->cols, (totalRows - l->rows) < 0 ? 0 : totalRows - l->rows, 0, 0);
    bar = l->vscroll;
    return DLG_SEND(bar, GMSG_COMMAND, 0x10, l->rows, totalRows > l->rows ? totalRows : l->rows, 0, 0);
}
RE_HOOK(0x0055D483, FileList_ScrollIntoView);

// 0055d936: reads the directory `path` into the entry table: the row of "- PARENT -" (one cell per column), the
// directories ("*.*", flag 2) and the files that match the selected filter pattern (flag 1). Nothing is selected.
s32 __cdecl FileList_Fill(GuiWindow *win, DlgFileList *l)
{
    s32 n = l->cols;
    l->parentEnd = n;
    l->selected = -1;
    l->scroll = 0;
    for (s32 i = 0; i < n; i++)
        Dlg_Strcpy(l->names[i], "- PARENT -");
    n += g_svcDirectory->List(l->path, &l->names[n], FILELIST_MAX_ENTRIES - n, "*.*", 2);
    l->dirEnd = n;
    n += g_svcDirectory->List(l->path, &l->names[n], FILELIST_MAX_ENTRIES - n, l->filter->patterns[l->filter->selected], 1);
    l->count = n;
    FileList_ScrollIntoView(win, l);
    return 0;
}
RE_HOOK(0x0055D936, FileList_Fill);

// 0055d2a3: activates the selected entry. "- PARENT -" goes to the parent directory, a directory is entered (both
// re-read the list and send message 9 / 0xe "directory changed" to the owner); a file sends message 5 with code 0x1c
// (second click within the double click time) or 3 (selected) and the index among the files.
void __cdecl FileList_Activate(GuiWindow *win, DlgFileList *l)
{
    if (l->selected >= 0 && l->selected < l->dirEnd) {
        if (l->selected < l->parentEnd) {
            g_svcDirectory->ParentDir(l->path, l->path);
            FileList_Fill(win, l);
            if (l->notify != 0)
                l->notify(win, 9, 0xe, l->cookie, 0, 0, 0, 0);
        } else {
            g_svcDirectory->MakePath(l->path, l->path, l->names[l->selected], FILELIST_PATH);
            FileList_Fill(win, l);
            if (l->notify != 0)
                l->notify(win, 9, 0xe, l->cookie, 0, 0, 0, 0);
        }
    }
    if (l->selected >= l->dirEnd && l->selected < l->count) {
        s32 now = GUI_TIMER_GETTICKS(g_svcTimer);
        if (l->notify != 0) {
            s32 code = (l->lastClick == l->selected && now > l->lastClickTime && now < l->lastClickTime + 0x91a6e) ? 0x1c : 3;
            l->notify(win, GMSG_NOTIFY, code, l->cookie, l->selected - l->dirEnd, 0, 0, 0);
        }
        l->lastClickTime = now;
        l->lastClick = l->selected;
    }
}
RE_HOOK(0x0055D2A3, FileList_Activate);

// 0055d108: mouse message of the grid: a click (any button) on a cell selects it; a click on a file, or on the selected
// directory again, activates it.
void __cdecl FileList_Click(GuiWindow *win, DlgFileList *l, s32 x, s32 y, s32 buttons, s32 prevButtons)
{
    (void)prevButtons;
    Win_ActivatePrevious(win);
    if (buttons == 0)
        return;
    x -= win->screenRect.x - win->surfaceRect.x;
    y -= win->screenRect.y - win->surfaceRect.y;
    if (x >= l->gridX && x < l->gridX + l->gridW && y >= l->gridY && y < l->gridY + l->gridH) {
        s32 col = (x - l->gridX) / l->cellW;
        s32 row = (y - l->gridY) / l->cellH;
        if (col >= 0 && row >= 0 && col < l->cols && row < l->rows) {
            s32 idx = l->scroll + row * l->cols + col;
            if (idx < l->count) {
                if (idx >= l->dirEnd || l->selected == idx) {
                    l->selected = idx;
                    FileList_Activate(win, l);
                } else {
                    l->selected = idx;
                }
            }
        }
    }
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
}
RE_HOOK(0x0055D108, FileList_Click);

// 0055cdeb: key message of the grid: arrows and Page Up / Down move the selection (nothing selected: the first entry),
// Enter / LF activates it as if clicked twice. Returns 0 when the key was used, -1 otherwise.
s32 __cdecl FileList_Key(GuiWindow *win, DlgFileList *l, s32 key)
{
    if (key == 0xd || key == 0xa) {
        l->lastClickTime = GUI_TIMER_GETTICKS(g_svcTimer) - 1;
        FileList_Activate(win, l);
    } else if (key >= 0x148 && key <= 0x151) {
        switch (key) {
        case 0x148: // up
            if (l->selected < 0)
                l->selected = 0;
            else if (l->selected - l->cols >= 0)
                l->selected -= l->cols;
            break;
        case 0x149: // page up
            if (l->selected < 0)
                l->selected = 0;
            else if (l->selected - l->cols * l->rows >= 0)
                l->selected -= l->cols * l->rows;
            else
                l->selected = 0;
            break;
        case 0x14b: // left
            if (l->selected < 0)
                l->selected = 0;
            else if (l->selected - 1 >= 0)
                l->selected -= 1;
            break;
        case 0x14d: // right
            if (l->selected < 0)
                l->selected = 0;
            else if (l->selected + 1 < l->count)
                l->selected += 1;
            break;
        case 0x150: // down
            if (l->selected < 0)
                l->selected = 0;
            else if (l->selected + l->cols < l->count)
                l->selected += l->cols;
            else
                l->selected = l->count - 1;
            break;
        case 0x151: // page down
            if (l->selected < 0)
                l->selected = 0;
            else if (l->selected + l->cols * l->rows < l->count)
                l->selected += l->cols * l->rows;
            else
                l->selected = l->count - 1;
            break;
        default: // 0x14a, 0x14c, 0x14e, 0x14f
            return -1;
        }
    } else {
        return -1;
    }
    FileList_ScrollIntoView(win, l);
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    return 0;
}
RE_HOOK(0x0055CDEB, FileList_Key);

// 0055d6d2: the "Drives" button (cookie = the list window). Shows the drive names in place of the entries; pressed again
// (the entries are drives, parentEnd == 0) it reads the directory again.
s32 __cdecl FileList_DrivesNotify(GuiWindow *win, s32 msg, s32 a, GuiWindow *listWin)
{
    (void)win; (void)a;
    DlgFileList *l = listWin->classData;
    if (msg != GMSG_NOTIFY)
        return 2;
    if (l->parentEnd == 0) {
        FileList_Fill(listWin, l);
    } else {
        for (s32 i = 0; i < l->driveCount; i++)
            Dlg_Strcpy(l->names[i], l->drives[i]);
        l->dirEnd = l->driveCount;
        l->count = l->dirEnd;
        l->parentEnd = 0;
        l->scroll = 0;
    }
    FileList_ScrollIntoView(listWin, l);
    Win_ActivatePrevious(listWin);
    Win_Invalidate(listWin, 0, 0);
    Win_Update(listWin, 0, 0);
    return 1;
}
RE_HOOK(0x0055D6D2, FileList_DrivesNotify);

// 0055d7e0: the "Goto..." button: asks for a path and reads that directory. Returns 1 for the button message.
s32 __cdecl FileList_GotoNotify(GuiWindow *win, s32 msg, s32 a, GuiWindow *listWin)
{
    (void)win; (void)a;
    if (msg != GMSG_NOTIFY)
        return 2;
    DlgFileList *l = listWin->classData;
    char buf[FILELIST_PATH];
    if (Dlg_GetString((void *)l->colors, "Enter Path", FILELIST_PATH, buf, l->path) == 0) {
        g_svcDirectory->MakePath(l->path, l->path, buf, FILELIST_PATH);
        FileList_Fill(listWin, l);
        Win_ActivatePrevious(listWin);
        Win_Invalidate(listWin, 0, 0);
        Win_Update(listWin, 0, 0);
    }
    return 1;
}
RE_HOOK(0x0055D7E0, FileList_GotoNotify);

// 0055d679: message 5 of the list's vertical scroll bar (cookie = the list window): the first visible entry is
// position * cols; repaints. (This and 0055d8a4 were named Dlg_TextScrollEvent / Dlg_TextBarEvent: they belong to the
// file list, not to the text editor.)
s32 __cdecl FileList_ScrollNotify(GuiWindow *ctx, s32 msg, s32 a, GuiWindow *listWin, s32 position)
{
    (void)ctx; (void)a;
    if (msg != GMSG_NOTIFY)
        return 2;
    DlgFileList *l = listWin->classData;
    l->scroll = l->cols * position;
    Win_Invalidate(listWin, 0, 0);
    Win_Update(listWin, 0, 0);
    return 1;
}
RE_HOOK(0x0055D679, FileList_ScrollNotify);

// 0055d8a4: message 5 of the filter choice (cookie = the list window): stores the chosen pattern index in the filter
// record and reads the directory again.
s32 __cdecl FileList_FilterNotify(GuiWindow *ctx, s32 msg, s32 a, GuiWindow *listWin, s32 value)
{
    (void)ctx; (void)a;
    if (msg != GMSG_NOTIFY)
        return 2;
    DlgFileList *l = listWin->classData;
    l->filter->selected = value;
    FileList_Fill(listWin, l);
    Win_ActivatePrevious(listWin);
    Win_Invalidate(listWin, 0, 0);
    Win_Update(listWin, 0, 0);
    return 1;
}
RE_HOOK(0x0055D8A4, FileList_FilterNotify);

// 0055d911: reads the drive names (at most 26) into the list record: the directory service's ListDrives.
// (Was named Dlg_CreateEditControl.)
void __cdecl FileList_ListDrives(void *unused, DlgFileList *l)
{
    (void)unused;
    // the original pushes a third argument (0) that the service ignores
    l->driveCount = ((s32(__cdecl *)(char(*)[30], s32, s32))g_svcDirectory->ListDrives)(l->drives, 0x1a, 0);
}
RE_HOOK(0x0055D911, FileList_ListDrives);

// 0055b996: the file name field of the file dialog (cookie = the "done" flag). Message 7 (the field changed): offers the
// text to the file list as the selected name. Return (key 0xd): done. Tab: moves the focus to the file list.
s32 __cdecl Dlg_FileNameNotify(GuiWindow *win, s32 msg, s32 a, s32 *done, s32 key)
{
    (void)win; (void)a;
    char text[0x40];
    if (msg == GMSG_EDIT) {
        DLG_SEND(g_dlgFileNameWin, GMSG_COMMAND2, 0x18, text, 0, 0, 0);
        DLG_SEND(g_dlgFileListWin, GMSG_COMMAND, 0x16, 0, text, 0, 0);
        return 2;
    }
    if (msg == GMSG_KEY) {
        if (key == 0xd) {
            *done = 1;
            return 1;
        }
        if (key == 9) {
            DLG_SEND(g_dlgFileListWin, 0xe, 0, 0, 0, 0, 0);
            return 1;
        }
    }
    return 0;
}
RE_HOOK(0x0055B996, Dlg_FileNameNotify);

// 0055b4ee: owner callback of the file list in the file dialog (cookie = the "done" flag). Tab moves the focus to the
// name field. Message 5: code 3 (file selected) copies the file name into the name field, code 0x1c (double click)
// finishes the dialog. Returns 1 for Tab, 2 for message 5.
s32 __cdecl Dlg_FileListOwnerNotify(GuiWindow *win, s32 msg, s32 code, s32 *done, s32 key)
{
    (void)win;
    char name[0x40];
    if (msg == GMSG_KEY && key == 9) {
        DLG_SEND(g_dlgFileNameWin, 0xe, 0, 0, 0, 0, 0);
        return 1;
    }
    if (msg == GMSG_NOTIFY) {
        if (code == 3) {
            DLG_SEND(g_dlgFileListWin, GMSG_COMMAND2, 0x1b, name, 0, 0, 0);
            DLG_SEND(g_dlgFileNameWin, GMSG_COMMAND, 0x17, name, 0, 0, 0);
        } else if (code == 0x1c) {
            *done = 1;
        }
        return 2;
    }
    return 0;
}
RE_HOOK(0x0055B4EE, Dlg_FileListOwnerNotify);

// The window measures of the file list: the bars above the grid are 10 / 16 or 1/40 of the screen wide (Dlg_Unit scales
// the same width, at least 16; the buttons use at least 10).
static inline s32 FileList_Unit(s32 min)
{
    s32 m = (g_guiRoot->screenRect.w * 8) / 0x140;
    return m < min ? min : m;
}

// 0055c7b0: paints the control: a bevelled background, the current path on top (a sunken box when the control is the
// active window, which also turns key handling on: keysEnabled = paint flag 4), a bevelled frame for the grid and the
// visible entries (parent row and directories in colour 6, files in colour 4; the selected one is XOR marked).
// Original quirks kept: the entries are placed from the grid rectangle AFTER it was intersected with the clip (the cell
// origin moves with the clip), and the intersection result of every cell is not checked.
static void __cdecl Win_FileListPaint(GuiWindow *win, DlgFileList *l, InsaneRect *clip, u32 flags)
{
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    const u8 *c = l->colors->c;
    Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
    l->keysEnabled = flags & 4;
    if (l->keysEnabled != 0) {
        Bitmap_FillRect(bm, clip, x + 2, y + 2, w - 4, FileList_Unit(0x10) - 4, c[2]);
        g_svcText->DrawString(g_guiFont, bm, clip, x + 3, y + 3, c[6], c[2], 0, 0, l->path);
    } else {
        g_svcText->DrawString(g_guiFont, bm, clip, x + 3, y + 3, c[4], c[1], 0, 0, l->path);
    }
    s32 top = FileList_Unit(10) + FileList_Unit(0x10); // height of the path bar and the buttons below it
    // (the original computes width - 4 through a chain of (w - 2) / 3 terms that cancel out)
    Bitmap_FillFrame(bm, clip, x + 2, y + top + 2, w - 4 - FileList_Unit(0x10) - 2, h - top - 2 - 2, c[3], c[0], c[0]);
    l->gridX = win->surfaceRect.x + 5;
    l->gridY = top + win->surfaceRect.y + 5;
    InsaneRect grid = {l->gridX, l->gridY, l->gridW, l->gridH};
    if (clip != 0 && Rect_Intersect_w(&grid, &grid, clip) != 0)
        return;
    clip = &grid;
    s32 index = l->scroll;
    for (s32 row = 0; row < l->rows; row++) {
        for (s32 col = 0; col < l->cols; col++, index++) {
            if (index >= l->count)
                continue;
            InsaneRect cell = {grid.x + col * l->cellW, grid.y + row * l->cellH, l->cellW, l->cellH};
            Rect_Intersect_w(&cell, &cell, &grid);
            g_svcText->DrawString(g_guiFont, bm, &cell, grid.x + col * l->cellW, grid.y + row * l->cellH,
                                  c[(index >= l->dirEnd) ? 4 : 6], c[0], 0, 0, l->names[index]);
            if (index == l->selected)
                Bitmap_XorRect(bm, &cell, grid.x + col * l->cellW - 1, grid.y + row * l->cellH - 1, l->cellW + 1,
                               l->cellH + 1, c[0] ^ c[6]);
        }
    }
}
RE_HOOK(0x0055C7B0, Win_FileListPaint);

// 0055c2c4: class proc of the file list. The first message of any kind reads the directory and the drives (and activates
// the window when the control flag 1 is set). Message 4 (reshape, p2 = new rectangle) recomputes the grid: width minus
// the scroll bar, height minus the bars above; message 0xb code 0x16 = go to path p1 and select the entry named p2
// (the repaint goes to the `user` argument, which is 0 = the whole desktop: probably meant for the window; every other code
// of 0xb answers 1 as well); message 0xc code 0x1a copies the path to p1, 0x1b the selected entry name (or "") to p1.
s32 __cdecl Win_FileListProc(GuiWindow *win, s32 msg, s32 a, intptr_t user, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4)
{
    DlgFileList *l = win->classData;
    s32 res = 0;
    if (l->started == 0) {
        l->started = 1;
        FileList_Fill(win, l);
        FileList_ListDrives(win, l);
        if ((l->flags & 1) != 0)
            Win_ActivatePrevious(win);
    }
    // Original quirk: the owner callback gets the window's `user` argument (0) here, not the cookie (the PAINTED
    // notification below does use the cookie).
    if (GuiCtl_Prehook(win, l->notify, user, msg, a, p1, p2, p3, p4, &res))
        return 1;
    switch (msg) {
    case GMSG_PAINT:
        Win_FileListPaint(win, l, (InsaneRect *)p1, p2);
        if ((l->flags & 0x10) != 0 && l->notify != 0)
            l->notify(win, GMSG_PAINTED, a, l->cookie, p1, p2, p3, p4);
        return 2;
    case GMSG_RESHAPE: {
        const InsaneRect *r = (const InsaneRect *)p2;
        l->gridW = r->w - 4 - FileList_Unit(0x10) - 8;
        l->gridH = r->h - (FileList_Unit(10) + FileList_Unit(0x10) + 2) - 8;
        l->cols = l->gridW / l->cellW;
        l->rows = l->gridH / l->cellH;
        if (l->rows < 1)
            l->rows = 1;
        if (l->cols < 1)
            l->cols = 1;
        return res;
    }
    case 0xe:
        FileList_Click(win, l, 0, 0, 0, 0);
        return 1;
    case GMSG_MOUSE_DOWN:
        FileList_Click(win, l, p1, p2, p3, p4);
        return 1;
    case GMSG_KEY:
        if (l->keysEnabled != 0 && FileList_Key(win, l, p1) == 0)
            return 1;
        return res;
    case GMSG_COMMAND:
        if (a == 0x16) {
            if (p1 != 0) {
                g_svcDirectory->MakePath(l->path, l->path, (const char *)p1, FILELIST_PATH);
                FileList_Fill(win, l);
            }
            if (p2 != 0) {
                l->selected = -1;
                for (s32 i = l->parentEnd; i < l->count; i++)
                    if (Dlg_Stricmp(l->names[i], (const char *)p2) == 0)
                        l->selected = i;
                FileList_ScrollIntoView(win, l);
            }
            Win_Invalidate((GuiWindow *)user, 0, 0);
            Win_Update((GuiWindow *)user, 0, 0);
        }
        return 1;
    case GMSG_COMMAND2:
        if (a == 0x1a) {
            Dlg_Strcpy((char *)p1, l->path);
        } else if (a == 0x1b) {
            Dlg_Strcpy((char *)p1, l->selected >= 0 ? l->names[l->selected] : (const char *)RE_ADDR(0x006D00E4));
        }
        return res;
    default:
        return res;
    }
}
RE_HOOK(0x0055C2C4, Win_FileListProc);
