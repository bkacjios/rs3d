// Fett/source/?fett_frame.c (file name guessed): Fett_Begin, Fett_RunFrame, Fett_Tick, the shell
// frame driver. See docs/fett.md section 4.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include <string.h>

#include "re/hook.h"
#include "Fett/source/fett.h"

#define g_fettQuit RE_GLOBAL(0x00658DF8, s32)
#define g_fettEditor RE_GLOBAL(0x00658DF4, s32)   // 1 when the loaded view has no objects (editor mode)
#define g_fettNoObjUpdate RE_GLOBAL(0x00658DFC, s32)
#define g_fettSkipObjects RE_GLOBAL(0x00658E04, s32)
#define g_fettScreenBitmap RE_GLOBAL(0x00658E08, InsaneBitmap *)
#define g_fettUpdRect RE_GLOBAL(0x00658E0C, InsaneRect)   // pending update rectangle (gra_RefreshRect)
#define g_fettFrameCounter RE_GLOBAL(0x00658E1C, s32)
#define g_fettFrameTicks RE_GLOBAL(0x00658E20, s32)   // animation clock, 1/100000 s
#define g_fettTickRemainder RE_GLOBAL(0x00658E24, s32)
#define g_fettLastPit RE_GLOBAL(0x00658E28, u32)
#define g_fettMouseX RE_GLOBAL(0x00658E2C, s32)
#define g_fettMouseY RE_GLOBAL(0x00658E30, s32)
#define g_fettMouseWheel RE_GLOBAL(0x00658E34, s32)
#define g_fettMouseButtons RE_GLOBAL(0x00658E38, s32)
#define g_fettMousePrevButtons RE_GLOBAL(0x00658E3C, s32)
#define g_fettKey RE_GLOBAL(0x00658E40, s32)
#define g_fettScanCode RE_GLOBAL(0x00658E44, s32)
#define g_fettJoy RE_ARRAY(0x00658E48, s32)
#define g_pendingView RE_GLOBAL(0x00658E6C, const char *)
#define g_pendingTarget RE_GLOBAL(0x00658E70, const char *)
#define g_pendingFlags RE_GLOBAL(0x00658E74, u32)
#define g_fettFirstTick RE_GLOBAL(0x00708600, s32)   // set until Fett_Begin has run the first tick
#define g_fettShell RE_GLOBAL(0x00708608, void **)  // TIMER service: slot 6 (+0x18) returns the PIT counter
#define g_fettMouseSvc RE_GLOBAL(0x00708634, void **)   // MOUSE service: slot 6 (+0x18) polls x, y, buttons
#define g_fettKeySvc RE_GLOBAL(0x0070864C, void **)     // KEYBOARD service: slot 0 returns the next key
#define g_fettScript RE_GLOBAL(0x0070865C, void **)     // SCRIPT service

RE_FUNC(0x005068A1, void, __cdecl, FettGui_Fn5068a1, (void));
RE_FUNC(0x0050845F, void, __cdecl, FettGui_Fn50845f, (s32 editor));
RE_FUNC(0x004EDB86, s32, __cdecl, FettObject_Count, (void));
RE_FUNC(0x0050327E, s32, __cdecl, FettDirty_GetCount, (void));
RE_FUNC(0x00503288, InsaneRect *, __cdecl, FettDirty_Get, (s32 index));
RE_FUNC(0x00502F94, void, __cdecl, FettDirty_Flush, (void));
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add, (InsaneRect * r));
RE_FUNC(0x004E9F82, void, __cdecl, MouseMod_GetWheel, (s32 * z, u32 mask));
RE_FUNC(0x004E8885, s32, __cdecl, JoyMod_GetFullState9,
        (s32 * x, s32 *y, s32 *z, s32 *rx, s32 *ry, s32 *rz, s32 *pov, s32 *buttons, s32 extra));
RE_FUNC(0x004E8D47, s32, __cdecl, KbdMod_GetScanCode, (s32 consume));
RE_FUNC(0x004EB20C, void, __cdecl, Fett_ReportErrors, (const char *text));
void __cdecl FettObject_DrawAll(InsaneBitmap *dst, s32 unused, s32 ticks, s32 editorMode);
RE_FUNC(0x004F28E8, void, __cdecl, Fett_DebugOverlay, (void));
RE_FUNC(0x00506620, void, __cdecl, FettView_ApplyPending, (const char *viewFile, const char *target));

// 004eac08: before the first tick, resets the GUI; afterwards, if the first-tick flag is set,
// switches to editor mode when the loaded view has no objects. Returns the quit flag (1 = quit).
s32 __cdecl Fett_Begin(void)
{
    if (g_fettQuit != 0)
        return 1;
    FettGui_Fn5068a1();
    Fett_Tick(0);
    if (g_fettFirstTick != 0) {
        g_fettEditor = FettObject_Count() == 0;
        FettGui_Fn50845f(g_fettEditor);
        g_fettFirstTick = 0;
    }
    return 0;
}
RE_HOOK(0x004EAC08, Fett_Begin);

// Context handed to SCRIPT slot 12 (+0x30) each frame.
typedef struct FettFrameCtx {
    InsaneBitmap *screen;
    s32 zero;
    s32 frame;
    s32 one;
    s32 mouseX;
    s32 mouseY;
    s32 buttons;
} FettFrameCtx;

// 004eac82: one shell frame.
s32 __cdecl Fett_RunFrame(u32 flags)
{
    typedef void(__cdecl * Fn1)(s32);
    typedef void(__cdecl * Fn2)(FettFrameCtx *, s32);
    typedef void(__cdecl * MouseFn)(s32 *, s32 *, s32 *, s32);
    typedef s32(__cdecl * KeyFn)(s32);
    typedef u32(__cdecl * TimeFn)(void);

    if (g_fettQuit != 0)
        ((Fn1)g_fettScript[0x28 / 4])(-1);
    FettFrameCtx ctx;
    ctx.screen = g_fettScreenBitmap;
    ctx.zero = 0;
    g_fettFrameCounter++;
    ctx.one = 1;
    ctx.frame = g_fettFrameCounter;
    ctx.mouseX = g_fettMouseX;
    ctx.mouseY = g_fettMouseY;
    ctx.buttons = g_fettMouseButtons;
#ifdef RE_FIXES
    // What the script marks dirty here (a dialog it hides: the quit question's "No") was updated on the screen and then
    // flushed, never drawn: the screen kept the dialog. Those rectangles are marked again after the flush, for the draw.
    InsaneRect before[16], added[16];
    s32 nBefore = FettDirty_GetCount(), nAdded = 0;
    for (s32 i = 0; i < nBefore && i < 16; i++)
        before[i] = *FettDirty_Get(i);
#endif
    ((Fn2)g_fettScript[0x30 / 4])(&ctx, 0);
#ifdef RE_FIXES
    for (s32 i = 0, n = FettDirty_GetCount(); i < n && nAdded < 16; i++) {
        const InsaneRect *r = FettDirty_Get(i);
        s32 known = 0;
        for (s32 j = 0; j < nBefore && j < 16 && !known; j++)
            known = memcmp(r, &before[j], sizeof *r) == 0;
        if (!known)
            added[nAdded++] = *r;
    }
#endif
    if (g_fettSkipObjects != 0) {
        g_fettGui->WinUpdate(0, 0, 0);
        g_fettSkipObjects--;
    } else {
        s32 n = FettDirty_GetCount();
        for (s32 i = 0; i < n; i++)
            g_fettGui->WinUpdate(0, FettDirty_Get(i), 0);
    }
    FettDirty_Flush();
#ifdef RE_FIXES
    for (s32 i = 0; i < nAdded; i++)
        FettDirty_Add(&added[i]);
#endif
    if (g_fettUpdRect.w > 0 && g_fettUpdRect.h > 0) {
        FettDirty_Add(&g_fettUpdRect);
        g_fettUpdRect.w = 0;
    }
    g_fettMousePrevButtons = g_fettMouseButtons;
    ((MouseFn)g_fettMouseSvc[0x18 / 4])(&g_fettMouseX, &g_fettMouseY, &g_fettMouseButtons, 0);
    MouseMod_GetWheel(&g_fettMouseWheel, 0);
    JoyMod_GetFullState9(&g_fettJoy[0], &g_fettJoy[1], &g_fettJoy[2], &g_fettJoy[3], &g_fettJoy[4], &g_fettJoy[5],
                         &g_fettJoy[6], &g_fettJoy[7], 0);
    g_fettKey = ((KeyFn)g_fettKeySvc[0])(0);
    g_fettScanCode = KbdMod_GetScanCode(1);
    if ((flags & 1) == 0) {
        g_fettKey = g_fettGui->PostEvent(g_fettMouseX, g_fettMouseY, g_fettMouseButtons, g_fettKey);
    } else {
        s32 saved = g_fettNoObjUpdate;
        g_fettNoObjUpdate = 1;
        g_fettKey = g_fettGui->PostEvent(g_fettMouseX, g_fettMouseY, g_fettMouseButtons, g_fettKey);
        g_fettNoObjUpdate = saved;
    }
    Fett_ReportErrors(0);
    u32 now = ((TimeFn)g_fettShell[0x18 / 4])();
    if (g_fettFrameCounter > 1) {
        // PIT counts (1193180 Hz) to 1/100000 s: ticks * 1000 / 0x1234dc (1193180), remainder carried.
        s32 acc = (s32)(now - g_fettLastPit) * 1000 + g_fettTickRemainder;
        g_fettFrameTicks += acc / 0x1234dc;
        g_fettTickRemainder = acc % 0x1234dc;
    }
    g_fettLastPit = now;
    FettObject_DrawAll(g_fettScreenBitmap, 0, g_fettFrameTicks, g_fettEditor);
    Fett_DebugOverlay();
    return g_fettQuit;
}
RE_HOOK(0x004EAC82, Fett_RunFrame);

// 004eb0ac: runs a frame, then applies the view change queued by Fett_GotoView: the animation clock
// restarts (or jumps to 1 s for flag bit 0) and the view file is loaded.
void __cdecl Fett_Tick(u32 flags)
{
    Fett_RunFrame(flags);
    const char *view = g_pendingView;
    const char *target = g_pendingTarget;
    if (view != 0 && target != 0) {
        g_pendingTarget = 0;
        g_pendingView = 0;
        g_fettFrameCounter = 0;
        if ((g_pendingFlags & 1) == 0) {
            g_fettFrameTicks = 0;
            g_fettTickRemainder = 0;
            g_fettLastPit = ((u32(__cdecl *)(void))g_fettShell[0x18 / 4])();
        } else {
            g_fettFrameTicks = 100000;
        }
        FettView_ApplyPending(view, target);
    }
}
RE_HOOK(0x004EB0AC, Fett_Tick);

// ---- FettObject_DrawAll ---------------------------------------------------------------------------
RE_FUNC(0x004EC2B4, void, __cdecl, Fett_InputToObjects, (void));
void __cdecl FettObject_Relayout(FettObject *obj, s32 ticks, s32 invalidate, s32 force);   // fett_objects.c
RE_FUNC(0x004F05F6, s32, __cdecl, FettObject_DrawOne, (InsaneBitmap * dst, s32 unused, FettObject *obj, u32 color, s32 editor));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
#define g_fettInputBusy RE_GLOBAL(0x0065999C, s32)   // nonzero once HandleInput has run for the current view
#define OBJ_HEAD ((LecNode *)RE_ADDR(0x007085F0))
#define OBJ_TAIL ((LecNode *)RE_ADDR(0x007085F8))
// Common object header extension: +0x1dc is nonzero once the object has been laid out.
#define OBJ_LAID_OUT(o) (*(s32 *)((u8 *)(o) + 0x1dc))

// 004eed39: lays out every object that needs it (last to first), clips the dirty rectangles to the
// bitmap (clearing them black in editor mode, dropping the ones that become empty), then draws every
// visible object. Colours are the editor's outline colours: selected 0xff (or 0xfeff81+0xff when
// locked), hidden-by-flag 0x640000, otherwise 0xc832 (+0x639bce when bit 0 is set).
void __cdecl FettObject_DrawAll(InsaneBitmap *dst, s32 unused, s32 ticks, s32 editorMode)
{
    if (g_fettInputBusy == 0)
        Fett_InputToObjects();
    for (LecNode *n = OBJ_TAIL->pred; n != OBJ_HEAD; n = n->pred) {
        FettObject *o = (FettObject *)n;
        if ((o->flags & 0x100) == 0 || OBJ_LAID_OUT(o) != 0) {
            FettObject_Relayout(o, ticks, OBJ_LAID_OUT(o) == 0, editorMode);
            OBJ_LAID_OUT(o) = 1;
        }
    }
    s32 count = FettDirty_GetCount();
    InsaneRect whole = {0, 0, dst->width, dst->height};
    for (s32 i = 0; i < count; i++) {
        InsaneRect *r = FettDirty_Get(i);
        InsaneRect clipped;
        if (Rect_Intersect(&clipped, r, &whole) == 0) {
            *r = clipped;
            if (editorMode != 0)
                Bitmap_FillRect(dst, r, r->x, r->y, r->w, r->h, 0);
        } else {
            r->h = 0;
            r->w = 0;
        }
    }
    for (LecNode *n = OBJ_TAIL->pred; n != OBJ_HEAD; n = n->pred) {
        FettObject *o = (FettObject *)n;
        if ((o->flags & 0x100) != 0)
            continue;
        u32 color;
        if (o->flags & 4)
            color = ((o->flags & 0x2000) ? 0xfeff81u : 0) + 0xff;
        else if (o->flags & 0x10000)
            color = 0x640000;
        else
            color = ((o->flags & 1) ? RE_ADDR(0x00639BCE) : 0) + 0xc832;
        FettObject_DrawOne(dst, unused, o, color, editorMode);
    }
}
RE_HOOK(0x004EED39, FettObject_DrawAll);

// 004eaf35: the frame of the viewer shell (Fett_RunFrame) in the order: advance the clock, draw, send the frame to the
// script service, update the screen. There is no input step: the caller does that. Returns the quit flag.
s32 __cdecl Fett_RunFrameDrawFirst(void)
{
    typedef void(__cdecl * Fn1)(s32);
    typedef void(__cdecl * Fn2)(FettFrameCtx *, s32);
    typedef u32(__cdecl * TimeFn)(void);

    u32 now = ((TimeFn)g_fettShell[0x18 / 4])();
    if (g_fettFrameCounter > 1) {
        s32 acc = (s32)(now - g_fettLastPit) * 1000 + g_fettTickRemainder;
        g_fettFrameTicks += acc / 0x1234dc;
        g_fettTickRemainder = acc % 0x1234dc;
    }
    g_fettLastPit = now;
    FettObject_DrawAll(g_fettScreenBitmap, 0, g_fettFrameTicks, g_fettEditor);
    Fett_DebugOverlay();
    if (g_fettQuit != 0)
        ((Fn1)g_fettScript[0x28 / 4])(-1);
    FettFrameCtx ctx;
    ctx.screen = g_fettScreenBitmap;
    ctx.zero = 0;
    g_fettFrameCounter++;
    ctx.frame = g_fettFrameCounter;
    ctx.one = 1;
    ctx.mouseX = g_fettMouseX;
    ctx.mouseY = g_fettMouseY;
    ctx.buttons = g_fettMouseButtons;
    ((Fn2)g_fettScript[0x30 / 4])(&ctx, 0);
    if (g_fettSkipObjects != 0) {
        g_fettGui->WinUpdate(0, 0, 0);
        g_fettSkipObjects--;
    } else {
        s32 n = FettDirty_GetCount();
        for (s32 i = 0; i < n; i++)
            g_fettGui->WinUpdate(0, FettDirty_Get(i), 0);
    }
    FettDirty_Flush();
    return g_fettQuit;
}
RE_HOOK(0x004EAF35, Fett_RunFrameDrawFirst);

// ---- Fett_Initialize -------------------------------------------------------------------------------
#define g_fettEditorMenu RE_GLOBAL(0x00658DF0, s32)  // the menu bar of the editor is wanted (cleared here)
#define g_fettCursorFlag RE_GLOBAL(0x00658E00, s32)
#define g_fettDiskNumber RE_GLOBAL(0x00658E68, s32)
#define g_svcLanguage RE_GLOBAL(0x00708648, void **) // LANGUAGE service: slot 0 loads a table file
#define g_svcVideoSize RE_GLOBAL(0x0070861C, void **) // VIDEO service: slot 0 returns the screen size
#define g_svcBitmapNew RE_GLOBAL(0x0070860C, void **) // BITMAP service: slot 0 creates a bitmap
#define g_fettMouseService RE_GLOBAL(0x00708634, void **)
#define g_cdChecked RE_GLOBAL(0x0060DB10, s32)
#define g_viewDirBuf ((char *)RE_ADDR(0x00658CD8))  // directory part of the view named on the command line
#define g_viewNameBuf ((char *)RE_ADDR(0x00658DA8)) // file name part, extension appended

RE_FUNC(0x005A2600, void, __cdecl, Crt_Splitpath, (const char *path, char *drive, char *dir, char *name, char *ext));
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear_i, (InsaneBitmap * bmp, u8 value));
RE_FUNC(0x004EC147, s32, __cdecl, wor_GetCurrentDisk_i, (void));
RE_FUNC(0x005081D0, s32, __cdecl, FettGui_BuildMenuBar_i, (InsaneBitmap * screen, s32 editorFlags));
RE_FUNC(0x00503F00, void, __cdecl, FettDb_Startup_i, (void));
RE_FUNC(0x00503320, s32, __cdecl, FettSound_InitTable_i, (void));
RE_FUNC(0x00505FA0, s32, __cdecl, FettGui_Startup_i, (void));
RE_FUNC(0x00506282, s32, __cdecl, FettGui_LoadSettings_i, (const char *dir, const char *name));
RE_FUNC(0x005061BD, s32, __cdecl, FettGui_RunStartupScript_i, (const char *dir, const char *name));
RE_FUNC(0x004EC466, void, __cdecl, CD_VerifyDisc_i, (void));
RE_FUNC(0x004EBDCA, s32, __cdecl, Fett_GotoView_i, (const char *viewFile, const char *target, u32 flags));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf_i, (const char *fmt, ...));

// 004ea9f0: starts the PC shell: loads language.tab, resets the shell state (clock, quit flags, pending view), reads the
// disk number, creates the screen bitmap at the video size, then brings up the menu bar, databases, sound table and GUI,
// loads swe.set and runs startup.s. argv[1] (unless it starts with '/') names a view file to open. On a bitmap error
// only the message is shown. Sets the first-tick flag in every case.
void __cdecl Fett_Initialize(s32 argc, char **argv)
{
    typedef void(__cdecl * LoadFn)(s32, const char *);
    typedef void(__cdecl * SizeFn)(s32 *, s32 *);
    typedef s32(__cdecl * NewBitmapFn)(InsaneBitmap **, s32, s32, s32);
    typedef void(__cdecl * Fn0)(void);
    typedef u32(__cdecl * TimeFn)(void);

    const char *viewPath = 0;
    s32 w, h;
    if (argc > 1 && argv[1][0] != '/')
        viewPath = argv[1];
    ((LoadFn)g_svcLanguage[0])(0, ".\\language.tab");
    ((SizeFn)g_svcVideoSize[0])(&w, &h);
    g_fettUpdRect.w = 0;
    g_pendingView = 0;
    g_pendingTarget = 0;
    g_pendingFlags = 0;
    g_fettEditorMenu = 0;
    g_fettQuit = 0;
    g_fettNoObjUpdate = 0;
    g_fettSkipObjects = 0;
    g_fettCursorFlag = 1;
    g_fettFrameCounter = 0;
    g_fettFrameTicks = 0;
    g_fettTickRemainder = 0;
    g_fettLastPit = ((TimeFn)g_fettShell[0x18 / 4])();
    g_fettEditor = 0;
    g_fettDiskNumber = 0;
    g_fettDiskNumber = wor_GetCurrentDisk_i();
    if (g_fettDiskNumber < 0)
        g_fettDiskNumber = 0;
    if (((NewBitmapFn)g_svcBitmapNew[0])(&g_fettScreenBitmap, w, h, -1) == 0) {
        Bitmap_Clear_i(g_fettScreenBitmap, 0);
        FettGui_BuildMenuBar_i(g_fettScreenBitmap, g_fettEditorMenu);
        FettDb_Startup_i();
        FettSound_InitTable_i();
        FettGui_Startup_i();
        FettGui_LoadSettings_i((const char *)RE_ADDR(0x00659660), "swe.set");
        FettGui_RunStartupScript_i((const char *)RE_ADDR(0x00659664), "startup.s");
        if (g_cdChecked != 0)
            g_cdChecked = 0;
        ((Fn0)g_fettMouseService[0x10 / 4])();
        CD_VerifyDisc_i();
        if (viewPath != 0) {
            char drive[0x40], ext[0x40];
            Crt_Splitpath(viewPath, drive, g_viewDirBuf, g_viewNameBuf, ext);
            strcat(g_viewNameBuf, ext);
            Fett_GotoView_i(g_viewDirBuf, g_viewNameBuf, 0);
        }
        FettDirty_Flush();
    } else {
        Insane_ErrorPrintf_i("EC100: Not Enough memory for display bitmap.");
    }
    g_fettFirstTick = 1;
}
RE_HOOK(0x004EA9F0, Fett_Initialize);
