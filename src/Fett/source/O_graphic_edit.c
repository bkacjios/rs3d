// Fett/source/O_graphic_edit.c: GRAPHIC class editor slots: EditText (flip / rotate menu), ResizeQuery (crop rectangle
// drag) and EditProperties (static template run through GUI slot +0x98). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"

#define g_guiSvc_ge RE_GLOBAL(0x00708640, void **)
#define PATCH(addr, var) (RE_AT(addr, s32 *) = &(var))

RE_FUNC(0x004FF910, void, __cdecl, FettGraphic_Refresh_ge, (FettObject *obj, s32 force));

// 0050037a: "Manipulate Graphic" menu. The graphic keeps its crop rectangle at +0x1e8 (x, y, w, h) and the size of the
// whole picture at +0x1f8 / +0x1fc; the flags +0xb34 (0x8 / 0x10 / 0x20) say how the picture is mirrored.
// Entries: 0 toggles 0x8, 1 toggles 0x8 and 0x20, 2 / 3 toggle the 0x10 / 0x20 pair and rotate the crop rectangle
// (swap width / height, x / y and the picture size, then mirror x resp. y). The text list is at 0x618a30.
void __cdecl FettGraphic_EditText(FettObject *obj)
{
    if (FIELD(obj, 0x1e0) == 0)
        return;
    s32 choice = ((s32(__cdecl *)(s32, const char *, s32, void *, s32))g_guiSvc_ge[0x7c / 4])(
        0, "^f02Manipulate Graphic", 5, (void *)RE_ADDR(0x00618A30), 0);
    switch (choice) {
    case 0:
        FIELD(obj, 0xb34) ^= 0x8;
        break;
    case 1:
        FIELD(obj, 0xb34) ^= 0x8;
        FIELD(obj, 0xb34) ^= 0x20;
        break;
    case 2: {
        if ((FIELD(obj, 0xb34) & 0x10) != 0)
            FIELD(obj, 0xb34) ^= 0x20;
        FIELD(obj, 0xb34) ^= 0x10;
        s32 t = FIELD(obj, 0x1f0);
        FIELD(obj, 0x1f0) = FIELD(obj, 0x1f4);
        FIELD(obj, 0x1f4) = t;
        t = FIELD(obj, 0x1e8);
        FIELD(obj, 0x1e8) = FIELD(obj, 0x1ec);
        FIELD(obj, 0x1ec) = t;
        t = FIELD(obj, 0x1f8);
        FIELD(obj, 0x1f8) = FIELD(obj, 0x1fc);
        FIELD(obj, 0x1fc) = t;
        FIELD(obj, 0x1e8) = FIELD(obj, 0x1f8) - FIELD(obj, 0x1e8) - FIELD(obj, 0x1f0);
        break;
    }
    case 3: {
        if ((FIELD(obj, 0xb34) & 0x10) == 0)
            FIELD(obj, 0xb34) ^= 0x20;
        FIELD(obj, 0xb34) ^= 0x10;
        s32 t = FIELD(obj, 0x1f0);
        FIELD(obj, 0x1f0) = FIELD(obj, 0x1f4);
        FIELD(obj, 0x1f4) = t;
        t = FIELD(obj, 0x1e8);
        FIELD(obj, 0x1e8) = FIELD(obj, 0x1ec);
        FIELD(obj, 0x1ec) = t;
        t = FIELD(obj, 0x1f8);
        FIELD(obj, 0x1f8) = FIELD(obj, 0x1fc);
        FIELD(obj, 0x1fc) = t;
        FIELD(obj, 0x1ec) = FIELD(obj, 0x1fc) - FIELD(obj, 0x1ec) - FIELD(obj, 0x1f4);
        break;
    }
    default:
        return;
    }
    FettGraphic_Refresh_ge(obj, 1);
}
RE_HOOK(0x0050037A, FettGraphic_EditText);

// Drag state shared between the calls of one resize drag (set up by the call with c != 0).
#define rs_mouseX RE_GLOBAL(0x006729C0, s32)    // current mouse position
#define rs_startX RE_GLOBAL(0x006729C4, s32)    // mouse position at the start of the drag
#define rs_crop(i) RE_ARRAY(0x006729D0, s32)[i]   // crop rectangle at the start (x, y, w, h)
#define rs_startY RE_GLOBAL(0x006729E0, s32)
#define rs_mouseY RE_GLOBAL(0x006A5E50, s32)
#define rs_rect(i) RE_ARRAY(0x006A5CA8, s32)[i]   // on screen rectangle at the start (x, y, w, h)

// 005011b9: resizing the shown part of the picture by dragging a handle (1 left top, 2 right top, 3 right bottom,
// 4 left bottom). The mouse motion is scaled from screen to picture pixels, clamped to the picture (+0x1f8 / +0x1fc)
// and written to the crop rectangle at +0x1e8; *dx / *dy are corrected to the clamped motion. c != 0 starts a drag.
// Holding key 0x166 (or an unsupported handle) restores the crop rectangle.
s32 __cdecl FettGraphic_ResizeQuery(FettObject *obj, s32 handle, s32 *dx, s32 *dy, s32 a, s32 b, s32 c)
{
    rs_mouseX = *dx;
    rs_mouseY = *dy;
    if (c != 0) {
        for (s32 i = 0; i < 4; i++) {
            rs_crop(i) = FIELD(obj, 0x1e8 + i * 4);
            rs_rect(i) = FIELD(obj, 0x34 + i * 4);
        }
        rs_startX = rs_mouseX;
        rs_startY = rs_mouseY;
        return 0;
    }
    if (((s32(__cdecl *)(s32))RE_GLOBAL(0x0070864C, void **)[1])(0x166) == 0 && FIELD(obj, 0x1e0) != 0 && handle >= 1 &&
        handle <= 4) {
        s32 limW = FIELD(obj, 0x1f8), limH = FIELD(obj, 0x1fc);
        s32 vx0 = (rs_mouseX - rs_startX) * rs_crop(2) / rs_rect(2);
        s32 vy0 = (rs_mouseY - rs_startY) * rs_crop(3) / rs_rect(3);
        s32 vx = vx0, vy = vy0;
        s32 cx = rs_crop(0), cy = rs_crop(1), cw = rs_crop(2), ch = rs_crop(3);
        switch (handle) {
        case 1:
            if (cx + vx < 0)
                vx = -cx;
            if (cw - vx < 1)
                vx = cw - 1;
            if (cy + vy < 0)
                vy = -cy;
            if (ch - vy < 1)
                vy = ch - 1;
            FIELD(obj, 0x1e8) = cx + vx;
            FIELD(obj, 0x1ec) = cy + vy;
            FIELD(obj, 0x1f0) = cw - vx;
            FIELD(obj, 0x1f4) = ch - vy;
            break;
        case 2:
            if (cx + cw + vx > limW)
                vx = limW - cx - cw;
            if (cw + vx < 1)
                vx = -cw + 1;
            if (cy + vy < 0)
                vy = -cy;
            if (ch - vy < 1)
                vy = ch - 1;
            FIELD(obj, 0x1f0) = cw + vx;
            FIELD(obj, 0x1ec) = cy + vy;
            FIELD(obj, 0x1f4) = ch - vy;
            break;
        case 3:
            if (cx + cw + vx > limW)
                vx = limW - cx - cw;
            if (cw + vx < 1)
                vx = -cw + 1;
            if (cy + ch + vy > limH)
                vy = limH - cy - ch;
            if (ch + vy < 1)
                vy = -ch + 1;
            FIELD(obj, 0x1f0) = cw + vx;
            FIELD(obj, 0x1f4) = ch + vy;
            break;
        case 4:
            if (cx + vx < 0)
                vx = -cx;
            if (cw - vx < 1)
                vx = cw - 1;
            if (cy + ch + vy > limH)
                vy = limH - cy - ch;
            if (ch + vy < 1)
                vy = -ch + 1;
            FIELD(obj, 0x1e8) = cx + vx;
            FIELD(obj, 0x1f0) = cw - vx;
            FIELD(obj, 0x1f4) = ch + vy;
            break;
        }
        if (vx != vx0)
            *dx = rs_rect(2) * vx / cw + rs_startX;
        if (vy != vy0)
            *dy = rs_rect(3) * vy / ch + rs_startY;
    } else {
        for (s32 i = 0; i < 4; i++)
            FIELD(obj, 0x1e8 + i * 4) = rs_crop(i);
    }
    return 0;
}
RE_HOOK(0x005011B9, FettGraphic_ResizeQuery);

// 005005f6: GRAPHIC properties dialog (static template 0x618158). The callback (0x500b64, still the original) opens the
// file / link / text dialogs. Edits +0x94, the anchor mode (flags +0x98 bits 3 / 4 / 5), the origin side (bits 0 / 1),
// two stretch modes in +0xb34, the shade mode (+0x98 bits 9..11), +0x64 / +0x68 and the colours +0x6c / +0x74.
void __cdecl FettGraphic_EditProperties(FettObject *obj)
{
    RE_GLOBAL(0x006A5E48, FettObject *) = obj;
    RE_GLOBAL(0x00618174, u32) = RE_CODE(0x00500B64);
    u32 f98 = FIELD(obj, 0x98), fb34 = FIELD(obj, 0xb34);
    s32 v94 = FIELD(obj, 0x94);
    s32 anchor;
    if ((f98 & 8) && (f98 & 0x20))
        anchor = 3;
    else if ((f98 & 0x10) && (f98 & 0x20))
        anchor = 4;
    else if (f98 & 8)
        anchor = 1;
    else
        anchor = (f98 & 0x10) ? 2 : 0;
    s32 side = (f98 & 1) ? 2 : ((f98 & 2) ? 1 : 0);
    s32 modeA = (fb34 & 0x80) ? 1 : ((fb34 & 0x100) ? 2 : ((fb34 & 0x8000) ? 3 : 0));
    s32 modeB = (fb34 & 0x400) ? 1 : ((fb34 & 0x800) ? 2 : ((fb34 & 0x10000) ? 3 : 0));
    s32 shade = (f98 & 0xe00) >> 9;
    s32 v64 = FIELD(obj, 0x64), v68 = FIELD(obj, 0x68);
    u32 c6c = FIELD(obj, 0x6c), c74 = FIELD(obj, 0x74);
    s32 r6c = c6c & 0xff, g6c = (c6c >> 8) & 0xff, b6c = (c6c >> 16) & 0xff, a6c = (c6c >> 24) & 0xff;
    s32 r74 = c74 & 0xff, g74 = (c74 >> 8) & 0xff, b74 = (c74 >> 16) & 0xff, a74 = (c74 >> 24) & 0xff;
    PATCH(RE_ADDR(0x0061785C), v94);
    PATCH(RE_ADDR(0x006178B8), side);
    PATCH(RE_ADDR(0x00617914), modeA);
    PATCH(RE_ADDR(0x006179CC), anchor);
    PATCH(RE_ADDR(0x00617970), modeB);
    PATCH(RE_ADDR(0x00617CAC), shade);
    PATCH(RE_ADDR(0x00617D08), v64);
    PATCH(RE_ADDR(0x00617D64), v68);
    PATCH(RE_ADDR(0x00617DC0), r6c);
    PATCH(RE_ADDR(0x00617E1C), g6c);
    PATCH(RE_ADDR(0x00617E78), b6c);
    PATCH(RE_ADDR(0x00617ED4), a6c);
    PATCH(RE_ADDR(0x00617FE8), r74);
    PATCH(RE_ADDR(0x00618044), g74);
    PATCH(RE_ADDR(0x006180A0), b74);
    PATCH(RE_ADDR(0x006180FC), a74);
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_ge[0x98 / 4])(0, (void *)RE_ADDR(0x00618158)) != 0)
        return;
    FIELD(obj, 0x94) = v94;
    FIELD(obj, 0x98) &= ~0x18;
    if (anchor == 1)
        FIELD(obj, 0x98) |= 0x8;
    else if (anchor == 2)
        FIELD(obj, 0x98) |= 0x10;
    else if (anchor == 3)
        FIELD(obj, 0x98) |= 0x28;
    else if (anchor == 4)
        FIELD(obj, 0x98) |= 0x30;
    FIELD(obj, 0x98) &= ~3;
    if (side == 1)
        FIELD(obj, 0x98) |= 2;
    else if (side == 2)
        FIELD(obj, 0x98) |= 1;
    FIELD(obj, 0xb34) &= 0xffff7e7f;
    if (modeA == 1)
        FIELD(obj, 0xb34) |= 0x80;
    if (modeA == 2)
        FIELD(obj, 0xb34) |= 0x100;
    if (modeA == 3)
        FIELD(obj, 0xb34) |= 0x8000;
    FIELD(obj, 0xb34) &= 0xfffef3ff;
    if (modeB == 1)
        FIELD(obj, 0xb34) |= 0x400;
    if (modeB == 2)
        FIELD(obj, 0xb34) |= 0x800;
    if (modeB == 3)
        FIELD(obj, 0xb34) |= 0x10000;
    FIELD(obj, 0x98) &= ~0xe00;
    FIELD(obj, 0x98) |= (shade << 9) & 0xe00;
    FIELD(obj, 0x64) = v64;
    FIELD(obj, 0x68) = v68;
    FIELD(obj, 0x6c) = (r6c & 0xff) | ((g6c & 0xff) << 8) | ((b6c & 0xff) << 16) | ((a6c & 0xff) << 24);
    FIELD(obj, 0x74) = (r74 & 0xff) | ((g74 & 0xff) << 8) | ((b74 & 0xff) << 16) | ((a74 & 0xff) << 24);
}
RE_HOOK(0x005005F6, FettGraphic_EditProperties);
