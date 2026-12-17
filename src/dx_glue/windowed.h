// WINDOWED: optional windowed mode for the D3D6 backend (not original code). See windowed.c.
// Every call site in the decompiled code is guarded by windowed_Enabled() and marked `// WINDOWED:`;
// with RE_WINDOWED unset none of this runs and the hooked functions behave as the original.
#pragma once
#include "dx_glue/d3d.h"

int windowed_Enabled(void);                     // env RE_WINDOWED=1 (read once)
int windowed_Fullscreen(void);                  // borderless over the whole screen
u32 windowed_Setup(void* hwnd);                 // restyle + subclass the main window; returns DDSCL_NORMAL
HRESULT_ windowed_CreateSurfaces(IDirectDraw4* dd4, u32 width, u32 height, u32 bpp, IDirectDrawSurface4** front);
void windowed_SetPictureSize(u32 width, u32 height); // the window's size, if not that of the surfaces (wide screens)
void windowed_ReleaseDevice(void);              // before d3d_ReleaseDevice frees the flip chain
void windowed_PresentFlip(u32 vsync);           // after the (offscreen) Flip: pace, then show the front buffer
void windowed_Present(void);                    // after a CPU write to the front buffer (Fett shell, cursor)
void windowed_Resize(u32 width, u32 height);    // the window, to a picture of this size
void windowed_FitPicture(s32 clientW, s32 clientH, s32 srcW, s32 srcH, s32* x, s32* y, s32* w, s32* h);
void windowed_Pace(void);                       // wait for the next refresh
int  windowed_ShotDue(void);                    // RE_SHOT: the second that is due, or -1
void windowed_SaveShot(int sec, const u32* rgba, u32 width, u32 height);
void windowed_WriteBmp(int sec, const u8* bgr, u32 w, u32 h);   // 24 bit, bottom row first
void windowed_Shutdown(void);                   // before ddraw_Shutdown releases IDirectDraw4
