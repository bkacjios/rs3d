// Fett/source/O_text.c (assert path): the TEXT class (FettText): Create, Destroy, the script text reader / writer,
// Refresh, Layout and Draw.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_text.h"

RE_FUNC(0x004F1E90, s32, __cdecl, FettObject_Fn4f1e90, (void));
RE_FUNC(0x004F1EA7, void, __cdecl, FettObject_Fn4f1ea7, (s32 handle));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose, (void *db));

#define g_textScriptLine RE_ARRAY(0x00670278, char)
#define g_textWord RE_ARRAY(0x00671600, char)
#define g_textDefLinkColor  RE_GLOBAL(0x00617374, s32)   // colours of the links of a new text: 0xffff8080
#define g_textDefHoverColor RE_GLOBAL(0x00617378, s32)   // ... 0xffffff00
#define TEXT_FILE "D:\\Scoundrel\\Code\\Fett\\source\\O_text.c"

// 004fc6b8
s32 __cdecl FettText_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, sizeof(FettText), RE_ADDR(0x00617430), 0xb7);
    if (r != 0)
        return r;
    FettText *o = (FettText *)*out;
    o->linkColor = g_textDefLinkColor;
    o->hoverColor = g_textDefHoverColor;
    o->links = FettObject_Fn4f1e90();
    o->marginRight = 5;
    o->marginLeft = 5;
    o->marginBottom = 5;
    o->marginTop = 5;
    o->alphaTo = 0xff;
    o->alphaFrom = 0xff;
    return 0;
}
RE_HOOK(0x004FC6B8, FettText_Create);

// frees one of the two text blocks (the original tests the pointer twice)
static void textFreeBlock(char **block, s32 line)
{
    if (*block != 0) {
        if (*block != 0)
            g_fettMem->Free(*block, TEXT_FILE, line);
        *block = 0;
    }
}

// 004fc796: releases the service handle first (the original reads *obj before testing obj).
void __cdecl FettText_Destroy(FettObject **obj)
{
    FettText *o = (FettText *)*obj;
    if (o->links != 0)
        FettObject_Fn4f1ea7(o->links);
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", TEXT_FILE, 0xd6);
    } else if (o == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", TEXT_FILE, 0xd7);
    } else {
        if (o->db != 0)
            dbs_DatabaseClose(o->db);
        textFreeBlock(&o->source, 0xda);
        textFreeBlock(&o->text, 0xdb);
        if (o->bar != 0)
            g_fettGui->WinDestroy(&o->bar);
        if (o->oldBar != 0)
            g_fettGui->WinDestroy(&o->oldBar);
        if (*obj != 0)
            g_fettMem->Free(*obj, TEXT_FILE, 0xdf);
        *obj = 0;
    }
}
RE_HOOK(0x004FC796, FettText_Destroy);

// Reads one text line, then the first word of it: 1 while the line is not "TEND".
static s32 textLineIsText(void *file)
{
    if (g_fettFile->Gets(file, g_textScriptLine, 0x1387) == 0)
        return 0;
    g_textWord[0] = 0;
    Crt_Sscanf(g_textScriptLine, " %s", g_textWord);
    return strcmp("TEND", g_textWord) != 0;
}

// 004fc91d: header lines, then the TSTART..TEND text is read twice (size it, then concatenate).
s32 __cdecl FettText_ReadScript(void *file, FettText *obj)
{
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    if (obj->source != 0) {
        if (obj->source != 0)
            g_fettMem->Free(obj->source, TEXT_FILE, 0xfb);
        obj->source = 0;
    }
    g_fettFile->Gets(file, g_textScriptLine, 0xc7);
    Crt_Sscanf(g_textScriptLine, "%ld %lx %lx %d %d %d %d", &obj->options, &obj->linkColor, &obj->hoverColor,
               &obj->marginTop, &obj->marginBottom, &obj->marginLeft, &obj->marginRight);
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    Crt_Sscanf(g_textScriptLine, "%d %d %d %d %d", &obj->slideX, &obj->slideY, &obj->alphaFrom,
               &obj->alphaTo, &obj->font);
    if (obj->alphaFrom == 0 && obj->alphaTo == 0) {
        obj->alphaTo = 0xff;
        obj->alphaFrom = 0xff;
    }
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    FettDb_ReadRecordRef(obj->dbDir, FettSkipTokens(g_textScriptLine, 0));
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    FettDb_ReadRecordRef(obj->dbName, FettSkipTokens(g_textScriptLine, 0));
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    Crt_Sscanf(g_textScriptLine, "%d %d", &obj->dbRecord, &obj->dbField);
    g_fettFile->Gets(file, g_textScriptLine, 0xc7);
    s32 total = 0;
    s32 pos = g_fettFile->Tell(file);
    while (textLineIsText(file))
        total += strlen(g_textScriptLine);
    obj->source = g_fettMem->Alloc(total + 1, TEXT_FILE, 0x142);
    if (obj->source == 0) {
        g_fettFile->Gets(file, g_textScriptLine, 0x4f);
        Insane_ErrorPrintf("Can't allocate memory for text buffer");
        return -1;
    }
    g_fettFile->Seek(file, pos, 0);
    char *text = obj->source;
    text[0] = 0;
    while (textLineIsText(file))
        Crt_Strcat(text, g_textScriptLine);
    return 0;
}
RE_HOOK(0x004FC91D, FettText_ReadScript);

// 004fccc9
s32 __cdecl FettText_WriteScript(void *file, FettText *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00617620)));
    g_fettFile->Printf(file, "%sTEXT\n", pad);
    g_fettFile->Printf(file, "%s\t%ld %lx %lx %d %d %d %d\n", pad, obj->options, obj->linkColor,
                       obj->hoverColor, obj->marginTop, obj->marginBottom, obj->marginLeft, obj->marginRight);
    g_fettFile->Printf(file, "%s\t%d %d %d %d %d\n", pad, obj->slideX, obj->slideY, obj->alphaFrom,
                       obj->alphaTo, obj->font);
    g_fettFile->Printf(file, "%s\t%s\n", pad, obj->dbDir);
    g_fettFile->Printf(file, "%s\t%s\n", pad, obj->dbName);
    g_fettFile->Printf(file, "%s\t%d %d\n", pad, obj->dbRecord, obj->dbField);
    g_fettFile->Printf(file, "%s   TSTART\n", pad);
    if (obj->source != 0) {
        char *text = obj->source;
        s32 len = strlen(text);
        if (len != 0) {
            g_fettFile->Write(file, text, len);
            if (strcmp(text + len - strlen("\n"), "\n") != 0)
                g_fettFile->Printf(file, "\n");
        }
    }
    g_fettFile->Printf(file, "%s   TEND\n", pad);
    return 0;
}
RE_HOOK(0x004FCCC9, FettText_WriteScript);

RE_FUNC(0x00504158, void *, __cdecl, dbs_DatabaseOpen_t, (const char *dir, const char *name));
RE_FUNC(0x00504700, s32, __cdecl, dbs_RecordSeek_t, (void *db, s32 index, s32 mode));
RE_FUNC(0x00504EAF, s32, __cdecl, dbs_FieldSize_t, (void *db, s32 field));
RE_FUNC(0x00504D91, s32, __cdecl, dbs_FieldGet_t, (void *db, char *dst, s32 max, s32 field));
RE_FUNC(0x004F1AAE, s32, __cdecl, FettLink_AddText, (const char *text, s32 a, s32 b, s32 handle, FettObject *obj));
RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf_t, (char *dst, const char *fmt, ...));
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_t, (const char *s));
RE_VAR(0x00708648, void* *, g_svcLanguage);  // [2](0, id) = the text-table string with that id

// 004fcf16: TEXT refresh. Rebuilds `text`: 4 bytes "^fNN" (the font number) followed by the text, which comes from
// the database (option 0x80: dbRecord, dbField, with leading '$' comment lines skipped through textStart) or from
// the text table entry of `source`. Then re-registers the text with the link index (with option 4, a line break
// followed by text becomes a space or a CR, depending on whether the previous line ended in text) and recomputes
// textRect.
void __cdecl FettText_Refresh(FettText *obj, s32 force)
{
    s32 afterText = 0;
    textFreeBlock(&obj->text, 0x1f5);
    obj->textStart = 0;
    if ((obj->options & 0x80) != 0) {
        if (obj->db == 0)
            obj->db = dbs_DatabaseOpen_t(obj->dbDir, obj->dbName);
        if (obj->db != 0) {
            void *db = obj->db;
            dbs_RecordSeek_t(db, obj->dbRecord, 0);
            s32 size = dbs_FieldSize_t(db, obj->dbField);
            char *buf = g_fettMem->Alloc(size + 5, STR(RE_ADDR(0x006176C8)), 0x208);
            obj->text = buf;
            if (buf != 0) {
                dbs_FieldGet_t(db, buf + 4, size, obj->dbField);
                while (buf[4 + obj->textStart] == '$') {   // skip "$..." comment lines
                    obj->textStart++;
                    while (buf[4 + obj->textStart] != 0 && buf[4 + obj->textStart] != '\n' &&
                           buf[4 + obj->textStart] != '\r')
                        obj->textStart++;
                    while (buf[4 + obj->textStart] == '\n' || buf[4 + obj->textStart] == '\r')
                        obj->textStart++;
                }
                s32 at = obj->textStart;
                buf[at] = '^';
                buf[at + 1] = 'f';
                buf[at + 2] = (char)(obj->font / 10 + '0');
                buf[at + 3] = (char)(obj->font % 10 + '0');
            }
        }
    } else if (obj->source != 0) {
        const char *str = ((const char *(__cdecl *)(void *, const char *))g_svcLanguage[2])(0, obj->source);
        char *buf = g_fettMem->Alloc(Crt_Strlen_t(str) + 5, STR(RE_ADDR(0x006176F0)), 0x22e);
        obj->text = buf;
        if (buf != 0) {
            Crt_Sprintf_t(buf, STR(RE_ADDR(0x00617718)), obj->font);   // "^f%02d"
            Crt_Strcpy(buf + 4, str);
        }
    }

    if (obj->text != 0) {
        if (obj->oldBar != 0)
            g_fettGui->WinDestroy(&obj->oldBar);
        if (obj->bar != 0)
            obj->oldBar = obj->bar;
        obj->bar = 0;
        if ((obj->options & 4) != 0) {
            for (u8 *p = (u8 *)obj->text + obj->textStart; *p != 0; p++) {
                if ((*p == '\n' || *p == '\r') && p[1] > 0x20)
                    *p = (u8)((afterText != 0 ? 0x13 : 0) + 0xd);
                if (!(p[1] == '\n' && *p == '\r') && (p[1] == '\r' || p[1] == '\n'))
                    afterText = *p > 0x20;
            }
        }
        if (obj->links != 0)
            FettObject_Fn4f1ea7(obj->links);
        FettLink_AddText(obj->text + obj->textStart, obj->linkColor, obj->hoverColor,
                         obj->links, &obj->base);
    }
    obj->scrollPos = 0;
    obj->textRect = obj->base.rect;
    obj->textRect.x += obj->marginLeft;
    obj->textRect.y += obj->marginTop;
    obj->textRect.w -= obj->marginLeft + obj->marginRight;
    obj->textRect.h -= obj->marginTop + obj->marginBottom;
    if ((obj->options & 8) != 0) {
        obj->textRect.w -= 0x14;
        if ((obj->options & 0x20) != 0)
            obj->textRect.x += 0x14;
    }
    obj->laidOut = 0;
}
RE_HOOK(0x004FCF16, FettText_Refresh);

RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_t, (InsaneRect *r));
RE_FUNC(0x004F220A, s32, __cdecl, FettObject_Fn4f220a_t, (s32 *out));
RE_FUNC(0x004F1F87, void, __cdecl, FettObject_Fn4f1f87, (s32 handle));   // clears rectCount of the links of that handle

// 004fd52a: TEXT layout. Like the SCROLL layout, but the dirty rectangle is cached in drawnRect and widened by 15
// pixels with the options 8 or 0x10 (scroll bar).
void __cdecl FettText_Layout(FettText *obj, s32 scale, s32 force)
{
    s32 style = ((obj->base.flags & 4) != 0 ? 1 : 0) | ((obj->base.flags & 0x1000) != 0 ? 2 : 0);
    u8 level = (u8)(obj->alphaFrom + ((scale * (obj->alphaTo - obj->alphaFrom)) >> 16));
    s32 extra;
    s32 same = obj->links == FettObject_Fn4f220a_t(&extra);
    s32 x = obj->slideX - ((scale * obj->slideX) >> 16);
    s32 y = obj->slideY - ((scale * obj->slideY) >> 16);
    u32 flags = obj->base.flags;

    if (obj->laidOut == 0 || level != obj->alpha || x != obj->offsetX || y != obj->offsetY ||
        ((style & 3) != (obj->style & 3) && ((flags & 0xe00) == 0x600 || (flags & 0xe00) == 0x800)) ||
        ((style & 1) != (obj->style & 1) && (obj->options & 0x400) != 0) || same != obj->linkActive ||
        (same != 0 && extra != 0) || force != 0 || obj->drawnHidden != (s32)(flags & 0x100)) {
        if ((flags & 0x100) != 0 && obj->bar != 0)
            g_fettGui->WinDestroy(&obj->bar);
        if (obj->drawnHidden != (s32)(obj->base.flags & 0x100)) {
            if (obj->links != 0)
                FettObject_Fn4f1f87(obj->links);
            obj->drawnHidden = obj->base.flags & 0x100;
        }
        FettDirty_Add_t(&obj->drawnRect);
        s32 grow = obj->base.borderWidth + obj->base.borderGap;
        obj->drawnRect.x = obj->base.rect.x - grow + x;
        obj->drawnRect.y = obj->base.rect.y - grow + y;
        obj->drawnRect.w = obj->base.rect.w + grow + grow + ((obj->options & 0x18) != 0 ? 0xf : 0);
        obj->drawnRect.h = obj->base.rect.h + grow + grow;
        FettDirty_Add_t(&obj->drawnRect);
        obj->linkActive = same;
        obj->laidOut = 1;
    }
    obj->alpha = level;
    obj->style = style;
    obj->offsetX = x;
    obj->offsetY = y;
}
RE_HOOK(0x004FD52A, FettText_Layout);

typedef s32(__cdecl *FettTextDrawFn)(void *font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 color, s32 bg, s32 flags,
                                     InsaneRect *box, const char *text);
s32 __cdecl FettText_BarEvent(void *win, s32 msg, s32 what, FettText *obj, s32 value);

// 004fd870: TEXT draw: shade + editor frame, then the text word-wrapped into textRect (moved by offsetX / offsetY).
// The text service call with colour alpha 0 only measures. Afterwards the scroll bar is created when the text is
// taller than the box (or with option 8), repainted otherwise; oldBar is released.
// As in the original, the rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettText_Draw(FettText *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    const char *text = obj->text != 0 ? obj->text + obj->textStart : obj->source;
    s32 dx = 0, dy = 0;
    InsaneRect vis;
    InsaneRect *box = &obj->textRect;
    FettTextDrawFn drawText = (FettTextDrawFn)g_fettTextSvc[6];
    if ((obj->base.flags & 0xe00) == 0x600 && (obj->base.flags & 0x1000) != 0) {
        dx++;
        dy++;
    }
    if (clip != 0) {
        s32 grow = obj->base.borderGap + obj->base.borderWidth;
        vis.x = obj->base.rect.x - grow + obj->offsetX;
        vis.y = obj->base.rect.y - grow + obj->offsetY;
        vis.w = obj->base.rect.w + grow * 2;
        vis.h = obj->base.rect.h + grow * 2;
        if (Fett_RectIntersect(&vis, &vis, clip) != 0)
            return 0;
    }
    Fett_DrawShade(&obj->base, dst, &vis, obj->base.rect.x + obj->offsetX, obj->base.rect.y + obj->offsetY,
                   obj->base.rect.w, obj->base.rect.h, ((u32)obj->alpha * (u8)((u32)obj->base.backColor >> 24)) >> 8);
    Fett_DrawEditorFrame(&obj->base, dst, &vis, obj->base.rect.x + obj->offsetX, obj->base.rect.y + obj->offsetY,
                         obj->base.rect.w, obj->base.rect.h, ((u32)obj->alpha * (u8)((u32)obj->base.borderColor >> 24)) >> 8);
    obj->textRect.x += obj->offsetX;
    obj->textRect.y += obj->offsetY;
    Fett_RectIntersect(&vis, &vis, box);
    s32 end = obj->textRect.y - obj->scrollPos + dy;
    obj->textEnd = end;
    if (text != 0) {
        u32 color = obj->base.color;
        if ((obj->options & 0x400) != 0 && (obj->style & 1) != 0)
            color = obj->hoverColor;
        s32 mode = obj->base.flags & 0xe00;
        if ((mode == 0x600 || mode == 0x800) && (obj->base.flags & 4) != 0) {
            // brighten each channel halfway to white
            u32 r = 0xff - ((0xff - (color & 0xff)) >> 1);
            u32 g = 0xff - ((0xff - ((color >> 8) & 0xff)) >> 1);
            u32 bl = 0xff - ((0xff - ((color >> 16) & 0xff)) >> 1);
            color = (r & 0xff) | ((g & 0xff) << 8) | ((bl & 0xff) << 16) | 0xff000000;
        }
        if (obj->alpha > 0) {
            s32 x = obj->textRect.x + dx;
            s32 y = obj->textRect.y - obj->scrollPos + dy;
            s32 flags = 0x104;
            if ((obj->options & 1) != 0) {
                x += obj->textRect.w;
                flags |= 2;
            } else if ((obj->options & 2) != 0) {
                x += obj->textRect.w / 2;
                flags |= 1;
            }
            if ((obj->options & 0x100) != 0) {
                s32 w = drawText(FETT_CURRENT_FONT, dst, &vis, 0, 0, 0, 0, flags, box, text);
                y += obj->textRect.h - w;
            } else if ((obj->options & 0x200) != 0) {
                s32 w = drawText(FETT_CURRENT_FONT, dst, &vis, 0, 0, 0, 0, flags, box, text);
                y += (obj->textRect.h - w) / 2;
            }
            end = drawText(FETT_CURRENT_FONT, dst, &vis, x, y, (color & 0xffffff) | ((u32)(u8)obj->alpha << 24), obj->base.backColor, flags,
                           box, text);
            obj->textEnd = end;
            end -= y;
        }
    }
    obj->textRect.x -= obj->offsetX;
    obj->textRect.y -= obj->offsetY;
    if (text == 0)
        return 0;
    if (obj->bar == 0 &&
        (((obj->options & 0x10) != 0 && end > obj->textRect.h) || (obj->options & 8) != 0)) {
        s32 h = obj->textRect.h > end ? obj->textRect.h : end;
        s32 range = end + 10 - obj->textRect.h < 0 ? 0 : end + 10 - obj->textRect.h;
        s32 barH = (obj->options & 8) != 0 ? obj->textRect.h : obj->base.rect.h;
        s32 barY = (obj->options & 8) != 0 ? obj->textRect.y : obj->base.rect.y;
        s32 barX;
        if ((obj->options & 8) != 0 && (obj->options & 0x20) != 0)
            barX = obj->base.rect.x + obj->marginLeft;
        else if ((obj->options & 8) != 0)
            barX = obj->base.rect.x + obj->base.rect.w - obj->marginRight - 0xf;
        else if ((obj->options & 0x20) != 0)
            barX = obj->base.rect.x - 0xf;
        else
            barX = obj->base.rect.x + obj->base.rect.w;
        ((void(__cdecl *)(void **, s32, void *, s32, s32, s32, s32, void *, FettText *, s32, void *, s32, s32, s32, s32, s32))
             g_fettGui->DlgSlot27)(&obj->bar, 0x29, 0, barX, barY, 0xf, barH, (void *)FettText_BarEvent, obj, 0, 0,
                                   obj->scrollPos, range, obj->textRect.h, h, 0xa);
        if (obj->bar != 0)
            g_fettGui->WinInvalidate(obj->bar, 0, 0);
    } else if (obj->bar != 0) {
        g_fettGui->WinInvalidate(obj->bar, &vis, 0);
    }
    if (obj->oldBar != 0)
        g_fettGui->WinDestroy(&obj->oldBar);
    return 0;
}
RE_HOOK(0x004FD870, FettText_Draw);
