// Fett/source/fett_gui.c: the shell's dialogs and settings (FettGui_*): startup of the file mask tables,
// settings, object and view load/save entry points.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The dialogs run through the GUI service (0x708640) slot 29 (Dlg_Slot29): (parent, title, path
// buffer, name buffer, mask table, path buffer, name buffer), 0 on OK. The patterns of g_maskCursors
// and g_maskFonts are 20 byte strings at 0x6ae500.
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "Fett/source/file_masks.h"
RE_VAR(0x006AE6A4, void *, g_viewPicture);

#define g_guiSlots RE_VIEW(void* *, g_fettGui)   // GUI service table
RE_VAR(0x00708660, void* *, g_fileDb);  // [0] load text file (&text, &size, path) 0 ok, [1] free(&text)
RE_VAR_DEF(0x00708660, 0x4, void* *, g_fileDb);
RE_VAR(0x0070865C, void* *, g_fettScript);  // SCRIPT: [1] compile, [2] free, [9] run, [10] clear, [12] set globals
RE_VAR_DEF(0x0070865C, 0x4, void* *, g_fettScript);
RE_VAR(0x00708624, void* *, g_readSvc);  // [0] string by id
RE_VAR(0x006AE690, InsaneBitmap *, g_cursorBmp);
RE_VAR(0x006AE694, void *, g_cursorPic);
RE_VAR(0x006AE730, void *, g_scriptsWin);
RE_VAR_DEF(0x006AE730, 0x4, void *, g_scriptsWin);
RE_VAR(0x006AE734, void *, g_fontsWin);
RE_VAR(0x00708608, void* *, g_fettShell);
RE_VAR(0x0070860C, void* *, g_bitmapSvc);
RE_VAR(0x00708634, void* *, g_mouseSvc);
RE_VAR(0x00708664, void* *, g_animSvc);
RE_VAR(0x00708630, void **, g_pictSvc);  // [1] create, [2] destroy (cursor/picture table)
RE_VAR_DEF(0x00708630, 0x4, void **, g_pictSvc);

RE_VAR(0x00619D70, FettFileMasks, g_maskDefault);
RE_VAR(0x00619DC8, FettFileMasks, g_maskScripts);
RE_VAR(0x00619E20, FettFileMasks, g_maskViews);
RE_VAR(0x00619E78, FettFileMasks, g_maskObjects);
RE_VAR(0x00619ED0, FettFileMasks, g_maskCursors);
RE_VAR(0x00619F28, FettFileMasks, g_maskFonts);
RE_VAR(0x00619F80, FettFileMasks, g_maskIndex);
#define g_maskBuf RE_ARRAY(0x006AE500, char)
#define g_settingsPath RE_ARRAY(0x006AEB30, char)
#define g_settingsName RE_ARRAY(0x006AEBF8, char)
#define g_objectPath RE_ARRAY(0x006AED40, char)
#define g_objectName RE_ARRAY(0x006AEE08, char)

void __cdecl wor_CursorFree(void);
s32 __cdecl wor_FontFree(s32 all);
RE_FUNC(0x00507A46, s32, __cdecl, FettGui_ReadSettingsFile, (const char *dir, const char *name));
RE_FUNC(0x00507CB1, s32, __cdecl, FettGui_WriteSettingsFile, (const char *dir, const char *name));
RE_FUNC(0x00507EC5, s32, __cdecl, FettGui_ReadObjectsFile, (const char *dir, const char *name));
RE_FUNC(0x00507F5F, s32, __cdecl, FettGui_WriteObjectsFile, (const char *dir, const char *name));
RE_FUNC(0x004EC9B8, void, __cdecl, FettObject_DestroyAll, (void));

typedef s32(__cdecl * FileDlgFn)(void *parent, const char *title, char *path, char *name, void *masks,
                                 char *path2, char *name2);
static inline s32 FettGui_FileDialog(const char *title, char *path, char *name, FettFileMasks *masks)
{
    return ((FileDlgFn)g_guiSlots[0x74 / 4])(0, title, path, name, masks, path, name);
}

// 00505fa0: builds the file mask strings "*<string 100+i>" from the string table (stopping at the
// first missing one), ends the list with "*.*", and clears the global state block at 0x6ae690.
s32 __cdecl FettGui_Startup(void)
{
    s32 i;
    for (i = 0; i < 0x13; i++) {
        const char *s = ((const char *(__cdecl *)(s32))g_readSvc[0])(i + 0x64);
        if (s == 0 || s[0] == 0)
            break;
        sprintf(g_maskBuf + i * 0x14, "*%s", s);
        g_maskFonts.patterns[i] = g_maskBuf + i * 0x14;
        g_maskCursors.patterns[i] = g_maskBuf + i * 0x14;
    }
    g_maskCursors.patterns[i] = g_maskBuf + i * 0x14;
    g_maskFonts.patterns[i] = g_maskBuf + i * 0x14;
    char *last = g_maskBuf + i * 0x14;
    i++;
    strcpy(last, "*.*");
    g_maskFonts.selected = i - 1;
    g_maskFonts.count = i;
    g_maskCursors.selected = i - 1;
    g_maskCursors.count = i;
    // one memset of 0x2cc bytes in the original
    g_cursorBmp = NULL;
    g_cursorPic = NULL;
    memset((void *)RE_ADDR(0x006AE698), 0, 0xc);
    memset((void *)RE_ADDR(0x006AE6A8), 0, 0x88);
    g_scriptsWin = NULL;
    g_fontsWin = NULL;
    memset((void *)RE_ADDR(0x006AE738), 0, 0x224);
    g_viewPicture = (void *)(intptr_t)((s32(__cdecl *)(s32))g_pictSvc[1])(0);
    RE_GLOBAL(0x006AE6A8, s32) = 0;
    RE_GLOBAL(0x006AE6AC, s32) = 0;
    RE_GLOBAL(0x006AE6B0, s32) = 0;
    g_fontsWin = NULL;
    g_scriptsWin = NULL;
    RE_GLOBAL(0x006AE738, s32) = 0;
    RE_GLOBAL(0x006AE73C, s32) = 0;
    RE_GLOBAL(0x006AE740, s32) = 0x64;
    RE_GLOBAL(0x006AE744, s32) = 0x64;
    RE_GLOBAL(0x006AE6B4, s32) = 0;
    RE_GLOBAL(0x006AE958, s32) = 0;
    return 0;
}
RE_HOOK(0x00505FA0, FettGui_Startup);

// 00506146: shutdown: frees the cursors and fonts, the picture table, and the two GUI windows.
void __cdecl FettGui_Shutdown(void)
{
    wor_CursorFree();
    wor_FontFree(1);
    ((void(__cdecl *)(s32))g_pictSvc[2])((s32)(intptr_t)g_viewPicture);
    RE_GLOBAL(0x006AE6A8, s32) = 0;
    RE_GLOBAL(0x006AE6AC, s32) = 0;
    RE_GLOBAL(0x006AE6B0, s32) = 0;
    if (g_fontsWin != NULL)
        ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])((void *)&g_fontsWin);
    if (g_scriptsWin != NULL)
        ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])((void *)&g_scriptsWin);
}
RE_HOOK(0x00506146, FettGui_Shutdown);

// 005061bd: loads dir + name as a script, compiles it as "Global Init Script" and runs it once with an
// empty (0x1c byte) argument block, then frees it.
s32 __cdecl FettGui_RunStartupScript(const char *dir, const char *name)
{
    char path[0x110];
    char *text;
    s32 size;
    sprintf(path, "%s%s", dir, name);
    if (((s32(__cdecl *)(char **, s32 *, const char *))g_fileDb[0])(&text, &size, path) == 0) {
        s32 script = ((s32(__cdecl *)(char *, s32, const char *, s32, s32))g_fettScript[1])(text, 0, "Global Init Script", size, 0);
        if (script != 0) {
            u8 args[0x1c];
            memset(args, 0, sizeof args);
            ((void(__cdecl *)(s32, s32))g_fettScript[9])(script, 0);
            ((void(__cdecl *)(void *, s32))g_fettScript[12])(args, 0);
            ((void(__cdecl *)(s32))g_fettScript[2])(script);
        }
        ((void(__cdecl *)(char **))g_fileDb[1])(&text);
    }
    return 0;
}
RE_HOOK(0x005061BD, FettGui_RunStartupScript);

// 00506282: reads settings from dir/name, asking with the "Load Settings" dialog when either is missing.
// -1 when the dialog is cancelled.
s32 __cdecl FettGui_LoadSettings(const char *dir, const char *name)
{
    if (dir != 0 && name != 0)
        return FettGui_ReadSettingsFile(dir, name);
    if (FettGui_FileDialog("^f02Load Settings...", g_settingsPath, g_settingsName, &g_maskDefault) == 0)
        return FettGui_ReadSettingsFile(g_settingsPath, g_settingsName);
    return -1;
}
RE_HOOK(0x00506282, FettGui_LoadSettings);

// 005062ec: always asks with the "Save Settings" dialog; -1 when cancelled.
s32 __cdecl FettGui_SaveSettings(void)
{
    if (FettGui_FileDialog("^f02Save Settings...", g_settingsPath, g_settingsName, &g_maskDefault) == 0)
        return FettGui_WriteSettingsFile(g_settingsPath, g_settingsName);
    return -1;
}
RE_HOOK(0x005062EC, FettGui_SaveSettings);

// 00506337: loads an object file, asking with the "Load Object" dialog when dir or name is missing.
s32 __cdecl FettGui_LoadObjects(const char *dir, const char *name)
{
    if (dir == 0 || name == 0) {
        if (FettGui_FileDialog("^f02Load Object...", g_objectPath, g_objectName, &g_maskObjects) != 0)
            return -1;
    }
    if (dir != 0 && name != 0)
        return FettGui_ReadObjectsFile(dir, name);
    return FettGui_ReadObjectsFile(g_objectPath, g_objectName);
}
RE_HOOK(0x00506337, FettGui_LoadObjects);

// 005063ac: the same for saving the selected objects.
s32 __cdecl FettGui_SaveSelectedObjects(const char *dir, const char *name)
{
    if (dir == 0 || name == 0) {
        if (FettGui_FileDialog("^f02Save Selected Objects...", g_objectPath, g_objectName, &g_maskObjects) != 0)
            return -1;
    }
    if (dir != 0 && name != 0)
        return FettGui_WriteObjectsFile(dir, name);
    return FettGui_WriteObjectsFile(g_objectPath, g_objectName);
}
RE_HOOK(0x005063AC, FettGui_SaveSelectedObjects);

// 00506421: erases the current view: drops all objects, the picture, the three view scripts and the
// per-object script slots.
s32 __cdecl FettGui_EraseView(void)
{
    ((void(__cdecl *)(s32))g_fettScript[0x28 / 4])(-1);
    if (g_viewPicture != 0)
        ((void(__cdecl *)(s32))g_pictSvc[2])((s32)(intptr_t)g_viewPicture);
    g_viewPicture = (void *)(intptr_t)((s32(__cdecl *)(s32))g_pictSvc[1])(0);
    RE_ARRAY(0x006AE748, u8)[0] = 0;
    RE_ARRAY(0x006AE810, u8)[0] = 0;
    RE_ARRAY(0x006AE850, u8)[0] = 0;
    RE_ARRAY(0x006AE918, u8)[0] = 0;
    FettObject_DestroyAll();
    void (*freeScript)(s32) = (void (*)(s32))g_fettScript[2];
    if (RE_GLOBAL(0x006AE6A8, s32) != 0)
        freeScript(RE_GLOBAL(0x006AE6A8, s32));
    if (RE_GLOBAL(0x006AE6AC, s32) != 0)
        freeScript(RE_GLOBAL(0x006AE6AC, s32));
    if (RE_GLOBAL(0x006AE6B0, s32) != 0)
        freeScript(RE_GLOBAL(0x006AE6B0, s32));
    RE_GLOBAL(0x006AE6A8, s32) = 0;
    RE_GLOBAL(0x006AE6AC, s32) = 0;
    RE_GLOBAL(0x006AE6B0, s32) = 0;
    for (s32 i = 0; i < RE_GLOBAL(0x006AE6B4, s32); i++) {
        s32 *a = RE_ARRAY(0x006AE6B8, s32), *b = RE_ARRAY(0x006AE6E0, s32), *c = RE_ARRAY(0x006AE708, s32);
        if (a[i] != 0)
            freeScript(a[i]);
        if (b[i] != 0)
            freeScript(b[i]);
        if (c[i] != 0)
            freeScript(c[i]);
        a[i] = 0;
        b[i] = 0;
        c[i] = 0;
    }
    RE_GLOBAL(0x006AE6B4, s32) = 0;
    return 0;
}
RE_HOOK(0x00506421, FettGui_EraseView);

// ---- view dialogs --------------------------------------------------------------------------------
#define g_viewDir RE_ARRAY(0x006AEC38, char)
#define g_viewName RE_ARRAY(0x006AED00, char)

RE_FUNC(0x004EBDCA, s32, __cdecl, Fett_GotoView, (const char *viewFile, const char *target, u32 flags));
RE_FUNC(0x004EAC82, s32, __cdecl, Fett_RunFrame_re, (u32 flags));
RE_FUNC(0x00506B4F, s32, __cdecl, FettView_Load_re, (const char *dir, const char *file, s32 isSubView, s32 keep));
RE_FUNC(0x00506F6B, s32, __cdecl, FettView_Save_re, (const char *dir, const char *file));
RE_FUNC(0x005A2D60, s32, __cdecl, Crt_Clock, (void));
RE_FUNC(0x0059EFB0, s32, __cdecl, Crt_Stricmp_re, (const char *a, const char *b));
RE_FUNC(0x00587A50, void, __cdecl, Gsys_LogPrintf, (const char *fmt, ...));
RE_FUNC(0x005087AE, s32, __cdecl, FettGui_EditScriptFile, (const char *dir, const char *name));
RE_FUNC(0x0050849C, void, __cdecl, FettGui_EditScript, (void *slot, void *picture, const char *name, const char *title));

// 005065bc: asks for a view with the "Load View" dialog and queues the change. Always returns -1.
s32 __cdecl FettGui_LoadViewDialog(void)
{
    if (FettGui_FileDialog("^f02Load View...", g_viewDir, g_viewName, &g_maskViews) == 0)
        Fett_GotoView(g_viewDir, g_viewName, 0);
    return -1;
}
RE_HOOK(0x005065BC, FettGui_LoadViewDialog);

// 00506620: loads view dir/file (FettView_Load), timing it. Unless the "scripts disabled" window is
// up it first runs the view's exit script (code 0x67) and the per object ones, one frame at a time
// until each reports done (-1 when a frame asks to quit), and after a successful load runs the
// enter scripts (code 0x65). Returns the load result.
s32 __cdecl FettView_ApplyPending(const char *dir, const char *file)
{
    void **script = g_fettScript;
    typedef void(__cdecl * RunFn)(s32, s32);
    typedef s32(__cdecl * Busy)(s32);
    s32 r = 0;
    s32 *exitScripts = RE_ARRAY(0x006AE708, s32);
    s32 *enterScripts = RE_ARRAY(0x006AE6B8, s32);
    if (g_scriptsWin == 0) {
        if (RE_GLOBAL(0x006AE6B0, s32) != 0) {
            do {
                ((RunFn)script[9])(RE_GLOBAL(0x006AE6B0, s32), 0x67);
                if (Fett_RunFrame_re(1) != 0)
                    return -1;
            } while (((Busy)script[0x2c / 4])(0x67) != 0);
        }
        for (s32 i = 0; i < RE_GLOBAL(0x006AE6B4, s32); i++) {
            if (exitScripts[i] != 0) {
                do {
                    ((RunFn)script[9])(exitScripts[i], 0x67);
                    if (Fett_RunFrame_re(1) != 0)
                        return -1;
                } while (((Busy)script[0x2c / 4])(0x67) != 0);
            }
        }
    }
    s32 t0 = Crt_Clock();
    r = FettView_Load_re(dir, file, 0, 0);
    if (r != 0)
        return r;
    s32 t1 = Crt_Clock();
    Gsys_LogPrintf("Time to load %s: %1.3f\n", file, (double)(t1 - t0) / 1000.0);
    ((void(__cdecl *)(void))g_mouseSvc[3])();
    if (g_scriptsWin == 0) {
        for (s32 i = 0; i < RE_GLOBAL(0x006AE6B4, s32); i++) {
            if (enterScripts[i] != 0)
                ((RunFn)script[9])(enterScripts[i], 0x65);
        }
        if (RE_GLOBAL(0x006AE6A8, s32) != 0)
            ((RunFn)script[9])(RE_GLOBAL(0x006AE6A8, s32), 0x65);
    }
    Fett_RunFrame_re(1);
    return r;
}
RE_HOOK(0x00506620, FettView_ApplyPending);

// 005067ca: asks for a file name with the "Save View" dialog; when it names the current view (or any
// existing one that the user must confirm) saves it. -1 when cancelled.
s32 __cdecl FettGui_SaveViewDialog(void)
{
    char oldDir[0xc8];
    char oldName[0x40];
    strcpy(oldDir, g_viewDir);
    strcpy(oldName, g_viewName);
    if (FettGui_FileDialog("^f02Save View...", g_viewDir, g_viewName, &g_maskViews) != 0)
        return -1;
    if (Crt_Stricmp_re(oldDir, g_viewDir) != 0 || Crt_Stricmp_re(oldName, g_viewName) != 0) {
        typedef s32(__cdecl * MsgFn)(void *parent, const char *title, const char *yes, const char *no, const char *third,
                                     s32 key1, s32 key2, s32 key3, const char *text);
        if (((MsgFn)g_guiSlots[0x80 / 4])(0, "^f02System Request", "^f01Yes", "^f01No", 0, 0x79, 0x6e, 0,
                                          "^f01Overwrite existing file?") != 0)
            return -1;
    }
    return FettView_Save_re(g_viewDir, g_viewName);
}
RE_HOOK(0x005067CA, FettGui_SaveViewDialog);

// 005068a1: waits until no view load is in progress (0x6ae958), then runs the view loop script
// (code 0x66) and the per object loop scripts, unless a script is still busy or the "scripts disabled"
// window is up.
void __cdecl FettView_RunLoopScripts(void)
{
    typedef void(__cdecl * RunFn)(s32, s32);
    while (RE_GLOBAL(0x006AE958, s32) != 0)
        ((void(__cdecl *)(s32))g_fettShell[5])(0x9b5c);
    if (((s32(__cdecl *)(s32))g_fettScript[0x2c / 4])(0x66) == 0 && g_scriptsWin == 0) {
        if (RE_GLOBAL(0x006AE6AC, s32) != 0)
            ((RunFn)g_fettScript[9])(RE_GLOBAL(0x006AE6AC, s32), 0x66);
        s32 *loop = RE_ARRAY(0x006AE6E0, s32);
        for (s32 i = 0; i < RE_GLOBAL(0x006AE6B4, s32); i++) {
            if (loop[i] != 0)
                ((RunFn)g_fettScript[9])(loop[i], 0x66);
        }
    }
}
RE_HOOK(0x005068A1, FettView_RunLoopScripts);

// 005069e6: window proc of the "Scripts Disabled" window: closing it (message 5, code 0x1e) destroys it.
s32 __cdecl FettGui_ScriptsDisabledProc(void *win, s32 msg, s32 code)
{
    if (msg == 5 && code == 0x1e)
        ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&g_scriptsWin);
    return 0;
}
RE_HOOK(0x005069E6, FettGui_ScriptsDisabledProc);

// 00506940: shows (show != 0) or removes (0) the "Scripts Disabled" window; 2 toggles it.
void __cdecl FettGui_ShowScriptsDisabled(s32 show)
{
    if (show == 2)
        show = g_scriptsWin == 0;
    if (show != 0) {
        typedef s32(__cdecl * CreateFn)(void **out, s32 a, void *parent, s32 x, s32 y, s32 w, s32 h, void *proc,
                                        intptr_t cookie, u32 flags, void *colors, void *bitmap, const char *title);
        if (g_scriptsWin == 0)
            ((CreateFn)g_guiSlots[0x44 / 4])(&g_scriptsWin, 1, 0, 0x14, 0x14, 0x96, 0x14, (void *)FettGui_ScriptsDisabledProc,
                                             0, 0x90000, 0, 0, "^f02Scripts Disabled");
        ((void(__cdecl *)(void *, s32, s32))g_guiSlots[0x3c / 4])(g_scriptsWin, 0, 0);
        ((void(__cdecl *)(void *, s32, s32))g_guiSlots[0x40 / 4])(g_scriptsWin, 0, 0);
    } else if (g_scriptsWin != 0) {
        ((void(__cdecl *)(void *))g_guiSlots[0x1c / 4])(&g_scriptsWin);
    }
}
RE_HOOK(0x00506940, FettGui_ShowScriptsDisabled);

// 00506a15: view script menu: 0 enter, 1 exit, 2 loop code, 3 an arbitrary script file.
void __cdecl FettGui_EditScriptMenu(s32 which)
{
    void *pic = g_viewPicture;
    switch (which) {
    case 0: FettGui_EditScript((void *)RE_ADDR(0x006AE6A8), pic, "View Enter", "^f02Edit Enter Code"); break;
    case 1: FettGui_EditScript((void *)RE_ADDR(0x006AE6B0), pic, "View Exit", "^f02Edit Exit Code"); break;
    case 2: FettGui_EditScript((void *)RE_ADDR(0x006AE6AC), pic, "View Loop", "^f02Edit Loop Code"); break;
    case 3:
        if (FettGui_FileDialog("^f02Edit Script File...", RE_ARRAY(0x006AEA28, char), RE_ARRAY(0x006AEAF0, char),
                               &g_maskScripts) == 0)
            FettGui_EditScriptFile(RE_ARRAY(0x006AEA28, char), RE_ARRAY(0x006AEAF0, char));
        break;
    default: break;
    }
}
RE_HOOK(0x00506A15, FettGui_EditScriptMenu);

// 00506aeb: asks for the overlay (nonzero) or underlay template file name.
s32 __cdecl FettGui_SetTemplateDialog(s32 overlay)
{
    if (overlay != 0)
        return FettGui_FileDialog("^f02Set Overlay Template...", RE_ARRAY(0x006AE850, char), RE_ARRAY(0x006AE918, char), &g_maskViews);
    return FettGui_FileDialog("^f02Set Underlay Template...", RE_ARRAY(0x006AE748, char), RE_ARRAY(0x006AE810, char), &g_maskViews);
}
RE_HOOK(0x00506AEB, FettGui_SetTemplateDialog);

// ---- cursor, font and index entry points ---------------------------------------------------------
RE_FUNC(0x00507FEF, s32, __cdecl, FettGui_ReadCursorFile, (const char *dir, const char *name));
RE_FUNC(0x005080B6, s32, __cdecl, FettGui_ReadFontFile, (const char *dir, const char *name));
RE_FUNC(0x0050818E, s32, __cdecl, FettGui_ReadIndexFile, (const char *dir, const char *name));
RE_FUNC(0x004F19AB, s32, __cdecl, FettLink_FreeAll_re, (void));

#define g_cursorPath RE_ARRAY(0x006AEE48, char)
#define g_cursorName RE_ARRAY(0x006AEF10, char)
#define g_indexPath RE_ARRAY(0x006B03F0, char)
#define g_indexName RE_ARRAY(0x006B04B8, char)

// 005070cc: loads a cursor file (dir/name), asking with the "Load Cursor" dialog when one is missing.
s32 __cdecl wor_CursorLoad(const char *dir, const char *name)
{
    if (name != 0 && dir != 0)
        return FettGui_ReadCursorFile(dir, name);
    if (FettGui_FileDialog("^f02Load Cursor...", g_cursorPath, g_cursorName, &g_maskCursors) == 0)
        return FettGui_ReadCursorFile(g_cursorPath, g_cursorName);
    return -1;
}
RE_HOOK(0x005070CC, wor_CursorLoad);

// 00507136: forgets the current cursor: frees the cursor table entry and the cursor bitmap.
void __cdecl wor_CursorFree(void)
{
    RE_GLOBAL(0x006AE69C, s32) = 0;
    if (g_cursorPic != NULL)
        ((void(__cdecl *)(void *))g_animSvc[1])((void *)&g_cursorPic);
    if (g_cursorBmp != NULL)
        ((void(__cdecl *)(void *))g_bitmapSvc[2])((void *)&g_cursorBmp);
}
RE_HOOK(0x00507136, wor_CursorFree);

// 005072bd: loads a font file into the next font slot, asking with the "Load Font" dialog when needed.
// Slot n keeps its directory at 0x6aef50 + n * 0xc8 and its file name at 0x6af720 + n * 0x40.
s32 __cdecl wor_FontLoad(const char *dir, const char *name)
{
    if (name != 0 && dir != 0)
        return FettGui_ReadFontFile(dir, name);
    s32 n = RE_GLOBAL(0x006AE6A0, s32);
    char *slotDir = RE_ARRAY(0x006AEF50, char) + n * 0xc8;
    char *slotName = RE_ARRAY(0x006AF720, char) + n * 0x40;
    if (FettGui_FileDialog("^f02Load Font...", slotDir, slotName, &g_maskFonts) == 0)
        return FettGui_ReadFontFile(slotDir, slotName);
    return -1;
}
RE_HOOK(0x005072BD, wor_FontLoad);

// 005076d1: asks for an index file with the "Load Index" dialog and reads it; -1 when cancelled.
s32 __cdecl FettGui_LoadIndexDialog(void)
{
    if (FettGui_FileDialog("^f02Load Index...", g_indexPath, g_indexName, &g_maskIndex) == 0)
        return FettGui_ReadIndexFile(g_indexPath, g_indexName);
    return -1;
}
RE_HOOK(0x005076D1, FettGui_LoadIndexDialog);

// 0050771c: resets the index file names to their defaults (0x6b0500 / 0x6b0504) and frees the links.
s32 __cdecl FettGui_ResetIndex(void)
{
    strcpy(g_indexPath, (const char *)RE_ADDR(0x006B0500));
    strcpy(g_indexName, (const char *)RE_ADDR(0x006B0504));
    return FettLink_FreeAll_re();
}
RE_HOOK(0x0050771C, FettGui_ResetIndex);

// 0050774a: re-reads the current index when its script file checks out; -1 otherwise.
s32 __cdecl FettGui_ReloadIndex(void)
{
    if (FettGui_EditScriptFile(g_indexPath, g_indexName) == 0)
        return FettGui_ReadIndexFile(g_indexPath, g_indexName);
    return -1;
}
RE_HOOK(0x0050774A, FettGui_ReloadIndex);

RE_VAR_DATA(0x00619D70, 0x58, FettFileMasks, g_maskDefault,
{
    0, 2, {"*.set", "*.*"},
});

RE_VAR_DATA(0x00619DC8, 0x58, FettFileMasks, g_maskScripts,
{
    0, 4, {"*.s", "*.c", "*.h", "*.*"},
});

RE_VAR_DATA(0x00619E20, 0x58, FettFileMasks, g_maskViews,
{
    0, 2, {"*.slb", "*.*"},
});

RE_VAR_DATA(0x00619E78, 0x58, FettFileMasks, g_maskObjects,
{
    0, 2, {"*.sob", "*.*"},
});

RE_VAR_DATA(0x00619ED0, 0x58, FettFileMasks, g_maskCursors,
{
    7, 1, {""},
});

RE_VAR_DATA(0x00619F28, 0x58, FettFileMasks, g_maskFonts,
{
    4, 1, {""},
});

RE_VAR_DATA(0x00619F80, 0x58, FettFileMasks, g_maskIndex,
{
    0, 2, {"*.idx", "*.*"},
});
