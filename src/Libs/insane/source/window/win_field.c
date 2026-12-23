// Libs/insane/source/window/win_field.c: the single line text field control ("custom" control, created by
// Win_CreateCustom): sunken box with an editable string, a caret (or the whole text selected) and character filters.
// Decompiled from ROGUE SQUADRON.EXE v1.0. Record: GuiFieldCtl (src/Libs/insane/source/window/window.h).
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/window/window.h"

// 00561912: paints the field. The text is centred when it fits, else scrolled so that the caret stays visible; the
// caret is a one character box, a negative caret (the state after activation) selects the whole text. All drawing
// is clipped to the inner rectangle (the clip rectangle of the message is not used).
static void __cdecl Win_FieldPaint(GuiWindow *win, GuiFieldCtl *ctl, InsaneRect *clipArg, u32 flags)
{
    InsaneBitmap *bm = win->surface;
    s32 x = win->surfaceRect.x, y = win->surfaceRect.y, w = win->surfaceRect.w, h = win->surfaceRect.h;
    s32 len = strlen(ctl->text);
    InsaneRect inner = {x + 2, y + 2, w - 4, h - 4};
    const u8 *c = ctl->colors->c;
    Bitmap_FillFrame(bm, &inner, x, y, w, h, c[0], c[1], c[3]);
    Bitmap_FillFrame(bm, &inner, x + 2, y + 2, w - 4, h - 4, c[3], c[0], c[0]);
    if (w - 6 < len * g_guiFontW) {
        if (ctl->caret >= 0) {
            if (ctl->textX + ctl->caret * g_guiFontW < x + 5)
                ctl->textX = -ctl->caret * g_guiFontW + x + 5;
            if (ctl->textX + (ctl->caret + 1) * g_guiFontW > x + w - 5)
                ctl->textX = -(ctl->caret + 1) * g_guiFontW + x + w - 5;
        }
    } else {
        ctl->textX = x + (w - len * g_guiFontW) / 2;
    }
    s32 ty = y + (h - g_guiFontH) / 2;
    g_svcText->DrawString(g_guiFont, bm, &inner, ctl->textX, ty, c[4], c[0], 0x80, &inner, ctl->text);
    ctl->focused = flags & GPF_FOCUS;
    if (ctl->focused != 0) {
        if (ctl->caret >= 0)
            Bitmap_XorRect(bm, &inner, ctl->textX + ctl->caret * g_guiFontW, ty, g_guiFontW, g_guiFontH, c[0] ^ c[6]);
        else
            Bitmap_XorRect(bm, &inner, ctl->textX, ty, g_guiFontW * len, g_guiFontH, c[0] ^ c[2]);
    }
}

RE_HOOK(0x00561912, Win_FieldPaint);

// 0056206a: mouse down (or activation with x/y/buttons 0): with the focus and the button down, puts the caret
// on the character under x (a position left of the text wraps around to the end: unsigned clamp), else gives the
// field the focus with the whole text selected (empty text: caret 0). Repaints.
static void __cdecl Win_FieldClick(GuiWindow *win, GuiFieldCtl *ctl, s32 x, s32 y, s32 buttons, s32 prev)
{
    x -= win->screenRect.x - win->surfaceRect.x;
    if (ctl->focused != 0 && buttons != 0) {
        ctl->caret = (x - ctl->textX) / g_guiFontW;
        s32 len = strlen(ctl->text);
        if ((u32)ctl->caret > (u32)len)
            ctl->caret = len;
    } else {
        ctl->caret = ctl->text[0] != 0 ? -1 : 0;
        Win_ActivatePrevious(win);
    }
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
}

RE_HOOK(0x0056206A, Win_FieldClick);

// 00561c0d: key press while focused. Returns 0 when the key was used, -1 for keys it does not know, -2 for
// characters the field's filter flags reject: 0x40000 upper-cases, 0x80000 lower-cases, 0x10000 letters / digits
// (and '-' first), 0x200000 number with one '.', 0x20000 integer, 0x100000 no '-'. Backspace / Delete / arrows /
// Home / End edit the caret; typing over a selection (caret < 0) replaces the text. Every used key repaints and
// tells the owner (message 7, code 0xc, the text).
static s32 __cdecl Win_FieldKey(GuiWindow *win, GuiFieldCtl *ctl, s32 key)
{
    s32 len = strlen(ctl->text);
    switch (key) {
    case 0x147: // Home
        ctl->caret = 0;
        break;
    case 0x14f: // End
        ctl->caret = len;
        break;
    case 0x14b: // Left
        if (ctl->caret < 0)
            ctl->caret = 0;
        else if (ctl->caret > 0)
            ctl->caret--;
        break;
    case 0x14d: // Right
        if (ctl->caret < 0)
            ctl->caret = len;
        else if (ctl->caret < len)
            ctl->caret++;
        break;
    case 8: // Backspace: step left, then delete
        if (ctl->caret == 0)
            break;
        ctl->caret--;
        // fall through
    case 0x153: // Delete
        if (ctl->caret < 0) {
            ctl->text[0] = 0;
            ctl->caret = 0;
        } else if (ctl->caret < len) {
            memmove(ctl->text + ctl->caret, ctl->text + ctl->caret + 1, len - ctl->caret);
        }
        break;
    default:
        if (key < 0x20 || (key & 0xff) != key)
            return -1;
        if (ctl->flags & 0x40000) {
            if (key >= 'a' && key <= 'z')
                key -= 0x20;
        }
        if (ctl->flags & 0x80000) {
            if (key >= 'A' && key <= 'Z')
                key += 0x20;
        }
        if (ctl->flags & 0x10000) {
            if (!(ctl->caret <= 0 && key == '-')) {
                if (key < '0' || (key > '9' && key < 'A') || (key > 'Z' && key < 'a') || key > 'z')
                    return -2;
            }
            if (ctl->caret == 0 && ctl->text[0] == '-')
                return -2;
        }
        if (ctl->flags & 0x200000) {
            if (!(ctl->caret <= 0 && key == '-')) {
                if (!((key >= '0' && key <= '9') || key == '.'))
                    return -2;
            }
            if (ctl->caret == 0 && ctl->text[0] == '-')
                return -2;
            if (key == '.') {
                for (s32 i = 0; i < len; i++) {
                    if (ctl->text[i] == '.')
                        return -2;
                }
            }
        }
        if (ctl->flags & 0x20000) {
            if (!(ctl->caret <= 0 && key == '-')) {
                if (key < '0' || key > '9')
                    return -2;
            }
            if (ctl->caret == 0 && ctl->text[0] == '-')
                return -2;
        }
        if ((ctl->flags & 0x100000) && key == '-')
            return -2;
        if (ctl->caret < 0) {
            ctl->text[0] = 0;
            ctl->caret = 0;
            len = 0;
        }
        if (len < ctl->maxLen) {
            memmove(ctl->text + ctl->caret + 1, ctl->text + ctl->caret, len - ctl->caret + 1);
            ctl->text[ctl->caret] = key;
            ctl->caret++;
        }
        break;
    }
    Win_Invalidate(win, 0, 0);
    Win_Update(win, 0, 0);
    if (ctl->notify != 0)
        ctl->notify(win, GMSG_EDIT, 0xc, ctl->cookie, (intptr_t)ctl->text, 0, 0, 0);
    return 0;
}

RE_HOOK(0x00561C0D, Win_FieldKey);

// 005616b6: class proc of the text field. Message 0xb code 0x17 sets the text (the caret is clamped to it for one
// repaint, then reset to "not selected"), message 0xc copies it out to p1.
s32 __cdecl Win_FieldProc(GuiWindow *win, s32 msg, s32 a, intptr_t user, intptr_t p1, intptr_t p2, intptr_t p3, intptr_t p4)
{
    GuiFieldCtl *ctl = win->classData;
    s32 res = 0;
    if (ctl->notify != 0) {
        s32 r = ctl->notify(win, msg, a, ctl->cookie, p1, p2, p3, p4);
        if (r == 1)
            return r;
        if (r != res)
            res = r;
    }
    switch (msg) {
    case GMSG_PAINT:
        Win_FieldPaint(win, ctl, (InsaneRect *)p1, p2);
        if ((ctl->flags & 0x10) != 0 && ctl->notify != 0)
            ctl->notify(win, GMSG_PAINTED, a, ctl->cookie, p1, p2, p3, p4);
        return 2;
    case 0xe:
        Win_FieldClick(win, ctl, 0, 0, 0, 0);
        return 1;
    case GMSG_MOUSE_DOWN:
        Win_FieldClick(win, ctl, p1, p2, p3, p4);
        return 1;
    case GMSG_KEY:
        if (ctl->focused != 0 && Win_FieldKey(win, ctl, p1) == 0)
            return 1;
        return res;
    case GMSG_COMMAND:
        if (a == 0x17) {
            strcpy(ctl->text, (const char *)p1);
            s32 len = strlen(ctl->text);
            if ((u32)ctl->caret > (u32)len)
                ctl->caret = len;
            Win_Invalidate(win, 0, 0);
            Win_Update(win, 0, 0);
            ctl->textX = win->surfaceRect.x + 5;
            ctl->caret = -1;
        }
        return res;
    case GMSG_COMMAND2:
        strcpy((char *)p1, ctl->text);
        return res;
    default:
        return res;
    }
}
RE_HOOK(0x005616B6, Win_FieldProc);
