// Libs/insane/source/window/win_create.c: control creation entry points of the GUI service table (label, text,
// button). Each builds the Win_Create flags from the control flags, creates a window with a control class proc and
// fills its class record (+0x4c). Decompiled from ROGUE SQUADRON.EXE v1.0 (assert path F:\btm\INSANE\source\WINDOW).
#include "re/hook.h"
#include "insane/insane.h"
#include "fett/fett.h"

RE_FUNC(0x00566880, s32, __cdecl, Win_Create_c, (void **out, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc, s32 a, u32 flags, void *bitmap, s32 userSize));
RE_FUNC(0x00565849, void, __cdecl, Win_ButtonInit, (void *win, void *data, s32 a, s32 b));

// Control flag bits and the window flag bits they turn into (the same mapping in every Win_Create* function).
static u32 Win_MapControlFlags(void *parent, u32 f)
{
    u32 r = parent != 0 ? 2 : 0;
    r |= (f & 0x4000) ? 0x10000 : 0;
    r |= (f & 0x40) ? 0x100 : 0;
    r |= (f & 0x80) ? 0x200 : 0;
    r |= (f & 0x100) ? 0x400 : 0;
    r |= (f & 0x200) ? 0x800 : 0;
    r |= (f & 0x400) ? 0x1000 : 0;
    r |= (f & 0x800) ? 0x2000 : 0;
    r |= (f & 0x1000) ? 0x4000 : 0;
    r |= (f & 0x2000) ? 0x8000 : 0;
    return r;
}

#define DEFAULT_FONT_NAME ((const char *)0x0063A4B0)

// 00565ad0: label control (record 0x10 bytes, class proc 00565c1d).
s32 __cdecl Win_CreateLabel(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 text, s32 extra, u32 flags)
{
    void *win;
    s32 r = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00565C1D, 0, Win_MapControlFlags(parent, flags), 0, 0x10);
    if (r != 0)
        return r;
    u8 *data = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(s32 *)(data + 4) = text;
    *(u32 *)(data + 8) = flags;
    data[0] = (u8)kind;
    *(s32 *)(data + 0xc) = extra;
    return 0;
}
RE_HOOK(0x00565AD0, Win_CreateLabel);

// 005645c0: text control (record 0x24 bytes, class proc 00564739), window flag 0x20000 always set.
s32 __cdecl Win_CreateText(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 unused1, s32 unused2,
                           u32 flags, const char *font, s32 a, s32 b, s32 c)
{
    void *win;
    s32 r = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00564739, 0, Win_MapControlFlags(parent, flags) | 0x20000, 0, 0x24);
    if (r != 0)
        return r;
    u8 *data = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(u32 *)(data + 8) = flags;
    data[0] = (u8)kind;
    *(const char **)(data + 0x10) = font != 0 ? font : DEFAULT_FONT_NAME;
    *(s32 *)(data + 0x18) = a;
    *(s32 *)(data + 0x1c) = b;
    *(s32 *)(data + 0x20) = c;
    return 0;
}
RE_HOOK(0x005645C0, Win_CreateText);

// 00564ca0: button control (record 0x28 bytes, class proc 00564e23).
s32 __cdecl Win_CreateButton(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 text, s32 extra,
                             u32 flags, const char *font, s32 a, s32 b)
{
    void *win;
    s32 r = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00564E23, 0, Win_MapControlFlags(parent, flags), 0, 0x28);
    if (r != 0)
        return r;
    u8 *data = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(s32 *)(data + 4) = text;
    *(u32 *)(data + 8) = flags;
    *(s32 *)(data + 0xc) = extra;
    data[0] = (u8)kind;
    *(const char **)(data + 0x10) = font != 0 ? font : DEFAULT_FONT_NAME;
    Win_ButtonInit(win, data, a, b);
    return 0;
}
RE_HOOK(0x00564CA0, Win_CreateButton);

#define g_guiFont_c RE_GLOBAL(0x0072B520, s32)
#define g_guiRoot_c RE_GLOBAL(0x0072B52C, u8 *)
#define g_guiText_c RE_GLOBAL(0x0072B554, void **)

// 00563c10: edit control (record 0x58 bytes, class proc 00563f3b): `lines` rows of text, current line `cur`.
s32 __cdecl Win_CreateEdit(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 text, s32 extra, u32 flags,
                           const char *font, s32 v14, s32 v28, s32 v18, s32 lines, s32 v24, s32 cur)
{
    void *win;
    s32 r = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00563F3B, 0, Win_MapControlFlags(parent, flags), 0, 0x58);
    if (r != 0)
        return r;
    u8 *d = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(s32 *)(d + 4) = text;
    *(u32 *)(d + 8) = flags;
    *(s32 *)(d + 0x10) = extra;
    d[0] = (u8)kind;
    *(const char **)(d + 0xc) = font != 0 ? font : DEFAULT_FONT_NAME;
    *(s32 *)(d + 0x14) = v14;
    *(s32 *)(d + 0x24) = v24;
    *(s32 *)(d + 0x28) = v28;
    *(s32 *)(d + 0x18) = v18;
    *(s32 *)(d + 0x1c) = cur > lines - 1 ? lines - 1 : (cur < 0 ? 0 : cur);
    *(s32 *)(d + 0x20) = lines;
    w = *(s32 *)((u8 *)win + 0x14);
    h = *(s32 *)((u8 *)win + 0x18);
    *(s32 *)(d + 0x2c) = 0;
    if (v14 != 0)
        *(s32 *)(d + 0x2c) = ((s32(__cdecl *)(s32, const char *))g_guiText_c[3])(g_guiFont_c, *(const char **)(d + 0x14));
    s32 pad = (*(s32 *)(g_guiRoot_c + 0x24) * 8) / 0x140;
    if (pad < 0x10)
        pad = 0x10;
    *(s32 *)(d + 0x30) = *(s32 *)(d + 0x2c) > pad ? *(s32 *)(d + 0x2c) : pad;
    *(s32 *)(d + 0x54) = (h - *(s32 *)(d + 0x30) - 10) / *(s32 *)(d + 0x20);
    *(s32 *)(d + 0x44) = 5;
    *(s32 *)(d + 0x48) = *(s32 *)(d + 0x30) + 5;
    *(s32 *)(d + 0x50) = *(s32 *)(d + 0x54) - 1;
    *(s32 *)(d + 0x4c) = *(s32 *)(d + 0x50);
    *(s32 *)(d + 0x34) = 2;
    *(s32 *)(d + 0x38) = *(s32 *)(d + 0x30) + 3;
    *(s32 *)(d + 0x40) = *(s32 *)(d + 0x54) * *(s32 *)(d + 0x20) + 3;
    *(s32 *)(d + 0x3c) = w - 4;
    return 0;
}
RE_HOOK(0x00563C10, Win_CreateEdit);

// 00563130: grid control (record 0x134 bytes, class proc 00563388): cells of 16x16 pixels centred in the window.
s32 __cdecl Win_CreateList(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 text, s32 extra,
                           u32 flags, const char *font, s32 count, s32 v38, s32 v3c, u8 *buffer)
{
    void *win;
    s32 r = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00563388, 0, Win_MapControlFlags(parent, flags), 0, 0x134);
    if (r != 0)
        return r;
    u8 *d = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(s32 *)(d + 4) = text;
    *(u32 *)(d + 8) = flags;
    *(s32 *)(d + 0xc) = extra;
    d[0] = (u8)kind;
    *(const char **)(d + 0x10) = font != 0 ? font : DEFAULT_FONT_NAME;
    *(u8 **)(d + 0x14) = buffer != 0 ? buffer : d + 0x18 + count;
    *(s32 *)(d + 0x118) = count;
    *(s32 *)(d + 0x11c) = v38;
    *(s32 *)(d + 0x120) = v3c;
    x = *(s32 *)((u8 *)win + 0xc);
    y = *(s32 *)((u8 *)win + 0x10);
    w = *(s32 *)((u8 *)win + 0x14);
    h = *(s32 *)((u8 *)win + 0x18);
    *(s32 *)(d + 0x12c) = (w - 8) / 16;
    *(s32 *)(d + 0x130) = (h - 8) / 16;
    *(s32 *)(d + 0x124) = x + (w - *(s32 *)(d + 0x12c) * 16) / 2;
    *(s32 *)(d + 0x128) = y + (h - *(s32 *)(d + 0x130) * 16) / 2;
    return 0;
}
RE_HOOK(0x00563130, Win_CreateList);

RE_FUNC(0x00566CF2, void, __cdecl, Win_ResolveRect_c, (s32 *x, s32 *y, s32 *w, s32 *h, void *parent, u32 flags));
RE_FUNC(0x005675FD, void, __cdecl, Win_ActivatePrevious_c, (void *win));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy_c, (char *dst, const char *src));
void __cdecl Win_SetMargins(u8 *win, s32 left, s32 top, s32 right, s32 bottom);

#define g_guiFontH_c RE_GLOBAL(0x0072B528, s32)
typedef s32(__cdecl *GuiTextFn)(s32 font, const void *s);

// 005648d0: picture control (record 0x2c bytes, class proc 00564a99). Size comes from text service slots 2/3 on the
// argument at +0x34 unless flags2 bit 4 is set; flags2 bit 1 centres on x, bit 2 right-aligns on x. The
// rectangle goes through Win_ResolveRect with only the five relative-position flags mapped. Quirk kept: the
// window itself gets only the "has parent" flag, the control flags go to the record only.
s32 __cdecl Win_CreatePicture(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 u1, s32 u2, u32 flags,
                              const char *font, const void *bmp, s32 v38, s32 v3c, u32 flags2)
{
    s32 ret = 0;
    u32 wflags = parent != 0 ? 2 : 0;
    s32 ox = x, oy = y;
    if ((flags2 & 4) == 0) {
        w = ((GuiTextFn)g_guiText_c[2])(g_guiFont_c, bmp);
        h = ((GuiTextFn)g_guiText_c[3])(g_guiFont_c, bmp);
    }
    u32 rf = ((flags & 0x4000) ? 0x10000 : 0) | ((flags & 0x40) ? 0x100 : 0) | ((flags & 0x80) ? 0x200 : 0) |
             ((flags & 0x1000) ? 0x4000 : 0) | ((flags & 0x2000) ? 0x8000 : 0);
    Win_ResolveRect_c(&x, &y, &w, &h, parent, rf);
    if ((flags2 & 1) != 0)
        x -= w / 2;
    else if ((flags2 & 2) != 0)
        x -= w;
    void *win;
    ret = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00564A99, 0, wflags, 0, 0x2c);
    if (ret == 0) {
        u8 *d = *(u8 **)((u8 *)win + 0x4c);
        if (out != 0)
            *out = win;
        *(u32 *)(d + 8) = flags;
        d[0] = (u8)kind;
        *(const char **)(d + 0x10) = font != 0 ? font : DEFAULT_FONT_NAME;
        *(const void **)(d + 0x14) = bmp;
        *(s32 *)(d + 0x18) = v38;
        *(s32 *)(d + 0x1c) = v3c;
        *(u32 *)(d + 0x20) = flags2;
        *(s32 *)(d + 0x24) = ox;
        *(s32 *)(d + 0x28) = oy;
    }
    return ret;
}
RE_HOOK(0x005648D0, Win_CreatePicture);

// 005614d0: custom control (record userSize + 0x28 bytes, class proc 005616b6): a text line copied to +0x24.
s32 __cdecl Win_CreateCustom(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 text, s32 extra, u32 flags,
                             const char *font, const char *str, s32 userSize)
{
    void *win;
    s32 r = Win_Create_c(&win, parent, x, y, w, h, (void *)0x005616B6, 0, Win_MapControlFlags(parent, flags), 0, userSize + 0x28);
    if (r != 0)
        return r;
    u8 *d = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(s32 *)(d + 4) = text;
    *(u32 *)(d + 8) = flags;
    *(s32 *)(d + 0xc) = extra;
    d[0] = (u8)kind;
    *(const char **)(d + 0x10) = font != 0 ? font : DEFAULT_FONT_NAME;
    *(s32 *)(d + 0x1c) = *(s32 *)((u8 *)win + 0xc) + 5;
    *(s32 *)(d + 0x14) = userSize;
    *(s32 *)(d + 0x18) = -1;
    if (str != 0)
        Crt_Strcpy_c((char *)d + 0x24, str);
    if ((flags & 1) != 0) {
        *(s32 *)(d + 0x18) = (s8)d[0x24] != 0 ? -1 : 0;
        Win_ActivatePrevious_c(win);
    }
    return 0;
}
RE_HOOK(0x005614D0, Win_CreateCustom);

// 00565c70: dialog window (record 0x30 bytes, class proc 00565f4f). `bmp` (+0x34 in the original, here `title`) is
// both the window's bitmap argument and, when set, flag 1. Margins 4+2; flag 0x80000 adds a close button.
s32 __cdecl Win_CreateDialog(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 text, s32 extra, u32 flags,
                             const char *font, void *bitmap, const char *title)
{
    u32 wf = bitmap != 0;
    wf |= (flags & 0x4000) ? 0x10000 : 0;
    wf |= (flags & 8) ? 4 : 0;
    wf |= (flags & 0x40) ? 0x100 : 0;
    wf |= (flags & 0x80) ? 0x200 : 0;
    wf |= (flags & 0x100) ? 0x400 : 0;
    wf |= (flags & 0x200) ? 0x800 : 0;
    wf |= (flags & 0x400) ? 0x1000 : 0;
    wf |= (flags & 0x800) ? 0x2000 : 0;
    wf |= (flags & 0x1000) ? 0x4000 : 0;
    wf |= (flags & 0x2000) ? 0x8000 : 0;
    wf |= (flags & 0x40000) ? 0x20000 : 0;
    void *win;
    s32 ret = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00565F4F, 0, wf, bitmap, 0x30);
    if (ret != 0)
        return ret;
    u8 *d = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(s32 *)(d + 4) = text;
    *(u32 *)(d + 8) = flags;
    *(s32 *)(d + 0xc) = extra;
    d[0] = (u8)kind;
    *(const char **)(d + 0x10) = font != 0 ? font : DEFAULT_FONT_NAME;
    *(const char **)(d + 0x14) = title;
    *(s32 *)(d + 0x1c) = g_guiFontH_c + 8;
    if (title != 0) {
        s32 base = g_guiFontH_c + 8;
        *(s32 *)(d + 0x18) = ((GuiTextFn)g_guiText_c[3])(g_guiFont_c, *(const char **)(d + 0x14));
        s32 v;
        if (base > *(s32 *)(d + 0x18)) {
            v = g_guiFontH_c + 8;
        } else {
            *(s32 *)(d + 0x18) = ((GuiTextFn)g_guiText_c[3])(g_guiFont_c, *(const char **)(d + 0x14));
            v = *(s32 *)(d + 0x18);
        }
        *(s32 *)(d + 0x1c) = v + 5;
    }
    *(s32 *)(d + 0x20) = 4;
    *(s32 *)(d + 0x24) = 4;
    *(s32 *)(d + 0x28) = 4;
    Win_SetMargins((u8 *)win, *(s32 *)(d + 0x1c) + 2, *(s32 *)(d + 0x20) + 2, *(s32 *)(d + 0x24) + 2, *(s32 *)(d + 0x28) + 2);
    if ((flags & 1) != 0)
        Win_ActivatePrevious_c(win);
    if ((flags & 0x80000) != 0)
        Win_CreateButton((void **)(d + 0x2c), 0x14, win, -6, 5, *(s32 *)(d + 0x1c) - 9, *(s32 *)(d + 0x1c) - 9,
                         0x00566112, (s32)win, 0x1010, font, 0x006D00FC, 0);
    return ret;
}
RE_HOOK(0x00565C70, Win_CreateDialog);

// 00562160: scroll bar / spin control (record 0x30 bytes, class proc 00562486). `items` is an array of `count` strings
// (+0x18/+0x14); the record keeps the widest label + 4 (at least 10 scaled pixels) at +0x20 and creates one button
// (kind 0x14, proc 00562740) at +0x24: flags 0x1002 for kind 0x1f (sized from the text), else 0xc00 (size 0).
s32 __cdecl Win_CreateScrollBar(void **out, s32 kind, void *parent, s32 x, s32 y, s32 w, s32 h, s32 text, s32 extra,
                                u32 flags, const char *font, s32 v34, s32 v38, const char **items, s32 count, s32 v44)
{
    u32 wf = Win_MapControlFlags(parent, flags) | ((flags & 8) ? 4 : 0);
    void *win;
    s32 ret = Win_Create_c(&win, parent, x, y, w, h, (void *)0x00562486, extra, wf, 0, 0x30);
    if (ret != 0)
        return ret;
    u8 *d = *(u8 **)((u8 *)win + 0x4c);
    if (out != 0)
        *out = win;
    *(s32 *)(d + 4) = text;
    *(u32 *)(d + 8) = flags;
    *(s32 *)(d + 0xc) = extra;
    d[0] = (u8)kind;
    *(const char **)(d + 0x10) = font != 0 ? font : DEFAULT_FONT_NAME;
    *(s32 *)(d + 0x28) = -1;
    *(const char ***)(d + 0x18) = items;
    *(s32 *)(d + 0x14) = count;
    *(s32 *)(d + 0x1c) = v44;
    s32 pad = (*(s32 *)(g_guiRoot_c + 0x24) * 8) / 0x140;
    *(s32 *)(d + 0x20) = pad < 10 ? 10 : (*(s32 *)(g_guiRoot_c + 0x24) * 8) / 0x140;
    for (s32 i = 0; i < *(s32 *)(d + 0x14); i++) {
        s32 t = ((GuiTextFn)g_guiText_c[3])(g_guiFont_c, (*(const char ***)(d + 0x18))[i]) + 4;
        if (t > *(s32 *)(d + 0x20))
            *(s32 *)(d + 0x20) = t;
    }
    w = *(s32 *)((u8 *)win + 0x14);
    h = *(s32 *)((u8 *)win + 0x18);
    if (kind == 0x1f) {
        s32 t = ((GuiTextFn)g_guiText_c[2])(g_guiFont_c, (const void *)(intptr_t)v34) + 3;
        s32 bw = t > w ? w : (t < h ? h : t);
        *(s32 *)(d + 0x2c) = bw;
        return Win_CreateButton((void **)(d + 0x24), 0x14, win, 0, 0, bw, h, 0x00562740, (s32)win, 0x1002, font,
                                v34, v38);
    }
    return Win_CreateButton((void **)(d + 0x24), 0x14, win, 0, 0, 0, 0, 0x00562740, (s32)win, 0xc00, font, v34, v38);
}
RE_HOOK(0x00562160, Win_CreateScrollBar);
