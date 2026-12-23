// Glide backend, texture cache and textures (glide.c): 0x0056f780..0x005711e0.
//
// Textures live in a host copy already converted to the Glide texel format (GlideTexture.texels) and are
// downloaded into TMU memory on demand. TMU memory is a per-TMU list of free blocks plus an LRU list of used
// blocks (head = most recently bound, tail = eviction candidate). Block addresses come from grTexMinAddress /
// grTexMaxAddress, sizes are multiples of 0x800. All Glide calls go through the function table that glide_LoadDll
// fills (glide_glue/glide.h). Two-TMU split mode (RGB565 on TMU0 + ARGB8332 on TMU1, texture.splitTmu) is dead code: the
// flag is cleared by glide_TexSetupInfo and never set, but the paths are kept.
#pragma GCC optimize("excess-precision=standard")
#include <string.h>
#include "re/hook.h"
#include "glide_glue/glide.h"
RE_VAR_DEF(0x0072E4E8, 0x8, GlideTexBlock*[2], g_glideTexUsed);
RE_VAR_DEF(0x0072E4F0, 0x8, GlideTexBlock*[2], g_glideTexFree);
RE_VAR_DEF(0x0072E500, 0x4000, GlidePaletteSlot[0x800], g_glidePalettes);
RE_VAR_DEF(0x00732500, 0x2000, GlideTexture*[0x800], g_glideTextures);

// tested by glide_TexInit (& 0x1000). The address is inside the renderer's list, entry 556: nothing else is known to be there.
RE_VAR(0x0073DD20, u32[0x1000], g_halSolidList);
#define g_glideDriverCaps     (g_halSolidList[0x8B3])

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 size));

#define g_halMaterials RE_ARRAY(0x0079ae80, HalMaterial)

// Image converters (dx_glue/d3d_blit.c); every one returns the destination advanced past the converted level.
RE_FUNC(0x0057D9C0, void*, __fastcall, hal_BlitP4ToAP88PalAlpha, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* paletteRGBA, u32 unused));
RE_FUNC(0x0057DB50, void*, __fastcall, hal_BlitP8ToAP88PalAlpha, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* paletteRGBA, u32 unused));
RE_FUNC(0x0057D780, void*, __fastcall, hal_BlitP4ToP8Keyed, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* paletteRGB, const u8* keyRGB));
RE_FUNC(0x0057DC70, void*, __fastcall, hal_BlitP8ToP8Keyed, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* paletteRGB, const u8* keyRGB));
RE_FUNC(0x0057E9E0, void*, __fastcall, hal_Blit1555To16,
        (void* dst, u16 dstW, u16 dstH, const u16* src, u16 srcW, u16 srcH, u8 rShift, u8 rBits, u8 gShift, u8 gBits, u8 bShift, u8 bBits,
         u8 aShift, u8 aBits, const u8* keyRGB, u32 planeMode, const HalAlphaPlane* alphaInfo));
RE_FUNC(0x0057F430, void*, __fastcall, hal_BlitRGBA32To16,
        (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u8 rShift, u8 rBits, u8 gShift, u8 gBits, u8 bShift, u8 bBits,
         u8 aShift, u8 aBits, u32 unused));
RE_FUNC(0x0057EFA0, void*, __fastcall, hal_BlitRGB24To16,
        (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u8 rShift, u8 rBits, u8 gShift, u8 gBits, u8 bShift, u8 bBits,
         u8 aShift, u8 aBits, const u8* keyRGB));
RE_FUNC(0x0057F1B0, void*, __fastcall, hal_BlitRGB24ToARGB8332, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH));
RE_FUNC(0x0057DEA0, void*, __fastcall, hal_BlitIA44ToAI44, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 unused));
RE_FUNC(0x0057E920, void*, __fastcall, hal_BlitIA88ToAI88, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 unused));
RE_FUNC(0x0057CAE0, void*, __fastcall, hal_BlitI4ToAI88, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* keyIndex, u32 flags));
RE_FUNC(0x0057E200, void*, __fastcall, hal_BlitI8ToAI88, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, const u8* keyIndex, u32 flags));
RE_FUNC(0x0057CE90, void*, __fastcall, hal_BlitI4AlphaPlaneToAI88, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 planeMode, const HalAlphaPlane* alphaInfo));
RE_FUNC(0x0057E3A0, void*, __fastcall, hal_BlitI8AlphaPlaneToAI88, (void* dst, u16 dstW, u16 dstH, const u8* src, u16 srcW, u16 srcH, u32 planeMode, const HalAlphaPlane* alphaInfo));

// ------------------------------------------------------------------ TMU memory (free / used block lists)

// 0056f780: one free block per TMU spanning [min, max). Owner and lastFrame of the new blocks stay uninitialised.
u8 glide_TexMemInit(void)
{
    g_glideTexUsed[0] = NULL;
    g_glideTexUsed[1] = NULL;
    g_glideTexFree[0] = NULL;
    g_glideTexFree[1] = NULL;
    for (s32 t = 0; t < g_glideNumTmus; t++) {
        GlideTexBlock* blk = gsys_malloc(sizeof(GlideTexBlock), 0);
        if (blk == NULL)
            return 0;
        g_glideTexFree[t] = blk;
        blk->next = NULL;
        blk->prev = NULL;
        blk->start = g_glideTmuMinAddr[t];
        blk->tmu = (u8)t;
        blk->size = g_glideTmuMaxAddr[t] - g_glideTmuMinAddr[t];
    }
    g_glideTexFrame = 0;
    return 1;
}
RE_HOOK(0x0056F780, glide_TexMemInit);

// 0056f800: frees every block node of both lists of each TMU (the list heads are left dangling).
void glide_TexMemShutdown(void)
{
    for (s32 t = 0; t < g_glideNumTmus; t++) {
        GlideTexBlock* b = g_glideTexUsed[t];
        while (b != NULL) {
            GlideTexBlock* next = b->next;
            gsys_free(b);
            b = next;
        }
        b = g_glideTexFree[t];
        while (b != NULL) {
            GlideTexBlock* next = b->next;
            gsys_free(b);
            b = next;
        }
    }
}
RE_HOOK(0x0056F800, glide_TexMemShutdown);

// 0056f860: evict a used block: clear the owner's slot, unlink it from the LRU list, then put it on the free
// list (merged into an address-adjacent free block when `coalesce`, in which case the node is freed).
u8 __fastcall glide_TexBlockFree(GlideTexBlock* blk, u8 coalesce)
{
    blk->owner->tmuBlock[blk->tmu] = NULL;
    if (blk->prev != NULL)
        blk->prev->next = blk->next;
    else
        g_glideTexUsed[blk->tmu] = blk->next;
    if (blk->next != NULL)
        blk->next->prev = blk->prev;
    if (coalesce) {
        GlideTexBlock* p = g_glideTexFree[blk->tmu];
        if (p != NULL) {
            u32 size = blk->size;
            u32 start = blk->start;
            u32 end = start + size;
            do {
                if (p->start == end) {            // p begins right after blk
                    p->start = start;
                    p->size += blk->size;
                    gsys_free(blk);
                    return 1;
                }
                if (p->start + p->size == start) { // p ends right before blk
                    p->size += blk->size;
                    gsys_free(blk);
                    return 1;
                }
                p = p->next;
            } while (p != NULL);
        }
    }
    blk->prev = NULL;
    blk->next = g_glideTexFree[blk->tmu];
    if (blk->next != NULL)
        blk->next->prev = blk;
    g_glideTexFree[blk->tmu] = blk;
    return 1;
}
RE_HOOK(0x0056F860, glide_TexBlockFree);

// 0056fc70: take `size` bytes from the front of free block `freeBlk` for `owner` and make them the head of the
// used list. An exact fit reuses the node; otherwise the node keeps the remainder (merged into an adjacent free
// block, whose node then absorbs it, when there is one) and a new 0x1c byte node describes the taken part.
u8 __fastcall glide_TexBlockTake(GlideTexBlock* freeBlk, GlideTexBlock** out, u32 size, u8 tmu, GlideTexture* owner,
                                 GlideTexBlock** freeHead, GlideTexBlock** usedHead)
{
    GlideTexBlock* blk = freeBlk;
    if (size == blk->size) {
        if (blk->prev != NULL)
            blk->prev->next = blk->next;
        else
            *freeHead = blk->next;
        if (blk->next != NULL)
            blk->next->prev = blk->prev;
    } else {
        u32 start = blk->start;
        u32 newStart = start + size;
        u32 remain = blk->size - size;
        blk->start = newStart;
        blk->size = remain;
        // the walk starts at the list of the tmu argument and includes blk itself
        GlideTexBlock* p = g_glideTexFree[tmu];
        while (p != NULL) {
            if (p->start == newStart + remain) {       // p begins right after the remainder
                p->start = newStart;
                p->size += blk->size;
                break;
            }
            if (p->start + p->size == newStart) {      // p ends right before the remainder
                p->size += remain;
                break;
            }
            p = p->next;
        }
        if (p != NULL) {
            // the remainder was merged: the old node goes away
            if (blk->prev != NULL)
                blk->prev->next = blk->next;
            else
                *freeHead = blk->next;
            if (blk->next != NULL)
                blk->next->prev = blk->prev;
            gsys_free(blk);
        }
        GlideTexBlock* nb = gsys_malloc(sizeof(GlideTexBlock), 0);
        if (nb == NULL)
            return 0;
        nb->start = start;
        nb->size = size;
        nb->tmu = tmu;
        blk = nb;
    }
    blk->prev = NULL;
    blk->next = *usedHead;
    if (blk->next != NULL)
        blk->next->prev = blk;
    *usedHead = blk;
    blk->owner = owner;
    blk->lastFrame = g_glideTexFrame;
    *out = blk;
    return 1;
}
RE_HOOK(0x0056FC70, glide_TexBlockTake);

static void glide_WaitIdle(void)
{
    if (grSstIsBusy()) {
        while (grSstIsBusy())
            ;
    }
}

// 0056fad0: give `tex` a block on `tmu`. With a free block that fits (`fit`) it is carved directly; otherwise the
// least recently used blocks (tail of the used list) are evicted one at a time until one is large enough
// (sizes[sizeIdx]); as a last resort every used block of the TMU is evicted.
// Original bugs kept: TexBlockTake always receives sizes[0] (not sizes[sizeIdx]); the eviction paths pass tmu 0 to
// TexBlockTake (a new node for TMU1 gets tmu = 0); and after the last-resort eviction freeBlk is NULL, so the
// original dereferences a null pointer there.
u8 __fastcall glide_TexAllocOnTmu(GlideTexture* tex, u8 tmu, u8 sizeIdx, GlideTexBlock* fit, u32* sizes)
{
    u32 t = tmu;
    if (fit != NULL)
        return glide_TexBlockTake(fit, &tex->tmuBlock[t], sizes[0], tmu, tex, &g_glideTexFree[t], &g_glideTexUsed[t]);
    GlideTexBlock* tail = g_glideTexUsed[t];
    if (tail == NULL)
        return 0;
    while (tail->next != NULL)
        tail = tail->next;
    u32* need = &sizes[sizeIdx];
    for (GlideTexBlock* b = tail; b != NULL; b = b->prev) {
        if (b->size < *need)
            continue;
        if (b->lastFrame == g_glideTexFrame)
            glide_WaitIdle();
        GlideTexBlock* other = b->owner->tmuBlock[b->tmu ^ 1];
        if (glide_TexBlockFree(b, 0)) {
            if (other != NULL)
                glide_TexBlockFree(other, 1);
            return glide_TexBlockTake(b, &tex->tmuBlock[t], sizes[0], 0, tex, &g_glideTexFree[t], &g_glideTexUsed[t]);
        }
    }
    glide_WaitIdle();
    GlideTexBlock* b = tail;
    while (b != NULL) {
        GlideTexBlock* prev = b->prev;
        GlideTexBlock* other = b->owner->tmuBlock[b->tmu ^ 1];
        if (glide_TexBlockFree(b, 1) && other != NULL)
            glide_TexBlockFree(other, 1);
        b = prev;
    }
    return glide_TexBlockTake(NULL, &tex->tmuBlock[t], sizes[0], 0, tex, &g_glideTexFree[t], &g_glideTexUsed[t]);
}
RE_HOOK(0x0056FAD0, glide_TexAllocOnTmu);

// 0056f930: pick TMU memory for a texture. 1 TMU: first fit on TMU0. 2 TMUs: first fit on both, then the TMU with
// more total free memory when both fit (TMU1 only when strictly more), the one that fits otherwise.
u8 __fastcall glide_TexAllocTmu(GlideTexture* tex)
{
    u32 sizes[2];
    if (g_glideNumTmus == 1) {
        tex->tmuBlock[1] = NULL;
        sizes[0] = (grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tex->info) + 0x7ff) & ~0x7ffu;
        GlideTexBlock* fit = g_glideTexFree[0];
        while (fit != NULL && fit->size < sizes[0])
            fit = fit->next;
        return glide_TexAllocOnTmu(tex, 0, 0, fit, sizes);
    }
    if (tex->splitTmu == 0) {
        sizes[0] = (grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tex->info) + 0x7ff) & ~0x7ffu;
        GlideTexBlock* fit0 = NULL;
        u32 total0 = 0;
        for (GlideTexBlock* p = g_glideTexFree[0]; p != NULL; p = p->next) {
            if (p->size >= sizes[0] && fit0 == NULL)
                fit0 = p;
            total0 += p->size;
        }
        GlideTexBlock* fit1 = NULL;
        u32 total1 = 0;
        for (GlideTexBlock* p = g_glideTexFree[1]; p != NULL; p = p->next) {
            if (p->size >= sizes[0] && fit1 == NULL)
                fit1 = p;
            total1 += p->size;
        }
        u8 tmu = 0;
        GlideTexBlock* fit = fit0;
        if (fit0 == NULL || (fit1 != NULL && total0 < total1)) {
            fit = fit1;
            tmu = 1;
        }
        return glide_TexAllocOnTmu(tex, tmu, 0, fit, sizes);
    }
    // split mode: RGB565 half on TMU0, ARGB8332 half on TMU1
    sizes[0] = (grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tex->info) + 0x7ff) & ~0x7ffu;
    sizes[1] = (grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tex->info2) + 0x7ff) & ~0x7ffu;
    GlideTexBlock* fit = g_glideTexFree[0];
    while (fit != NULL && fit->size < sizes[0])
        fit = fit->next;
    if (!glide_TexAllocOnTmu(tex, 0, 0, fit, sizes))
        return 0;
    fit = g_glideTexFree[1];
    while (fit != NULL && fit->size < sizes[1])
        fit = fit->next;
    if (!glide_TexAllocOnTmu(tex, 1, 1, fit, sizes))
        return 0;
    return 1;
}
RE_HOOK(0x0056F930, glide_TexAllocTmu);

// ------------------------------------------------------------------ palettes

// 005705e0
GuTexPalette* __fastcall glide_PaletteGet(u16 palIdx)
{
    return g_glidePalettes[palIdx].data;
}
RE_HOOK(0x005705E0, glide_PaletteGet);

// 005705f0
void __fastcall glide_PaletteFree(u16 palIdx)
{
    GlidePaletteSlot* slot = &g_glidePalettes[palIdx];
    if (slot->data != NULL) {
        gsys_free(slot->data);
        slot->data = NULL;
    }
}
RE_HOOK(0x005705F0, glide_PaletteFree);

// 00570620: convert palette entries to 0xAARRGGBB (bytes B, G, R, A). Fills `count - first` entries from the start of
// src into the start of dst (first is only used for the count: the original never offsets either pointer). Fails
// when first + count (16 bit) exceeds the table size of the texture kind (16 for CI4, 256 for CI8). src has 4 bytes
// per entry with srcHasAlpha, else 3; without alpha the alpha is 0xff, or 0 where the colour equals the key.
u8 __fastcall glide_PaletteConvert(u32* dst, u16 texFlags, u8* src, u8 first, u16 count, u8 srcHasAlpha, u8* colourKey)
{
    u16 end = (u16)(count + first);
    u16 limit = (texFlags & 0xf) ? 0x100 : 0x10;
    if (end > limit)
        return 0;
    if (first >= end)
        return 1;
    u32 n = (u32)end - first;
    u8* out = (u8*)dst;
    if (srcHasAlpha) {
        for (; n != 0; n--) {
            out[0] = src[2];
            out[1] = src[1];
            out[2] = src[0];
            out[3] = src[3];
            src += 4;
            out += 4;
        }
    } else if (colourKey != NULL) {
        for (; n != 0; n--) {
            out[0] = src[2];
            out[1] = src[1];
            out[2] = src[0];
            out[3] = (src[0] == colourKey[0] && src[1] == colourKey[1] && src[2] == colourKey[2]) ? 0 : 0xff;
            src += 3;
            out += 4;
        }
    } else {
        for (; n != 0; n--) {
            out[0] = src[2];
            out[1] = src[1];
            out[2] = src[0];
            out[3] = 0xff;
            src += 3;
            out += 4;
        }
    }
    return 1;
}
RE_HOOK(0x00570620, glide_PaletteConvert);

// 00570740: allocate palette `palIdx` (0xffff = first free slot, which then records texFlags) and fill it from the
// RGB / RGBA source with the slot's flags. Returns the slot, 0xffff when the table is full or malloc fails.
// Original bug kept: with a full table the flags are still stored to slot 0x800, one past the array.
u16 __fastcall glide_PaletteCreate(u16 palIdx, u8* src, u16 texFlags, u32* colourKey)
{
    u16 slot = palIdx;
    if (slot == 0xffff) {
        slot = 0;
        do {
            if (g_glidePalettes[slot].data == NULL)
                break;
            slot++;
        } while (slot < 0x800);
        g_glidePalettes[slot].texFlags = texFlags;
    }
    if (slot == 0x800)
        return 0xffff;
    u16 entries = (texFlags & 0xf) ? 0x100 : 0x10;
    GuTexPalette* data = gsys_malloc((u32)entries << 2, 0);
    g_glidePalettes[slot].data = data;
    if (data == NULL)
        return 0xffff;
    u16 fl = g_glidePalettes[slot].texFlags;
    glide_PaletteConvert((u32*)data, fl, src, 0, entries, (fl >> 15) & 1, (fl & 0x4000) ? (u8*)colourKey : NULL);
    return slot;
}
RE_HOOK(0x00570740, glide_PaletteCreate);

// 00570800: rotate palette entries [first, first + count) by one (dir < 0: towards lower indices, else towards
// higher). Fails (0) without the palette or when first + count reaches the table size.
// Original bug kept: the upward rotation stores the wrapped entry into entry 0, not entry `first`.
u8 __fastcall glide_PaletteRotate(u16 palIdx, u8 first, u16 count, s8 dir)
{
    u32* data = (u32*)g_glidePalettes[palIdx].data;
    if (data == NULL)
        return 0;
    u32 end = (u32)count + first;
    u32 limit = (g_glidePalettes[palIdx].texFlags & 0xf) ? 0x100 : 0x10;
    if ((s32)end >= (s32)limit)
        return 0;
    if (dir < 0) {
        u32 saved = data[first];
        u16 i = (u16)(first + 1);
        while (i < end) {
            data[i - 1] = data[i];
            i++;
        }
        data[end - 1] = saved;
        return 1;
    }
    u32 saved = data[end - 1];
    u16 hi = (u16)(first + count - 1);
    if (hi > first) {
        u32* p = &data[hi];
        for (u32 n = hi - first; n != 0; n--) {
            p[0] = p[-1];
            p--;
        }
    }
    data[0] = saved;
    return 1;
}
RE_HOOK(0x00570800, glide_PaletteRotate);

// ------------------------------------------------------------------ texture binding and download

// 00570090: advance the LRU frame stamp (reached through the jmp thunk 005766c0).
void glide_TexNextFrame(void)
{
    g_glideTexFrame++;
}
RE_HOOK(0x00570090, glide_TexNextFrame);

// 005766c0: jump to glide_TexNextFrame (what hal_BeginFrame calls).
void __cdecl thunk_glide_TexNextFrame(void)
{
    glide_TexNextFrame();
}
RE_HOOK(0x005766C0, thunk_glide_TexNextFrame);

// 00570e60
u8 __fastcall glide_TexIsResident(GlideTexture* tex)
{
    return tex->tmuBlock[0] != NULL || tex->tmuBlock[1] != NULL;
}
RE_HOOK(0x00570E60, glide_TexIsResident);

// 0056ffe0: download the host copy into the texture's TMU block(s).
void __fastcall glide_TexDownload(GlideTexture* tex)
{
    if (g_glideNumTmus == 1) {
        tex->info.data = tex->texels;
        grTexDownloadMipMap(0, tex->tmuBlock[0]->start, GR_MIPMAPLEVELMASK_BOTH, &tex->info);
        return;
    }
    if (tex->splitTmu == 0) {
        tex->info.data = tex->texels;
        if (tex->tmuBlock[0] != NULL)
            grTexDownloadMipMap(0, tex->tmuBlock[0]->start, GR_MIPMAPLEVELMASK_BOTH, &tex->info);
        else
            grTexDownloadMipMap(1, tex->tmuBlock[1]->start, GR_MIPMAPLEVELMASK_BOTH, &tex->info);
        return;
    }
    // split: RGB565 plane first, then the ARGB8332 plane
    tex->info2.data = tex->texels;
    tex->info.data = tex->texels + ((u32)tex->texHeight * tex->texWidth) * 2;
    grTexDownloadMipMap(0, tex->tmuBlock[0]->start, GR_MIPMAPLEVELMASK_BOTH, &tex->info);
    grTexDownloadMipMap(1, tex->tmuBlock[1]->start, GR_MIPMAPLEVELMASK_BOTH, &tex->info2);
}
RE_HOOK(0x0056FFE0, glide_TexDownload);

// Move a used block to the head of its TMU's LRU list and stamp it with the current frame.
static void glide_TexBlockTouch(GlideTexBlock* blk)
{
    if (blk->prev != NULL) {
        blk->prev->next = blk->next;
        if (blk->next != NULL)
            blk->next->prev = blk->prev;
        GlideTexBlock* head = g_glideTexUsed[blk->tmu];
        blk->next = head;
        head->prev = blk;
        blk->prev = NULL;
        g_glideTexUsed[blk->tmu] = blk;
    }
    blk->lastFrame = g_glideTexFrame;
}

// 0056fd90: make the texture resident (refresh its LRU position, or allocate and download it) and load its palette
// into every TMU that holds it. Returns 0 when no TMU memory could be found.
u8 __fastcall glide_TexBind(GlideTexture* tex)
{
    u8 resident;
    if (tex->splitTmu == 0) {
        if (tex->tmuBlock[0] != NULL) {
            glide_TexBlockTouch(tex->tmuBlock[0]);
            resident = 1;
        } else if (tex->tmuBlock[1] != NULL) {
            glide_TexBlockTouch(tex->tmuBlock[1]);
            resident = 2;
        } else {
            if (!glide_TexAllocTmu(tex))
                return 0;
            glide_TexDownload(tex);
            resident = (tex->tmuBlock[0] != NULL) ? 1 : 0;
            if (tex->tmuBlock[1] != NULL)
                resident |= 2;
        }
        u16 kind = tex->flags & 0xf;
        if (kind == 0) {          // CI4: only the first 16 palette entries
            if (resident & 1)
                grTexDownloadTablePartial(0, GR_TEXTABLE_PALETTE, glide_PaletteGet(tex->paletteIdx), 0, 0xf);
            if (resident & 2)
                grTexDownloadTablePartial(1, GR_TEXTABLE_PALETTE, glide_PaletteGet(tex->paletteIdx), 0, 0xf);
        } else if (kind == 1) {   // CI8
            if (resident & 1)
                grTexDownloadTable(0, GR_TEXTABLE_PALETTE, glide_PaletteGet(tex->paletteIdx));
            if (resident & 2)
                grTexDownloadTable(1, GR_TEXTABLE_PALETTE, glide_PaletteGet(tex->paletteIdx));
        }
        return 1;
    }
    // split mode: both halves share the fixed split palette
    if (tex->tmuBlock[0] != NULL && tex->tmuBlock[1] != NULL) {
        glide_TexBlockTouch(tex->tmuBlock[0]);
        glide_TexBlockTouch(tex->tmuBlock[1]);
        grTexDownloadTable(0, GR_TEXTABLE_PALETTE, g_glideSplitPalette);
        return 1;
    }
    if (!glide_TexAllocTmu(tex))
        return 0;
    glide_TexDownload(tex);
    grTexDownloadTable(0, GR_TEXTABLE_PALETTE, g_glideSplitPalette);
    return 1;
}
RE_HOOK(0x0056FD90, glide_TexBind);

// ------------------------------------------------------------------ texture records

// 005700a0: texture size, aspect, LODs and Glide texel format of a texture from its source size and flags.
// Each side becomes a power of two (ceil log2) with the aspect ratio clamped to 8:1 by enlarging the short side.
// `info2` is unused. splitTmu is always cleared.
void __fastcall glide_TexSetupInfo(GlideTexture* tex, GrTexInfo* info, GrTexInfo* info2)
{
    s16 v = tex->width - 1;
    s16 lw = 0;
    while (v != 0) {
        lw++;
        v >>= 1;
    }
    v = tex->height - 1;
    s16 lh = 0;
    while (v != 0) {
        lh++;
        v >>= 1;
    }
    s16 big;
    if (lw == lh) {
        big = lw;
    } else if (lw > lh) {
        if (lw - lh > 3)
            lh = lw - 3;
        big = lw;
    } else {
        if (lh - lw > 3)
            lw = lh - 3;
        big = lh;
    }
    info->aspectRatio = g_glideAspectTable[lh - lw + 3];
    tex->texWidth = 1 << lw;
    tex->texHeight = 1 << lh;
    info->largeLod = g_glideLodFromLog2[big];
    info->smallLod = g_glideLodFromLog2[big - tex->numLods + 1];
    tex->splitTmu = 0;
    u16 fl = tex->flags;
    switch (fl & 0xf) {
    case 0:
    case 1:   // CI4 / CI8: P_8, AP_88 with alpha or colour key
        info->format = (fl & 0xc000) ? GR_TEXFMT_AP_88 : GR_TEXFMT_P_8;
        break;
    case 2:   // 1555, or 4444 with a separate alpha plane
        info->format = (fl & 0xc00) ? GR_TEXFMT_ARGB_4444 : GR_TEXFMT_ARGB_1555;
        break;
    case 3:   // RGB / RGBA 32
        info->format = (fl & 0x8000) ? GR_TEXFMT_ARGB_4444 : GR_TEXFMT_ARGB_1555;
        break;
    case 4:   // I4 / IA44
        if (fl & 0xe000)
            info->format = GR_TEXFMT_ALPHA_INTENSITY_44;
        else
            info->format = (fl & 0xc00) ? GR_TEXFMT_ALPHA_INTENSITY_88 : GR_TEXFMT_INTENSITY_8;
        break;
    case 5:   // I8 / IA88
        info->format = (fl & 0xec00) ? GR_TEXFMT_ALPHA_INTENSITY_88 : GR_TEXFMT_INTENSITY_8;
        break;
    default:
        break;
    }
}
RE_HOOK(0x005700A0, glide_TexSetupInfo);

// 00570210: convert every mip level of the source image (kind = flags & 0xf: 0 CI4, 1 CI8, 2 ARGB1555, 3 RGB(A)32,
// 4 I4/IA44, 5 I8/IA88) into the Glide texel format chosen by glide_TexSetupInfo, one level after another into
// dst with halving sizes. mip[i + 1] is the alpha plane of the alpha-plane kinds (flags 0x400 8 bit, 0x800 4 bit).
void __fastcall glide_TexConvert(u8* dst, u16 texIdx, u8** mip, u8* palette, u8 alphaPlaneShift, u32* colourKey)
{
    GlideTexture* tex = g_glideTextures[texIdx];
    u16 srcW = tex->width, srcH = tex->height, dstW = tex->texWidth, dstH = tex->texHeight;
    u8* key = (u8*)colourKey;
    for (u32 lvl = 0; lvl < tex->numLods; lvl++) {
        u16 fl = tex->flags;
        u8* s = mip[lvl];
        HalAlphaPlane alphaInfo;
        switch (fl & 0xf) {
        case 0:   // CI4
            if (fl & 0x8000)
                dst = hal_BlitP4ToAP88PalAlpha(dst, dstW, dstH, s, srcW, srcH, palette, 0);
            else
                dst = hal_BlitP4ToP8Keyed(dst, dstW, dstH, s, srcW, srcH, palette, key);
            break;
        case 1:   // CI8
            if (fl & 0x8000)
                dst = hal_BlitP8ToAP88PalAlpha(dst, dstW, dstH, s, srcW, srcH, palette, 0);
            else
                dst = hal_BlitP8ToP8Keyed(dst, dstW, dstH, s, srcW, srcH, palette, key);
            break;
        case 2:   // ARGB1555 -> 4444 with an alpha plane, else 1555
            if (fl & 0x800) {
                alphaInfo.plane = mip[lvl + 1];
                alphaInfo.shift = alphaPlaneShift;
                dst = hal_Blit1555To16(dst, dstW, dstH, (const u16*)s, srcW, srcH, 8, 4, 4, 4, 0, 4, 0xc, 4, NULL, 1, &alphaInfo);
            } else if (fl & 0x400) {
                alphaInfo.plane = mip[lvl + 1];
                alphaInfo.shift = alphaPlaneShift;
                dst = hal_Blit1555To16(dst, dstW, dstH, (const u16*)s, srcW, srcH, 8, 4, 4, 4, 0, 4, 0xc, 4, NULL, 2, &alphaInfo);
            } else {
                dst = hal_Blit1555To16(dst, dstW, dstH, (const u16*)s, srcW, srcH, 0xa, 5, 5, 5, 0, 5, 0xf, 1, key, 0, NULL);
            }
            break;
        case 3:   // RGBA8888 -> 4444, RGB888 -> 1555
            if (fl & 0x8000)
                dst = hal_BlitRGBA32To16(dst, dstW, dstH, s, srcW, srcH, 8, 4, 4, 4, 0, 4, 0xc, 4, 0);
            else
                dst = hal_BlitRGB24To16(dst, dstW, dstH, s, srcW, srcH, 0xa, 5, 5, 5, 0, 5, 0xf, 1, key);
            break;
        case 4:   // I4 / IA44 -> AI44 or AI88
            if (fl & 0x8000) {
                dst = hal_BlitIA44ToAI44(dst, dstW, dstH, s, srcW, srcH, 0);
            } else if (fl & 0x800) {
                alphaInfo.plane = mip[lvl + 1];
                alphaInfo.shift = alphaPlaneShift;
                dst = hal_BlitI4AlphaPlaneToAI88(dst, dstW, dstH, s, srcW, srcH, 1, &alphaInfo);
            } else if (fl & 0x400) {
                alphaInfo.plane = mip[lvl + 1];
                alphaInfo.shift = alphaPlaneShift;
                dst = hal_BlitI4AlphaPlaneToAI88(dst, dstW, dstH, s, srcW, srcH, 2, &alphaInfo);
            } else if (fl & 0x2000) {
                dst = hal_BlitI4ToAI88(dst, dstW, dstH, s, srcW, srcH, NULL, 4);
            } else {
                dst = hal_BlitI4ToAI88(dst, dstW, dstH, s, srcW, srcH, key, 0);
            }
            break;
        case 5:   // I8 / IA88 -> AI88
            if (fl & 0x8000) {
                dst = hal_BlitIA88ToAI88(dst, dstW, dstH, s, srcW, srcH, 0);
            } else if (fl & 0x2000) {
                dst = hal_BlitI8ToAI88(dst, dstW, dstH, s, srcW, srcH, NULL, 4);
            } else if (fl & 0x800) {
                alphaInfo.plane = mip[lvl + 1];
                alphaInfo.shift = alphaPlaneShift;
                dst = hal_BlitI8AlphaPlaneToAI88(dst, dstW, dstH, s, srcW, srcH, 1, &alphaInfo);
            } else if (fl & 0x400) {
                alphaInfo.plane = mip[lvl + 1];
                alphaInfo.shift = alphaPlaneShift;
                dst = hal_BlitI8AlphaPlaneToAI88(dst, dstW, dstH, s, srcW, srcH, 2, &alphaInfo);
            } else {
                dst = hal_BlitI8ToAI88(dst, dstW, dstH, s, srcW, srcH, key, 0);
            }
            break;
        default:
            break;
        }
        dstW >>= 1;
        dstH >>= 1;
        srcW >>= 1;
        srcH >>= 1;
    }
}
RE_HOOK(0x00570210, glide_TexConvert);

// 005708d0
u16 __fastcall glide_TexGetPaletteIdx(u16 texIdx)
{
    GlideTexture* tex = g_glideTextures[texIdx];
    if (tex == NULL)
        return 0xffff;
    return tex->paletteIdx;
}
RE_HOOK(0x005708D0, glide_TexGetPaletteIdx);

// 005708f0: free the host copy, both TMU blocks (coalescing), the palette and the record.
void __fastcall glide_TexFree(u16 texIdx)
{
    GlideTexture** slot = &g_glideTextures[texIdx];
    if (*slot == NULL)
        return;
    gsys_free((*slot)->texels);
    if ((*slot)->tmuBlock[0] != NULL)
        glide_TexBlockFree((*slot)->tmuBlock[0], 1);
    if ((*slot)->tmuBlock[1] != NULL)
        glide_TexBlockFree((*slot)->tmuBlock[1], 1);
    if ((*slot)->paletteIdx != 0xffff)
        glide_PaletteFree((*slot)->paletteIdx);
    gsys_free(*slot);
    *slot = NULL;
}
RE_HOOK(0x005708F0, glide_TexFree);

// 00570960: create a texture (replacing replaceIdx unless it is 0xffff) in the first free record slot: record,
// scale / bias for the uv transform, converted host copy, palette, then bind it. Returns the slot, or 0xffff when
// there is no free slot or an allocation failed (the half-built record is left in place).
// The uv scale is 256 / longSide * (side - 1) for the short axis ratio in the original's x87 order; the bias is
// 0.5 / (side - 1) with the constant at 005e2ea4.
u16 __fastcall glide_TexCreate(u16 replaceIdx, u8** mip, u8* palette, u16 width, u16 height, u16 flags, u8 numLods,
                               u8 alphaPlaneShift, u32* colourKey, char* name)
{
    if (replaceIdx != 0xffff)
        glide_TexFree(replaceIdx);
    u16 idx = 0;
    do {
        if (g_glideTextures[idx] == NULL)
            break;
        idx++;
    } while (idx < 0x800);
    if (idx == 0x800)
        return 0xffff;
    GlideTexture* tex = gsys_malloc(sizeof(GlideTexture), 0);
    g_glideTextures[idx] = tex;
    if (tex == NULL)
        return 0xffff;
    tex->tmuBlock[1] = NULL;
    tex->tmuBlock[0] = NULL;
    memcpy(tex->name, name, strlen(name) + 1);
    tex->flags = flags;
    tex->width = width;
    tex->height = height;
    tex->numLods = (flags & 0x1000) ? 1 : numLods;
    u16 keyed = flags & 0x4000;
    if (keyed)
        tex->colourKey = *colourKey;
    glide_TexSetupInfo(tex, &tex->info, &tex->info2);

    u16 texW = tex->texWidth, texH = tex->texHeight;
    f32 fTexW = (f32)texW, fTexH = (f32)texH;   // the original stores these as f32 (exact)
    f32 fWm1 = (f32)((s32)tex->width - 1);
    long double hm1 = (long double)((s32)tex->height - 1);
    if (texW >= texH) {
        long double a = fTexW, b = fWm1, c = fTexH;
        tex->sScale = (f32)(256.0L / a * b);
        tex->tScale = (f32)(c * 256.0L / a / c * hm1);
    } else {
        long double a = fTexW, b = fWm1, c = fTexH;
        tex->tScale = (f32)(256.0L / c * hm1);
        tex->sScale = (f32)(a * 256.0L / c / a * b);
    }
    tex->sBias = (f32)((long double)g_d3dTexelBias / (long double)fWm1);
    tex->tBias = (f32)((long double)g_d3dTexelBias / hm1);

    if (tex->splitTmu == 0) {
        tex->texMemSize = grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tex->info);
        tex->texels = gsys_malloc(tex->texMemSize, 0);
        if (tex->texels == NULL)
            return 0xffff;
        glide_TexConvert(tex->texels, idx, mip, palette, alphaPlaneShift, keyed ? &tex->colourKey : NULL);
        u16 kind = tex->flags & 0xf;
        if (kind == 0 || kind == 1)
            tex->paletteIdx = glide_PaletteCreate(0xffff, palette, tex->flags, &tex->colourKey);
        else
            tex->paletteIdx = 0xffff;
        glide_TexBind(tex);
        return idx;
    }
    tex->paletteIdx = 0xffff;
    tex->texMemSize = grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tex->info);
    tex->texMemSize += grTexTextureMemRequired(GR_MIPMAPLEVELMASK_BOTH, &tex->info2);
    u8* dst = gsys_malloc(tex->texMemSize, 0);
    tex->texels = dst;
    if (dst == NULL)
        return 0xffff;
    dst = hal_BlitRGB24To16(dst, tex->texWidth, tex->texHeight, mip[0], tex->width, tex->height, 0xb, 5, 5, 6, 0, 5, 0, 0, NULL);
    hal_BlitRGB24ToARGB8332(dst, tex->texWidth, tex->texHeight, mip[0], tex->width, tex->height);
    glide_TexBind(tex);
    return idx;
}
RE_HOOK(0x00570960, glide_TexCreate);

// 00570c80
void __fastcall glide_TexGetSize(u16 texIdx, u16* width, u16* height)
{
    GlideTexture* tex = g_glideTextures[texIdx];
    if (tex == NULL) {
        *height = 0;
        *width = 0;
        return;
    }
    *width = tex->width;
    *height = g_glideTextures[texIdx]->height;
}
RE_HOOK(0x00570C80, glide_TexGetSize);

// 00570cc0
u8 __fastcall glide_TexFlagsEqual(u16 texIdx, u16 flags)
{
    GlideTexture* tex = g_glideTextures[texIdx];
    if (tex == NULL)
        return 0;
    return tex->flags == flags;
}
RE_HOOK(0x00570CC0, glide_TexFlagsEqual);

// Palette bytes appended to a CI texture's lock buffer: CI4 0x30 (0x40 with alpha), CI8 0x300 (0x400 with alpha).
static u32 glide_LockPaletteBytes(u16 flags)
{
    u16 kind = flags & 0xf;
    if (kind == 0)
        return (flags & 0x8000) ? 0x40 : 0x30;
    return (flags & 0x8000) ? 0x400 : 0x300;
}

// 00570ce0: describe the texture for the animation code: buffer size (texture memory + palette for CI kinds),
// the host texel pointer, colour key and flags.
void __fastcall glide_TexLock(u16 texIdx, HalTexLock* lock)
{
    GlideTexture* tex = g_glideTextures[texIdx];
    lock->bufferSize = tex->texMemSize;
    lock->texIdx = (u32)(uintptr_t)tex->texels;
    memcpy(lock->colourKey, &tex->colourKey, 4);   // unaligned dword store at +6 in the original
    u16 flags = tex->flags;
    lock->texFlags = flags;
    u16 kind = flags & 0xf;
    lock->ownsBuffer = 0;
    if (kind == 0 || kind == 1)
        lock->bufferSize += glide_LockPaletteBytes(flags);
}
RE_HOOK(0x00570CE0, glide_TexLock);

// 00570d60: copy a converted frame back: texel part into the host copy, palette part (CI kinds, at the end of src)
// into the palette slot, then re-download when the texture is resident.
void __fastcall glide_TexUnlock(HalTexLock* lock, u8* src)
{
    u16 flags = lock->texFlags;
    u32 texBytes = lock->bufferSize;
    u16 kind = flags & 0xf;
    if (kind == 0 || kind == 1)
        texBytes -= glide_LockPaletteBytes(flags);
    // lock->texIdx is the texel pointer, which fits only in 32 bits
    u8* texels = sizeof(void*) == 4 ? (u8*)(uintptr_t)lock->texIdx
                                    : g_glideTextures[g_halMaterials[lock->matIdx].texture]->texels;
    hal_MemCopy(texels, src, texBytes);
    flags = lock->texFlags;
    kind = flags & 0xf;
    if (kind == 0 || kind == 1) {
        u32 palBytes = glide_LockPaletteBytes(flags);
        u16 texture = g_halMaterials[lock->matIdx].texture;
        GuTexPalette* pal = glide_PaletteGet(g_glideTextures[texture]->paletteIdx);
        hal_MemCopy(pal, src + texBytes, palBytes);
    }
    if (glide_TexIsResident(g_glideTextures[g_halMaterials[lock->matIdx].texture]))
        glide_TexDownload(g_glideTextures[g_halMaterials[lock->matIdx].texture]);
}
RE_HOOK(0x00570D60, glide_TexUnlock);

// 00570e80: describe the Glide texel format of a texture (type 2 palette / 4 colour / 8 intensity).
void __fastcall glide_TexGetFormatDesc(u16 texIdx, HalPixelFormatDesc* out)
{
    u16 flags = g_glideTextures[texIdx]->flags;
    u8* o = (u8*)out;     // layout: type@0, bpp@4, rShift@5 rBits@6 gShift@7 gBits@8 bShift@9 bBits@a aShift@b aBits@c
    switch (flags & 0xf) {
    case 0:
    case 1:   // CI: 8 bit index, or AP88 with alpha
    case 5:   // I8 / IA88
        out->type = ((flags & 0xf) == 5) ? 8 : 2;
        out->bpp = (flags & 0x8000) ? 0x10 : 8;
        if (flags & 0x8000) {
            o[5] = 8; o[6] = 8; o[7] = 8; o[8] = 8; o[9] = 8; o[0xa] = 8; o[0xb] = 0; o[0xc] = 8;
        } else {
            o[5] = 0; o[6] = 8; o[7] = 0; o[8] = 8; o[9] = 0; o[0xa] = 8; o[0xb] = 0; o[0xc] = 0;
        }
        break;
    case 4:   // I4 / IA44
        out->type = 8;
        out->bpp = 8;
        if (flags & 0x8000) {
            o[5] = 0; o[6] = 4; o[7] = 0; o[8] = 4; o[9] = 0; o[0xa] = 4; o[0xb] = 4; o[0xc] = 4;
        } else {
            o[5] = 0; o[6] = 8; o[7] = 0; o[8] = 8; o[9] = 0; o[0xa] = 8; o[0xb] = 0; o[0xc] = 0;
        }
        break;
    case 2:
        if (!(flags & 0xc00)) {   // ARGB1555
            out->type = 4;
            out->bpp = 0x10;
            o[5] = 0xa; o[6] = 5; o[7] = 5; o[8] = 5; o[9] = 0; o[0xa] = 5; o[0xb] = 0xf; o[0xc] = 1;
            break;
        }
        [[fallthrough]];
    case 3:   // ARGB4444
        out->type = 4;
        out->bpp = 0x10;
        o[5] = 8; o[6] = 4; o[7] = 4; o[8] = 4; o[9] = 0; o[0xa] = 4; o[0xb] = 0xc; o[0xc] = 4;
        break;
    default:
        break;
    }
}
RE_HOOK(0x00570E80, glide_TexGetFormatDesc);

// 00570fb0
u16 __fastcall glide_TexGetFlags(u16 texIdx)
{
    return g_glideTextures[texIdx]->flags;
}
RE_HOOK(0x00570FB0, glide_TexGetFlags);

// 00571070
void __fastcall glide_TexBlockListFree(GlideTexBlock* head)
{
    while (head != NULL) {
        GlideTexBlock* next = head->next;
        gsys_free(head);
        head = next;
    }
}
RE_HOOK(0x00571070, glide_TexBlockListFree);

// 00570fd0: only when g_glideTexResetFlag is set (Voodoo Banshee class boards, where the TMU memory is lost):
// drop all block lists, mark every texture non-resident, re-read the TMU address ranges and rebuild the lists.
void glide_TexMemReset(void)
{
    if (g_glideTexResetFlag == 0)
        return;
    glide_TexBlockListFree(g_glideTexUsed[0]);
    glide_TexBlockListFree(g_glideTexUsed[1]);
    glide_TexBlockListFree(g_glideTexFree[0]);
    glide_TexBlockListFree(g_glideTexFree[1]);
    for (u32 i = 0; i < 0x800; i++) {
        if (g_glideTextures[i] != NULL) {
            g_glideTextures[i]->tmuBlock[0] = NULL;
            g_glideTextures[i]->tmuBlock[1] = NULL;
        }
    }
    for (s32 t = 0; t < g_glideNumTmus; t++) {
        g_glideTmuMinAddr[t] = grTexMinAddress(t);
        g_glideTmuMaxAddr[t] = grTexMaxAddress(t);
    }
    glide_TexMemInit();
}
RE_HOOK(0x00570FD0, glide_TexMemReset);

// 00571090: clear the texture and palette tables, take the TMU count from the hardware configuration of board 0
// (not the selected board: original quirk) and set up the TMU memory lists. A Voodoo (type 0) with bit 0x1000 in
// 0073ffec needs the memory reset (g_glideTexResetFlag). With two TMUs the fixed split palette is built.
void glide_TexInit(void)
{
    for (u32 i = 0; i < 0x800; i++)
        g_glideTextures[i] = NULL;
    for (u32 i = 0; i < 0x800; i++)
        g_glidePalettes[i].data = NULL;
    g_glideTexResetFlag = 0;
    u8 tmus;
    u8* cfg = (u8*)&g_glideHwConfig + 4 + g_glideBoard * 0x24;
    switch (g_glideHwConfig.SSTs[0].type) {
    case GR_SSTTYPE_VOODOO:
        if (g_glideDriverCaps & 0x1000)
            g_glideTexResetFlag = 1;
        tmus = cfg[0x10 - 4];
        break;
    case GR_SSTTYPE_SST96:
        tmus = cfg[0xc - 4];
        break;
    case GR_SSTTYPE_Voodoo2:
        tmus = cfg[0x10 - 4];
        break;
    default:
        tmus = 1;
        g_glideNumTmus = tmus;
        goto ranges;
    }
    g_glideNumTmus = tmus;
    if (tmus > 2)
        g_glideNumTmus = 2;
ranges:
    for (s32 t = 0; t < g_glideNumTmus; t++) {
        g_glideTmuMinAddr[t] = grTexMinAddress(t);
        g_glideTmuMaxAddr[t] = grTexMaxAddress(t);
    }
    if (g_glideNumTmus >= 2) {
        // 256 entries x 4 bytes: B = 0x80 - sext3(i), G = 0x80 - sext2(i >> 3), R = 0x80 - sext3(i >> 5), A = 0
        // (the table overlaps the static sprite vertices at 006d0560, which are rebuilt before use)
        u8* p = g_glideSplitPalette;
        for (s32 i = 0; i < 0x100; i++, p += 4) {
            p[0] = 0x80 - (u8)((s8)((u8)i << 5) >> 5);
            p[1] = 0x80 - (u8)((s8)((u8)(i >> 3) << 6) >> 6);
            p[2] = 0x80 - (u8)((s8)((u8)(i >> 5) << 5) >> 5);
            p[3] = 0;
        }
    }
    glide_TexMemInit();
}
RE_HOOK(0x00571090, glide_TexInit);

// 005711e0: free every texture, every palette, then the TMU lists.
void glide_TexShutdown(void)
{
    for (s32 i = 0; i < 0x800; i++)
        glide_TexFree(i);
    for (s32 i = 0; i < 0x800; i++)
        glide_PaletteFree(i);
    glide_TexMemShutdown();
}
RE_HOOK(0x005711E0, glide_TexShutdown);
