// Fett/source/fett_view.c: view file load and save (".slb" text views) and the mouse cursor shape.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// A view file is: header line, "<dir> <name> " of a base view loaded first, the object list, the
// three view scripts, then the "<dir> <name> " of a trailer view. Sub views (loaded from within a view)
// keep their scripts in the tables at 0x6ae6b8 / 0x6ae6e0 / 0x6ae708 (10 entries).
// File service (0x708644): [0] open(path, mode), [1] close, [8] gets(file, buf, n), [10] printf(file, fmt, ...).
// Script service (0x70865c): [2] free, [5] read(file, picture), [6] write(file, script, 3).
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"

typedef struct FettFileSvc FettFileSvc;
RE_VAR(0x00708644, FettFileSvc *, g_fettFile);
#define g_fettFile_slots RE_VIEW(void* *, g_fettFile)
RE_VAR(0x0070865C, void* *, g_fettScript);
RE_VAR(0x00708664, void* *, g_animSvc);  // cursor picture table: [2] draw, [5] width, [6] height
RE_VAR(0x00708634, void* *, g_mouseSvc);  // [2] set hot spot

RE_VAR(0x006AE6A4, void *, g_viewPicture);
RE_VAR_DEF(0x006AE6A4, 0x4, void *, g_viewPicture);
#define g_viewScriptA RE_GLOBAL(0x006AE6A8, s32)
#define g_viewScriptB RE_GLOBAL(0x006AE6AC, s32)
#define g_viewScriptC RE_GLOBAL(0x006AE6B0, s32)
#define g_subViewCount RE_GLOBAL(0x006AE6B4, s32)
#define g_subScriptA RE_ARRAY(0x006AE6B8, s32)
#define g_subScriptB RE_ARRAY(0x006AE6E0, s32)
#define g_subScriptC RE_ARRAY(0x006AE708, s32)
#define g_viewDir RE_ARRAY(0x006AEC38, char)
#define g_viewName RE_ARRAY(0x006AED00, char)
#define g_baseDir RE_ARRAY(0x006AE748, char)
#define g_baseName RE_ARRAY(0x006AE810, char)
#define g_trailDir RE_ARRAY(0x006AE850, char)
#define g_trailName RE_ARRAY(0x006AE918, char)
#define g_lineBuf RE_ARRAY(0x006AE960, char)

RE_VAR(0x006AE690, InsaneBitmap *, g_cursorBmp);
RE_VAR_DEF(0x006AE690, 0x4, InsaneBitmap *, g_cursorBmp);
RE_VAR(0x006AE694, void *, g_cursorPic);
RE_VAR_DEF(0x006AE694, 0x4, void *, g_cursorPic);
#define g_cursorCur RE_GLOBAL(0x006AE698, s32)

RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x005A24A0, s32, __cdecl, Crt_Sscanf, (const char *s, const char *fmt, ...));
RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf, (char *dst, const char *fmt, ...));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x004ED304, void, __cdecl, FettObject_ReadObjList, (void *file, void *picture, s32 isSubView));
RE_FUNC(0x004ED828, void, __cdecl, FettObject_WriteObjList, (void *file, s32 a, s32 b));
RE_FUNC(0x004F1214, void, __cdecl, FettApi_ShowAutoHideObjects, (s32 show));
RE_FUNC(0x004EEC5D, void, __cdecl, FettObject_Fn4eec5d, (void));
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_ClearValue, (InsaneBitmap *bm, s32 value));
#if defined(RE_ENHANCEMENTS) || defined(RE_MODERN_RENDERER) || defined(RE_FIXES)
void *option_PatchView(const char *name, void *f, void *io);   // pc/option_pages.c
#endif
s32 __cdecl FettGui_EraseView(void);
s32 __cdecl FettGui_SetCursor(s32 cursor);

typedef void *(__cdecl *OpenFn)(const char *path, const char *mode);
typedef s32(__cdecl *Fn1)(void *a);
typedef s32(__cdecl *GetsFn)(void *file, char *buf, s32 n);
typedef s32(__cdecl *PrintfFn)(void *file, const char *fmt, ...);
typedef s32(__cdecl *ReadScriptFn)(void *file, void *picture);
typedef void(__cdecl *WriteScriptFn)(void *file, s32 script, s32 mode);
typedef void(__cdecl *FreeFn)(s32 script);

// 00507178: shows cursor shape n (negative: redraw the current one). Draws it from the cursor picture
// table into the cursor bitmap, clipped to the bitmap, and puts the hot spot at the centre.
// Returns the previous shape (0 when no cursor bitmap exists).
s32 __cdecl FettGui_SetCursor(s32 cursor)
{
    s32 old = g_cursorCur;
    if (g_cursorPic == 0 || g_cursorBmp == 0)
        return 0;
    if (cursor == g_cursorCur)
        return old;
    if (cursor >= 0)
        g_cursorCur = cursor;
    // the clear colour is 0xff for indexed bitmaps (kind 0) and 0 otherwise: the original's `and cl,1` masks
    // only the low byte, so -1 -> 0xffffff01, + 0xff = 0
    Bitmap_ClearValue(g_cursorBmp, g_cursorBmp->kind != 0 ? 0 : 0xff);
    // the image rect {0, 0, w, h} lives at ebp-0x14..-0x8 in the original; the MOUSE service passes it on
    // to Sprite_SetImage, which reads all four fields (w/h set below, after clipping)
    InsaneRect r = {0, 0, 0, 0};
    u32 w = ((u32(__cdecl *)(void *, s32))g_animSvc[5])(g_cursorPic, g_cursorCur);
    u32 h = ((u32(__cdecl *)(void *, s32))g_animSvc[6])(g_cursorPic, g_cursorCur);
    if (w > (u32)g_cursorBmp->width)
        w = g_cursorBmp->width;
    if (h > (u32)g_cursorBmp->height)
        h = g_cursorBmp->height;
    ((void(__cdecl *)(void *, InsaneBitmap *, InsaneRect *, s32, s32, s32, s32, s32, s32, uintptr_t))g_animSvc[2])(
        g_cursorPic, g_cursorBmp, 0, 0, 0, -1, 0, g_cursorCur, 1, 0);
    r.w = (s32)w;
    r.h = (s32)h;
    ((void(__cdecl *)(void *, InsaneRect *, s32, s32))g_mouseSvc[2])(g_cursorBmp, &r, (s32)w / 2, (s32)h / 2);
    return old;
}
RE_HOOK(0x00507178, FettGui_SetCursor);

// 00506b4f: loads view dir/name. isSubView: loaded from within another view (keeps the current view,
// stores the scripts in the sub view tables). keep: leave the busy cursor alone. -1 if the file is missing.
s32 __cdecl FettView_Load(const char *dir, const char *file, s32 isSubView, s32 keep)
{
    char path[0x108];
    char subName[0x40];
    char subDir[0xc8];
    if (keep == 0)
        FettGui_SetCursor(2);
    if (isSubView == 0) {
        Crt_Strcpy(g_viewDir, dir);
        Crt_Strcpy(g_viewName, file);
    }
    Crt_Sprintf(path, "%s%s", dir, file);
    void *f = ((OpenFn)g_fettFile_slots[0])(path, "rb");
    if (f == 0) {
        Insane_ErrorPrintf("Can't load view %s", path);
        if (keep == 0)
            FettGui_SetCursor(0);
        return -1;
    }
#if defined(RE_ENHANCEMENTS) || defined(RE_MODERN_RENDERER) || defined(RE_FIXES)
    f = option_PatchView(file, f, g_fettFile);
#endif
    if (isSubView == 0)
        FettGui_EraseView();
    // header line (not used), then the base view line
    ((GetsFn)g_fettFile_slots[8])(f, g_lineBuf, 199);
    ((GetsFn)g_fettFile_slots[8])(f, g_lineBuf, 199);
    subDir[0] = 0;
    subName[0] = 0;
    Crt_Sscanf(g_lineBuf, "%s %s", subDir, subName);
    if (subName[0] != 0)
        FettView_Load(subDir, subName, 1, 1);
    if (isSubView == 0) {
        Crt_Strcpy(g_baseDir, subDir);
        Crt_Strcpy(g_baseName, subName);
    }
    FettObject_ReadObjList(f, g_viewPicture, isSubView);
    FettApi_ShowAutoHideObjects(0);
    ReadScriptFn readScript = (ReadScriptFn)((void **)g_fettScript)[5];
    FreeFn freeScript = (FreeFn)((void **)g_fettScript)[2];
    if (isSubView == 0) {
        g_viewScriptA = readScript(f, g_viewPicture);
        g_viewScriptB = readScript(f, g_viewPicture);
        g_viewScriptC = readScript(f, g_viewPicture);
    } else if (g_subViewCount < 10) {
        g_subScriptA[g_subViewCount] = readScript(f, g_viewPicture);
        g_subScriptB[g_subViewCount] = readScript(f, g_viewPicture);
        g_subScriptC[g_subViewCount] = readScript(f, g_viewPicture);
        g_subViewCount++;
    } else {
        // table full: parse the three scripts and drop them
        for (s32 i = 0; i < 3; i++) {
            s32 s = readScript(f, g_viewPicture);
            if (s != 0)
                freeScript(s);
        }
    }
    g_lineBuf[0] = 0;
    ((GetsFn)g_fettFile_slots[8])(f, g_lineBuf, 199);
    subDir[0] = 0;
    subName[0] = 0;
    Crt_Sscanf(g_lineBuf, "%s %s", subDir, subName);
    if (subName[0] != 0)
        FettView_Load(subDir, subName, 1, 1);
    if (isSubView == 0) {
        Crt_Strcpy(g_trailDir, subDir);
        Crt_Strcpy(g_trailName, subName);
    }
    ((Fn1)g_fettFile_slots[1])(f);
    if (keep == 0)
        FettObject_Fn4eec5d();
    if (keep == 0)
        FettGui_SetCursor(0);
    return 0;
}
RE_HOOK(0x00506B4F, FettView_Load);

// 00506f6b: saves the current view to dir/name (remembering them as the current view file).
s32 __cdecl FettView_Save(const char *dir, const char *file)
{
    char path[0x108];
    Crt_Strcpy(g_viewDir, dir);
    Crt_Strcpy(g_viewName, file);
    Crt_Sprintf(path, "%s%s", dir, file);
    void *f = ((OpenFn)g_fettFile_slots[0])(path, "wb");
    if (f == 0)
        return -1;
    PrintfFn fprintf_ = (PrintfFn)g_fettFile_slots[10];
    WriteScriptFn writeScript = (WriteScriptFn)((void **)g_fettScript)[6];
    fprintf_(f, "SWEETVIEW\t1\t0\n");
    fprintf_(f, "%s %s \n", g_baseDir, g_baseName);
    FettGui_SetCursor(2);
    FettObject_WriteObjList(f, 1, 1);
    FettGui_SetCursor(0);
    writeScript(f, g_viewScriptA, 3);
    writeScript(f, g_viewScriptB, 3);
    writeScript(f, g_viewScriptC, 3);
    fprintf_(f, "%s %s \n", g_trailDir, g_trailName);
    ((Fn1)g_fettFile_slots[1])(f);
    return 0;
}
RE_HOOK(0x00506F6B, FettView_Save);
