// Fett/source/O_text.c (assert path): the TEXT class (0x384 byte objects): Create, Destroy and the
// script text reader/writer. Class data: +0x1e0 malloc'd text block (TSTART..TEND), +0x1e4 a second
// malloc'd block, +0x1f0..0x208 the "%ld %lx %lx %d %d %d %d" line (+0x1fc..+0x208 = 5 margins),
// +0x20c, +0x210 database handle, +0x214/+0x218 ints, +0x21c and +0x2e4 record references,
// +0x324..0x330 ints (+0x32c/+0x330 default 255), +0x344/+0x348 GUI windows, +0x34c a handle from 004f1e90.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x004F1E90, s32, __cdecl, FettObject_Fn4f1e90, (void));
RE_FUNC(0x004F1EA7, void, __cdecl, FettObject_Fn4f1ea7, (s32 handle));
RE_FUNC(0x00504529, void, __cdecl, dbs_DatabaseClose, (void *db));

#define g_textScriptLine RE_ARRAY(0x00670278, char)
#define g_textWord RE_ARRAY(0x00671600, char)
#define TEXT_FILE "D:\\Scoundrel\\Code\\Fett\\source\\O_text.c"

// 004fc6b8
s32 __cdecl FettText_Create(FettObject **out)
{
    s32 r = FettClassAlloc(out, 0x384, RE_ADDR(0x00617430), 0xb7);
    if (r != 0)
        return r;
    FettObject *o = *out;
    FIELD(o, 0x1f4) = RE_GLOBAL(0x00617374, s32);
    FIELD(o, 0x1f8) = RE_GLOBAL(0x00617378, s32);
    FIELD(o, 0x34c) = FettObject_Fn4f1e90();
    FIELD(o, 0x208) = 5;
    FIELD(o, 0x204) = 5;
    FIELD(o, 0x200) = 5;
    FIELD(o, 0x1fc) = 5;
    FIELD(o, 0x330) = 0xff;
    FIELD(o, 0x32c) = 0xff;
    return 0;
}
RE_HOOK(0x004FC6B8, FettText_Create);

// frees the malloc'd block at +off (the original tests the pointer twice)
static void textFreeBlock(FettObject *o, s32 off, s32 line)
{
    if (FIELD(o, off) != 0) {
        if (FIELD(o, off) != 0)
            g_fettMem->Free((void *)FIELD(o, off), TEXT_FILE, line);
        FIELD(o, off) = 0;
    }
}

// 004fc796: releases the service handle first (the original reads *obj before testing obj).
void __cdecl FettText_Destroy(FettObject **obj)
{
    FettObject *o = *obj;
    if (FIELD(o, 0x34c) != 0)
        FettObject_Fn4f1ea7(FIELD(o, 0x34c));
    if (obj == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null handle.", TEXT_FILE, 0xd6);
    } else if (o == 0) {
        Insane_ErrorPrintf("%s line %d: Free Null object.", TEXT_FILE, 0xd7);
    } else {
        if (FIELD(o, 0x210) != 0)
            dbs_DatabaseClose((void *)FIELD(o, 0x210));
        textFreeBlock(o, 0x1e0, 0xda);
        textFreeBlock(o, 0x1e4, 0xdb);
        if (FIELD(o, 0x344) != 0)
            g_fettGui->WinDestroy((void **)FPTR(o, 0x344));
        if (FIELD(o, 0x348) != 0)
            g_fettGui->WinDestroy((void **)FPTR(o, 0x348));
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
s32 __cdecl FettText_ReadScript(void *file, FettObject *obj)
{
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    if (FIELD(obj, 0x1e0) != 0) {
        if (FIELD(obj, 0x1e0) != 0)
            g_fettMem->Free((void *)FIELD(obj, 0x1e0), TEXT_FILE, 0xfb);
        FIELD(obj, 0x1e0) = 0;
    }
    g_fettFile->Gets(file, g_textScriptLine, 0xc7);
    Crt_Sscanf(g_textScriptLine, "%ld %lx %lx %d %d %d %d", FPTR(obj, 0x1f0), FPTR(obj, 0x1f4), FPTR(obj, 0x1f8),
               FPTR(obj, 0x1fc), FPTR(obj, 0x200), FPTR(obj, 0x204), FPTR(obj, 0x208));
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    Crt_Sscanf(g_textScriptLine, "%d %d %d %d %d", FPTR(obj, 0x324), FPTR(obj, 0x328), FPTR(obj, 0x32c),
               FPTR(obj, 0x330), FPTR(obj, 0x20c));
    if (FIELD(obj, 0x32c) == 0 && FIELD(obj, 0x330) == 0) {
        FIELD(obj, 0x330) = 0xff;
        FIELD(obj, 0x32c) = 0xff;
    }
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x21c), FettSkipTokens(g_textScriptLine, 0));
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    FettDb_ReadRecordRef(FCHARS(obj, 0x2e4), FettSkipTokens(g_textScriptLine, 0));
    g_fettFile->Gets(file, g_textScriptLine, 0x4f);
    Crt_Sscanf(g_textScriptLine, "%d %d", FPTR(obj, 0x214), FPTR(obj, 0x218));
    g_fettFile->Gets(file, g_textScriptLine, 0xc7);
    s32 total = 0;
    s32 pos = g_fettFile->Tell(file);
    while (textLineIsText(file))
        total += strlen(g_textScriptLine);
    FIELD(obj, 0x1e0) = (s32)g_fettMem->Alloc(total + 1, TEXT_FILE, 0x142);
    if (FIELD(obj, 0x1e0) == 0) {
        g_fettFile->Gets(file, g_textScriptLine, 0x4f);
        Insane_ErrorPrintf("Can't allocate memory for text buffer");
        return -1;
    }
    g_fettFile->Seek(file, pos, 0);
    char *text = (char *)FIELD(obj, 0x1e0);
    text[0] = 0;
    while (textLineIsText(file))
        Crt_Strcat(text, g_textScriptLine);
    return 0;
}
RE_HOOK(0x004FC91D, FettText_ReadScript);

// 004fccc9
s32 __cdecl FettText_WriteScript(void *file, FettObject *obj, s32 indent)
{
    char pad[80];
    FettClassIndent(pad, indent, STR(RE_ADDR(0x00617620)));
    g_fettFile->Printf(file, "%sTEXT\n", pad);
    g_fettFile->Printf(file, "%s\t%ld %lx %lx %d %d %d %d\n", pad, FIELD(obj, 0x1f0), FIELD(obj, 0x1f4),
                       FIELD(obj, 0x1f8), FIELD(obj, 0x1fc), FIELD(obj, 0x200), FIELD(obj, 0x204), FIELD(obj, 0x208));
    g_fettFile->Printf(file, "%s\t%d %d %d %d %d\n", pad, FIELD(obj, 0x324), FIELD(obj, 0x328), FIELD(obj, 0x32c),
                       FIELD(obj, 0x330), FIELD(obj, 0x20c));
    g_fettFile->Printf(file, "%s\t%s\n", pad, FCHARS(obj, 0x21c));
    g_fettFile->Printf(file, "%s\t%s\n", pad, FCHARS(obj, 0x2e4));
    g_fettFile->Printf(file, "%s\t%d %d\n", pad, FIELD(obj, 0x214), FIELD(obj, 0x218));
    g_fettFile->Printf(file, "%s   TSTART\n", pad);
    if (FIELD(obj, 0x1e0) != 0) {
        char *text = (char *)FIELD(obj, 0x1e0);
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
#define g_textTableSvc RE_GLOBAL(0x00708648, void **)   // [2](0, id) = the text-table string with that id
#define g_guiSvc_t RE_GLOBAL(0x00708640, void **)

// 004fcf16: TEXT refresh. Rebuilds the text block +0x1e4: 4 bytes "^fNN" (font number +0x20c) followed by the
// text, which comes from the database field (flag +0x1f0 & 0x80: record +0x214, field +0x218, with leading '$'
// comment lines skipped through the start offset +0x1e8) or from the text table entry +0x1e0. Then
// re-registers the text with the link index (when flag 4 is set, a line break followed by text becomes a space
// or a CR, depending on whether the previous line ended in text) and recomputes the inner rectangle +0x334.
void __cdecl FettText_Refresh(FettObject *obj, s32 force)
{
    s32 afterText = 0;
    textFreeBlock(obj, 0x1e4, 0x1f5);
    FIELD(obj, 0x1e8) = 0;
    if ((FIELD(obj, 0x1f0) & 0x80) != 0) {
        if (FIELD(obj, 0x210) == 0)
            FIELD(obj, 0x210) = (s32)dbs_DatabaseOpen_t(FCHARS(obj, 0x21c), FCHARS(obj, 0x2e4));
        if (FIELD(obj, 0x210) != 0) {
            void *db = (void *)FIELD(obj, 0x210);
            dbs_RecordSeek_t(db, FIELD(obj, 0x214), 0);
            s32 size = dbs_FieldSize_t(db, FIELD(obj, 0x218));
            char *buf = g_fettMem->Alloc(size + 5, STR(RE_ADDR(0x006176C8)), 0x208);
            FIELD(obj, 0x1e4) = (s32)buf;
            if (buf != 0) {
                dbs_FieldGet_t(db, buf + 4, size, FIELD(obj, 0x218));
                while (buf[4 + FIELD(obj, 0x1e8)] == '$') {   // skip "$..." comment lines
                    FIELD(obj, 0x1e8)++;
                    while (buf[4 + FIELD(obj, 0x1e8)] != 0 && buf[4 + FIELD(obj, 0x1e8)] != '\n' &&
                           buf[4 + FIELD(obj, 0x1e8)] != '\r')
                        FIELD(obj, 0x1e8)++;
                    while (buf[4 + FIELD(obj, 0x1e8)] == '\n' || buf[4 + FIELD(obj, 0x1e8)] == '\r')
                        FIELD(obj, 0x1e8)++;
                }
                s32 at = FIELD(obj, 0x1e8);
                buf[at] = '^';
                buf[at + 1] = 'f';
                buf[at + 2] = (char)(FIELD(obj, 0x20c) / 10 + '0');
                buf[at + 3] = (char)(FIELD(obj, 0x20c) % 10 + '0');
            }
        }
    } else if (FIELD(obj, 0x1e0) != 0) {
        const char *str = ((const char *(__cdecl *)(s32, s32))g_textTableSvc[2])(0, FIELD(obj, 0x1e0));
        char *buf = g_fettMem->Alloc(Crt_Strlen_t(str) + 5, STR(RE_ADDR(0x006176F0)), 0x22e);
        FIELD(obj, 0x1e4) = (s32)buf;
        if (buf != 0) {
            Crt_Sprintf_t(buf, STR(RE_ADDR(0x00617718)), FIELD(obj, 0x20c));   // "^f%02d"
            Crt_Strcpy(buf + 4, str);
        }
    }

    if (FIELD(obj, 0x1e4) != 0) {
        if (FIELD(obj, 0x348) != 0)
            ((void(__cdecl *)(s32 *))g_guiSvc_t[0x1c / 4])(FPTR(obj, 0x348));
        if (FIELD(obj, 0x344) != 0)
            FIELD(obj, 0x348) = FIELD(obj, 0x344);
        FIELD(obj, 0x344) = 0;
        if ((FIELD(obj, 0x1f0) & 4) != 0) {
            for (u8 *p = (u8 *)FIELD(obj, 0x1e4) + FIELD(obj, 0x1e8); *p != 0; p++) {
                if ((*p == '\n' || *p == '\r') && p[1] > 0x20)
                    *p = (u8)((afterText != 0 ? 0x13 : 0) + 0xd);
                if (!(p[1] == '\n' && *p == '\r') && (p[1] == '\r' || p[1] == '\n'))
                    afterText = *p > 0x20;
            }
        }
        if (FIELD(obj, 0x34c) != 0)
            FettObject_Fn4f1ea7(FIELD(obj, 0x34c));
        FettLink_AddText((const char *)FIELD(obj, 0x1e4) + FIELD(obj, 0x1e8), FIELD(obj, 0x1f4), FIELD(obj, 0x1f8),
                         FIELD(obj, 0x34c), obj);
    }
    FIELD(obj, 0x350) = 0;
    memcpy((u8 *)obj + 0x334, (u8 *)obj + 0x34, 16);
    FIELD(obj, 0x334) += FIELD(obj, 0x204);
    FIELD(obj, 0x338) += FIELD(obj, 0x1fc);
    FIELD(obj, 0x33c) -= FIELD(obj, 0x204) + FIELD(obj, 0x208);
    FIELD(obj, 0x340) -= FIELD(obj, 0x1fc) + FIELD(obj, 0x200);
    if ((FIELD(obj, 0x1f0) & 8) != 0) {
        FIELD(obj, 0x33c) -= 0x14;
        if ((FIELD(obj, 0x1f0) & 0x20) != 0)
            FIELD(obj, 0x334) += 0x14;
    }
    FIELD(obj, 0x354) = 0;
}
RE_HOOK(0x004FCF16, FettText_Refresh);

RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_t, (InsaneRect *r));
RE_FUNC(0x004F220A, s32, __cdecl, FettObject_Fn4f220a_t, (s32 *out));
RE_FUNC(0x004F1F87, void, __cdecl, FettObject_Fn4f1f87, (s32 handle));   // clears +0x2c of every link entry of that handle

// 004fd52a: TEXT layout. Like the SCROLL layout (cache: +0x354 valid, +0x358 "same handle as the current one",
// +0x36c / +0x370 offset 324 / 328 scaled, +0x374 level, +0x378 flags & 0x100, +0x37c style) but the dirty rectangle
// is cached in +0x35c..+0x368 and widened by 15 pixels when flags 0x18 are set.
void __cdecl FettText_Layout(FettObject *obj, s32 scale, s32 force)
{
    s32 style = ((obj->flags & 4) != 0 ? 1 : 0) | ((obj->flags & 0x1000) != 0 ? 2 : 0);
    u8 level = (u8)(FIELD(obj, 0x32c) + ((scale * (FIELD(obj, 0x330) - FIELD(obj, 0x32c))) >> 16));
    s32 extra;
    s32 same = FIELD(obj, 0x34c) == FettObject_Fn4f220a_t(&extra);
    s32 x = FIELD(obj, 0x324) - ((scale * FIELD(obj, 0x324)) >> 16);
    s32 y = FIELD(obj, 0x328) - ((scale * FIELD(obj, 0x328)) >> 16);
    u32 flags = obj->flags;

    if (FIELD(obj, 0x354) == 0 || level != FIELD(obj, 0x374) || x != FIELD(obj, 0x36c) || y != FIELD(obj, 0x370) ||
        ((style & 3) != (FIELD(obj, 0x37c) & 3) && ((flags & 0xe00) == 0x600 || (flags & 0xe00) == 0x800)) ||
        ((style & 1) != (FIELD(obj, 0x37c) & 1) && (FIELD(obj, 0x1f0) & 0x400) != 0) || same != FIELD(obj, 0x358) ||
        (same != 0 && extra != 0) || force != 0 || FIELD(obj, 0x378) != (s32)(flags & 0x100)) {
        if ((flags & 0x100) != 0 && FIELD(obj, 0x344) != 0)
            ((void(__cdecl *)(s32 *))g_guiSvc_t[0x1c / 4])(FPTR(obj, 0x344));
        if (FIELD(obj, 0x378) != (s32)(obj->flags & 0x100)) {
            if (FIELD(obj, 0x34c) != 0)
                FettObject_Fn4f1f87(FIELD(obj, 0x34c));
            FIELD(obj, 0x378) = obj->flags & 0x100;
        }
        FettDirty_Add_t((InsaneRect *)FPTR(obj, 0x35c));
        s32 grow = obj->unk_064 + obj->unk_068;
        FIELD(obj, 0x35c) = obj->rect.x - grow + x;
        FIELD(obj, 0x360) = obj->rect.y - grow + y;
        FIELD(obj, 0x364) = obj->rect.w + grow + grow + ((FIELD(obj, 0x1f0) & 0x18) != 0 ? 0xf : 0);
        FIELD(obj, 0x368) = obj->rect.h + grow + grow;
        FettDirty_Add_t((InsaneRect *)FPTR(obj, 0x35c));
        FIELD(obj, 0x358) = same;
        FIELD(obj, 0x354) = 1;
    }
    FIELD(obj, 0x374) = level;
    FIELD(obj, 0x37c) = style;
    FIELD(obj, 0x36c) = x;
    FIELD(obj, 0x370) = y;
}
RE_HOOK(0x004FD52A, FettText_Layout);

typedef s32(__cdecl *FettTextDrawFn)(s32 font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 color, s32 bg, s32 flags,
                                     InsaneRect *box, const char *text);
s32 __cdecl FettText_BarEvent(void *win, s32 msg, s32 what, FettObject *obj, s32 value);

// 004fd870: TEXT draw: shade + editor frame, then the text word-wrapped into the box at +0x334 (moved by the layout
// offset +0x36c / +0x370). Flags +0x1f0: 1 right, 2 centre, 0x100 bottom, 0x200 middle, 8/0x10/0x20 scroll bar
// placement. The text service call with colour alpha 0 only measures. Afterwards the scroll bar (+0x344) is created
// when the text is taller than the box (or flag 8), repositioned otherwise; +0x348 is released.
// As in the original, the rectangle is only computed when `clip` is given (without a clip it stays uninitialised).
s32 __cdecl FettText_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    const char *text = (const char *)(FIELD(obj, 0x1e4) != 0 ? FIELD(obj, 0x1e4) + FIELD(obj, 0x1e8) : FIELD(obj, 0x1e0));
    s32 dx = 0, dy = 0;
    InsaneRect vis;
    InsaneRect *box = (InsaneRect *)FPTR(obj, 0x334);
    FettTextDrawFn drawText = (FettTextDrawFn)g_fettTextSvc[6];
    if ((FIELD(obj, 0x98) & 0xe00) == 0x600 && (FIELD(obj, 0x98) & 0x1000) != 0) {
        dx++;
        dy++;
    }
    if (clip != 0) {
        s32 grow = FIELD(obj, 0x68) + FIELD(obj, 0x64);
        vis.x = obj->rect.x - grow + FIELD(obj, 0x36c);
        vis.y = obj->rect.y - grow + FIELD(obj, 0x370);
        vis.w = obj->rect.w + grow * 2;
        vis.h = obj->rect.h + grow * 2;
        if (Fett_RectIntersect(&vis, &vis, clip) != 0)
            return 0;
    }
    Fett_DrawShade(obj, dst, &vis, obj->rect.x + FIELD(obj, 0x36c), obj->rect.y + FIELD(obj, 0x370), obj->rect.w, obj->rect.h,
                   ((u32)FIELD(obj, 0x374) * (u8)((u32)FIELD(obj, 0x74) >> 24)) >> 8);
    Fett_DrawEditorFrame(obj, dst, &vis, obj->rect.x + FIELD(obj, 0x36c), obj->rect.y + FIELD(obj, 0x370), obj->rect.w,
                         obj->rect.h, ((u32)FIELD(obj, 0x374) * (u8)((u32)FIELD(obj, 0x6c) >> 24)) >> 8);
    FIELD(obj, 0x334) += FIELD(obj, 0x36c);
    FIELD(obj, 0x338) += FIELD(obj, 0x370);
    Fett_RectIntersect(&vis, &vis, box);
    s32 end = FIELD(obj, 0x338) - FIELD(obj, 0x350) + dy;
    FIELD(obj, 0x380) = end;
    if (text != 0) {
        u32 color = FIELD(obj, 0x70);
        if ((FIELD(obj, 0x1f0) & 0x400) != 0 && (FIELD(obj, 0x37c) & 1) != 0)
            color = FIELD(obj, 0x1f8);
        s32 mode = FIELD(obj, 0x98) & 0xe00;
        if ((mode == 0x600 || mode == 0x800) && (FIELD(obj, 0x98) & 4) != 0) {
            // brighten each channel halfway to white
            u32 r = 0xff - ((0xff - (color & 0xff)) >> 1);
            u32 g = 0xff - ((0xff - ((color >> 8) & 0xff)) >> 1);
            u32 bl = 0xff - ((0xff - ((color >> 16) & 0xff)) >> 1);
            color = (r & 0xff) | ((g & 0xff) << 8) | ((bl & 0xff) << 16) | 0xff000000;
        }
        if (FIELD(obj, 0x374) > 0) {
            s32 x = FIELD(obj, 0x334) + dx;
            s32 y = FIELD(obj, 0x338) - FIELD(obj, 0x350) + dy;
            s32 flags = 0x104;
            if ((FIELD(obj, 0x1f0) & 1) != 0) {
                x += FIELD(obj, 0x33c);
                flags |= 2;
            } else if ((FIELD(obj, 0x1f0) & 2) != 0) {
                x += FIELD(obj, 0x33c) / 2;
                flags |= 1;
            }
            if ((FIELD(obj, 0x1f0) & 0x100) != 0) {
                s32 w = drawText(-1, dst, &vis, 0, 0, 0, 0, flags, box, text);
                y += FIELD(obj, 0x340) - w;
            } else if ((FIELD(obj, 0x1f0) & 0x200) != 0) {
                s32 w = drawText(-1, dst, &vis, 0, 0, 0, 0, flags, box, text);
                y += (FIELD(obj, 0x340) - w) / 2;
            }
            end = drawText(-1, dst, &vis, x, y, (color & 0xffffff) | ((u32)(u8)FIELD(obj, 0x374) << 24), FIELD(obj, 0x74), flags,
                           box, text);
            FIELD(obj, 0x380) = end;
            end -= y;
        }
    }
    FIELD(obj, 0x334) -= FIELD(obj, 0x36c);
    FIELD(obj, 0x338) -= FIELD(obj, 0x370);
    if (text == 0)
        return 0;
    if (FIELD(obj, 0x344) == 0 &&
        (((FIELD(obj, 0x1f0) & 0x10) != 0 && end > FIELD(obj, 0x340)) || (FIELD(obj, 0x1f0) & 8) != 0)) {
        s32 h = FIELD(obj, 0x340) > end ? FIELD(obj, 0x340) : end;
        s32 range = end + 10 - FIELD(obj, 0x340) < 0 ? 0 : end + 10 - FIELD(obj, 0x340);
        s32 barH = (FIELD(obj, 0x1f0) & 8) != 0 ? FIELD(obj, 0x340) : obj->rect.h;
        s32 barY = (FIELD(obj, 0x1f0) & 8) != 0 ? FIELD(obj, 0x338) : obj->rect.y;
        s32 barX;
        if ((FIELD(obj, 0x1f0) & 8) != 0 && (FIELD(obj, 0x1f0) & 0x20) != 0)
            barX = obj->rect.x + FIELD(obj, 0x204);
        else if ((FIELD(obj, 0x1f0) & 8) != 0)
            barX = obj->rect.x + obj->rect.w - FIELD(obj, 0x208) - 0xf;
        else if ((FIELD(obj, 0x1f0) & 0x20) != 0)
            barX = obj->rect.x - 0xf;
        else
            barX = obj->rect.x + obj->rect.w;
        ((void(__cdecl *)(s32 *, s32, s32, s32, s32, s32, s32, void *, FettObject *, s32, s32, s32, s32, s32, s32, s32))
             g_guiSvc_t[0x6c / 4])(FPTR(obj, 0x344), 0x29, 0, barX, barY, 0xf, barH, (void *)FettText_BarEvent, obj, 0, 0,
                                   FIELD(obj, 0x350), range, FIELD(obj, 0x340), h, 0xa);
        if (FIELD(obj, 0x344) != 0)
            ((void(__cdecl *)(s32, s32, s32))g_guiSvc_t[0x3c / 4])(FIELD(obj, 0x344), 0, 0);
    } else if (FIELD(obj, 0x344) != 0) {
        ((void(__cdecl *)(s32, InsaneRect *, s32))g_guiSvc_t[0x3c / 4])(FIELD(obj, 0x344), &vis, 0);
    }
    if (FIELD(obj, 0x348) != 0)
        ((void(__cdecl *)(s32 *))g_guiSvc_t[0x1c / 4])(FPTR(obj, 0x348));
    return 0;
}
RE_HOOK(0x004FD870, FettText_Draw);
