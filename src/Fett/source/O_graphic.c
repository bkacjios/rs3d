// Fett/source/O_graphic.c (assert path): the GRAPHIC class (0xb74 byte objects): Create and Destroy.
// Class data: +0x1e0 image handle (BITMAP service slot 1 frees it), +0xb20/+0xb24 = 255,
// +0xb34 = 1, +0xb48/+0xb4c = -1, +0xb5c = 1.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

#define g_fettImgSvc RE_GLOBAL(0x00708620, void **)

// 004ff3b6
s32 __cdecl FettGraphic_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0xb74, 0x00619214, 0xe1);
    if (r != 0)
        return r;
    FIELD(*out, 0xb34) = 1;
    FIELD(*out, 0xb48) = -1;
    FIELD(*out, 0xb4c) = -1;
    FIELD(*out, 0xb20) = 0xff;
    FIELD(*out, 0xb24) = 0xff;
    FIELD(*out, 0xb5c) = 1;
    return 0;
}
RE_HOOK(0x004FF3B6, FettGraphic_Create);

// 004ff465
void __cdecl FettGraphic_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (obj == 0) {
        Insane_ErrorPrintf(STR(0x00619264), STR(0x0061923C), 0xfd);
    } else if (o == 0) {
        Insane_ErrorPrintf(STR(0x006192AC), STR(0x00619284), 0xfe);
    } else {
        if (FIELD(o, 0x1e0) != 0)
            ((void(__cdecl *)(void *))g_fettImgSvc[1])((u8 *)o + 0x1e0);
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(0x006192CC), 0x102);
        *obj = 0;
    }
}
RE_HOOK(0x004FF465, FettGraphic_Destroy);

// 004ff501: 2 skipped lines, then "%d %d %d %d" (+0x1e8..0x1f4), (+0xb18..0xb24), "%d %d" (+0xb28, +0xb2c),
// "%d %ld" (+0xb30, +0xb34), "%d %d %d %d" (+0xb08..0xb14), 2 skipped lines and the two record references
// (+0x200, +0x2c8). The reads go to a local 80 byte line buffer.
s32 __cdecl FettGraphic_ReadScript(void *file, FettObject *obj)
{
    char line[80];
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", FPTR(obj, 0x1e8), FPTR(obj, 0x1ec), FPTR(obj, 0x1f0), FPTR(obj, 0x1f4));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", FPTR(obj, 0xb18), FPTR(obj, 0xb1c), FPTR(obj, 0xb20), FPTR(obj, 0xb24));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d", FPTR(obj, 0xb28), FPTR(obj, 0xb2c));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %ld", FPTR(obj, 0xb30), FPTR(obj, 0xb34));
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", FPTR(obj, 0xb08), FPTR(obj, 0xb0c), FPTR(obj, 0xb10), FPTR(obj, 0xb14));
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x200), FettSkipTokens(line, 0));
    g_fettFile->Gets(file, line, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x2c8), FettSkipTokens(line, 0));
    return 0;
}
RE_HOOK(0x004FF501, FettGraphic_ReadScript);

// 004ff71b
s32 __cdecl FettGraphic_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(0x00619328));
    g_fettFile->Printf(file, "%sGRAPHIC\n", pad);
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, FIELD(obj, 0x1e8), FIELD(obj, 0x1ec), FIELD(obj, 0x1f0),
                       FIELD(obj, 0x1f4));
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, FIELD(obj, 0xb18), FIELD(obj, 0xb1c), FIELD(obj, 0xb20),
                       FIELD(obj, 0xb24));
    g_fettFile->Printf(file, "%s\t%d %d\n", pad, FIELD(obj, 0xb28), FIELD(obj, 0xb2c));
    g_fettFile->Printf(file, "%s\t%d %ld\n", pad, FIELD(obj, 0xb30), FIELD(obj, 0xb34));
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, FIELD(obj, 0xb08), FIELD(obj, 0xb0c), FIELD(obj, 0xb10),
                       FIELD(obj, 0xb14));
    g_fettFile->Printf(file, "\n");
    g_fettFile->Printf(file, "\n");
    g_fettFile->Printf(file, "%s\t%s\n", pad, FCHARS(obj, 0x200));
    g_fettFile->Printf(file, "%s\t%s\n", pad, FCHARS(obj, 0x2c8));
    return 0;
}
RE_HOOK(0x004FF71B, FettGraphic_WriteScript);

u32 __cdecl Insane_Random(s32 range);
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_g, (InsaneRect *r));

// 004ff94d: GRAPHIC layout (4 arguments; `ticks` is a millisecond clock). Steps the frame animation: mode +0xb08
// (1 play once then hold/loop, 2 backwards, 3 ping-pong, 4 random frame) at +0xb0c frames per second; frame +0xb60
// of +0xb5c, repeat counter +0xb64 against the limits +0xb10 (forward) / +0xb14 (backward), direction +0xb68,
// time accumulator +0xb70 (clamped to 0..100 ms) and last clock +0xb6c. `trigger` (from the style bits and the
// flags +0xb34 & 0x8000 / 0x10000) is 0 = none, 1 = restart/pause request, 2 = the opposite one.
// Then, like the other layouts, caches offset (+0xb18 / +0xb1c scaled), level (+0xb20 / +0xb24), style and frame and
// dirties the old and new rectangle (+0xb38) when one of them changed.
void __cdecl FettGraphic_Layout(FettObject *obj, s32 scale, s32 force, s32 ticks)
{
    s32 style = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    s32 trigger;
    if ((FIELD(obj, 0xb34) & 0x8000) != 0)
        trigger = style + 1;
    else if ((FIELD(obj, 0xb34) & 0x10000) != 0)
        trigger = (style == 2) + 1;
    else
        trigger = 0;
    s32 oldFrame = FIELD(obj, 0xb60);

    if (FIELD(obj, 0xb08) != 0 && FIELD(obj, 0xb0c) != 0) {
        s32 period = 1000 / FIELD(obj, 0xb0c);
        s32 acc = ticks - FIELD(obj, 0xb6c) + FIELD(obj, 0xb70);
        if (acc < 0) {
            FIELD(obj, 0xb70) = 0;
        } else if (acc < period) {
            FIELD(obj, 0xb70) = acc;
        } else {
            s32 rest = acc - period;
            FIELD(obj, 0xb70) = rest > 100 ? 100 : (rest < 0 ? 0 : rest);
            switch (FIELD(obj, 0xb08)) {
            case 1:
                if (trigger == 1 && FIELD(obj, 0xb60) == 0)
                    break;
                if (FIELD(obj, 0xb60) < FIELD(obj, 0xb5c) - 1) {
                    FIELD(obj, 0xb60)++;
                    FIELD(obj, 0xb64) = 0;
                } else {
                    FIELD(obj, 0xb64)++;
                    if (FIELD(obj, 0xb64) >= FIELD(obj, 0xb10))
                        FIELD(obj, 0xb60) = 0;
                }
                break;
            case 2:
                if (FIELD(obj, 0xb60) > 0) {
                    FIELD(obj, 0xb60)--;
                    FIELD(obj, 0xb64) = 0;
                } else if (trigger != 1) {
                    FIELD(obj, 0xb64)++;
                    if (FIELD(obj, 0xb64) >= FIELD(obj, 0xb14))
                        FIELD(obj, 0xb60) = FIELD(obj, 0xb5c) - 1;
                }
                break;
            case 3:
                if (trigger != 0) {
                    if (trigger == 1)
                        FIELD(obj, 0xb68) = 1;
                    else if (trigger == 2)
                        FIELD(obj, 0xb68) = 0;
                }
                if (FIELD(obj, 0xb68) == 0) {
                    if (FIELD(obj, 0xb60) < FIELD(obj, 0xb5c) - 1) {
                        FIELD(obj, 0xb60)++;
                        FIELD(obj, 0xb64) = 0;
                    } else if (trigger != 2) {
                        FIELD(obj, 0xb64)++;
                        if (FIELD(obj, 0xb64) >= FIELD(obj, 0xb10))
                            FIELD(obj, 0xb68) = 1;
                    }
                } else if (FIELD(obj, 0xb60) > 0) {
                    FIELD(obj, 0xb60)--;
                    FIELD(obj, 0xb64) = 0;
                } else if (trigger != 1) {
                    FIELD(obj, 0xb64)++;
                    if (FIELD(obj, 0xb64) >= FIELD(obj, 0xb14))
                        FIELD(obj, 0xb68) = 0;
                }
                break;
            case 4:
                if (trigger != 1)
                    FIELD(obj, 0xb60) = Insane_Random(FIELD(obj, 0xb5c));
                break;
            }
        }
        FIELD(obj, 0xb6c) = ticks;
    }

    u8 level = (u8)(FIELD(obj, 0xb20) + ((scale * (FIELD(obj, 0xb24) - FIELD(obj, 0xb20))) >> 16));
    s32 x = FIELD(obj, 0xb18) - ((scale * FIELD(obj, 0xb18)) >> 16);
    s32 y = FIELD(obj, 0xb1c) - ((scale * FIELD(obj, 0xb1c)) >> 16);
    u32 flags = obj->flags;
    if (FIELD(obj, 0xb58) == 0 || x != FIELD(obj, 0xb48) || y != FIELD(obj, 0xb4c) || level != FIELD(obj, 0xb50) ||
        ((style & 3) != (FIELD(obj, 0xb54) & 3) && ((flags & 0xe00) == 0x600 || (flags & 0xe00) == 0x800)) ||
        ((style & 1) != (FIELD(obj, 0xb54) & 1) && (FIELD(obj, 0xb34) & 0x180) != 0) ||
        ((style & 2) != (FIELD(obj, 0xb54) & 2) && (FIELD(obj, 0xb34) & 0xc00) != 0) || FIELD(obj, 0xb60) != oldFrame ||
        force != 0) {
        FettDirty_Add_g((InsaneRect *)FPTR(obj, 0xb38));
        s32 grow = obj->unk_064 + obj->unk_068;
        FIELD(obj, 0xb38) = obj->rect.x - grow + x;
        FIELD(obj, 0xb3c) = obj->rect.y - grow + y;
        FIELD(obj, 0xb40) = obj->rect.w + grow + grow;
        FIELD(obj, 0xb44) = obj->rect.h + grow + grow;
        FettDirty_Add_g((InsaneRect *)FPTR(obj, 0xb38));
    }
    if (scale == 0x10000) {
        // finished: forget the offset and the object's timing, drop the cache
        FIELD(obj, 0xb18) = 0;
        FIELD(obj, 0xb1c) = 0;
        obj->animStart = 0;
        obj->animLength = 0;
        FIELD(obj, 0xb58) = 0;
    }
    FIELD(obj, 0xb58) = 1;   // set again straight away: the line above never has any effect
    FIELD(obj, 0xb48) = x;
    FIELD(obj, 0xb4c) = y;
    FIELD(obj, 0xb50) = level;
    FIELD(obj, 0xb54) = style;
}
RE_HOOK(0x004FF94D, FettGraphic_Layout);

RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit_g, (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x0052EE70, void, __cdecl, Bitmap_BlendBlit_g,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette, s16 alpha));

// 004fffd7: GRAPHIC draw. The object's rectangle grown by the margins and moved by the layout offset (+0xb48 /
// +0xb4c) is clipped to `clip`; draws the shade and the editor frame, then the current frame (frame +0xb60, plus the
// +0xb5c offset when the hover / pressed styles apply) of the image +0x1e0 (BITMAP service slot 7: handle, frame, 5)
// with the palette at +0x308, or +0x708 for the highlighted state, blended when the level +0xb50 is below 0xfe or
// flags 0x1004 are set. Frames are not drawn in play mode (flags 0xe00 == 0x800 together with 4).
// The original passes its own rectangle as clip even when `clip` was null (then it is uninitialised): the C version
// always computes the rectangle, and only intersects it with `clip` when one is given.
s32 __cdecl FettGraphic_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    InsaneRect vis;
    s32 grow = obj->unk_068 + obj->unk_064;
    vis.x = obj->rect.x - obj->unk_068 - obj->unk_064 + FIELD(obj, 0xb48);
    vis.y = obj->rect.y - obj->unk_068 - obj->unk_064 + FIELD(obj, 0xb4c);
    vis.w = obj->rect.w + grow * 2;
    vis.h = obj->rect.h + grow * 2;
    if (clip != 0) {
        s32 r = Fett_RectIntersect(&vis, &vis, clip);
        if (r != 0)
            return r;
    }
    Fett_DrawShade(obj, dst, &vis, obj->rect.x + FIELD(obj, 0xb48), obj->rect.y + FIELD(obj, 0xb4c), obj->rect.w,
                         obj->rect.h, ((u32)FIELD(obj, 0xb50) * (obj->unk_074 >> 24)) >> 8);
    Fett_DrawEditorFrame(obj, dst, &vis, obj->rect.x + FIELD(obj, 0xb48), obj->rect.y + FIELD(obj, 0xb4c),
                               obj->rect.w, obj->rect.h, ((u32)FIELD(obj, 0xb50) * (obj->unk_06c >> 24)) >> 8);
    if ((obj->flags & 0xe00) == 0x800 && (obj->flags & 4) != 0)
        return 0;
    if (FIELD(obj, 0x1e0) == 0)
        return 0;

    s32 frameOffset = 0;
    if ((FIELD(obj, 0xb34) & 0x80) != 0 && (FIELD(obj, 0xb54) & 1) != 0)
        frameOffset += FIELD(obj, 0xb5c);
    if ((FIELD(obj, 0xb34) & 0x400) != 0 && (FIELD(obj, 0xb54) & 2) != 0)
        frameOffset += FIELD(obj, 0xb5c);
    InsaneBitmap *img = ((InsaneBitmap * (__cdecl *)(s32, s32, s32)) g_fettImgSvc[0x1c / 4])(
        FIELD(obj, 0x1e0), FIELD(obj, 0xb60) + frameOffset, 5);
    if (img == 0)
        return 0;
    u32 *palette = (((FIELD(obj, 0xb34) & 0x100) != 0 && (FIELD(obj, 0xb54) & 1) != 0) ||
                    ((FIELD(obj, 0xb34) & 0x800) != 0 && (FIELD(obj, 0xb54) & 2) != 0))
                       ? (u32 *)FPTR(obj, 0x708)
                       : (u32 *)FPTR(obj, 0x308);
    if (FIELD(obj, 0xb50) < 0xfe || (FIELD(obj, 0xb34) & 0x1004) != 0)
        Bitmap_BlendBlit_g(dst, &vis, obj->rect.x + FIELD(obj, 0xb48), obj->rect.y + FIELD(obj, 0xb4c), img, palette,
                           (s16)FIELD(obj, 0xb50));
    else
        Bitmap_Blit_g(dst, &vis, obj->rect.x + FIELD(obj, 0xb48), obj->rect.y + FIELD(obj, 0xb4c), img, palette);
    return 0;
}
RE_HOOK(0x004FFFD7, FettGraphic_Draw);
