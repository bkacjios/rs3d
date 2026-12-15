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
