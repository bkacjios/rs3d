// Fett/source/O_scroll.c (assert path): the SCROLL class (0xb30 byte objects): Create and Destroy.
// Class data: +0x9cc..0x9d8 = 5 (four ints), +0x9dc.. a database handle at +0x9e0, +0xafc/+0xb00 = 255,
// +0xb18 GUI window handle, +0x1e0 = 0xff000000, +0x1e4 = -1.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose, (void *db));

// 004f3b98
s32 __cdecl FettScroll_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0xb30, RE_ADDR(0x00610CEC), 0xb4);
    if (r != 0)
        return r;
    FIELD(*out, 0x9d8) = 5;
    FIELD(*out, 0x9d4) = 5;
    FIELD(*out, 0x9d0) = 5;
    FIELD(*out, 0x9cc) = 5;
    FIELD(*out, 0xb00) = 0xff;
    FIELD(*out, 0xafc) = 0xff;
    FIELD(*out, 0x1e0) = (s32)0xff000000;
    FIELD(*out, 0x1e4) = -1;
    return 0;
}
RE_HOOK(0x004F3B98, FettScroll_Create);

// 004f3c65: closes the database and the GUI window if present.
void __cdecl FettScroll_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00610D44)), STR(RE_ADDR(0x00610D18)), 0xcf);
    } else if (o == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00610D90)), STR(RE_ADDR(0x00610D64)), 0xd0);
    } else {
        if (FIELD(o, 0x9e0) != 0)
            dbs_DatabaseClose((void *)FIELD(o, 0x9e0));
        if (FIELD(o, 0xb18) != 0)
            g_fettGui->WinDestroy((void **)((u8 *)o + 0xb18));
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(RE_ADDR(0x00610DB0)), 0xd5);
        *obj = 0;
    }
}
RE_HOOK(0x004F3C65, FettScroll_Destroy);

#define g_scrollScriptLine RE_ARRAY(0x00669BE0, char)

// 004f3d22: a 0x4f line and a 0xc7 line are skipped, then "%ld %lx %lx %d %d %d %d %d" (+0x9bc, +0x1e0,
// +0x1e4, +0x9cc..+0x9dc), "%d %d %d %d" (+0xaf4..+0xb00), the record references at +0x9ec and +0xab4
// (+0xab4 reads its own line), and "%d %d" (+0x9e4, +0x9e8).
s32 __cdecl FettScroll_ReadScript(void *file, FettObject *obj)
{
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    g_fettFile->Gets(file, g_scrollScriptLine, 0xc7);
    Crt_Sscanf(g_scrollScriptLine, "%ld %lx %lx %d %d %d %d %d", FPTR(obj, 0x9bc), FPTR(obj, 0x1e0),
               FPTR(obj, 0x1e4), FPTR(obj, 0x9cc), FPTR(obj, 0x9d0), FPTR(obj, 0x9d4), FPTR(obj, 0x9d8),
               FPTR(obj, 0x9dc));
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    Crt_Sscanf(g_scrollScriptLine, "%d %d %d %d", FPTR(obj, 0xaf4), FPTR(obj, 0xaf8), FPTR(obj, 0xafc),
               FPTR(obj, 0xb00));
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x9ec), FettSkipTokens(g_scrollScriptLine, 0));
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0xab4), FettSkipTokens(g_scrollScriptLine, 0));
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    Crt_Sscanf(g_scrollScriptLine, "%d %d", FPTR(obj, 0x9e4), FPTR(obj, 0x9e8));
    return 0;
}
RE_HOOK(0x004F3D22, FettScroll_ReadScript);

// 004f3ebd
s32 __cdecl FettScroll_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00610E0C)));
    g_fettFile->Printf(file, "%sSCRL\n", pad);
    g_fettFile->Printf(file, "%s   %ld %lx %lx %d %d %d %d %d\n", pad, FIELD(obj, 0x9bc), FIELD(obj, 0x1e0),
                       FIELD(obj, 0x1e4), FIELD(obj, 0x9cc), FIELD(obj, 0x9d0), FIELD(obj, 0x9d4), FIELD(obj, 0x9d8),
                       FIELD(obj, 0x9dc));
    g_fettFile->Printf(file, "%s   %d %d %d %d\n", pad, FIELD(obj, 0xaf4), FIELD(obj, 0xaf8), FIELD(obj, 0xafc),
                       FIELD(obj, 0xb00));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0x9ec));
    g_fettFile->Printf(file, "%s   %s\n", pad, FCHARS(obj, 0xab4));
    g_fettFile->Printf(file, "%s   %d %d\n", pad, FIELD(obj, 0x9e4), FIELD(obj, 0x9e8));
    return 0;
}
RE_HOOK(0x004F3EBD, FettScroll_WriteScript);

RE_FUNC(0x0050306E, void, __cdecl, FettDirty_AddXYWH_sl, (s32 x, s32 y, s32 w, s32 h));

// 004f4757: SCROLL layout. Tracks the animated offset (+0xaf4 / +0xaf8 scaled by `scale`, 16.16) and the
// interpolated byte +0xafc..+0xb00; when any of them changed, marks the old and new rectangles dirty.
// Cache: +0xb1c valid, +0xb20 / +0xb24 offset, +0xb28 level (low byte only), +0xb2c style bits.
void __cdecl FettScroll_Layout(FettObject *obj, s32 scale, s32 force)
{
    s32 style = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    // The original keeps the sum in a byte variable (mov [ebp-0xc],cl) and reads it back with `and eax,0xff`.
    u8 level = (u8)(FIELD(obj, 0xafc) + ((scale * (FIELD(obj, 0xb00) - FIELD(obj, 0xafc))) >> 16));
    s32 x = FIELD(obj, 0xaf4) - ((scale * FIELD(obj, 0xaf4)) >> 16);
    s32 y = FIELD(obj, 0xaf8) - ((scale * FIELD(obj, 0xaf8)) >> 16);
    s32 grow = obj->unk_064 + obj->unk_068;

    if (FIELD(obj, 0xb1c) == 0 || x != FIELD(obj, 0xb20) || y != FIELD(obj, 0xb24) || level != FIELD(obj, 0xb28) ||
        ((style & 3) != (FIELD(obj, 0xb2c) & 3) && (obj->flags & 0xe00) == 0x600) || force != 0) {
        FettDirty_AddXYWH_sl(obj->rect.x - grow + FIELD(obj, 0xb20), obj->rect.y - grow + FIELD(obj, 0xb24),
                            obj->rect.w + grow + grow, obj->rect.h + grow + grow);
        FettDirty_AddXYWH_sl(obj->rect.x - grow + x, obj->rect.y - grow + y, obj->rect.w + grow + grow,
                            obj->rect.h + grow + grow);
        FIELD(obj, 0xb1c) = 1;
    }
    FIELD(obj, 0xb28) = level;
    FIELD(obj, 0xb2c) = style;
    FIELD(obj, 0xb20) = x;
    FIELD(obj, 0xb24) = y;
}
RE_HOOK(0x004F4757, FettScroll_Layout);

RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect_s, (InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));

// 004f499b: SCROLL draw: shade, editor frame, then the visible rows (up to 500 text pointers at +0x1e8, row height
// +0x9c8, text offset +0x9dc / 2) inside the list rectangle (+0xb08, moved by the layout offset +0xb20 / +0xb24).
// The selected row (+0x9e4, unless flag 0x10) uses the colour +0x1e0 and, without flag 0x20, a filled background
// of colour +0x1e4. Column alignment: +0x9bc flag 1 = right, 2 = centred, else left. Finally redraws the scroll bar.
// As in the original, the rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettScroll_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    InsaneRect vis;
    if (clip != 0) {
        s32 grow = obj->unk_068 + obj->unk_064;
        vis.x = obj->rect.x - obj->unk_068 - obj->unk_064 + FIELD(obj, 0xb20);
        vis.y = obj->rect.y - obj->unk_068 - obj->unk_064 + FIELD(obj, 0xb24);
        vis.w = obj->rect.w + grow * 2;
        vis.h = obj->rect.h + grow * 2;
        s32 r = Fett_RectIntersect(&vis, &vis, clip);
        if (r != 0)
            return r;
    }
    Fett_DrawShade(obj, dst, &vis, obj->rect.x + FIELD(obj, 0xb20), obj->rect.y + FIELD(obj, 0xb24), obj->rect.w, obj->rect.h,
                   ((u32)FIELD(obj, 0xb28) * (obj->unk_074 >> 24)) >> 8);
    Fett_DrawEditorFrame(obj, dst, &vis, obj->rect.x + FIELD(obj, 0xb20), obj->rect.y + FIELD(obj, 0xb24), obj->rect.w,
                         obj->rect.h, ((u32)FIELD(obj, 0xb28) * (obj->unk_06c >> 24)) >> 8);
    FIELD(obj, 0xb08) += FIELD(obj, 0xb20);
    FIELD(obj, 0xb0c) += FIELD(obj, 0xb24);
    Fett_RectIntersect(&vis, &vis, (InsaneRect *)FPTR(obj, 0xb08));
    s32 rowY = FIELD(obj, 0xb0c);
    for (s32 i = 0; i < 500 && FIELD(obj, 0x1e8 + i * 4) != 0; i++) {
        u32 color;
        if (FIELD(obj, 0xb04) + i == FIELD(obj, 0x9e4) && (FIELD(obj, 0x9bc) & 0x10) == 0) {
            color = ((u32)FIELD(obj, 0x1e0) & 0xffffff) | ((u32)(u8)FIELD(obj, 0xb28) << 24);
            if ((FIELD(obj, 0x9bc) & 0x20) == 0)
                Bitmap_FillRect_s(dst, &vis, FIELD(obj, 0xb08), rowY, FIELD(obj, 0xb10), FIELD(obj, 0x9c8), FIELD(obj, 0x1e4));
        } else {
            color = (obj->color & 0xffffff) | ((u32)(u8)FIELD(obj, 0xb28) << 24);
        }
        const char *text = (const char *)FIELD(obj, 0x1e8 + i * 4);
        s32 y = rowY + FIELD(obj, 0x9dc) / 2;
        if ((FIELD(obj, 0x9bc) & 1) != 0)
            ((FettDrawTextFn)g_fettTextSvc[6])(-1, dst, &vis, FIELD(obj, 0xb08) + FIELD(obj, 0xb10), y, color,
                                               obj->unk_074, 2, 0, text);
        else if ((FIELD(obj, 0x9bc) & 2) != 0)
            ((FettDrawTextFn)g_fettTextSvc[6])(-1, dst, &vis, FIELD(obj, 0xb08) + FIELD(obj, 0xb10) / 2, y, color,
                                               obj->unk_074, 1, 0, text);
        else
            ((FettDrawTextFn)g_fettTextSvc[6])(-1, dst, &vis, FIELD(obj, 0xb08), y, color, obj->unk_074, 0, 0, text);
        rowY += FIELD(obj, 0x9c8);
    }
    FIELD(obj, 0xb08) -= FIELD(obj, 0xb20);
    FIELD(obj, 0xb0c) -= FIELD(obj, 0xb24);
    if (FIELD(obj, 0xb18) != 0)
        ((void(__cdecl *)(s32, s32, s32))RE_GLOBAL(0x00708640, void **)[0x3c / 4])(FIELD(obj, 0xb18), 0, 0);
    return 0;
}
RE_HOOK(0x004F499B, FettScroll_Draw);
