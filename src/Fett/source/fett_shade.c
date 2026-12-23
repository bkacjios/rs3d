// Fett editor drawing helpers: FettObject_DrawShade (translucent object fill), FettObject_DrawEditorFrame
// (bevelled selection frame) and FettObject_DrawOne (per dirty rectangle: class Draw slot, editor overlay).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect_s, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
RE_FUNC(0x00532030, void, __cdecl, Bitmap_FillRectBlend_s,
        (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color, u32 alpha));
RE_FUNC(0x00531BEE, void, __cdecl, Bitmap_HLine_s, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color));
RE_FUNC(0x00531F90, void, __cdecl, Bitmap_FrameRect_s, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
RE_FUNC(0x005309E0, void, __cdecl, Bitmap_DrawLine_s, (InsaneBitmap * bm, InsaneRect *clip, s32 x0, s32 y0, s32 x1, s32 y1, u32 color));
RE_FUNC(0x00531D2C, void, __cdecl, Bitmap_VLine_s, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect_s, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x0050327E, s32, __cdecl, FettDirty_GetCount_s, (void));
RE_FUNC(0x00503288, InsaneRect *, __cdecl, FettDirty_Get_s, (s32 index));

#define RGBA(r, g, b, a) ((u32)((r) & 0xff) | ((u32)((g) & 0xff) << 8) | ((u32)((b) & 0xff) << 16) | ((u32)((a) & 0xff) << 24))

// 004f09a7: fill (x, y, w, h) with the object's shade colour (backColor). Style bits of flags & 0xe00:
// 0x800 (editor, selected) lightens the alpha, 0x600 tints the colour (dark when flag 0x1000, light when
// selected). `alpha` <= 3 draws nothing, >= 254 is opaque.
void __cdecl FettObject_DrawShade(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 alpha)
{
    u32 c = (u32)obj->backColor;
    s32 filled = 0;
    u32 mode = obj->flags & 0xe00;
    if (mode == 0x800) {
        if (obj->flags & 4) {
            c = RGBA(c & 0xff, (c >> 8) & 0xff, (c >> 16) & 0xff, ((c >> 24) & 0xff) + 0x30);
            Bitmap_FillRectBlend_s(dst, clip, x, y, w, h, c, (c >> 24) & 0xff);
            filled = 1;
        }
    } else if (mode == 0x600) {
        s32 r = c & 0xff, g = (c >> 8) & 0xff, b = (c >> 16) & 0xff;
        if (obj->flags & 0x1000) {
            r = r * 3 >> 2;
            g = g * 3 >> 2;
            b = b * 3 >> 2;
            c = RGBA(r, g, b, (c >> 24) & 0xff);
        } else if (obj->flags & 4) {
            r = 255 - (255 - r) * 3 / 4;
            g = 255 - (255 - g) * 3 / 4;
            b = 255 - (255 - b) * 3 / 4;
            c = RGBA(r, g, b, (c >> 24) & 0xff);
        }
    }
    if (filled == 0 && (s32)alpha > 3) {
        if ((s32)alpha < 254)
            Bitmap_FillRectBlend_s(dst, clip, x, y, w, h, c, alpha);
        else
            Bitmap_FillRect_s(dst, clip, x, y, w, h, c);
    }
}
RE_HOOK(0x004F09A7, FettObject_DrawShade);

// 004f0c44: frame of obj->borderWidth pixels (starting obj->borderGap outside the rectangle) around (x, y, w, h),
// colours from borderColor: top/left in colour A, bottom/right in colour B (light and dark swap by style).
void __cdecl FettObject_DrawEditorFrame(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h,
                                        u32 alpha)
{
    s32 r = obj->borderColor & 0xff, g = (obj->borderColor >> 8) & 0xff, b = (obj->borderColor >> 16) & 0xff;
    u32 light = RGBA(255 - (255 - r) / 2, 255 - (255 - g) / 2, 255 - (255 - b) / 2, alpha);
    u32 dark = RGBA(r / 2, g / 2, b / 2, alpha);
    u32 plain = RGBA(r, g, b, alpha);
    u32 A, B;
    switch (obj->flags & 0xe00) {
    case 0x200:
        A = light;
        B = dark;
        break;
    case 0x400:
        A = dark;
        B = light;
        break;
    case 0x600:
        if (obj->flags & 0x1000) {
            A = dark;
            B = plain;
        } else {
            A = light;
            B = dark;
        }
        break;
    default:
        A = B = (u32)obj->borderColor;
        break;
    }
    s32 end = obj->borderWidth + obj->borderGap;
    for (s32 i = obj->borderGap; i < end; i++) {
        if ((s32)alpha < 254) {
            Bitmap_FillRectBlend_s(dst, clip, x - 1 - i, y - 1 - i, w + 2 + i + i, 1, A, alpha);
            Bitmap_FillRectBlend_s(dst, clip, x + w + i, y - 1 - i, 1, h + 2 + i + i, B, alpha);
            Bitmap_FillRectBlend_s(dst, clip, x - 1 - i, y + h + i, w + 2 + i + i, 1, B, alpha);
            Bitmap_FillRectBlend_s(dst, clip, x - 1 - i, y - 1 - i, 1, h + 2 + i + i, A, alpha);
        } else {
            Bitmap_HLine_s(dst, clip, x - 1 - i, y - 1 - i, w + 2 + i + i, A);
            Bitmap_VLine_s(dst, clip, x + w + i, y - 1 - i, h + 2 + i + i, B);
            Bitmap_HLine_s(dst, clip, x - 1 - i, y + h + i, w + 2 + i + i, B);
            Bitmap_VLine_s(dst, clip, x - 1 - i, y - 1 - i, h + 2 + i + i, A);
        }
    }
}
RE_HOOK(0x004F0C44, FettObject_DrawEditorFrame);

#define g_fettGuiSvc RE_VIEW(void* *, g_fettGui)   // [3] returns the current font
typedef void *(__cdecl *FettFontFn)(void);
typedef void(__cdecl *FettDrawText10)(void *font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 a, s32 b, s32 c,
                                      InsaneRect *d, const char *text);
typedef void(__cdecl *FettDrawText11)(void *font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 a, s32 b, s32 c,
                                      InsaneRect *d, const char *fmt, const char *name);

// 004f05f6: for every non-empty dirty rectangle runs the class Draw slot; in editor mode also draws the
// object's name (selected) and its outline corners / edges.
s32 __cdecl FettObject_DrawOne(InsaneBitmap *dst, s32 unused, FettObject *obj, u32 color, s32 editorMode)
{
    s32 count = FettDirty_GetCount_s();
    for (s32 i = 0; i < count; i++) {
        InsaneRect *dirty = FettDirty_Get_s(i);
        if (dirty->w <= 0 || dirty->h <= 0)
            continue;
        obj->vtbl->Draw(obj, dst, dirty, (s32)color, editorMode);
        if (editorMode == 0)
            continue;
        InsaneRect clip;
        if (Rect_Intersect_s(&clip, &obj->rect, dirty) != 0)
            continue;
        if (obj->flags & 4) {
            void *font = ((FettFontFn)g_fettGuiSvc[3])();
            ((FettDrawText10)g_fettTextSvc[6])(font, dst, &clip, obj->rect.x + obj->rect.w - 5, obj->rect.y + obj->rect.h - 0x12,
                                               0xff0000ff, 0, 0x16, &clip, obj->name);
            if (obj->flags & 2) {
                font = ((FettFontFn)g_fettGuiSvc[3])();
                ((FettDrawText11)g_fettTextSvc[7])(font, dst, &clip, obj->anchors[2][0] - 5, obj->anchors[2][1] - 0x12,
                                                   0xff0000ff, 0, 0x16, &clip, STR(RE_ADDR(0x0060E8C8)), obj->name);
            }
        }
        s32 passes = (obj->flags & 2) ? 2 : 1;
        for (s32 k = 0; k < passes; k++) {
            s32 px[4], py[4];
            if (k != 0) {
                for (s32 j = 0; j < 4; j++) {
                    px[j] = obj->anchors[j][0];
                    py[j] = obj->anchors[j][1];
                }
            } else {
                s32 x = obj->rect.x, y = obj->rect.y, w = obj->rect.w, h = obj->rect.h;
                px[0] = x;         py[0] = y;
                px[1] = x + w - 1; py[1] = y;
                px[2] = x + w - 1; py[2] = y + h - 1;
                px[3] = x;         py[3] = y + h - 1;
            }
            if (!(obj->flags & 0x40) && !(obj->flags & 0x2000)) {
                Bitmap_FrameRect_s(dst, &clip, px[0], py[0], 5, 5, color);
                Bitmap_FrameRect_s(dst, &clip, px[1] - 5, py[1], 5, 5, color);
                Bitmap_FrameRect_s(dst, &clip, px[2] - 5, py[2] - 5, 5, 5, color);
                Bitmap_FrameRect_s(dst, &clip, px[3], py[3] - 5, 5, 5, color);
            }
            if (obj->flags & 0x100)
                continue;
            Bitmap_DrawLine_s(dst, 0, px[0], py[0], px[1], py[1], color);
            Bitmap_DrawLine_s(dst, 0, px[1], py[1], px[2], py[2], color);
            Bitmap_DrawLine_s(dst, 0, px[2], py[2], px[3], py[3], color);
            Bitmap_DrawLine_s(dst, 0, px[3], py[3], px[0], py[0], color);
        }
    }
    return 0;
}
RE_HOOK(0x004F05F6, FettObject_DrawOne);
