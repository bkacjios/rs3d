// Direct3D 6 backend: texture/palette record accessors (d3d_texture.c, 0x00571f50..0x00573180).
// Records: g_d3dTextures[2048] (D3DTexRecord*), g_d3dPalettes[2048] (D3DPaletteRec).
#include "re/hook.h"
#include "renderer/d3d.h"

#define g_d3dTextures RE_ARRAY(0x0072bcc0, D3DTexRecord*)
#define g_d3dPalettes RE_ARRAY(0x00734500, D3DPaletteRec)
#define g_d3d         RE_GLOBAL(0x0073a500, D3DState)
#define g_ddraw       RE_GLOBAL(0x0072b580, DDrawState)

// 00571f50: RGB triplets of palette `palIdx` (NULL if free).
u8* __fastcall d3dtex_GetPaletteData(u16 palIdx) { return g_d3dPalettes[palIdx].rgb; }
RE_HOOK(0x00571f50, d3dtex_GetPaletteData);

// 00572e20
IDirectDrawPalette* __fastcall d3dtex_GetDDPalette(u16 palIdx) { return g_d3dPalettes[palIdx].ddpal; }
RE_HOOK(0x00572e20, d3dtex_GetDDPalette);

// 00572440: palette index of a texture, 0xffff for a free texture slot.
u16 __fastcall d3dtex_GetPaletteIndex(u16 texIdx)
{
    D3DTexRecord* t = g_d3dTextures[texIdx];
    return t ? t->palIdx : 0xffff;
}
RE_HOOK(0x00572440, d3dtex_GetPaletteIndex);

// 00572e40: source size (not the pow2 surface size); 0 x 0 for a free slot. `outH` is on the stack.
void __fastcall d3dtex_GetSize(u16 texIdx, u16* outW, u16* outH)
{
    D3DTexRecord* t = g_d3dTextures[texIdx];
    if (!t) {
        *outH = 0;
        *outW = 0;
        return;
    }
    *outW = t->srcW;
    *outH = t->srcH;
}
RE_HOOK(0x00572e40, d3dtex_GetSize);

// 00572e80
u8 __fastcall d3dtex_FlagsEqual(u16 texIdx, u16 flags)
{
    D3DTexRecord* t = g_d3dTextures[texIdx];
    return t && t->flags == flags;
}
RE_HOOK(0x00572e80, d3dtex_FlagsEqual);

// 00573160: no NULL check in the original (a free slot crashes).
u16 __fastcall d3dtex_GetFlags(u16 texIdx) { return g_d3dTextures[texIdx]->flags; }
RE_HOOK(0x00573160, d3dtex_GetFlags);

// 00573180
u8 d3d_IsAlphaTestSupported(void) { return g_d3d.useAlphaTest; }
RE_HOOK(0x00573180, d3d_IsAlphaTestSupported);

// 0057b880: 1 = TI Permedia 2 (104c:3d07), 2 = NVIDIA Riva 128 (12d2:0018), else 0.
u32 d3d_GetVendorQuirk(void)
{
    u32 vendor = g_ddraw.ident.dwVendorId;
    u32 device = g_ddraw.ident.dwDeviceId;
    if (vendor == 0x104c)
        return device == 0x3d07 ? 1 : 0;
    if (vendor == 0x12d2)
        return device == 0x18 ? 2 : 0;
    return 0;
}
RE_HOOK(0x0057b880, d3d_GetVendorQuirk);
