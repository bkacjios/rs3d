// Libs/insane/source/window/window.c: window object helpers (destroy, margins, invalidate, class dispatch).
// Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW\Window.c).
//
// Window object (0xa4+ bytes): +0x0c/+0x10 scroll origin, +0x1c x, +0x20 y, +0x24 w, +0x28 h,
// +0x4c class record (+4 class proc, +0xc class data), +0x50 window proc, +0x58 first child, +0x5c end
// marker of the child list (link at +4), +0x8c user data, +0x90 flags (0x10 = being destroyed),
// +0x94..0xa0 client margins.
#include "re/hook.h"
#include "insane/insane.h"
#include "fett/fett.h"

#define g_guiRoot RE_GLOBAL(0x0072B52C, u8 *)
#define g_pendingDestroy RE_GLOBAL(0x006D01CC, s32)

RE_FUNC(0x00566BD1, void, __cdecl, Win_Unlink, (void **win));
RE_FUNC(0x00566F70, void, __cdecl, Win_InvalidateRect, (void *win, InsaneRect *r, s32 flag));
RE_FUNC(0x0056797F, void, __cdecl, Win_Relayout, (void *win, s32 flag));
RE_FUNC(0x00567119, void, __cdecl, Win_Update_re, (void *win, InsaneRect *clip, s32 flag));

#define W_FLAGS(w) (*(u32 *)((u8 *)(w) + 0x90))
#define W_FIRST_CHILD(w) (*(u8 **)((u8 *)(w) + 0x58))
#define W_CHILD_END(w) ((u8 *)(w) + 0x5c)
#define W_NEXT(n) (*(u8 **)((n) + 4))

// 00566abd: GUI slot 7: marks the window for deferred destruction and clears the caller's handle.
void __cdecl Win_Destroy(void **win)
{
    if (win == 0 || *win == 0)
        return;
    g_pendingDestroy++;
    W_FLAGS(*win) |= 0x10;
    if (*win == g_guiRoot)
        Win_Unlink(win);
    *win = 0;
}
RE_HOOK(0x00566ABD, Win_Destroy);

// 00566b5a: finds the first window marked destroyed in the tree below win (unlinking it); 1 if one was found.
s32 __cdecl Win_FindDestroyed(u8 *win)
{
    if (win == 0)
        return 0;
    if (W_FLAGS(win) & 0x10) {
        Win_Unlink((void **)&win);
        return 1;
    }
    for (u8 *c = W_FIRST_CHILD(win); c != W_CHILD_END(win); c = W_NEXT(c)) {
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

// 00566e9b: GUI slot 10: client margins, then a relayout.
void __cdecl Win_SetMargins(u8 *win, s32 left, s32 top, s32 right, s32 bottom)
{
    *(s32 *)(win + 0x94) = left;
    *(s32 *)(win + 0x98) = top;
    *(s32 *)(win + 0x9c) = right;
    *(s32 *)(win + 0xa0) = bottom;
    Win_Relayout(win, 0);
}
RE_HOOK(0x00566E9B, Win_SetMargins);

// 00566ee7: GUI slot 15: repaints the (window relative) rectangle, or the whole window when rect is 0.
void __cdecl Win_Invalidate(u8 *win, InsaneRect *rect, s32 flag)
{
    InsaneRect abs;
    if (win == 0)
        win = g_guiRoot;
    if (win == 0)
        return;
    if (rect != 0) {
        abs = *rect;
        abs.x += *(s32 *)(win + 0x1c) - *(s32 *)(win + 0xc);
        abs.y += *(s32 *)(win + 0x20) - *(s32 *)(win + 0x10);
        rect = &abs;
    }
    Win_InvalidateRect(win, rect, flag);
}
RE_HOOK(0x00566EE7, Win_Invalidate);

// 00565c1d: forwards a message to the window's class proc, substituting the class data for the 4th argument.
s32 __cdecl Win_ClassProc(u8 *win, s32 msg, s32 a, s32 unused, s32 p1, s32 p2, s32 p3, s32 p4)
{
    u8 *cls = *(u8 **)(win + 0x4c);
    typedef s32(__cdecl * ClassProc)(u8 *, s32, s32, s32, s32, s32, s32, s32);
    ClassProc proc = *(ClassProc *)(cls + 4);
    if (proc == 0)
        return 0;
    return proc(win, msg, a, *(s32 *)(cls + 0xc), p1, p2, p3, p4);
}
RE_HOOK(0x00565C1D, Win_ClassProc);

// 005657d8: toggles flag 0x10000 of a control record (+8), repaints the window and notifies the control
// proc (+4) with message 5 and the new state.
void __cdecl Win_ToggleControl(void *win, u8 *ctl)
{
    *(u32 *)(ctl + 8) ^= 0x10000;
    Win_Invalidate(win, 0, 0);
    Win_Update_re(win, 0, 0);
    typedef s32(__cdecl * CtlProc)(void *, s32, s32, s32, s32, s32, s32, s32);
    CtlProc proc = *(CtlProc *)(ctl + 4);
    if (proc != 0)
        proc(win, 5, 0, *(s32 *)(ctl + 0xc), (*(u32 *)(ctl + 8) & 0x10000) != 0, 0, 0, 0);
}
RE_HOOK(0x005657D8, Win_ToggleControl);

RE_FUNC(0x005506F0, void, __cdecl, Rect_Union_w, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));

// 005678fb: GUI+0x38: sets the client size (+0x74 / +0x78), relayouts and repaints the old and new area.
void __cdecl Win_SetClientSize(void *win, s32 w, s32 h)
{
    u8 *wp = win;
    InsaneRect area = *(InsaneRect *)(wp + 0x1c);
    *(s32 *)(wp + 0x74) = w;
    *(s32 *)(wp + 0x78) = h;
    Win_Relayout(win, 1);
    Win_Invalidate(win, 0, 0);
    Rect_Union_w(&area, &area, (InsaneRect *)(wp + 0x1c));
    Win_Update_re(0, &area, 0);
}
RE_HOOK(0x005678FB, Win_SetClientSize);

RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect_w, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x005671EE, void, __cdecl, Win_UpdateRegion, (void *win, void *top, InsaneRect *rects, s32 *count, s32 flag));

// 00567119: GUI+0x40: repaints `win` (0 = the desktop) clipped to `clip` (0 = whole window). The callee gets
// room for 625 rectangles and a count, since it may split the area around overlapping windows.
void __cdecl Win_Update(void *win, InsaneRect *clip, s32 flag)
{
    InsaneRect rects[625];
    s32 count = 1;
    u8 *w = win;
    if (g_guiRoot == 0)
        return;
    if (w == 0)
        w = g_guiRoot;
    if (clip == 0)
        rects[0] = *(InsaneRect *)(w + 0x1c);
    else if (Rect_Intersect_w(&rects[0], clip, (InsaneRect *)(w + 0x1c)) != 0)
        return;
    while (*(u8 **)(w + 0x64) != 0 && (W_FLAGS(w) & 2) != 0)
        w = *(u8 **)(w + 0x64);
    Win_UpdateRegion(w, w, rects, &count, flag);
}
RE_HOOK(0x00567119, Win_Update);

// 00567827: GUI+0x34: client scroll offset (+0x6c, +0x70). flag 2 = add to the current offset, flag 1 = offset
// so that (x, y) is relative to the window's origin, otherwise absolute.
void __cdecl Win_SetScroll(void *win, s32 x, s32 y, u32 flags)
{
    u8 *w = win;
    InsaneRect area = *(InsaneRect *)(w + 0x1c);
    if (flags & 2) {
        *(s32 *)(w + 0x6c) += x;
        *(s32 *)(w + 0x70) += y;
    } else if (flags & 1) {
        *(s32 *)(w + 0x6c) = x + *(s32 *)(w + 0x1c) - *(s32 *)(w + 0xc);
        *(s32 *)(w + 0x70) = y + *(s32 *)(w + 0x20) - *(s32 *)(w + 0x10);
    } else {
        *(s32 *)(w + 0x6c) = x;
        *(s32 *)(w + 0x70) = y;
    }
    Win_Relayout(win, 0);
    Rect_Union_w(&area, &area, (InsaneRect *)(w + 0x1c));
    Win_Update(0, &area, 0);
}
RE_HOOK(0x00567827, Win_SetScroll);
