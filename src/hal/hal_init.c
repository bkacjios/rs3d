// HAL start-up and mode change (hal/hal_init.c): hal_Init 0x0056eb10, hal_InitCommon 0x0056ec00 and hal_SetMode 0x0056edd0.
// The driver is picked by the driver argument: 0 Glide, 1 Direct3D.
#include <windows.h>
#include <string.h>
#include "re/hook.h"
#include "hal/hal.h"
#include "dx_glue/menu_scale.h"   // RE_ENHANCEMENTS: wide menus
#include "pc/option_pages.h"      // and the option for them
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00587A10, void, __fastcall, gsys_LogLine, (const char* text));

// Backends. The arguments are passed through untouched (the callees read the low half they need): ecx width, edx height,
// then bpp, borderTop, borderBottom and the backend specific words on the stack.
RE_FUNC(0x005777A0, u32, __fastcall, glide_Init, (u32 width, u32 height, u32 bpp, u32 top, u32 bottom, u32 a, u32 b));
RE_FUNC(0x0057C1A0, u32, __fastcall, d3d_Init, (u32 width, u32 height, u32 bpp, u32 top, u32 bottom, u32 a, u32 b));
RE_FUNC(0x00576710, u32, __fastcall, glide_SetMode, (u32 width, u32 height, u32 bpp, u32 top, u32 bottom, u32 a));
RE_FUNC(0x0057BBF0, u32, __fastcall, d3d_SetMode, (u32 width, u32 height, u32 bpp, u32 top, u32 bottom, u32 a));

RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x005696A0, void, __cdecl, hal_TexInit, (void));
RE_FUNC(0x0056A2F0, void, __cdecl, hal_ClearSortTables, (void));
RE_FUNC(0x0056EDB0, void, __cdecl, hal_SetDefaultFog, (void));
RE_FUNC(0x0056EA60, u8, __fastcall, hal_EnableFog, (u8 on));
RE_FUNC(0x0056EA70, u8, __fastcall, hal_SetBorderColor, (u8 r, u8 g, u8 b));
RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056EAA0, u8, __fastcall, hal_SetBorderFlagB, (u8 on));
RE_FUNC(0x0056EAB0, u8, __fastcall, hal_SetBorderFlagC, (u8 on));
RE_FUNC(0x0056DF70, u8, __fastcall, hal_SetClearRectList, (ClearRectList* list));
RE_FUNC(0x0056B490, u8, __cdecl, hal_IsAlphaTestSupported, (void));
RE_FUNC(0x0056E320, u8, __cdecl, hal_ClearRectOff, (void));
RE_FUNC(0x0056A080, void, __cdecl, hal_TimerReset, (void));
RE_FUNC(0x0057C760, void, __cdecl, hal_ClearHooks, (void));
RE_FUNC(0x0057C780, void, __cdecl, hal_HookInit, (void));
RE_FUNC(0x0056EF50, void, __cdecl, hal_CreateFBSemaphore, (void));
RE_FUNC(0x0056EBD0, void, __cdecl, hal_CreateRenderSemaphore, (void));

#define g_halWidth              RE_GLOBAL(0x007907e0, s16)
#define g_halHeight             RE_GLOBAL(0x007907e2, s16)
#define g_halBorderTop          RE_GLOBAL(0x007907e4, s16)
#define g_halModeHeight         RE_GLOBAL(0x007907e6, s16)
#define g_halAspect             RE_GLOBAL(0x007907e8, f32)
#define g_halBpp                RE_GLOBAL(0x007907ec, u16)
#define g_halFrameParity        RE_GLOBAL(0x00790818, u8)
#define g_halDriverType         RE_GLOBAL(0x00790830, u8)
#define g_halModeChanged        RE_GLOBAL(0x00790831, u8)
#define g_halFrameStamp         RE_GLOBAL(0x00790814, u32)
#define g_halDefaultRenderMode  RE_GLOBAL(0x007907f0, u32)   // written as a dword (original quirk)
#define g_halAlphaTest          RE_GLOBAL(0x0079081a, u8)
RE_VAR(0x0073D7D0, HalMatrix *[2], g_halMatrixPool);  // by frame parity
RE_VAR_DEF(0x0073D7D0, 0x8, HalMatrix *[2], g_halMatrixPool);
RE_VAR(0x007905D0, f32 *[2], g_halSpritePool);  // vertex pools by frame parity (HAL_VTXBUF_SIZE vertices)
RE_VAR_DEF(0x007905D0, 0x8, f32 *[2], g_halSpritePool);
RE_VAR(0x00743168, HalDLBlock*[2], g_halFrameHead);  // frame DL chain heads by parity
#define g_halMaterials          RE_ARRAY(0x0079ae80, HalMaterial)

// 0056ec00 (fastcall, ecx width, edx height, stack bpp, borderTop, borderBottom, driver; ret 0x10): set the display
// globals, reset the material table, create the default material and the matrix / sprite pools (two of each for the
// double buffered frames) and reset the dependent subsystems. Returns 0 if the default material or a pool could not be
// created.
u8 __fastcall hal_InitCommon(u16 width, u16 height, u32 bpp, u32 borderTop, u32 borderBottom, u32 driver)
{
    g_halWidth = (s16)width;
    g_halHeight = (s16)height;
    g_halBorderTop = (s16)borderTop;
    g_halModeHeight = (s16)((u32)height + borderTop + borderBottom);
    g_halBpp = (u16)bpp;
    g_halAspect = 1.3333334f;
#ifdef RE_ENHANCEMENTS
    // Wide screens show more to the sides. Sizes narrower than 4:3 (1280x1024) are for a 4:3 monitor, as in the original.
    // Not with Wide screen off on the video page (option_pages.c): the original's stretched 4:3.
    if ((s32)width * 3 > (s32)g_halModeHeight * 4 && option_WideScreen())
        g_halAspect = (f32)width / (f32)g_halModeHeight;
    if (driver != 0 && menuScale_Aspect() != 0.0f)
        g_halAspect = menuScale_Aspect();
#endif
    g_halDriverType = (u8)driver;
    g_halFrameParity = 0;
    g_halModeChanged = 0;
    g_halFrameHead[0] = NULL;
    g_halFrameHead[1] = NULL;
    for (int i = 0; i < 0x800; i++)
        g_halMaterials[i].flags = 0;

    HalMaterial tmpl;
    memset(&tmpl, 0, sizeof tmpl);
    tmpl.texture = 0xffff;
    memcpy(tmpl.name, "mat_default", 12);
    tmpl.flags = 2;
    if ((u16)hal_MaterialCreateAuto(&tmpl, NULL, 1) == 0xffff)
        return 0;
    g_halMatrixPool[0] = gsys_malloc(HAL_MATRIX_POOL_SIZE, 0);   // 0x6000 in the original; RE_FIXES: hal.h
    if (!g_halMatrixPool[0])
        return 0;
    g_halMatrixPool[1] = gsys_malloc(HAL_MATRIX_POOL_SIZE, 0);
    if (!g_halMatrixPool[1]) {
        gsys_free(g_halMatrixPool[0]);
        return 0;
    }
    g_halSpritePool[0] = gsys_malloc(0xc000, 0);
    if (!g_halSpritePool[0]) {
        gsys_free(g_halMatrixPool[1]);
        gsys_free(g_halMatrixPool[0]);
        return 0;
    }
    g_halSpritePool[1] = gsys_malloc(0xc000, 0);
    if (!g_halSpritePool[1]) {
        gsys_free(g_halSpritePool[0]);
        gsys_free(g_halMatrixPool[1]);
        gsys_free(g_halMatrixPool[0]);
        return 0;
    }
    hal_TexInit();
    hal_ClearSortTables();
    hal_SetDefaultFog();
    hal_EnableFog(0);
    hal_SetBorderColor(0, 0, 0x3c);
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagB(1);
    hal_SetBorderFlagC(1);
    hal_SetClearRectList(NULL);
    g_halFrameStamp = 1;
    g_halDefaultRenderMode = 2;
    g_halAlphaTest = hal_IsAlphaTestSupported();
    hal_ClearRectOff();
    hal_TimerReset();
    return 1;
}
RE_HOOK(0x0056EC00, hal_InitCommon);

// 0056eb10 (fastcall, ecx width, edx height, stack bpp, borderTop, borderBottom, unused, unused, driver, a, b; ret 0x20):
// start the driver (Glide or Direct3D, `a` and `b` are its extra arguments: Direct3D vsync and flags) and then the common
// layer, the hooks and the two semaphores. With an unknown driver the "backend succeeded" result is the low byte of
// borderBottom, as in the original. Returns 1 on success.
u8 __fastcall hal_Init(u32 width, u32 height, u32 bpp, u32 borderTop, u32 borderBottom, u32 unused1, u32 unused2, u32 driver,
                       u32 a, u32 b)
{
    u8 ok;
    if ((u8)driver == 0)
        ok = (u8)glide_Init(width, height, bpp, borderTop, borderBottom, a, b);
    else if ((u8)driver == 1)
        ok = (u8)d3d_Init(width, height, bpp, borderTop, borderBottom, a, b);
#ifdef RE_MODERN_RENDERER
    else if ((u8)driver == HAL_DRIVER_MODERN)
        ok = modern_Init((s16)width, (s16)height, bpp, (s16)borderTop, (s16)borderBottom, a, b);
#endif
    else
        ok = (u8)borderBottom;
    if (!ok) {
        gsys_LogLine("*** Gfx driver level could not be initialized.");
        return 0;
    }
    if (!hal_InitCommon((u16)width, (u16)height, bpp, borderTop, borderBottom, driver)) {
        gsys_LogLine("*** Logic level could not be initialized (Out of memory?).");
        return 0;
    }
    hal_ClearHooks();
    hal_HookInit();
    hal_CreateFBSemaphore();
    hal_CreateRenderSemaphore();
    return 1;
}
RE_HOOK(0x0056EB10, hal_Init);

// 0056edd0 (fastcall, ecx width, edx height, stack bpp, borderTop, borderBottom, unused, unused, driver, vsync; ret 0x1c): change the
// display mode through the driver and, if that worked, re-run hal_InitCommon (which resets the materials and pools).
// Returns 0 if the driver refused (for an unknown driver the low byte of borderBottom decides), else hal_InitCommon's result.
u8 __fastcall hal_SetMode(u32 width, u32 height, u32 bpp, u32 borderTop, u32 borderBottom, u32 unused1, u32 unused2, u32 driver,
                          u32 vsync)
{
    u8 ok;
    if ((u8)driver == 0)
        ok = (u8)glide_SetMode(width, height, bpp, borderTop, borderBottom, vsync);
    else if ((u8)driver == 1)
        ok = (u8)d3d_SetMode(width, height, bpp, borderTop, borderBottom, vsync);
#ifdef RE_MODERN_RENDERER
    else if ((u8)driver == HAL_DRIVER_MODERN)
        ok = modern_SetMode((s16)width, (s16)height, bpp, (s16)borderTop, (s16)borderBottom, vsync);
#endif
    else
        ok = (u8)borderBottom;
    if (!ok)
        return 0;
    return hal_InitCommon((u16)width, (u16)height, bpp, borderTop, borderBottom, driver);
}
RE_HOOK(0x0056EDD0, hal_SetMode);
