// Fett/source/O_graphic.c (assert path): the GRAPHIC class (0xb74 byte objects): Create and Destroy.
// Class data: FettGraphic (O_graphic.h).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_graphic.h"

RE_VAR(0x00708620, void* *, g_frameSvc);

// 004ff3b6
s32 __cdecl FettGraphic_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettGraphic), RE_ADDR(0x00619214), 0xe1);
    if (r != 0)
        return r;
    FettGraphic *self = (FettGraphic *)*out;
    self->options = 1;
    self->offsetX = -1;
    self->offsetY = -1;
    self->alphaFrom = 0xff;
    self->alphaTo = 0xff;
    self->frameCount = 1;
    return 0;
}
RE_HOOK(0x004FF3B6, FettGraphic_Create);

// 004ff465
void __cdecl FettGraphic_Destroy(FettObject **obj)
{
    FettGraphic *self = (FettGraphic *)*obj;
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00619264)), STR(RE_ADDR(0x0061923C)), 0xfd);
    } else if (self == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x006192AC)), STR(RE_ADDR(0x00619284)), 0xfe);
    } else {
        if (self->frames != 0)
            ((void(__cdecl *)(void *))g_frameSvc[1])(&self->frames);
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(RE_ADDR(0x006192CC)), 0x102);
        *obj = 0;
    }
}
RE_HOOK(0x004FF465, FettGraphic_Destroy);

// 004ff501: 2 skipped lines, then "%d %d %d %d" (crop), (offset and levels), "%d %d" (palette levels),
// "%d %ld" (transparentIndex, options), "%d %d %d %d" (animMode .. holdStart), 2 skipped lines, `dir` and `file`. The reads go to a local 80 byte line buffer.
s32 __cdecl FettGraphic_ReadScript(void *file, FettObject *obj)
{
    FettGraphic *self = (FettGraphic *)obj;
    char line[80];
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", &self->crop, &self->crop.y, &self->crop.w, &self->crop.h);
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", &self->slideX, &self->slideY, &self->alphaFrom, &self->alphaTo);
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d", &self->paletteLevelA, &self->paletteLevelB);
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %ld", &self->transparentIndex, &self->options);
    g_fettFile->Gets(file, line, 0x4f);
    Crt_Sscanf(line, "%d %d %d %d", &self->animMode, &self->framesPerSecond, &self->holdEnd, &self->holdStart);
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    g_fettFile->Gets(file, line, 0x4f);
    FettDb_ReadRecordRef(self->dir, FettSkipTokens(line, 0));
    g_fettFile->Gets(file, line, 0x4f);
    FettDb_ReadRecordRef(self->file, FettSkipTokens(line, 0));
    return 0;
}
RE_HOOK(0x004FF501, FettGraphic_ReadScript);

// 004ff71b
s32 __cdecl FettGraphic_WriteScript(void *file, FettObject *obj, s32 indent)
{
    FettGraphic *self = (FettGraphic *)obj;
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00619328)));
    g_fettFile->Printf(file, "%sGRAPHIC\n", pad);
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, self->crop.x, self->crop.y, self->crop.w,
                       self->crop.h);
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, self->slideX, self->slideY, self->alphaFrom,
                       self->alphaTo);
    g_fettFile->Printf(file, "%s\t%d %d\n", pad, self->paletteLevelA, self->paletteLevelB);
    g_fettFile->Printf(file, "%s\t%d %ld\n", pad, self->transparentIndex, self->options);
    g_fettFile->Printf(file, "%s\t%d %d %d %d\n", pad, self->animMode, self->framesPerSecond, self->holdEnd,
                       self->holdStart);
    g_fettFile->Printf(file, "\n");
    g_fettFile->Printf(file, "\n");
    g_fettFile->Printf(file, "%s\t%s\n", pad, self->dir);
    g_fettFile->Printf(file, "%s\t%s\n", pad, self->file);
    return 0;
}
RE_HOOK(0x004FF71B, FettGraphic_WriteScript);

u32 __cdecl Insane_Random(s32 range);
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_g, (InsaneRect *r));

// 004ff94d: GRAPHIC layout (4 arguments; `ticks` is a millisecond clock). Steps the frame animation: animMode
// (1 play once then hold/loop, 2 backwards, 3 ping-pong, 4 random frame) at framesPerSecond; `frame`
// of frameCount, `held` against the limits holdEnd (forward) / holdStart (backward), direction `backward`,
// frameTime (clamped to 0..100 ms) and lastTicks. `trigger` (from the style bits and the
// options 0x8000 / 0x10000) is 0 = none, 1 = restart/pause request, 2 = the opposite one.
// Then, like the other layouts, caches the scaled offset, the level, style and frame and
// dirties the old and new drawnRect when one of them changed.
void __cdecl FettGraphic_Layout(FettObject *obj, s32 scale, s32 force, s32 ticks)
{
    FettGraphic *self = (FettGraphic *)obj;
    s32 style = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    s32 trigger;
    if ((self->options & 0x8000) != 0)
        trigger = style + 1;
    else if ((self->options & 0x10000) != 0)
        trigger = (style == 2) + 1;
    else
        trigger = 0;
    s32 oldFrame = self->frame;

    if (self->animMode != 0 && self->framesPerSecond != 0) {
        s32 period = 1000 / self->framesPerSecond;
        s32 acc = ticks - self->lastTicks + self->frameTime;
        if (acc < 0) {
            self->frameTime = 0;
        } else if (acc < period) {
            self->frameTime = acc;
        } else {
            s32 rest = acc - period;
            self->frameTime = rest > 100 ? 100 : (rest < 0 ? 0 : rest);
            switch (self->animMode) {
            case 1:
                if (trigger == 1 && self->frame == 0)
                    break;
                if (self->frame < self->frameCount - 1) {
                    self->frame++;
                    self->held = 0;
                } else {
                    self->held++;
                    if (self->held >= self->holdEnd)
                        self->frame = 0;
                }
                break;
            case 2:
                if (self->frame > 0) {
                    self->frame--;
                    self->held = 0;
                } else if (trigger != 1) {
                    self->held++;
                    if (self->held >= self->holdStart)
                        self->frame = self->frameCount - 1;
                }
                break;
            case 3:
                if (trigger != 0) {
                    if (trigger == 1)
                        self->backward = 1;
                    else if (trigger == 2)
                        self->backward = 0;
                }
                if (self->backward == 0) {
                    if (self->frame < self->frameCount - 1) {
                        self->frame++;
                        self->held = 0;
                    } else if (trigger != 2) {
                        self->held++;
                        if (self->held >= self->holdEnd)
                            self->backward = 1;
                    }
                } else if (self->frame > 0) {
                    self->frame--;
                    self->held = 0;
                } else if (trigger != 1) {
                    self->held++;
                    if (self->held >= self->holdStart)
                        self->backward = 0;
                }
                break;
            case 4:
                if (trigger != 1)
                    self->frame = Insane_Random(self->frameCount);
                break;
            }
        }
        self->lastTicks = ticks;
    }

    u8 level = (u8)(self->alphaFrom + ((scale * (self->alphaTo - self->alphaFrom)) >> 16));
    s32 x = self->slideX - ((scale * self->slideX) >> 16);
    s32 y = self->slideY - ((scale * self->slideY) >> 16);
    u32 flags = obj->flags;
    if (self->laidOut == 0 || x != self->offsetX || y != self->offsetY || level != self->alpha ||
        ((style & 3) != (self->style & 3) && ((flags & 0xe00) == 0x600 || (flags & 0xe00) == 0x800)) ||
        ((style & 1) != (self->style & 1) && (self->options & 0x180) != 0) ||
        ((style & 2) != (self->style & 2) && (self->options & 0xc00) != 0) || self->frame != oldFrame ||
        force != 0) {
        FettDirty_Add_g(&self->drawnRect);
        s32 grow = obj->borderWidth + obj->borderGap;
        self->drawnRect.x = obj->rect.x - grow + x;
        self->drawnRect.y = obj->rect.y - grow + y;
        self->drawnRect.w = obj->rect.w + grow + grow;
        self->drawnRect.h = obj->rect.h + grow + grow;
        FettDirty_Add_g(&self->drawnRect);
    }
    if (scale == 0x10000) {
        // finished: forget the offset and the object's timing, drop the cache
        self->slideX = 0;
        self->slideY = 0;
        obj->animStart = 0;
        obj->animLength = 0;
        self->laidOut = 0;
    }
    self->laidOut = 1;   // set again straight away: the line above never has any effect
    self->offsetX = x;
    self->offsetY = y;
    self->alpha = level;
    self->style = style;
}
RE_HOOK(0x004FF94D, FettGraphic_Layout);

RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit_g, (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x0052EE70, void, __cdecl, Bitmap_BlendBlit_g,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette, s16 alpha));

// 004fffd7: GRAPHIC draw. The object's rectangle grown by the margins and moved by the layout offset (offsetX,
// offsetY) is clipped to `clip`; draws the shade and the editor frame, then the current frame (`frame`, plus
// frameCount when the hover / pressed styles apply) of `frames` (BITMAP service slot 7: handle, frame, 5)
// with `palette`, or hoverPalette for the highlighted state, blended when the level is below 0xfe or
// flags 0x1004 are set. Frames are not drawn in play mode (flags 0xe00 == 0x800 together with 4).
// As in the original, the rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettGraphic_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    FettGraphic *self = (FettGraphic *)obj;
    InsaneRect vis;
    if (clip != 0) {
        s32 grow = obj->borderGap + obj->borderWidth;
        vis.x = obj->rect.x - obj->borderGap - obj->borderWidth + self->offsetX;
        vis.y = obj->rect.y - obj->borderGap - obj->borderWidth + self->offsetY;
        vis.w = obj->rect.w + grow * 2;
        vis.h = obj->rect.h + grow * 2;
        s32 r = Fett_RectIntersect(&vis, &vis, clip);
        if (r != 0)
            return r;
    }
    Fett_DrawShade(obj, dst, &vis, obj->rect.x + self->offsetX, obj->rect.y + self->offsetY, obj->rect.w,
                         obj->rect.h, ((u32)self->alpha * ((u32)obj->backColor >> 24)) >> 8);
    Fett_DrawEditorFrame(obj, dst, &vis, obj->rect.x + self->offsetX, obj->rect.y + self->offsetY,
                               obj->rect.w, obj->rect.h, ((u32)self->alpha * ((u32)obj->borderColor >> 24)) >> 8);
    if ((obj->flags & 0xe00) == 0x800 && (obj->flags & 4) != 0)
        return 0;
    if (self->frames == 0)
        return 0;

    s32 frameOffset = 0;
    if ((self->options & 0x80) != 0 && (self->style & 1) != 0)
        frameOffset += self->frameCount;
    if ((self->options & 0x400) != 0 && (self->style & 2) != 0)
        frameOffset += self->frameCount;
    InsaneBitmap *img = ((InsaneBitmap * (__cdecl *)(void *, s32, s32)) g_frameSvc[7])(
        self->frames, self->frame + frameOffset, 5);
    if (img == 0)
        return 0;
    u32 *palette = (((self->options & 0x100) != 0 && (self->style & 1) != 0) ||
                    ((self->options & 0x800) != 0 && (self->style & 2) != 0))
                       ? self->hoverPalette
                       : self->palette;
    if (self->alpha < 0xfe || (self->options & 0x1004) != 0)
        Bitmap_BlendBlit_g(dst, &vis, obj->rect.x + self->offsetX, obj->rect.y + self->offsetY, img, palette,
                           (s16)self->alpha);
    else
        Bitmap_Blit_g(dst, &vis, obj->rect.x + self->offsetX, obj->rect.y + self->offsetY, img, palette);
    return 0;
}
RE_HOOK(0x004FFFD7, FettGraphic_Draw);
