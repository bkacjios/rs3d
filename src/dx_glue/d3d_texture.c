// Direct3D 6 backend: texture/palette record accessors (d3d_texture.c, 0x00571f50..0x00573180).
// Records: g_d3dTextures[2048] (D3DTexRecord*), g_d3dPalettes[2048] (D3DPaletteRec).
#include <stdlib.h>
#include <string.h>
#include "re/hook.h"
#include "dx_glue/d3d.h"

RE_VAR(0x0072BCC0, D3DTexRecord*[2048], g_d3dTextures);
RE_VAR_DEF(0x0072BCC0, 0x2000, D3DTexRecord*[2048], g_d3dTextures);
RE_VAR(0x00734500, D3DPaletteRec[2048], g_d3dPalettes);
RE_VAR_DEF(0x00734500, 0x6000, D3DPaletteRec[2048], g_d3dPalettes);
RE_VAR(0x0073A500, D3DState, g_menuScaleD3D);
RE_VAR(0x0072B580, DDrawState, g_ddraw);

RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));

// 00571f50: RGB triplets of palette `palIdx` (NULL if free).
u8* __fastcall d3dtex_GetPaletteData(u16 palIdx) { return g_d3dPalettes[palIdx].rgb; }
RE_HOOK(0x00571F50, d3dtex_GetPaletteData);

// 00572e20
IDirectDrawPalette* __fastcall d3dtex_GetDDPalette(u16 palIdx) { return g_d3dPalettes[palIdx].ddpal; }
RE_HOOK(0x00572E20, d3dtex_GetDDPalette);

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
RE_HOOK(0x00572E40, d3dtex_GetSize);

// 00572e80
u8 __fastcall d3dtex_FlagsEqual(u16 texIdx, u16 flags)
{
    D3DTexRecord* t = g_d3dTextures[texIdx];
    return t && t->flags == flags;
}
RE_HOOK(0x00572E80, d3dtex_FlagsEqual);

// 00573160: no NULL check in the original (a free slot crashes).
u16 __fastcall d3dtex_GetFlags(u16 texIdx) { return g_d3dTextures[texIdx]->flags; }
RE_HOOK(0x00573160, d3dtex_GetFlags);

// 00573180
u8 d3d_IsAlphaTestSupported(void) { return g_menuScaleD3D.useAlphaTest; }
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
RE_HOOK(0x0057B880, d3d_GetVendorQuirk);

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
RE_HOOK(0x00571F70, d3dtex_FreePalette);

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
RE_HOOK(0x00571FB0, d3dtex_UploadPaletteEntries);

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
RE_HOOK(0x00573CE0, d3dtex_FreeAll);

// ---- palettes (0x00572080..0x00572440), pixel format description, texanim lock ----------------------------------

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
void __fastcall d3d_ReportError(const char* what, HRESULT_ hr);

// First free palette slot at or after the start, 0x800 if none (the original scans with a u16 counter).
static u16 d3dtex_FindFreePalette(void)
{
    u16 i = 0;
    do {
        if (!g_d3dPalettes[i].rgb)
            break;
        i++;
    } while (i < 0x800);
    return i;
}

// 00572080 (fastcall, ecx = palIdx or 0xffff, edx = RGB triplets, stack count; ret 4): create a palette slot with a
// DirectDraw palette (16 entries: 4 bit, else 8 bit with 256 entries). Returns the index or 0xffff.
// The original builds the PALETTEENTRY list in a 0x400 byte stack buffer.
u16 __fastcall d3dtex_CreatePalette(u16 palIdx, const u8* rgb, u16 count)
{
    PALETTEENTRY_ entries[0x100];
    u16 idx = palIdx;
    if (idx == 0xffff)
        idx = d3dtex_FindFreePalette();
    if (idx == 0x800)
        return 0xffff;
    D3DPaletteRec* p = &g_d3dPalettes[idx];
    p->rgb = gsys_malloc(count * 3u, 0);
    if (!p->rgb)
        return 0xffff;
    for (u32 i = 0; i < count * 3u; i++)
        p->rgb[i] = rgb[i];
    p->count = count;
    u8* e = (u8*)entries;
    for (u32 i = 0; i < count; i++) {
        e[i * 4 + 0] = rgb[i * 3 + 0];
        e[i * 4 + 1] = rgb[i * 3 + 1];
        e[i * 4 + 2] = rgb[i * 3 + 2];
        e[i * 4 + 3] = 0;
    }
    // DDPCAPS_4BIT | DDPCAPS_INITIALIZE or DDPCAPS_8BIT | DDPCAPS_ALLOW256 | DDPCAPS_INITIALIZE
    u32 caps = (count != 16 ? 0x43 : 0) + 1;
    caps |= 0x8;
    HRESULT_ hr = g_ddraw.dd4->lpVtbl->CreatePalette(g_ddraw.dd4, caps, entries, &p->ddpal, NULL);
    if (hr == 0)
        return idx;
    d3d_ReportError((const char*)RE_ADDR(0x0063B290) /* "creating palette" */, hr);
    gsys_free(p->rgb);
    p->rgb = NULL;
    return 0xffff;
}
RE_HOOK(0x00572080, d3dtex_CreatePalette);

// 005721e0 (same arguments): palette without a DirectDraw palette (software conversion only).
u16 __fastcall d3dtex_CreateSoftPalette(u16 palIdx, const u8* rgb, u16 count)
{
    u16 idx = palIdx;
    if (idx == 0xffff)
        idx = d3dtex_FindFreePalette();
    if (idx == 0x800)
        return 0xffff;
    D3DPaletteRec* p = &g_d3dPalettes[idx];
    p->rgb = gsys_malloc(count * 3u, 0);
    if (!p->rgb)
        return 0xffff;
    for (u32 i = 0; i < count * 3u; i++)
        p->rgb[i] = rgb[i];
    p->count = count;
    p->ddpal = NULL;
    return idx;
}
RE_HOOK(0x005721E0, d3dtex_CreateSoftPalette);

// 005722e0 (fastcall, ecx = palIdx, edx = first, stack count, dir; ret 8): palette cycling of entries
// [first, first + count). dir < 0: entries move down one slot and the first one goes to the end; dir >= 0: entries
// move up one slot and the last one is written to entry 0 (not entry `first`: quirk of the original).
// Returns 0 if the palette is free or the range leaves the palette.
u8 __fastcall d3dtex_RotatePalette(u16 palIdx, u8 first, u16 count, s8 dir)
{
    D3DPaletteRec* pal = &g_d3dPalettes[palIdx];
    u8* rgb = pal->rgb;
    if (!rgb)
        return 0;
    s32 end = (s32)count + first;
    if (end >= (s32)pal->count)
        return 0;
    u8 c0, c1, c2;
    if (dir < 0) {
        const u8* s = rgb + first * 3;
        c0 = s[0];
        c1 = s[1];
        c2 = s[2];
        u32 endOff = (u32)end * 3;
        s32 off = (s32)((u16)first + 1) * 3;
        while ((s32)(off & 0xffff) < (s32)endOff) {
            u32 o = off & 0xffff;
            rgb[o - 3] = rgb[o];
            rgb[o - 2] = rgb[o + 1];
            rgb[o - 1] = rgb[o + 2];
            off += 3;
        }
        rgb[endOff - 3] = c0;
        rgb[endOff - 2] = c1;
        rgb[endOff - 1] = c2;
    } else {
        const u8* s = rgb + (u32)end * 3;
        c0 = s[-3];
        c1 = s[-2];
        c2 = s[-1];
        s32 low = first * 3;
        s32 off = ((s32)(u16)first + (s32)count) * 3 - 3;
        while ((s32)(off & 0xffff) > low) {
            u32 o = off & 0xffff;
            rgb[o] = rgb[o - 3];
            rgb[o + 1] = rgb[o - 2];
            rgb[o + 2] = rgb[o - 1];
            off -= 3;
        }
        rgb[0] = c0;
        rgb[2] = c2;
        rgb[1] = c1;
    }
    d3dtex_UploadPaletteEntries(palIdx, count);
    return 1;
}
RE_HOOK(0x005722E0, d3dtex_RotatePalette);

// 00573010 (ecx = outShift, edx = outBits, stack mask; ret 4): index of the lowest set bit and the length of the run of
// set bits above it. A zero mask gives 0 / 0.
void __fastcall d3dtex_MaskToShiftBits(u8* outShift, u8* outBits, u32 mask)
{
    u32 bit = 1;
    *outShift = 0;
    if (!(mask & 1)) {
        while (*outShift < 0x20) {
            bit <<= 1;
            (*outShift)++;
            if (mask & bit)
                break;
        }
    }
    u8 s = *outShift;
    if (s == 0x20) {
        *outShift = 0;
        *outBits = 0;
        return;
    }
    u8 n = s;
    while ((mask & bit) && n < 0x20) {
        bit <<= 1;
        n++;
    }
    *outBits = n - s;
}
RE_HOOK(0x00573010, d3dtex_MaskToShiftBits);

// 00573070: describe the pixel format of a texture surface (type 1 PAL4, 2 PAL8, 4 RGB, 8 luminance).
void __fastcall d3dtex_GetPixelFormatDesc(u16 texIdx, HalPixelFormatDesc* out)
{
    D3DTexRecord* t = g_d3dTextures[texIdx];
    DDPIXELFORMAT* pf = t->pf;
    u32 fl = pf->dwFlags;
    if (fl & 0x8) {
        out->bpp = 4;
        out->type = 1;
        return;
    }
    if (fl & 0x20) {
        out->bpp = 8;
        out->type = 2;
        return;
    }
    if (!(fl & 0x20000)) {
        out->type = 4;
        out->bpp = (u8)pf->dwRGBBitCount;
        d3dtex_MaskToShiftBits(&out->rShift, &out->rBits, t->pf->dwRBitMask);
        d3dtex_MaskToShiftBits(&out->gShift, &out->gBits, t->pf->dwGBitMask);
        d3dtex_MaskToShiftBits(&out->bShift, &out->bBits, t->pf->dwBBitMask);
        d3dtex_MaskToShiftBits(&out->aShift, &out->aBits, t->pf->dwRGBAlphaBitMask);
        return;
    }
    out->type = 8;
    out->bpp = (u8)pf->dwRGBBitCount;
    d3dtex_MaskToShiftBits(&out->gShift, &out->gBits, t->pf->dwRBitMask);
    d3dtex_MaskToShiftBits(&out->aShift, &out->aBits, t->pf->dwRGBAlphaBitMask);
    out->rBits = out->bBits = out->gBits;
    out->rShift = out->bShift = out->gShift;
}
RE_HOOK(0x00573070, d3dtex_GetPixelFormatDesc);

// 00572ea0: fill a texanim lock descriptor (no DirectDraw lock yet); the buffer holds the surface bytes followed by the
// palette (count * 3 bytes) of a palettised texture.
void __fastcall d3dtex_TexAnimBeginLock(u16 texIdx, HalTexLock* lock)
{
    lock->texIdx = texIdx;
    lock->bufferSize = g_d3dTextures[texIdx]->byteSize;
    *(u32*)lock->colourKey = g_d3dTextures[texIdx]->colourKey;
    lock->texFlags = g_d3dTextures[texIdx]->flags;
    if (g_d3dTextures[texIdx]->palIdx != 0xffff)
        lock->bufferSize += g_d3dPalettes[g_d3dTextures[texIdx]->palIdx].count * 3u;
    lock->ownsBuffer = 0;
}
RE_HOOK(0x00572EA0, d3dtex_TexAnimBeginLock);

// 00572f10: write a texanim buffer back: lock the surface, copy the pixel bytes (assumes pitch == width * bpp), unlock,
// then copy the trailing palette and upload it. DDLOCK_WAIT | DDLOCK_WRITEONLY.
void __fastcall d3dtex_TexAnimUnlock(HalTexLock* lock, u8* buf)
{
    D3DTexRecord** slot = &g_d3dTextures[(u16)lock->texIdx];
    D3DTexRecord* t = *slot;
    u32 n = lock->bufferSize;
    if (t->palIdx != 0xffff)
        n -= g_d3dPalettes[t->palIdx].count * 3u;
    DDSURFACEDESC2 desc;
    memset(&desc, 0, sizeof desc);
    desc.dwSize = sizeof desc;
    HRESULT_ hr = t->surface->lpVtbl->Lock(t->surface, NULL, &desc, 0x21, NULL);
    if (hr == 0) {
        hal_MemCopy(desc.lpSurface, buf, n);
        hr = (*slot)->surface->lpVtbl->Unlock((*slot)->surface, NULL);
        if (hr != 0)
            d3d_ReportError((const char*)RE_ADDR(0x0063B37C) /* "texanim-unlock" */, hr);
    } else {
        d3d_ReportError((const char*)RE_ADDR(0x0063B36C) /* "texanim-lock" */, hr);
    }
    u16 pi = (*slot)->palIdx;
    if (pi != 0xffff) {
        u32 pn = g_d3dPalettes[pi].count * 3u;
        hal_MemCopy(d3dtex_GetPaletteData(pi), buf + n, pn);
        d3dtex_UploadPaletteEntries(pi, g_d3dPalettes[pi].count);
    }
}
RE_HOOK(0x00572F10, d3dtex_TexAnimUnlock);

// ---- texture format enumeration (0x00573190..0x00573d40) -----------------------------------------------------------

#define g_d3dTexFormats      RE_ARRAY(0x0072dce0, D3DTexFormat)   // 16 entries
#define g_d3dTexFormatCount  RE_GLOBAL(0x0072dfa0, u8)
#define g_d3dUVQuirkTable    RE_ARRAY(0x0063b248, D3DUVQuirkEntry)   // {vendor, device, mode}, ends with vendor 0
#define g_d3dUVQuirkMode     RE_GLOBAL(0x0073a788, u8)

// 005739f0: pick the uv half-texel quirk mode from the (vendor, device) table; 0 if the adapter is not listed.
void d3dtex_SelectUVQuirkMode(void)
{
    g_d3dUVQuirkMode = 0;
    const D3DUVQuirkEntry* e = g_d3dUVQuirkTable;
    for (; e->vendorId; e++) {
        if (e->vendorId == g_ddraw.ident.dwVendorId && e->deviceId == g_ddraw.ident.dwDeviceId) {
            g_d3dUVQuirkMode = e->mode;
            return;
        }
    }
}
RE_HOOK(0x005739F0, d3dtex_SelectUVQuirkMode);

// 00573a40 (stdcall, ret 8): IDirect3DDevice3::EnumTextureFormats callback. Keeps up to 16 formats: luminance (kind 5),
// PAL4 (kind 0; not on Rendition 1163:2000), PAL8 (1), RGB 16 bit (2) and 32 bit (3); kind |= 0x8000 for formats with
// alpha bits. Returns 0 to stop when the table is full, else 1.
s32 __stdcall d3dtex_EnumFormatCallback(DDPIXELFORMAT* pf, void* ctx)
{
    (void)ctx;
    if (g_d3dTexFormatCount == 16)
        return 0;
    u32 fl = pf->dwFlags;
    D3DTexFormat* f;
    u8 alphaBits;
    if (fl & 0x20000) {
        f = &g_d3dTexFormats[g_d3dTexFormatCount++];
        f->kind = 5;
        d3dtex_MaskToShiftBits(&f->gShift, &f->gBits, pf->dwRBitMask);
        d3dtex_MaskToShiftBits(&f->aShift, &f->aBits, pf->dwRGBAlphaBitMask);
        alphaBits = f->aBits;
    } else {
        int rendition = g_ddraw.ident.dwVendorId == 0x1163 && g_ddraw.ident.dwDeviceId == 0x2000;
        if (!rendition && (fl & 8)) {
            f = &g_d3dTexFormats[g_d3dTexFormatCount];
            f->kind = 0;
            f->ddpf = *pf;
            g_d3dTexFormatCount++;
            return 1;
        }
        if (fl & 0x20) {
            f = &g_d3dTexFormats[g_d3dTexFormatCount];
            f->kind = 1;
            f->ddpf = *pf;
            g_d3dTexFormatCount++;
            return 1;
        }
        if (!(fl & 0x40))
            return 1;
        f = &g_d3dTexFormats[g_d3dTexFormatCount];
        if (pf->dwRGBBitCount == 0x20)
            f->kind = 3;
        else if (pf->dwRGBBitCount == 0x10)
            f->kind = 2;
        else
            return 1;
        g_d3dTexFormatCount++;
        d3dtex_MaskToShiftBits(&f->rShift, &f->rBits, pf->dwRBitMask);
        d3dtex_MaskToShiftBits(&f->gShift, &f->gBits, pf->dwGBitMask);
        d3dtex_MaskToShiftBits(&f->bShift, &f->bBits, pf->dwBBitMask);
        d3dtex_MaskToShiftBits(&f->aShift, &f->aBits, pf->dwRGBAlphaBitMask);
        alphaBits = f->aBits;
    }
    if (alphaBits)
        f->kind |= D3DTF_HASALPHA;
    f->ddpf = *pf;
    return 1;
}
RE_HOOK(0x00573A40, d3dtex_EnumFormatCallback);

// 00573bf0 (fastcall, ecx = bestIdx, edx = bestSum, stack bestMax, idx, wantR, wantG, wantB, wantA; ret 0x18):
// score format `idx` as the sum of |bits - wanted| over R, G, B (and A when wantA != 0) and the largest single error;
// replace the best entry if the sum is lower, or equal with a max error that is not larger.
void __fastcall d3dtex_ScoreFormat(s32* bestIdx, s32* bestSum, s32* bestMax, s32 idx, u8 wantR, u8 wantG, u8 wantB,
                                   u8 wantA)
{
    const D3DTexFormat* f = &g_d3dTexFormats[idx];
    s32 r = abs((s32)f->rBits - wantR);
    s32 g = abs((s32)f->gBits - wantG);
    s32 b = abs((s32)f->bBits - wantB);
    s32 a = wantA ? abs((s32)f->aBits - wantA) : 0;
    s32 mx = r;
    if (g > mx) mx = g;
    if (b > mx) mx = b;
    if (a > mx) mx = a;
    s32 sum = r + g + b + a;
    if (sum <= *bestSum && (sum != *bestSum || mx <= *bestMax)) {
        *bestIdx = idx;
        *bestSum = sum;
        *bestMax = mx;
    }
}
RE_HOOK(0x00573BF0, d3dtex_ScoreFormat);

// ---- texture creation (0x005724b0..0x00572e20) ----------------------------------------------------------------------

#define g_d3dFmtI8              RE_GLOBAL(0x006d052c, s32)   // format indices into g_d3dTexFormats, picked by d3dtex_Init
#define g_d3dFmtIA4             RE_GLOBAL(0x006d0530, s32)
#define g_d3dFmtCI8             RE_GLOBAL(0x006d0534, s32)
#define g_d3dFmtCI4Alpha        RE_GLOBAL(0x006d0538, s32)
#define g_d3dFmtRGBA32          RE_GLOBAL(0x006d053c, s32)
#define g_d3dFmtRGBA16          RE_GLOBAL(0x006d0540, s32)
#define g_d3dFmtIA8             RE_GLOBAL(0x006d0544, s32)
#define g_d3dFmtCI8Alpha        RE_GLOBAL(0x006d0548, s32)
#define g_d3dFmtCI4             RE_GLOBAL(0x006d054c, s32)
#define g_d3dFmtI4              RE_GLOBAL(0x006d0550, s32)
#define g_d3dFmtRGBA32Alpha     RE_GLOBAL(0x006d0554, s32)
#define g_d3dFmtRGBA16AlphaPlane RE_GLOBAL(0x006d0558, s32)

RE_FUNC(0x0059DCF0, void, __cdecl, Assert_Fail, (const char* expr, const char* file, int line));
u8 __fastcall d3dtex_ConvertImage(u8* dst, u16 texIdx, u8** mipData, const u8* paletteRGB, u8 alphaPlaneShift,
                                  const u32* colourKey);   // d3d_blit.c

#define TEXC_FILE "d3d_texture.c"   // 0x0063b280

// 005727e0 (fastcall, ecx = outSurfW, edx = outSurfH, stack outPf, uScale, vScale, uBias, vBias, outBytes, rec; ret 0x1c):
// pick the surface format of a texture record from its source kind (rec->flags & 0xf) and alpha flags, copy that
// DDPIXELFORMAT to outPf, size the surface (powers of two covering the source, at least 16, square or within the
// aspect limit of the device), compute the byte size and the two uv scale / bias sets (see g_d3dUVQuirkMode).
// Returns the format table's own DDPIXELFORMAT (stored in rec->pf).
// uScale etc. are f32[2]: [0] and [1] are the uv sets used without / with bilinear filtering (D3DState flag 0x40).
DDPIXELFORMAT* __fastcall d3dtex_SelectFormatAndSize(u16* outW, u16* outH, DDPIXELFORMAT* outPf, f32* uScale,
                                                     f32* vScale, f32* uBias, f32* vBias, u32* outBytes,
                                                     D3DTexRecord* rec)
{
    u16 fl = rec->flags;
    const u8* fmt = (const u8*)rec;   // an unknown kind copies from the record itself (never happens)
    s32 idx = 0;
    int known = 1;
    switch (fl & 0xf) {
    case 0: idx = (fl & 0xc000) ? g_d3dFmtCI4Alpha : g_d3dFmtCI4; break;
    case 1: idx = (fl & 0xc000) ? g_d3dFmtCI8Alpha : g_d3dFmtCI8; break;
    case 2: idx = (fl & 0x0c00) ? g_d3dFmtRGBA16AlphaPlane : g_d3dFmtRGBA16; break;
    case 3: idx = (fl & 0x8000) ? g_d3dFmtRGBA32Alpha : g_d3dFmtRGBA32; break;
    case 4: idx = (fl & 0xec00) ? g_d3dFmtIA4 : g_d3dFmtI4; break;
    case 5: idx = (fl & 0xec00) ? g_d3dFmtIA8 : g_d3dFmtI8; break;
    default: known = 0; break;
    }
    if (known)
        fmt = (const u8*)&g_d3dTexFormats[idx];
    DDPIXELFORMAT* tablePf = (DDPIXELFORMAT*)(fmt + 0xc);
    *outPf = *tablePf;

    s32 sw = (s32)rec->srcW - 1, sh = (s32)rec->srcH - 1;   // the bit counts use 16 bit decrements
    u8 bw = 0, bh = 0;
    for (u16 v = (u16)sw; v; v >>= 1)
        bw++;
    for (u16 v = (u16)sh; v; v >>= 1)
        bh++;
    *outW = (u16)(1u << (bw & 31));
    *outH = (u16)(1u << (bh & 31));

    D3DDEVICEDESC* caps = &g_menuScaleD3D.hal_caps;
    if (caps->dwMinTextureWidth < 0x10)
        caps->dwMinTextureWidth = 0x10;
    if (caps->dwMinTextureHeight < 0x10)
        caps->dwMinTextureHeight = 0x10;
    if (*outW < caps->dwMinTextureWidth)
        *outW = (u16)caps->dwMinTextureWidth;
    if (*outH < caps->dwMinTextureHeight)
        *outH = (u16)caps->dwMinTextureHeight;

    if (caps->dpcTriCaps.dwTextureCaps & 0x20) {   // D3DPTEXTURECAPS_SQUAREONLY
        if (*outW != *outH) {
            if (*outW < *outH)
                *outW = *outH;
            else
                *outH = *outW;
        }
    } else if (caps->dwMaxTextureAspectRatio) {
        long double ratio = (long double)*outW / (long double)*outH;
        if (ratio > (long double)caps->dwMaxTextureAspectRatio) {
            // too wide: make the surface taller (original: ftol(ratio / aspect * h))
            *outH = (u16)(s32)((ratio / (long double)caps->dwMaxTextureAspectRatio) * (long double)*outH);
            if (*outH > caps->dwMaxTextureHeight)
                Assert_Fail((const char*)RE_ADDR(0x0063B344), (const char*)RE_ADDR(0x0063B280), 0x252);
        }
    }
    if (caps->dwMaxTextureWidth && caps->dwMaxTextureHeight) {
        if (*outW > caps->dwMaxTextureWidth)
            Assert_Fail((const char*)RE_ADDR(0x0063B320), (const char*)RE_ADDR(0x0063B280), 0x25b);
        if (*outH > caps->dwMaxTextureHeight)
            Assert_Fail((const char*)RE_ADDR(0x0063B344), (const char*)RE_ADDR(0x0063B280), 0x25c);
    }

    u32 pfFlags = ((const DDPIXELFORMAT*)(fmt + 0xc))->dwFlags;
    if (pfFlags & 8)
        *outBytes = (u32)((s32)((u32)*outW * *outH) / 2);
    else if (pfFlags & 0x20)
        *outBytes = (u32)*outW * *outH;
    else
        *outBytes = (((const DDPIXELFORMAT*)(fmt + 0xc))->dwRGBBitCount * *outW * *outH) >> 3;

    // uv scale: (src - 1) / surface; bias: half a texel in source units. Modes: 0,1 both sets identical; 2: set 1 as
    // the others, set 0 without bias unless the driver is >= 10.1; 3: set 0 has no u bias.
    f32 us = (f32)((long double)sw / (long double)*outW);
    f32 vs = (f32)((long double)sh / (long double)*outH);
    f32 ub = (f32)(0.5L / (long double)sw);
    f32 vb = (f32)(0.5L / (long double)sh);
    switch (g_d3dUVQuirkMode) {
    case 0:
    case 1:
        uScale[0] = uScale[1] = us;
        vScale[0] = vScale[1] = vs;
        uBias[0] = uBias[1] = ub;
        vBias[0] = vBias[1] = vb;
        break;
    case 2: {
        uScale[1] = us;
        vScale[1] = vs;
        uBias[1] = ub;
        vBias[1] = vb;
        u32 lo = g_ddraw.ident.liDriverVersionLo, hi = g_ddraw.ident.liDriverVersionHi;
        s16 hiw = (s16)hi;
        if (hiw > 10 || (hiw == 10 && (s16)(lo >> 16) >= 1)) {
            uScale[0] = uScale[1];
            vScale[0] = vScale[1];
            uBias[0] = uBias[1];
            vBias[0] = vBias[1];
        } else {
            uScale[0] = us;
            vScale[0] = vs;
            uBias[0] = 0.0f;
            vBias[0] = 0.0f;
        }
        break;
    }
    case 3:
        uScale[0] = us;
        vScale[0] = vs;
        uBias[0] = 0.0f;
        vBias[0] = vb;
        uScale[1] = us;
        vScale[1] = vs;
        uBias[1] = ub;
        vBias[1] = vb;
        break;
    default:
        break;
    }
    return tablePf;
}
RE_HOOK(0x005727E0, d3dtex_SelectFormatAndSize);

// 005724b0 (fastcall, ecx = oldTexIdx or 0xffff (freed first), edx = mipData, stack paletteRGB, width, height, flags,
// mipCount, alphaPlaneShift, colourKey, name; ret 0x20): create a DirectDraw texture surface (managed texture), convert the
// source image into it and keep the record in the first free texture slot. Only single-level textures work (flags & 0x1000
// forces mipCount 1; any other mipCount fails). Returns the texture index or 0xffff.
u16 __fastcall d3dtex_CreateTexture(u16 oldTexIdx, u8** mipData, const u8* paletteRGB, u16 width, u16 height, u16 flags,
                                    u8 mipCount, u8 alphaPlaneShift, u32* colourKey, const char* name)
{
    if (oldTexIdx != 0xffff)
        d3dtex_FreeTexture(oldTexIdx);

    u16 texIdx = 0;
    while (g_d3dTextures[texIdx]) {
        texIdx++;
        if (texIdx >= 0x800)
            break;
    }
    if (texIdx == 0x800)
        return 0xffff;
    D3DTexRecord** slot = &g_d3dTextures[texIdx];
    D3DTexRecord* rec = gsys_malloc(sizeof(D3DTexRecord), 0);
    *slot = rec;
    if (!rec)
        return 0xffff;

    u32 nameLen = 0;
    while (name[nameLen])
        nameLen++;
    memcpy(rec->name, name, nameLen + 1);   // the original copies strlen + 1 bytes without a bound
    rec->flags = flags;
    rec->srcW = width;
    rec->srcH = height;
    rec->mipCount = (flags & 0x1000) ? 1 : mipCount;
    int hasKey = (flags & 0x4000) != 0;
    if (hasKey)
        rec->colourKey = *colourKey;

    DDSURFACEDESC2 desc;
    memset(&desc, 0, sizeof desc);
    desc.dwSize = sizeof desc;
    rec->pf = d3dtex_SelectFormatAndSize(&rec->surfW, &rec->surfH, &desc.ddpfPixelFormat, rec->uScale, rec->vScale,
                                         rec->uBias, rec->vBias, &rec->byteSize, rec);
    HRESULT_ hr;
    if (rec->mipCount == 1) {
        desc.dwFlags = 0x1007;            // DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT
        desc.ddsCaps.dwCaps = 0x1000;     // DDSCAPS_TEXTURE
        desc.ddsCaps.dwCaps2 = 0x10;      // DDSCAPS2_TEXTUREMANAGE
        desc.dwWidth = rec->surfW;
        desc.dwHeight = rec->surfH;
        hr = g_ddraw.dd4->lpVtbl->CreateSurface(g_ddraw.dd4, &desc, &rec->surface, NULL);
        if (hr != 0) {
            d3d_ReportError((const char*)RE_ADDR(0x0063B2A4) /* "creating texture surface" */, hr);
            goto fail;
        }
        IDirectDrawSurface4* surf = rec->surface;
        surf->lpVtbl->GetSurfaceDesc(surf, &desc);
        u32 pfFlags = desc.ddpfPixelFormat.dwFlags;
        if (pfFlags & 0x28) {   // palettised surface: 16 or 256 entry DirectDraw palette
            u16 pal = d3dtex_CreatePalette(0xffff, paletteRGB, (pfFlags & 8) ? 0x10 : 0x100);
            rec->palIdx = pal;
            if (pal == 0xffff)
                goto failRelease;
            hr = surf->lpVtbl->SetPalette(surf, d3dtex_GetDDPalette(pal));
            if (hr != 0) {
                d3d_ReportError((const char*)RE_ADDR(0x0063B310) /* "setting palette" */, hr);
                goto failRelease;
            }
        } else {
            rec->palIdx = 0xffff;
        }
        surf = rec->surface;
        hr = surf->lpVtbl->Lock(surf, NULL, &desc, 0x21, NULL);   // DDLOCK_WAIT | DDLOCK_WRITEONLY
        if (hr != 0) {
            d3d_ReportError((const char*)RE_ADDR(0x0063B2C0) /* "locking texture surface" */, hr);
            goto failRelease;
        }
        u8 stayedPalettised = d3dtex_ConvertImage(desc.lpSurface, texIdx, mipData, paletteRGB, alphaPlaneShift,
                                                  hasKey ? &rec->colourKey : NULL);
        hr = rec->surface->lpVtbl->Unlock(rec->surface, NULL);
        if (hr != 0) {
            d3d_ReportError((const char*)RE_ADDR(0x0063B2D8) /* "unlocking texture surface" */, hr);
            goto failRelease;
        }
        hr = rec->surface->lpVtbl->QueryInterface(rec->surface, (GUID_*)RE_ADDR(0x005E4EB8) /* IID_IDirect3DTexture2 */,
                                                  (void**)&rec->d3dTex);
        if (hr != 0) {
            d3d_ReportError((const char*)RE_ADDR(0x0063B2F4) /* "querying texture interface" */, hr);
            goto failRelease;
        }
        // a palettised source converted to RGB / luminance keeps a software copy of its palette (for palette cycling)
        u16 kind = rec->flags & 0xf;
        if ((kind == 0 || kind == 1) && !stayedPalettised)
            rec->palIdx = d3dtex_CreateSoftPalette(0xffff, paletteRGB, kind == 0 ? 0x10 : 0x100);
        return texIdx;
    failRelease:
        rec->surface->lpVtbl->Release(rec->surface);
    }
fail:
    gsys_free(rec);
    *slot = NULL;
    return 0xffff;
}
RE_HOOK(0x005724B0, d3dtex_CreateTexture);

// ---- d3dtex_Init (0x00573190) ----------------------------------------------------------------------------------------

// Accumulates the best format of one search. Strictly lower scores win unless a rule says otherwise.
typedef struct FmtPick {
    s32 idx;
    s32 sum;
} FmtPick;

static inline void pick_better(FmtPick* p, s32 i, s32 score)
{
    if (score < p->sum) {
        p->idx = i;
        p->sum = score;
    }
}

#define FMT_ASSERT(bestIdx, line) \
    do { \
        if ((bestIdx) == 0xffff) \
            Assert_Fail((const char*)RE_ADDR(0x0063B38C) /* "mini!=0xFFFF" */, (const char*)RE_ADDR(0x0063B280), (line)); \
    } while (0)

// 00573190: clear the texture and palette tables, enumerate the texture formats the device supports and choose, for each
// source class, the format whose channel sizes are closest to what the converters want. The result is stored in the
// g_d3dFmt* indices. A search that finds nothing asserts and stores 0xffff.
void d3dtex_Init(void)
{
    for (int i = 0; i < 0x800; i++)
        g_d3dTextures[i] = NULL;
    for (int i = 0; i < 0x800; i++)
        g_d3dPalettes[i].rgb = NULL;
    d3dtex_SelectUVQuirkMode();
    g_d3dTexFormatCount = 0;
    g_menuScaleD3D.device->lpVtbl->EnumTextureFormats(g_menuScaleD3D.device, (D3DEnumPixelFormatsCallback)d3dtex_EnumFormatCallback, NULL);

    const s32 n = g_d3dTexFormatCount;
    const D3DTexFormat* ft = g_d3dTexFormats;
#define KIND(i) (ft[i].kind & 0xf)
#define IS_RGB(i) (KIND(i) == 2 || KIND(i) == 3)
#define HAS_ALPHA(i) ((ft[i].kind & 0x8000) != 0)

    // formats picked by the shared scorer (sum of channel errors, ties broken by the largest error)
    struct { s32 best, sum, max; } sc;
#define SC_BEGIN() (sc.best = 0xffff, sc.sum = 0x100, sc.max = 0x100)

    SC_BEGIN();
    for (s32 i = 0; i < n; i++)
        if (IS_RGB(i))
            d3dtex_ScoreFormat(&sc.best, &sc.sum, &sc.max, i, 5, 5, 5, 1);
    FMT_ASSERT(sc.best, 0x632);
    g_d3dFmtRGBA16 = sc.best;

    SC_BEGIN();
    for (s32 i = 0; i < n; i++)
        if (IS_RGB(i) && HAS_ALPHA(i))
            d3dtex_ScoreFormat(&sc.best, &sc.sum, &sc.max, i, 5, 5, 5, 8);
    FMT_ASSERT(sc.best, 0x650);
    g_d3dFmtRGBA16AlphaPlane = sc.best;

    SC_BEGIN();
    for (s32 i = 0; i < n; i++)
        if (IS_RGB(i))
            d3dtex_ScoreFormat(&sc.best, &sc.sum, &sc.max, i, 8, 8, 8, 0);
    FMT_ASSERT(sc.best, 0x66b);
    g_d3dFmtRGBA32 = sc.best;

    SC_BEGIN();
    for (s32 i = 0; i < n; i++)
        if (IS_RGB(i) && HAS_ALPHA(i))
            d3dtex_ScoreFormat(&sc.best, &sc.sum, &sc.max, i, 8, 8, 8, 8);
    FMT_ASSERT(sc.best, 0x688);
    g_d3dFmtRGBA32Alpha = sc.best;

    // CI4 (no alpha): palettised formats and RGB ones (penalised by 0x20) close to 8 bits per channel; a PAL4 format wins ties
    FmtPick p = {0xffff, 0x100};
    for (s32 i = 0; i < n; i++) {
        u32 k = KIND(i);
        s32 score = abs((s32)ft[i].bBits - 8) + abs((s32)ft[i].gBits - 8) + abs((s32)ft[i].rBits - 8);
        if (k == 2 || k == 3) {
            pick_better(&p, i, score + 0x20);
        } else if (k == 0 || k == 1) {
            if (score < p.sum || (score == p.sum && k == 0)) {
                p.idx = i;
                p.sum = score;
            }
        }
    }
    FMT_ASSERT(p.idx, 0x6c0);
    g_d3dFmtCI4 = p.idx;

    // CI4 / CI8 with alpha or colour key: RGB formats with alpha close to 8888
    p = (FmtPick){0xffff, 0x100};
    for (s32 i = 0; i < n; i++)
        if (IS_RGB(i) && HAS_ALPHA(i))
            pick_better(&p, i, abs((s32)ft[i].aBits - 8) + abs((s32)ft[i].bBits - 8) + abs((s32)ft[i].gBits - 8) +
                                   abs((s32)ft[i].rBits - 8));
    FMT_ASSERT(p.idx, 0x6e0);
    g_d3dFmtCI8Alpha = p.idx;
    g_d3dFmtCI4Alpha = p.idx;

    // CI8 (no alpha): PAL8 or RGB closest to 888
    p = (FmtPick){0xffff, 0x100};
    for (s32 i = 0; i < n; i++) {
        u32 k = KIND(i);
        s32 score = abs((s32)ft[i].bBits - 8) + abs((s32)ft[i].gBits - 8) + abs((s32)ft[i].rBits - 8);
        if (k == 2 || k == 3)
            pick_better(&p, i, score + 0x20);
        else if (k == 1)
            pick_better(&p, i, score);
    }
    FMT_ASSERT(p.idx, 0x70d);
    g_d3dFmtCI8 = p.idx;

    // I4 (no alpha): luminance formats with 4 bit L, or RGB ones with G (counted twice) and B near 4
    p = (FmtPick){0xffff, 0x100};
    for (s32 i = 0; i < n; i++) {
        u32 k = KIND(i);
        if (k == 2 || k == 3)
            pick_better(&p, i, abs((s32)ft[i].bBits - 4) + 2 * abs((s32)ft[i].gBits - 4) + 0x20);
        else if (k == 5)
            pick_better(&p, i, abs((s32)ft[i].gBits - 4));
    }
    FMT_ASSERT(p.idx, 0x73a);
    g_d3dFmtI4 = p.idx;

    // IA4: alpha-capable formats, luminance 4/4 or RGB with G, A and B near 4
    p = (FmtPick){0xffff, 0x100};
    for (s32 i = 0; i < n; i++) {
        if (!HAS_ALPHA(i))
            continue;
        u32 k = KIND(i);
        if (k == 2 || k == 3)
            pick_better(&p, i, abs((s32)ft[i].aBits - 4) + 2 * abs((s32)ft[i].gBits - 4) + 0x20 + abs((s32)ft[i].bBits - 4));
        else if (k == 5)
            pick_better(&p, i, abs((s32)ft[i].aBits - 4) + abs((s32)ft[i].gBits - 4));
    }
    FMT_ASSERT(p.idx, 0x76a);
    g_d3dFmtIA4 = p.idx;

    // I8 (no alpha): RGB 888 by the shared scorer, luminance by the distance of L from 8 (which then sets the maximum too)
    SC_BEGIN();
    for (s32 i = 0; i < n; i++) {
        u32 k = KIND(i);
        if (k == 2 || k == 3) {
            d3dtex_ScoreFormat(&sc.best, &sc.sum, &sc.max, i, 8, 8, 8, 0);
        } else if (k == 5) {
            s32 score = abs((s32)ft[i].gBits - 8);
            if (score < sc.sum) {
                sc.best = i;
                sc.sum = score;
                sc.max = score;
            }
        }
    }
    FMT_ASSERT(sc.best, 0x792);
    g_d3dFmtI8 = sc.best;

    // IA8: alpha-capable RGB 8888 by the shared scorer, luminance by L and A near 8
    SC_BEGIN();
    for (s32 i = 0; i < n; i++) {
        if (!HAS_ALPHA(i))
            continue;
        u32 k = KIND(i);
        if (k == 2 || k == 3) {
            d3dtex_ScoreFormat(&sc.best, &sc.sum, &sc.max, i, 8, 8, 8, 8);
        } else if (k == 5) {
            s32 score = abs((s32)ft[i].aBits - 8) + abs((s32)ft[i].gBits - 8);
            if (score < sc.sum) {
                sc.best = i;
                sc.sum = score;
                sc.max = score;
            }
        }
    }
    FMT_ASSERT(sc.best, 0x7bd);
    g_d3dFmtIA8 = sc.best;
#undef KIND
#undef IS_RGB
#undef HAS_ALPHA
#undef SC_BEGIN
}
RE_HOOK(0x00573190, d3dtex_Init);
