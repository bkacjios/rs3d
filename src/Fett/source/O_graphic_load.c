// Fett/source/O_graphic_load.c: GRAPHIC image cache and loader (O_graph.c): the table of loaded images (200 entries),
// the flip / rotate helpers and the frame loader FettGraphic_Load. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"
#include "O_graphic.h"

#define FILE_G "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c"

RE_VAR(0x006729E8, FettFrameSet[200], g_gfxCache);
RE_VAR_DEF(0x006729E8, 0x332c0, FettFrameSet[200], g_gfxCache);
#define g_gfxCount RE_GLOBAL(0x006A5F64, s32)
RE_VAR(0x0070861C, void* *, g_videoSvc);  // [0](&w, &h) screen size, [1]() display info (+0xc depth class)
RE_VAR(0x00708620, void* *, g_frameSvc);  // frame arrays: [0] create, [1] free, [7] get frame
RE_VAR_DEF(0x00708620, 0x4, void* *, g_frameSvc);
RE_VAR(0x00708624, void* *, g_readSvc);  // image readers: [1] open, [2] close, [3] info, [4] read frame
RE_VAR_DEF(0x00708624, 0x4, void* *, g_readSvc);
RE_VAR(0x0070860C, void* *, g_bitmapSvc);  // [0](&bmp, w, h, depth) create, [2](&bmp) free
RE_VAR_DEF(0x0070860C, 0x4, void* *, g_bitmapSvc);
RE_VAR(0x006A5F60, void *, g_boxTable);

RE_FUNC(0x0059EFB0, int, __cdecl, Crt_Stricmp_gl, (const char *a, const char *b));
RE_FUNC(0x0059E470, int, __cdecl, Crt_Sprintf_gl, (char *dst, const char *fmt, ...));
RE_FUNC(0x005024DD, void, __cdecl, FettGraphic_ImageInfo_gl, (void *img, s32 *a, s32 *b, s32 *c, s32 *d));
RE_FUNC(0x005022F1, InsaneBitmap *, __cdecl, FettGraphic_FrameOf_gl, (void *entry, s32 idx, void *palOut));
RE_FUNC(0x00502202, InsaneBitmap *, __cdecl, FettGraphic_CopyImage_gl, (InsaneBitmap * img, s32 depth, void *palette));
RE_FUNC(0x0050232D, void, __cdecl, FettGraphic_SetFrame_gl, (void *entry, s32 idx, InsaneBitmap *img, void *palette));
RE_FUNC(0x0051D12D, void, __cdecl, Pal_ApplyLevels_gl, (void *dst, s32 count, s32 contrast, s32 brightness, void *src));
RE_FUNC(0x0051C842, s32, __cdecl, Pal_BuildBoxTable_gl, (void *out, void *pal, s32 first, s32 count));
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit_gl,
        (InsaneBitmap * dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, void *palette));
RE_FUNC(0x00532AE0, void, __cdecl, Bitmap_ImageFilter_gl,
        (InsaneBitmap * out, const s32 *clip, s32 x, s32 y, s32 w, s32 h, InsaneBitmap *bm, s32 srcX, s32 srcY, s32 arg, s32 dy));
RE_FUNC(0x00532640, void, __cdecl, Bitmap_Quantize_gl,
        (InsaneBitmap * dst, InsaneBitmap *src, s32 dstX, s32 dstY, s32 dstW, s32 dstH, s32 srcX, s32 srcY, s32 srcW, s32 srcH,
         const u8 *palette, s32 first, s32 count));
RE_FUNC(0x00533267, void, __cdecl, Bitmap_BlitFlipV_gl, (InsaneBitmap * dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, void *pal));
RE_FUNC(0x00532EFF, void, __cdecl, Bitmap_BlitMirrorH_gl, (InsaneBitmap * dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src));
RE_FUNC(0x00532B90, void, __cdecl, Bitmap_BlitRotate90_gl, (InsaneBitmap * dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src));

typedef s32(__cdecl *CreateBmpFn)(InsaneBitmap **out, s32 w, s32 h, s32 depth);
typedef void(__cdecl *FreeBmpFn)(InsaneBitmap **bm);

// 0050168b: frees the whole image table.
void __cdecl FettGraphic_CacheFreeAll(void)
{
    for (s32 i = 0; i < g_gfxCount; i++) {
        FettFrameSet *e = &g_gfxCache[i];
        if (e->name != 0)
            g_fettMem->Free(e->name, STR(RE_ADDR(0x006193CC)), 0x4b3);
        e->name = 0;
        for (s32 j = 0; j < e->frameCount; j++) {
            if (e->frames[j] != 0)
                ((FreeBmpFn)g_bitmapSvc[2])(&e->frames[j]);
        }
        if (e->frames != 0)
            g_fettMem->Free(e->frames, STR(RE_ADDR(0x006193F4)), 0x4b7);
        e->frames = 0;
    }
    g_gfxCount = 0;
}
RE_HOOK(0x0050168B, FettGraphic_CacheFreeAll);

// 0050224f: finds a fully loaded image of that name (case blind) in the table; 0 when absent or incomplete.
FettFrameSet *__cdecl FettGraphic_CacheFind(const char *name)
{
    for (s32 i = 0; i < g_gfxCount; i++) {
        if (Crt_Stricmp_gl(g_gfxCache[i].name, name) == 0) {
            for (s32 j = 0; j < g_gfxCache[i].frameCount; j++) {
                if (g_gfxCache[i].frames[j] == 0)
                    return 0;
            }
            return &g_gfxCache[i];
        }
    }
    return 0;
}
RE_HOOK(0x0050224F, FettGraphic_CacheFind);

// 0050238c: adds an entry (name, size, depth, frame count) to the table; its frames start empty. 0 when full / no memory.
FettFrameSet *__cdecl FettGraphic_CacheAdd(const char *name, s32 w, s32 h, s32 depth, s32 frames)
{
    if (g_gfxCount == 200)
        return 0;
    FettFrameSet *e = &g_gfxCache[g_gfxCount++];
    e->name = g_fettMem->Alloc((u32)strlen(name) + 1, STR(RE_ADDR(0x0061956C)), 0x4e7);
    if (e->name == 0)
        return 0;
    Crt_Strcpy(e->name, name);
    e->frames = g_fettMem->Alloc((u32)frames * sizeof(*e->frames), STR(RE_ADDR(0x00619594)), 0x4ea);
    if (e->frames == 0) {
        if (e->name != 0)
            g_fettMem->Free(e->name, STR(RE_ADDR(0x006195BC)), 0x4ec);
        e->name = 0;
        return 0;
    }
    e->width = w;
    e->height = h;
    e->format = depth;
    e->frameCount = frames;
    for (s32 i = 0; i < frames; i++)
        e->frames[i] = 0;
    return e;
}
RE_HOOK(0x0050238C, FettGraphic_CacheAdd);

// The three transforms replace *bm by a transformed copy (new bitmap, old one freed; the turned one has width and height swapped).
// Returns 0, or -1 (error message) when the work bitmap cannot be created.
#define GFX_TRANSFORM(NAME, ADDR, W, H, BLIT, FILEA, FMTA, LINE)                                                       \
    s32 __cdecl NAME(InsaneBitmap **bm, s32 depth)                                                                  \
    {                                                                                                               \
        InsaneBitmap *nb;                                                                                           \
        if (((CreateBmpFn)g_bitmapSvc[0])(&nb, (*bm)->W, (*bm)->H, depth) == 0) {                                    \
            BLIT(nb, 0, 0, 0, *bm);                                                                                 \
            InsaneBitmap *old = nb;                                                                                 \
            nb = *bm;                                                                                               \
            *bm = old;                                                                                              \
            ((FreeBmpFn)g_bitmapSvc[2])(&nb);                                                                       \
            return 0;                                                                                               \
        }                                                                                                           \
        Insane_ErrorPrintf(STR(FMTA), STR(FILEA), LINE);                                                            \
        return -1;                                                                                                  \
    }

#define BLIT_FLIPV(d, a, b, c, s) Bitmap_BlitFlipV_gl(d, a, b, c, s, 0)
GFX_TRANSFORM(FettGraphic_MirrorH, 0x0050252E, width, height, Bitmap_BlitMirrorH_gl, RE_ADDR(0x006195E4), RE_ADDR(0x0061960C), 0x66b)
RE_HOOK(0x0050252E, FettGraphic_MirrorH);
GFX_TRANSFORM(FettGraphic_FlipV, 0x005025BE, width, height, BLIT_FLIPV, RE_ADDR(0x00619634), RE_ADDR(0x0061965C), 0x683)
RE_HOOK(0x005025BE, FettGraphic_FlipV);
GFX_TRANSFORM(FettGraphic_Rotate90, 0x0050264E, height, width, Bitmap_BlitRotate90_gl, RE_ADDR(0x00619684), RE_ADDR(0x006196AC), 0x69b)
RE_HOOK(0x0050264E, FettGraphic_Rotate90);

// 005017bc: loads the image `dir``name` into the frame array of the object, through the table when it is
// already loaded. mode != 0 also resets the crop rectangle to the picture (clamped to the screen
// from the object's position), mode 1 also resizes the object. Applies the colour key / alpha handling of the options and
// the palette levels, mirrors / rotates and scales every frame to the object's size. Returns 0 or an error code.
s32 __cdecl FettGraphic_Load(FettObject *obj, const char *dir, const char *name, s32 mode)
{
    FettGraphic *self = (FettGraphic *)obj;
    s32 err = 0;
    s32 w, h, depth, frames, sw, sh;
    void *reader = 0;
    InsaneBitmap *bmp = 0;
    FettFrameSet *entry;
    s32 useReader;
    char path[0x100];
    u8 box[0x808];

    self->frameCount = 1;
    if (*name == 0)
        return 0;
    ((void(__cdecl *)(s32 *, s32 *))g_videoSvc[0])(&sw, &sh);
    Crt_Sprintf_gl(path, STR(RE_ADDR(0x0061941C)), dir, name);
    entry = FettGraphic_CacheFind(path);
    if (entry == 0) {
        useReader = 1;
        err = ((s32(__cdecl *)(void **, const char *))g_readSvc[1])(&reader, path);
    } else {
        useReader = 0;
        err = 0;
    }
    if (err != 0)
        return err;
    if (useReader)
        err = ((s32(__cdecl *)(void *, s32 *, s32 *, s32 *, s32 *, s32 *))g_readSvc[3])(reader, &w, &h, 0, &depth, &frames);
    else {
        FettGraphic_ImageInfo_gl(entry, &w, &h, &depth, &frames);
        err = 0;
    }
    if (err != 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00619548)), STR(RE_ADDR(0x00619520)), 0x64c);
    } else {
        s32 div = 1;
        if (useReader)
            entry = FettGraphic_CacheAdd(path, w, h, depth, frames);
        if (self->options & 0x80)
            div++;
        if (self->options & 0x400)
            div++;
        self->frameCount = (frames + div - 1) / div;
        if (self->frames != 0)
            ((void(__cdecl *)(void *))g_frameSvc[1])(&self->frames);
        if (mode != 0) {
            if (w > sw - obj->rect.x)
                w = sw - obj->rect.x;
            if (h > sh - obj->rect.y)
                h = sh - obj->rect.y;
            self->crop.x = 0;
            self->crop.y = 0;
            self->crop.w = w;
            self->crop.h = h;
            if (mode == 1) {
                obj->rect.w = w;
                obj->rect.h = h;
                self->options &= 0xffffffc7;
            }
        }
        self->format = depth;
        s32 *disp = (s32 *)((void *(__cdecl *)(void))g_videoSvc[1])();
        switch (depth) {
        case 2:
        case 3:
        case 7:
        case 8:
            if (disp[3] == 2)
                depth = -1;
            break;
        case 4:
        case 9:
            if ((u32)disp[3] >= 3)
                depth = -1;
            break;
        }
        self->imageWidth = w;
        self->imageHeight = h;
        if (self->options & 0x10) {
            s32 t = self->imageWidth;
            self->imageWidth = self->imageHeight;
            self->imageHeight = t;
        }
        if (useReader)
            err = ((CreateBmpFn)g_bitmapSvc[0])(&bmp, w, h, depth);
        else
            err = 0;
        if (err != 0) {
            Insane_ErrorPrintf(STR(RE_ADDR(0x006194FC)), STR(RE_ADDR(0x006194D4)), 0x64b);
        } else {
            err = ((s32(__cdecl *)(void *, s32, s32, s32, s32, s32, s32))g_frameSvc[0])(&self->frames, obj->rect.w,
                                                                                       obj->rect.h, frames, 1, depth, 1);
            if (err != 0) {
                Insane_ErrorPrintf(STR(RE_ADDR(0x006194B0)), STR(RE_ADDR(0x00619488)), 0x647);
            } else {
                for (s32 i = 0; i < frames; i++) {
                    InsaneBitmap *frame = ((InsaneBitmap * (__cdecl *)(void *, s32, s32)) g_frameSvc[7])(self->frames, i, 6);
                    if (frame == 0) {
                        Insane_ErrorPrintf(STR(RE_ADDR(0x0061944C)), STR(RE_ADDR(0x00619424)), 0x5d1);
                        err = -1;
                        break;
                    }
                    u8 *pal = (u8 *)self->palette;
                    if (useReader) {
                        if (((s32(__cdecl *)(void *, InsaneBitmap *, u8 *))g_readSvc[4])(reader, bmp, pal) != 0)
                            break;
                        FettGraphic_SetFrame_gl(entry, i, bmp, pal);
                    } else {
                        bmp = FettGraphic_CopyImage_gl(FettGraphic_FrameOf_gl(entry, i, pal), depth, pal);
                    }
                    if (mode != 0)
                        self->transparentIndex = *bmp->bits;
                    if (!(self->options & 0x1000)) {
                        for (s32 j = 0; j < 256; j++)
                            pal[j * 4 + 3] = ((self->options & 4) && j == self->transparentIndex) ? 0 : 0xff;
                    } else if (self->options & 0x2000) {
                        if (self->options & 0x4000) {
                            for (s32 j = 0; j < 256; j++) {
                                if (pal[j * 4 + 3] != 0) {
                                    pal[j * 4] = 0xff - (0xff - pal[j * 4]) * 0xff / pal[j * 4 + 3];
                                    pal[j * 4 + 1] = 0xff - (0xff - pal[j * 4 + 1]) * 0xff / pal[j * 4 + 3];
                                    pal[j * 4 + 2] = 0xff - (0xff - pal[j * 4 + 2]) * 0xff / pal[j * 4 + 3];
                                }
                            }
                        } else {
                            for (s32 j = 0; j < 256; j++) {
                                if (pal[j * 4 + 3] != 0) {
                                    pal[j * 4] = pal[j * 4] * 0xff / pal[j * 4 + 3];
                                    pal[j * 4 + 1] = pal[j * 4 + 1] * 0xff / pal[j * 4 + 3];
                                    pal[j * 4 + 2] = pal[j * 4 + 2] * 0xff / pal[j * 4 + 3];
                                }
                            }
                        }
                    }
                    Pal_ApplyLevels_gl(pal, 0x100, self->paletteLevelB, self->paletteLevelA, pal);
                    for (s32 j = 0; j < 256; j++)
                        self->hoverPalette[j] = self->palette[j];
                    Pal_ApplyLevels_gl(self->hoverPalette, 0x100, 0x2d, 0x2d, self->hoverPalette);
                    if (self->options & 0x10)
                        FettGraphic_Rotate90(&bmp, depth);
                    if ((self->options & 0x20) && !(self->options & 8)) {
                        FettGraphic_FlipV(&bmp, depth);
                        FettGraphic_MirrorH(&bmp, depth);
                    } else if (self->options & 0x20) {
                        FettGraphic_FlipV(&bmp, depth);
                    } else if (self->options & 8) {
                        FettGraphic_MirrorH(&bmp, depth);
                    }
                    if (obj->rect.w == self->crop.w && obj->rect.h == self->crop.h) {
                        Bitmap_Blit_gl(frame, 0, -self->crop.x, -self->crop.y, bmp, pal);
                    } else if (self->options & 1) {
                        Bitmap_ImageFilter_gl(frame, 0, 0, 0, obj->rect.w, obj->rect.h, bmp, self->crop.x,
                                              self->crop.y, self->crop.w, self->crop.h);
                    } else {
                        Pal_BuildBoxTable_gl(box, pal, 0, 0x100);
                        g_boxTable = box;
                        Bitmap_Quantize_gl(frame, bmp, 0, 0, frame->width, frame->height, self->crop.x, self->crop.y,
                                           self->crop.w, self->crop.h, pal, 0, 0x100);
                        g_boxTable = 0;
                    }
                }
            }
            ((FreeBmpFn)g_bitmapSvc[2])(&bmp);
        }
    }
    if (useReader)
        ((void(__cdecl *)(void **))g_readSvc[2])(&reader);
    return err;
}
RE_HOOK(0x005017BC, FettGraphic_Load);
