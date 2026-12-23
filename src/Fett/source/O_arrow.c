// Fett/source/O_arrow.c (assert path): the ARROW class (0x1fc byte objects): Create, Destroy and the
// script text reader/writer. Class data: FettArrow
// (O_arrow.h); the script line is "AROW" then "%ld %d %d" (options, hasHead, shape) and "%d %d" (startOpacity, finalOpacity).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_arrow.h"

#define g_arrowScriptLine RE_ARRAY(0x0066EDF8, char)
#define g_arrowStrokes RE_ARRAY(0x00614D60, u16)   // [shape] mask of the strokes, see FettArrow_Draw

// 004faf18
s32 __cdecl FettArrow_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettArrow), RE_ADDR(0x0061506C), 0xaf);
    if (r != 0)
        return r;
    FettArrow *self = (FettArrow *)*out;
    self->base.color = 0xffffffff;
    self->base.flags |= 1;
    self->finalOpacity = 0xff;
    self->startOpacity = 0xff;
    self->hasHead = 1;
    return 0;
}
RE_HOOK(0x004FAF18, FettArrow_Create);

// 004fafbf
void __cdecl FettArrow_Destroy(FettObject **obj)
{
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x006150BC)), STR(RE_ADDR(0x00615094)), 0xca);
    } else if (*obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00615104)), STR(RE_ADDR(0x006150DC)), 0xcb);
    } else {
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(RE_ADDR(0x00615124)), 0xcd);
        *obj = 0;
    }
}
RE_HOOK(0x004FAFBF, FettArrow_Destroy);

// 004fb03a: two skipped lines, then "%ld %d %d" and "%d %d" lines.
s32 __cdecl FettArrow_ReadScript(void *file, FettObject *obj)
{
    FettArrow *self = (FettArrow *)obj;
    g_fettFile->Gets(file, g_arrowScriptLine, 0x4f);
    g_fettFile->Gets(file, g_arrowScriptLine, 0xc7);
    Crt_Sscanf(g_arrowScriptLine, STR(RE_ADDR(0x0061514C)), &self->options, &self->hasHead,
               &self->shape);
    g_fettFile->Gets(file, g_arrowScriptLine, 0x4f);
    Crt_Sscanf(g_arrowScriptLine, STR(RE_ADDR(0x00615158)), &self->startOpacity, &self->finalOpacity);
    g_fettFile->Gets(file, g_arrowScriptLine, 0x4f);
    return 0;
}
RE_HOOK(0x004FB03A, FettArrow_ReadScript);

// 004fb0fd
s32 __cdecl FettArrow_WriteScript(void *file, FettObject *obj, s32 indent)
{
    FettArrow *self = (FettArrow *)obj;
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00615160)));
    g_fettFile->Printf(file, STR(RE_ADDR(0x00615164)), pad);
    g_fettFile->Printf(file, STR(RE_ADDR(0x0061516C)), pad, self->options, self->hasHead, self->shape);
    g_fettFile->Printf(file, STR(RE_ADDR(0x0061517C)), pad, self->startOpacity, self->finalOpacity);
    g_fettFile->Printf(file, STR(RE_ADDR(0x00615188)), pad);
    return 0;
}
RE_HOOK(0x004FB0FD, FettArrow_WriteScript);

RE_FUNC(0x00531BEE, void, __cdecl, Bitmap_HLine_a, (InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color));
RE_FUNC(0x00531D2C, void, __cdecl, Bitmap_VLine_a, (InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 len, u32 color));

static s32 ArrowClamp(s32 v, s32 hi)
{
    return v > hi ? hi : (v < 0 ? 0 : v);
}

// 004fb2b4: draws the corner arrows (editor frame decoration). g_arrowStrokes gives one u16 mask per
// shape: bits 1/2/4/8 select the horizontal strokes (bottom-left, top-left, bottom-right, top-right),
// 0x10/0x20/0x40/0x80 the vertical ones, 0x100/0x400 and 0x200/0x800 the lengths taken from `extent` (from the
// near or the far side). Options & 3 == 2 mirrors the mask. Strokes of the head are 5 and 3 long, the
// shaft is `v` long, all in the object's colour.
s32 __cdecl FettArrow_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    FettArrow *self = (FettArrow *)obj;
    s32 mask = (s16)g_arrowStrokes[self->shape];
    s32 X = obj->rect.x, Y = obj->rect.y, W = obj->rect.w, H = obj->rect.h;
    u32 col = obj->color;
    s32 len = self->extent;
#define HL(x, y, n) Bitmap_HLine_a(dst, 0, (x), (y), (n), col)
#define VL(x, y, n) Bitmap_VLine_a(dst, 0, (x), (y), (n), col)
    // v4: vertical length (clamped to the height), v0c: horizontal length (clamped to the width)
    s32 v4 = (mask & 0x100) ? len : ((mask & 0x400) ? len - (W - 4) : 0);
    v4 = ArrowClamp(v4, H - 4);
    s32 v0c = (mask & 0x200) ? len : ((mask & 0x800) ? len - (H - 4) : 0);
    v0c = ArrowClamp(v0c, W - 4);

    if (self->hasHead != 0) {
        if ((self->options & 3) == 2) {
            v4 = ((mask & 0x500) != 0 && len != 0) ? H - 4 : 0;
            v0c = ((mask & 0xa00) != 0 && len != 0) ? W - 4 : 0;
        }
        if (v0c != 0 && (v4 == 0 || (mask & 0x800) != 0)) {
            if (mask & 0x80) {
                VL(v0c - (W - 4) + X + W - 5, Y + H - 5, 5);
                VL(v0c - (W - 4) + X + W - 4, Y + H - 4, 3);
            }
            if (mask & 0x20) {
                VL(v0c - (W - 4) + X + W - 5, Y, 5);
                VL(v0c - (W - 4) + X + W - 4, Y + 1, 3);
            }
            if (mask & 0x40) {
                VL(X + 4 - v0c + W - 4, Y + H - 5, 5);
                VL(X + 3 - v0c + W - 4, Y + H - 4, 3);
            }
            if (mask & 0x10) {
                VL(X + 4 - v0c + W - 4, Y, 5);
                VL(X + 3 - v0c + W - 4, Y + 1, 3);
            }
        }
        if (v4 != 0 && (v0c == 0 || (mask & 0x400) != 0)) {
            if (mask & 1) {
                HL(X, Y + 4 - v4 + H - 4, 5);
                HL(X + 1, Y + 3 - v4 + H - 4, 3);
            }
            if (mask & 4) {
                HL(X + W - 5, Y + 4 - v4 + H - 4, 5);
                HL(X + W - 4, Y + 3 - v4 + H - 4, 3);
            }
            if (mask & 2) {
                HL(X, Y + H + v4 - 5 - (H - 4), 5);
                HL(X + 1, Y + H + v4 - 4 - (H - 4), 3);
            }
            if (mask & 8) {
                HL(X + W - 5, Y + H + v4 - 5 - (H - 4), 5);
                HL(X + W - 4, Y + H + v4 - 4 - (H - 4), 3);
            }
        }
    }

    if ((self->options & 3) == 2) {
        if (mask & 3)
            mask ^= 3;
        if (mask & 0xc)
            mask ^= 0xc;
        if (mask & 0x30)
            mask ^= 0x30;
        if (mask & 0xc0)
            mask ^= 0xc0;
        if (mask & 0xc00)
            mask ^= 0xf00;
        v4 = (mask & 0x100) ? len : ((mask & 0x400) ? len - (W - 4) : 0);
        v4 = ArrowClamp(v4, H - 4);
        v0c = (mask & 0x200) ? len : ((mask & 0x800) ? len - (H - 4) : 0);
        v0c = ArrowClamp(v0c, W - 4);
    }
    if (v4 != 0) {
        if (mask & 2)
            VL(X + 2, Y + 2, v4);
        else if (mask & 1)
            VL(X + 2, Y + H - 2 - v4, v4);
        else if (mask & 8)
            VL(X + W - 3, Y + 2, v4);
        else if (mask & 4)
            VL(X + W - 3, Y + H - 2 - v4, v4);
    }
    if (v0c != 0) {
        if (mask & 0x20)
            HL(X + 2, Y + 2, v0c);
        else if (mask & 0x10)
            HL(X + W - 2 - v0c, Y + 2, v0c);
        else if (mask & 0x80)
            HL(X + 2, Y + H - 3, v0c);
        else if (mask & 0x40)
            HL(X + W - 2 - v0c, Y + H - 3, v0c);
    }
#undef HL
#undef VL
    return 0;
}
RE_HOOK(0x004FB2B4, FettArrow_Draw);
