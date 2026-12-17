// HAL texture/material dispatch (hal/hal_material.c, 0x005696a0..0x00569e70).
//
// Textures are owned by the active backend (g_halDriverType 0 = Glide texture cache, 1 = Direct3D
// surfaces); materials (hal_material.c) only hold a backend texture handle. These functions pick
// the backend and add the material-level bookkeeping. Backend functions keep their register
// arguments, so they are declared with the same __fastcall signatures.
#include "re/hook.h"
#include "hal/hal.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

#define g_halMaterials  RE_ARRAY(0x0079ae80, HalMaterial)   // [0x800]
#define g_halDriverType RE_GLOBAL(0x00790830, u8)

RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00571210, u8, __fastcall, d3dtex_ConvertImage, (u8* dst, u16 texIdx, u8** mip, const u8* palette, u8 shift, const u32* key));
RE_FUNC(0x00572020, u8, __fastcall, d3dtex_CopyPaletteRange, (u8* dst, u8* src, u8 first, u16 end, u8 hasAlpha, int mode));
RE_FUNC(0x00570210, void, __fastcall, glide_TexConvert, (u8* dst, u16 texIdx, u8** mip, u8* palette, u8 shift, u32* key));
RE_FUNC(0x00570620, u8, __fastcall, glide_PaletteConvert,
        (u32* dst, u16 texFlags, u8* src, u8 first, u16 count, u8 srcHasAlpha, u8* key));
RE_FUNC(0x00569900, u32, __fastcall, hal_MaterialCreate, (u32 idx, HalMaterial* tmpl, HalTexInfo* tex, u8 reset, u8 reuseTex));

// Glide backend (glide_texture.c)
RE_FUNC(0x00570800, u8, __fastcall, glide_PaletteRotate, (u16 palIdx, u8 first, u16 count, s8 dir));
RE_FUNC(0x00570CE0, void, __fastcall, glide_TexLock, (u16 texIdx, HalTexLock* lock));
RE_FUNC(0x00570D60, void, __fastcall, glide_TexUnlock, (HalTexLock* lock, u8* src));
RE_FUNC(0x005708D0, u16, __fastcall, glide_TexGetPaletteIdx, (u16 texIdx));
RE_FUNC(0x00570E80, void, __fastcall, glide_TexGetFormatDesc, (u16 texIdx, HalPixelFormatDesc* out));
RE_FUNC(0x00571090, void, __cdecl, glide_TexInit, (void));
RE_FUNC(0x005711E0, void, __cdecl, glide_TexShutdown, (void));
RE_FUNC(0x005708F0, void, __fastcall, glide_TexFree, (u16 texIdx));
RE_FUNC(0x00570960, u16, __fastcall, glide_TexCreate,
        (u16 oldTex, u8** mip, u8* palette, u16 w, u16 h, u16 flags, u8 mipCount, u8 shift, u32* key, char* name));
RE_FUNC(0x00570C80, void, __fastcall, glide_TexGetSize, (u16 texIdx, u16* w, u16* h));
RE_FUNC(0x00570CC0, u8, __fastcall, glide_TexFlagsEqual, (u16 texIdx, u16 flags));

// Direct3D backend (d3d_texture.c)
RE_FUNC(0x005722E0, u8, __fastcall, d3dtex_RotatePalette, (u16 palIdx, u8 first, u16 count, s8 dir));
RE_FUNC(0x00572EA0, void, __fastcall, d3dtex_TexAnimBeginLock, (u16 texIdx, HalTexLock* lock));
RE_FUNC(0x00572F10, void, __fastcall, d3dtex_TexAnimUnlock, (HalTexLock* lock, u8* buf));
RE_FUNC(0x00572440, u16, __fastcall, d3dtex_GetPaletteIndex, (u16 texIdx));
RE_FUNC(0x00573070, void, __fastcall, d3dtex_GetPixelFormatDesc, (u16 texIdx, HalPixelFormatDesc* out));
RE_FUNC(0x00573190, void, __cdecl, d3dtex_Init, (void));
RE_FUNC(0x00573CE0, void, __cdecl, d3dtex_FreeAll, (void));
RE_FUNC(0x00572460, void, __fastcall, d3dtex_FreeTexture, (u16 texIdx));
RE_FUNC(0x005724B0, u16, __fastcall, d3dtex_CreateTexture,
        (u16 oldTex, u8** mip, u8* palette, u16 w, u16 h, u16 flags, u8 mipCount, u8 shift, u32* key, char* name));
RE_FUNC(0x00572E40, void, __fastcall, d3dtex_GetSize, (u16 texIdx, u16* w, u16* h));
RE_FUNC(0x00572E80, u8, __fastcall, d3dtex_FlagsEqual, (u16 texIdx, u16 flags));

enum { HAL_DRIVER_GLIDE = 0, HAL_DRIVER_D3D = 1 };

// 005696a0: backend texture system init (D3D: enumerate texture formats).
void hal_TexInit(void)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexInit();
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_Init();
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexInit();
#endif
}
RE_HOOK(0x005696A0, hal_TexInit);

// 005696c0: free every texture and palette.
void hal_TexFreeAll(void)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexShutdown();
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_FreeAll();
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexFreeAll();
#endif
}
RE_HOOK(0x005696C0, hal_TexFreeAll);

// 005696e0
void __fastcall hal_TexFree(u16 tex)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexFree(tex);
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_FreeTexture(tex);
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexFree(tex);
#endif
}
RE_HOOK(0x005696E0, hal_TexFree);

// 00569700: create (or replace oldTex in place when != 0xffff) a texture; returns its handle or 0xffff.
u16 __fastcall hal_TexCreate(u16 oldTex, u8** mipData, u8* palette, u16 w, u16 h, u16 flags, u8 mipCount,
                             u8 alphaPlaneShift, u32* colourKey, char* name)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        return glide_TexCreate(oldTex, mipData, palette, w, h, flags, mipCount, alphaPlaneShift, colourKey, name);
    if (g_halDriverType == HAL_DRIVER_D3D)
        return d3dtex_CreateTexture(oldTex, mipData, palette, w, h, flags, mipCount, alphaPlaneShift, colourKey, name);
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        return modern_TexCreate(oldTex, mipData, palette, w, h, flags, mipCount, alphaPlaneShift, colourKey);
#endif
    return 0xffff;
}
RE_HOOK(0x00569700, hal_TexCreate);

// 00569780
void __fastcall hal_TexGetSize(u16 tex, u16* outW, u16* outH)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexGetSize(tex, outW, outH);
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_GetSize(tex, outW, outH);
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexGetSize(tex, outW, outH);
#endif
}
RE_HOOK(0x00569780, hal_TexGetSize);

// 005697b0: asks the backend whether flags match, but the original ignores the answer and always
// reports success (so hal_MaterialReload always takes the in-place path for equal sizes).
u8 __fastcall hal_TexCheckFlags(u16 tex, u16 flags)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexFlagsEqual(tex, flags);
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_FlagsEqual(tex, flags);
    return 1;
}
RE_HOOK(0x005697B0, hal_TexCheckFlags);

// 005697e0: release a material. The texture is freed only if no other material still uses it.
// Returns 0 for slot 0 / unused slots.
u32 __fastcall hal_MaterialFree(u16 mat)
{
    if (mat == 0)
        return 0;
    u16 flags = g_halMaterials[mat].flags;
    if (flags == 0)
        return 0;
    g_halMaterials[mat].flags = 0;
    if (flags & 1) {
        for (u16 i = 0; i < 0x800; i++) {
            if (g_halMaterials[i].flags != 0 && g_halMaterials[i].texture == g_halMaterials[mat].texture)
                return 1; // still shared
        }
        hal_TexFree(g_halMaterials[mat].texture);
    }
    return 1;
}
RE_HOOK(0x005697E0, hal_MaterialFree);

// 00569850: free every material except slot 0.
u8 hal_MaterialFreeAll(void)
{
    for (u16 i = 1; i < 0x800; i++) {
        if (g_halMaterials[i].flags != 0)
            hal_MaterialFree(i);
    }
    return 1;
}
RE_HOOK(0x00569850, hal_MaterialFreeAll);

// 00569880: texture size of a material; 0 if it has no texture.
u8 __fastcall hal_MaterialGetTexSize(u16 mat, u16* outW, u16* outH)
{
    if (!(g_halMaterials[mat].flags & 1))
        return 0;
    hal_TexGetSize(g_halMaterials[mat].texture, outW, outH);
    return 1;
}
RE_HOOK(0x00569880, hal_MaterialGetTexSize);

// 005698b0: create a material in the first free slot (0x800 = none free: hal_MaterialCreate then
// refuses). The slot's texture handle is invalidated first. Returns the slot or 0xffff.
u32 __fastcall hal_MaterialCreateAuto(HalMaterial* tmpl, HalTexInfo* tex, u32 reset)
{
    u32 idx = 0;
    while (idx < 0x800 && g_halMaterials[idx].flags != 0)
        idx++;
    if (idx != 0x800)
        g_halMaterials[idx].texture = 0xffff;
    return hal_MaterialCreate(idx, tmpl, tex, (u8)reset, 0);
}
RE_HOOK(0x005698B0, hal_MaterialCreateAuto);

// 00569b50: rotate palette entries (palette-cycling effects); returns 0 on unknown backend.
u8 __fastcall hal_TexRotatePalette(u16 tex, u8 first, u16 count, s8 dir)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        return glide_PaletteRotate(tex, first, count, dir);
    if (g_halDriverType == HAL_DRIVER_D3D)
        return d3dtex_RotatePalette(tex, first, count, dir);
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        return modern_TexRotatePalette(tex, first, count, dir);
#endif
    return 0;
}
RE_HOOK(0x00569B50, hal_TexRotatePalette);

// 00569b90: start rewriting a material's texture (animated textures). Fills lock->matIdx, the
// backend fills in the rest. Returns 0 for untextured materials.
u32 __fastcall hal_TexAnimBegin(u16 mat, HalTexLock* lock)
{
    if (!(g_halMaterials[mat].flags & 1))
        return 0;
    u16 tex = g_halMaterials[mat].texture;
    lock->matIdx = mat;
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexLock(tex, lock);
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_TexAnimBeginLock(tex, lock);
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexLock(tex, lock);
#endif
    return 1;
}
RE_HOOK(0x00569B90, hal_TexAnimBegin);

// 00569d80: upload a converted frame and finish the lock; frees the frame if the HAL allocated it.
u32 __fastcall hal_TexAnimUpload(HalTexLock* lock, u8* frame)
{
    if (!(g_halMaterials[lock->matIdx].flags & 1))
        return 0;
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexUnlock(lock, frame);
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_TexAnimUnlock(lock, frame);
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexUnlock(lock, frame);
#endif
    if (lock->ownsBuffer & 1)
        gsys_free(frame);
    return 1;
}
RE_HOOK(0x00569D80, hal_TexAnimUpload);

// 00569de0: palette index of a material's texture (0xffff if none).
u16 __fastcall hal_TexGetPalette(u16 mat)
{
    if (g_halMaterials[mat].flags & 1) {
        if (g_halDriverType == HAL_DRIVER_GLIDE)
            return glide_TexGetPaletteIdx(g_halMaterials[mat].texture);
        if (g_halDriverType == HAL_DRIVER_D3D)
            return d3dtex_GetPaletteIndex(g_halMaterials[mat].texture);
#ifdef RE_MODERN_RENDERER
        if (g_halDriverType == HAL_DRIVER_MODERN)
            return modern_TexGetPalette(g_halMaterials[mat].texture);
#endif
    }
    return 0xffff;
}
RE_HOOK(0x00569DE0, hal_TexGetPalette);

// 00569e30: pixel format of a material's texture.
void __fastcall hal_TexGetPixelFormat(u16 mat, HalPixelFormatDesc* out)
{
    if (g_halDriverType == HAL_DRIVER_GLIDE)
        glide_TexGetFormatDesc(g_halMaterials[mat].texture, out);
    else if (g_halDriverType == HAL_DRIVER_D3D)
        d3dtex_GetPixelFormatDesc(g_halMaterials[mat].texture, out);
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexGetPixelFormat(g_halMaterials[mat].texture, out);
#endif
}
RE_HOOK(0x00569E30, hal_TexGetPixelFormat);

// 00569be0: convert one animation frame (a game source image) into the backend format at *bufPtr. If *bufPtr is NULL a
// shadow buffer of lock->bufferSize is allocated (lock->ownsBuffer = 1; returns 0 if that fails). The palette of CI4/CI8
// kinds is converted into the end of the buffer (16 or 256 entries; Glide 4 bytes each, D3D 3 bytes each), after the
// texels. A failing D3D conversion is ignored: the result is 1 either way.
u8 __fastcall hal_TexAnimConvertFrame(HalTexLock* lock, u8** bufPtr, u8** mip, u8* palette)
{
    if (!*bufPtr) {
        *bufPtr = gsys_malloc(lock->bufferSize, 0);
        if (!*bufPtr)
            return 0;
        lock->ownsBuffer = 1;
    } else {
        lock->ownsBuffer = 0;
    }
    u8 hasAlpha = (lock->texFlags >> 15) & 1;
    u8* key = (lock->texFlags & HALTEXF_COLOURKEY) ? lock->colourKey : NULL;
    u16 tex = g_halMaterials[lock->matIdx].texture;
    u32 kind = lock->texFlags & 0xf;

    if (g_halDriverType == HAL_DRIVER_GLIDE) {
        glide_TexConvert(*bufPtr, tex, mip, palette, 1, (u32*)key);
        if (kind == HALTEX_CI4)
            glide_PaletteConvert((u32*)(*bufPtr + lock->bufferSize - 0x40), lock->texFlags, palette, 0, 0x10, hasAlpha, NULL);
        else if (kind == HALTEX_CI8)
            glide_PaletteConvert((u32*)(*bufPtr + lock->bufferSize - 0x400), lock->texFlags, palette, 0, 0x100, hasAlpha, NULL);
    } else if (g_halDriverType == HAL_DRIVER_D3D) {
        if (d3dtex_ConvertImage(*bufPtr, tex, mip, palette, 1, (u32*)key)) {
            if (kind == HALTEX_CI4)
                d3dtex_CopyPaletteRange(*bufPtr + lock->bufferSize - 0x30, palette, 0, 0x10, hasAlpha, 0);
            else if (kind == HALTEX_CI8)
                d3dtex_CopyPaletteRange(*bufPtr + lock->bufferSize - 0x300, palette, 0, 0x100, hasAlpha, 0);
        }
    }
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_TexConvertFrame(lock, *bufPtr, tex, mip, palette, (u32*)key);
#endif
    return 1;
}
RE_HOOK(0x00569BE0, hal_TexAnimConvertFrame);
