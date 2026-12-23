// Glide backend, device and frame (glide.c): buffer swap, depth normalisation, fog, flush, mode set, init and
// shutdown, gamma, frame-buffer lock. 0x00573d50..0x00573d90 and 0x00576630..0x00577ac0 (the DLL loading and device
// enumeration are in glide_dll.c).
//
// g_glideFlags (glide_glue/glide.h GlideFlags) keeps the swap-pending bit: glide_RenderFrame sets it, the swap itself is
// done at the start of the next hal_EndFrame (glide_SwapBuffers) or by glide_Flush.
#pragma GCC optimize("excess-precision=standard")
#include "re/hook.h"
#include "glide_glue/glide.h"

RE_FUNC(0x00587A10, void, __fastcall, gsys_LogLine, (const char* text));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00583880, u32, __cdecl, hmap_Init, (void));
RE_FUNC(0x005838F0, void, __cdecl, hmap_Shutdown, (void));
RE_FUNC(0x00573DA0, u8, __fastcall, glide_ExecuteDisplayList, (u8* dl));
RE_FUNC(0x00576850, u8, __cdecl, glide_IsDllPresent, (void));
RE_FUNC(0x00576BD0, s32, __cdecl, glide_LoadDll, (void));
RE_FUNC(0x005A3EE0, int, __cdecl, CRT_putenv, (const char* str));

#define g_glideResTable     ((GlideResEntry*)RE_ADDR(0x0063B3B8))    // {res, w, h} 0-terminated
#define g_glideLfbLockMode  (*(u8*)RE_ADDR(0x006D12F8))
#define g_glideDllLoaded    (*(u8*)RE_ADDR(0x006D1514))
RE_VAR(0x00796628, void*, g_hMainWnd);
RE_VAR_DEF(0x0072E0CC, 0x4, GlideXfVertex *, g_glideXfVerts);
RE_VAR_DEF(0x0072E0D0, 0x4, GrVertex *, g_glideVerts);
#define g_halWidth          (*(u16*)RE_ADDR(0x007907E0))
#define g_halHeight         (*(u16*)RE_ADDR(0x007907E2))

// 00573d50: show the frame rendered last (vsync interval 1 with GLIDEF_VSYNC) and clear the swap-pending bit.
void glide_SwapBuffers(void)
{
    grBufferSwap((g_glideFlags & GLIDEF_VSYNC) ? 1 : 0);
    g_glideFlags &= ~GLIDEF_SWAP_PENDING;
}
RE_HOOK(0x00573D50, glide_SwapBuffers);

// 00573d70: (z - near) / (far - near). The original returns the quotient unrounded in st(0); the result is
// declared long double so that glide_UpdateFogRange keeps the same precision (callers store it as f32).
long double __stdcall glide_NormalizeDepth(f32 z)
{
    return ((long double)z - g_glideNear) / ((long double)g_glideFar - g_glideNear);
}
RE_HOOK(0x00573D70, glide_NormalizeDepth);

// 00573d90: render a display list: mark the frame as needing a swap and run the interpreter (tail jump).
u8 __fastcall glide_RenderFrame(u8* dl)
{
    g_glideFlags |= GLIDEF_SWAP_PENDING;
    return glide_ExecuteDisplayList(dl);
}
RE_HOOK(0x00573D90, glide_RenderFrame);

// 00576630: fog colour 0xFFBBGGRR.
void __fastcall glide_SetFogColour(u8 r, u8 g, u8 b)
{
    grFogColorValue((u32)r | ((u32)g << 8) | ((u32)b << 16) | 0xff000000u);
}
RE_HOOK(0x00576630, glide_SetFogColour);

// 00576660: fog starts at `start` (view z, stored as given) and ends 32 / density later.
void __stdcall glide_SetFogRange(f32 start, f32 density)
{
    g_glideFogStart = start;
    g_glideFogEnd = (f32)(32.0L / density + start);
}
RE_HOOK(0x00576660, glide_SetFogRange);

// 00576680: fog start and end normalised to the near..far range; scale = 255 / (end - start) (the end value is
// used unrounded for the scale, as in the original).
void glide_UpdateFogRange(void)
{
    g_glideFogStartN = (f32)glide_NormalizeDepth(g_glideFogStart);
    long double endN = glide_NormalizeDepth(g_glideFogEnd);
    g_glideFogEndN = (f32)endN;
    g_glideFogScale = (f32)(255.0L / (endN - g_glideFogStartN));
}
RE_HOOK(0x00576680, glide_UpdateFogRange);

// 005766d0: finish the rendering: swap if a frame is pending, then wait for the pipeline and the chip.
void glide_Flush(void)
{
    if (g_glideFlags & GLIDEF_SWAP_PENDING)
        glide_SwapBuffers();
    if (grBufferNumPending() != 0) {
        while (grBufferNumPending() != 0)
            ;
    }
    if (grSstIsBusy()) {
        while (grSstIsBusy())
            ;
    }
}
RE_HOOK(0x005766D0, glide_Flush);

// 00576710: pick the grSstWinOpen resolution whose width equals `width` and whose height equals
// height + borderTop + borderBottom (the letterbox bands are part of the Glide screen), set the border / vsync /
// gamma-capable flags and (re)open the window unless it already has that resolution. `bpp` is unused.
// Returns 1 on success, 0 when there is no such resolution or grSstWinOpen fails (the previous window is then
// already closed and g_glideCurRes still holds the old value).
u8 __fastcall glide_SetMode(s16 width, s16 height, s32 bpp, s16 borderTop, s16 borderBottom, u8 flags)
{
    GlideResEntry* e = g_glideResTable;
    for (u16 w = e->width; w != 0; w = (++e)->width) {
        if ((s32)w == (s32)width && (s32)e->height == (s32)height + borderTop + borderBottom)
            break;
    }
    if (e->width == 0) {
        gsys_LogLine((const char*)RE_ADDR(0x0063B440));   // "*** Glide does not support selected resolution."
        return 0;
    }
    g_glideBorderBottom = borderBottom;
    g_glideBorderTop = borderTop;
    g_glideFlags = (flags & 1) ? GLIDEF_VSYNC : 0;
    if (g_glideHwConfig.SSTs[g_glideBoard].type != GR_SSTTYPE_SST96)
        g_glideFlags |= GLIDEF_GAMMA_OK;
    if (g_glideCurRes == (s32)e->res)
        return 1;
    if (g_glideCurRes != 0xff)
        grSstWinClose();
    if (grSstWinOpen((u32)(uintptr_t)g_hMainWnd, e->res, GR_REFRESH_60Hz, GR_COLORFORMAT_ABGR, GR_ORIGIN_UPPER_LEFT, 2, 1)) {
        g_glideCurRes = e->res;
        grGammaCorrectionValue(1.3f);
        return 1;
    }
    gsys_LogLine((const char*)RE_ADDR(0x0063B470));       // "*** Could not open display (Driver does not support selected resolution?)."
    return 0;
}
RE_HOOK(0x00576710, glide_SetMode);

// 005777a0: initialise the Glide backend for `board` (hal_Init driver 0): load glide2x.dll, query the boards, allocate
// the vertex buffers (0x1000 transformed + 0x1000 Glide vertices) and the heightmap buffers, start Glide, select the
// board and set the video mode. Every failure logs a "Fatal: ..." line and returns 0.
// Original quirks kept: a failed second malloc leaks the first buffer; failures after the allocations do not free them.
u8 __fastcall glide_Init(s16 width, s16 height, s32 bpp, s16 borderTop, s16 borderBottom, u8 flags, u8 board)
{
    if (!glide_IsDllPresent()) {
        gsys_LogLine((const char*)RE_ADDR(0x0063BFF4));   // "Fatal: Could not find glide2x.dll."
        return 0;
    }
    if (!g_glideDllLoaded) {
        if (glide_LoadDll())
            g_glideDllLoaded = 1;
        else if (!g_glideDllLoaded) {
            gsys_LogLine((const char*)RE_ADDR(0x0063C018));   // "Fatal: Could not load glide2x.dll or find all neccessary functions."
            return 0;
        }
    }
    if (!grSstQueryBoards(&g_glideHwConfig)) {
        gsys_LogLine((const char*)RE_ADDR(0x0063C05C));   // "Fatal: Could not detect any Glide compatible gfx cards."
        return 0;
    }
    if (g_glideHwConfig.num_sst <= board) {
        gsys_LogLine((const char*)RE_ADDR(0x0063C094));   // "Fatal: Setup code selected non existant Glide compatible gfx card."
        return 0;
    }
    g_glideXfVerts = gsys_malloc(0x28000, 0x80);
    if (g_glideXfVerts == NULL) {
        gsys_LogLine((const char*)RE_ADDR(0x0063C0D8));   // "Fatal: Glide layer cannot allocate memory."
        return 0;
    }
    g_glideVerts = gsys_malloc(0x3c000, 0x80);
    if (g_glideVerts == NULL) {
        gsys_LogLine((const char*)RE_ADDR(0x0063C0D8));
        return 0;
    }
    if ((u8)hmap_Init() == 0) {
        gsys_LogLine((const char*)RE_ADDR(0x0063C104));   // "Fatal: Heightmap subsystem could not be initialized."
        return 0;
    }
    grGlideInit();
    if (!grSstQueryHardware(&g_glideHwConfig)) {
        gsys_LogLine((const char*)RE_ADDR(0x0063C13C));   // "Fatal: Glide layer could not get hardware information from driver."
        return 0;
    }
    grSstSelect(board);
    g_glideBoard = board;
    g_glideCurRes = 0xff;
    gsys_LogLine((const char*)RE_ADDR(0x0063C194));       // "Glide library is initialized..."
    if (!glide_SetMode(width, height, bpp, borderTop, borderBottom, flags))
        return 0;
    gsys_LogLine((const char*)RE_ADDR(0x0063C180));       // "Glide subsystem ok."
    return 1;
}
RE_HOOK(0x005777A0, glide_Init);

// 00577950: close the window, shut Glide down, free the vertex buffers and the heightmap buffers and restore the
// FX_GLIDE_NO_SPLASH environment variable saved by glide_EnumerateDevices.
void glide_Shutdown(void)
{
    grSstWinClose();
    grGlideShutdown();
    if (g_glideVerts != NULL)
        gsys_free(g_glideVerts);
    if (g_glideXfVerts != NULL)
        gsys_free(g_glideXfVerts);
    hmap_Shutdown();
    if (g_glideSavedNoSplash[0] != 0)
        CRT_putenv(g_glideSavedNoSplash);
    else
        CRT_putenv((const char*)RE_ADDR(0x0063C1B4));     // "FX_GLIDE_NO_SPLASH="
}
RE_HOOK(0x00577950, glide_Shutdown);

// 005779b0: apply the gamma value when the board supports it (everything but the Voodoo Rush SST96).
u8 __stdcall glide_SetGamma(f32 gamma)
{
    if (g_glideFlags & GLIDEF_GAMMA_OK) {
        grGammaCorrectionValue(gamma);
        return 1;
    }
    return 0;
}
RE_HOOK(0x005779B0, glide_SetGamma);

// 005779e0 / 005779f0: window lost / regained focus.
void glide_Deactivate(void)
{
    grSstControl(2);
}
RE_HOOK(0x005779E0, glide_Deactivate);

void glide_Activate(void)
{
    grSstControl(1);
}
RE_HOOK(0x005779F0, glide_Activate);

// 00577a00: lock the front (mode & 0x7f == 0, write only) or the back buffer (read only with mode bit 7, else
// write only) and describe it as a 16 bit RGB565 surface of the HAL size; pixels start after the top border band.
u8 __fastcall glide_LfbLock(u8 mode, HalFrameBufferInfo* out)
{
    GrLfbInfo_t info;
    info.size = sizeof info;
    FxBool ok;
    if ((mode & 0x7f) == 0)
        ok = grLfbLock(GR_LFB_WRITE_ONLY, GR_BUFFER_FRONTBUFFER, GR_LFBWRITEMODE_565, GR_ORIGIN_UPPER_LEFT, 0, &info);
    else
        ok = grLfbLock((u8)(~mode) >> 7, GR_BUFFER_BACKBUFFER, GR_LFBWRITEMODE_565, GR_ORIGIN_UPPER_LEFT, 0, &info);
    if ((u8)ok == 0)
        return 0;
    g_glideLfbLockMode = mode;
    out->pixels = (u8*)info.lfbPtr + (s32)g_glideBorderTop * (s32)info.strideInBytes;
    out->width = g_halWidth;
    out->pitch = info.strideInBytes;
    out->height = g_halHeight;
    out->type = 4;
    out->bpp = 0x10;
    out->rShift = 0xb;
    out->rBits = 5;
    out->gShift = 5;
    out->gBits = 6;
    out->bShift = 0;
    out->bBits = 5;
    out->aShift = 0;
    out->aBits = 0;
    return 1;
}
RE_HOOK(0x00577A00, glide_LfbLock);

// 00577ac0: unlock with the type / buffer of the last glide_LfbLock.
u8 glide_LfbUnlock(void)
{
    u8 mode = g_glideLfbLockMode;
    if ((mode & 0x7f) == 0)
        grLfbUnlock(GR_LFB_WRITE_ONLY, GR_BUFFER_FRONTBUFFER);
    else
        grLfbUnlock((u8)(~mode) >> 7, GR_BUFFER_BACKBUFFER);
    return 1;
}
RE_HOOK(0x00577AC0, glide_LfbUnlock);
