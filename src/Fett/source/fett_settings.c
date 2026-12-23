// Fett/source/fett_settings.c: settings, object, cursor, font and index file readers/writers.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// Settings file (text): a header line, "CURSOR" then "<dir> <name>" (or an empty line), "FONT n" and n
// "<dir> <name>" lines, "INDEX" then "<dir> <name>". The line prefix written is a tab.
// File service (0x708644): [0] open(path, mode), [1] close, [8] gets(file, buf, n), [10] printf.
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"

typedef struct FettFileSvc FettFileSvc;
RE_VAR(0x00708644, FettFileSvc *, g_fettFile);
#define g_fettFile_slots RE_VIEW(void* *, g_fettFile)
RE_VAR(0x00708664, void* *, g_animSvc);  // cursor picture: [0] load(&pic, path), [1] free(&pic), [7] hot spot / id
RE_VAR(0x0070860C, void* *, g_bitmapSvc);  // [0] create(&bmp, w, h, fmt)
RE_VAR(0x0070862C, void* *, g_fettTextSvc);  // [0] load fonts, [1] free fonts
#define g_guiSlots RE_VIEW(void* *, g_fettGui)

RE_VAR(0x006AE690, InsaneBitmap *, g_cursorBmp);
#define g_cursorDir RE_ARRAY(0x006AEE48, char)
#define g_cursorName RE_ARRAY(0x006AEF10, char)
#define g_cursorValid RE_GLOBAL(0x006AE69C, s32)
RE_VAR(0x006AE694, void *, g_cursorPic);
RE_VAR(0x006AE6A4, void *, g_viewPicture);
#define g_fontCount RE_GLOBAL(0x006AE6A0, s32)
RE_VAR(0x006AE734, void *, g_fontsWin);
#define g_fontDirs RE_ARRAY(0x006AEF50, char)
#define g_fontNames RE_ARRAY(0x006AF720, char)
#define g_fontPaths RE_ARRAY(0x006AF9A0, char)
#define g_indexDir RE_ARRAY(0x006B03F0, char)
#define g_indexName RE_ARRAY(0x006B04B8, char)

RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x0059EC20, char *, __cdecl, Crt_Strcat, (char *dst, const char *src));
RE_FUNC(0x005A24A0, s32, __cdecl, Crt_Sscanf, (const char *s, const char *fmt, ...));
RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf, (char *dst, const char *fmt, ...));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x004ED304, void, __cdecl, FettObject_ReadObjList, (void *file, void *picture, s32 isSubView));
RE_FUNC(0x004ED828, void, __cdecl, FettObject_WriteObjList, (void *file, s32 a, s32 b));
RE_FUNC(0x004EEC5D, void, __cdecl, FettObject_Fn4eec5d, (void));
RE_FUNC(0x004F1564, s32, __cdecl, FettLink_LoadIndex, (const char *dir, const char *name));
RE_FUNC(0x00507178, s32, __cdecl, FettGui_SetCursor, (s32 cursor));
RE_FUNC(0x00507136, void, __cdecl, wor_CursorFree, (void));
RE_FUNC(0x00507372, s32, __cdecl, wor_FontFree, (s32 all));
RE_FUNC(0x00505307, char *, __cdecl, str_SkipTokens, (const char *text, s32 n));

s32 __cdecl FettGui_ReadCursorFile(const char *dir, const char *name);
s32 __cdecl FettGui_ReadFontFile(const char *dir, const char *name);
s32 __cdecl FettGui_ReadIndexFile(const char *dir, const char *name);

typedef void *(__cdecl *OpenFn)(const char *path, const char *mode);
typedef s32(__cdecl *Fn1)(void *a);
typedef s32(__cdecl *GetsFn)(void *file, char *buf, s32 n);
typedef s32(__cdecl *PrintfFn)(void *file, const char *fmt, ...);

// 00507a46: reads a settings file: cursor, fonts (replacing the loaded ones) and the index file.
// -0x67 when the file cannot be opened.
s32 __cdecl FettGui_ReadSettingsFile(const char *dir, const char *name)
{
    char path[0x108];
    char line[200];
    s32 nFonts;
    Crt_Sprintf(path, "%s%s", dir, name);
    void *f = ((OpenFn)g_fettFile_slots[0])(path, "rb");
    if (f == 0)
        return -0x67;
    GetsFn gets_ = (GetsFn)g_fettFile_slots[8];
    gets_(f, line, 199);        // "CURSOR" line
    g_cursorDir[0] = 0;
    gets_(f, line, 199);
    Crt_Sscanf(line, "%s %s", g_cursorDir, g_cursorName);
    if (g_cursorDir[0] != 0)
        FettGui_ReadCursorFile(g_cursorDir, g_cursorName);
    gets_(f, line, 199);        // "FONT n" line
    Crt_Sscanf(str_SkipTokens(line, 1), "%d", &nFonts);
    wor_FontFree(1);
    for (s32 i = 0; i < nFonts; i++) {
        gets_(f, line, 199);
        Crt_Sscanf(line, "%s %s", g_fontDirs + i * 200, g_fontNames + i * 0x40);
        FettGui_ReadFontFile(g_fontDirs + i * 200, g_fontNames + i * 0x40);
    }
    gets_(f, line, 199);        // "INDEX" line
    g_indexDir[0] = 0;
    gets_(f, line, 199);
    Crt_Sscanf(line, "%s %s", g_indexDir, g_indexName);
    if (g_indexDir[0] != 0)
        FettGui_ReadIndexFile(g_indexDir, g_indexName);
    ((Fn1)g_fettFile_slots[1])(f);
    return 0;
}
RE_HOOK(0x00507A46, FettGui_ReadSettingsFile);

// 00507cb1: writes the settings file. -0x68 when it cannot be created.
s32 __cdecl FettGui_WriteSettingsFile(const char *dir, const char *name)
{
    char path[0x108];
    char prefix[0x50];
    Crt_Sprintf(path, "%s%s", dir, name);
    void *f = ((OpenFn)g_fettFile_slots[0])(path, "wb");
    if (f == 0) {
        Insane_ErrorPrintf("Can't open file %s for output", path);
        return -0x68;
    }
    PrintfFn out = (PrintfFn)g_fettFile_slots[10];
    prefix[0] = 0;
    Crt_Strcat(prefix, "\t");   // indent level 1
    out(f, "%sCURSOR\n", prefix);
    if (g_cursorValid == 0)
        out(f, "\n");
    else
        out(f, "%s\t%s %s\n", prefix, g_cursorDir, g_cursorName);
    out(f, "%sFONT %d\n", prefix, g_fontCount);
    for (s32 i = 0; i < g_fontCount; i++)
        out(f, "%s\t%s %s\n", prefix, g_fontDirs + i * 200, g_fontNames + i * 0x40);
    out(f, "%sINDEX\n", prefix);
    out(f, "%s\t%s %s\n", prefix, g_indexDir, g_indexName);
    ((Fn1)g_fettFile_slots[1])(f);
    return 0;
}
RE_HOOK(0x00507CB1, FettGui_WriteSettingsFile);

// 00507ec5: loads an object file into the current view. -1 if it cannot be opened.
s32 __cdecl FettGui_ReadObjectsFile(const char *dir, const char *name)
{
    char path[0x108];
    Crt_Sprintf(path, "%s%s", dir, name);
    void *f = ((OpenFn)g_fettFile_slots[0])(path, "rb");
    if (f == 0)
        return -1;
    FettGui_SetCursor(2);
    FettObject_ReadObjList(f, g_viewPicture, 0);
    ((Fn1)g_fettFile_slots[1])(f);
    FettObject_Fn4eec5d();
    FettGui_SetCursor(0);
    return 0;
}
RE_HOOK(0x00507EC5, FettGui_ReadObjectsFile);

// 00507f5f: writes the selected objects. -1 if the file cannot be created.
s32 __cdecl FettGui_WriteObjectsFile(const char *dir, const char *name)
{
    char path[0x108];
    Crt_Sprintf(path, "%s%s", dir, name);
    void *f = ((OpenFn)g_fettFile_slots[0])(path, "wb");
    if (f == 0)
        return -1;
    FettGui_SetCursor(2);
    FettObject_WriteObjList(f, 1, 0);
    FettGui_SetCursor(0);
    ((Fn1)g_fettFile_slots[1])(f);
    return 0;
}
RE_HOOK(0x00507F5F, FettGui_WriteObjectsFile);

// 00507fef: loads the cursor picture dir/name, makes the 100x130 cursor bitmap and draws shape -1.
// Returns the picture service result (0 ok).
s32 __cdecl FettGui_ReadCursorFile(const char *dir, const char *name)
{
    char path[0x108];
    wor_CursorFree();
    Crt_Sprintf(path, "%s%s", dir, name);
    Crt_Strcpy(g_cursorDir, dir);
    Crt_Strcpy(g_cursorName, name);
    if (g_cursorPic != 0)
        ((void(__cdecl *)(void *))g_animSvc[1])(&g_cursorPic);
    s32 r = ((s32(__cdecl *)(void *, const char *))g_animSvc[0])(&g_cursorPic, path);
    ((void(__cdecl *)(void *, s32, s32, s32))g_bitmapSvc[0])((void *)&g_cursorBmp, 0x64, 0x82, 0xc);
    FettGui_SetCursor(-1);
    g_cursorValid = ((s32(__cdecl *)(void *))g_animSvc[7])(g_cursorPic);
    return r;
}
RE_HOOK(0x00507FEF, FettGui_ReadCursorFile);

// 005080b6: adds a font file (at most 10) and reloads the font table. -1 when the table is full.
s32 __cdecl FettGui_ReadFontFile(const char *dir, const char *name)
{
    if (g_fontCount >= 10)
        return -1;
    Crt_Sprintf(g_fontPaths + g_fontCount * 0x108, "%s%s", dir, name);
    g_fontCount++;
    ((void(__cdecl *)(void *))g_fettTextSvc[1])(0);
    char *p = g_fontPaths;
    s32 r = ((s32(__cdecl *)(void *, s32, char *, char *, char *, char *, char *, char *, char *, char *, char *))g_fettTextSvc[0])(
        0, g_fontCount, p, p + 0x108, p + 0x210, p + 0x318, p + 0x420, p + 0x528, p + 0x630, p + 0x738, p + 0x840);
    if (g_fontsWin != 0) {
        ((void(__cdecl *)(void *, s32, s32))g_guiSlots[0x3c / 4])(g_fontsWin, 0, 0);
        ((void(__cdecl *)(void *, s32, s32))g_guiSlots[0x40 / 4])(g_fontsWin, 0, 0);
    }
    return r;
}
RE_HOOK(0x005080B6, FettGui_ReadFontFile);

// 0050818e: remembers dir/name as the index file and loads it.
s32 __cdecl FettGui_ReadIndexFile(const char *dir, const char *name)
{
    Crt_Strcpy(g_indexDir, dir);
    Crt_Strcpy(g_indexName, name);
    return FettLink_LoadIndex(dir, name);
}
RE_HOOK(0x0050818E, FettGui_ReadIndexFile);

// 005081c5: pointer to the current view's file name.
char *__cdecl FettGui_GetViewName(void)
{
    return (char *)RE_ADDR(0x006AED00);
}
RE_HOOK(0x005081C5, FettGui_GetViewName);
