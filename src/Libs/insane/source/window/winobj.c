// Libs/insane/source/window/winobj.c: the window object core of the GUI module (create, free, layout, redraw,
// composite onto the screen, focus history). Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path
// F:\btm\INSANE\source\WINDOW\Winobj.c). Window struct: src/Libs/insane/source/window/window.h.
//
// How a window gets onto the screen: Win_Redraw (Win_Invalidate) sends GMSG_PAINT to the window procs, which draw
// into the window's surface; Win_UpdateRegion (Win_Update) then copies the surfaces of the window tree to the screen
// through the VIDEO service, front to back, subtracting each window's area from the list of dirty rectangles.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/window/window.h"


#define GUI_FOCUS_HISTORY 50
RE_VAR(0x006D0100, GuiWindow *[50], g_focusHistory);  // ring of the last activated windows
RE_VAR_DEF(0x006D0100, 0xc8, GuiWindow *[50], g_focusHistory);
#define g_focusHistoryPos RE_GLOBAL(0x006D01C8, s32)       // next slot
#define g_pendingDestroy RE_GLOBAL(0x006D01CC, s32)

// 0x63aac0: a 256 entry RGBA palette (starts 00 00 00 ff 00 00 6a ff): stored as the palette of every window bitmap
// and installed for the screen when the desktop window is created.
#define GUI_PALETTE ((const u8 *)RE_ADDR(0x0063AAC0))
#define WINOBJ_FILE_ALLOC ((const char *)RE_ADDR(0x0063AEC0))
#define WINOBJ_FILE_ALLOC2 ((const char *)RE_ADDR(0x0063AF08))
#define WINOBJ_FILE_FREE ((const char *)RE_ADDR(0x0063AF30))

RE_FUNC(0x00550B60, void, __cdecl, Mem_Set, (void *dst, u8 value, s32 n));
RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (LecList * list));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (LecNode * node, LecNode *ref, s32 before));
RE_FUNC(0x00550B29, void, __cdecl, LecList_Remove, (LecNode * node));
RE_FUNC(0x005506F0, void, __cdecl, Rect_Union, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear, (InsaneBitmap * bmp, u8 value));

// 00566cf2: GUI+0x24: converts the raw rectangle of a window (percent, parent relative, anchored: GWF_* bits in
// flags) into one relative to the parent (the root when parent is 0). With GWF_IN_CLIENT the parent's margins
// are taken off its size and added to the position.
void __cdecl Win_ResolveRect(s32 *x, s32 *y, s32 *w, s32 *h, GuiWindow *parent, u32 flags)
{
    if (parent == 0)
        parent = g_guiRoot;
    if (parent == 0)
        return;
    s32 pw = parent->rect.w;
    s32 ph = parent->rect.h;
    if (flags & GWF_IN_CLIENT) {
        pw -= parent->marginLeft + parent->marginRight;
        ph -= parent->marginTop + parent->marginBottom;
    }
    if (flags & GWF_W_PERCENT)
        *w = (pw * *w) / 1000;
    if (flags & GWF_H_PERCENT)
        *h = (ph * *h) / 1000;
    if (flags & GWF_X_PERCENT)
        *x = (pw * *x) / 1000;
    if (flags & GWF_Y_PERCENT)
        *y = (ph * *y) / 1000;
    if (flags & GWF_W_ADD_PARENT)
        *w += pw;
    if (flags & GWF_H_ADD_PARENT)
        *h += ph;
    if (flags & GWF_X_FROM_RIGHT)
        *x += pw - *w;
    if (flags & GWF_Y_FROM_BOTTOM)
        *y += ph - *h;
    if (flags & GWF_IN_CLIENT) {
        *x += parent->marginLeft;
        *y += parent->marginTop;
    }
}
RE_HOOK(0x00566CF2, Win_ResolveRect);

// 00566880: GUI+0x18: allocates a window with userSize bytes of class record behind it, links it into the parent
// (the root when 0; GWF_BACK windows go to the end of the list) and creates its backing bitmap unless the flags
// say it draws elsewhere (GWF_SURFACE_GIVEN: `bitmap` was supplied, GWF_IN_PARENT). The creator's rectangle is
// kept in `request` and resolved against the parent. Returns 0 or an error (-1 = no memory).
s32 __cdecl Win_Create(GuiWindow **out, GuiWindow *parent, s32 x, s32 y, s32 w, s32 h, GuiWinProc proc, intptr_t user,
                       u32 flags, InsaneBitmap *bitmap, s32 userSize)
{
    s32 err;
    GuiWindow *win;

    if ((void *)out == (void *)&g_guiRoot) // creating the desktop
        g_svcVideo->SetPalette(GUI_PALETTE);
    if (parent == 0)
        parent = g_guiRoot;
    win = g_svcMemory->Alloc(userSize + sizeof(GuiWindow), WINOBJ_FILE_ALLOC, 0x3c);
    err = (win != 0) - 1;
    if (err != 0)
        return err;
    Mem_Set(win, 0, userSize + sizeof(GuiWindow));
    win->request.x = x;
    win->request.y = y;
    win->request.w = w;
    win->request.h = h;
    if (parent != 0)
        Win_ResolveRect(&x, &y, &w, &h, parent, flags);
    err = (flags & (GWF_SURFACE_GIVEN | GWF_IN_PARENT)) == 0;
    if (err != 0) {
        err = g_svcBitmap->Create(&bitmap, w, h, 0);
        if (err == 0) {
            Bitmap_Clear(bitmap, 0);
            bitmap->fmt24 = (intptr_t)GUI_PALETTE;
        }
    }
    if (err == 0) {
        if (parent != 0) {
            if (flags & GWF_BACK)
                LecList_Insert(&win->node, (LecNode *)&parent->children.last, 1);
            else
                LecList_Insert(&win->node, (LecNode *)&parent->children, 0);
        }
        LecList_Init(&win->children);
        win->classData = win + 1;
        win->parent = parent;
        win->rect.x = x;
        win->rect.y = y;
        win->rect.w = w;
        win->rect.h = h;
        win->proc = proc;
        win->user = user;
        win->flags = flags;
        win->bitmap = bitmap;
        *out = win;
        Win_Relayout(win, 0);
        return 0;
    }
    g_guiHost->Error("Cannot allocate Window Object");
    if (win != 0)
        g_svcMemory->Free(win, WINOBJ_FILE_ALLOC2, 0x77);
    return err;
}
RE_HOOK(0x00566880, Win_Create);

// 00566bd1: frees a window and (first) all its children: forgets it in the focus history, the capture and focus
// pointers, unlinks it, frees its bitmap and repaints the area it covered. Clears *win.
void __cdecl Win_FreeTree(GuiWindow **win)
{
    GuiWindow *w = *win;
    for (s32 i = 0; i < GUI_FOCUS_HISTORY; i++) {
        if (g_focusHistory[i] == *win)
            g_focusHistory[i] = 0;
    }
    if (g_guiCapture == *win)
        g_guiCapture = 0;
    if (g_guiFocus == *win)
        Win_ActivatePrevious(0);
    while (w->children.first != (LecNode *)&w->children.last) {
        GuiWindow *child = (GuiWindow *)w->children.first;
        Win_FreeTree(&child);
    }
    if (w->parent != 0)
        LecList_Remove(&w->node);
    if ((w->flags & (GWF_SURFACE_GIVEN | GWF_IN_PARENT)) == 0) {
        g_svcBitmap->Free(&w->bitmap);
        Win_Update(0, &w->rect, 0);
    }
    if (*win != 0)
        g_svcMemory->Free(*win, WINOBJ_FILE_FREE, 0xf4);
    *win = 0;
}
RE_HOOK(0x00566BD1, Win_FreeTree);

// 00567be3: recomputes the geometry of all children of `win` (recursively) from the geometry of `win`. With
// `resize` the children first re-resolve their requested rectangle against the parent (the child proc may take
// over with GMSG_RESHAPE returning 1, sizes below 2 are raised to 2) and reallocate their bitmap when the size
// changed.
void __cdecl Win_RelayoutChildren(GuiWindow *win, s32 resize)
{
    if (win == 0)
        return;
    if (win->flags & GWF_DESTROYED)
        return;
    for (GuiWindow *c = GUI_WIN_FIRST_CHILD(win); c != GUI_WIN_CHILD_END(win); c = GUI_WIN_NEXT(c)) {
        if (resize && c->parent != 0) {
            s32 oldW = c->rect.w;
            s32 oldH = c->rect.h;
            InsaneRect r = c->request;
            Win_ResolveRect(&r.x, &r.y, &r.w, &r.h, c->parent, c->flags);
            if (r.w < 2)
                r.w = 2;
            if (r.h < 2)
                r.h = 2;
            s32 handled = c->proc ? c->proc(c, GMSG_RESHAPE, 0, c->user, (intptr_t)&c->rect, (intptr_t)&r, (intptr_t)c->parent,
                                            (intptr_t)&c->parent->rect)
                                  : 0;
            if (handled != 1)
                c->rect = r;
            if (c->bitmap != 0 && (c->rect.w != oldW || c->rect.h != oldH)) {
                InsaneBitmap *nb;
                if (g_svcBitmap->Create(&nb, c->rect.w, c->rect.h, 0) == 0) {
                    nb->fmt24 = (intptr_t)GUI_PALETTE;
                    g_svcBitmap->Free(&c->bitmap);
                    c->bitmap = nb;
                }
            }
        }
        c->screenRect = c->rect;
        c->surfaceRect = c->screenRect;
        c->screenRect.x += win->screenRect.x;
        c->screenRect.y += win->screenRect.y;
        if (c->flags & GWF_IN_PARENT) {
            c->surface = win->surface;
            c->surfaceRect.x += win->surfaceRect.x;
            c->surfaceRect.y += win->surfaceRect.y;
        } else {
            c->surface = c->bitmap;
            c->surfaceRect.x = 0;
            c->surfaceRect.y = 0;
        }
        c->clientScreen.x = c->screenRect.x + c->marginLeft;
        c->clientScreen.y = c->screenRect.y + c->marginTop;
        c->clientScreen.w = c->screenRect.w - c->marginLeft - c->marginRight;
        c->clientScreen.h = c->screenRect.h - c->marginTop - c->marginBottom;
        c->clientSurface.x = c->surfaceRect.x + c->marginLeft;
        c->clientSurface.y = c->surfaceRect.y + c->marginTop;
        c->clientSurface.w = c->surfaceRect.w - c->marginLeft - c->marginRight;
        c->clientSurface.h = c->surfaceRect.h - c->marginTop - c->marginBottom;
        Win_RelayoutChildren(c, resize);
    }
}
RE_HOOK(0x00567BE3, Win_RelayoutChildren);

// 0056797f: recomputes the geometry of a window and its subtree. With `resize` the own bitmap is reallocated at
// the stored size first. The surface and screen positions are the sums of the parents' offsets: the surface
// origin accumulates only through windows that draw into their parent (GWF_IN_PARENT).
void __cdecl Win_Relayout(GuiWindow *win, s32 resize)
{
    GuiWindow *p;
    if (win == 0)
        return;
    if (resize != 0 && win->bitmap != 0) {
        InsaneBitmap *nb;
        if (g_svcBitmap->Create(&nb, win->rect.w, win->rect.h, 0) == 0) {
            nb->fmt24 = (intptr_t)GUI_PALETTE;
            g_svcBitmap->Free(&win->bitmap);
            win->bitmap = nb;
        }
    }
    win->surfaceRect.x = 0;
    win->surfaceRect.y = 0;
    win->surfaceRect.w = win->rect.w;
    win->surfaceRect.h = win->rect.h;
    win->screenRect.x = 0;
    win->screenRect.y = 0;
    win->screenRect.w = win->rect.w;
    win->screenRect.h = win->rect.h;
    for (p = win; p != 0 && (p->flags & GWF_IN_PARENT) != 0; p = p->parent) {
        win->surfaceRect.x += p->rect.x;
        win->surfaceRect.y += p->rect.y;
        win->screenRect.x += p->rect.x;
        win->screenRect.y += p->rect.y;
    }
    win->surface = p != 0 ? p->bitmap : 0;
    for (; p != 0; p = p->parent) {
        win->screenRect.x += p->rect.x;
        win->screenRect.y += p->rect.y;
    }
    win->clientScreen.x = win->screenRect.x + win->marginLeft;
    win->clientScreen.y = win->screenRect.y + win->marginTop;
    win->clientScreen.w = win->screenRect.w - win->marginLeft - win->marginRight;
    win->clientScreen.h = win->screenRect.h - win->marginTop - win->marginBottom;
    win->clientSurface.x = win->surfaceRect.x + win->marginLeft;
    win->clientSurface.y = win->surfaceRect.y + win->marginTop;
    win->clientSurface.w = win->surfaceRect.w - win->marginLeft - win->marginRight;
    win->clientSurface.h = win->surfaceRect.h - win->marginTop - win->marginBottom;
    Win_RelayoutChildren(win, resize);
}
RE_HOOK(0x0056797F, Win_Relayout);

// 00566f70: GMSG_PAINT for a window and its children (back to front): the window's surface rectangle, cut by the
// optional dirty `rect` (window relative), the parent's client area (GWF_IN_CLIENT windows) and the surface
// itself, goes to the proc together with the focus / GWF_DISABLED bits. `flag` is or-ed into those bits.
void __cdecl Win_Redraw(GuiWindow *win, InsaneRect *rect, u32 flag)
{
    if (win->flags & GWF_DESTROYED)
        return;
    if (win->surface != 0) {
        InsaneRect clip;
        clip.x = 0;
        clip.y = 0;
        clip.w = win->surface->width;
        clip.h = win->surface->height;
        InsaneRect r;
        s32 skip = 0;
        if (rect != 0) {
            r = *rect;
            r.x += win->surfaceRect.x - win->screenRect.x;
            r.y += win->surfaceRect.y - win->screenRect.y;
            if (Rect_Intersect(&clip, &clip, &r) != 0)
                skip = 1;
        }
        if (!skip && Rect_Intersect(&clip, &clip, &win->surfaceRect) != 0)
            skip = 1;
        if (!skip && win->parent != 0 && (win->flags & GWF_IN_CLIENT) != 0 &&
            Rect_Intersect(&clip, &clip, &win->parent->clientSurface) != 0)
            skip = 1;
        if (!skip && win->proc != 0) {
            u32 bits = ((win->flags & GWF_DISABLED) ? GPF_DISABLED : 0) | (g_guiFocus == win ? GPF_FOCUS : 0);
            win->proc(win, GMSG_PAINT, 0, win->user, (intptr_t)&clip, bits | flag, 0, 0);
        }
    }
    for (GuiWindow *c = GUI_WIN_PREV((GuiWindow *)&win->children.last); (LecNode *)c != (LecNode *)&win->children;
         c = GUI_WIN_PREV(c))
        Win_Redraw(c, rect, flag);
}
RE_HOOK(0x00566F70, Win_Redraw);

// 005671ee: copies the surfaces of the window tree below `win` to the screen. `rects` (room for 0x26d entries)
// holds the `*count` screen rectangles still to be drawn, frontmost windows first: a window that draws into its own
// bitmap is presented clipped to every rectangle when it is `top` (the window whose tree this is), and its area is
// cut out of the remaining rectangles (up to four pieces appended to the list; nothing is added once the list is
// full).
void __cdecl Win_UpdateRegion(GuiWindow *win, GuiWindow *top, InsaneRect *rects, s32 *count, s32 flag)
{
    if (*count == 0)
        return;
    if (win->flags & GWF_DESTROYED)
        return;
    for (GuiWindow *c = GUI_WIN_FIRST_CHILD(win); c != GUI_WIN_CHILD_END(win); c = GUI_WIN_NEXT(c))
        Win_UpdateRegion(c, top == win ? c : top, rects, count, flag);
    if (win->bitmap == 0)
        return;
    if (win->flags & GWF_IN_PARENT)
        return;
    if (win == top) {
        for (s32 i = 0; i < *count; i++) {
            InsaneRect part;
            if (Rect_Intersect(&part, &rects[i], &win->screenRect) == 0)
                g_svcVideo->Present(win->bitmap, win->screenRect.x - win->surfaceRect.x,
                                    win->screenRect.y - win->surfaceRect.y, &part);
        }
    }
    for (s32 left = *count; left != 0; left--, (*count)--) {
        if ((u32)*count < 0x26d) {
            InsaneRect *r0 = &rects[0];
            InsaneRect *w = &win->screenRect;
            s32 d = w->y - r0->y;
            if (d > 0) { // part above the window
                rects[*count] = *r0;
                rects[*count].h = d;
                if (Rect_Intersect(&rects[*count], &rects[*count], r0) == 0)
                    (*count)++;
            }
            d = ((r0->y + r0->h) - w->y) - w->h;
            if (d > 0) { // below
                rects[*count] = *r0;
                rects[*count].y = w->y + w->h;
                rects[*count].h = d;
                if (Rect_Intersect(&rects[*count], &rects[*count], r0) == 0)
                    (*count)++;
            }
            d = w->x - r0->x;
            if (d > 0) { // left
                rects[*count] = *w;
                rects[*count].x = r0->x;
                rects[*count].w = d;
                if (Rect_Intersect(&rects[*count], &rects[*count], r0) == 0)
                    (*count)++;
            }
            d = ((r0->x + r0->w) - w->x) - w->w;
            if (d > 0) { // right
                rects[*count] = *w;
                rects[*count].x = w->x + w->w;
                rects[*count].w = d;
                if (Rect_Intersect(&rects[*count], &rects[*count], r0) == 0)
                    (*count)++;
            }
        }
        memmove(&rects[0], &rects[1], (*count - 1) << 4);
    }
}
RE_HOOK(0x005671EE, Win_UpdateRegion);

// 005675fd: GUI+0x30: makes `win` the focus window (0 = the most recent other window of the 50 entry history).
// The activated window goes to the front of its siblings (unless GWF_BACK), the old and the new focus window are
// repainted and the union of their rectangles is updated. Returns -1 when win was 0 and no other window exists.
s32 __cdecl Win_ActivatePrevious(GuiWindow *win)
{
    if (win == 0) {
        s32 pos = g_focusHistoryPos;
        for (s32 i = 1; i < GUI_FOCUS_HISTORY; i++) {
            pos--;
            if (pos < 0)
                pos = GUI_FOCUS_HISTORY - 1;
            if (g_focusHistory[pos] != 0 && g_focusHistory[pos] != g_guiFocus) {
                win = g_focusHistory[pos];
                g_focusHistory[g_focusHistoryPos] = win;
                g_focusHistoryPos++;
                if (g_focusHistoryPos > GUI_FOCUS_HISTORY - 1)
                    g_focusHistoryPos = 0;
                break;
            }
        }
    } else {
        g_focusHistory[g_focusHistoryPos] = win;
        g_focusHistoryPos++;
        if (g_focusHistoryPos > GUI_FOCUS_HISTORY - 1)
            g_focusHistoryPos = 0;
    }
    if (win == 0)
        return -1;
    GuiWindow *old = win;
    if (old->flags & GWF_CAPTURE)
        g_guiCapture = old;
    if (old == g_guiFocus)
        return 0;
    if (old != 0 && old->parent != 0 && (old->flags & GWF_BACK) == 0) {
        LecList_Remove(&old->node);
        LecList_Insert(&old->node, (LecNode *)&old->parent->children, 0);
    }
    GuiWindow *nw = old;
    old = g_guiFocus;
    g_guiFocus = nw;
    if (old != 0)
        Win_Invalidate(old, 0, 0);
    if (g_guiFocus != 0)
        Win_Invalidate(g_guiFocus, 0, 0);
    if (old != 0 && g_guiFocus != 0) {
        InsaneRect u;
        Rect_Union(&u, &g_guiFocus->screenRect, &old->screenRect);
        Win_Update(0, &u, 0);
    } else if (g_guiFocus != 0) {
        Win_Update(0, &g_guiFocus->screenRect, 0);
    } else if (old != 0) {
        Win_Update(0, &old->screenRect, 0);
    }
    return 0;
}
RE_HOOK(0x005675FD, Win_ActivatePrevious);
