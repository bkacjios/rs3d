// Libs/insane/source/window/win_choice.c: the choice (drop-down) control and its popup menu. Decompiled from ROGUE
// SQUADRON.EXE v1.0. Records: GuiChoiceCtl (src/Libs/insane/source/window/window.h).
#include "re/hook.h"
#include "Libs/insane/source/window/window.h"

#define g_menuKey RE_GLOBAL(0x006D00F8, s32) // last key seen by the popup menu loop (arrows, 0 = none)

#define MENU_KEY_UP 0x148
#define MENU_KEY_LEFT 0x14b
#define MENU_KEY_RIGHT 0x14d
#define MENU_KEY_DOWN 0x150
#define MENU_SLEEP 0x9B5C

// 005629d6: runs one level of a popup menu below (depth 0, `anchor` = the rectangle of the control) or beside
// (submenus) the control and returns the chosen entry or -1. Entries of deeper levels are marked by a '>' at the
// character index of their depth and are skipped on this level. `held` = the mouse button is down on opening
// (choose by releasing, `mode` 1 / 2 = which release / press ends the loop); without it the menu is driven by the
// arrow keys (g_menuKey) and a mouse button press ends it. `start` is the first entry of this level. The menu is
// a window of its own, redrawn every pass.
static s32 __cdecl Win_RunPopupMenu(GuiWindow *owner, GuiChoiceCtl *ctl, InsaneRect *anchor, s32 start, s32 depth, s32 held, s32 mode)
{
    s32 hover = -1;     // highlighted entry (l4)
    s32 hoverY = -1;    // its row top (l38)
    s32 buttons = 1;
    s32 visible = 0;    // entries shown on this level (l30)
    s32 last = 0;       // last entry shown (l20)
    s32 i, mx, my;
    s32 openDir;        // where the menu opened (l40: up/down for depth 0, left/right below)
    GuiWindow *win;
    InsaneBitmap *bm;
    s32 x, y, w, h;

    if (depth == 0)
        g_menuKey = 0;
    w = depth != 0 ? 0x14 : anchor->w;
    for (i = start; i < ctl->count; i++) {
        if (depth != 0 && ctl->items[i][depth - 1] != '>')
            break;
        if (ctl->items[i][depth] == '>')
            continue;
        s32 tw = g_svcText->GetWidth(g_guiFont, ctl->items[i]) + 12;
        if (tw > w)
            w = tw;
        visible++;
        last = i;
    }
    if (visible == 0)
        return -1;
    h = visible * ctl->itemH + 6;
    if (depth == 0) {
        x = anchor->x;
        y = anchor->y + anchor->h;
        if (y + h > g_guiRoot->surfaceRect.h) {
            if (anchor->y - h >= 0) {
                y = anchor->y - h;
                openDir = MENU_KEY_UP;
            } else {
                y = -h + g_guiRoot->surfaceRect.h;
                openDir = -1;
                hover = start;
            }
        } else {
            openDir = MENU_KEY_DOWN;
        }
        if (x + w > g_guiRoot->surfaceRect.w)
            x = g_guiRoot->surfaceRect.w - w;
    } else {
        x = anchor->x + (anchor->w << 1) / 3;
        y = anchor->y;
        if (x + w > g_guiRoot->surfaceRect.w && anchor->x - w >= 0) {
            x = anchor->x - w;
            openDir = MENU_KEY_LEFT;
        } else {
            openDir = MENU_KEY_RIGHT;
        }
        if (y + h > g_guiRoot->surfaceRect.h)
            y = g_guiRoot->surfaceRect.h - h;
    }
    if (Win_Create(&win, 0, x, y, w, h, 0, 0, 0, 0, 0) != 0)
        return -1;
    bm = win->surface;
    for (;;) {
        g_svcMouse->GetState(&mx, &my, &buttons, 0);
        if (held != 0) {
            // outside both the menu and the anchor: leave (depth 0 with mode != 0 stays)
            if (!((mx >= x && mx < x + w && my >= y && my < y + h) ||
                  (mx >= anchor->x && mx < anchor->x + anchor->w && my >= anchor->y && my < anchor->y + anchor->h))) {
                if (depth != 0 || mode == 0)
                    break;
            }
            if (buttons == 0 && mode == 1)
                break;
            if (buttons != 0 && mode == 2)
                break;
            mx -= win->screenRect.x - win->surfaceRect.x;
            my -= win->screenRect.y - win->surfaceRect.y;
            hover = -1;
        } else {
            if (buttons != 0)
                break;
            if (g_menuKey != 0) {
                if (hover < 0) {
                    if (g_menuKey == openDir) {
                        hover = start;
                    } else {
                        hover = -1;
                        break;
                    }
                } else if (g_menuKey == MENU_KEY_UP) {
                    if (hover == start && openDir == MENU_KEY_DOWN) {
                        hover = -1;
                    } else {
                        do
                            hover--;
                        while (ctl->items[hover][depth] == '>' && hover >= start);
                        if (hover < start) {
                            hover = -1;
                            break;
                        }
                    }
                } else if (g_menuKey == MENU_KEY_DOWN) {
                    if (hover == last && openDir == MENU_KEY_UP) {
                        hover = -1;
                    } else {
                        do
                            hover++;
                        while (ctl->items[hover][depth] == '>' && hover <= last);
                        if (hover > last) {
                            hover = -1;
                            break;
                        }
                    }
                } else if (g_menuKey == MENU_KEY_LEFT) {
                    hover = -1;
                    if (openDir != MENU_KEY_RIGHT)
                        break;
                } else if (g_menuKey == MENU_KEY_RIGHT) {
                    hover = -1;
                    if (openDir != MENU_KEY_LEFT)
                        break;
                } else {
                    break;
                }
            }
        }
        // draw
        const u8 *c = ctl->colors->c;
        Bitmap_FillFrame(bm, 0, 0, 0, w, h, c[0], c[1], c[3]);
        s32 row = 0;
        for (i = start; i < ctl->count && row < visible; i++) {
            s32 top = row * ctl->itemH + 1;
            if (ctl->items[i][depth] == '>')
                continue;
            if (held != 0 && my >= top && my < top + ctl->itemH && mx >= 0 && mx <= w)
                hover = i;
            if (hover == i) {
                hoverY = top;
                if (held != 0)
                    mode = -(buttons != 0) + 2;
                Bitmap_FillRect(bm, 0, 1, top, w - 2, ctl->itemH, c[4]);
                g_svcText->DrawString(g_guiFont, bm, 0, 6, top + 4, c[5], c[4], 0, 0, ctl->items[i] + depth);
            } else {
                g_svcText->DrawString(g_guiFont, bm, 0, 6, top + 4, c[4], c[1], 0, 0, ctl->items[i] + depth);
            }
            row++;
        }
        Win_Update(win, 0, 0);
        if (hover >= 0 && hover + 1 < ctl->count && ctl->items[hover + 1][depth] == '>') {
            g_menuKey = 0;
            InsaneRect sub = {x, y + hoverY, w, ctl->itemH};
            s32 r = Win_RunPopupMenu(owner, ctl, &sub, hover + 1, depth + 1, held, mode);
            if (r >= 0)
                hover = r;
        } else {
            g_menuKey = g_svcKeyboard->GetKey(1);
        }
        g_svcTimer->Sleep(MENU_SLEEP);
    }
    Win_Destroy(&win);
    Win_ReapDestroyed();
    return hover;
}
RE_HOOK(0x005629D6, Win_RunPopupMenu);

// 00562486: class proc of the choice control. Kind 0x1f paints the box with the selected entry; message 0xb code
// 0x13 forwards "set text" (0x12) to the button, code 0x14 selects an entry (out of range = none).
s32 __cdecl Win_ChoiceProc(GuiWindow *win, s32 msg, s32 a, intptr_t user, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4)
{
    GuiChoiceCtl *ctl = win->classData;
    s32 res = 0;
    if (ctl->notify != 0) {
        s32 r = ctl->notify(win, msg, a, ctl->cookie, p1, p2, p3, p4);
        if (r == 1)
            return r;
        if (r != res)
            res = r;
    }
    if (msg == GMSG_PAINT) {
        if (ctl->kind == GCK_SCROLL_TEXT) {
            InsaneBitmap *bm = win->surface;
            InsaneRect *clip = (InsaneRect *)p1;
            s32 x = win->surfaceRect.x, y = win->surfaceRect.y;
            s32 w = win->surfaceRect.w - ctl->buttonW, h = win->surfaceRect.h;
            const u8 *c = ctl->colors->c;
            Bitmap_FillFrame(bm, clip, x, y, w, h, c[0], c[1], c[3]);
            Bitmap_FillFrame(bm, clip, x + 2, y + 2, w - 4, h - 4, c[3], c[0], c[0]);
            if (ctl->selected >= 0)
                g_svcText->DrawString(g_guiFont, bm, clip, x + 5, y + h / 2, c[4], c[0], 0x40, 0, ctl->items[ctl->selected]);
            return 1;
        }
        if ((ctl->flags & 0x10) != 0 && ctl->notify != 0)
            ctl->notify(win, GMSG_PAINTED, a, ctl->cookie, p1, p2, p3, p4);
        return res;
    }
    if (msg == GMSG_COMMAND) {
        if (a == 0x13) {
            if (ctl->button->proc != 0)
                ctl->button->proc(ctl->button, GMSG_COMMAND, 0x12, 0, p1, p2, p3, p4);
        } else if (a == 0x14) {
            ctl->selected = p1;
            if (ctl->selected >= ctl->count)
                ctl->selected = -1;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
        }
        return 1;
    }
    return res;
}
RE_HOOK(0x00562486, Win_ChoiceProc);

// 00562740: owner callback of the choice's arrow button (user = the choice window). Mouse down shows the button
// pressed and opens the popup below the control with the button held; message 5 (button released with the
// keyboard / no mouse position) opens it keyboard driven; message 3 matches a hotkey of an entry, flashes the
// button while the key is down and reports the entry. A chosen entry becomes the selection (mouse paths) and is
// reported to the choice's callback as notify(5, 1, index).
s32 __cdecl Win_ChoiceButtonProc(GuiWindow *btn, s32 msg, s32 a, GuiWindow *choice, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4)
{
    GuiChoiceCtl *ctl = choice->classData;
    s32 idx;
    switch (msg) {
    case GMSG_MOUSE_DOWN:
        Win_Invalidate(btn, 0, 1);
        Win_Update(btn, 0, 0);
        idx = Win_RunPopupMenu(choice, ctl, &choice->screenRect, 0, 0, p1, 0);
        if (idx >= 0 && idx < ctl->count) {
            ctl->selected = idx;
            if (ctl->notify != 0)
                ctl->notify(choice, GMSG_NOTIFY, 1, ctl->cookie, ctl->selected, 0, 0, 0);
        }
        Win_Invalidate(choice, 0, 0);
        Win_Update(choice, 0, 0);
        return 2;
    case GMSG_NOTIFY:
        if (p1 == 0) {
            idx = Win_RunPopupMenu(choice, ctl, &choice->screenRect, 0, 0, 0, 0);
            if (idx >= 0 && idx < ctl->count) {
                ctl->selected = idx;
                if (ctl->notify != 0)
                    ctl->notify(choice, GMSG_NOTIFY, 1, ctl->cookie, ctl->selected, 0, 0, 0);
            }
            Win_Invalidate(choice, 0, 0);
            Win_Update(choice, 0, 0);
        }
        return 1;
    case GMSG_KEY:
        if (p1 != 0 && ctl->keys != 0) {
            for (s32 i = 0; i < ctl->count; i++) {
                if (p1 == ctl->keys[i]) {
                    Win_Invalidate(btn, 0, 1);
                    Win_Update(btn, 0, 0);
                    while (g_svcKeyboard->IsKeyDown(ctl->keys[i]) != 0)
                        g_svcTimer->Sleep(MENU_SLEEP);
                    Win_Invalidate(btn, 0, 0);
                    Win_Update(btn, 0, 0);
                    if (ctl->notify != 0)
                        ctl->notify(choice, GMSG_NOTIFY, 1, ctl->cookie, i, 0, 0, 0);
                    return 1;
                }
            }
        }
        return 0;
    default:
        return 0;
    }
}
RE_HOOK(0x00562740, Win_ChoiceButtonProc);
