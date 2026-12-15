// Fett/source/?fett_frame.c (file name guessed): Fett_Begin, Fett_RunFrame, Fett_Tick, the shell
// frame driver. See docs/fett.md section 4.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "fett/fett.h"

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
RE_FUNC(0x004F03C8, void, __cdecl, FettObject_Relayout, (FettObject * obj, s32 ticks, s32 invalidate, s32 force));
RE_FUNC(0x004F05F6, s32, __cdecl, FettObject_DrawOne, (InsaneBitmap * dst, s32 unused, FettObject *obj, u32 color, s32 editor));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect, (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
#define g_fettInputBusy RE_GLOBAL(0x0065999C, s32)   // nonzero once HandleInput has run for the current view
#define OBJ_HEAD ((LecNode *)0x007085F0)
#define OBJ_TAIL ((LecNode *)0x007085F8)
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
            color = ((o->flags & 1) ? 0x639bceu : 0) + 0xc832;
        FettObject_DrawOne(dst, unused, o, color, editorMode);
    }
}
RE_HOOK(0x004EED39, FettObject_DrawAll);
