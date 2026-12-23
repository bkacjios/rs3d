// Glide backend, DLL loading and device enumeration (glide.c): 0x00576850, 0x00576880, 0x00576bd0.
#include <windows.h>
#include "re/hook.h"
#include "glide_glue/glide.h"
#include "gsys/gsys.h"

RE_FUNC(0x005A3C30, char*, __cdecl, CRT_getenv, (const char* name));
RE_FUNC(0x005A3EE0, int, __cdecl, CRT_putenv, (const char* str));

#define g_glideModeLists  ((u8*)RE_ADDR(0x006D12FA))    // per board 0xc bytes (2 GlideModeEntry; a third spills into the next board)
RE_VAR(0x006D132C, HMODULE, g_glideDll);
RE_VAR_DEF(0x006D132C, 0x4, HMODULE, g_glideDll);
RE_VAR_DEF(0x006D1330, 0x1e4, void *[121], g_glideSlots);
#define g_glideDllLoaded  (*(u8*)RE_ADDR(0x006D1514))
u8 glide_IsDllPresent(void);
s32 glide_LoadDll(void);

// 00576850: is glide2x.dll anywhere on the search path?
u8 glide_IsDllPresent(void)
{
    char buf[0x200];
    char* filePart;
    return SearchPathA(NULL, "glide2x.dll", NULL, 0x200, buf, &filePart) != 0;
}
RE_HOOK(0x00576850, glide_IsDllPresent);

// 00576880: list the Glide boards for hal_EnumerateVideoDevices: for every board one VideoDeviceList entry (driver type
// 1, "<name> (Glide)", a mode list of 640x480 plus 800x600 for boards with >= 4 MB and 1024x768 for >= 8 MB, or for
// Voodoo/Voodoo2 boards with SLI). FX_GLIDE_NO_SPLASH is set to 1 and its old value saved for glide_Shutdown.
// Original quirks kept: the enumeration stops at 4 entries (or when the mode lists are used up); with a full list it returns without grGlideShutdown; the mode lists of 12 bytes overlap when a
// board gets three modes (the third spills into the next board's list).
void __fastcall glide_EnumerateDevices(VideoDeviceList* list)
{
    char* old = CRT_getenv((const char*)RE_ADDR(0x0063B558));       // "FX_GLIDE_NO_SPLASH"
    if (old == NULL)
        g_glideSavedNoSplash[0] = 0;
    else
        memcpy(g_glideSavedNoSplash, old, strlen(old) + 1);
    CRT_putenv((const char*)RE_ADDR(0x0063B540));                   // "FX_GLIDE_NO_SPLASH=1"
    if (!glide_IsDllPresent())
        return;
    if (!g_glideDllLoaded) {
        if (glide_LoadDll())
            g_glideDllLoaded = 1;
        else if (!g_glideDllLoaded)
            return;
    }
    if (!grSstQueryBoards(&g_glideHwConfig))
        return;
    grGlideInit();
    if (grSstQueryHardware(&g_glideHwConfig)) {
        GrSstEntry* sst = g_glideHwConfig.SSTs;
        u8* modes = g_glideModeLists;
        for (u32 i = 0; i < (u32)g_glideHwConfig.num_sst; i++, sst++, modes += 0xc) {
            if (modes >= g_glideModeLists + 0x30)
                break;
            if (list->count == 4)
                return;
            u32 n = list->count;
            list->ddrawDevice[n] = (u8)i;
            list->driverType[n] = 1;
            list->modes[n] = modes;
            char* name = list->devices[n].name;
            u32 ram;          // frame buffer megabytes (or the value that stands in for it)
            u8 sli = 0;
            switch (sst->type) {
            case GR_SSTTYPE_VOODOO:
                if (sst->board.fbiRev & 0x1000) {                // Banshee
                    memcpy(name, "Banshee (Glide)", 16);
                    ram = 8;
                } else {
                    memcpy(name, "Voodoo (Glide)", 15);
                    ram = sst->board.fbRam;
                }
                sli = (u8)sst->board.sliDetect;
                break;
            case GR_SSTTYPE_SST96:
                memcpy(name, "Voodoo Rush - SST96 (Glide)", 28);
                ram = sst->board.fbRam;
                break;
            case GR_SSTTYPE_AT3D:
                memcpy(name, "Voodoo Rush - AT3D (Glide)", 27);
                ram = 2;
                break;
            case GR_SSTTYPE_Voodoo2:
                memcpy(name, "Voodoo2 (Glide)", 16);
                ram = sst->board.fbRam;
                sli = (u8)sst->board.sliDetect;
                break;
            default:
                memcpy(name, "Unknown (Glide)", 16);
                ram = 2;
                break;
            }
            GlideModeEntry* m = list->modes[list->count];
            m[0].width = 640;
            m[0].height = 480;
            m[0].bpp = 0x10;
            if (ram >= 4) {
                m[1].width = 800;
                m[1].height = 600;
                m[1].bpp = 0x10;
                if (sli == 0 && ram < 8) {
                    list->numModes[list->count] = 2;
                } else {
                    m[2].width = 1024;
                    m[2].height = 768;
                    m[2].bpp = 0x10;
                    list->numModes[list->count] = 3;
                }
            } else {
                list->numModes[list->count] = 1;
            }
            list->count++;
        }
    }
    grGlideShutdown();
}
RE_HOOK(0x00576880, glide_EnumerateDevices);

// 00576bd0: load glide2x.dll and fill the function table at 006d1330 (121 entries, in this order). Returns 1, or 0
// when the DLL cannot be loaded or an export is missing (the table is then filled only up to that entry).
static const char* const k_glideExports[121] = {
    "_ConvertAndDownloadRle@64",
    "_grAADrawLine@8",
    "_grAADrawPoint@4",
    "_grAADrawPolygon@12",
    "_grAADrawPolygonVertexList@8",
    "_grAADrawTriangle@24",
    "_grAlphaBlendFunction@16",
    "_grAlphaCombine@20",
    "_grAlphaControlsITRGBLighting@4",
    "_grAlphaTestFunction@4",
    "_grAlphaTestReferenceValue@4",
    "_grBufferClear@12",
    "_grBufferNumPending@0",
    "_grBufferSwap@4",
    "_grCheckForRoom@4",
    "_grChromakeyMode@4",
    "_grChromakeyValue@4",
    "_grClipWindow@16",
    "_grColorCombine@20",
    "_grColorMask@8",
    "_grConstantColorValue@4",
    "_grConstantColorValue4@16",
    "_grCullMode@4",
    "_grDepthBiasLevel@4",
    "_grDepthBufferFunction@4",
    "_grDepthBufferMode@4",
    "_grDepthMask@4",
    "_grDisableAllEffects@0",
    "_grDitherMode@4",
    "_grDrawLine@8",
    "_grDrawPlanarPolygon@12",
    "_grDrawPlanarPolygonVertexList@8",
    "_grDrawPoint@4",
    "_grDrawPolygon@12",
    "_grDrawPolygonVertexList@8",
    "_grDrawTriangle@12",
    "_grErrorSetCallback@4",
    "_grFogColorValue@4",
    "_grFogMode@4",
    "_grFogTable@4",
    "_grGammaCorrectionValue@4",
    "_grGlideGetState@4",
    "_grGlideGetVersion@4",
    "_grGlideInit@0",
    "_grGlideSetState@4",
    "_grGlideShamelessPlug@4",
    "_grGlideShutdown@0",
    "_grHints@8",
    "_grLfbConstantAlpha@4",
    "_grLfbConstantDepth@4",
    "_grLfbLock@24",
    "_grLfbReadRegion@28",
    "_grLfbUnlock@8",
    "_grLfbWriteColorFormat@4",
    "_grLfbWriteColorSwizzle@8",
    "_grLfbWriteRegion@32",
    "_grRenderBuffer@4",
    "_grResetTriStats@0",
    "_grSplash@20",
    "_grSstControl@4",
    "_grSstIdle@0",
    "_grSstIsBusy@0",
    "_grSstOrigin@4",
    "_grSstPerfStats@4",
    "_grSstQueryBoards@4",
    "_grSstQueryHardware@4",
    "_grSstResetPerfStats@0",
    "_grSstScreenHeight@0",
    "_grSstScreenWidth@0",
    "_grSstSelect@4",
    "_grSstStatus@0",
    "_grSstVRetraceOn@0",
    "_grSstVideoLine@0",
    "_grSstWinClose@0",
    "_grSstWinOpen@28",
    "_grTexCalcMemRequired@16",
    "_grTexClampMode@12",
    "_grTexCombine@28",
    "_grTexCombineFunction@8",
    "_grTexDetailControl@16",
    "_grTexDownloadMipMap@16",
    "_grTexDownloadMipMapLevel@32",
    "_grTexDownloadMipMapLevelPartial@40",
    "_grTexDownloadTable@12",
    "_grTexDownloadTablePartial@20",
    "_grTexFilterMode@12",
    "_grTexLodBiasValue@8",
    "_grTexMaxAddress@4",
    "_grTexMinAddress@4",
    "_grTexMipMapMode@12",
    "_grTexMultibase@8",
    "_grTexMultibaseAddress@20",
    "_grTexNCCTable@8",
    "_grTexSource@16",
    "_grTexTextureMemRequired@8",
    "_grTriStats@8",
    "_gu3dfGetInfo@8",
    "_gu3dfLoad@8",
    "_guAADrawTriangleWithClip@12",
    "_guAlphaSource@4",
    "_guColorCombineFunction@4",
    "_guDrawPolygonVertexListWithClip@8",
    "_guDrawTriangleWithClip@12",
    "_guEncodeRLE16@16",
    "_guEndianSwapBytes@4",
    "_guEndianSwapWords@4",
    "_guFogGenerateExp@8",
    "_guFogGenerateExp2@8",
    "_guFogGenerateLinear@12",
    "_guFogTableIndexToW@4",
    "_guTexAllocateMemory@60",
    "_guTexChangeAttributes@48",
    "_guTexCombineFunction@8",
    "_guTexCreateColorMipMap@0",
    "_guTexDownloadMipMap@12",
    "_guTexDownloadMipMapLevel@12",
    "_guTexGetCurrentMipMap@4",
    "_guTexGetMipMapInfo@4",
    "_guTexMemQueryAvail@4",
    "_guTexMemReset@0",
    "_guTexSource@4"
};

s32 glide_LoadDll(void)
{
    g_glideDll = LoadLibraryA("glide2x.dll");
    if (g_glideDll == NULL)
        return 0;
    for (u32 i = 0; i < 121; i++) {
        void* p = (void*)GetProcAddress(g_glideDll, k_glideExports[i]);
        g_glideSlots[i] = p;
        if (p == NULL)
            return 0;
    }
    return 1;
}
RE_HOOK(0x00576BD0, glide_LoadDll);
