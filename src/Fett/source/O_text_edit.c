// Fett/source/O_text_edit.c: TEXT class properties dialogs (static templates run through GUI slot +0x98 whose value
// cells are patched pointers) and their callbacks. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"

RE_FUNC(0x004FCF16, void, __cdecl, FettText_Refresh_e, (FettObject *obj, s32 force));
RE_FUNC(0x004FE063, void, __cdecl, FettText_EditText_e, (FettObject *obj));
RE_FUNC(0x004EF27A, void, __cdecl, FettObject_LinkToViewDialog_t, (s32 mode, FettObject *obj));
RE_FUNC(0x004F1F87, void, __cdecl, FettObject_Fn4f1f87_t, (s32 p));
RE_FUNC(0x004EAF35, void, __cdecl, Fett_RunFrameDrawFirst_t, (s32 a));
#define g_guiSvc_t RE_GLOBAL(0x00708640, void **)
#define RUN_DIALOG(tmpl) (((s32(__cdecl *)(s32, void *))g_guiSvc_t[0x98 / 4])(0, (void *)(tmpl)))
#define PATCH(addr, var) (RE_AT(addr, s32 *) = &(var))
#define TEXT_OBJ RE_GLOBAL(0x00672994, FettObject *)
#define TEXT_FLAG RE_GLOBAL(0x0067298C, s32)
#define RGB(r, g, b) (((r) & 0xff) | (((g) & 0xff) << 8) | (((b) & 0xff) << 16))

// 004fdfed: scroll bar callback (msg 5): stores the position at +0x350, clears +0x354, repaints.
s32 __cdecl FettText_BarEvent(void *win, s32 msg, s32 what, FettObject *obj, s32 value)
{
    if (msg == 5) {
        FIELD(obj, 0x354) = 0;
        FIELD(obj, 0x350) = value;
        if (what == 7 || what == 0x1f || what == 0x20)
            Fett_RunFrameDrawFirst_t(0);
        if (FIELD(obj, 0x34c) != 0) {
            FIELD(obj, 0x378) = -1;
            FettObject_Fn4f1f87_t(FIELD(obj, 0x34c));
        }
    }
    return 0;
}
RE_HOOK(0x004FDFED, FettText_BarEvent);

// 004feb63: rectangle dialog: +0x78.. and +0x324..+0x330.
void __cdecl FettText_EditRects(FettObject *obj)
{
    s32 v78 = FIELD(obj, 0x78), v7c = FIELD(obj, 0x7c), v84 = FIELD(obj, 0x84), v80 = FIELD(obj, 0x80);
    s32 a = FIELD(obj, 0x324), b = FIELD(obj, 0x328), c = FIELD(obj, 0x32c), d = FIELD(obj, 0x330);
    PATCH(RE_ADDR(0x0061683C), v78);
    PATCH(RE_ADDR(0x00616898), v7c);
    PATCH(RE_ADDR(0x00616AC0), v80);
    PATCH(RE_ADDR(0x00616A64), v84);
    PATCH(RE_ADDR(0x00616B78), a);
    PATCH(RE_ADDR(0x00616BD4), b);
    PATCH(RE_ADDR(0x00616950), c);
    PATCH(RE_ADDR(0x006169AC), d);
    if (RUN_DIALOG(RE_ADDR(0x00616C88)) != 0)
        return;
    FIELD(obj, 0x78) = v78;
    FIELD(obj, 0x7c) = v7c;
    FIELD(obj, 0x80) = v80;
    FIELD(obj, 0x84) = v84;
    FIELD(obj, 0x324) = a;
    FIELD(obj, 0x328) = b;
    FIELD(obj, 0x32c) = c;
    FIELD(obj, 0x330) = d;
}

RE_HOOK(0x004FEB63, FettText_EditRects);

// 004fe67c: text options dialog: alignment flags, colours +0x70 / +0x1f4 / +0x1f8 and values +0x330, +0x1fc..+0x20c.
void __cdecl FettText_EditOptions(FettObject *obj)
{
    s32 f = FIELD(obj, 0x1f0);
    s32 c70r = FIELD(obj, 0x70) & 0xff, c70g = (FIELD(obj, 0x70) >> 8) & 0xff, c70b = (FIELD(obj, 0x70) >> 16) & 0xff;
    s32 v330 = FIELD(obj, 0x330);
    s32 c4r = FIELD(obj, 0x1f4) & 0xff, c4g = (FIELD(obj, 0x1f4) >> 8) & 0xff, c4b = (FIELD(obj, 0x1f4) >> 16) & 0xff;
    s32 c8r = FIELD(obj, 0x1f8) & 0xff, c8g = (FIELD(obj, 0x1f8) >> 8) & 0xff, c8b = (FIELD(obj, 0x1f8) >> 16) & 0xff;
    s32 vert = (f & 0x100) ? 2 : ((f & 0x200) != 0);
    s32 horiz = (f & 1) ? 2 : ((f & 2) != 0);
    s32 flag4 = (f & 4) != 0;
    s32 style = (f & 8) ? 1 : ((f & 0x10) ? 2 : 0);
    s32 flag20 = (f & 0x20) != 0;
    s32 v20c = FIELD(obj, 0x20c), v1fc = FIELD(obj, 0x1fc), v200 = FIELD(obj, 0x200), v204 = FIELD(obj, 0x204),
        v208 = FIELD(obj, 0x208);
    PATCH(RE_ADDR(0x00615EB4), c70r);
    PATCH(RE_ADDR(0x00615F10), c70g);
    PATCH(RE_ADDR(0x00615F6C), c70b);
    PATCH(RE_ADDR(0x00615FC8), v330);
    PATCH(RE_ADDR(0x006160DC), c4r);
    PATCH(RE_ADDR(0x00616138), c4g);
    PATCH(RE_ADDR(0x00616194), c4b);
    PATCH(RE_ADDR(0x006162A8), c8r);
    PATCH(RE_ADDR(0x00616304), c8g);
    PATCH(RE_ADDR(0x00616360), c8b);
    PATCH(RE_ADDR(0x00616418), vert);
    PATCH(RE_ADDR(0x006163BC), horiz);
    PATCH(RE_ADDR(0x00616474), flag4);
    PATCH(RE_ADDR(0x006164D0), style);
    PATCH(RE_ADDR(0x0061652C), flag20);
    PATCH(RE_ADDR(0x00616588), v20c);
    PATCH(RE_ADDR(0x0061669C), v1fc);
    PATCH(RE_ADDR(0x006166F8), v200);
    PATCH(RE_ADDR(0x00616754), v204);
    PATCH(RE_ADDR(0x006167B0), v208);
    if (RUN_DIALOG(RE_ADDR(0x00616808)) != 0)
        return;
    FIELD(obj, 0x1f0) &= ~3;
    if (horiz == 1)
        FIELD(obj, 0x1f0) |= 2;
    else if (horiz == 2)
        FIELD(obj, 0x1f0) |= 1;
    FIELD(obj, 0x1f0) &= ~0x300;
    if (vert == 1)
        FIELD(obj, 0x1f0) |= 0x200;
    else if (vert == 2)
        FIELD(obj, 0x1f0) |= 0x100;
    if (flag4 != 0)
        FIELD(obj, 0x1f0) |= 4;
    else
        FIELD(obj, 0x1f0) &= ~4;
    if (flag20 != 0)
        FIELD(obj, 0x1f0) |= 0x20;
    else
        FIELD(obj, 0x1f0) &= ~0x20;
    FIELD(obj, 0x1f0) &= ~0x18;
    if (style == 1)
        FIELD(obj, 0x1f0) |= 8;
    else if (style == 2)
        FIELD(obj, 0x1f0) |= 0x10;
    FIELD(obj, 0x70) = RGB(c70r, c70g, c70b) | (s32)0xff000000;
    FIELD(obj, 0x1f4) = RGB(c4r, c4g, c4b) | (s32)0xff000000;
    FIELD(obj, 0x1f8) = RGB(c8r, c8g, c8b) | (s32)0xff000000;
    FIELD(obj, 0x330) = v330;
    FIELD(obj, 0x20c) = v20c;
    FIELD(obj, 0x1fc) = v1fc;
    FIELD(obj, 0x200) = v200;
    FIELD(obj, 0x204) = v204;
    FIELD(obj, 0x208) = v208;
}

RE_HOOK(0x004FE67C, FettText_EditOptions);

// 004fe5b6: button callback of the properties dialog: 5 link to view (mode taken from the dialog's mode cell),
// 6 options, 7 rectangles, 8 edit text (after copying the "flag" cell into +0x1f0 bit 0x80).
s32 __cdecl FettText_PropsButton(s32 a, s32 b, s32 which)
{
    switch (which) {
    case 5:
        FettObject_LinkToViewDialog_t(*RE_GLOBAL(0x00615584, s32 *), TEXT_OBJ);
        break;
    case 6:
        FettText_EditOptions(TEXT_OBJ);
        break;
    case 7:
        FettText_EditRects(TEXT_OBJ);
        break;
    case 8:
        if (TEXT_FLAG != 0)
            FIELD(TEXT_OBJ, 0x1f0) |= 0x80;
        else
            FIELD(TEXT_OBJ, 0x1f0) &= ~0x80;
        FettText_EditText_e(TEXT_OBJ);
        break;
    }
    return 0;
}
RE_HOOK(0x004FE5B6, FettText_PropsButton);

// 004fe135: TEXT properties: +0x94, mode (+0x98 bits 8/0x10/0x20), alignment (+0x98 bits 1/2), flags from +0x1f0
// (0x80 stored in a global that the dialog edits, 0x400), +0x98 bits 9..11, +0x64/+0x68 and the colours +0x6c / +0x74.
void __cdecl FettText_EditProperties(FettObject *obj)
{
    TEXT_OBJ = obj;
    RE_GLOBAL(0x00615DE4, u32) = RE_CODE(0x004FE5B6);
    TEXT_FLAG = (FIELD(obj, 0x1f0) & 0x80) != 0;
    s32 v94 = FIELD(obj, 0x94);
    s32 mode;
    if ((FIELD(obj, 0x98) & 8) && (FIELD(obj, 0x98) & 0x20))
        mode = 3;
    else if ((FIELD(obj, 0x98) & 0x10) && (FIELD(obj, 0x98) & 0x20))
        mode = 4;
    else
        mode = (FIELD(obj, 0x98) & 8) ? 1 : ((FIELD(obj, 0x98) & 0x10) ? 2 : 0);
    s32 align = (FIELD(obj, 0x98) & 1) ? 2 : ((FIELD(obj, 0x98) & 2) != 0);
    s32 f400 = (FIELD(obj, 0x1f0) & 0x400) != 0;
    s32 bits = (FIELD(obj, 0x98) & 0xe00) >> 9;
    s32 v64 = FIELD(obj, 0x64), v68 = FIELD(obj, 0x68);
    s32 c6r = FIELD(obj, 0x6c) & 0xff, c6g = (FIELD(obj, 0x6c) >> 8) & 0xff, c6b = (FIELD(obj, 0x6c) >> 16) & 0xff,
        c6a = ((u32)FIELD(obj, 0x6c) >> 24) & 0xff;
    s32 c4r = FIELD(obj, 0x74) & 0xff, c4g = (FIELD(obj, 0x74) >> 8) & 0xff, c4b = (FIELD(obj, 0x74) >> 16) & 0xff,
        c4a = ((u32)FIELD(obj, 0x74) >> 24) & 0xff;
    PATCH(RE_ADDR(0x006154CC), v94);
    PATCH(RE_ADDR(0x00615584), mode);
    PATCH(RE_ADDR(0x00615528), align);
    PATCH(RE_ADDR(0x0061563C), f400);
    PATCH(RE_ADDR(0x0061591C), bits);
    PATCH(RE_ADDR(0x00615978), v64);
    PATCH(RE_ADDR(0x006159D4), v68);
    PATCH(RE_ADDR(0x00615A30), c6r);
    PATCH(RE_ADDR(0x00615A8C), c6g);
    PATCH(RE_ADDR(0x00615AE8), c6b);
    PATCH(RE_ADDR(0x00615B44), c6a);
    PATCH(RE_ADDR(0x00615C58), c4r);
    PATCH(RE_ADDR(0x00615CB4), c4g);
    PATCH(RE_ADDR(0x00615D10), c4b);
    PATCH(RE_ADDR(0x00615D6C), c4a);
    RE_GLOBAL(0x006155E0, s32 *) = &TEXT_FLAG;
    if (RUN_DIALOG(RE_ADDR(0x00615DC8)) != 0)
        return;
    FIELD(obj, 0x94) = v94;
    FIELD(obj, 0x1f0) &= ~0x400;
    if (f400 == 1)
        FIELD(obj, 0x1f0) |= 0x400;
    FIELD(obj, 0x98) &= ~0x18;
    if (mode == 1)
        FIELD(obj, 0x98) |= 8;
    else if (mode == 2)
        FIELD(obj, 0x98) |= 0x10;
    else if (mode == 3)
        FIELD(obj, 0x98) |= 0x28;
    else if (mode == 4)
        FIELD(obj, 0x98) |= 0x30;
    FIELD(obj, 0x98) &= ~3;
    if (align == 1)
        FIELD(obj, 0x98) |= 2;
    else if (align == 2)
        FIELD(obj, 0x98) |= 1;
    FIELD(obj, 0x98) &= ~0xe00;
    FIELD(obj, 0x98) |= (bits << 9) & 0xe00;
    if (TEXT_FLAG != 0)
        FIELD(obj, 0x1f0) |= 0x80;
    else
        FIELD(obj, 0x1f0) &= ~0x80;
    FIELD(obj, 0x64) = v64;
    FIELD(obj, 0x68) = v68;
    FIELD(obj, 0x6c) = RGB(c6r, c6g, c6b) | ((c6a & 0xff) << 24);
    FIELD(obj, 0x74) = RGB(c4r, c4g, c4b) | ((c4a & 0xff) << 24);
    FettText_Refresh_e(obj, 1);
}
RE_HOOK(0x004FE135, FettText_EditProperties);
