// WINDOWED: optional windowed mode (env RE_WINDOWED=1). Not original code; the default build path never
// reaches anything in this file.
//
// The original runs DirectDraw in exclusive full-screen mode: SetDisplayMode, a primary flip chain
// (primary + back buffer) and Flip. Windowed, the game keeps the same two-surface model but the chain is
// an OFFSCREEN complex flip chain of the game resolution and bit depth (DDSCL_NORMAL allows that; a
// primary flip chain would need exclusive mode):
//   g_d3d.primary    = front of the offscreen chain (what the game "shows"; the Fett shell and the cursor
//                      sprite draw into it with Lock, src/Libs/crazyBastard/source/videoRogue/Pcvidi.c)
//   g_d3d.backBuffer = its attached back buffer (D3D render target, z-buffer attached), unchanged code
// d3d_Flip still calls Flip on that chain (same front/back swap semantics as full screen); afterwards,
// and after every unlock of the front buffer, the front is Blt to the real desktop primary through a
// clipper on the main window. 16-bit surfaces on a 32-bit desktop are converted by the Blt.
//
// The main window (a full-screen WS_POPUP) gets a normal caption and is sized so its client area is the
// game mode. A subclass procedure in front of gsys_MainWndProc (which stays the original) repaints from
// the front buffer on WM_PAINT, shows the arrow cursor outside the client area (the original hides the
// cursor everywhere), and confines the cursor to the client area while the window is active.
//
// Mouse: the game reads DirectInput relative deltas (DISCL_NONEXCLUSIVE|DISCL_FOREGROUND) and draws its
// own cursor sprite, so the shell UI follows the deltas exactly as in full screen. The system cursor is
// invisible over the client area; ClipCursor keeps it (and the clicks Windows sees) inside the window, so
// a click can never land on another application while the game cursor is still inside.
// Focus loss: kept as the original. WM_ACTIVATEAPP clears g_AppActive, hal_EndFrame sleeps (the game
// pauses, sound stops, DirectInput drops the foreground mouse); d3d_Suspend / d3d_Resume are skipped
// (no display mode to restore, no exclusive level to re-take). The cursor clip is released on
// deactivation and taken again once the cursor is back over the client area of the active window.
//
// RE_ENHANCEMENTS: this mode is the default (RE_WINDOWED unset: starts full screen, 1: starts in a window, 0: the original
// exclusive mode). Full screen is a borderless window over the monitor with the menus in 4:3; Alt+Enter switches. The game
// goes on running without the focus: the deactivation is not passed on, the sound buffer is a global focus one (musyx/ds.c)
// and the input devices read as idle (gsys/gsys_input_di.c).
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "re/hook.h"
#include "windowed.h"
#include "re/replay.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

#define g_d3d    RE_GLOBAL(0x0073a500, D3DState)
#define g_ddraw  RE_GLOBAL(0x0072b580, DDrawState)

enum {
    DDSCL_NORMAL_ = 0x8,
    DDSD_CAPS_ = 0x1, DDSD_HEIGHT_ = 0x2, DDSD_WIDTH_ = 0x4, DDSD_BACKBUFFERCOUNT_ = 0x20, DDSD_PIXELFORMAT_ = 0x1000,
    DDSCAPS_COMPLEX_ = 0x8, DDSCAPS_FLIP_ = 0x10, DDSCAPS_OFFSCREENPLAIN_ = 0x40, DDSCAPS_PRIMARYSURFACE_ = 0x200,
    DDSCAPS_3DDEVICE_ = 0x2000, DDSCAPS_VIDEOMEMORY_ = 0x4000,
    DDPF_RGB_ = 0x40,
    DDBLT_WAIT_ = 0x01000000,
    DDERR_SURFACELOST__ = (int)0x887601C2,
    WIN_STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
};

// IDirectDrawClipper: dx_glue/dx.h declares only IUnknown; SetHWnd is method 8.
typedef struct ClipperVtbl_ {
    void* unknown[3];
    void* GetClipList;
    void* GetHWnd;
    void* Initialize;
    void* IsClipListChanged;
    void* SetClipList;
    HRESULT_(__stdcall* SetHWnd)(IDirectDrawClipper* self, u32 flags, HWND hwnd);
} ClipperVtbl_;

static int s_enabled = -1;
static HWND s_hwnd;
static WNDPROC s_origProc;
static IDirectDrawSurface4* s_primary;   // the real (desktop) primary surface
static IDirectDrawClipper* s_clipper;
static IDirectDrawSurface4* s_front;     // == g_d3d.primary while a mode is set; NULL otherwise
static u32 s_srcW, s_srcH;
static u32 s_winW, s_winH;               // size of the window, see windowed_SetPictureSize
static RECT s_lastDst;                   // where the picture was last shown
static int s_clipped;
static int s_positioned;
static LARGE_INTEGER s_lastPresent;
static int s_fullscreen;                 // borderless over the whole monitor (RE_ENHANCEMENTS)
static CRITICAL_SECTION s_lock;          // s_front against the WM_PAINT repaint on the window thread

int windowed_Enabled(void)
{
    if (s_enabled < 0) {
        char v[8];
        DWORD n = GetEnvironmentVariableA("RE_WINDOWED", v, sizeof(v));
        s_enabled = n > 0 && n < sizeof(v) && v[0] != '0';
#ifdef RE_ENHANCEMENTS
        if (n == 0)
            s_enabled = s_fullscreen = 1;
#endif
        if (s_enabled) {
            InitializeCriticalSection(&s_lock);
            re_Log("windowed: RE_WINDOWED set, running in a window (DDSCL_NORMAL)\n");
        }
    }
    return s_enabled;
}

static void UpdateClip(int want)
{
    if (want) {
        RECT r;
        POINT p = {0, 0};
        if (!GetClientRect(s_hwnd, &r) || !ClientToScreen(s_hwnd, &p))
            return;
        OffsetRect(&r, p.x, p.y);
        ClipCursor(&r);
        s_clipped = 1;
    } else if (s_clipped) {
        ClipCursor(NULL);
        s_clipped = 0;
    }
}

// Blt to the desktop. DirectDraw refuses the whole Blt (DDERR_INVALIDRECT) when dst reaches past the desktop's edge, as for a
// window partly off screen: only the part on the desktop is drawn. src NULL: black.
static HRESULT_ BltToDesktop(const RECT* dst, IDirectDrawSurface4* src, const RECT* srcRect, u32 flags)
{
    RECT desktop = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)}, d;
    if (!IntersectRect(&d, dst, &desktop))
        return 0;
    if (!src) {
        u32 fx[25] = {sizeof fx};   // DDBLTFX, dwFillColor 0
        return s_primary->lpVtbl->Blt(s_primary, (RECT_*)&d, NULL, NULL, 0x400 | flags, (void*)fx);   // DDBLT_COLORFILL
    }
    LONG dw = dst->right - dst->left, dh = dst->bottom - dst->top;
    LONG sw = srcRect->right - srcRect->left, sh = srcRect->bottom - srcRect->top;
    RECT s = {srcRect->left + MulDiv(d.left - dst->left, sw, dw), srcRect->top + MulDiv(d.top - dst->top, sh, dh),
              srcRect->left + MulDiv(d.right - dst->left, sw, dw), srcRect->top + MulDiv(d.bottom - dst->top, sh, dh)};
    if (IsRectEmpty(&s))
        return 0;
    return s_primary->lpVtbl->Blt(s_primary, (RECT_*)&d, src, (RECT_*)&s, flags, NULL);
}

// Where a picture goes in the window: as large as fits, in the middle. Full screen, 1280x1024 is 4:3 like on the monitors of
// the time.
void windowed_FitPicture(s32 clientW, s32 clientH, s32 srcW, s32 srcH, s32* x, s32* y, s32* w, s32* h)
{
    if (s_fullscreen && srcW * 3 < srcH * 4) {
        srcW = 4;
        srcH = 3;
    }
    *w = clientW;
    *h = clientH;
    if (clientW * srcH > clientH * srcW)
        *w = clientH * srcW / srcH;
    else
        *h = clientW * srcH / srcW;
    *x = (clientW - *w) / 2;
    *y = (clientH - *h) / 2;
}

// Blit the whole front buffer to the window's client area. `flags` DDBLT_WAIT from the game thread; 0 from
// WM_PAINT (a front buffer locked by the game thread then just fails with SURFACEBUSY).
static void PresentLocked(u32 flags)
{
    if (!s_front || !s_primary || !IsWindow(s_hwnd) || IsIconic(s_hwnd))
        return;
    RECT client;
    POINT p = {0, 0};
    if (!GetClientRect(s_hwnd, &client) || client.right <= 0 || client.bottom <= 0 || !ClientToScreen(s_hwnd, &p))
        return;
    RECT dst = {p.x, p.y, p.x + client.right, p.y + client.bottom};
    s32 x, y, w, h;
    windowed_FitPicture(client.right, client.bottom, (s32)s_srcW, (s32)s_srcH, &x, &y, &w, &h);
    dst = (RECT){p.x + x, p.y + y, p.x + x + w, p.y + y + h};
    if (!EqualRect(&dst, &s_lastDst) || flags == 0) {   // moved, or WM_PAINT: the bars around it are black
        RECT whole = {p.x, p.y, p.x + client.right, p.y + client.bottom};
        RECT bars[4] = {{whole.left, whole.top, dst.left, whole.bottom}, {dst.right, whole.top, whole.right, whole.bottom},
                        {dst.left, whole.top, dst.right, dst.top}, {dst.left, dst.bottom, dst.right, whole.bottom}};
        int ok = 1;
        for (int i = 0; i < 4; i++)
            if (bars[i].right > bars[i].left && bars[i].bottom > bars[i].top)
                ok &= BltToDesktop(&bars[i], NULL, NULL, flags) == 0;
        if (ok)
            s_lastDst = dst;
    }
    RECT src = {0, 0, (LONG)s_srcW, (LONG)s_srcH};
    HRESULT_ hr = BltToDesktop(&dst, s_front, &src, flags);
    static HRESULT_ lastError;
    if (hr && flags && hr != lastError)   // not from WM_PAINT, where a busy surface is normal
        re_Log("windowed: present failed %08x\n", (u32)hr);
    if (flags)
        lastError = hr;
    if (hr == DDERR_SURFACELOST__)
        g_ddraw.dd4->lpVtbl->RestoreAllSurfaces(g_ddraw.dd4);
}

static void SizeWindow(u32 w, u32 h);

#ifdef RE_ENHANCEMENTS
// Window thread. Full screen: no caption, over the monitor the window is on. Back: the caption and the old place.
static void SetFullscreen(int on)
{
    static RECT place;
    if (on) {
        GetWindowRect(s_hwnd, &place);
        MONITORINFO mi = {.cbSize = sizeof mi};
        GetMonitorInfoA(MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        s_fullscreen = 1;
        SetWindowLongA(s_hwnd, GWL_STYLE, (GetWindowLongA(s_hwnd, GWL_STYLE) & WS_VISIBLE) | (LONG)WS_POPUP);
        SetWindowPos(s_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED);
    } else {
        s_fullscreen = 0;
        SetWindowLongA(s_hwnd, GWL_STYLE, (GetWindowLongA(s_hwnd, GWL_STYLE) & WS_VISIBLE) | WIN_STYLE);
        if (s_positioned)
            SetWindowPos(s_hwnd, NULL, place.left, place.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        SizeWindow(s_winW ? s_winW : 640, s_winH ? s_winH : 480);
    }
    SetRectEmpty(&s_lastDst);   // paint the bars again
    InvalidateRect(s_hwnd, NULL, TRUE);
    re_Log("windowed: %s\n", on ? "full screen" : "window");
}
#endif

static LRESULT CALLBACK WindowedProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        EnterCriticalSection(&s_lock);
        PresentLocked(0);
        LeaveCriticalSection(&s_lock);
#ifdef RE_MODERN_RENDERER
        modern_Repaint();
#endif
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lParam) != HTCLIENT)
            return DefWindowProcA(hwnd, msg, wParam, lParam);   // arrow on the caption and borders
        if (!s_clipped && GetForegroundWindow() == hwnd)
            UpdateClip(1);
        break;                                                  // original: SetCursor(NULL)
    case WM_MOVE:
    case WM_SIZE:
        if (msg == WM_SIZE) {
            RECT wr;
            GetWindowRect(hwnd, &wr);
            re_Log("windowed: WM_SIZE client %ux%u window %ldx%ld at %ld,%ld\n", (u32)LOWORD(lParam), (u32)HIWORD(lParam),
                   wr.right - wr.left, wr.bottom - wr.top, wr.left, wr.top);
        }
        if (s_clipped)
            UpdateClip(1);
        break;
#ifdef RE_ENHANCEMENTS
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_SYSCHAR:
        if (wParam == VK_RETURN) {   // Alt+Enter; not on auto-repeat
            if (msg == WM_SYSKEYDOWN && !(lParam & 0x40000000))
                SetFullscreen(!s_fullscreen);
            return 0;
        }
        if (wParam == VK_F4 && msg == WM_SYSKEYDOWN) {   // Alt+F4: the original takes it for a key of the game
            PostMessageA(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
#endif
    case WM_ACTIVATEAPP:
        if (!wParam)
            UpdateClip(0);
#ifdef RE_ENHANCEMENTS
        if (!wParam)
            return 0;   // the game does not learn about it and goes on
#endif
        // Test replays (RE_INPUT) inject their input, so the game must not pause while the window lies in
        // the background: present every deactivation to the game as an activation.
        if (!wParam && re_ReplayActive())
            return CallWindowProcA(s_origProc, hwnd, msg, TRUE, lParam);
        break;
    case WM_DESTROY:
        UpdateClip(0);
        break;
    }
    return CallWindowProcA(s_origProc, hwnd, msg, wParam, lParam);
}

// Size the window so the client area is w x h. Centered the first time. From another thread (hal_SetMode on
// the game thread) asynchronously: the window thread may be waiting for the render lock that thread holds.
static void SizeWindow(u32 w, u32 h)
{
    if (s_fullscreen)
        return;
    MONITORINFO mi = {.cbSize = sizeof mi};
    GetMonitorInfoA(MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    const RECT work = mi.rcWork;
    RECT frame = {0, 0, 0, 0};
    AdjustWindowRectEx(&frame, (DWORD)GetWindowLongA(s_hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongA(s_hwnd, GWL_EXSTYLE));
    LONG maxW = work.right - work.left - (frame.right - frame.left), maxH = work.bottom - work.top - (frame.bottom - frame.top);
    if ((LONG)w > maxW && maxW > 0) {   // larger than the desktop: the picture is shown smaller
        h = (u32)MulDiv((int)h, maxW, (int)w);
        w = (u32)maxW;
    }
    if ((LONG)h > maxH && maxH > 0) {
        w = (u32)MulDiv((int)w, maxH, (int)h);
        h = (u32)maxH;
    }
    RECT r = {0, 0, (LONG)w, (LONG)h};
    AdjustWindowRectEx(&r, (DWORD)GetWindowLongA(s_hwnd, GWL_STYLE), FALSE, (DWORD)GetWindowLongA(s_hwnd, GWL_EXSTYLE));
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED;
    int x = 0, y = 0;
    if (s_positioned) {
        RECT now;   // where it is, but all of it on the desktop
        GetWindowRect(s_hwnd, &now);
        x = now.left;
        y = now.top;
        if (x > work.right - (r.right - r.left)) x = work.right - (r.right - r.left);
        if (y > work.bottom - (r.bottom - r.top)) y = work.bottom - (r.bottom - r.top);
        if (x < work.left) x = work.left;
        if (y < work.top) y = work.top;
    } else {
        x = work.left + ((work.right - work.left) - (r.right - r.left)) / 2;
        y = work.top + ((work.bottom - work.top) - (r.bottom - r.top)) / 2;
        if (x < work.left) x = work.left;
        if (y < work.top) y = work.top;
        s_positioned = 1;
    }
    if (GetWindowThreadProcessId(s_hwnd, NULL) != GetCurrentThreadId())
        flags |= SWP_ASYNCWINDOWPOS;
    SetWindowPos(s_hwnd, NULL, x, y, r.right - r.left, r.bottom - r.top, flags);
}

// From ddraw_Init (WinMain thread = window thread), in place of the exclusive cooperative level.
u32 windowed_Setup(void* hwnd)
{
    s_hwnd = (HWND)hwnd;
    LONG style = GetWindowLongA(s_hwnd, GWL_STYLE);
    SetWindowLongA(s_hwnd, GWL_STYLE, (style & WS_VISIBLE) | WIN_STYLE);
    if (!s_origProc)
        s_origProc = (WNDPROC)SetWindowLongA(s_hwnd, GWL_WNDPROC, (LONG)(LONG_PTR)WindowedProc);
    SizeWindow(640, 480);   // until d3d_SetMode knows the mode
#ifdef RE_ENHANCEMENTS
    if (s_fullscreen)
        SetFullscreen(1);
#endif
    return DDSCL_NORMAL_;
}

static void PixelFormatFor(DDPIXELFORMAT* pf, u32 bpp)
{
    memset(pf, 0, sizeof(*pf));
    pf->dwSize = sizeof(*pf);
    pf->dwFlags = DDPF_RGB_;
    pf->dwRGBBitCount = bpp;
    if (bpp == 15) {
        pf->dwRGBBitCount = 16;
        pf->dwRBitMask = 0x7c00, pf->dwGBitMask = 0x03e0, pf->dwBBitMask = 0x001f;
    } else if (bpp == 16) {
        pf->dwRBitMask = 0xf800, pf->dwGBitMask = 0x07e0, pf->dwBBitMask = 0x001f;
    } else {   // 24 / 32
        pf->dwRBitMask = 0xff0000, pf->dwGBitMask = 0x00ff00, pf->dwBBitMask = 0x0000ff;
    }
}

// From d3d_SetMode in place of the primary flip chain: create (once) the desktop primary with a clipper on the
// main window, size the window, and create the offscreen flip chain the game uses as primary + back buffer.
HRESULT_ windowed_CreateSurfaces(IDirectDraw4* dd4, u32 width, u32 height, u32 bpp, IDirectDrawSurface4** front)
{
    DDSURFACEDESC2 desc;
    HRESULT_ hr;
    if (!s_primary) {
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        desc.dwFlags = DDSD_CAPS_;
        desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE_;
        hr = dd4->lpVtbl->CreateSurface(dd4, &desc, &s_primary, NULL);
        if (hr) {
            re_Log("windowed: CreateSurface(primary) failed %08x\n", (u32)hr);
            s_primary = NULL;
            return hr;
        }
        hr = dd4->lpVtbl->CreateClipper(dd4, 0, &s_clipper, NULL);
        if (hr == 0) {
            ((ClipperVtbl_*)(void*)s_clipper->lpVtbl)->SetHWnd(s_clipper, 0, s_hwnd);
            s_primary->lpVtbl->SetClipper(s_primary, s_clipper);
        } else {
            re_Log("windowed: CreateClipper failed %08x\n", (u32)hr);
            s_clipper = NULL;
        }
    }
    SizeWindow(s_winW ? s_winW : width, s_winH ? s_winH : height);

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS_ | DDSD_BACKBUFFERCOUNT_ | DDSD_WIDTH_ | DDSD_HEIGHT_ | DDSD_PIXELFORMAT_;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN_ | DDSCAPS_FLIP_ | DDSCAPS_COMPLEX_ | DDSCAPS_3DDEVICE_ |
                          DDSCAPS_VIDEOMEMORY_;
    desc.dwBackBufferCount = 1;
    desc.dwWidth = width;
    desc.dwHeight = height;
    PixelFormatFor(&desc.ddpfPixelFormat, bpp);
    hr = dd4->lpVtbl->CreateSurface(dd4, &desc, front, NULL);
    if (hr) {
        re_Log("windowed: CreateSurface(%ux%u %u bpp offscreen flip chain) failed %08x\n", width, height, bpp, (u32)hr);
        return hr;
    }
    EnterCriticalSection(&s_lock);
    s_front = *front;
    s_srcW = width;
    s_srcH = height;
    LeaveCriticalSection(&s_lock);
    re_Log("windowed: %ux%u %u bpp\n", width, height, bpp);
    return 0;
}

void windowed_Resize(u32 width, u32 height)
{
    if (s_hwnd)
        SizeWindow(s_winW ? s_winW : width, s_winH ? s_winH : height);
}

void windowed_SetPictureSize(u32 width, u32 height)
{
    s_winW = width;
    s_winH = height;
}

void windowed_ReleaseDevice(void)
{
    EnterCriticalSection(&s_lock);
    s_front = NULL;
    LeaveCriticalSection(&s_lock);
}

// Full screen, Flip with DDFLIP_WAIT waits for the vertical blank (the game's frame limiter when vsync is on).
// An offscreen flip and a windowed Blt do not, so with vsync pace the presents to the display refresh rate.
void windowed_Pace(void)
{
    static LARGE_INTEGER freq;
    static LONGLONG period;
    if (!period) {
        DEVMODEA dm;
        memset(&dm, 0, sizeof(dm));
        dm.dmSize = sizeof(dm);
        u32 hz = EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm) ? dm.dmDisplayFrequency : 0;
        if (hz < 30 || hz > 240)
            hz = 60;
        QueryPerformanceFrequency(&freq);
        period = freq.QuadPart / hz;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    LONGLONG due = s_lastPresent.QuadPart + period;
    if (s_lastPresent.QuadPart && now.QuadPart < due) {
        LONGLONG ms = (due - now.QuadPart) * 1000 / freq.QuadPart;
        if (ms > 2)
            Sleep((DWORD)(ms - 2));
        do {
            QueryPerformanceCounter(&now);
        } while (now.QuadPart < due);
        s_lastPresent.QuadPart = due;
    } else {
        s_lastPresent = now;
    }
}

void windowed_PresentFlip(u32 vsync)
{
    if (vsync)
        windowed_Pace();
    windowed_Present();
}

// Screenshots without a virtual desktop: env RE_SHOT = "SEC[,SEC...]" (seconds after process start) and
// RE_SHOT_PATH = file prefix. At the first present at or after each time the front buffer is written to
// "<prefix>.<SEC>s.bmp" (24-bit). tools/run_game.sh --shot sets both and converts the files to PNG.
static int s_shotTimes[16], s_shotCount = -1, s_shotNext;

static double SecondsSinceStart(void)
{
    FILETIME created, exited, kernel, user, now;
    GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER a = {{created.dwLowDateTime, created.dwHighDateTime}};
    ULARGE_INTEGER b = {{now.dwLowDateTime, now.dwHighDateTime}};
    return (double)(b.QuadPart - a.QuadPart) / 1e7;
}

static u32 Channel(u32 px, u32 mask)   // the masked channel scaled to 0..255
{
    if (!mask)
        return 0;
    u32 shift = 0;
    while (!((mask >> shift) & 1))
        shift++;
    u32 max = mask >> shift;
    return ((px & mask) >> shift) * 255 / max;
}

static void WriteBmp(int sec, const u8* bgr, u32 w, u32 h);   // 24 bit, bottom row first

static void SaveShot(int sec)   // s_lock held
{
    const char* prefix = getenv("RE_SHOT_PATH");
    DDSURFACEDESC2 d;
    memset(&d, 0, sizeof d);
    d.dwSize = sizeof d;
    if (!prefix || !s_front || s_front->lpVtbl->Lock(s_front, NULL, &d, 1 /* DDLOCK_WAIT */, NULL) != 0)
        return;
    u32 w = d.dwWidth, h = d.dwHeight, bpp = d.ddpfPixelFormat.dwRGBBitCount / 8, row = (w * 3 + 3) & ~3u;
    u8* out = malloc(row * h);
    if (out) {
        for (u32 y = 0; y < h; y++) {
            const u8* src = (const u8*)d.lpSurface + (size_t)y * d.lPitch;
            u8* dst = out + (size_t)(h - 1 - y) * row;   // bottom-up
            for (u32 x = 0; x < w; x++) {
                u32 px = 0;
                memcpy(&px, src + x * bpp, bpp);
                dst[x * 3 + 0] = (u8)Channel(px, d.ddpfPixelFormat.dwBBitMask);
                dst[x * 3 + 1] = (u8)Channel(px, d.ddpfPixelFormat.dwGBitMask);
                dst[x * 3 + 2] = (u8)Channel(px, d.ddpfPixelFormat.dwRBitMask);
            }
        }
    }
    s_front->lpVtbl->Unlock(s_front, NULL);
    if (!out)
        return;
    WriteBmp(sec, out, w, h);
    free(out);
}

static void WriteBmp(int sec, const u8* bgr, u32 w, u32 h)
{
    const u32 row = (w * 3 + 3) & ~3u;
    char path[MAX_PATH];
    wsprintfA(path, "%s.%ds.bmp", getenv("RE_SHOT_PATH"), sec);
    BITMAPFILEHEADER fh = {0x4d42, (DWORD)(sizeof fh + sizeof(BITMAPINFOHEADER) + row * h), 0, 0,
                           (DWORD)(sizeof fh + sizeof(BITMAPINFOHEADER))};
    BITMAPINFOHEADER ih = {sizeof ih, (LONG)w, (LONG)h, 1, 24, BI_RGB, row * h, 0, 0, 0, 0};
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD n;
        WriteFile(f, &fh, sizeof fh, &n, NULL);
        WriteFile(f, &ih, sizeof ih, &n, NULL);
        WriteFile(f, bgr, row * h, &n, NULL);
        CloseHandle(f);
        re_Log("windowed: screenshot %s\n", path);
    }
}

int windowed_ShotDue(void)
{
    if (s_shotCount < 0) {
        s_shotCount = 0;
        const char* list = getenv("RE_SHOT");
        while (list && *list && s_shotCount < 16) {
            s_shotTimes[s_shotCount++] = atoi(list);
            list = strchr(list, ',');
            list = list ? list + 1 : NULL;
        }
    }
    if (s_shotNext < s_shotCount && SecondsSinceStart() >= s_shotTimes[s_shotNext])
        return s_shotTimes[s_shotNext++];
    return -1;
}

void windowed_SaveShot(int sec, const u32* rgba, u32 width, u32 height)
{
    const u32 row = (width * 3 + 3) & ~3u;
    u8* out = getenv("RE_SHOT_PATH") ? malloc(row * height) : NULL;
    if (!out)
        return;
    for (u32 y = 0; y < height; y++) {
        u8* dst = out + (height - 1 - y) * row;
        for (u32 x = 0; x < width; x++, rgba++, dst += 3) {
            dst[0] = (u8)(*rgba >> 16);
            dst[1] = (u8)(*rgba >> 8);
            dst[2] = (u8)*rgba;
        }
    }
    WriteBmp(sec, out, width, height);
    free(out);
}

static void MaybeShot(void)   // s_lock held
{
    for (int sec; (sec = windowed_ShotDue()) >= 0;)
        SaveShot(sec);
}

void windowed_Present(void)
{
    EnterCriticalSection(&s_lock);
    PresentLocked(DDBLT_WAIT_);
    MaybeShot();
    LeaveCriticalSection(&s_lock);
}

void windowed_Shutdown(void)
{
    EnterCriticalSection(&s_lock);
    s_front = NULL;
    if (s_primary) {
        s_primary->lpVtbl->Release(s_primary);
        s_primary = NULL;
    }
    if (s_clipper) {
        s_clipper->lpVtbl->Release(s_clipper);
        s_clipper = NULL;
    }
    LeaveCriticalSection(&s_lock);
    UpdateClip(0);
}
