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
    s32 r = FettClassAlloc(out, 0x384, 0x00617430, 0xb7);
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
    FettClassIndent(pad, indent, STR(0x00617620));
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
