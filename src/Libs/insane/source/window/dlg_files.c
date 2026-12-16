// Libs/insane/source/window/dlg_files.c: the file list control of the file dialog (record DlgFileList, 0x8144 bytes) and
// the owner callbacks of the file dialog (GUI +0x74, Dlg_Slot29). The control shows the entries of a directory in a grid
// (first a row of "- PARENT -", then the directories, then the files that match the filter) with a vertical scroll bar,
// a "Drives" and a "Goto..." button and a filter choice. Decompiled from ROGUE SQUADRON.EXE v1.0
// (assert path F:\btm\INSANE\source\WINDOW).
#include "re/hook.h"
#include "insane/insane.h"
#include "fett/dialog.h"

#define DLG_SEND(w, msg, a, p1, p2, p3, p4) \
    ((w)->proc != 0 ? (w)->proc((w), (msg), (a), 0, (s32)(p1), (s32)(p2), (s32)(p3), (s32)(p4)) : 0)

// The file dialog keeps its two controls in globals: the file list window and the name field.
#define g_dlgFileListWin RE_GLOBAL(0x0072B500, GuiWindow *)
#define g_dlgFileNameWin RE_GLOBAL(0x0072B504, GuiWindow *)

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
