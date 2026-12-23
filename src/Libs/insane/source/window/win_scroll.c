// Libs/insane/source/window/win_scroll.c: the scroll bar control (kind 0x28 horizontal, 0x29 vertical; created by
// Win_CreateScrollBar, record DlgScrollCtl, src/Libs/insane/source/window/dialog.h). A bevelled track with a thumb and an arrow button at
// each end. Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW).
#include "re/hook.h"
#include "Libs/insane/source/window/dialog.h"

// Notification codes sent with message 5 to the owner: 5 = nothing happened (never sent), 6 = thumb drag ended,
// 7 = thumb moved while dragging, 8 = page click, 9 = right / bottom arrow, 0xa = left / top arrow, 0x1f / 0x20 = one
// repeat step of the right / bottom / left / top arrow while the button is held.

// Original quirk: the glyph is drawn by DrawChar with a 'char' argument, so only the low byte of the pushed value counts.
// Time the original waits (timer service +0x14) before the arrow auto repeat starts and each repeat: 0x48d37 (unit and
// meaning of this service not known, it is called "Sleep" in GuiTimerSvc).
#define SCROLL_REPEAT_DELAY 0x48d37

// 0055ddd0: paints the bar and lays out its rectangles (thumb, track, arrow1 = left / top, arrow2 = right / bottom,
// all in surface coordinates; the mouse code reads them). Two nested bevels frame the bar, the arrows are squares of
// the bar's thickness at the far end, the thumb is at least as long as an arrow is wide.
static void __cdecl Win_ScrollBarPaint(GuiWindow *win, DlgScrollCtl *ctl, InsaneRect *clip, u32 unused)
{
    (void)unused;
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    s32 thumbPressed = ctl->thumbPressed;
    const u8 *c = ctl->colors->c;
    Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
    x++;
    y++;
    w -= 2;
    h -= 2;
    Bitmap_FillFrame(bm, clip, x, y, w, h, c[3], c[1], c[0]);
    x++;
    y++;
    w -= 2;
    h -= 2;
    char glyph1, glyph2;
    if (ctl->kind == 0x28) {
        w -= h << 1; // the arrows take two squares at the right end
        s32 len = ctl->pageDen != 0 ? (w * ctl->pageNum) / ctl->pageDen : w;
        if (len < h)
            len = h;
        s32 pos = ctl->range != 0 ? x + (ctl->value * (w - len)) / ctl->range : x;
        ctl->track.x = x; ctl->track.y = y; ctl->track.w = w; ctl->track.h = h;
        ctl->thumb = ctl->track;
        ctl->thumb.x = pos;
        ctl->thumb.w = len;
        ctl->arrow1 = ctl->track;
        ctl->arrow1.x = x + w;
        ctl->arrow1.w = h;
        ctl->arrow2 = ctl->track;
        ctl->arrow2.x = x + w + h;
        ctl->arrow2.w = h;
        glyph1 = 0x1d;
        glyph2 = 0x1e;
    } else {
        h -= w << 1;
        s32 len = ctl->pageDen != 0 ? (h * ctl->pageNum) / ctl->pageDen : h;
        if (len < w)
            len = w;
        s32 pos = ctl->range != 0 ? y + (ctl->value * (h - len)) / ctl->range : y;
        ctl->track.x = x; ctl->track.y = y; ctl->track.w = w; ctl->track.h = h;
        ctl->thumb = ctl->track;
        ctl->thumb.y = pos;
        ctl->thumb.h = len;
        ctl->arrow1 = ctl->track;
        ctl->arrow1.y = y + h;
        ctl->arrow1.h = w;
        ctl->arrow2 = ctl->track;
        ctl->arrow2.y = y + h + w;
        ctl->arrow2.h = w;
        glyph1 = 0x1b;
        glyph2 = 0x1c;
    }
    // thumb: sunken while it is dragged
    Bitmap_FillFrame(bm, clip, ctl->thumb.x, ctl->thumb.y, ctl->thumb.w, ctl->thumb.h, thumbPressed ? c[3] : c[0], c[1],
                     thumbPressed ? c[0] : c[3]);
    Bitmap_FillFrame(bm, clip, ctl->arrow1.x, ctl->arrow1.y, ctl->arrow1.w, ctl->arrow1.h,
                     ctl->arrow1Pressed ? c[3] : c[0], c[1], ctl->arrow1Pressed ? c[0] : c[3]);
    g_svcText->DrawChar(g_guiFont, bm, clip, ctl->arrow1.x + (ctl->arrow1.w - g_guiFontW) / 2,
                        ctl->arrow1.y + (ctl->arrow1.h - g_guiFontH) / 2, c[4 + (ctl->arrow1Pressed != 0)], c[1], 0,
                        glyph1);
    Bitmap_FillFrame(bm, clip, ctl->arrow2.x, ctl->arrow2.y, ctl->arrow2.w, ctl->arrow2.h,
                     ctl->arrow2Pressed ? c[3] : c[0], c[1], ctl->arrow2Pressed ? c[0] : c[3]);
    g_svcText->DrawChar(g_guiFont, bm, clip, ctl->arrow2.x + (ctl->arrow2.w - g_guiFontW) / 2,
                        ctl->arrow2.y + (ctl->arrow2.h - g_guiFontH) / 2, c[4 + (ctl->arrow2Pressed != 0)], c[1], 0,
                        glyph2);
}
RE_HOOK(0x0055DDD0, Win_ScrollBarPaint);

static inline s32 ScrollClamp(s32 v, s32 range)
{
    if (v > range)
        return range;
    return v < 0 ? 0 : v;
}

// 0055e41f: mouse down (p1, p2 = screen position of the click, buttons = state at the click). Ends the click with one
// owner notification (code 6 drag, 8 page, 9 / 0xa arrow) when the value changed. The thumb drag and the arrow auto
// repeat run their own loops on the mouse service until the button is released.
static void __cdecl Win_ScrollBarMouse(GuiWindow *win, DlgScrollCtl *ctl, s32 x, s32 y, s32 buttons, s32 prev)
{
    (void)prev;
    s32 startValue = ctl->value;
    s32 code = 5; // 5 = no click was acted on
    if (buttons != 0) {
        s32 cx = x + win->surfaceRect.x - win->screenRect.x;
        s32 cy = y + win->surfaceRect.y - win->screenRect.y;
        if (cx >= ctl->thumb.x && cx < ctl->thumb.x + ctl->thumb.w && cy >= ctl->thumb.y &&
            cy < ctl->thumb.y + ctl->thumb.h) {
            s32 lastValue = -1, origin = ctl->value;
            s32 mx, my;
            if (((ctl->kind == 0x28 && ctl->track.w != ctl->thumb.w) || (ctl->kind == 0x29 && ctl->track.h != ctl->thumb.h)) &&
                ctl->range != 0) {
                while (buttons != 0) {
                    g_svcMouse->GetState(&mx, &my, &buttons, 0);
                    if (ctl->kind == 0x28)
                        ctl->value = origin + ((mx - x) * ctl->range) / (ctl->track.w - ctl->thumb.w);
                    else
                        ctl->value = origin + ((my - y) * ctl->range) / (ctl->track.h - ctl->thumb.h);
                    ctl->value = ScrollClamp(ctl->value, ctl->range);
                    if (ctl->value != lastValue) {
                        lastValue = ctl->value;
                        if (ctl->notify != 0)
                            ctl->notify(win, GMSG_NOTIFY, 7, ctl->cookie, ctl->value, origin, ctl->range, 0);
                        ctl->thumbPressed = 1;
                        Win_Invalidate(win, 0, 0);
                        Win_Update(win, 0, 0);
                        ctl->thumbPressed = 0;
                    }
                }
            }
            code = 6;
        } else if (cx >= ctl->track.x && cx < ctl->track.x + ctl->track.w && cy >= ctl->track.y &&
                   cy < ctl->track.y + ctl->track.h && ctl->pageDen != 0) {
            // page click: towards the click, one page = range * pageNum / pageDen
            s32 after = ctl->kind == 0x28 ? cx > ctl->thumb.x + ctl->thumb.w / 2 : cy > ctl->thumb.y + ctl->thumb.h / 2;
            if (after)
                ctl->value += (ctl->pageNum * ctl->range) / ctl->pageDen;
            else
                ctl->value -= (ctl->pageNum * ctl->range) / ctl->pageDen;
            ctl->value = ScrollClamp(ctl->value, ctl->range);
            code = 8;
        } else if (cx >= ctl->arrow1.x && cx < ctl->arrow1.x + ctl->arrow1.w && cy >= ctl->arrow1.y &&
                   cy < ctl->arrow1.y + ctl->arrow1.h) {
            ctl->arrow1Pressed = 1;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
            s32 before = ctl->value;
            do {
                ctl->value -= ctl->step;
                if (ctl->value < 0)
                    ctl->value = 0;
                if (ctl->notify != 0)
                    ctl->notify(win, GMSG_NOTIFY, 0x20, ctl->cookie, ctl->value, before, ctl->range, 0);
                Win_Invalidate(win, 0, 0);
                Win_Update(win, 0, 0);
                g_svcMouse->GetState(0, 0, &buttons, 0);
                if (buttons != 0) {
                    g_svcTimer->Sleep(SCROLL_REPEAT_DELAY);
                    g_svcMouse->GetState(0, 0, &buttons, 0);
                }
            } while (buttons != 0);
            ctl->arrow1Pressed = 0;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
            code = 0xa;
        } else if (cx >= ctl->arrow2.x && cx < ctl->arrow2.x + ctl->arrow2.w && cy >= ctl->arrow2.y &&
                   cy < ctl->arrow2.y + ctl->arrow2.h) {
            ctl->arrow2Pressed = 1;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
            s32 before = ctl->value;
            do {
                ctl->value += ctl->step;
                if (ctl->value > ctl->range)
                    ctl->value = ctl->range;
                if (ctl->notify != 0)
                    ctl->notify(win, GMSG_NOTIFY, 0x1f, ctl->cookie, ctl->value, before, ctl->range, 0);
                Win_Invalidate(win, 0, 0);
                Win_Update(win, 0, 0);
                g_svcMouse->GetState(0, 0, &buttons, 0);
                if (buttons != 0) {
                    g_svcTimer->Sleep(SCROLL_REPEAT_DELAY);
                    g_svcMouse->GetState(0, 0, &buttons, 0);
                }
            } while (buttons != 0);
            ctl->arrow2Pressed = 0;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
            code = 9;
        }
    }
    if (ctl->notify != 0 && code != 5 && ctl->value != startValue)
        ctl->notify(win, GMSG_NOTIFY, code, ctl->cookie, ctl->value, startValue, ctl->range, 0);
    if (code != 5) {
        Win_Invalidate(win, 0, 0);
        Win_Update(win, 0, 0);
    }
}
RE_HOOK(0x0055E41F, Win_ScrollBarMouse);

// 0055dc3a: class proc. Message 0xb sets the bar from the owner: a = 0xf position and range (p1, p2), 0x10 page
// numerator and denominator, 0x11 step; any other code returns 1 without a repaint.
s32 __cdecl Win_ScrollBarProc(GuiWindow *win, s32 msg, s32 a, intptr_t user, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4)
{
    DlgScrollCtl *ctl = win->classData;
    s32 res = 0;
    if (GuiCtl_Prehook(win, ctl->notify, ctl->cookie, msg, a, p1, p2, p3, p4, &res))
        return 1;
    switch (msg) {
    case GMSG_PAINT:
        Win_ScrollBarPaint(win, ctl, (InsaneRect *)p1, p2);
        if ((ctl->flags & 0x10) != 0 && ctl->notify != 0)
            ctl->notify(win, GMSG_PAINTED, a, ctl->cookie, p1, p2, p3, p4);
        return 2;
    case GMSG_MOUSE_DOWN:
        Win_ScrollBarMouse(win, ctl, p1, p2, p3, p4);
        return 2;
    case GMSG_COMMAND:
        switch (a) {
        case 0xf:
            ctl->value = p1;
            ctl->range = p2;
            break;
        case 0x10:
            ctl->pageNum = p1;
            ctl->pageDen = p2;
            break;
        case 0x11:
            ctl->step = p1;
            break;
        default:
            return 1;
        }
        Win_Invalidate(win, 0, 0);
        Win_Update(win, 0, 0);
        return 1;
    default:
        return res;
    }
}
RE_HOOK(0x0055DC3A, Win_ScrollBarProc);
