// Direct3D 6 backend: texture/palette record accessors (d3d_texture.c, 0x00571f50..0x00573180).
// Records: g_d3dTextures[2048] (D3DTexRecord*), g_d3dPalettes[2048] (D3DPaletteRec).
#include "re/hook.h"
#include "renderer/d3d.h"

#define g_d3dTextures RE_ARRAY(0x0072bcc0, D3DTexRecord*)
#define g_d3dPalettes RE_ARRAY(0x00734500, D3DPaletteRec)
#define g_d3d         RE_GLOBAL(0x0073a500, D3DState)
#define g_ddraw       RE_GLOBAL(0x0072b580, DDrawState)

RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));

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

// 00571f70: free palette `palIdx` (RGB triplets and the DirectDraw palette, if any).
void __fastcall d3dtex_FreePalette(u16 palIdx)
{
    D3DPaletteRec* p = &g_d3dPalettes[palIdx];
    if (!p->rgb)
        return;
    gsys_free(p->rgb);
    p->rgb = NULL;
    if (p->ddpal)
        p->ddpal->lpVtbl->Release(p->ddpal);
}
RE_HOOK(0x00571f70, d3dtex_FreePalette);

// 00571fb0: push the first `count` RGB entries of a palette to its DirectDraw palette (PALETTEENTRY = r,g,b,0).
// The original uses a fixed 0x400-byte stack buffer (count <= 256).
void __fastcall d3dtex_UploadPaletteEntries(u16 palIdx, u16 count)
{
    D3DPaletteRec* p = &g_d3dPalettes[palIdx];
    u8 entries[0x400];
    if (!p->rgb)
        return;
    for (u32 i = 0; i < count; i++) {
        entries[i * 4 + 0] = p->rgb[i * 3 + 0];
        entries[i * 4 + 1] = p->rgb[i * 3 + 1];
        entries[i * 4 + 2] = p->rgb[i * 3 + 2];
        entries[i * 4 + 3] = 0;
    }
    if (p->ddpal)
        p->ddpal->lpVtbl->SetEntries(p->ddpal, 0, 0, count, (PALETTEENTRY_*)entries);
}
RE_HOOK(0x00571fb0, d3dtex_UploadPaletteEntries);

// 00572020: copy (end - first) RGB triplets from src to dst. Only for opaque, mode 0 conversions
// (hasAlpha or mode set -> returns 0). Note src is not offset by `first`. Stack args: first, end, hasAlpha, mode.
u8 __fastcall d3dtex_CopyPaletteRange(u8* dst, u8* src, u8 first, u16 end, u8 hasAlpha, int mode)
{
    if (hasAlpha || mode)
        return 0;
    if (first < end) {
        for (u32 n = (u32)end - first; n; n--) {
            *dst++ = src[0];
            *dst++ = src[1];
            *dst++ = src[2];
            src += 3;
        }
    }
    return 1;
}
RE_HOOK(0x00572020, d3dtex_CopyPaletteRange);

// 00572460: release a texture (palette, D3D texture interface, surface, record).
void __fastcall d3dtex_FreeTexture(u16 texIdx)
{
    D3DTexRecord* t = g_d3dTextures[texIdx];
    if (!t)
        return;
    if (t->palIdx != 0xffff)
        d3dtex_FreePalette(t->palIdx);
    t = g_d3dTextures[texIdx];
    t->d3dTex->lpVtbl->Release(t->d3dTex);
    t = g_d3dTextures[texIdx];
    t->surface->lpVtbl->Release(t->surface);
    gsys_free(g_d3dTextures[texIdx]);
    g_d3dTextures[texIdx] = NULL;
}
RE_HOOK(0x00572460, d3dtex_FreeTexture);

// 00573ce0
void d3dtex_FreeAll(void)
{
    for (int i = 0; i < 0x800; i++)
        d3dtex_FreeTexture((u16)i);
    for (int i = 0; i < 0x800; i++)
        d3dtex_FreePalette((u16)i);
}
RE_HOOK(0x00573ce0, d3dtex_FreeAll);
