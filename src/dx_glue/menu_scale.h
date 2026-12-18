// RE_ENHANCEMENTS: menus at the resolution chosen in the options. Not original code; see menu_scale.c.
#pragma once
#include "re/hook.h"
#include "dx_glue/d3d.h"

#define g_menuScaleD3D RE_GLOBAL(0x0073a500, D3DState)

#ifdef RE_ENHANCEMENTS
void menuScale_Request(u32 width, u32 height);   // real size for the next mode changes; 0, 0: unscaled (missions)
void menuScale_Wide(int wide);                   // the next menu may be wider than 4:3
f32  menuScale_Aspect(void);                     // width / height of such a menu, 0: not now
void menuScale_ShellUpdate(u32 width, u32 height); // game thread, in the shell loop: switch at once if the size changed
void menuScale_EnterMission(u16* width, u16* height); // the resolution of the missions: in a window its size instead
void menuScale_LeaveMission(u16* width, u16* height); // the chosen one again
int  menuScale_Outdated(s32 width, s32 height);  // Pick would now choose another size for this mode
int  menuScale_Pick(s32 width, s32 height);      // d3d_SetMode: choose the real size for this mode; 1 if it changed
s32  menuScale_Width(void);                      // real size of the surfaces
s32  menuScale_Height(void);
void menuScale_Verts(D3DTLVERTEX* v, u32 count); // screen vertices, just before DrawPrimitive
void menuScale_Factors(f32* x, f32* y);          // what menuScale_Verts multiplies with
s32  menuScale_X(s32 x);
s32  menuScale_Y(s32 y);
void menuScale_FrontChanged(void);               // the front buffer was replaced by a flip or a new mode
IDirectDrawSurface4* menuScale_BeginLock(IDirectDrawSurface4* surf, int back); // the surface to lock instead of surf
IDirectDrawSurface4* menuScale_LockedSurface(void);   // surface handed out by the last BeginLock, NULL if surf itself
void menuScale_EndLock(int back);                // after the unlock: show the 640x480 picture
#else
static inline int  menuScale_Pick(s32 width, s32 height) { (void)width; (void)height; return 0; }
static inline s32  menuScale_Width(void) { return g_menuScaleD3D.width; }
static inline s32  menuScale_Height(void) { return g_menuScaleD3D.modeHeight; }
static inline void menuScale_Verts(D3DTLVERTEX* v, u32 count) { (void)v; (void)count; }
static inline void menuScale_Factors(f32* x, f32* y) { *x = *y = 1.0f; }
static inline s32  menuScale_X(s32 x) { return x; }
static inline s32  menuScale_Y(s32 y) { return y; }
static inline void menuScale_FrontChanged(void) {}
#endif
