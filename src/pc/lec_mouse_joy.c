// Lec modules of the PC build: rogue_joystick (JOYSTICK=rogue, 0x004e8350..0x004e8885) and
// rogue_mouse (MOUSE=rogue, 0x004e93b0..0x004ea013). Decompiled from ROGUE SQUADRON.EXE v1.0.
//
// The mouse module drives the shell cursor sprite through the host's SPRITE/BITMAP/VIDEO services
// (tables of cdecl function pointers acquired from LecShare at startup).
//
// Publish() strips blanks from the name IN PLACE, so names passed to it live in the EXE's writable
// .data (never DLL literals); Acquire/Unpublish names are also taken from the EXE.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/input.h"
#include "Libs/insane/source/ANIMATE/video.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/insane.h"
#include "dx_glue/menu_scale.h"
#include "dx_glue/windowed.h"
#include "re/replay.h"

#include <stdarg.h>

RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void* dst, const void* src, s32 n));
RE_FUNC(0x0046893F, u32, __cdecl, Ctrl_GetPovButtons_, (void));

#define EXE_STR(a) ((char*)(a))

// ======================= joystick module =================================
RE_VAR(0x00609E38, void*[4], g_JoyModModule);
RE_VAR(0x00609E48, void*[5], g_JoyModTable);
RE_VAR(0x00657CDC, LecShareHost *, g_JoyModHost);
RE_VAR_DEF(0x00657CDC, 0x4, LecShareHost *, g_JoyModHost);
RE_VAR(0x00657D04, void *, g_JoyModParam);
RE_VAR_DEF(0x00657D04, 0x4, void *, g_JoyModParam);
RE_VAR(0x00657CFC, GsysJoystickState *, g_JoyModSource);
RE_VAR_DEF(0x00657CFC, 0x4, GsysJoystickState *, g_JoyModSource);
#define g_JoyModRefs   RE_GLOBAL(0x00657D0C, s32)

// current / previous axes (all scaled by 1/8), pov (degrees or 0xffff) and buttons
#define jx   RE_GLOBAL(0x00657CE0, s32)
#define jy   RE_GLOBAL(0x00657CE4, s32)
#define jz   RE_GLOBAL(0x00657CE8, s32)
#define jrx  RE_GLOBAL(0x00657CC8, s32)
#define jry  RE_GLOBAL(0x00657CD4, s32)
#define jrz  RE_GLOBAL(0x00657CEC, s32)
#define jpov RE_GLOBAL(0x00657CD0, s32)
#define jbtn RE_GLOBAL(0x00657D00, s32)
#define px   RE_GLOBAL(0x00657CF4, s32)
#define py   RE_GLOBAL(0x00657CF8, s32)
#define pz   RE_GLOBAL(0x00657CF0, s32)
#define prx  RE_GLOBAL(0x00657CD8, s32)
#define pry  RE_GLOBAL(0x00657CCC, s32)
#define prz  RE_GLOBAL(0x00657D08, s32)

s32 __cdecl JoyMod_Register(LecShareHost* host, void* param)   // 004e8350
{
    g_JoyModHost = host;
    g_JoyModParam = param;
    host->Publish(EXE_STR(RE_ADDR(0x00609E5C)), g_JoyModModule);
    g_JoyModHost->Publish(EXE_STR(RE_ADDR(0x00609E78)), g_JoyModTable);
    return 0;
}
RE_HOOK(0x004E8350, JoyMod_Register);

s32 __cdecl JoyMod_Configure(void) { return 0; }   // 004e8391
RE_HOOK(0x004E8391, JoyMod_Configure);

void __cdecl JoyMod_Unregister(void)   // 004e8398
{
    g_JoyModHost->Unpublish(EXE_STR(RE_ADDR(0x00609E88)));
    g_JoyModHost->Unpublish(EXE_STR(RE_ADDR(0x00609E98)));
}
RE_HOOK(0x004E8398, JoyMod_Unregister);

s32 __cdecl JoyMod_Open(void)   // 004e87c7
{
    if (g_JoyModRefs == 0)
        g_JoyModSource = g_JoystickStates;
    g_JoyModRefs++;
    return 0;
}
RE_HOOK(0x004E87C7, JoyMod_Open);

void __cdecl JoyMod_Close(void) { g_JoyModRefs--; }   // 004e87ee
RE_HOOK(0x004E87EE, JoyMod_Close);

// The original passes the callee's eax through; LecShare_Startup treats nonzero as failure.
s32 __cdecl JoyMod_Startup(void) { return JoyMod_Open(); }   // 004e83be
RE_HOOK(0x004E83BE, JoyMod_Startup);

void __cdecl JoyMod_Shutdown(void) { JoyMod_Close(); }   // 004e83c8
RE_HOOK(0x004E83C8, JoyMod_Shutdown);

static inline s32 iabs(s32 v) { return v < 0 ? -v : v; }

// 004e83d2: samples the selected joystick (axes scaled /8); returns 1 when anything changed
// (an axis moved by more than 20, a button is down or the pov is not centred).
s32 __cdecl JoyMod_Update(void)
{
    s32 changed = 0;
    px = jx;
    py = jy;
    pz = jz;
    prx = jrx;
    pry = jry;
    prz = jrz;
    const GsysJoystickState* s = &g_JoyModSource[g_SelectedJoystick];
    if (s->valid == 1) {
        u16 m = s->axisMask;
        jx = (m & JOYAXISF_X) ? s->x / 8 : 0;
        jy = (m & JOYAXISF_Y) ? s->y / 8 : 0;
        jz = (m & JOYAXISF_Z) ? s->z / 8 : 0;
        jrx = (m & JOYAXISF_RX) ? s->rx / 8 : 0;
        jry = (m & JOYAXISF_RY) ? s->ry / 8 : 0;
        jrz = (m & JOYAXISF_RZ) ? s->rz / 8 : 0;
        jpov = (u16)s->pov[0];
        jbtn = (s32)s->buttons;
        if (iabs(jx - px) > 0x14 || iabs(jy - py) > 0x14 || iabs(jz - pz) > 0x14 ||
            iabs(jrx - prx) > 0x14 || iabs(jry - pry) > 0x14 || iabs(jrz - prz) > 0x14 ||
            jbtn != 0 || jpov != 0xffff)
            changed = 1;
    }
    return changed;
}
RE_HOOK(0x004E83D2, JoyMod_Update);

void __cdecl JoyMod_Nop1(void) {}   // 004e8800
RE_HOOK(0x004E8800, JoyMod_Nop1);

s32 __cdecl JoyMod_IsPresent(void) { return 1; }   // 004e8805
RE_HOOK(0x004E8805, JoyMod_IsPresent);

void __cdecl JoyMod_Nop3(void) {}   // 004e880f
RE_HOOK(0x004E880F, JoyMod_Nop3);

s32 __cdecl JoyMod_GetPosition(s32* x, s32* y, s32* buttons)   // 004e884c
{
    if (x)
        *x = jx;
    if (y)
        *y = jy;
    if (buttons)
        *buttons = jbtn;
    return 0;
}
RE_HOOK(0x004E884C, JoyMod_GetPosition);

// 004e8814: waits until "a button is down" equals `pressed`.
void __cdecl JoyMod_WaitButton(s32 pressed)
{
    s32 x, y, b;
    do {
        JoyMod_GetPosition(&x, &y, &b);
    } while ((b != 0) != (pressed != 0));
}
RE_HOOK(0x004E8814, JoyMod_WaitButton);

// 004e8885. Quirk kept: the z/rx/ry/rz stores are guarded by the x/y/z pointers, not their own.
s32 __cdecl JoyMod_GetFullState(s32* x, s32* y, s32* z, s32* rx, s32* ry, s32* rz, u32* pov, s32* buttons)
{
    if (x)
        *x = jx;
    if (y)
        *y = jy;
    if (z)
        *z = jz;
    if (x)
        *rx = jrx;
    if (y)
        *ry = jry;
    if (z)
        *rz = jrz;
    if (pov)
        *pov = Ctrl_GetPovButtons_() & 0xffff;
    if (buttons)
        *buttons = jbtn;
    return 0;
}
RE_HOOK(0x004E8885, JoyMod_GetFullState);

// ======================= mouse module ====================================
RE_VAR(0x0060AED0, void*[4], g_MouseModModule);
RE_VAR(0x0060AEE0, void*[8], g_MouseModTable);
RE_VAR(0x00658744, LecShareHost *, g_MouseModHost);
RE_VAR_DEF(0x00658744, 0x4, LecShareHost *, g_MouseModHost);
RE_VAR(0x0065876C, void *, g_MouseModParam);
RE_VAR_DEF(0x0065876C, 0x4, void *, g_MouseModParam);
RE_VAR(0x00658738, GsysMouseState *, g_MouseModSource);
RE_VAR_DEF(0x00658738, 0x4, GsysMouseState *, g_MouseModSource);
#define g_MouseModRefs    RE_GLOBAL(0x006587DC, s32)
#define g_MouseX          RE_GLOBAL(0x006587E0, s32)
#define g_MouseY          RE_GLOBAL(0x006587E4, s32)
#define g_MouseButtons    RE_GLOBAL(0x006587E8, u32)
#define g_MousePending    RE_GLOBAL(0x006587EC, u32)        // buttons seen since the last GetState
#define g_MouseWheel      RE_GLOBAL(0x006587F0, s32)        // accumulated wheel
#define g_MouseVisStack   RE_ARRAY(0x00658798, s32)         // 16 entries
#define g_MouseVisTop     RE_GLOBAL(0x006587D8, s32)

RE_VAR(0x00658780, SpriteVtbl *, g_MouseSpriteSvc);
RE_VAR_DEF(0x00658780, 0x4, SpriteVtbl *, g_MouseSpriteSvc);
RE_VAR(0x0065877C, VideoVtbl *, g_MouseVideoSvc);
RE_VAR_DEF(0x0065877C, 0x4, VideoVtbl *, g_MouseVideoSvc);
RE_VAR(0x00658740, BitmapVtbl *, g_MouseBitmapSvc);
RE_VAR_DEF(0x00658740, 0x4, BitmapVtbl *, g_MouseBitmapSvc);
RE_VAR(0x00658800, s32, g_MouseSprite);          // sprite id
RE_VAR_DEF(0x00658800, 0x4, s32, g_MouseSprite);
RE_VAR(0x00658808, s32, g_MouseSpriteTmp);  // SetCursor scratch
RE_VAR_DEF(0x00658808, 0x4, s32, g_MouseSpriteTmp);
RE_VAR(0x0065880C, s32, g_MouseSpriteTmp2);  // SetCursorImage scratch
RE_VAR_DEF(0x0065880C, 0x4, s32, g_MouseSpriteTmp2);
RE_VAR(0x00658734, InsaneBitmap *, g_MouseBitmap);
RE_VAR_DEF(0x00658734, 0x4, InsaneBitmap *, g_MouseBitmap);
#define g_MouseOpen       RE_GLOBAL(0x00658784, s32)
#define g_MouseLock       RE_GLOBAL(0x00658788, s32)        // 1 while the sprite is being edited
#define g_MouseDirty      RE_GLOBAL(0x0065878C, s32)        // sprite position needs updating
#define g_MouseHotX       RE_GLOBAL(0x00658790, s32)
#define g_MouseHotY       RE_GLOBAL(0x00658794, s32)
#define g_MouseMoved      RE_GLOBAL(0x00658804, s32)
#define g_MouseLastX      RE_GLOBAL(0x00658750, s32)
#define g_MouseLastY      RE_GLOBAL(0x00658764, s32)
#define g_MouseLastZ      RE_GLOBAL(0x00658758, s32)
#define g_MouseGetLastX   RE_GLOBAL(0x00658810, s32)
#define g_MouseGetLastY   RE_GLOBAL(0x00658814, s32)
#define g_MouseGetLastZ   RE_GLOBAL(0x00658818, s32)
#define g_MouseWaitX      RE_GLOBAL(0x00658778, s32)
#define g_MouseWaitY      RE_GLOBAL(0x0065875C, s32)
#define g_MouseWaitB      RE_GLOBAL(0x00658770, u32)
#define g_MouseUnk658774 RE_GLOBAL(0x00658774, s32)   // set to 1 by MouseMod_Open; never read
#define g_MouseUnk6587f4 RE_GLOBAL(0x006587F4, s32)   // set to 0 by MouseMod_Open; never read
#define g_MouseUnk6587f8 RE_GLOBAL(0x006587F8, s32)   // the same

// EXE .data: screen bounds and cursor tables
#define g_MouseCfgX       RE_GLOBAL(0x0060AF00, s32)
#define g_MouseCfgY       RE_GLOBAL(0x0060AF04, s32)
#define g_MouseBoundW     RE_GLOBAL(0x0060AF08, s32)        // from VIDEO.getbounds
#define g_MouseBoundH     RE_GLOBAL(0x0060AF0C, s32)
#define g_MouseClampW     RE_GLOBAL(0x0060AF10, s32)        // cursor travel limits
#define g_MouseClampH     RE_GLOBAL(0x0060AF14, s32)
#define g_MouseWidthMin640  RE_GLOBAL(0x0060AF18, s32)   // the larger of the width given to MouseMod_Open and 640; never read
#define g_MouseHeightMin400 RE_GLOBAL(0x0060AF1C, s32)   // ... of the height and 400; never read
#define g_MouseSpriteW    RE_GLOBAL(0x0060AF20, s32)
#define g_MouseSpriteH    RE_GLOBAL(0x0060AF24, s32)
#define g_MouseShapeW     RE_ARRAY(0x0060B228, s32)         // [3]
#define g_MouseShapeH     RE_ARRAY(0x0060B238, s32)         // [3]
#define g_MouseShapeHotX  RE_ARRAY(0x0060B248, s32)         // [3]
#define g_MouseShapeHotY  RE_ARRAY(0x0060B258, s32)         // [3]
#define g_MouseShapePix   ((u8*)RE_ADDR(0x0060AF28))                 // [3][256]

s32 __cdecl MouseMod_Register(LecShareHost* host, void* param)   // 004e93b0
{
    g_MouseModHost = host;
    g_MouseModParam = param;
    host->Publish(EXE_STR(RE_ADDR(0x0060B264)), g_MouseModModule);
    g_MouseModHost->Publish(EXE_STR(RE_ADDR(0x0060B27C)), g_MouseModTable);
    g_MouseCfgX = -1;
    g_MouseCfgY = -1;
    return 0;
}
RE_HOOK(0x004E93B0, MouseMod_Register);

// 004e9405: option list "tag 2, a, b" ... terminated by 0; any other tag fails.
s32 __cdecl MouseMod_Configure(s32 tag, ...)
{
    va_list ap;
    va_start(ap, tag);
    while (tag != 0) {
        if (tag != 2) {
            va_end(ap);
            return -1;
        }
        g_MouseCfgX = va_arg(ap, s32);
        g_MouseCfgY = va_arg(ap, s32);
        tag = va_arg(ap, s32);
    }
    va_end(ap);
    return 0;
}
RE_HOOK(0x004E9405, MouseMod_Configure);

void __cdecl MouseMod_Unregister(void)   // 004e9477
{
    g_MouseModHost->Unpublish(EXE_STR(RE_ADDR(0x0060B288)));
    g_MouseModHost->Unpublish(EXE_STR(RE_ADDR(0x0060B2A0)));
}
RE_HOOK(0x004E9477, MouseMod_Unregister);

s32 __cdecl MouseMod_Open(s32 width, s32 height);
void __cdecl MouseMod_Close(void);

s32 __cdecl MouseMod_Startup(void)   // 004e949d
{
    g_MouseSpriteSvc = (SpriteVtbl*)g_MouseModHost->Acquire(EXE_STR(RE_ADDR(0x0060B2AC)), g_MouseModParam);
    g_MouseVideoSvc = (VideoVtbl*)g_MouseModHost->Acquire(EXE_STR(RE_ADDR(0x0060B2BC)), g_MouseModParam);
    g_MouseBitmapSvc = (BitmapVtbl*)g_MouseModHost->Acquire(EXE_STR(RE_ADDR(0x0060B2CC)), g_MouseModParam);
    if (!g_MouseSpriteSvc) {
        g_MouseModHost->Error(EXE_STR(RE_ADDR(0x0060B2DC)));
        return -1;
    }
    if (!g_MouseVideoSvc) {
        g_MouseModHost->Error(EXE_STR(RE_ADDR(0x0060B30C)));
        return -1;
    }
    if (!g_MouseBitmapSvc) {
        g_MouseModHost->Error(EXE_STR(RE_ADDR(0x0060B33C)));
        return -1;
    }
    g_MouseVideoSvc->GetSize(&g_MouseBoundW, &g_MouseBoundH);
    return MouseMod_Open(g_MouseBoundW, g_MouseBoundH);
}
RE_HOOK(0x004E949D, MouseMod_Startup);

void __cdecl MouseMod_Shutdown(void)   // 004e957d
{
    g_MouseModHost->Release(g_MouseSpriteSvc);
    g_MouseModHost->Release(g_MouseVideoSvc);
    g_MouseModHost->Release(g_MouseBitmapSvc);
    MouseMod_Close();
}
RE_HOOK(0x004E957D, MouseMod_Shutdown);

s32 __cdecl MouseMod_Update(void);
void __cdecl MouseMod_SetCursor(s32 shape);
void __cdecl MouseMod_SetPosition(s32 x, s32 y, s32 buttons);

s32 __cdecl MouseMod_Poll(void) { return MouseMod_Update(); }   // 004e95be: passes Update's result through
RE_HOOK(0x004E95BE, MouseMod_Poll);

#ifdef RE_ENHANCEMENTS
// The shell's cursor is where the system cursor is, in place of adding up DirectInput's deltas: the mouse need not be confined
// to the window and moves at the desktop's speed. Beside the picture it stays at the edge. A button counts only if it was
// pressed over the window, not on its caption.
// The arrow keys put the shell's cursor on the next button (MouseMod_SetPosition). The system cursor is moved there too, and
// if it cannot be (it is beside the window), the shell's stays on the button until the mouse moves.
static s32 s_systemX = -1, s_systemY = -1;   // system cursor when the shell's followed it last; -1: follow in any case

static void FollowSystemCursor(s32* nx, s32* ny, GsysMouseState* src)
{
    static int pressedInside;
    s32 cx, cy, cw, ch, x, y, w, h;
    int inside;
    if (!windowed_Enabled() || re_ReplayActive())
        return;
    if (!windowed_CursorPos(&cx, &cy, &cw, &ch, &inside)) {
        pressedInside = 0;
        src->buttons = 0;
        return;
    }
    windowed_FitPicture(cw, ch, menuScale_Width(), menuScale_Height(), &x, &y, &w, &h);
    if (w > 0 && h > 0) {
        cx = cx < x ? x : cx >= x + w ? x + w - 1 : cx;
        cy = cy < y ? y : cy >= y + h ? y + h - 1 : cy;
        cx = (cx - x) * g_MouseClampW / w;
        cy = (cy - y) * g_MouseClampH / h;
        if (cx != s_systemX || cy != s_systemY) {
            *nx = s_systemX = cx;
            *ny = s_systemY = cy;
        } else {                             // nor by DirectInput's deltas
            *nx = g_MouseX;
            *ny = g_MouseY;
        }
    }
    if (src->buttons == 0)
        pressedInside = inside;
    else if (!pressedInside)
        src->buttons = 0;
}

static void MoveSystemCursor(void)
{
    s32 cx, cy, cw, ch, x, y, w, h;
    int inside;
    if (!windowed_Enabled() || re_ReplayActive() || !windowed_CursorPos(&cx, &cy, &cw, &ch, &inside) || !inside)
        return;
    windowed_FitPicture(cw, ch, menuScale_Width(), menuScale_Height(), &x, &y, &w, &h);
    if (w <= 0 || h <= 0)
        return;
    cx = (g_MouseX * w + g_MouseClampW - 1) / g_MouseClampW;   // rounded up: FollowSystemCursor gets the same back
    cy = (g_MouseY * h + g_MouseClampH - 1) / g_MouseClampH;
    windowed_MoveCursor(x + cx, y + cy);
    s_systemX = cx * g_MouseClampW / w;
    s_systemY = cy * g_MouseClampH / h;
}
#endif

// 004e95c8: folds the polled mouse state into the cursor position (clamped to the screen) and
// moves the sprite. Returns 1 when something moved or a button is down.
s32 __cdecl MouseMod_Update(void)
{
    s32 changed = 0;
    if (g_MouseOpen) {
        s32 nx = g_MouseX, ny = g_MouseY, nz = g_MouseWheel;
        GsysMouseState* src = g_MouseModSource;
        if (src->valid == 1) {
            src->valid = 0;
            if (src->dx != 0 || src->dy != 0 || src->dz != 0) {
                nx += src->dx;
                ny += src->dy;
                nz += src->dz;
                g_MouseMoved = 1;
                changed = 1;
            } else {
                g_MouseMoved = 0;
            }
#ifdef RE_ENHANCEMENTS
            FollowSystemCursor(&nx, &ny, src);
#endif
            if (nx < 0)
                nx = 0;
            else if (nx >= g_MouseClampW)
                nx = g_MouseClampW - 1;
            if (ny < 0)
                ny = 0;
            else if (ny >= g_MouseClampH)
                ny = g_MouseClampH - 1;
            if (src->buttons != 0) {
                g_MousePending = src->buttons;
                g_MouseButtons = g_MousePending;
                changed = 1;
            } else {
                g_MouseButtons = 0;
            }
        }
        g_MouseX = nx;
        g_MouseY = ny;
        g_MouseWheel = nz;
        if (nx != g_MouseLastX || ny != g_MouseLastY)
            g_MouseDirty = 1;
        g_MouseLastX = nx;
        g_MouseLastY = ny;
        g_MouseLastZ = nz;
    }
    if (g_MouseLock == 0 && g_MouseDirty != 0) {
        g_MouseSpriteSvc->Move(g_MouseSprite, g_MouseX - g_MouseHotX, g_MouseY - g_MouseHotY, 0);
        g_MouseDirty = 0;
    }
    return changed;
}
RE_HOOK(0x004E95C8, MouseMod_Update);

// 004e97f2: reference counted; the first open creates the 16x16 cursor sprite.
s32 __cdecl MouseMod_Open(s32 width, s32 height)
{
    s32 before = g_MouseModRefs++;
    if (before != 0)
        return 0;
    g_MouseModSource = &g_MouseState;
    g_MouseSpriteH = 0x10;
    g_MouseSpriteW = 0x10;
    s32 err = g_MouseSpriteSvc->Create(&g_MouseSprite, g_MouseSpriteW, g_MouseSpriteH, 0);
    if (err != 0) {
        g_MouseModRefs--;
        return err;
    }
    g_MouseUnk6587f4 = 0;
    g_MouseUnk6587f8 = 0;
    g_MouseUnk658774 = 1;
    g_MouseClampW = width;
    g_MouseClampH = height;
    g_MouseWidthMin640 = width > 0x280 ? width : 0x280;
    g_MouseHeightMin400 = height > 0x190 ? height : 0x190;
    g_MouseY = 0;
    g_MouseX = g_MouseY;
    g_MouseButtons = 0;
    g_MousePending = 0;
    g_MouseOpen = 1;
    g_MouseVisStack[0] = 0;
    g_MouseVisTop = 0;
    MouseMod_SetCursor(0);
#ifdef RE_ENHANCEMENTS
    s_systemX = s_systemY = -1;
#endif
    MouseMod_SetPosition(0, 0, -1);
    g_MouseMoved = 0;
    return 0;
}
RE_HOOK(0x004E97F2, MouseMod_Open);

void __cdecl MouseMod_Close(void)   // 004e9952
{
    g_MouseModRefs--;
    if (g_MouseModRefs == 0) {
        if (g_MouseSprite)
            g_MouseSpriteSvc->Destroy(&g_MouseSprite);
        g_MouseOpen = 0;
    }
}
RE_HOOK(0x004E9952, MouseMod_Close);

void __cdecl MouseMod_SetPosition(s32 x, s32 y, s32 buttons)   // 004e9993
{
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x >= g_MouseClampW)
        x = g_MouseClampW - 1;
    if (y >= g_MouseClampH)
        y = g_MouseClampH - 1;
    g_MouseX = x;
    g_MouseY = y;
    if (buttons != -1)
        g_MouseButtons = (u32)buttons;
    g_MouseDirty = 1;
#ifdef RE_ENHANCEMENTS
    if (s_systemX >= 0)                      // not when the shell opens: its cursor goes to the system's then
        MoveSystemCursor();
#endif
}
RE_HOOK(0x004E9993, MouseMod_SetPosition);

// Shows or hides the sprite according to the current top of the visibility stack.
static void ApplyVisibility(void)
{
    g_MouseLock = 1;
    if (g_MouseVisStack[g_MouseVisTop] != 0)
        g_MouseSpriteSvc->Show(g_MouseSprite);
    else
        g_MouseSpriteSvc->Hide(g_MouseSprite);
    g_MouseLock = 0;
}

// 004e9a09: shapes 0..2 (arrow, ...) are 8 bit bitmaps copied from the EXE tables.
void __cdecl MouseMod_SetCursor(s32 shape)
{
    if (shape < 0 || shape >= 3)
        return;
    if (g_MouseBitmapSvc->Create(&g_MouseBitmap, g_MouseShapeW[shape], g_MouseShapeH[shape], 0) != 0)
        return;
    if (g_MouseSpriteW != 0x10 || g_MouseSpriteH != 0x10) {
        if (g_MouseSpriteSvc->Create(&g_MouseSpriteTmp, 0x10, 0x10, 0) == 0) {
            g_MouseSpriteW = 0x10;
            g_MouseSpriteH = 0x10;
            if (g_MouseSprite)
                g_MouseSpriteSvc->Destroy(&g_MouseSprite);
            g_MouseSprite = g_MouseSpriteTmp;
            ApplyVisibility();
        }
    }
    g_MouseHotX = g_MouseShapeHotX[shape];
    g_MouseHotY = g_MouseShapeHotY[shape];
    Mem_Copy(g_MouseBitmap->bits, g_MouseShapePix + shape * 0x100, g_MouseShapeW[shape] * g_MouseShapeH[shape]);
    g_MouseBitmap->fmt24 = (intptr_t)RE_ADDR(0x0060AAD0);
    g_MouseSpriteSvc->SetImage(g_MouseSprite, g_MouseBitmap, 0);
    g_MouseSpriteSvc->Move(g_MouseSprite, g_MouseX - g_MouseHotX, g_MouseY - g_MouseHotY, 0);
    g_MouseBitmapSvc->Free(&g_MouseBitmap);
    g_MouseDirty = 1;
}
RE_HOOK(0x004E9A09, MouseMod_SetCursor);

// 004e9bcc: rect = part of the bitmap or 0.
s32 __cdecl MouseMod_SetCursorImage(InsaneBitmap* bitmap, s32* rect, s32 hotX, s32 hotY)
{
    s32 bw = bitmap->width, bh = bitmap->height;
    g_MouseHotX = hotX;
    g_MouseHotY = hotY;
    if (g_MouseSpriteW != bw || g_MouseSpriteH != bh) {
        if (g_MouseSpriteSvc->Create(&g_MouseSpriteTmp2, bw, bh, 0) == 0) {
            g_MouseSpriteW = bw;
            g_MouseSpriteH = bh;
            if (g_MouseSprite)
                g_MouseSpriteSvc->Destroy(&g_MouseSprite);
            g_MouseSprite = g_MouseSpriteTmp2;
            ApplyVisibility();
        }
    }
    g_MouseSpriteSvc->SetImage(g_MouseSprite, bitmap, rect);
    g_MouseSpriteSvc->Move(g_MouseSprite, g_MouseX - g_MouseHotX, g_MouseY - g_MouseHotY, 0);
    g_MouseDirty = 1;
    return 0;
}
RE_HOOK(0x004E9BCC, MouseMod_SetCursorImage);

static void PushVisible(s32 visible)
{
    g_MouseVisTop = (g_MouseVisTop < 0xf) ? g_MouseVisTop + 1 : 0;
    g_MouseVisStack[g_MouseVisTop] = visible;
}

void __cdecl MouseMod_Show(void)   // 004e9d03
{
    g_MouseLock = 1;
    g_MouseSpriteSvc->Show(g_MouseSprite);
    g_MouseLock = 0;
    PushVisible(1);
}
RE_HOOK(0x004E9D03, MouseMod_Show);

void __cdecl MouseMod_Hide(void)   // 004e9d62
{
    g_MouseLock = 1;
    g_MouseSpriteSvc->Hide(g_MouseSprite);
    g_MouseLock = 0;
    PushVisible(0);
}
RE_HOOK(0x004E9D62, MouseMod_Hide);

void __cdecl MouseMod_PopVisibility(void)   // 004e9dc1
{
    g_MouseVisTop = (g_MouseVisTop != 0) ? g_MouseVisTop - 1 : 0xf;
    ApplyVisibility();
}
RE_HOOK(0x004E9DC1, MouseMod_PopVisibility);

// 004e9e6f: mask bit 0x80 = report "-1" for coordinates that did not change since the last call.
// While the cursor is hidden the coordinates read -100.
void __cdecl MouseMod_GetState(s32* x, s32* y, u32* buttons, u32 mask)
{
    s32 cx = g_MouseX, cy = g_MouseY;
    if (g_MouseVisStack[g_MouseVisTop] == 0) {
        if (x)
            *x = -100;
        if (y)
            *y = -100;
    } else {
        if (mask & 0x80) {
            if (g_MouseGetLastX != cx || g_MouseGetLastY != cy) {
                if (x)
                    *x = cx;
                if (y)
                    *y = cy;
            } else {
                if (x)
                    *x = -1;
                if (y)
                    *y = -1;
            }
        } else {
            if (x)
                *x = cx;
            if (y)
                *y = cy;
        }
        g_MouseGetLastX = cx;
        g_MouseGetLastY = cy;
    }
    u32 held = g_MouseButtons;
    u32 pending = g_MousePending;
    g_MousePending = 0;
    if (buttons)
        *buttons = (held & ~mask) | (pending & mask);
}
RE_HOOK(0x004E9E6F, MouseMod_GetState);

// 004e9e33: waits until "a button is down" equals `pressed`.
void __cdecl MouseMod_WaitButton(s32 pressed)
{
    do {
        MouseMod_GetState(&g_MouseWaitX, &g_MouseWaitY, &g_MouseWaitB, 0);
    } while ((g_MouseWaitB != 0) != (pressed != 0));
}
RE_HOOK(0x004E9E33, MouseMod_WaitButton);

void __cdecl MouseMod_GetWheel(s32* z, u32 mask)   // 004e9f82
{
    s32 w = g_MouseWheel;
    if (g_MouseVisStack[g_MouseVisTop] == 0) {
        if (z)
            *z = -100;
        return;
    }
    if (mask & 0x80) {
        if (g_MouseGetLastZ != w) {
            if (z)
                *z = w;
        } else if (z) {
            *z = -1;
        }
    } else if (z) {
        *z = w;
    }
    g_MouseGetLastZ = w;
}
RE_HOOK(0x004E9F82, MouseMod_GetWheel);

u8 __cdecl MouseMod_IsVisible(void) { return (u8)g_MouseVisStack[g_MouseVisTop]; }   // 004ea002
RE_HOOK(0x004EA002, MouseMod_IsVisible);

s32 __cdecl MouseMod_HasMoved(void) { return g_MouseMoved; }   // 004ea013
RE_HOOK(0x004EA013, MouseMod_HasMoved);

// ---- tables ----
RE_VAR_DATA(0x00609E38, 0x10, void*[4], g_JoyModModule,
             {JoyMod_Register, JoyMod_Unregister, JoyMod_Startup, JoyMod_Shutdown});

RE_VAR_DATA(0x00609E48, 0x14, void*[5], g_JoyModTable,
             {JoyMod_GetPosition, JoyMod_Nop1, JoyMod_IsPresent, JoyMod_Nop3, JoyMod_WaitButton});

RE_VAR_DATA(0x0060AED0, 0x10, void*[4], g_MouseModModule,
             {MouseMod_Register, MouseMod_Unregister, MouseMod_Startup, MouseMod_Shutdown});

RE_VAR_DATA(0x0060AEE0, 0x20, void*[8], g_MouseModTable,
             {MouseMod_SetPosition, MouseMod_SetCursor, MouseMod_SetCursorImage, MouseMod_Show, MouseMod_Hide, MouseMod_PopVisibility,
             MouseMod_GetState, MouseMod_WaitButton});
