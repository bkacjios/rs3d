// RE_ENHANCEMENTS: menus at the resolution chosen in the options. Not original code.
//
// The original runs every menu in 640x480 (table 0x5f0f40) and uses the chosen resolution only in missions. Menu positions,
// artwork and the shell's frame buffer code are all written for 640x480, so here the game goes on seeing a 640x480 mode and
// only the Direct3D backend knows the real size:
//   3D scenes and sprites  the screen vertices, viewports and clears are scaled, so they are drawn at full resolution;
//   the 2D shell           draws into a 640x480 surface in system memory (s_soft) in place of the front buffer. At each unlock it
//                          is copied to s_copy, a surface of the same size the card can stretch smoothly, and from there to
//                          the front buffer.
// Mission select and hangar are rooms in 3D: on a wide screen they show more to the sides, as missions do (menuScale_Wide).
// The 640 columns are then spread over the whole width, and g_halAspect puts that right.
// g_d3d.width / modeHeight and the g_hal sizes stay the game's 640x480. Glide is not scaled.
//
// With RE_MODERN_RENDERER the chosen resolution is for the full screen; in a window everything is drawn in the window's size
// (windowed_ClientSize). A mission starts with that size as its mode. If the window changes later, the mission keeps its mode,
// and its picture is scaled like that of the menus, in its own shape.
#include "dx_glue/menu_scale.h"
#ifdef RE_EDITOR
#include "editor/editor.h"
#endif

#ifdef RE_ENHANCEMENTS
#include <windows.h>
#include <string.h>
#include "windowed.h"
#include "pc/option_pages.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#include "vr/vr.h"
#endif

#define g_d3d           g_menuScaleD3D
RE_VAR(0x0072B580, DDrawState, g_ddraw);
RE_VAR(0x00657CB4, HANDLE, g_videoMutex);  // Pcvidi.c: held around every shell access to the frame buffer

u8 __fastcall d3d_SetMode(s16 width, s16 height, u32 bpp, s16 borderTop, s16 borderBottom, u32 vsync);

enum { DDSCAPS_OFFSCREENPLAIN_ = 0x40, DDSCAPS_SYSTEMMEMORY_ = 0x800, DDSCAPS_VIDEOMEMORY_ = 0x4000, DDBLT_WAIT_ = 0x01000000 };
enum { DDERR_SURFACELOST__ = (int)0x887601C2 };

static s32 s_wantW, s_wantH;             // requested real size, 0 = the size the game asks for
static s32 s_chosenW, s_chosenH;         // the pilot's resolution, 0 = not known yet
static int s_replaced;                   // a mission has the window's size instead of it
static s32 s_realW, s_realH;             // size of the current surfaces
static f32 s_scaleX = 1.0f, s_scaleY = 1.0f;
static int s_scaled;
static int s_wide;                       // menuScale_Wide
static f32 s_aspect;                     // menuScale_Aspect
static IDirectDrawSurface4 *s_soft, *s_copy;
static u32 s_softW, s_softH, s_softBpp, s_softGreen;
static int s_stale = 1;                  // the front buffer is newer than s_soft
static IDirectDrawSurface4* s_locked;

// The last pilot's resolution is saved for the next start: the first pictures come before any pilot is read, and in full
// screen the monitor would change to 640x480 for them and then to the pilot's.
static void LoadChosen(void)
{
    static int done;
    DWORD w, h;
    if (done)
        return;
    done = 1;
    if (!s_chosenW && option_Load("PictureWidth", REG_DWORD, &w, sizeof w) && option_Load("PictureHeight", REG_DWORD, &h, sizeof h) &&
        w >= 640 && h >= 480 && w <= 16384 && h <= 16384) {
        s_chosenW = (s32)w;
        s_chosenH = (s32)h;
    }
}

static void SaveChosen(void)
{
    static s32 savedW, savedH;
    if (g_CurrentPlayer < 0 || (s_chosenW == savedW && s_chosenH == savedH))   // g_CurrentPlayer
        return;
#ifdef RE_EDITOR
    if (editor_Enabled())                // its pilot has the defaults
        return;
#endif
    const DWORD w = (DWORD)s_chosenW, h = (DWORD)s_chosenH;
    option_Save("PictureWidth", REG_DWORD, &w, sizeof w);
    option_Save("PictureHeight", REG_DWORD, &h, sizeof h);
    savedW = s_chosenW;
    savedH = s_chosenH;
}

void menuScale_Request(u32 width, u32 height)
{
    s_wantW = (s32)width;
    s_wantH = (s32)height;
    if (width && height) {
        s_chosenW = (s32)width;
        s_chosenH = (s32)height;
        SaveChosen();
    }
}

void menuScale_Wide(int wide) { s_wide = wide; }
f32 menuScale_Aspect(void) { return s_aspect; }

void menuScale_EnterMission(u16* width, u16* height)
{
    u32 w, h;
    menuScale_Request(0, 0);
    s_chosenW = *width;
    s_chosenH = *height;
    if (!windowed_ClientSize(&w, &h))
        return;
    if (w * 3 < h * 4)                   // the game can show more to the sides, but not above and below
        h = w * 3 / 4;
    *width = (u16)w;
    *height = (u16)h;
    s_replaced = 1;
}

void menuScale_LeaveMission(u16* width, u16* height)
{
    if (s_replaced) {
        *width = (u16)s_chosenW;
        *height = (u16)s_chosenH;
    }
    s_replaced = 0;
}

// The real size for a mode of the game; 1 if it is another one.
static int RealSize(s32 width, s32 height, s32* realW, s32* realH)
{
    u32 windowW, windowH;
    const int window = windowed_ClientSize(&windowW, &windowH);
    s32 w = window ? (s32)windowW : s_wantW, h = window ? (s32)windowH : s_wantH;
    *realW = width;
    *realH = height;
#ifdef RE_VR
    if (s_wide && vr_EyeSize(realW, realH))   // the rooms and cutscenes are around the player
        return 1;
#endif
    if (s_wantW == 0) {                  // a mission
#ifdef RE_VR
        if (vr_EyeSize(realW, realH))
            return 1;
#endif
#ifdef RE_MODERN_RENDERER
        if (!window) {
            w = s_chosenW;
            h = s_chosenH;
        }
        if (g_halDriverType != HAL_DRIVER_MODERN || !windowed_Enabled() || w <= 0 || h <= 0 || (w == width && h == height))
            return 0;
#ifdef RE_EDITOR
        // Editing: as large as it takes to cover the editor's scene (editor_CoverPicture), not the window: no more
        // pixels than are seen.
        int ex, ey, ew, eh;
        if (editor_SceneRect(&ex, &ey, &ew, &eh) && ew >= 64 && eh >= 64) {
            w = ew;
            h = eh;
            if (w * height > h * width)
                h = (w * height + width / 2) / width;
            else
                w = (h * width + height / 2) / height;
            *realW = w;
            *realH = h;
            return w != width || h != height;
        }
#endif
        if (w * height > h * width)
            w = (h * width + height / 2) / height;
        else
            h = (w * height + width / 2) / width;
        *realW = w;
        *realH = h;
        return w != width || h != height;
#else
        return 0;
#endif
    }
#ifdef RE_SMALL
    // The screen is smaller than the menus' 640x480: only the rooms in 3D are drawn in its size, and so to its sides.
    if (s_wide && window && w * 3 > h * 4) {
        *realW = w;
        *realH = h;
        return 1;
    }
#endif
    if (w <= width || h < height)        // never smaller than what the menu was made for
        return 0;
    if (s_wide && w * 3 > h * 4) {
    } else if (windowed_Enabled()) {     // the other menus are 4:3: the window shows them in the middle
        if (w * 3 > h * 4)
            w = h * 4 / 3;
        else if (window)
            h = w * 3 / 4;
    }
    *realW = w;
    *realH = h;
    return 1;
}

int menuScale_Outdated(s32 width, s32 height)
{
    s32 w, h;
    RealSize(width, height, &w, &h);
    return w != s_realW || h != s_realH;
}

int menuScale_Pick(s32 width, s32 height)
{
    s32 w, h;
    LoadChosen();
    const int scale = RealSize(width, height, &w, &h);
    if (windowed_Enabled()) {            // for the full screen
        if (s_chosenW >= 640 && s_chosenH >= 480)
            windowed_SetPictureSize((u32)s_chosenW, (u32)s_chosenH);
        else if (s_chosenW)
            windowed_SetPictureSize(640, 480);
        else
            windowed_SetPictureSize(0, 0);   // not known yet: over the monitor as it is
    }
    int changed = w != s_realW || h != s_realH;
    s_realW = w;
    s_realH = h;
    s_scaled = scale;
    s_scaleX = (f32)w / (f32)width;
    s_scaleY = (f32)h / (f32)height;
    const f32 aspect = s_wide && option_WideScreen() && s_wantW && scale && w * 3 > h * 4 ? (f32)w / (f32)h : 0.0f;
    if (aspect != s_aspect && s_wantW)   // also when the window changes; a new mode sets it again (hal_InitCommon)
        g_halAspect = aspect != 0.0f ? aspect : 1.3333334f;
    s_aspect = aspect;
    if (changed)
        s_stale = 1;
    return changed;
}

s32 menuScale_Width(void) { return s_realW; }
s32 menuScale_Height(void) { return s_realH; }
s32 menuScale_X(s32 x) { return s_scaled ? (s32)((f32)x * s_scaleX) : x; }
s32 menuScale_Y(s32 y) { return s_scaled ? (s32)((f32)y * s_scaleY) : y; }
void menuScale_FrontChanged(void) { s_stale = 1; }

void menuScale_Factors(f32* x, f32* y)
{
    *x = s_scaled ? s_scaleX : 1.0f;
    *y = s_scaled ? s_scaleY : 1.0f;
}

void menuScale_Verts(D3DTLVERTEX* v, u32 count)
{
    if (!s_scaled)
        return;
    for (u32 i = 0; i < count; i++) {
        v[i].sx *= s_scaleX;
        v[i].sy *= s_scaleY;
    }
}

static HRESULT_ Copy(IDirectDrawSurface4* dst, IDirectDrawSurface4* src)
{
    HRESULT_ hr = dst->lpVtbl->Blt(dst, NULL, src, NULL, DDBLT_WAIT_, NULL);
    if (hr == DDERR_SURFACELOST__) {
        g_ddraw.dd4->lpVtbl->RestoreAllSurfaces(g_ddraw.dd4);
        hr = dst->lpVtbl->Blt(dst, NULL, src, NULL, DDBLT_WAIT_, NULL);
    }
    return hr;
}

// Between surfaces of different size, through s_copy if there is one.
static void Stretch(IDirectDrawSurface4* dst, IDirectDrawSurface4* src)
{
    if (s_copy && Copy(s_copy, src) == 0 && Copy(dst, s_copy) == 0)
        return;
    Copy(dst, src);
}

static void Free(IDirectDrawSurface4** s)
{
    if (*s)
        (*s)->lpVtbl->Release(*s);
    *s = NULL;
}

// s_soft and s_copy in the game's size and the front buffer's pixel format.
static int EnsureSurfaces(IDirectDrawSurface4* like)
{
    DDSURFACEDESC2 desc;
    memset(&desc, 0, sizeof desc);
    desc.dwSize = sizeof desc;
    if (like->lpVtbl->GetSurfaceDesc(like, &desc) != 0)
        return 0;
    DDPIXELFORMAT pf = desc.ddpfPixelFormat;
    u32 w = (u32)(s32)g_d3d.width, h = (u32)(s32)g_d3d.modeHeight;
    if (s_soft && s_softW == w && s_softH == h && s_softBpp == pf.dwRGBBitCount && s_softGreen == pf.dwGBitMask)
        return 1;
    Free(&s_copy);
    Free(&s_soft);
    memset(&desc, 0, sizeof desc);
    desc.dwSize = sizeof desc;
    desc.dwFlags = 0x1007;   // CAPS | HEIGHT | WIDTH | PIXELFORMAT
    desc.dwWidth = w;
    desc.dwHeight = h;
    desc.ddpfPixelFormat = pf;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN_ | DDSCAPS_SYSTEMMEMORY_;
    HRESULT_ hr = g_ddraw.dd4->lpVtbl->CreateSurface(g_ddraw.dd4, &desc, &s_soft, NULL);
    if (hr) {
        re_Log("menu scale: CreateSurface failed %08x\n", (u32)hr);
        s_soft = NULL;
        return 0;
    }
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN_ | DDSCAPS_VIDEOMEMORY_;
    if (g_ddraw.dd4->lpVtbl->CreateSurface(g_ddraw.dd4, &desc, &s_copy, NULL) != 0)
        s_copy = NULL;       // works without, less smooth
    s_softW = w;
    s_softH = h;
    s_softBpp = pf.dwRGBBitCount;
    s_softGreen = pf.dwGBitMask;
    s_stale = 1;
    return 1;
}

IDirectDrawSurface4* menuScale_BeginLock(IDirectDrawSurface4* surf, int back)
{
    s_locked = NULL;
    if (!s_scaled || !EnsureSurfaces(surf))
        return surf;
    if (back || s_stale) {
        Stretch(s_soft, surf);
        s_stale = back != 0;   // s_soft now holds the back buffer: read the front again next time
    }
    return s_locked = s_soft;
}

IDirectDrawSurface4* menuScale_LockedSurface(void) { return s_locked; }

void menuScale_EndLock(int back)
{
    if (s_locked && !back)   // the back buffer is only read (hal_CaptureScreen)
        Stretch(g_d3d.primary, s_locked);
    s_locked = NULL;
}

// The pilot's resolution is applied when a pilot logs in or leaves the options, in the middle of the shell loop. Only the
// backend changes mode: the shell keeps its 640x480 picture, and everything else is set up again when the shell is left.
void menuScale_ShellUpdate(u32 width, u32 height)
{
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN && ((s32)width != s_wantW || (s32)height != s_wantH ||
                                                 modern_OptionsPending() || modern_SizePending())) {
        if (g_videoMutex)
            WaitForSingleObject(g_videoMutex, INFINITE);
        menuScale_Request(width, height);
        modern_ShellResize();
        if (g_videoMutex)
            ReleaseMutex(g_videoMutex);
        return;
    }
#endif
    if (g_halDriverType != 1 || ((s32)width == s_wantW && (s32)height == s_wantH))
        return;
    // The cursor sprite is drawn from a timer thread.
    if (g_videoMutex)
        WaitForSingleObject(g_videoMutex, INFINITE);
    s32 oldW = s_wantW, oldH = s_wantH;
    s16 w = g_d3d.width, h = g_d3d.height, top = g_d3d.borderTop, bottom = g_d3d.borderBottom;
    u32 bpp = g_d3d.bpp, vsync = (g_d3d.flags >> 1) & 1;
    // The picture on screen, to show it again in the new size.
    int kept = EnsureSurfaces(g_d3d.primary);
    if (kept && s_stale)
        Stretch(s_soft, g_d3d.primary);
    else if (kept && !s_scaled)
        Copy(s_soft, g_d3d.primary);
    menuScale_Request(width, height);
    if (!d3d_SetMode(w, h, bpp, top, bottom, vsync)) {
        re_Log("menu scale: %ux%u failed, back to %dx%d\n", width, height, oldW, oldH);
        g_d3d.width = -1;      // nothing left to release
        menuScale_Request(0, 0);
        d3d_SetMode(w, h, bpp, top, bottom, vsync);
        menuScale_Request(width, height);   // do not try again until the setting changes
    }
    if (kept) {
        s_locked = s_soft;
        menuScale_EndLock(0);
        s_stale = 0;
        if (windowed_Enabled())
            windowed_Present();
    }
    if (g_videoMutex)
        ReleaseMutex(g_videoMutex);
}
#endif
