// Libs/insane/source/window/win_palette.c: the colour grid control ("list" in the GUI service table, created by
// Win_CreatePalette): 16 x 16 cells, cell n shows palette colour n (n = column * 16 + row). Colours from `first` on
// (`count` of them) can be marked with the mouse; a marked cell gets a bar at its right side. Decompiled from ROGUE
// SQUADRON.EXE v1.0. Record: GuiPaletteCtl (src/Libs/insane/source/window/window.h).
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/window/window.h"

// 00563591: paints the grid. Cells outside [first, first + count) are drawn as a 2 x 2 checker of the frame colour and
// their palette colour; colours inside are solid, with a vertical bar in the text colour at the right edge when marked.
// Flag 2 (disabled) draws the frame without the bevel colours. The palette is read as colors[n] with n up to 255: the
// record's colour pointer is the whole table here, not just the eight control colours.
static void __cdecl Win_PalettePaint(GuiWindow *win, GuiPaletteCtl *ctl, InsaneRect *clip, u32 flags)
{
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    const u8 *c = (const u8 *)ctl->colors;
    if (flags & GPF_DISABLED) {
        Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[0]);
        Bitmap_FillFrame(bm, clip, x + 2, y + 2, w - 4, h - 4, c[0], c[1], c[0]);
    } else {
        Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
        Bitmap_FillFrame(bm, clip, x + 2, y + 2, w - 4, h - 4, c[3], c[2], c[0]);
    }
    s32 idx = 0;
    for (s32 col = 0; col < 16; col++) {
        for (s32 row = 0; row < 16; row++, idx++) {
            s32 cx = ctl->gridX + col * ctl->cellW + 1;
            s32 cy = ctl->gridY + row * ctl->cellH;
            if (idx < ctl->first || idx >= ctl->first + ctl->count) {
                u8 pat[4] = {c[1], c[idx], c[idx], c[1]};
                Bitmap_FillPattern(bm, clip, cx, cy, ctl->cellW - 4, ctl->cellH - 1, pat, 2, 2);
            } else {
                Bitmap_FillRect(bm, clip, cx, cy, ctl->cellW - 4, ctl->cellH - 1, idx);
                if (ctl->marks[idx - ctl->first] != 0) {
                    Bitmap_VLine(bm, clip, ctl->gridX + (col + 1) * ctl->cellW - 2, cy, ctl->cellH - 1, c[4]);
                    Bitmap_VLine(bm, clip, ctl->gridX + (col + 1) * ctl->cellW - 1, cy + 1, ctl->cellH - 3, c[4]);
                }
            }
        }
    }
}
RE_HOOK(0x00563591, Win_PalettePaint);

// 00563952: mouse down at (x, y) (surface coordinates, buttons = p3: bit 1 = column select). A plain click toggles the
// cell under the mouse, as long as fewer than `maxMarked` are marked (with maxMarked == 1 all marks are cleared
// first, so it behaves like a radio group). A click with bit 1 marks the free cells of the whole column (up to the
// limit) or, when it could not mark any, clears the column. A click on a cell repaints and reports the new state to
// the owner: notify(win, 6, 0xb, cookie, marks, cell index). Quirk kept: a cell past `count` still
// repaints and notifies (index >= count).
static void __cdecl Win_PaletteClick(GuiWindow *win, GuiPaletteCtl *ctl, s32 x, s32 y, s32 buttons, s32 prev)
{
    s32 idx = -1;
    x -= win->screenRect.x - win->surfaceRect.x;
    y -= win->screenRect.y - win->surfaceRect.y;
    x = (x - ctl->gridX) / ctl->cellW;
    y = (y - ctl->gridY) / ctl->cellH;
    if (ctl->maxMarked == 1)
        memset(ctl->marks, 0, ctl->count);
    s32 marked = 0;
    for (s32 i = 0; i < ctl->count; i++) {
        if (ctl->marks[i] != 0)
            marked++;
    }
    if (x >= 0 && y >= 0 && x < 16 && y < 16) {
        idx = x * 16 + y - ctl->first;
        if (idx >= 0 && idx < ctl->count) {
            if (buttons & 2) {
                s32 base = ((idx + ctl->first) & ~0xf) - ctl->first;
                s32 any = 0;
                for (s32 k = 0; k < 16; k++) {
                    s32 n = base + k;
                    if (n >= 0 && n < ctl->count && ctl->marks[n] == 0 && marked < ctl->maxMarked) {
                        ctl->marks[n] = 1;
                        marked++;
                        any = 1;
                    }
                }
                if (!any) {
                    for (s32 k = 0; k < 16; k++) {
                        s32 n = base + k;
                        if (n >= 0 && n < ctl->count)
                            ctl->marks[n] = 0;
                    }
                }
            } else if (ctl->marks[idx] != 0 || marked < ctl->maxMarked) {
                ctl->marks[idx] = ctl->marks[idx] == 0;
            }
        }
    }
    if (idx >= 0) {
        Win_Invalidate(win, 0, 0);
        Win_Update(win, 0, 0);
        if (ctl->notify != 0)
            ctl->notify(win, 6, 0xb, ctl->cookie, (intptr_t)ctl->marks, idx, 0, 0);
    }
}
RE_HOOK(0x00563952, Win_PaletteClick);

// 00563388: class proc of the colour grid. Message 4 (reshape) recomputes the cell size (at least 1 pixel) and centres
// the grid in the new rectangle p2 (x, y, w, h, relative to the surface).
s32 __cdecl Win_PaletteProc(GuiWindow *win, s32 msg, s32 a, intptr_t user, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4)
{
    GuiPaletteCtl *ctl = win->classData;
    s32 res = 0;
    if (GuiCtl_Prehook(win, ctl->notify, ctl->cookie, msg, a, p1, p2, p3, p4, &res))
        return 1;
    switch (msg) {
    case GMSG_PAINT:
        Win_PalettePaint(win, ctl, (InsaneRect *)p1, p2);
        if ((ctl->flags & 0x10) != 0 && ctl->notify != 0)
            ctl->notify(win, GMSG_PAINTED, a, ctl->cookie, p1, p2, p3, p4);
        return 2;
    case GMSG_RESHAPE: {
        const InsaneRect *r = (const InsaneRect *)p2;
        s32 x = r->x, y = r->y, w = r->w, h = r->h;
        ctl->cellW = (w - 8) / 16 < 1 ? 1 : (w - 8) / 16;
        ctl->cellH = (h - 8) / 16 < 1 ? 1 : (h - 8) / 16;
        ctl->gridX = x + (w - ctl->cellW * 16) / 2;
        ctl->gridY = y + (h - ctl->cellH * 16) / 2;
        return 2;
    }
    case GMSG_MOUSE_DOWN:
        Win_PaletteClick(win, ctl, p1, p2, p3, p4);
        return 2;
    default:
        return res;
    }
}
RE_HOOK(0x00563388, Win_PaletteProc);
