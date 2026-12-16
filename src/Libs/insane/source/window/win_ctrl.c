// Libs/insane/source/window/win_ctrl.c: class procedures of the simple GUI controls: buttons (push, toggle), frames,
// captions and dialog windows (title bar, close button, move and resize drags). Decompiled from ROGUE SQUADRON.EXE
// v1.0 (assert path F:\btm\INSANE\source\WINDOW\Winobj.c family). Records: include/fett/window.h. The Win_Create*
// functions that attach these procs are in win_create.c.
//
// Every class proc starts the same way: the owner callback (record +4) sees the message first; 1 = handled
// (returned at once), any other value is remembered and returned when the proc does not return something itself.
#include <string.h>

#include "re/hook.h"
#include "fett/window.h"

RE_FUNC(0x005B8D30, void, __cdecl, Bitmap_FillFrame, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 c0, s32 c1, s32 c2));
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, s32 color));
RE_FUNC(0x00531BEE, void, __cdecl, Bitmap_HLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, s32 color));
RE_FUNC(0x00531D2C, void, __cdecl, Bitmap_VLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, s32 color));
RE_FUNC(0x005309E0, void, __cdecl, Bitmap_DrawLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 color));
RE_FUNC(0x005B9190, void, __cdecl, Bitmap_DrawPatternLine, (InsaneBitmap * bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, s32 patLen, const u8 *pat, s32 mask));
// 00565729: waits for the button / hotkey to be released (named Win_RunModal in dlg_small.c)
RE_FUNC(0x00565729, void, __cdecl, Win_ButtonPress, (GuiWindow * win, GuiButtonCtl *ctl, s32 x, s32 y, s32 buttons, s32 prev));

// Runs the owner callback of a control first: returns 1 when it handled the message (res = 1), else the callback's
// value in *res (0 without callback).
static inline s32 GuiCtl_Prehook(GuiWindow *win, GuiNotifyFn notify, s32 cookie, s32 msg, s32 a, s32 p1, s32 p2, s32 p3, s32 p4, s32 *res)
{
    if (notify != 0) {
        s32 r = notify(win, msg, a, cookie, p1, p2, p3, p4);
        if (r == 1)
            return 1;
        if (r != *res)
            *res = r;
    }
    return 0;
}

// 00565105: toggle button (kind 0x15) paint. Flat frame in two bevels, filled when on (flag 0x10000), the label
// centred. `flags`: GPF_* bits (2 = disabled look).
static void Win_ToggleButtonPaint(GuiWindow *win, GuiButtonCtl *ctl, InsaneRect *clip, u32 flags)
{
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    s32 on = (ctl->flags & 0x10000) != 0;
    s32 dis = (flags & GPF_DISABLED) != 0;
    const u8 *c = ctl->colors->c;
    Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[dis ? 0 : 3]);
    Bitmap_FillFrame(bm, clip, x + 2, y + 2, w - 4, h - 4, c[dis ? 0 : 3], c[1], c[0]);
    if (on)
        Bitmap_FillRect(bm, clip, x + 4, y + 4, w - 8, h - 8, c[4]);
    if (ctl->text[0] != 0) {
        s32 tx = x + (w >> 1);
        s32 ty = y + (h >> 1);
        if (ctl->text[0] == GCK_SCROLL_UP || ctl->text[0] == GCK_SCROLL_DOWN)
            tx--;
        g_svcText->DrawString(g_guiFont, bm, clip, tx, ty, c[on + 4], c[on ? 4 : 1], 0x41, clip, ctl->text);
        if (ctl->underX >= 0)
            Bitmap_HLine(bm, clip, x + ctl->underX, y + ctl->underY, ctl->underW, c[on + 4]);
    }
}

// 00565345: push button (kind 0x14) paint. flags: 1 = pressed, 2 = disabled look, the control flags 2 / 4 add a
// second / third bevel (default button, focus).
static void Win_PushButtonPaint(GuiWindow *win, GuiButtonCtl *ctl, InsaneRect *clip, u32 flags)
{
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    s32 pressed = (flags & GPF_PRESSED) != 0;
    s32 dis = (flags & GPF_DISABLED) != 0;
    const u8 *c = ctl->colors->c;
    if (dis)
        Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[0]);
    else if (pressed)
        Bitmap_FillFrame(bm, clip, x, y, w, h, c[3], c[1], c[0]);
    else
        Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
    if (ctl->flags & 2)
        Bitmap_FillFrame(bm, clip, x + 2, y + 2, w - 4, h - 4, c[0], c[1], c[3]);
    if (ctl->flags & 4) {
        Bitmap_FillFrame(bm, clip, x + 2, y + 2, w - 4, h - 4, c[0], c[3], c[3]);
        Bitmap_FillFrame(bm, clip, x + 4, y + 4, w - 8, h - 8, c[3], c[1], c[0]);
    }
    if (ctl->text[0] != 0) {
        s32 tx = x + (w >> 1);
        s32 ty = y + (h >> 1);
        if (ctl->text[0] == GCK_SCROLL_UP || ctl->text[0] == GCK_SCROLL_DOWN)
            tx--;
        s32 fg = dis ? 0 : pressed + 4;
        g_svcText->DrawString(g_guiFont, bm, clip, tx, ty, c[fg], c[1], 0x41, clip, ctl->text);
        if (ctl->underX >= 0) {
            if (ctl->key & 0x6000) { // dotted underline
                u8 pat[2] = {c[fg], 0xff};
                Bitmap_DrawPatternLine(bm, clip, x + ctl->underX, y + ctl->underY, x + ctl->underX + ctl->underW,
                                       y + ctl->underY, 2, pat, 0xff);
            } else {
                Bitmap_HLine(bm, clip, x + ctl->underX, y + ctl->underY, ctl->underW, c[fg]);
            }
        }
    }
}

// 00565849: sets the label and hotkey of a button. The hotkey (bits 0x2000 / 0x4000 are style flags and not part of
// the key) is searched case-insensitively in the label, skipping the markup escapes ^fXX, ^cXXX, ^l and ^^; its
// underline position is computed from the TEXT service, centred like the label.
static void Win_ButtonSetText(GuiWindow *win, GuiButtonCtl *ctl, const char *text, s32 key)
{
    s32 winW = win->screenRect.w;
    s32 winH = win->screenRect.h;
    ctl->text = text;
    ctl->key = key;
    key &= ~0x2000 & ~0x4000;
    ctl->underX = -1;
    if (key == 0 || key >= 0x100 || ctl->text == 0)
        return;
    const char *p = ctl->text;
    for (;; p++) {
        if (*p == 0)
            break;
        if (*p == '^') {
            if (p[1] == 'f' && p[2] != 0 && p[3] != 0)
                p += 3;
            else if (p[1] == 'c' && p[2] != 0 && p[3] != 0 && p[4] != 0)
                p += 4;
            else if (p[1] == 'l')
                p += 1;
            else if (p[1] == '^')
                p += 1;
        } else if (*p == key || *p == ((key >= 'a' && key <= 'z') ? key - 0x20 : key)) {
            break;
        }
    }
    if (*p == 0)
        return;
    ctl->underX = g_svcText->GetWidthN(g_guiFont, ctl->text, p - ctl->text);
    ctl->underW = g_svcText->GetWidthN(g_guiFont, ctl->text, p - ctl->text + 1);
    ctl->underW -= ctl->underX;
    s32 tw = g_svcText->GetWidth(g_guiFont, ctl->text);
    ctl->underX += (-tw) / 2 + winW / 2;
    s32 th = g_svcText->GetHeight(g_guiFont, ctl->text);
    ctl->underY = winH / 2 + th / 2;
    if (ctl->underW < 4) {
        ctl->underX -= (4 - ctl->underW) / 2;
        ctl->underW = 4;
    }
}

// 00564e23: class proc of the button controls (kind 0x14 push, 0x15 toggle).
s32 __cdecl Win_ButtonProc(GuiWindow *win, s32 msg, s32 a, s32 user, s32 p1, s32 p2, s32 p3, s32 p4)
{
    GuiButtonCtl *ctl = win->classData;
    s32 res = 0;
    if (GuiCtl_Prehook(win, ctl->notify, ctl->cookie, msg, a, p1, p2, p3, p4, &res))
        return 1;
    switch (msg) {
    case GMSG_PAINT:
        if (ctl->kind == GCK_TOGGLE_BUTTON)
            Win_ToggleButtonPaint(win, ctl, (InsaneRect *)p1, p2);
        else if (ctl->kind == GCK_PUSH_BUTTON)
            Win_PushButtonPaint(win, ctl, (InsaneRect *)p1, p2);
        if ((ctl->flags & 0x10) != 0 && ctl->notify != 0)
            ctl->notify(win, GMSG_PAINTED, a, ctl->cookie, p1, p2, p3, p4);
        return 2;
    case GMSG_MOUSE_DOWN:
        if (ctl->kind == GCK_TOGGLE_BUTTON)
            Win_ToggleControl(win, (u8 *)ctl);
        else if (ctl->kind == GCK_PUSH_BUTTON)
            Win_ButtonPress(win, ctl, p1, p2, p3, p4);
        return 2;
    case GMSG_KEY:
        if (ctl->key == 0 || p1 != ctl->key)
            return res;
        if (ctl->kind == GCK_TOGGLE_BUTTON)
            Win_ToggleControl(win, (u8 *)ctl);
        else if (ctl->kind == GCK_PUSH_BUTTON)
            Win_ButtonPress(win, ctl, 0, 0, 0, 0);
        return 1;
    case GMSG_RESHAPE:
        Win_ButtonSetText(win, ctl, ctl->text, ctl->key);
        return 2;
    case GMSG_COMMAND:
        if (a == 0x12) { // new text and hotkey
            Win_ButtonSetText(win, ctl, (const char *)p1, p2);
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
        } else if (a == 0x1d) { // set the toggle state
            if (p1 != 0)
                ctl->flags |= 0x10000;
            else
                ctl->flags &= ~0x10000u;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
        }
        return 1;
    default:
        return res;
    }
}
RE_HOOK(0x00564E23, Win_ButtonProc);

// 00564739: class proc of the frame control (Win_CreateText): a bevel in the control's three colour indices,
// filled when the kind is 0x6f. Message 0 only, no owner callback.
s32 __cdecl Win_FrameProc(GuiWindow *win, s32 msg, s32 a, s32 user, s32 p1, s32 p2, s32 p3, s32 p4)
{
    GuiFrameCtl *ctl = win->classData;
    if (msg != GMSG_PAINT)
        return 0;
    InsaneRect *clip = (InsaneRect *)p1;
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    const u8 *c = ctl->colors->c;
    if (ctl->kind == GCK_FRAME_FILLED) {
        Bitmap_FillFrame(bm, clip, x, y, w, h, c[ctl->lightIdx], c[ctl->midIdx], c[ctl->darkIdx]);
    } else {
        Bitmap_HLine(bm, clip, x, y, w, c[ctl->lightIdx]);
        Bitmap_HLine(bm, clip, x, y + h - 1, w, c[ctl->darkIdx]);
        Bitmap_VLine(bm, clip, x, y, h, c[ctl->lightIdx]);
        Bitmap_VLine(bm, clip, x + w - 1, y, h, c[ctl->darkIdx]);
    }
    return 1;
}
RE_HOOK(0x00564739, Win_FrameProc);

// 00564a99: class proc of the caption / picture control (Win_CreatePicture): draws the text (bits 0 / 1 of the
// text flags centre / right align it on the window's x) and re-resolves its requested position on a reshape
// (message 4 writes the window's own rectangle through p1 and returns 1).
s32 __cdecl Win_PictureProc(GuiWindow *win, s32 msg, s32 a, s32 user, s32 p1, s32 p2, s32 p3, s32 p4)
{
    GuiPictureCtl *ctl = win->classData;
    if (msg == GMSG_PAINT) {
        InsaneRect *clip = (InsaneRect *)p1;
        s32 x = win->surfaceRect.x;
        if (ctl->textFlags & 1)
            x += win->surfaceRect.w / 2;
        else if (ctl->textFlags & 2)
            x += win->surfaceRect.w;
        g_svcText->DrawString(g_guiFont, win->surface, clip, x, win->surfaceRect.y, ctl->colors->c[ctl->fgIdx],
                              ctl->colors->c[ctl->bgIdx], ctl->textFlags, clip, ctl->text);
        return 1;
    }
    if (msg == GMSG_RESHAPE) {
        InsaneRect *r = (InsaneRect *)p1;
        r->x = ctl->x0;
        r->y = ctl->y0;
        u32 rf = ((ctl->flags & 0x4000) ? GWF_IN_CLIENT : 0) | ((ctl->flags & 0x40) ? GWF_X_PERCENT : 0) |
                 ((ctl->flags & 0x80) ? GWF_Y_PERCENT : 0) | ((ctl->flags & 0x1000) ? GWF_X_FROM_RIGHT : 0) |
                 ((ctl->flags & 0x2000) ? GWF_Y_FROM_BOTTOM : 0);
        Win_ResolveRect(&r->x, &r->y, &r->w, &r->h, (GuiWindow *)p3, rf);
        if (ctl->textFlags & 1)
            r->x -= r->w / 2;
        else if (ctl->textFlags & 2)
            r->x -= r->w;
        return 1;
    }
    return 0;
}
RE_HOOK(0x00564A99, Win_PictureProc);

// 005662c3: paints a dialog: raised outer frame, title bar (filled, or beveled with flag 0x10000) with the title
// text, the inner sunken area (a second bevel with flag 2) and the resize grip in the corner (flag 0x20000).
// `flags` bit 4 = the window is the active one (title in colours 6 / 2).
static void Win_DialogPaint(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 flags, GuiDialogCtl *ctl)
{
    const u8 *c = ctl->colors->c;
    u8 fg, bg;
    Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
    if (flags & GPF_FOCUS) {
        fg = c[6];
        bg = c[2];
    } else {
        fg = c[4];
        bg = c[1];
    }
    if (ctl->flags & 0x10000)
        Bitmap_FillFrame(bm, clip, x + ctl->borderLeft, y + 3, w - ctl->borderLeft - ctl->borderRight, ctl->titleBarH - 5,
                         c[3], bg, c[0]);
    else
        Bitmap_FillRect(bm, clip, x + ctl->borderLeft, y + 3, w - ctl->borderLeft - ctl->borderRight, ctl->titleBarH - 5, bg);
    Bitmap_FillFrame(bm, clip, x + ctl->borderLeft, y + ctl->titleBarH, w - ctl->borderLeft - ctl->borderRight,
                     h - ctl->titleBarH - ctl->borderBottom, c[3], c[1], c[0]);
    if (ctl->flags & 2)
        Bitmap_FillFrame(bm, clip, x + ctl->borderLeft + 2, y + ctl->titleBarH + 2, w - ctl->borderLeft - ctl->borderRight - 4,
                         h - ctl->titleBarH - ctl->borderBottom - 4, c[3], c[2], c[0]);
    if (ctl->title != 0)
        g_svcText->DrawString(g_guiFont, bm, clip, x + ctl->titleBarH / 2,
                              y + (ctl->titleBarH - ctl->titleTextH) / 2 + 1, fg, bg, 0, clip, ctl->title);
    if (ctl->flags & 0x20000) {
        Bitmap_FillFrame(bm, clip, x + w - ctl->borderRight - 1, y + h - 0x15, ctl->borderRight, 0x14, c[3], c[1], c[0]);
        Bitmap_FillFrame(bm, clip, x + w - 0x15, y + h - ctl->borderBottom - 1, 0x14, ctl->borderBottom, c[3], c[1], c[0]);
        Bitmap_HLine(bm, clip, x + w - ctl->borderRight, y + h - ctl->borderBottom - 1, ctl->borderRight - 2, c[1]);
    }
}

// 00566665: mouse down in the title bar: drags the window with the mouse (busy loop until the button is released).
static void Win_DialogDragMove(GuiWindow *win, GuiDialogCtl *ctl, s32 x, s32 y)
{
    x -= win->screenRect.x;
    y -= win->screenRect.y;
    if (x < 0 || y < 0 || x >= win->screenRect.w || y >= ctl->titleBarH)
        return;
    s32 nx, ny, buttons;
    g_svcMouse->GetState(&x, &y, 0, 0);
    do {
        g_svcMouse->GetState(&nx, &ny, &buttons, 0);
        if (nx != x || ny != y) {
            Win_SetScroll(win, nx - x, ny - y, 2);
            x = nx;
            y = ny;
        }
    } while (buttons != 0);
}

// 00566721: mouse down in the resize grip (bottom right corner): drags the window size, at least 4 title bars wide
// and one title bar high.
static void Win_DialogDragResize(GuiWindow *win, GuiDialogCtl *ctl, s32 x, s32 y)
{
    x -= win->screenRect.x;
    y -= win->screenRect.y;
    s32 w = win->screenRect.w, h = win->screenRect.h;
    if (!((x >= w - 0x14 && x < w && y >= h - ctl->borderBottom && y < h) ||
          (x >= w - ctl->borderRight && x < w && y >= h - 0x14 && y < h)))
        return;
    s32 nx, ny, buttons;
    g_svcMouse->GetState(&x, &y, 0, 0);
    do {
        g_svcMouse->GetState(&nx, &ny, &buttons, 0);
        if (nx != x || ny != y) {
            s32 nw = (nx - x) + win->screenRect.w;
            s32 nh = (ny - y) + win->screenRect.h;
            if (nw < ctl->titleBarH << 2)
                nw = ctl->titleBarH << 2;
            if (nh < ctl->titleBarH)
                nh = ctl->titleBarH;
            Win_SetClientSize(win, nw, nh);
            x = nx;
            y = ny;
        }
    } while (buttons != 0);
}

// 00565f4f: class proc of dialog windows. Mouse down drags / resizes when the flags allow (0x10000 / 0x20000) and
// activates the window; message 0xe activates it too.
s32 __cdecl Win_DialogProc(GuiWindow *win, s32 msg, s32 a, s32 user, s32 p1, s32 p2, s32 p3, s32 p4)
{
    GuiDialogCtl *ctl = win->classData;
    s32 res = 0;
    if (GuiCtl_Prehook(win, ctl->notify, ctl->cookie, msg, a, p1, p2, p3, p4, &res))
        return 1;
    if (msg == GMSG_PAINT) {
        if ((ctl->flags & 0x20) == 0)
            Win_DialogPaint(win->surface, (InsaneRect *)p1, win->surfaceRect.x, win->surfaceRect.y, win->surfaceRect.w,
                            win->surfaceRect.h, p2, ctl);
        if ((ctl->flags & 0x10) != 0 && ctl->notify != 0)
            ctl->notify(win, GMSG_PAINTED, a, ctl->cookie, p1, p2, p3, p4);
        return 2;
    }
    if (msg == GMSG_MOUSE_DOWN) {
        if (ctl->flags & 0x20000)
            Win_DialogDragResize(win, ctl, p1, p2);
        if (ctl->flags & 0x10000)
            Win_DialogDragMove(win, ctl, p1, p2);
        if (Win_ActivatePrevious(win) != 0)
            return res;
        if (ctl->notify != 0)
            ctl->notify(win, GMSG_NOTIFY, 2, ctl->cookie, 0, 0, 0, 0);
        return 1;
    }
    if (msg == 0xe)
        Win_ActivatePrevious(win);
    return res;
}
RE_HOOK(0x00565F4F, Win_DialogProc);

// 00566112: owner callback of the dialog's close button (cookie = the dialog window). Message 5 (pressed) tells the
// dialog's own callback (notify code 0x1e); message 0xa (after paint) draws the X over the button. Returns 0.
s32 __cdecl Win_DialogCloseProc(GuiWindow *btn, s32 msg, s32 a, GuiWindow *dialog, s32 p1, s32 p2, s32 p3, s32 p4)
{
    GuiDialogCtl *dctl = dialog->classData;
    if (msg == GMSG_NOTIFY) {
        if (dctl->notify != 0)
            dctl->notify(dialog, GMSG_NOTIFY, 0x1e, dctl->cookie, 0, 0, 0, 0);
    } else if (msg == GMSG_PAINTED) {
        InsaneBitmap *bm = btn->surface;
        InsaneRect *clip = &btn->surfaceRect;
        s32 x = btn->surfaceRect.x, y = btn->surfaceRect.y, w = btn->surfaceRect.w, h = btn->surfaceRect.h;
        s32 col = dctl->colors->c[4];
        Bitmap_DrawLine(bm, clip, x + 3, y + 4, x + w - 5, y + h - 5, col);
        Bitmap_DrawLine(bm, clip, x + 4, y + 4, x + w - 4, y + h - 5, col);
        Bitmap_DrawLine(bm, clip, x + w - 5, y + 4, x + 3, y + h - 5, col);
        Bitmap_DrawLine(bm, clip, x + w - 4, y + 4, x + 4, y + h - 5, col);
    }
    return 0;
}
RE_HOOK(0x00566112, Win_DialogCloseProc);
