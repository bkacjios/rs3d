// Fett/source/O_scroll.c (assert path): the SCROLL class (FettScroll): Create, Destroy, the script text reader /
// writer, Layout and Draw.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_scroll.h"

RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose, (void *db));

// 004f3b98
s32 __cdecl FettScroll_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettScroll), RE_ADDR(0x00610CEC), 0xb4);
    if (r != 0)
        return r;
    FettScroll *o = (FettScroll *)*out;
    o->marginRight = 5;
    o->marginLeft = 5;
    o->marginBottom = 5;
    o->marginTop = 5;
    o->alphaTo = 0xff;
    o->alphaFrom = 0xff;
    o->selColor = (s32)0xff000000;
    o->selBackColor = -1;
    return 0;
}
RE_HOOK(0x004F3B98, FettScroll_Create);

// 004f3c65: closes the database and the GUI window if present.
void __cdecl FettScroll_Destroy(FettObject **obj)
{
    FettScroll *o = (FettScroll *)*obj;
    if (obj == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00610D44)), STR(RE_ADDR(0x00610D18)), 0xcf);
    } else if (o == 0) {
        Insane_ErrorPrintf(STR(RE_ADDR(0x00610D90)), STR(RE_ADDR(0x00610D64)), 0xd0);
    } else {
        if (o->db != 0)
            dbs_DatabaseClose(o->db);
        if (o->bar != 0)
            g_fettGui->WinDestroy(&o->bar);
        if (*obj != 0)
            g_fettMem->Free(*obj, STR(RE_ADDR(0x00610DB0)), 0xd5);
        *obj = 0;
    }
}
RE_HOOK(0x004F3C65, FettScroll_Destroy);

#define g_scrollScriptLine RE_ARRAY(0x00669BE0, char)

// 004f3d22: skips the first line, then reads "options selColor selBackColor marginTop marginBottom marginLeft
// marginRight rowGap", "slideX slideY alphaFrom alphaTo", dbDir, dbName and "selected dbField", a line each.
s32 __cdecl FettScroll_ReadScript(void *file, FettScroll *obj)
{
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    g_fettFile->Gets(file, g_scrollScriptLine, 0xc7);
    Crt_Sscanf(g_scrollScriptLine, "%ld %lx %lx %d %d %d %d %d", &obj->options, &obj->selColor,
               &obj->selBackColor, &obj->marginTop, &obj->marginBottom, &obj->marginLeft, &obj->marginRight,
               &obj->rowGap);
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    Crt_Sscanf(g_scrollScriptLine, "%d %d %d %d", &obj->slideX, &obj->slideY, &obj->alphaFrom,
               &obj->alphaTo);
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    FettDb_ReadRecordRef(obj->dbDir, FettSkipTokens(g_scrollScriptLine, 0));
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    FettDb_ReadRecordRef(obj->dbName, FettSkipTokens(g_scrollScriptLine, 0));
    g_fettFile->Gets(file, g_scrollScriptLine, 0x4f);
    Crt_Sscanf(g_scrollScriptLine, "%d %d", &obj->selected, &obj->dbField);
    return 0;
}
RE_HOOK(0x004F3D22, FettScroll_ReadScript);

// 004f3ebd
s32 __cdecl FettScroll_WriteScript(void *file, FettScroll *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00610E0C)));
    g_fettFile->Printf(file, "%sSCRL\n", pad);
    g_fettFile->Printf(file, "%s   %ld %lx %lx %d %d %d %d %d\n", pad, obj->options, obj->selColor,
                       obj->selBackColor, obj->marginTop, obj->marginBottom, obj->marginLeft, obj->marginRight,
                       obj->rowGap);
    g_fettFile->Printf(file, "%s   %d %d %d %d\n", pad, obj->slideX, obj->slideY, obj->alphaFrom,
                       obj->alphaTo);
    g_fettFile->Printf(file, "%s   %s\n", pad, obj->dbDir);
    g_fettFile->Printf(file, "%s   %s\n", pad, obj->dbName);
    g_fettFile->Printf(file, "%s   %d %d\n", pad, obj->selected, obj->dbField);
    return 0;
}
RE_HOOK(0x004F3EBD, FettScroll_WriteScript);

RE_FUNC(0x0050306E, void, __cdecl, FettDirty_AddXYWH_sl, (s32 x, s32 y, s32 w, s32 h));

// 004f4757: SCROLL layout. Tracks the animated offset (slideX / slideY scaled by `scale`, 16.16) and the opacity
// between alphaFrom and alphaTo; when any of them changed, marks the old and new rectangles dirty.
void __cdecl FettScroll_Layout(FettScroll *obj, s32 scale, s32 force)
{
    s32 style = ((obj->base.flags & 4) != 0 ? 1 : 0) | ((obj->base.flags & 0x1000) != 0 ? 2 : 0);
    // The original keeps the sum in a byte variable (mov [ebp-0xc],cl) and reads it back with `and eax,0xff`.
    u8 level = (u8)(obj->alphaFrom + ((scale * (obj->alphaTo - obj->alphaFrom)) >> 16));
    s32 x = obj->slideX - ((scale * obj->slideX) >> 16);
    s32 y = obj->slideY - ((scale * obj->slideY) >> 16);
    s32 grow = obj->base.borderWidth + obj->base.borderGap;

    if (obj->laidOut == 0 || x != obj->offsetX || y != obj->offsetY || level != obj->alpha ||
        ((style & 3) != (obj->style & 3) && (obj->base.flags & 0xe00) == 0x600) || force != 0) {
        FettDirty_AddXYWH_sl(obj->base.rect.x - grow + obj->offsetX, obj->base.rect.y - grow + obj->offsetY,
                            obj->base.rect.w + grow + grow, obj->base.rect.h + grow + grow);
        FettDirty_AddXYWH_sl(obj->base.rect.x - grow + x, obj->base.rect.y - grow + y, obj->base.rect.w + grow + grow,
                            obj->base.rect.h + grow + grow);
        obj->laidOut = 1;
    }
    obj->alpha = level;
    obj->style = style;
    obj->offsetX = x;
    obj->offsetY = y;
}
RE_HOOK(0x004F4757, FettScroll_Layout);

RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect_s, (InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));

// 004f499b: SCROLL draw: shade, editor frame, then the visible rows inside listRect (moved by offsetX / offsetY).
// The selected row (unless option 0x10) uses selColor and, without option 0x20, a filled background of selBackColor.
// Finally redraws the scroll bar.
// As in the original, the rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettScroll_Draw(FettScroll *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    InsaneRect vis;
    if (clip != 0) {
        s32 grow = obj->base.borderGap + obj->base.borderWidth;
        vis.x = obj->base.rect.x - obj->base.borderGap - obj->base.borderWidth + obj->offsetX;
        vis.y = obj->base.rect.y - obj->base.borderGap - obj->base.borderWidth + obj->offsetY;
        vis.w = obj->base.rect.w + grow * 2;
        vis.h = obj->base.rect.h + grow * 2;
        s32 r = Fett_RectIntersect(&vis, &vis, clip);
        if (r != 0)
            return r;
    }
    Fett_DrawShade(&obj->base, dst, &vis, obj->base.rect.x + obj->offsetX, obj->base.rect.y + obj->offsetY,
                   obj->base.rect.w, obj->base.rect.h, ((u32)obj->alpha * ((u32)obj->base.backColor >> 24)) >> 8);
    Fett_DrawEditorFrame(&obj->base, dst, &vis, obj->base.rect.x + obj->offsetX, obj->base.rect.y + obj->offsetY,
                         obj->base.rect.w, obj->base.rect.h, ((u32)obj->alpha * ((u32)obj->base.borderColor >> 24)) >> 8);
    obj->listRect.x += obj->offsetX;
    obj->listRect.y += obj->offsetY;
    Fett_RectIntersect(&vis, &vis, &obj->listRect);
    s32 rowY = obj->listRect.y;
    for (s32 i = 0; i < FETT_SCROLL_ROWS && obj->rows[i] != 0; i++) {
        u32 color;
        if (obj->firstRow + i == obj->selected && (obj->options & 0x10) == 0) {
            color = ((u32)obj->selColor & 0xffffff) | ((u32)(u8)obj->alpha << 24);
            if ((obj->options & 0x20) == 0)
                Bitmap_FillRect_s(dst, &vis, obj->listRect.x, rowY, obj->listRect.w, obj->rowHeight, obj->selBackColor);
        } else {
            color = (obj->base.color & 0xffffff) | ((u32)(u8)obj->alpha << 24);
        }
        const char *text = obj->rows[i];
        s32 y = rowY + obj->rowGap / 2;
        if ((obj->options & 1) != 0)
            ((FettDrawTextFn)g_fettTextSvc[6])(FETT_CURRENT_FONT, dst, &vis, obj->listRect.x + obj->listRect.w, y, color,
                                               obj->base.backColor, 2, 0, text);
        else if ((obj->options & 2) != 0)
            ((FettDrawTextFn)g_fettTextSvc[6])(FETT_CURRENT_FONT, dst, &vis, obj->listRect.x + obj->listRect.w / 2, y, color,
                                               obj->base.backColor, 1, 0, text);
        else
            ((FettDrawTextFn)g_fettTextSvc[6])(FETT_CURRENT_FONT, dst, &vis, obj->listRect.x, y, color, obj->base.backColor, 0, 0, text);
        rowY += obj->rowHeight;
    }
    obj->listRect.x -= obj->offsetX;
    obj->listRect.y -= obj->offsetY;
    if (obj->bar != 0)
        g_fettGui->WinInvalidate(obj->bar, 0, 0);
    return 0;
}
RE_HOOK(0x004F499B, FettScroll_Draw);
