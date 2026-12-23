// Direct3D 6 backend: render-state helpers and flip (d3d.c, 0x00578c10, 0x0057b640..0x0057b860).
// The state block lives in the original image (g_menuScaleD3D at 0073a500, g_ddraw at 0072b580).
#include "re/hook.h"
#include "dx_glue/d3d.h"
#include "windowed.h"   // WINDOWED: optional windowed mode (env RE_WINDOWED)
#include "dx_glue/menu_scale.h"   // RE_ENHANCEMENTS: menus at the chosen resolution

RE_VAR(0x0072B580, DDrawState, g_ddraw);
#define g_halWidth  RE_GLOBAL(0x007907e0, s16)
#define g_halHeight RE_GLOBAL(0x007907e2, s16)

// 0057b860: eye-space z -> 0..1 between the near and far planes (used for vertex fog).
f32 __stdcall d3d_NormalizeZ(f32 z)
{
    return (z - g_menuScaleD3D.zNear) / (g_menuScaleD3D.zFar - g_menuScaleD3D.zNear);
}
RE_HOOK(0x0057B860, d3d_NormalizeZ);

enum {
    D3DRENDERSTATE_ZWRITEENABLE = 0x0e,
    D3DRENDERSTATE_SRCBLEND = 0x13,
    D3DRENDERSTATE_DESTBLEND = 0x14,
    D3DRENDERSTATE_ZFUNC = 0x17,
    D3DRENDERSTATE_ALPHABLENDENABLE = 0x1b,
    D3DRENDERSTATE_FOGCOLOR = 0x22,
    D3DRENDERSTATE_FOGTABLEMODE = 0x23,
    D3DRENDERSTATE_FOGTABLESTART = 0x24,
    D3DRENDERSTATE_FOGTABLEEND = 0x25
};
enum { D3D_FLAG_VSYNC = 2 };
enum { DDERR_SURFACELOST_ = (int)0x887601C2 };

static inline void SetRS(u32 state, u32 value)
{
    g_menuScaleD3D.device->lpVtbl->SetRenderState(g_menuScaleD3D.device, state, value);
}

static inline u32 FloatBits(f32 f)
{
    union { f32 f; u32 u; } c;
    c.f = f;
    return c.u;
}

// 00578c10: page flip. DDFLIP_WAIT (1) with vsync, or WAIT|NOVSYNC (9) without; if the surfaces
// were lost (e.g. alt-tab) restore them and let the next frame redraw.
void d3d_Flip(void)
{
    int hr;
    if (g_menuScaleD3D.flags & D3D_FLAG_VSYNC)
        hr = g_menuScaleD3D.primary->lpVtbl->Flip(g_menuScaleD3D.primary, NULL, 1);
    else
        hr = g_menuScaleD3D.primary->lpVtbl->Flip(g_menuScaleD3D.primary, NULL, 9);
    if (hr == DDERR_SURFACELOST_)
        g_ddraw.dd4->lpVtbl->RestoreAllSurfaces(g_ddraw.dd4);
    menuScale_FrontChanged();
    // WINDOWED: the flip swapped the offscreen chain; show its new front in the window.
    if (windowed_Enabled())
        windowed_PresentFlip(g_menuScaleD3D.flags & D3D_FLAG_VSYNC);
}
RE_HOOK(0x00578C10, d3d_Flip);

// 0057b640 DLOP_CLEAR: clear colour and/or depth over the whole mode (including borders).
// Layout of HalDLClear: +1 clear colour, +2 clear depth, +4..+7 r,g,b,a. Depth is only cleared
// if a z-buffer is in use. Colour is ARGB.
void __fastcall d3d_Clear(HalDLClear* cmd)
{
    D3DRECT_ rect;
    rect.x1 = 0;
    rect.y1 = 0;
    rect.x2 = menuScale_Width();
    rect.y2 = menuScale_Height();
    u32 flags = cmd->clearColor != 0;     // D3DCLEAR_TARGET
    if (cmd->clearDepth && g_menuScaleD3D.useZBuffer)
        flags |= 2;                       // D3DCLEAR_ZBUFFER
    u32 argb = ((u32)cmd->a << 24) | ((u32)cmd->r << 16) | ((u32)cmd->g << 8) | cmd->b;
    g_menuScaleD3D.viewport->lpVtbl->Clear2(g_menuScaleD3D.viewport, 1, &rect, flags, argb, 1.0f, 0);
}
RE_HOOK(0x0057B640, d3d_Clear);

// 0057b6d0 DLOP_DEPTH: z test and z write; no-op without a z-buffer. Test on = D3DCMP_LESSEQUAL (4)
// if the device reports the ZTEST raster cap (0x8), else D3DCMP_LESS (2); test off = D3DCMP_ALWAYS (8).
void __fastcall d3d_SetDepthState(u8 zTest, u8 zWrite)
{
    if (!g_menuScaleD3D.useZBuffer)
        return;
    u32 mask = (g_menuScaleD3D.hal_caps.dpcTriCaps.dwRasterCaps & 8) ? 0xfffffffcu : 0xfffffffau;
    u32 zfunc = (zTest ? mask : 0u) + 8;   // 8-4 = 4, 8-6 = 2, or 8
    SetRS(D3DRENDERSTATE_ZFUNC, zfunc);
    SetRS(D3DRENDERSTATE_ZWRITEENABLE, zWrite != 0);
}
RE_HOOK(0x0057B6D0, d3d_SetDepthState);

// 0057b720
void d3d_AlphaBlendOff(void)
{
    SetRS(D3DRENDERSTATE_ALPHABLENDENABLE, 0);
}
RE_HOOK(0x0057B720, d3d_AlphaBlendOff);

// 0057b730: alpha blend; SRC=SRCALPHA(5), DEST=INVSRCALPHA(6) unless the device cannot do it
// (noAdditive: blend factors stay whatever the additive path left).
void d3d_AlphaBlendOn(void)
{
    if (!g_menuScaleD3D.noAdditive) {
        SetRS(D3DRENDERSTATE_SRCBLEND, 5);
        SetRS(D3DRENDERSTATE_DESTBLEND, 6);
    }
    SetRS(D3DRENDERSTATE_ALPHABLENDENABLE, 1);
}
RE_HOOK(0x0057B730, d3d_AlphaBlendOn);

// 0057b770: fog colour, opaque ARGB.
void __fastcall d3d_SetFogColor(u8 r, u8 g, u8 b)
{
    SetRS(D3DRENDERSTATE_FOGCOLOR, 0xff000000u | ((u32)r << 16) | ((u32)g << 8) | b);
}
RE_HOOK(0x0057B770, d3d_SetFogColor);

// 0057b7b0: fogEnd is stored as 32/end + start (the HAL passes a density-like value).
void __stdcall d3d_SetFogRange(f32 start, f32 end)
{
    g_menuScaleD3D.fogStart = start;
    g_menuScaleD3D.fogEnd = 32.0f / end + start;
}
RE_HOOK(0x0057B7B0, d3d_SetFogRange);

// 0057b7d0: apply fog for the current viewport. With vertexFog (always 1 in practice) fog is
// computed per vertex into the specular alpha: start/end are normalised z values and fogScale
// maps (z - startZ) to 0..255. Otherwise fall back to device table fog.
void __fastcall d3d_ApplyFog(HalDLViewport*)
{
    if (!g_menuScaleD3D.vertexFog) {
        SetRS(D3DRENDERSTATE_FOGTABLEMODE, 3); // D3DFOG_LINEAR
        SetRS(D3DRENDERSTATE_FOGTABLESTART, FloatBits(g_menuScaleD3D.fogStart));
        SetRS(D3DRENDERSTATE_FOGTABLEEND, FloatBits(g_menuScaleD3D.fogEnd));
        return;
    }
    g_menuScaleD3D.fogStartZ = d3d_NormalizeZ(g_menuScaleD3D.fogStart);
    g_menuScaleD3D.fogEndZ = d3d_NormalizeZ(g_menuScaleD3D.fogEnd);
    g_menuScaleD3D.fogScale = 255.0f / (g_menuScaleD3D.fogEndZ - g_menuScaleD3D.fogStartZ);
}
RE_HOOK(0x0057B7D0, d3d_ApplyFog);

RE_FUNC(0x00573010, void, __fastcall, d3dtex_MaskToShiftBits, (u8* outShift, u8* outBits, u32 mask));
#define g_d3dBackLocked RE_GLOBAL(0x006d26e9, u8)

// 0057c3b0: lock the primary or back buffer and describe it in `info` (HalFrameBufferInfo). Returns 1 on success.
// The first-pixel pointer is lpSurface plus borderTop rows; the GOG/Steam EXE patches the row offset to 0.
u8 __fastcall d3d_LockFrameBuffer(u8 back, HalFrameBufferInfo* info)
{
    DDSURFACEDESC2 desc;
    IDirectDrawSurface4* surf = back ? g_menuScaleD3D.backBuffer : g_menuScaleD3D.primary;

#ifdef RE_ENHANCEMENTS
    surf = menuScale_BeginLock(surf, back);
#endif
    desc.dwSize = sizeof(DDSURFACEDESC2);
    if (surf->lpVtbl->Lock(surf, NULL, &desc, 1 /* DDLOCK_WAIT */, NULL) != 0)
        return 0;

    info->width = g_halWidth;
    info->height = g_halHeight;
    info->bpp = (u8)desc.ddpfPixelFormat.dwRGBBitCount;
    info->type = 4;
    d3dtex_MaskToShiftBits(&info->rShift, &info->rBits, desc.ddpfPixelFormat.dwRBitMask);
    d3dtex_MaskToShiftBits(&info->gShift, &info->gBits, desc.ddpfPixelFormat.dwGBitMask);
    d3dtex_MaskToShiftBits(&info->bShift, &info->bBits, desc.ddpfPixelFormat.dwBBitMask);
    if (desc.ddpfPixelFormat.dwFlags & 1 /* DDPF_ALPHAPIXELS */) {
        d3dtex_MaskToShiftBits(&info->aShift, &info->aBits, desc.ddpfPixelFormat.dwRGBAlphaBitMask);
    } else {
        info->aBits = 0;
        info->aShift = 0;
    }

    if (desc.dwFlags & 0x1ff9ee)
        info->pitch = desc.lPitch;
    else
        info->pitch = (s32)((u32)info->width * info->bpp) / 8;

    // Original bug: the Fett shell (Pcvidi.c, Video_Init) treats this as a full 480-row screen. It restarts on the
    // level select (state 1 of 0x5f0f40: 340 rows + 70 / 70 borders) after a won mission, so rows 410..479 land up
    // to 70 rows past the surface and overwrite the heap. The GOG/Steam EXE fixes it by dropping the offset.
#if defined(RE_FIXES) || defined(RE_GOG)
    const s32 rowOffset = 0;
#else
    const s32 rowOffset = g_menuScaleD3D.borderTop;
#endif
    info->pixels = (u8*)desc.lpSurface + rowOffset * info->pitch;
    g_d3dBackLocked = back;
    return 1;
}
RE_HOOK(0x0057C3B0, d3d_LockFrameBuffer);

// 0057c4b0: unlock the surface locked by d3d_LockFrameBuffer.
u8 d3d_UnlockFrameBuffer(void)
{
    IDirectDrawSurface4* surf = g_d3dBackLocked ? g_menuScaleD3D.backBuffer : g_menuScaleD3D.primary;
#ifdef RE_ENHANCEMENTS
    if (menuScale_LockedSurface()) {
        surf = menuScale_LockedSurface();
        u8 ok = surf->lpVtbl->Unlock(surf, NULL) == 0;
        menuScale_EndLock(g_d3dBackLocked);
        if (windowed_Enabled() && !g_d3dBackLocked)
            windowed_Present();
        return ok;
    }
#endif
    // WINDOWED: CPU writes to the front buffer (Fett shell, cursor sprite) are on screen at once in full screen;
    // show them in the window too.
    if (windowed_Enabled()) {
        u8 ok = surf->lpVtbl->Unlock(surf, NULL) == 0;
        if (!g_d3dBackLocked)
            windowed_Present();
        return ok;
    }
    return surf->lpVtbl->Unlock(surf, NULL) == 0;
}
RE_HOOK(0x0057C4B0, d3d_UnlockFrameBuffer);

// ---- Device lifetime, mode switching and gamma (0x0057c120..0x0057c3a1) ----
#include <math.h>
#include <windows.h>

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00587A10, void, __fastcall, gsys_LogLine, (const char* text));
RE_FUNC(0x00583880, u8, __cdecl, hmap_Init, (void));
RE_FUNC(0x005838F0, void, __cdecl, hmap_Shutdown, (void));
u8 __fastcall d3d_SetMode(s16 width, s16 height, u32 bpp, s16 borderTop, s16 borderBottom, u32 vsync);
RE_VAR(0x00796628, void *, g_hMainWnd);

// 0057c120: EnumZBufferFormats callback. Keeps the deepest z-buffer format (with the TNT quirk only
// one matching the display depth) and copies its DDPIXELFORMAT to `ctx`. Always continues.
HRESULT_ __stdcall d3d_EnumZBufferCallback(DDPIXELFORMAT* pf, void* ctx)
{
    if (pf->dwFlags & 0x400 /* DDPF_ZBUFFER */) {
        u32 depth = pf->dwRGBBitCount;
        if (g_menuScaleD3D.zBufferDepth < depth) {
            if (!(g_menuScaleD3D.flags & 0x80) || g_menuScaleD3D.bpp == depth) {
                g_menuScaleD3D.zBufferDepth = depth;
                *(DDPIXELFORMAT*)ctx = *pf;
            }
        }
    }
    return 1;
}
RE_HOOK(0x0057C120, d3d_EnumZBufferCallback);

// 0057c170: release viewport, device, Direct3D and the primary surface.
void d3d_ReleaseDevice(void)
{
    // WINDOWED: stop presenting from the flip chain released below.
    if (windowed_Enabled())
        windowed_ReleaseDevice();
    g_menuScaleD3D.viewport->lpVtbl->Release(g_menuScaleD3D.viewport);
    g_menuScaleD3D.device->lpVtbl->Release(g_menuScaleD3D.device);
    g_menuScaleD3D.d3d->lpVtbl->Release(g_menuScaleD3D.d3d);
    g_menuScaleD3D.primary->lpVtbl->Release(g_menuScaleD3D.primary);
}
RE_HOOK(0x0057C170, d3d_ReleaseDevice);

// 0057c1a0: allocate the vertex buffers, init the heightmap and set the mode. `p7` is unused.
u32 __fastcall d3d_Init(u16 width, u16 height, u16 bpp, s16 borderTop, s16 borderBottom, u32 vsync, u32 p7)
{
    (void)p7;
    g_menuScaleD3D.clipVerts = gsys_malloc(0x28000, 0x80);
    if (!g_menuScaleD3D.clipVerts) {
        gsys_LogLine((const char*)RE_ADDR(0x0063D6F0));      // "Fatal: Could not allocate memory."
        return 0;
    }
    g_menuScaleD3D.tlVerts = gsys_malloc(0x20000, 0x80);
    if (!g_menuScaleD3D.tlVerts) {
        gsys_free(g_menuScaleD3D.clipVerts);
        gsys_LogLine((const char*)RE_ADDR(0x0063D6F0));
        return 0;
    }
    if (!hmap_Init()) {
        gsys_LogLine((const char*)RE_ADDR(0x0063D714));      // "Fatal: Could not initialize heightmap subsystem."
        return 0;
    }
    g_menuScaleD3D.width = -1;
    return d3d_SetMode(width, height, bpp, borderTop, borderBottom, vsync) != 0;
}
RE_HOOK(0x0057C1A0, d3d_Init);

// 0057c240
void d3d_Shutdown(void)
{
    d3d_ReleaseDevice();
    g_ddraw.dd4->lpVtbl->RestoreDisplayMode(g_ddraw.dd4);
    hmap_Shutdown();
    gsys_free(g_menuScaleD3D.clipVerts);
    gsys_free(g_menuScaleD3D.tlVerts);
}
RE_HOOK(0x0057C240, d3d_Shutdown);

// 0057c270 / 0057c2a0: app deactivated (windowed, desktop mode) / reactivated (exclusive fullscreen,
// 0xc11 = FULLSCREEN|EXCLUSIVE|ALLOWREBOOT|NOWINDOWCHANGES? and the game mode again).
void d3d_Suspend(void)
{
    // WINDOWED: no display mode to restore and no exclusive level to drop.
    if (windowed_Enabled())
        return;
    g_ddraw.dd4->lpVtbl->RestoreDisplayMode(g_ddraw.dd4);
    g_ddraw.dd4->lpVtbl->SetCooperativeLevel(g_ddraw.dd4, g_hMainWnd, 0xc08);
}
RE_HOOK(0x0057C270, d3d_Suspend);

void d3d_Resume(void)
{
    // WINDOWED: stay DDSCL_NORMAL; re-taking 0xc11 would switch to exclusive full screen.
    if (windowed_Enabled())
        return;
    g_ddraw.dd4->lpVtbl->SetCooperativeLevel(g_ddraw.dd4, g_hMainWnd, 0xc11);
    g_ddraw.dd4->lpVtbl->SetDisplayMode(g_ddraw.dd4, menuScale_Width(), menuScale_Height(), g_menuScaleD3D.bpp, 0, 0);
}
RE_HOOK(0x0057C2A0, d3d_Resume);

// 0057c2e0: set a gamma ramp (i/255)^(1/gamma) through IDirectDrawGammaControl, if the driver can
// calibrate gamma (DDCAPS2_CANCALIBRATEGAMMA). Returns 1 on success.
u8 __stdcall d3d_SetGamma(f32 gamma)
{
    u8 ok = 0;
    if (!(g_ddraw.driverCaps.dwCaps2 & 0x100000))
        return 0;
    IDirectDrawGammaControl* gc;
    if (g_ddraw.dd4->lpVtbl->QueryInterface(g_ddraw.dd4, (GUID_*)RE_ADDR(0x005E4BC8), (void**)&gc) != 0)
        return 0;
    DDGAMMARAMP ramp;
    f32 invGamma = 1.0f / gamma;
    for (int i = 0; i < 256; i++) {
        u16 v = (u16)(s32)(pow((double)i * (double)(1.0f / 255.0f), (double)invGamma) * 255.0);
        ramp.red[i] = v;
        ramp.green[i] = v;
        ramp.blue[i] = v;
    }
    if (gc->lpVtbl->SetGammaRamp(gc, 0, &ramp) == 0)
        ok = 1;
    gc->lpVtbl->Release(gc);
    return ok;
}
RE_HOOK(0x0057C2E0, d3d_SetGamma);

// ---- Viewport and border clear (0x0057b420, 0x0057b550) ----
s32 __thiscall d3d_SetIdentityTransforms(IDirect3DDevice3* dev, f32 zNear, f32 zFar);
#define g_halModeHeight RE_GLOBAL(0x007907e6, s16)

// 0057b420 DLOP_VIEWPORT: set the D3D viewport to the command's pixel rectangle (an invalid rectangle
// falls back to the whole mode), remember z near/far for vertex fog and reload the identity transforms.
void __fastcall d3d_SetViewport(HalDLViewport* cmd)
{
    if (cmd->x0 < 0 || cmd->y0 < 0 || (int)(u16)cmd->x1 >= (int)g_halWidth || (int)(u16)cmd->y1 >= (int)g_halModeHeight ||
        (u16)cmd->x0 > (u16)cmd->x1 || (u16)cmd->y0 > (u16)cmd->y1) {
        cmd->y0 = 0;
        cmd->x0 = 0;
        // The original reads width as a dword (width + height << 16) and keeps the low word.
        cmd->x1 = (s16)(*(u32*)RE_ADDR(0x007907E0) - 1);
        cmd->y1 = (s16)(g_halModeHeight - 1);
    }
    g_menuScaleD3D.zNear = cmd->zNear;
    g_menuScaleD3D.zFar = cmd->zFar;

    D3DVIEWPORT2 vp;
    s32 w = (s32)(u16)cmd->x1 - (s32)(u16)cmd->x0 + 1;
    s32 h = (s32)(u16)cmd->y1 - (s32)(u16)cmd->y0 + 1;
    vp.dwSize = sizeof(D3DVIEWPORT2);
    vp.dwX = menuScale_X((u16)cmd->x0);
    vp.dwY = menuScale_Y((u16)cmd->y0);
    w = menuScale_X((u16)cmd->x0 + w) - (s32)vp.dwX;
    h = menuScale_Y((u16)cmd->y0 + h) - (s32)vp.dwY;
    vp.dwWidth = w;
    vp.dwHeight = h;
    vp.dvClipX = 0.0f;
    vp.dvClipY = 0.0f;
    vp.dvClipWidth = (f32)w;
    vp.dvClipHeight = (f32)h;
    vp.dvMinZ = 0.0f;
    vp.dvMaxZ = 1.0f;
    g_menuScaleD3D.viewport->lpVtbl->SetViewport2(g_menuScaleD3D.viewport, &vp);
    d3d_SetIdentityTransforms(g_menuScaleD3D.device, 1.0f, g_menuScaleD3D.zFar / g_menuScaleD3D.zNear);
}
RE_HOOK(0x0057B420, d3d_SetViewport);

// 0057b550: clear the rectangle (x0,y0)-(x1,y1) inclusive to black on the whole-mode viewport (used for
// the letterbox borders), then restore the current viewport. x1, y1 are stack arguments.
void __fastcall d3d_ClearBorders(u16 x0, u16 y0, u16 x1, u16 y1)
{
    D3DVIEWPORT2 saved, full;
    saved.dwSize = sizeof(D3DVIEWPORT2);
    g_menuScaleD3D.viewport->lpVtbl->GetViewport2(g_menuScaleD3D.viewport, &saved);
    full = saved;
    full.dwX = 0;
    full.dwY = 0;
    full.dwWidth = menuScale_Width();
    full.dwHeight = menuScale_Height();
    full.dvClipWidth = (f32)menuScale_Width();
    full.dvClipHeight = (f32)menuScale_Height();
    g_menuScaleD3D.viewport->lpVtbl->SetViewport2(g_menuScaleD3D.viewport, &full);

    D3DRECT_ r = {menuScale_X(x0), menuScale_Y(y0), menuScale_X((s32)x1 + 1), menuScale_Y((s32)y1 + 1)};
    g_menuScaleD3D.viewport->lpVtbl->Clear2(g_menuScaleD3D.viewport, 1, &r, 1 /* D3DCLEAR_TARGET */, 0, 1.0f, 0);
    g_menuScaleD3D.viewport->lpVtbl->SetViewport2(g_menuScaleD3D.viewport, &saved);
}
RE_HOOK(0x0057B550, d3d_ClearBorders);
