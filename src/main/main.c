// src/main/main.c: per-level parameter accessors, application descriptor
// getters and small helpers of the game executable's main module.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/gsys.h"
#include "main/game.h"

#include <string.h>

#define g_GameInfo       RE_GLOBAL(0x00704220, GameInfo)
#define g_LevelParams    RE_ARRAY(0x005F8EB0, LevelParams)
RE_VAR(0x005F8898, AppDescriptor, g_AppDescriptor);

// Parameters of the level being played (g_GameInfo.level indexes g_LevelParams).
#define CUR_LEVEL (g_LevelParams[g_GameInfo.level])

// 0046c925: GameInfo.flags bit 0 zeroes this on levels 6, 7 and 13.
u32 __cdecl Level_GetFarTerrainFlags()
{
    u8 level = g_GameInfo.level;
    if ((g_GameInfo.flags & GAMEF_HIGH_RES) && (level == 13 || level == 6 || level == 7))
        return 0;
    return g_LevelParams[level].terrainFlags;
}
RE_HOOK(0x0046C925, Level_GetFarTerrainFlags);

// 0046c971: same, but only levels 6 and 13 are zeroed.
u32 __cdecl Level_GetNearTerrainFlags()
{
    u8 level = g_GameInfo.level;
    if ((g_GameInfo.flags & GAMEF_HIGH_RES) && (level == 13 || level == 6))
        return 0;
    return g_LevelParams[level].terrainFlags;
}
RE_HOOK(0x0046C971, Level_GetNearTerrainFlags);

u32 __cdecl Level_GetSkyDomeFlags() { return CUR_LEVEL.skyDomeFlags; }   // 0046c9b0
RE_HOOK(0x0046C9B0, Level_GetSkyDomeFlags);

u32 __cdecl Level_GetSkyStripFlags() { return CUR_LEVEL.skyStripFlags; }   // 0046c9c5
RE_HOOK(0x0046C9C5, Level_GetSkyStripFlags);

f32 __cdecl Level_GetSkyHeightOfs() { return CUR_LEVEL.skyHeightOfs; }   // 0046c9da
RE_HOOK(0x0046C9DA, Level_GetSkyHeightOfs);

f32 __cdecl Level_GetSkyHeightDiv() { return CUR_LEVEL.skyHeightDiv; }   // 0046c9ef
RE_HOOK(0x0046C9EF, Level_GetSkyHeightDiv);

// 0046ca04
void __cdecl Level_GetFogColor(u8* rgb)
{
    rgb[0] = CUR_LEVEL.fogColor[0];
    rgb[1] = CUR_LEVEL.fogColor[1];
    rgb[2] = CUR_LEVEL.fogColor[2];
}
RE_HOOK(0x0046CA04, Level_GetFogColor);

// 0046ca4a
void __cdecl Level_GetHorizonColor(u32* color) { *color = CUR_LEVEL.horizonColor; }
RE_HOOK(0x0046CA4A, Level_GetHorizonColor);

// 0046ca64: sign-extended 16 bit value.
s32 __cdecl Level_GetSkyStripDepth() { return CUR_LEVEL.skyStripDepth; }
RE_HOOK(0x0046CA64, Level_GetSkyStripDepth);

// 0046ca7a / 0046ca85: video size from the application descriptor.
s16 __cdecl App_GetScreenWidth() { return (s16)g_AppDescriptor.video.width; }
RE_HOOK(0x0046CA7A, App_GetScreenWidth);

s16 __cdecl App_GetScreenHeight() { return (s16)g_AppDescriptor.video.height; }
RE_HOOK(0x0046CA85, App_GetScreenHeight);

// 0046ca90: true for craft 1 (Y-Wing), 2 (A-Wing) and 5 (Millennium Falcon).
s32 __cdecl Craft_IsFlag(s32 craft)
{
    return craft == 1 || craft == 2 || craft == 5;
}
RE_HOOK(0x0046CA90, Craft_IsFlag);

// 0046caf9 / 0046cb62: the original had a per-level switch that the build
// compiled out ("if (1)"): constants for every level.
u32 __cdecl Level_GetConst800() { return 0x800; }
RE_HOOK(0x0046CAF9, Level_GetConst800);

u32 __cdecl Level_GetConst2000() { return 2000; }
RE_HOOK(0x0046CB62, Level_GetConst2000);

// 0046c257: copies the next blank/tab separated token of a command line to
// `token` (NUL terminated) and returns the position after it.
char* __cdecl CmdLine_NextToken(char* src, char* token)
{
    while (*src == ' ' || *src == '\t')
        src++;
    while (*src != ' ' && *src != '\t' && *src != '\0')
        *token++ = *src++;
    *token = '\0';
    return src;
}
RE_HOOK(0x0046C257, CmdLine_NextToken);

// 0046c2d0: (32-bit builds only, see BITMAP_OPEN) turns file offsets into addresses in a bitmap header: the 8 mip
// pointers at +0x00..0x1c and the pointers at +0x20 and +0x24, when nonzero.
void __cdecl Bitmap_Relocate(void* header, s32 base)
{
    u32* p = ((u32*)(header));
    for (int i = 0; i < 8; i++) {
        if (p[i] != 0)
            p[i] += base;
    }
    if (p[8] != 0)
        p[8] += base;
    if (p[9] != 0)
        p[9] += base;
}
RE_HOOK(0x0046C2D0, Bitmap_Relocate);

// ---- object helpers (00466142, 00466160) --------------------------------
typedef struct MainVec3 { f32 x, y, z; } MainVec3;
RE_FUNC(0x00568950, void, __fastcall, main_hal_MtxTransformPoint, (void* m, MainVec3* in, MainVec3* out));
RE_FUNC(0x0046D35C, u16, __cdecl, main_List_Create, (void* owner));

// 00466142: world position of the object's mesh centre: the root node's matrix applied
// to the model's centre.
void __cdecl Object_GetCenter(void* obj, f32* out)
{
    ModelInst* inst = obj;
    main_hal_MtxTransformPoint(&inst->nodes[0].local, (MainVec3*)&inst->def->center, (MainVec3*)out);
}
RE_HOOK(0x00466142, Object_GetCenter);

// 00466160: creates the 32 object lists (OBJLIST_*), ids stored in g_ObjLists (0x7071a0).
void __cdecl ObjLists_Create()
{
    u16* lists = RE_ARRAY(0x007071A0, u16);
    for (int i = 0; i < 0x20; i++)
        lists[i] = main_List_Create(0);
}
RE_HOOK(0x00466160, ObjLists_Create);

// ---- object geometry (00465e03, 00465e74, 00465feb) ------------------------
RE_FUNC(0x005682E0, void, __fastcall, main_hal_MtxMul, (void* a, void* b, void* out));
RE_FUNC(0x0059E274, double, __cdecl, main_crt_sqrt, (double x));

#define g_SphereFreeCount RE_GLOBAL(0x007079E0, u16)
#define g_SphereSlotStack RE_ARRAY(0x00707A00, u8)
#define g_SphereCache     RE_ARRAY(0x007071E0, f32)    // 64 slots of {x, y, z, radius^2}
#define g_SphereOverflow  RE_ARRAY(0x0064AEB0, f32)    // used when all slots are taken

// Round every f32 local when it is assigned, as the original's stores to stack slots do.
#pragma GCC push_options
#pragma GCC optimize("excess-precision=standard")

// 00465e03: world matrix of a node: its matrix composed with all parents . The
// partial products alternate between the two 0x30-byte matrices in `scratch`. Returns the last
// one written, or the node's own matrix when it has no parent.
void* __cdecl Object_GetWorldMatrix(void* node, void* scratch)
{
    ModelNode* n = node;
    if (n->parent == NULL)
        return &n->local;
    u32 depth = 0;
    HalMatrix* acc = &n->local;
    HalMatrix* out = NULL;
    while ((n = n->parent) != NULL) {
        depth++;
        out = (HalMatrix*)scratch + (depth & 1);
        main_hal_MtxMul(&n->local, acc, out);
        acc = out;
    }
    return out;
}
RE_HOOK(0x00465E03, Object_GetWorldMatrix);

// 00465e74: bounding sphere {centre xyz, radius^2} of an object in world space, cached in a
// 16 byte slot of g_SphereCache (slot index in sphereSlot, taken from the free stack
// g_SphereSlotStack[1..g_SphereFreeCount]). When no slot is free the result goes to a single
// static sphere that the next call overwrites. radius^2 = model radius (x4 with flag 0x40)
// times the sum of the squares of the root matrix's second column.
f32* __cdecl Object_GetBoundingSphere(s32* obj)
{
    ModelInst* o = (ModelInst*)obj;
    if (o->sphereSlot != 0)
        return g_SphereCache + (o->sphereSlot - 1) * 4;

    f32* sphere;
    if (g_SphereFreeCount > 0) {
        o->sphereSlot = g_SphereSlotStack[g_SphereFreeCount];
        g_SphereFreeCount--;
        sphere = g_SphereCache + (o->sphereSlot - 1) * 4;
    } else {
        sphere = g_SphereOverflow;
    }
    ModelDef* model = o->def;
    main_hal_MtxTransformPoint(&o->nodes[0].local, (MainVec3*)&model->center, (MainVec3*)sphere);
    f32 radius;
    if (o->flags & INSTF_BIG_SPHERE)
        radius = model->radiusSq * 4.0f;
    else
        radius = model->radiusSq;
    f32* m = o->nodes[0].local.m;
    sphere[3] = (m[1] * m[1] + m[4] * m[4] + m[7] * m[7]) * radius;
    return sphere;
}
RE_HOOK(0x00465E74, Object_GetBoundingSphere);

// 00465feb: ray (origin, direction) against the bounding sphere. Returns the distance to the
// entry point in units of |dir| (so 0..1 along a segment dir long), or -1.0 for a miss. A
// ray starting inside the sphere or pointing at it is tested; one starting outside and
// pointing away misses. Result 0xffffffff/-1.0f constant is read from 0x5c02f0.
f32 __cdecl Object_RaySphereHit(s32* obj, f32* origin, f32* dir)
{
    f32* sphere = Object_GetBoundingSphere(obj);
    f32 dx = sphere[0] - origin[0];
    f32 dy = sphere[1] - origin[1];
    f32 dz = sphere[2] - origin[2];
    f32 along = dx * dir[0] + dy * dir[1] + dz * dir[2];   // projection of centre on the ray
    f32 dist2 = dx * dx + dy * dy + dz * dz;
    if (!(dist2 > sphere[3]) || along >= 0.0f) {
        f32 t = (sphere[3] - dist2) + along * along / (dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (t > 0.0f) {
            // the original divides by the unrounded sqrt but compares and divides the result
            // by the f32 copy of it
            double lenExact = main_crt_sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
            f32 len = lenExact;
            double a = along / lenExact;
            double h = a - main_crt_sqrt(t);
            f32 hit = h;
            if (!(h > len))
                return hit / len;
        }
    }
    return -1.0f;
}
RE_HOOK(0x00465FEB, Object_RaySphereHit);

#pragma GCC pop_options

// ---------------------------------------------------------------------------------------
// Start-up: command line options and the video device choice (the app descriptor's preInit)
// ---------------------------------------------------------------------------------------
// Timing: rogue_re.dll is mapped before the EXE entry point (patch_exe.py adds it as an import), so the hooks
// below are in place when gsys_WinMain calls ParseCommandLine_GetAppDescriptor and when the descriptor's preInit
// pointer (+0x00, set statically to 0046bb80) is called. App_SelectVideoDevice has no direct caller: it is only
// reached through that pointer, so the hook jumps in at the original address as for any direct call.
#define g_OptLodLevel      RE_GLOBAL(0x005F8870, s32)
#define g_OptIdfEnabled    RE_GLOBAL(0x005F8874, u8)       // byte store in the original (-i)
#define g_OptCrapByte      RE_GLOBAL(0x005F887C, u8)       // byte store in the original (-c)
#define g_OptOpkgType      RE_GLOBAL(0x005F8880, s32)
#define g_OptSoundLevel    RE_GLOBAL(0x005F8884, s32)
#define g_OptSoundFreq     RE_GLOBAL(0x005F8888, s32)
#define g_OptVideoDevice   RE_GLOBAL(0x005F888C, s32)
#define g_ReadVideoRegistry RE_GLOBAL(0x005F8890, u8)
#define g_OptAllFxFlag     RE_GLOBAL(0x00704CD4, u8)
#define g_OptOpkgGivenFlag RE_GLOBAL(0x00704CD5, u8)
RE_VAR(0x00704CD8, VideoDeviceList *, g_VideoDeviceList);
RE_FUNC(0x0059F080, s32, __cdecl, Start_Atoi, (const char* s));
RE_FUNC(0x0059EFB0, s32, __cdecl, Start_Stricmp, (const char* a, const char* b));
RE_FUNC(0x004D9F40, u8, __cdecl, Start_RegistryReadValue, (char* buf, const char* name, u32 size));
RE_FUNC(0x00587A50, void, __cdecl, Start_LogPrintf, (const char* fmt, ...));
RE_FUNC(0x004752AD, u8, __cdecl, Start_DebugSetDetail, (s32 level));

// 0046bd9f: parses the options (-a all FX, -c no crap, -d N video device, -f 1/2/4 sound frequency, -i IDF off,
// -l N LOD level, -o 0/1 opkg type, -s 0..4 sound level), then lets the registry value SoundCard=FALSE turn the
// sound off. Returns the application descriptor. Tokens that do not start with '-' are ignored; a letter
// that is not an option logs "Illegal option". Quirks kept: -c and -i only write the low byte of their flag;
// the SoundCard buffer is not cleared before the registry read (the original reads stack garbage when the
// value is missing; RE_FIXES clears it, which never compares equal to "FALSE").
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
static char s_OptRenderer[16];   // -v d3d11, d3d12, opengl or vulkan
#endif
AppDescriptor* __stdcall ParseCommandLine_GetAppDescriptor(char* cmdLine)
{
    char token[0x200];
    char card[0x40];
    char* pos = cmdLine;
    g_OptOpkgGivenFlag = 0;
    g_OptAllFxFlag = 0;
    do {
        pos = CmdLine_NextToken(pos, token);
        if (token[0] == '-') {
            switch (token[1]) {
            case 'd':
                pos = CmdLine_NextToken(pos, token);
                if (token[0] != 0)
                    g_OptVideoDevice = Start_Atoi(token);
                if (g_OptVideoDevice < 0) {
                    g_OptVideoDevice = -1;
                    Start_LogPrintf("GLIDE has been selected.  Go with Glide.\n", g_OptVideoDevice);
                } else {
                    Start_LogPrintf("D3D device # %i has been selected.  Your fate is in the air....\n", g_OptVideoDevice);
                }
                break;
#ifdef RE_MODERN_RENDERER
            case 'v':   // a renderer of bgfx_glue by name
                pos = CmdLine_NextToken(pos, token);
                strncpy(s_OptRenderer, token, sizeof s_OptRenderer - 1);
                break;
#endif
            case 'f':
                pos = CmdLine_NextToken(pos, token);
                if (token[0] != 0) {
                    g_OptSoundFreq = Start_Atoi(token);
                    if (g_OptSoundFreq == 4) {
                        g_AppDescriptor.sound.sampleRate = 44100;
                        Start_LogPrintf("Sound Playback Frequency:  44.1 Khz (best quality, most computations)\n");
                    } else if (g_OptSoundFreq == 2) {
                        g_AppDescriptor.sound.sampleRate = 22050;
                        Start_LogPrintf("Sound Playback Frequency:  22.05 Khz (default; midrange quality/computation)\n");
                    } else if (g_OptSoundFreq == 1) {
                        g_AppDescriptor.sound.sampleRate = 11025;
                        Start_LogPrintf("Sound Playback Frequency:  11.025 Khz (worst quality, least computation)\n");
                    } else {
                        Start_LogPrintf("FREQUENCY...  '-f' usage:   -f  [1/2/4]\n");
                    }
                } else {
                    Start_LogPrintf("FREQUENCY...  '-f' usage:   -f  [1/2/4]\n");
                }
                break;
            case 's':
                pos = CmdLine_NextToken(pos, token);
                if (token[0] != 0) {
                    g_OptSoundLevel = Start_Atoi(token);
                    if (g_OptSoundLevel > 3) {
                        g_AppDescriptor.sound.qualityFlags = 0;
                        Start_LogPrintf("Default sound (best):  4Ch, interpolated.\n");
                    } else if (g_OptSoundLevel == 3) {
                        g_AppDescriptor.sound.qualityFlags |= 1;
                        Start_LogPrintf("Sound Level 3 (good):  2Ch, interpolated.\n");
                    } else if (g_OptSoundLevel == 2) {
                        g_AppDescriptor.sound.qualityFlags |= 2;
                        Start_LogPrintf("Sound Level 2 (fair):  4Ch, non-interpolated.\n");
                    } else if (g_OptSoundLevel == 1) {
                        g_AppDescriptor.sound.qualityFlags |= 3;
                        Start_LogPrintf("Sound Level 1 (poor):  2Ch, non-interpolated.\n");
                    } else if (g_OptSoundLevel == 0) {
                        g_AppDescriptor.sound.enabled = 0;
                        g_AppDescriptor.sound.voices = 0;
                        g_AppDescriptor.sound.channels = 0;
                        Start_LogPrintf("Silence!  Sound turned off.\n");
                    }
                } else {
                    Start_LogPrintf("SOUND...  '-s' usage:   -s  [0-4]\n");
                }
                break;
            case 'c':
                g_OptCrapByte = 0;
                Start_LogPrintf("No Crap selected.\n");
                break;
            case 'l':
                pos = CmdLine_NextToken(pos, token);
                if (token[0] != 0) {
                    g_OptLodLevel = Start_Atoi(token);
                    if (Start_DebugSetDetail(g_OptLodLevel) != 0)
                        Start_LogPrintf("LOD switch level:  %i\n", g_OptLodLevel);
                    else
                        Start_LogPrintf("LOD switch level out of range.\n");
                }
                break;
            case 'i':
                g_OptIdfEnabled = 0;
                Start_LogPrintf("IDF turned OFF.\n");
                break;
            case 'o':
                pos = CmdLine_NextToken(pos, token);
                if (token[0] != 0) {
                    g_OptOpkgType = Start_Atoi(token);
                    if (g_OptOpkgType < 0)
                        g_OptOpkgType = 0;
                    if (g_OptOpkgType > 1)
                        g_OptOpkgType = 1;
                }
                Start_LogPrintf("OPKG type is %i.\n", g_OptOpkgType);
                g_OptOpkgGivenFlag = 1;
                break;
            case 'a':
                Start_LogPrintf("All FX are enabled (no performance check takes place).\n");
                g_OptAllFxFlag = 1;
                break;
            default:
                Start_LogPrintf("*** Illegal option %s found on command line.\n", token);
                break;
            }
        }
    } while (*pos != 0);

#ifdef RE_FIXES
    card[0] = 0;   // RE_FIXES: the original does not clear the buffer (stack garbage when the value is missing)
#endif
    Start_RegistryReadValue(card, "SoundCard", 0x40);
    if (Start_Stricmp(card, "FALSE") == 0) {
        g_OptSoundLevel = 0;
        g_AppDescriptor.sound.enabled = 0;
        g_AppDescriptor.sound.voices = 0;
        g_AppDescriptor.sound.channels = 0;
        Start_LogPrintf("NO SOUND CARD DETECTED.  Sound turned off.\n");
    }
    return &g_AppDescriptor;
}
RE_HOOK(0x0046BD9F, ParseCommandLine_GetAppDescriptor);

// 0046bb80 (AppDescriptor.preInit, called with the video device list before the HAL starts): picks the
// device the HAL will use (g_AppDescriptor.hal.videoDevice). Without -d (g_OptVideoDevice < -1) the registry
// VDEVICE name (read once) is matched against the device names; no match takes the last device (0xff when
// there is none). With -d N it picks device N, with a negative N (Glide) the first Glide device (type 1).
// Quirks kept: the registry "Driver" value is read and never used; with no devices the log line prints the name
// of device 0xff (reads past the list); with the Glide match nothing is logged; the loop counter is a byte.
void __stdcall App_SelectVideoDevice(VideoDeviceList* devices)
{
    char vdevice[0x40] = {0};
    char driver[0x40] = {0};
    s32 wantType = 2;
    u8 i;

    if (g_ReadVideoRegistry != 0) {
        g_ReadVideoRegistry = 0;
        g_VideoDeviceList = devices;
        Start_RegistryReadValue(vdevice, "VDEVICE", 0x40);
        Start_RegistryReadValue(driver, "Driver", 0x40);
    }
#ifdef RE_MODERN_RENDERER
    if (s_OptRenderer[0]) {
        int n = modern_SelectByName(devices, s_OptRenderer);
        if (n >= 0) {
            g_AppDescriptor.hal.videoDevice = (u8)n;
            Start_LogPrintf("Renderer # %i  (%s)\n", n, devices->devices[n].name);
            return;
        }
        Start_LogPrintf("No renderer %s: d3d11, d3d12, opengl or vulkan\n", s_OptRenderer);
    }
#endif
#ifdef RE_MODERN_RENDERER
    if (g_OptVideoDevice < -1) {   // the one chosen on the video page
        int n = modern_SavedDevice(devices);
        if (n >= 0) {
            g_AppDescriptor.hal.videoDevice = (u8)n;
            Start_LogPrintf("Renderer # %i  (%s)\n", n, devices->devices[n].name);
            return;
        }
#ifdef RE_SDL
        // None chosen: the last modern one (Direct3D 11, on Linux Vulkan). Not VDEVICE, which the original's setup wrote
        // and the first start takes over from the registry: it names the Direct3D 6 device.
        for (n = (int)devices->count - 1; n >= 0; n--)
            if (devices->driverType[n] == VIDEO_DRIVER_MODERN) {
                g_AppDescriptor.hal.videoDevice = (u8)n;
                Start_LogPrintf("Default renderer # %i  (%s)\n", n, devices->devices[n].name);
                return;
            }
#endif
    }
#endif
    if (g_OptVideoDevice < -1) {
        for (i = 0; i < devices->count; i++) {
            if (strcmp(vdevice, devices->devices[i].name) == 0) {
                g_AppDescriptor.hal.videoDevice = i;
                Start_LogPrintf("Found requested device and driver! # %i  (%s)\n", g_AppDescriptor.hal.videoDevice,
                                devices->devices[g_AppDescriptor.hal.videoDevice].name);
                return;
            }
        }
        g_AppDescriptor.hal.videoDevice = devices->count != 0 ? (u8)(devices->count - 1) : 0xff;
        Start_LogPrintf("Didn't find exact device and driver requested.  Using the following instead: # %i  (%s)\n",
                        g_AppDescriptor.hal.videoDevice, devices->devices[g_AppDescriptor.hal.videoDevice].name);
        return;
    }
    wantType = g_OptVideoDevice < 0 ? 1 : 2;
    for (i = 0; i < devices->count; i++) {
        if (wantType == 1 && wantType == devices->driverType[i]) {
            g_AppDescriptor.hal.videoDevice = i;
            return;
        }
        g_AppDescriptor.hal.videoDevice = i;
        if (g_OptVideoDevice == i)
            break;
    }
    Start_LogPrintf("Found (and using) D3D device # %i  (%s)\n", g_AppDescriptor.hal.videoDevice,
                    devices->devices[g_AppDescriptor.hal.videoDevice].name);
}
RE_HOOK(0x0046BB80, App_SelectVideoDevice);

void __stdcall App_GameThreadMain(GsysThread* self);   // GameLoop.c

RE_VAR_DATA(0x005F8898, 0x4c, AppDescriptor, g_AppDescriptor,
{
    .preInit = App_SelectVideoDevice,
    .appMain = App_GameThreadMain,
    .video = {.width = 640, .height = 480, .bpp = 16, .fullscreen = 1},
    .sound = {.sampleRate = 22050, .enabled = 0x14, .voices = 0x10, .channels = 7},
    .hal = {.vsync = 1, .flags = 2, .videoDevice = 0xff},
    .dataDir = "data\\out",
    .resHeaderFile = "data.hdr",
    .resDataFile = "data.dat",
    .resCacheSize = 0x500000,
});
