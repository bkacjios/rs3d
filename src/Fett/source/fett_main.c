// Fett/source/?fett_main.c (file name guessed): shell frame state, input getters exposed to the
// view scripts (ctl_*), and the view history (ViewGoto/ViewForward/ViewBackward...).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The shell state lives in the EXE's .data (0x658xxx); the original code still reads it, so
// every variable is bound by address.
#include <string.h>

#include "re/hook.h"
#include "Fett/source/fett.h"
#include "gsys/input.h"

// ---- shell state (0x658dxx - 0x658exx) -----------------------------------------------------------
#define g_fettSkipObjects  RE_GLOBAL(0x00658E04, s32)   // one-shot: next frame skips the object walk
#define g_fettQuit         RE_GLOBAL(0x00658DF8, s32)
#define g_fettNoObjUpdate  RE_GLOBAL(0x00658DFC, s32)   // set by ctl_MouseSet(0)
#define g_fettCursorFlag   RE_GLOBAL(0x00658E00, s32)   // ctl_MouseDeselectOn/Off
#define g_fettUpdX         RE_GLOBAL(0x00658E0C, s32)   // pending update rectangle (gra_RefreshRect)
#define g_fettUpdY         RE_GLOBAL(0x00658E10, s32)
#define g_fettUpdW         RE_GLOBAL(0x00658E14, s32)
#define g_fettUpdH         RE_GLOBAL(0x00658E18, s32)
#define g_fettFrameTicks   RE_GLOBAL(0x00658E20, s32)   // animation clock, 1/100000 s
#define g_fettMouseX       RE_GLOBAL(0x00658E2C, s32)
#define g_fettMouseY       RE_GLOBAL(0x00658E30, s32)
#define g_fettMouseWheel   RE_GLOBAL(0x00658E34, s32)
#define g_fettMouseButtons RE_GLOBAL(0x00658E38, s32)
#define g_fettKey          RE_GLOBAL(0x00658E40, s32)
#define g_fettScanCode     RE_GLOBAL(0x00658E44, s32)
#define g_fettJoy          RE_ARRAY(0x00658E48, s32)    // x, y, z, xRot, yRot, zRot, pov, buttons
#define g_fettDiskNumber   RE_GLOBAL(0x00658E68, s32)

// ---- view history ------------------------------------------------------------------------------
// Ring of 10 (view file, target) pairs. 'cur' is the displayed entry, 'end' the newest one,
// 'floor' the oldest still reachable, 'alt' a second end marker used by ViewGetNext(flags & 1).
#define g_pendingView   RE_GLOBAL(0x00658E6C, const char *)
#define g_pendingTarget RE_GLOBAL(0x00658E70, const char *)
#define g_pendingFlags  RE_GLOBAL(0x00658E74, u32)
#define g_histViews     RE_ARRAY(0x00658E78, char)      // 10 x 200
#define g_histTargets   RE_ARRAY(0x00658A50, char)      // 10 x 64
#define g_histCur       RE_GLOBAL(0x0060DB18, s32)
#define g_histEnd       RE_GLOBAL(0x0060DB1C, s32)
#define g_histAlt       RE_GLOBAL(0x0060DB20, s32)
#define g_histFloor     RE_GLOBAL(0x0065964C, s32)
#define g_fettDebugBoxShown RE_GLOBAL(0x00658DA4, s32)

static const int HIST_SIZE = 10;
static const int VIEW_LEN = 200;
static const int TARGET_LEN = 0x40;

static char *HistView(int i) { return g_histViews + (i % HIST_SIZE) * VIEW_LEN; }
static char *HistTarget(int i) { return g_histTargets + (i % HIST_SIZE) * TARGET_LEN; }

// Selects history entry i as the pending view change.
static void SetPending(int i, u32 flags)
{
    g_pendingView = HistView(i);
    g_pendingTarget = HistTarget(i);
    g_pendingFlags = flags;
}

// ---- script natives: input state ---------------------------------------------------------------

s32 __cdecl ctl_MouseSet(s32 enable)   // 004ebc34
{
    g_fettNoObjUpdate = (enable == 0);
    return g_fettNoObjUpdate;
}
RE_HOOK(0x004EBC34, ctl_MouseSet);

s32 __cdecl ctl_MouseGetX() { return g_fettMouseX; }         // 004ebc4c
RE_HOOK(0x004EBC4C, ctl_MouseGetX);
s32 __cdecl ctl_MouseGetY() { return g_fettMouseY; }         // 004ebc56
RE_HOOK(0x004EBC56, ctl_MouseGetY);
s32 __cdecl ctl_MouseGetZ() { return g_fettMouseWheel; }     // 004ebc60
RE_HOOK(0x004EBC60, ctl_MouseGetZ);
s32 __cdecl ctl_MouseGetB() { return g_fettMouseButtons; }   // 004ebc6a
RE_HOOK(0x004EBC6A, ctl_MouseGetB);

// 004ebc74: MOUSE service slot 0 (set position); the third argument -1 leaves the button state alone.
s32 __cdecl ctl_MouseSetXY(s32 x, s32 y)
{
    typedef void(__cdecl * MouseSetFn)(s32, s32, s32);
    void **mouse = RE_GLOBAL(0x00708634, void **);
    ((MouseSetFn)mouse[0])(x, y, -1);
    return 0;
}
RE_HOOK(0x004EBC74, ctl_MouseSetXY);

s32 __cdecl ctl_MouseDeselectOn() { g_fettCursorFlag = 1; return 0; }    // 004ebc90
RE_HOOK(0x004EBC90, ctl_MouseDeselectOn);
s32 __cdecl ctl_MouseDeselectOff() { g_fettCursorFlag = 0; return 0; }   // 004ebca1
RE_HOOK(0x004EBCA1, ctl_MouseDeselectOff);

// 004ebcb2/c1/d0: MOUSE service slots +0xc (show), +0x10 (hide), +0x14 (restore).
static s32 CallMouseSlot(int byteOffset)
{
    typedef void(__cdecl * Fn)();
    void **mouse = RE_GLOBAL(0x00708634, void **);
    ((Fn)mouse[byteOffset / 4])();
    return 0;
}
s32 __cdecl ctl_MouseShow() { return CallMouseSlot(0x0c); }
RE_HOOK(0x004EBCB2, ctl_MouseShow);
s32 __cdecl ctl_MouseHide() { return CallMouseSlot(0x10); }
RE_HOOK(0x004EBCC1, ctl_MouseHide);
s32 __cdecl ctl_MouseRestore() { return CallMouseSlot(0x14); }
RE_HOOK(0x004EBCD0, ctl_MouseRestore);

s32 __cdecl ctl_JoystickGetX() { return g_fettJoy[0]; }      // 004ebcdf
RE_HOOK(0x004EBCDF, ctl_JoystickGetX);
s32 __cdecl ctl_JoystickGetY() { return g_fettJoy[1]; }      // 004ebce9
RE_HOOK(0x004EBCE9, ctl_JoystickGetY);
s32 __cdecl ctl_JoystickGetZ() { return g_fettJoy[2]; }      // 004ebcf3
RE_HOOK(0x004EBCF3, ctl_JoystickGetZ);
s32 __cdecl ctl_JoystickGetXRot() { return g_fettJoy[3]; }   // 004ebcfd
RE_HOOK(0x004EBCFD, ctl_JoystickGetXRot);
s32 __cdecl ctl_JoystickGetYRot() { return g_fettJoy[4]; }   // 004ebd07
RE_HOOK(0x004EBD07, ctl_JoystickGetYRot);
s32 __cdecl ctl_JoystickGetZRot() { return g_fettJoy[5]; }   // 004ebd11
RE_HOOK(0x004EBD11, ctl_JoystickGetZRot);
s32 __cdecl ctl_JoystickGetPOV() { return g_fettJoy[6]; }    // 004ebd1b
RE_HOOK(0x004EBD1B, ctl_JoystickGetPOV);
s32 __cdecl ctl_JoystickGetB() { return g_fettJoy[7]; }      // 004ebd25
RE_HOOK(0x004EBD25, ctl_JoystickGetB);

// 004ebd2f: stick and first two buttons as UI direction bits.
// 8 left, 2 right (x axis beyond +-50), 1 up, 4 down (y axis), 0x10 button 1, 0x20 button 2.
u32 __cdecl ctl_JoystickRead()
{
    u32 bits = 0;
    if (g_fettJoy[0] >= 0x33)
        bits = 2;
    else if (g_fettJoy[0] < -0x32)
        bits = 8;
    if (g_fettJoy[1] >= 0x33)
        bits |= 4;
    else if (g_fettJoy[1] < -0x32)
        bits |= 1;
#ifdef RE_ENHANCEMENTS
    if (pad_IsSelected()) {                  // the D-pad like the stick
        const s32 pov = g_fettJoy[6];
        bits |= pov == PAD_UP ? 1 : pov == PAD_RIGHT ? 2 : pov == PAD_DOWN ? 4 : pov == PAD_LEFT ? 8 : 0;
    }
#endif
    if (g_fettJoy[7] & 1)
        bits |= 0x10;
    if (g_fettJoy[7] & 2)
        bits |= 0x20;
    return bits;
}
RE_HOOK(0x004EBD2F, ctl_JoystickRead);

s32 __cdecl ctl_KeyboardRead() { return g_fettKey; }          // 004ec10e
RE_HOOK(0x004EC10E, ctl_KeyboardRead);
s32 __cdecl ctl_KeyboardReadScanCode() { return g_fettScanCode; }   // 004ec118
RE_HOOK(0x004EC118, ctl_KeyboardReadScanCode);
s32 __cdecl FettApi_GetTime() { return g_fettFrameTicks; }    // 004ec133
RE_HOOK(0x004EC133, FettApi_GetTime);
s32 __cdecl wor_GetStartupDisk() { return g_fettDiskNumber; } // 004ec13d
RE_HOOK(0x004EC13D, wor_GetStartupDisk);

// ---- misc state setters ------------------------------------------------------------------------

// 004ebc0b gra_RefreshRect: remembers one rectangle that the next frame adds to the dirty list.
s32 __cdecl gra_RefreshRect(s32 x, s32 y, s32 w, s32 h)
{
    g_fettUpdX = x;
    g_fettUpdY = y;
    g_fettUpdW = w;
    g_fettUpdH = h;
    return 0;
}
RE_HOOK(0x004EBC0B, gra_RefreshRect);

void __cdecl Fett_SkipObjectUpdate() { g_fettSkipObjects = 1; }   // 004eb153
RE_HOOK(0x004EB153, Fett_SkipObjectUpdate);

s32 __cdecl FettApi_Exit()   // 004ebdb6: Exit()
{
    g_fettQuit = 1;
    return g_fettQuit;
}
RE_HOOK(0x004EBDB6, FettApi_Exit);

// ---- view history ------------------------------------------------------------------------------

// 004ebdca: queues a view change. Without flag 2 the entry becomes the newest history entry
// (a fresh navigation drops the forward history); with flag 2 only the slot at 'cur' is rewritten.
s32 __cdecl Fett_GotoView(const char *viewFile, const char *target, u32 flags)
{
    g_fettDebugBoxShown = 0;
    if ((flags & 2) == 0) {
        g_histCur++;
        g_histEnd = g_histCur;
        g_histAlt = g_histCur;
    }
    strcpy(HistView(g_histCur), viewFile);
    strcpy(HistTarget(g_histCur), target);
    SetPending(g_histCur, flags);
    return 0;
}
RE_HOOK(0x004EBDCA, Fett_GotoView);

// 004ebe97: ViewGoto(view, target, flags). Ends the script thread's turn (the view changes).
s32 __cdecl FettApi_ViewGoto(ClamiNativeCtx *ctx, const char *viewFile, const char *target, u32 flags)
{
    Fett_GotoView(viewFile, target, flags);
    ctx->yield = 1;
    return 0;
}
RE_HOOK(0x004EBE97, FettApi_ViewGoto);

// 004ebebc: ViewForward(commit). commit == -1 only asks whether a forward entry exists;
// commit == 1 also moves the floor so the entries behind stay reachable.
s32 __cdecl FettApi_ViewForward(ClamiNativeCtx *ctx, s32 commit)
{
    if (g_histCur >= g_histEnd)
        return -1;
    if (commit != -1) {
        g_histCur++;
        if (commit == 1)
            g_histFloor = g_histCur;
        SetPending(g_histCur, 1);
        ctx->yield = 1;
    }
    return 0;
}
RE_HOOK(0x004EBEBC, FettApi_ViewForward);

// True when there is an entry before 'cur' that is still inside the 10 slot ring.
static bool HasPreviousView()
{
    return !(g_histCur - 1 < g_histFloor || g_histCur - 1 <= g_histEnd - HIST_SIZE);
}

// 004ebf4b: ViewBackward(commit); commit == 1 also pulls the end marker down to the new entry.
s32 __cdecl FettApi_ViewBackward(ClamiNativeCtx *ctx, s32 commit)
{
    if (!HasPreviousView())
        return -1;
    if (commit != -1) {
        g_histCur--;
        if (commit == 1)
            g_histEnd = g_histCur;
        SetPending(g_histCur, 1);
        ctx->yield = 1;
    }
    return 0;
}
RE_HOOK(0x004EBF4B, FettApi_ViewBackward);

// 004ebff5: ViewGetPrev(viewOut, targetOut): copies the previous entry (either may be null).
s32 __cdecl FettApi_ViewGetPrev(char *viewOut, char *targetOut)
{
    if (!HasPreviousView())
        return -1;
    if (viewOut)
        strcpy(viewOut, HistView(g_histCur - 1));
    if (targetOut)
        strcpy(targetOut, HistTarget(g_histCur - 1));
    return 0;
}
RE_HOOK(0x004EBFF5, FettApi_ViewGetPrev);

// 004ec082: ViewGetNext(viewOut, targetOut, flags): flag 1 also looks past 'end' up to 'alt'.
s32 __cdecl FettApi_ViewGetNext(char *viewOut, char *targetOut, u32 flags)
{
    if (!(g_histCur < g_histEnd || ((flags & 1) && g_histCur < g_histAlt)))
        return -1;
    if (viewOut)
        strcpy(viewOut, HistView(g_histCur + 1));
    if (targetOut)
        strcpy(targetOut, HistTarget(g_histCur + 1));
    return 0;
}
RE_HOOK(0x004EC082, FettApi_ViewGetNext);
