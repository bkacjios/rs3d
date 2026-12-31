// RE_MODERN_RENDERER: textures. Every texture is RGBA8; the texels are made by the converters of dx_glue/d3d_blit.c, with the
// sizes, padding and coordinates of dx_glue/d3d_texture.c. A texture with a palette and no transparency keeps its indices, so
// that a rotated palette shows (Direct3D 6: a PAL8 surface). Each texture has its own palette, so the index of the texture also
// serves as the HAL's palette index.
#ifdef RE_MODERN_RENDERER
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "bgfx_glue/modern_maps.h"

enum { MAX_TEXTURES = 0x800 };

typedef struct ModernTex {
    u8  paletted, dirty;          // paletted: texels are indices
    u16 flags, srcW, srcH, w, h;
    u16 palCount;                 // 0: no palette
    u32 colourKey, byteSize;
    u8* texels;                   // w * h indices or RGBA8 pixels
    u8  palette[0x300];
    u16 handle;
    u8  mips;                     // the bgfx texture has all smaller levels
    u16 maps;                     // the texture of modern_maps.c, UINT16_MAX: not made
    u8  changes;                  // of the texels: one that moves gets no maps
} ModernTex;

static ModernTex* s_tex[MAX_TEXTURES];
static u16 s_pending[MAX_TEXTURES * 2];   // handles of freed textures, for the render thread
static u32 s_pendingCount;

#define CONVERT_ARGS u8* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH
#define FORMAT_ARGS  u8 rShift, u8 rBits, u8 gShift, u8 gBits, u8 bShift, u8 bBits, u8 aShift, u8 aBits
#define RGBA8        0, 8, 8, 8, 16, 8, 24, 8
void  __fastcall hal_BlitSetInvertAlpha(u8 invert);
void* __fastcall hal_BlitP4ToP8Keyed(CONVERT_ARGS, const u8* palette, const u8* key);
void* __fastcall hal_BlitP8ToP8Keyed(CONVERT_ARGS, const u8* palette, const u8* key);
void* __fastcall hal_BlitP4To32(CONVERT_ARGS, FORMAT_ARGS, const u8* palette, const u8* key, u8 paletteHasAlpha);
void* __fastcall hal_BlitP8To32(CONVERT_ARGS, FORMAT_ARGS, const u8* palette, const u8* key, u8 paletteHasAlpha);
void* __fastcall hal_Blit1555To32(u8* dst, u16 dstW, u16 dstH, const u16* src, u16 srcW, u16 srcH, FORMAT_ARGS, const u8* key,
                                  u32 planeMode, const HalAlphaPlane* alphaInfo);
void* __fastcall hal_BlitRGB24To32(CONVERT_ARGS, FORMAT_ARGS, const u8* key);
void* __fastcall hal_BlitRGBA32To32(CONVERT_ARGS, FORMAT_ARGS, u32 unused);
void* __fastcall hal_BlitI4To32(CONVERT_ARGS, FORMAT_ARGS, const u8* key, u32 flags);
void* __fastcall hal_BlitI8To32(CONVERT_ARGS, FORMAT_ARGS, const u8* key, u32 flags);
void* __fastcall hal_BlitIA44To32(CONVERT_ARGS, FORMAT_ARGS, const u8* key);
void* __fastcall hal_BlitIA88To32(CONVERT_ARGS, FORMAT_ARGS, const u8* key);
void* __fastcall hal_BlitI4AlphaPlaneTo32(CONVERT_ARGS, FORMAT_ARGS, u32 planeMode, const HalAlphaPlane* alphaInfo);
void* __fastcall hal_BlitI8AlphaPlaneTo32(CONVERT_ARGS, FORMAT_ARGS, u32 planeMode, const HalAlphaPlane* alphaInfo);

// d3dtex_ConvertImage for one level: indices for a paletted texture, else RGBA8.
static void Convert(const ModernTex* t, u8* dst, u8** mip, const u8* palette, u8 alphaShift, const u32* key32)
{
    const u16 fl = t->flags;
    const u8* key = (const u8*)key32;
    const u8* src = mip[0];
    const u16 w = t->w, h = t->h, sw = t->srcW, sh = t->srcH;
    const HalAlphaPlane alphaInfo = {(fl & 0xc00) ? mip[1] : NULL, alphaShift};
    const u32 planeMode = 2 - ((fl & 0x800) != 0);

    hal_BlitSetInvertAlpha(0);
    switch (fl & HALTEXF_KIND_MASK) {
    case HALTEX_CI4:
        if (t->paletted)
            hal_BlitP4ToP8Keyed(dst, w, h, src, sw, sh, palette, NULL);
        else
            hal_BlitP4To32(dst, w, h, src, sw, sh, RGBA8, palette, key, (fl & HALTEXF_ALPHA) != 0);
        break;
    case HALTEX_CI8:
        if (t->paletted)
            hal_BlitP8ToP8Keyed(dst, w, h, src, sw, sh, palette, NULL);
        else
            hal_BlitP8To32(dst, w, h, src, sw, sh, RGBA8, palette, key, (fl & HALTEXF_ALPHA) != 0);
        break;
    case HALTEX_RGBA16:
        hal_Blit1555To32(dst, w, h, (const u16*)src, sw, sh, RGBA8, (fl & 0xc00) ? NULL : key, (fl & 0xc00) ? planeMode : 0,
                         (fl & 0xc00) ? &alphaInfo : NULL);
        break;
    case HALTEX_RGBA32:
        if (fl & HALTEXF_ALPHA)
            hal_BlitRGBA32To32(dst, w, h, src, sw, sh, RGBA8, 0);
        else
            hal_BlitRGB24To32(dst, w, h, src, sw, sh, RGBA8, key);
        break;
    case HALTEX_I4:
        if (fl & HALTEXF_ALPHA)
            hal_BlitIA44To32(dst, w, h, src, sw, sh, RGBA8, NULL);
        else if (!(fl & HALTEXF_INTENSITY_A) && (fl & 0xc00))
            hal_BlitI4AlphaPlaneTo32(dst, w, h, src, sw, sh, RGBA8, planeMode, &alphaInfo);
        else
            hal_BlitI4To32(dst, w, h, src, sw, sh, RGBA8, (fl & HALTEXF_INTENSITY_A) ? NULL : key, 0);
        break;
    case HALTEX_I8:
        if (fl & HALTEXF_ALPHA)
            hal_BlitIA88To32(dst, w, h, src, sw, sh, RGBA8, NULL);
        else if (!(fl & HALTEXF_INTENSITY_A) && (fl & 0xc00))
            hal_BlitI8AlphaPlaneTo32(dst, w, h, src, sw, sh, RGBA8, planeMode, &alphaInfo);
        else
            hal_BlitI8To32(dst, w, h, src, sw, sh, RGBA8, (fl & HALTEXF_INTENSITY_A) ? NULL : key, 0);
        break;
    default:
        break;
    }
}

void modern_TexInit(void)
{
    modern_TexFreeAll();
}

void modern_TexFreeAll(void)
{
    for (u32 i = 0; i < MAX_TEXTURES; i++)
        modern_TexFree((u16)i);
}

void modern_TexFree(u16 tex)
{
    if (tex >= MAX_TEXTURES || !s_tex[tex])
        return;
    if (s_tex[tex]->handle != UINT16_MAX && s_pendingCount < MAX_TEXTURES * 2)
        s_pending[s_pendingCount++] = s_tex[tex]->handle;
    if (s_tex[tex]->maps != UINT16_MAX && s_pendingCount < MAX_TEXTURES * 2)
        s_pending[s_pendingCount++] = s_tex[tex]->maps;
    free(s_tex[tex]->texels);
    free(s_tex[tex]);
    s_tex[tex] = NULL;
}

static u16 Pow2(u16 v)   // at least 16, as the Direct3D 6 driver
{
    u16 p = 16;
    while (p < v)
        p <<= 1;
    return p;
}

u16 modern_TexCreate(u16 oldTex, u8** mip, const u8* palette, u16 w, u16 h, u16 flags, u8 mipCount, u8 alphaShift,
                     const u32* key)
{
    if (oldTex != 0xffff)
        modern_TexFree(oldTex);
    if (!(flags & HALTEXF_SINGLELEVEL) && mipCount != 1)   // the Direct3D 6 driver has no mipmaps either
        return 0xffff;
    u16 i = 0;
    while (i < MAX_TEXTURES && s_tex[i])
        i++;
    if (i == MAX_TEXTURES)
        return 0xffff;
    ModernTex* t = calloc(1, sizeof *t);
    if (!t)
        return 0xffff;
    const u32 kind = flags & HALTEXF_KIND_MASK;
    const int keyed = (flags & HALTEXF_COLOURKEY) != 0;
    t->flags = flags;
    t->srcW = w;
    t->srcH = h;
    t->w = Pow2(w);
    t->h = Pow2(h);
    t->handle = t->maps = UINT16_MAX;
    if (keyed)
        t->colourKey = *key;
    t->palCount = kind == HALTEX_CI4 ? 0x10 : kind == HALTEX_CI8 ? 0x100 : 0;
    t->paletted = t->palCount && !keyed && !(flags & HALTEXF_ALPHA);
    t->byteSize = (u32)t->w * t->h * (t->paletted ? 1 : 4);
    t->texels = calloc(1, t->byteSize);
    if (!t->texels) {
        free(t);
        return 0xffff;
    }
    if (t->palCount)
        memcpy(t->palette, palette, t->palCount * 3u);
    Convert(t, t->texels, mip, palette, alphaShift, keyed ? &t->colourKey : NULL);
    t->dirty = 1;
    s_tex[i] = t;
    return i;
}

void modern_TexGetSize(u16 tex, u16* w, u16* h)
{
    const ModernTex* t = tex < MAX_TEXTURES ? s_tex[tex] : NULL;
    *w = t ? t->srcW : 0;
    *h = t ? t->srcH : 0;
}

u16 modern_TexGetFlags(u16 tex)
{
    return tex < MAX_TEXTURES && s_tex[tex] ? s_tex[tex]->flags : 0;
}

u16 modern_TexGetPalette(u16 tex)
{
    return tex < MAX_TEXTURES && s_tex[tex] && s_tex[tex]->palCount ? tex : 0xffff;
}

// d3dtex_RotatePalette, with its quirk: upwards, the last entry goes to entry 0 and not to `first`.
u8 modern_TexRotatePalette(u16 pal, u8 first, u16 count, s8 dir)
{
    ModernTex* t = pal < MAX_TEXTURES ? s_tex[pal] : NULL;
    const u32 end = (u32)first + count;
    if (!t || !count || end >= t->palCount)
        return 0;
    u8* p = t->palette;
    u8 c[3];
    if (dir < 0) {
        memcpy(c, p + first * 3, 3);
        memmove(p + first * 3, p + first * 3 + 3, (count - 1u) * 3);
        memcpy(p + (end - 1) * 3, c, 3);
    } else {
        memcpy(c, p + (end - 1) * 3, 3);
        memmove(p + first * 3 + 3, p + first * 3, (count - 1u) * 3);
        memcpy(p, c, 3);
    }
    if (t->paletted) {
        t->dirty = 1;
        t->changes += t->changes < 0xff;
    }
    return 1;
}

// Animated textures: the caller fills a buffer with the texels and, after them, the palette.
void modern_TexLock(u16 tex, HalTexLock* lock)
{
    const ModernTex* t = s_tex[tex];
    lock->texIdx = tex;
    lock->bufferSize = t->byteSize + t->palCount * 3u;
    memcpy(lock->colourKey, &t->colourKey, 4);
    lock->texFlags = t->flags;
    lock->ownsBuffer = 0;
}

void modern_TexUnlock(HalTexLock* lock, const u8* buf)
{
    ModernTex* t = s_tex[(u16)lock->texIdx];
    memcpy(t->texels, buf, t->byteSize);
    t->changes += t->changes < 0xff;
    if (t->paletted)
        memcpy(t->palette, buf + t->byteSize, t->palCount * 3u);
    t->dirty = 1;
}

void modern_TexConvertFrame(HalTexLock* lock, u8* buf, u16 tex, u8** mip, const u8* palette, const u32* key)
{
    const ModernTex* t = s_tex[tex];
    (void)lock;
    Convert(t, buf, mip, palette, 1, key);
    if (t->paletted)
        memcpy(buf + t->byteSize, palette, t->palCount * 3u);
}

void modern_TexGetPixelFormat(u16 tex, HalPixelFormatDesc* out)
{
    if (s_tex[tex]->paletted) {
        out->type = 2;
        out->bpp = 8;
        return;
    }
    out->type = 4;
    out->bpp = 32;
    out->rShift = 0;
    out->gShift = 8;
    out->bShift = 16;
    out->aShift = 24;
    out->rBits = out->gBits = out->bBits = out->aBits = 8;
}

u8 modern_TexInfo(u16 tex, u16* flags, ModernTexScale* scale)
{
    const ModernTex* t = tex < MAX_TEXTURES ? s_tex[tex] : NULL;
    if (!t)
        return 0;
    *flags = t->flags;
    // d3dtex_SelectFormatAndSize: the outermost texel centres are the edges of the picture
    scale->uScale = (f32)(t->srcW - 1) / (f32)t->w;
    scale->vScale = (f32)(t->srcH - 1) / (f32)t->h;
    scale->uBias = 0.5f / (f32)(t->srcW - 1);
    scale->vBias = 0.5f / (f32)(t->srcH - 1);
    return 1;
}

int modern_TexColor(u16 tex, f32 u, f32 v, f32 rgb[3])
{
    const ModernTex* t = tex < MAX_TEXTURES ? s_tex[tex] : NULL;
    if (!t || !(u > -1000.0f && u < 1000.0f && v > -1000.0f && v < 1000.0f))
        return 0;
    const u32 x = (u32)(s32)((u + 1024.0f) * t->w) & (t->w - 1u), y = (u32)(s32)((v + 1024.0f) * t->h) & (t->h - 1u);   // powers of 2
    const u8* c = t->texels + (y * t->w + x) * (t->paletted ? 1 : 4);
    if (t->paletted)
        c = t->palette + (*c < t->palCount ? *c : 0) * 3;
    for (int k = 0; k < 3; k++)
        rgb[k] = (f32)c[k] * (1.0f / 255.0f);
    return 1;
}

// ---- render thread ----

// The next smaller level: the mean of four pixels each, weighted with their alpha so that the colour of transparent ones does
// not show at the edges. Colour keyed textures have no half transparent pixels, in any level.
static void Halve(u8* out, const u8* in, u32 w, u32 h, int keyed)
{
    const u32 nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
    for (u32 y = 0; y < nh; y++)
        for (u32 x = 0; x < nw; x++, out += 4) {
            const u32 x1 = w > 1 ? 1 : 0, y1 = h > 1 ? w : 0, at = (h > 1 ? y * 2 : 0) * w + (w > 1 ? x * 2 : 0);
            const u8* p[4] = {in + at * 4, in + (at + x1) * 4, in + (at + y1) * 4, in + (at + x1 + y1) * 4};
            const u32 a = (u32)p[0][3] + p[1][3] + p[2][3] + p[3][3];
            for (int c = 0; c < 3; c++)
                out[c] = a ? (u8)((p[0][c] * p[0][3] + p[1][c] * p[1][3] + p[2][c] * p[2][3] + p[3][c] * p[3][3] + a / 2) / a)
                           : (u8)((p[0][c] + p[1][c] + p[2][c] + p[3][c] + 2) / 4);
            out[3] = keyed ? (a >= 2 * 255 ? 255 : 0) : (u8)((a + 2) / 4);
        }
}

// Smoothing mixes a pixel at an edge with the transparent one beside it, whose colour is the colour key: the people in the
// hangar had a red outline. Transparent pixels get the mean colour of their visible neighbours and stay transparent.
static void HideKey(u8* px, u32 w, u32 h)
{
    for (u32 y = 0; y < h; y++)
        for (u32 x = 0; x < w; x++) {
            u8* p = px + (y * w + x) * 4;
            u32 sum[3] = {0, 0, 0}, n = 0;
            if (p[3])
                continue;
            for (u32 y1 = y ? y - 1 : 0; y1 <= y + 1 && y1 < h; y1++)
                for (u32 x1 = x ? x - 1 : 0; x1 <= x + 1 && x1 < w; x1++) {
                    const u8* q = px + (y1 * w + x1) * 4;
                    if (!q[3])
                        continue;
                    for (int c = 0; c < 3; c++)
                        sum[c] += q[c];
                    n++;
                }
            for (int c = 0; n && c < 3; c++)
                p[c] = (u8)((sum[c] + n / 2) / n);
        }
}

static void Pixels(const ModernTex* t, u8* out)   // as RGBA8
{
    const u32 n = (u32)t->w * t->h;
    if (t->paletted) {
        u32 rgba[0x100];
        for (u32 i = 0; i < 0x100; i++) {
            const u8* e = t->palette + (i < t->palCount ? i : 0) * 3;
            rgba[i] = e[0] | (u32)e[1] << 8 | (u32)e[2] << 16 | 0xff000000u;
        }
        for (u32 i = 0; i < n; i++)
            ((u32*)out)[i] = rgba[t->texels[i]];
    } else {
        memcpy(out, t->texels, n * 4);
        if (t->flags & HALTEXF_COLOURKEY)
            HideKey(out, t->w, t->h);
    }
}

static void Upload(const ModernTex* t)
{
    const u32 n = (u32)t->w * t->h;
    const int keyed = (t->flags & HALTEXF_COLOURKEY) != 0;
    const bgfx_texture_handle_t handle = {t->handle};
    const bgfx_memory_t* mem = bgfx_alloc(n * 4);
    Pixels(t, mem->data);
    if (t->mips) {
        // what is beyond the picture would get into it in the smaller levels: repeat the edge there
        u32* px = (u32*)mem->data;
        for (u32 y = 0; y < t->h; y++)
            for (u32 x = y < t->srcH ? t->srcW : 0; x < t->w; x++)
                px[y * t->w + x] = px[(y < t->srcH ? y : t->srcH - 1u) * t->w + (x < t->srcW ? x : t->srcW - 1u)];
        u8* level = malloc(n * 4);
        u32 w = t->w, h = t->h;
        if (level)
            memcpy(level, px, n * 4);
        for (u8 m = 1; level && (w > 1 || h > 1); m++) {
            const u32 nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
            const bgfx_memory_t* small = bgfx_alloc(nw * nh * 4);
            Halve(small->data, level, w, h, keyed);
            if (keyed)
                HideKey(small->data, nw, nh);
            memcpy(level, small->data, nw * nh * 4);
            w = nw;
            h = nh;
            bgfx_update_texture_2d(handle, 0, m, 0, 0, (u16)w, (u16)h, small, UINT16_MAX);
        }
        free(level);
    }
    bgfx_update_texture_2d(handle, 0, 0, 0, 0, t->w, t->h, mem, UINT16_MAX);
}

u16 modern_TexBind(u16 tex)
{
    ModernTex* t = tex < MAX_TEXTURES ? s_tex[tex] : NULL;
    if (!t)
        return UINT16_MAX;
    const u8 mips = g_modernOptions.filter != MODERN_FILTER_ORIGINAL;
    if (t->handle != UINT16_MAX && t->mips != mips) {
        bgfx_destroy_texture((bgfx_texture_handle_t){t->handle});
        t->handle = UINT16_MAX;
    }
    if (t->handle == UINT16_MAX) {
        t->handle = bgfx_create_texture_2d(t->w, t->h, mips, 1, BGFX_TEXTURE_FORMAT_RGBA8, 0, NULL, 0).idx;
        t->mips = mips;
        t->dirty = 1;
    }
    if (t->dirty && t->handle != UINT16_MAX) {
        Upload(t);
        t->dirty = 0;
    }
    return t->handle;
}

#if !defined RE_3DS && !defined RE_S30       // for modern_dev.c only
// The maps of a texture (modern_maps.c) with all smaller levels; UINT16_MAX: none, or not yet.
static u8 s_mapsLeft;                     // how many may still be made in this frame

u16 modern_TexBindMaps(u16 tex)
{
    ModernTex* t = tex < MAX_TEXTURES ? s_tex[tex] : NULL;
    if (!t || t->changes > 1)             // made anew in each frame they would cost too much
        return UINT16_MAX;
    if (t->maps != UINT16_MAX || !s_mapsLeft)
        return t->maps;
    s_mapsLeft--;
    const u32 scale = (u32)modern_MapScale(t->srcW, t->srcH);
    u32 w = t->w * scale, h = t->h * scale;
    const u32 pw = t->srcW * scale, ph = t->srcH * scale;
    u8* px = malloc((size_t)t->w * t->h * 4);
    u8* level = malloc((size_t)w * h * 4);
    if (px && level) {
        Pixels(t, px);
        if (modern_MakeMaps(level, w * 4, px, t->w * 4u, t->srcW, t->srcH)) {
            for (u32 y = 0; y < h; y++)   // beyond the picture its edge, as in Upload
                for (u32 x = y < ph ? pw : 0; x < w; x++)
                    memcpy(level + (y * w + x) * 4, level + ((y < ph ? y : ph - 1) * w + (x < pw ? x : pw - 1)) * 4, 4);
            const bgfx_texture_handle_t handle =
                bgfx_create_texture_2d((u16)w, (u16)h, true, 1, BGFX_TEXTURE_FORMAT_RGBA8, 0, NULL, 0);
            t->maps = handle.idx;
            for (u8 m = 0; handle.idx != UINT16_MAX; m++) {
                bgfx_update_texture_2d(handle, 0, m, 0, 0, (u16)w, (u16)h, bgfx_copy(level, w * h * 4), UINT16_MAX);
                if (w == 1 && h == 1)
                    break;
                const u32 nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1, x1 = w > 1, y1 = h > 1 ? w : 0;
                for (u32 y = 0; y < nh; y++)
                    for (u32 x = 0; x < nw; x++) {
                        const u32 at = (h > 1 ? y * 2 : 0) * w + (w > 1 ? x * 2 : 0);
                        for (u32 c = 0; c < 4; c++)
                            level[(y * nw + x) * 4 + c] = (u8)((level[at * 4 + c] + level[(at + x1) * 4 + c] +
                                                                level[(at + y1) * 4 + c] + level[(at + x1 + y1) * 4 + c] + 2) / 4);
                    }
                w = nw;
                h = nh;
            }
        }
    }
    free(px);
    free(level);
    return t->maps;
}
#endif

void modern_TexDestroyPending(void)   // bgfx keeps them alive for what is already submitted
{
#if !defined RE_3DS && !defined RE_S30
    s_mapsLeft = 3;
#endif
    while (s_pendingCount)
        bgfx_destroy_texture((bgfx_texture_handle_t){s_pending[--s_pendingCount]});
}
#endif
