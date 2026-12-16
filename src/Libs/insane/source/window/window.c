// Libs/insane/source/window/window.c: window object helpers (destroy, margins, invalidate, class dispatch).
// Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW\Window.c).
// The window struct is GuiWindow (include/fett/window.h); the core (create, free, layout, redraw) is in winobj.c.
#include "re/hook.h"
#include "fett/window.h"

#define g_pendingDestroy RE_GLOBAL(0x006D01CC, s32)

RE_FUNC(0x005506F0, void, __cdecl, Rect_Union_w, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect_w, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));

// 00566abd: GUI slot 7: marks the window for deferred destruction and clears the caller's handle.
void __cdecl Win_Destroy(GuiWindow **win)
{
    if (win == 0 || *win == 0)
        return;
    g_pendingDestroy++;
    (*win)->flags |= GWF_DESTROYED;
    if (*win == g_guiRoot)
        Win_FreeTree(win);
    *win = 0;
}
RE_HOOK(0x00566ABD, Win_Destroy);

// 00566b5a: finds the first window marked destroyed in the tree below win (freeing it); 1 if one was found.
s32 __cdecl Win_FindDestroyed(GuiWindow *win)
{
    if (win == 0)
        return 0;
    if (win->flags & GWF_DESTROYED) {
        Win_FreeTree(&win);
        return 1;
    }
    for (GuiWindow *c = GUI_WIN_FIRST_CHILD(win); c != GUI_WIN_CHILD_END(win); c = GUI_WIN_NEXT(c)) {
        if (Win_FindDestroyed(c) != 0)
            return 1;
    }
    return 0;
}
RE_HOOK(0x00566B5A, Win_FindDestroyed);

// 00566b25: GUI slot 8: frees every window marked by Win_Destroy.
void __cdecl Win_ReapDestroyed(void)
{
    if (g_pendingDestroy == 0 || g_guiRoot == 0)
        return;
    g_pendingDestroy = 0;
    while (Win_FindDestroyed(g_guiRoot) != 0)
        ;
}
RE_HOOK(0x00566B25, Win_ReapDestroyed);

// 00566e9b: GUI slot 10: client margins, then a relayout. (The tsv called the parameters left, top, right, bottom;
// the stores and Win_Relayout show that the order is top, bottom, left, right.)
void __cdecl Win_SetMargins(GuiWindow *win, s32 top, s32 bottom, s32 left, s32 right)
{
    win->marginTop = top;
    win->marginBottom = bottom;
    win->marginLeft = left;
    win->marginRight = right;
    Win_Relayout(win, 0);
}
RE_HOOK(0x00566E9B, Win_SetMargins);

// 00566ee7: GUI slot 15: repaints the (window relative) rectangle, or the whole window when rect is 0.
void __cdecl Win_Invalidate(GuiWindow *win, InsaneRect *rect, s32 flag)
{
    InsaneRect abs;
    if (win == 0)
        win = g_guiRoot;
    if (win == 0)
        return;
    if (rect != 0) {
        abs = *rect;
        abs.x += win->screenRect.x - win->surfaceRect.x;
        abs.y += win->screenRect.y - win->surfaceRect.y;
        rect = &abs;
    }
    Win_Redraw(win, rect, flag);
}
RE_HOOK(0x00566EE7, Win_Invalidate);

// 00565c1d: forwards a message to the window's class proc, substituting the class data for the 4th argument.
s32 __cdecl Win_ClassProc(GuiWindow *win, s32 msg, s32 a, s32 unused, s32 p1, s32 p2, s32 p3, s32 p4)
{
    u8 *cls = win->classData;
    GuiWinProc proc = *(GuiWinProc *)(cls + 4);
    if (proc == 0)
        return 0;
    return proc(win, msg, a, *(s32 *)(cls + 0xc), p1, p2, p3, p4);
}
RE_HOOK(0x00565C1D, Win_ClassProc);

// 005657d8: toggles flag 0x10000 of a control record (+8), repaints the window and notifies the control
// proc (+4) with message 5 and the new state.
void __cdecl Win_ToggleControl(GuiWindow *win, u8 *ctl)
{
    *(u32 *)(ctl + 8) ^= 0x10000;
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    GuiNotifyFn proc = *(GuiNotifyFn *)(ctl + 4);
    if (proc != 0)
        proc(win, GMSG_NOTIFY, 0, *(s32 *)(ctl + 0xc), (*(u32 *)(ctl + 8) & 0x10000) != 0, 0, 0, 0);
}
RE_HOOK(0x005657D8, Win_ToggleControl);

// 005678fb: GUI+0x38: sets the client size (+0x74 / +0x78), relayouts and repaints the old and new area.
void __cdecl Win_SetClientSize(GuiWindow *win, s32 w, s32 h)
{
    InsaneRect area = win->screenRect;
    win->rect.w = w;
    win->rect.h = h;
    Win_Relayout(win, 1);
    Win_Invalidate(win, 0, 0);
    Rect_Union_w(&area, &area, &win->screenRect);
    Win_Update(0, &area, 0);
}
RE_HOOK(0x005678FB, Win_SetClientSize);

// 00567119: GUI+0x40: repaints `win` (0 = the desktop) clipped to `clip` (0 = whole window). The callee gets
// room for 625 rectangles and a count, since it may split the area around overlapping windows.
void __cdecl Win_Update(GuiWindow *win, InsaneRect *clip, s32 flag)
{
    InsaneRect rects[625];
    s32 count = 1;
    if (g_guiRoot == 0)
        return;
    if (win == 0)
        win = g_guiRoot;
    if (clip == 0)
        rects[0] = win->screenRect;
    else if (Rect_Intersect_w(&rects[0], clip, &win->screenRect) != 0)
        return;
    while (win->parent != 0 && (win->flags & GWF_IN_PARENT) != 0)
        win = win->parent;
    Win_UpdateRegion(win, win, rects, &count, flag);
}
RE_HOOK(0x00567119, Win_Update);

// 00567827: GUI+0x34: client scroll offset (rect.x / rect.y). flag 2 = add to the current offset, flag 1 = offset
// so that (x, y) is relative to the window's origin, otherwise absolute.
void __cdecl Win_SetScroll(GuiWindow *win, s32 x, s32 y, u32 flags)
{
    InsaneRect area = win->screenRect;
    if (flags & 2) {
        win->rect.x += x;
        win->rect.y += y;
    } else if (flags & 1) {
        win->rect.x = x + win->screenRect.x - win->surfaceRect.x;
        win->rect.y = y + win->screenRect.y - win->surfaceRect.y;
    } else {
        win->rect.x = x;
        win->rect.y = y;
    }
    Win_Relayout(win, 0);
    Rect_Union_w(&area, &area, &win->screenRect);
    Win_Update(0, &area, 0);
}
RE_HOOK(0x00567827, Win_SetScroll);
