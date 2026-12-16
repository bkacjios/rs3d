// Fett/source/O_scroll_edit.c: SCROLL class: row list rebuild, SetValue and the properties dialogs (the property
// dialogs are static templates run through GUI slot +0x98 whose value cells are pointers patched at run time).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x00504158, void *, __cdecl, dbs_DatabaseOpen_e, (const char *dir, const char *name));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose_e, (void *db));
RE_FUNC(0x00504700, s32, __cdecl, dbs_RecordSeek_e, (void *db, s32 index, s32 mode));
RE_FUNC(0x00504EAF, s32, __cdecl, dbs_FieldSize_e, (void *db, s32 field));
RE_FUNC(0x00504D91, s32, __cdecl, dbs_FieldGet_e, (void *db, char *dst, s32 max, s32 field));
RE_FUNC(0x004F4042, void, __cdecl, FettScroll_Refresh_e, (FettObject *obj, s32 force));
RE_FUNC(0x004EF27A, void, __cdecl, FettObject_LinkToViewDialog_e, (s32 mode, FettObject *obj));
RE_FUNC(0x004F4E08, void, __cdecl, FettScroll_EditText_e, (FettObject *obj));
#define g_guiSvc_e RE_GLOBAL(0x00708640, void **)
#define RUN_DIALOG(tmpl) (((s32(__cdecl *)(s32, void *))g_guiSvc_e[0x98 / 4])(0, (void *)(tmpl)))
#define PATCH(addr, var) (RE_AT(addr, s32 *) = &(var))
#define SCROLL_OBJ RE_GLOBAL(0x0066AF70, FettObject *)

// 004f4538: frees the row texts (up to 500 pointers at +0x1e8) and reads the visible rows (first row +0xb04, +0x9c0
// rows, +0x9c4 records) from the database field +0x9e8; the first LF or CR of a row ends it.
void __cdecl FettScroll_UpdateItems(FettObject *obj)
{
    for (s32 i = 0; i < 500; i++) {
        if (FIELD(obj, 0x1e8 + i * 4) != 0) {
            g_fettMem->Free((void *)FIELD(obj, 0x1e8 + i * 4), STR(RE_ADDR(0x00610E80)), 0x1a4);
            FIELD(obj, 0x1e8 + i * 4) = 0;
        }
    }
    if (FIELD(obj, 0x9e0) == 0)
        FIELD(obj, 0x9e0) = (s32)dbs_DatabaseOpen_e(FCHARS(obj, 0x9ec), FCHARS(obj, 0xab4));
    if (FIELD(obj, 0x9e0) == 0)
        return;
    for (s32 i = FIELD(obj, 0xb04); i < FIELD(obj, 0xb04) + FIELD(obj, 0x9c0) && i < FIELD(obj, 0x9c4); i++) {
        dbs_RecordSeek_e((void *)FIELD(obj, 0x9e0), i, 0);
        s32 size = dbs_FieldSize_e((void *)FIELD(obj, 0x9e0), FIELD(obj, 0x9e8));
        s32 row = i - FIELD(obj, 0xb04);
        FIELD(obj, 0x1e8 + row * 4) = (s32)g_fettMem->Alloc(size + 1, STR(RE_ADDR(0x00610EAC)), 0x1b0);
        if (FIELD(obj, 0x1e8 + row * 4) == 0)
            continue;
        dbs_FieldGet_e((void *)FIELD(obj, 0x9e0), (char *)FIELD(obj, 0x1e8 + row * 4), size, FIELD(obj, 0x9e8));
        for (char *p = (char *)FIELD(obj, 0x1e8 + row * 4); *p != 0; p++) {
            if (*p == '\n' || *p == '\r') {
                *p = 0;
                break;
            }
        }
    }
}
RE_HOOK(0x004F4538, FettScroll_UpdateItems);

// 004f57c0: SetValue. 0x100 selects row a (clamped to -1..count-1) and scrolls it into view, 1 sets the database
// (dir a, name b, record c, field d), 2 clears it, 4 sets the first visible row.
s32 __cdecl FettScroll_SetValue(FettObject *obj, s32 msg, s32 a, s32 b, s32 c, s32 d)
{
    switch (msg) {
    case 0x100: {
        if (FIELD(obj, 0x9e4) == a)
            break;
        s32 oldTop = FIELD(obj, 0xb04);
        s32 sel;
        if (a > FIELD(obj, 0x9c4) - 1)
            sel = FIELD(obj, 0x9c4) - 1;
        else
            sel = a < -1 ? -1 : a;
        FIELD(obj, 0x9e4) = sel;
        if (FIELD(obj, 0x9e4) >= 0) {
            s32 top;
            if (FIELD(obj, 0xb04) > FIELD(obj, 0x9e4)) {
                top = FIELD(obj, 0x9e4);
            } else {
                s32 low = FIELD(obj, 0x9e4) - FIELD(obj, 0x9c0) + 1;
                top = FIELD(obj, 0xb04) < low ? low : FIELD(obj, 0xb04);
            }
            FIELD(obj, 0xb04) = top;
        }
        if (oldTop != FIELD(obj, 0xb04))
            FettScroll_UpdateItems(obj);
        if (FIELD(obj, 0xb18) != 0 && FIELD(FIELD(obj, 0xb18), 0x50) != 0) {
            s32 range = FIELD(obj, 0x9c4) - FIELD(obj, 0x9c0);
            ((s32(__cdecl *)(s32, s32, s32, s32, s32, s32, s32, s32))FIELD(FIELD(obj, 0xb18), 0x50))(
                FIELD(obj, 0xb18), 0xb, 0xf, 0, FIELD(obj, 0xb04), range < 0 ? 0 : range, 0, 0);
        }
        FIELD(obj, 0xb1c) = 0;
        break;
    }
    case 1:
        if (strcmp(FCHARS(obj, 0x9ec), (const char *)a) != 0 || strcmp(FCHARS(obj, 0xab4), (const char *)b) != 0) {
            if (FIELD(obj, 0x9e0) != 0) {
                dbs_DatabaseClose_e((void *)FIELD(obj, 0x9e0));
                FIELD(obj, 0x9e0) = 0;
            }
            Crt_Strcpy(FCHARS(obj, 0x9ec), (const char *)a);
            Crt_Strcpy(FCHARS(obj, 0xab4), (const char *)b);
        }
        FIELD(obj, 0x9e4) = c;
        FIELD(obj, 0x9e8) = d;
        FettScroll_Refresh_e(obj, 1);
        break;
    case 4:
        FIELD(obj, 0xb04) = a;
        FettScroll_UpdateItems(obj);
        FIELD(obj, 0xb1c) = 0;
        break;
    case 2:
        Crt_Strcpy(FCHARS(obj, 0x9ec), STR(RE_ADDR(0x0066AF94)));
        Crt_Strcpy(FCHARS(obj, 0xab4), STR(RE_ADDR(0x0066AF98)));
        FIELD(obj, 0x9e4) = 0;
        FIELD(obj, 0x9e8) = 0;
        if (FIELD(obj, 0x9e0) != 0) {
            dbs_DatabaseClose_e((void *)FIELD(obj, 0x9e0));
            FIELD(obj, 0x9e0) = 0;
        }
        FettScroll_Refresh_e(obj, 1);
        break;
    }
    return 0;
}
RE_HOOK(0x004F57C0, FettScroll_SetValue);

// 004f55f7: second dialog: the four +0x78.. values and the four +0xaf4.. margins.
void __cdecl FettScroll_EditRects(FettObject *obj)
{
    s32 v78 = FIELD(obj, 0x78), v7c = FIELD(obj, 0x7c), v84 = FIELD(obj, 0x84), v80 = FIELD(obj, 0x80);
    s32 f4 = FIELD(obj, 0xaf4), f8 = FIELD(obj, 0xaf8), fc = FIELD(obj, 0xafc), f0 = FIELD(obj, 0xb00);
    PATCH(RE_ADDR(0x006102B4), v78);
    PATCH(RE_ADDR(0x00610310), v7c);
    PATCH(RE_ADDR(0x00610538), v80);
    PATCH(RE_ADDR(0x006104DC), v84);
    PATCH(RE_ADDR(0x006105F0), f4);
    PATCH(RE_ADDR(0x0061064C), f8);
    PATCH(RE_ADDR(0x006103C8), fc);
    PATCH(RE_ADDR(0x00610424), f0);
    if (RUN_DIALOG(RE_ADDR(0x00610700)) == 0) {
        FIELD(obj, 0x78) = v78;
        FIELD(obj, 0x7c) = v7c;
        FIELD(obj, 0x80) = v80;
        FIELD(obj, 0x84) = v84;
        FIELD(obj, 0xaf4) = f4;
        FIELD(obj, 0xaf8) = f8;
        FIELD(obj, 0xafc) = fc;
        FIELD(obj, 0xb00) = f0;
    }
}

RE_HOOK(0x004F55F7, FettScroll_EditRects);

// 004f5250: list options dialog: scroll bar side (0 right, 1 left, 2 none), selection style, margins, colours.
void __cdecl FettScroll_EditOptions(FettObject *obj)
{
    s32 flags = FIELD(obj, 0x9bc);
    s32 bar = (flags & 4) ? 1 : ((flags & 8) ? 2 : 0);
    s32 align = (flags & 1) ? 2 : ((flags & 2) != 0);
    s32 sel = (flags & 0x20) ? 2 : ((flags & 0x10) != 0);
    s32 m0 = FIELD(obj, 0x9cc), m1 = FIELD(obj, 0x9d0), m2 = FIELD(obj, 0x9d4), m3 = FIELD(obj, 0x9d8), m4 = FIELD(obj, 0x9dc);
    s32 br = FIELD(obj, 0x1e4) & 0xff, bg = (FIELD(obj, 0x1e4) >> 8) & 0xff, bb = (FIELD(obj, 0x1e4) >> 16) & 0xff;
    s32 sr = FIELD(obj, 0x1e0) & 0xff, sg = (FIELD(obj, 0x1e0) >> 8) & 0xff, sb = (FIELD(obj, 0x1e0) >> 16) & 0xff;
    PATCH(RE_ADDR(0x0060FB54), align);
    PATCH(RE_ADDR(0x0060FBB0), bar);
    PATCH(RE_ADDR(0x0060FC0C), sel);
    PATCH(RE_ADDR(0x0060FD20), m0);
    PATCH(RE_ADDR(0x0060FD7C), m1);
    PATCH(RE_ADDR(0x0060FDD8), m2);
    PATCH(RE_ADDR(0x0060FE34), m3);
    PATCH(RE_ADDR(0x0060FE90), m4);
    PATCH(RE_ADDR(0x00610170), br);
    PATCH(RE_ADDR(0x006101CC), bg);
    PATCH(RE_ADDR(0x00610228), bb);
    PATCH(RE_ADDR(0x0060FFA4), sr);
    PATCH(RE_ADDR(0x00610000), sg);
    PATCH(RE_ADDR(0x0061005C), sb);
    if (RUN_DIALOG(RE_ADDR(0x00610280)) != 0)
        return;
    FIELD(obj, 0x9bc) &= ~3;
    if (align == 1)
        FIELD(obj, 0x9bc) |= 2;
    else if (align == 2)
        FIELD(obj, 0x9bc) |= 1;
    FIELD(obj, 0x9bc) &= ~0xc;
    if (bar == 1)
        FIELD(obj, 0x9bc) |= 4;
    else if (bar == 2)
        FIELD(obj, 0x9bc) |= 8;
    FIELD(obj, 0x9bc) &= ~0x30;
    if (sel == 1)
        FIELD(obj, 0x9bc) |= 0x10;
    else if (sel == 2)
        FIELD(obj, 0x9bc) |= 0x20;
    FIELD(obj, 0x9cc) = m0;
    FIELD(obj, 0x9d0) = m1;
    FIELD(obj, 0x9d4) = m2;
    FIELD(obj, 0x9d8) = m3;
    FIELD(obj, 0x9dc) = m4;
    FIELD(obj, 0x1e4) = (br & 0xff) | ((bg & 0xff) << 8) | ((bb & 0xff) << 16) | (s32)0xff000000;
    FIELD(obj, 0x1e0) = (sr & 0xff) | ((sg & 0xff) << 8) | ((sb & 0xff) << 16) | (s32)0xff000000;
}

RE_HOOK(0x004F5250, FettScroll_EditOptions);

// 004f51d5: button callback of the properties dialog: 2 link to view, 3 options, 4 rectangles, 5 edit database.
s32 __cdecl FettScroll_PropsButton(s32 a, s32 b, s32 which)
{
    switch (which) {
    case 2:
        FettObject_LinkToViewDialog_e(2, SCROLL_OBJ);
        break;
    case 3:
        FettScroll_EditOptions(SCROLL_OBJ);
        break;
    case 4:
        FettScroll_EditRects(SCROLL_OBJ);
        break;
    case 5:
        FettScroll_EditText_e(SCROLL_OBJ);
        break;
    }
    return 0;
}
RE_HOOK(0x004F51D5, FettScroll_PropsButton);

// 004f4e7e: SCROLL properties: +0x94, mode (flag 1 = 2, flag 2 = 1), +0x98 bits 9..11, +0x64/+0x68, the colours
// +0x6c / +0x74 (r g b a) and +0x70 (r g b), +0xb00.
void __cdecl FettScroll_EditProperties(FettObject *obj)
{
    SCROLL_OBJ = obj;
    RE_GLOBAL(0x0060FB3C, u32) = RE_CODE(0x004F51D5);
    s32 v94 = FIELD(obj, 0x94);
    s32 mode = (FIELD(obj, 0x98) & 1) ? 2 : ((FIELD(obj, 0x98) & 2) != 0);
    s32 bits = (FIELD(obj, 0x98) & 0xe00) >> 9;
    s32 v64 = FIELD(obj, 0x64), v68 = FIELD(obj, 0x68);
    s32 c6r = FIELD(obj, 0x6c) & 0xff, c6g = (FIELD(obj, 0x6c) >> 8) & 0xff, c6b = (FIELD(obj, 0x6c) >> 16) & 0xff,
        c6a = ((u32)FIELD(obj, 0x6c) >> 24) & 0xff;
    s32 c4r = FIELD(obj, 0x74) & 0xff, c4g = (FIELD(obj, 0x74) >> 8) & 0xff, c4b = (FIELD(obj, 0x74) >> 16) & 0xff,
        c4a = ((u32)FIELD(obj, 0x74) >> 24) & 0xff;
    s32 c0r = FIELD(obj, 0x70) & 0xff, c0g = (FIELD(obj, 0x70) >> 8) & 0xff, c0b = (FIELD(obj, 0x70) >> 16) & 0xff;
    s32 vb0 = FIELD(obj, 0xb00);
    PATCH(RE_ADDR(0x0060F16C), v94);
    PATCH(RE_ADDR(0x0060F1C8), mode);
    PATCH(RE_ADDR(0x0060F44C), bits);
    PATCH(RE_ADDR(0x0060F4A8), v64);
    PATCH(RE_ADDR(0x0060F504), v68);
    PATCH(RE_ADDR(0x0060F560), c6r);
    PATCH(RE_ADDR(0x0060F5BC), c6g);
    PATCH(RE_ADDR(0x0060F618), c6b);
    PATCH(RE_ADDR(0x0060F674), c6a);
    PATCH(RE_ADDR(0x0060F788), c4r);
    PATCH(RE_ADDR(0x0060F7E4), c4g);
    PATCH(RE_ADDR(0x0060F840), c4b);
    PATCH(RE_ADDR(0x0060F89C), c4a);
    PATCH(RE_ADDR(0x0060F9B0), c0r);
    PATCH(RE_ADDR(0x0060FA0C), c0g);
    PATCH(RE_ADDR(0x0060FA68), c0b);
    PATCH(RE_ADDR(0x0060FAC4), vb0);
    if (RUN_DIALOG(RE_ADDR(0x0060FB20)) != 0)
        return;
    FIELD(obj, 0x94) = v94;
    FIELD(obj, 0x98) &= ~3;
    if (mode == 1)
        FIELD(obj, 0x98) |= 2;
    else if (mode == 2)
        FIELD(obj, 0x98) |= 1;
    FIELD(obj, 0x98) &= ~0xe00;
    FIELD(obj, 0x98) |= (bits << 9) & 0xe00;
    FIELD(obj, 0x64) = v64;
    FIELD(obj, 0x68) = v68;
    FIELD(obj, 0x6c) = (c6r & 0xff) | ((c6g & 0xff) << 8) | ((c6b & 0xff) << 16) | ((c6a & 0xff) << 24);
    FIELD(obj, 0x74) = (c4r & 0xff) | ((c4g & 0xff) << 8) | ((c4b & 0xff) << 16) | ((c4a & 0xff) << 24);
    FIELD(obj, 0x70) = (c0r & 0xff) | ((c0g & 0xff) << 8) | ((c0b & 0xff) << 16) | (s32)0xff000000;
    FIELD(obj, 0xb00) = vb0;
    FettScroll_Refresh_e(obj, 1);
}
RE_HOOK(0x004F4E7E, FettScroll_EditProperties);
