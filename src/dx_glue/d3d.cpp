// Direct3D 6 backend: render-state helpers and flip (d3d.c, 0x00578c10, 0x0057b640..0x0057b860).
// The state block lives in the original image (g_d3d at 0073a500, g_ddraw at 0072b580).
#include "re/hook.h"
#include "renderer/d3d.h"

#define g_d3d   RE_GLOBAL(0x0073a500, D3DState)
#define g_ddraw RE_GLOBAL(0x0072b580, DDrawState)

RE_FUNC(0x0057b860, f32, __stdcall, d3d_NormalizeZ, (f32 z));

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
enum { D3DRASTER_ZBIAS_OR_ZFUNC_ALWAYS = 8 }; // dwRasterCaps bit tested for the z function
enum { DDERR_SURFACELOST_ = (int)0x887601C2 };

static inline void SetRS(u32 state, u32 value)
{
    g_d3d.device->lpVtbl->SetRenderState(g_d3d.device, state, value);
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
    if (g_d3d.flags & D3D_FLAG_VSYNC)
        hr = g_d3d.primary->lpVtbl->Flip(g_d3d.primary, NULL, 1);
    else
        hr = g_d3d.primary->lpVtbl->Flip(g_d3d.primary, NULL, 9);
    if (hr == DDERR_SURFACELOST_)
        g_ddraw.dd4->lpVtbl->RestoreAllSurfaces(g_ddraw.dd4);
}
RE_HOOK(0x00578c10, d3d_Flip);

// 0057b640 DLOP_CLEAR: clear colour and/or depth over the whole mode (including borders).
// Layout of HalDLClear: +1 clear colour, +2 clear depth, +4..+7 r,g,b,a. Depth is only cleared
// if a z-buffer is in use. Colour is ARGB.
void __fastcall d3d_Clear(HalDLClear* cmd)
{
    D3DRECT_ rect;
    rect.x1 = 0;
    rect.y1 = 0;
    rect.x2 = g_d3d.width;
    rect.y2 = g_d3d.modeHeight;
    u32 flags = cmd->clearColor != 0;     // D3DCLEAR_TARGET
    if (cmd->clearDepth && g_d3d.useZBuffer)
        flags |= 2;                       // D3DCLEAR_ZBUFFER
    u32 argb = ((u32)cmd->a << 24) | ((u32)cmd->r << 16) | ((u32)cmd->g << 8) | cmd->b;
    g_d3d.viewport->lpVtbl->Clear2(g_d3d.viewport, 1, &rect, flags, argb, 1.0f, 0);
}
RE_HOOK(0x0057b640, d3d_Clear);

// 0057b6d0 DLOP_DEPTH: z test (LESSEQUAL, or ALWAYS when off) and z write. No-op without z-buffer.
// ZFUNC values: LESSEQUAL = 4, ALWAYS = 8. The raster-cap bit 3 (ZTEST) picks which "off"
// encoding the driver gets: with the cap the off value is 8-4 = 4?? (kept as the original arithmetic).
void __fastcall d3d_SetDepthState(u8 zTest, u8 zWrite)
{
    if (!g_d3d.useZBuffer)
        return;
    u32 mask = (g_d3d.hal_caps.dpcTriCaps.dwRasterCaps & 8) ? 0xfffffffcu : 0xfffffffau;
    u32 zfunc = (zTest ? mask : 0u) + 8;   // test on: 8-4 = 4 (LESSEQUAL) or 8-6 = 2 (LESS); off: 8 (ALWAYS)
    SetRS(D3DRENDERSTATE_ZFUNC, zfunc);
    SetRS(D3DRENDERSTATE_ZWRITEENABLE, zWrite != 0);
}
RE_HOOK(0x0057b6d0, d3d_SetDepthState);

// 0057b720
void d3d_AlphaBlendOff(void)
{
    SetRS(D3DRENDERSTATE_ALPHABLENDENABLE, 0);
}
RE_HOOK(0x0057b720, d3d_AlphaBlendOff);

// 0057b730: alpha blend; SRC=SRCALPHA(5), DEST=INVSRCALPHA(6) unless the device cannot do it
// (noAdditive: blend factors stay whatever the additive path left).
void d3d_AlphaBlendOn(void)
{
    if (!g_d3d.noAdditive) {
        SetRS(D3DRENDERSTATE_SRCBLEND, 5);
        SetRS(D3DRENDERSTATE_DESTBLEND, 6);
    }
    SetRS(D3DRENDERSTATE_ALPHABLENDENABLE, 1);
}
RE_HOOK(0x0057b730, d3d_AlphaBlendOn);

// 0057b770: fog colour, opaque ARGB.
void __fastcall d3d_SetFogColor(u8 r, u8 g, u8 b)
{
    SetRS(D3DRENDERSTATE_FOGCOLOR, 0xff000000u | ((u32)r << 16) | ((u32)g << 8) | b);
}
RE_HOOK(0x0057b770, d3d_SetFogColor);

// 0057b7b0: fogEnd is stored as 32/end + start (the HAL passes a density-like value).
void __stdcall d3d_SetFogRange(f32 start, f32 end)
{
    g_d3d.fogStart = start;
    g_d3d.fogEnd = 32.0f / end + start;
}
RE_HOOK(0x0057b7b0, d3d_SetFogRange);

// 0057b7d0: apply fog for the current viewport. With vertexFog (always 1 in practice) fog is
// computed per vertex into the specular alpha: start/end are normalised z values and fogScale
// maps (z - startZ) to 0..255. Otherwise fall back to device table fog.
void __fastcall d3d_ApplyFog(HalDLViewport*)
{
    if (!g_d3d.vertexFog) {
        SetRS(D3DRENDERSTATE_FOGTABLEMODE, 3); // D3DFOG_LINEAR
        SetRS(D3DRENDERSTATE_FOGTABLESTART, FloatBits(g_d3d.fogStart));
        SetRS(D3DRENDERSTATE_FOGTABLEEND, FloatBits(g_d3d.fogEnd));
        return;
    }
    g_d3d.fogStartZ = d3d_NormalizeZ(g_d3d.fogStart);
    g_d3d.fogEndZ = d3d_NormalizeZ(g_d3d.fogEnd);
    g_d3d.fogScale = 255.0f / (g_d3d.fogEndZ - g_d3d.fogStartZ);
}
RE_HOOK(0x0057b7d0, d3d_ApplyFog);
