// HAL core helpers (hal/hal.c): display-list block allocation, uncache queue, render lock,
// simple state setters and the RDTSC stopwatches. 0x00569e70.., 0x00569f10.., 0x0056e900..
//
// Most of these are driver dispatchers: g_halDriverType 0 = Glide, 1 = Direct3D (see docs/hal.md).
#include "re/hook.h"
#include "hal/hal.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
#endif
#include <windows.h>
#include <string.h>
#ifdef __i386__
#include <x86intrin.h>
#else
#include <time.h>
// No time stamp counter to read (ARM): a nanosecond clock, so gsys_MeasureCpuMHz finds 1000 MHz.
static unsigned long long __rdtsc(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
}
#endif

RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00576630, void, __fastcall, glide_SetFogColour, (u32 r, u32 g, u32 b));
RE_FUNC(0x00576660, void, __stdcall, glide_SetFogRange, (f32 start, f32 density));
RE_FUNC(0x005779B0, u8, __stdcall, glide_SetGamma, (f32 gamma));
RE_FUNC(0x0057B770, void, __fastcall, d3d_SetFogColor, (u32 r, u32 g, u32 b));
RE_FUNC(0x0057B7B0, void, __stdcall, d3d_SetFogRange, (f32 start, f32 end));
RE_FUNC(0x0057C2E0, u8, __stdcall, d3d_SetGamma, (f32 gamma));

#define g_halDriverType         RE_GLOBAL(0x00790830, u8)   // 0 Glide, 1 Direct3D
#define g_halModeChanged        RE_GLOBAL(0x00790831, u8)
#define g_halFogEnable          RE_GLOBAL(0x00790819, u8)
#define g_halDefaultRenderMode  RE_GLOBAL(0x007907f0, u32)  // written as a dword (original quirk)
#define g_halRenderModeDefaults RE_ARRAY(0x0063aff8, u32)   // table 0063aff4: entry n at +4+4n is the default mode word
#define g_halRenderSemaphore    RE_GLOBAL(0x006d0224, HANDLE)
#define g_halUncacheCount       RE_GLOBAL(0x0073d7c0, u32)
#define g_halUncacheList        RE_ARRAY(0x0073d7e0, HalDLBlock*)   // [HAL_MAX_UNCACHE]
// Display-list block chain being built: these two globals hold the *addresses* of the head and
// tail pointers (frame chain or an object's private chain, switched by the DL compiler).
#define g_halDLHeadPtr          RE_GLOBAL(0x00741d40, HalDLBlock**)
#define g_halDLTailPtr          RE_GLOBAL(0x00743160, HalDLBlock**)
#define g_halBorderFlagA        RE_GLOBAL(0x0079081b, u8)
#define g_halBorderFlagB        RE_GLOBAL(0x0079081c, u8)
#define g_halBorderFlagC        RE_GLOBAL(0x0079081d, u8)
#define g_halBorderR            RE_GLOBAL(0x0079081e, u8)
#define g_halBorderG            RE_GLOBAL(0x0079081f, u8)
#define g_halBorderB            RE_GLOBAL(0x00790820, u8)
#define g_CpuMHz                RE_GLOBAL(0x0079664e, u16)
#define g_halSwRender           RE_ARRAY(0x006d01fc, u32)
#define g_halSwFrame            RE_ARRAY(0x006d0204, u32)
#define g_halSwTotal            RE_ARRAY(0x006d020c, u32)
#define g_halTimeRender         RE_GLOBAL(0x006d01f0, f32)
#define g_halTimeFrame          RE_GLOBAL(0x006d01f4, f32)
#define g_halTimeTotal          RE_GLOBAL(0x006d01f8, f32)

// 00569e70: allocate a 0x1008-byte display-list block and append it to the chain being built.
// Returns NULL after the assert if the allocation failed.
HalDLBlock* hal_DLAllocBlock(void)
{
    HalDLBlock* b = (HalDLBlock*)gsys_malloc(sizeof(HalDLBlock), 0);
    if (!b) {
        hal_AssertFail("rm!=NULL", "hal.c", 0x35);
        return NULL;
    }
    HalDLBlock* tail = *g_halDLTailPtr;
    if (!tail) {
        b->next = NULL;
        b->prev = NULL;
        *g_halDLHeadPtr = b;
    } else {
        tail->next = b;
        b->next = NULL;
        b->prev = tail;
    }
    *g_halDLTailPtr = b;
    return b;
}
RE_HOOK(0x00569E70, hal_DLAllocBlock);

// 00569ee0: free a whole block chain.
void __fastcall hal_DLFreeChain(HalDLBlock* b)
{
    while (b) {
        HalDLBlock* next = b->next;
        gsys_free(b);
        b = next;
    }
}
RE_HOOK(0x00569EE0, hal_DLFreeChain);

// 00569f00: the block that holds a display list's data.
HalDLBlock* __fastcall hal_DLBlockFromData(u8* data)
{
    return (HalDLBlock*)(data - 8);
}
RE_HOOK(0x00569F00, hal_DLBlockFromData);   // 4 bytes, padding follows

// 00573d40: always 1.
u8 __cdecl hal_IsRenderReady(void)
{
    return 1;
}
RE_HOOK(0x00573D40, hal_IsRenderReady);   // 3 bytes, padding follows

// 00573d10 / 00573d22: stopwatch = RDTSC timestamp (lo, hi). hal_TimerLap returns the elapsed low
// 32 bits and restarts the stopwatch.
void __cdecl hal_TimerStart(u32* sw)
{
    unsigned long long now = __rdtsc();
    sw[0] = (u32)now;
    sw[1] = (u32)(now >> 32);
}
RE_HOOK(0x00573D10, hal_TimerStart);

u32 __cdecl hal_TimerLap(u32* sw)
{
    unsigned long long now = __rdtsc();
    u32 elapsed = (u32)now - sw[0];
    sw[0] = (u32)now;
    sw[1] = (u32)(now >> 32);
    return elapsed;
}
RE_HOOK(0x00573D22, hal_TimerLap);

// RDTSC stopwatches. hal_TimerLap returns elapsed cycles (low 32 bits); seconds = cycles / (MHz * 1e6).
static f32 CyclesToSeconds(u32 cycles)
{
    return (f32)((long double)cycles / ((long double)g_CpuMHz * 1000000.0f));
}

// 00569f10 .. 00569fc0: render / frame / total stopwatches (the flip stopwatch is elsewhere).
void hal_TimerStartRender(void) { hal_TimerStart(g_halSwRender); }
RE_HOOK(0x00569F10, hal_TimerStartRender);
void hal_TimerStopRender(void) { g_halTimeRender = CyclesToSeconds(hal_TimerLap(g_halSwRender)); }
RE_HOOK(0x00569F20, hal_TimerStopRender);
void hal_TimerStartFrame(void) { hal_TimerStart(g_halSwFrame); }
RE_HOOK(0x00569F60, hal_TimerStartFrame);
void hal_TimerStopFrame(void) { g_halTimeFrame = CyclesToSeconds(hal_TimerLap(g_halSwFrame)); }
RE_HOOK(0x00569F70, hal_TimerStopFrame);
void hal_TimerStartTotal(void) { hal_TimerStart(g_halSwTotal); }
RE_HOOK(0x00569FB0, hal_TimerStartTotal);
void hal_TimerStopTotal(void) { g_halTimeTotal = CyclesToSeconds(hal_TimerLap(g_halSwTotal)); }
RE_HOOK(0x00569FC0, hal_TimerStopTotal);

// 0056e900: free the display-list chains queued by hal_UncacheObject (the queue itself is
// reset by the frame code).
void hal_FreeUncached(void)
{
    for (u32 i = 0; i < g_halUncacheCount; i++)
        hal_DLFreeChain(g_halUncacheList[i]);
}
RE_HOOK(0x0056E900, hal_FreeUncached);

// 0056e930 / 0056e940: the render semaphore serialises hal_EndFrame against FB access.
void hal_RenderLock(void) { WaitForSingleObject(g_halRenderSemaphore, INFINITE); }
RE_HOOK(0x0056E930, hal_RenderLock);
void hal_RenderUnlock(void) { ReleaseSemaphore(g_halRenderSemaphore, 1, NULL); }
RE_HOOK(0x0056E940, hal_RenderUnlock);

// 0056e960
u8 __fastcall hal_ClearObjectViewFlags(HalObject* obj)
{
    obj->flags2 = 0;
    return 1;
}
RE_HOOK(0x0056E960, hal_ClearObjectViewFlags);

// 0056e970: queue the object's private DL chain for freeing at the end of the frame and drop its
// CACHE|CACHED flags so it is recompiled.
u8 __fastcall hal_UncacheObject(HalObject* obj)
{
    if (g_halUncacheCount >= HAL_MAX_UNCACHE)
        hal_AssertFail("hal_uncache_num<HAL_MAX_UNCACHE", "hal.c", 0xa26);
    g_halUncacheList[g_halUncacheCount] = obj->dlBlocks;
    g_halUncacheCount++;
    obj->flags &= ~(HALOBJ_CACHE | HALOBJ_CACHED);
    return 1;
}
RE_HOOK(0x0056E970, hal_UncacheObject);

// 0056e9c0: pick the default DLOP_RENDER_MODE word from the quality table (0063aff4).
u32 __fastcall hal_SetDefaultRenderMode(u32 mode)
{
    g_halDefaultRenderMode = g_halRenderModeDefaults[mode & 0xff];
    return 1;
}
RE_HOOK(0x0056E9C0, hal_SetDefaultRenderMode);

// 0056e9e0: fog colour (r,g in ECX/EDX, b on the stack) and range. For Glide start/density go to
// glide_SetFogRange, for D3D to d3d_SetFogRange (end -> 32/end + start). Always returns 1.
u32 __fastcall hal_SetFog(u32 r, u32 g, u32 b, f32 start, f32 end)
{
    if (g_halDriverType == 0) {
        glide_SetFogColour(r, g, b);
        glide_SetFogRange(start, end);
    } else if (g_halDriverType == 1) {
        d3d_SetFogColor(r, g, b);
        d3d_SetFogRange(start, end);
    }
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN) {
        modern_SetFogColor((u8)r, (u8)g, (u8)b);
        modern_SetFogRange(start, end);
    }
#endif
    return 1;
}
RE_HOOK(0x0056E9E0, hal_SetFog);

// 0056ea30
u32 __fastcall hal_SetFogColor(u32 r, u32 g, u32 b)
{
    if (g_halDriverType == 0)
        glide_SetFogColour(r, g, b);
    else if (g_halDriverType == 1)
        d3d_SetFogColor(r, g, b);
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_SetFogColor((u8)r, (u8)g, (u8)b);
#endif
    return 1;
}
RE_HOOK(0x0056EA30, hal_SetFogColor);

// 0056ea60: only 9 bytes; no hook needed beyond the plain store.
u8 __fastcall hal_EnableFog(u8 on)
{
    g_halFogEnable = on;
    return 1;
}
RE_HOOK(0x0056EA60, hal_EnableFog);

// 0056ea70: colour of the letterbox borders above/below the 3D view.
u8 __fastcall hal_SetBorderColor(u8 r, u8 g, u8 b)
{
    g_halBorderR = r;
    g_halBorderB = b;
    g_halBorderG = g;
    return 1;
}
RE_HOOK(0x0056EA70, hal_SetBorderColor);

// 0056ea90 / 0056eaa0 / 0056eab0: three border flags (meaning not established).
u8 __fastcall hal_SetBorderFlagA(u8 on) { g_halBorderFlagA = on; return 1; }
RE_HOOK(0x0056EA90, hal_SetBorderFlagA);
u8 __fastcall hal_SetBorderFlagB(u8 on) { g_halBorderFlagB = on; return 1; }
RE_HOOK(0x0056EAA0, hal_SetBorderFlagB);
u8 __fastcall hal_SetBorderFlagC(u8 on) { g_halBorderFlagC = on; return 1; }
RE_HOOK(0x0056EAB0, hal_SetBorderFlagC);

// 0056eac0: read-and-clear "display mode changed".
u8 hal_TakeModeChanged(void)
{
    u8 v = g_halModeChanged;
    g_halModeChanged = 0;
    return v;
}
RE_HOOK(0x0056EAC0, hal_TakeModeChanged);

// 0056ead0
u8 __stdcall hal_SetGamma(f32 gamma)
{
    if (g_halDriverType == 0)
        return glide_SetGamma(gamma);
    if (g_halDriverType == 1)
        return d3d_SetGamma(gamma);
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        return modern_SetGamma(gamma);
#endif
    return 0;
}
RE_HOOK(0x0056EAD0, hal_SetGamma);

// ---- Frame-buffer lock, semaphores, suspend/resume (driver dispatchers) ----
RE_FUNC(0x00577A00, u8, __fastcall, glide_LfbLock, (u8 mode, HalFrameBufferInfo* out));
RE_FUNC(0x00577AC0, u8, __cdecl, glide_LfbUnlock, (void));
RE_FUNC(0x0057C3B0, u8, __fastcall, d3d_LockFrameBuffer, (u8 back, HalFrameBufferInfo* info));
RE_FUNC(0x0057C4B0, u8, __cdecl, d3d_UnlockFrameBuffer, (void));
RE_FUNC(0x0057B880, u32, __cdecl, d3d_GetVendorQuirk, (void));
RE_FUNC(0x0057C270, void, __cdecl, d3d_Suspend, (void));
RE_FUNC(0x0057C2A0, void, __cdecl, d3d_Resume, (void));
RE_FUNC(0x005779E0, void, __cdecl, glide_Deactivate, (void));
RE_FUNC(0x005779F0, void, __cdecl, glide_Activate, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x00588040, void, __cdecl, gsys_QuitApp, (void));
RE_FUNC(0x00569850, u8, __cdecl, hal_MaterialFreeAll, (void));
RE_FUNC(0x0056A1C0, void, __cdecl, hal_ClearTransBuckets, (void));

#define g_halFBSemaphore    RE_GLOBAL(0x006d0228, HANDLE)
#define g_halFreeChainA     RE_GLOBAL(0x00743168, HalDLBlock*)
#define g_halFreeChainB     RE_GLOBAL(0x0074316c, HalDLBlock*)

// 0056eec0
void hal_CloseRenderSemaphore(void) { CloseHandle(g_halRenderSemaphore); }
RE_HOOK(0x0056EEC0, hal_CloseRenderSemaphore);

// 0056eed0: free both queued DL chains and all materials, then reset the transparency buckets.
void hal_FreeAll(void)
{
    hal_DLFreeChain(g_halFreeChainA);
    hal_DLFreeChain(g_halFreeChainB);
    hal_MaterialFreeAll();
    hal_ClearTransBuckets();
}
RE_HOOK(0x0056EED0, hal_FreeAll);

// 0056eef0: end the scene, then ask the application thread to quit.
void hal_ShutdownCommon(void)
{
    hal_BackendEndScene();
    gsys_QuitApp();
}
RE_HOOK(0x0056EEF0, hal_ShutdownCommon);

// 0056ef00 / 0056ef20: application deactivated / reactivated.
void hal_Suspend(void)
{
    if (g_halDriverType == 0)
        glide_Deactivate();
    else if (g_halDriverType == 1)
        d3d_Suspend();
}
RE_HOOK(0x0056EF00, hal_Suspend);

void hal_Resume(void)
{
    g_halModeChanged = 1;
    if (g_halDriverType == 0)
        glide_Activate();
    else if (g_halDriverType == 1)
        d3d_Resume();
}
RE_HOOK(0x0056EF20, hal_Resume);

// 0056ef50 / 0056ef70 / 0056efc0 / 0056f020: the frame-buffer semaphore (initial 1, max 1).
void hal_CreateFBSemaphore(void) { g_halFBSemaphore = CreateSemaphoreA(NULL, 1, 1, NULL); }
RE_HOOK(0x0056EF50, hal_CreateFBSemaphore);
void hal_CloseFBSemaphore(void) { CloseHandle(g_halFBSemaphore); }
RE_HOOK(0x0056EF70, hal_CloseFBSemaphore);
void hal_FBLockWait(void) { WaitForSingleObject(g_halFBSemaphore, INFINITE); }
RE_HOOK(0x0056EFC0, hal_FBLockWait);
void hal_FBLockRelease(void) { ReleaseSemaphore(g_halFBSemaphore, 1, NULL); }
RE_HOOK(0x0056F020, hal_FBLockRelease);

// 0056ef80: lock the back (or front) buffer for CPU access. Takes the render and frame-buffer
// semaphores; hal_UnlockFrameBuffer releases them. On an unknown driver nothing is released
// (original behaviour).
u8 __fastcall hal_LockFrameBuffer(u8 back, HalFrameBufferInfo* info)
{
    hal_RenderLock();
    hal_FBLockWait();
    if (g_halDriverType == 0)
        return glide_LfbLock(back, info);
    if (g_halDriverType == 1)
        return d3d_LockFrameBuffer(back, info);
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        return modern_LockFrameBuffer(back, info);
#endif
    return 0;
}
RE_HOOK(0x0056EF80, hal_LockFrameBuffer);

// 0056efd0
u8 hal_UnlockFrameBuffer(void)
{
    u8 ok = 0;
    if (g_halDriverType == 0)
        ok = glide_LfbUnlock();
    else if (g_halDriverType == 1)
        ok = d3d_UnlockFrameBuffer();
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        ok = modern_UnlockFrameBuffer();
#endif
    hal_FBLockRelease();
    hal_RenderUnlock();
    return ok;
}
RE_HOOK(0x0056EFD0, hal_UnlockFrameBuffer);

// 0056f040: D3D only. For other drivers the original returns driverType - 1 (leftover EAX).
s32 hal_GetVendorQuirk(void)
{
    if (g_halDriverType == 0)
        return 0;
    if (g_halDriverType == 1)
        return (s32)d3d_GetVendorQuirk();
#ifdef RE_MODERN_RENDERER
    if (g_halDriverType == HAL_DRIVER_MODERN)
        return 0;
#endif
    return (s32)g_halDriverType - 1;
}
RE_HOOK(0x0056F040, hal_GetVendorQuirk);

// ---- Shutdown, debug text, misc ----
RE_FUNC(0x0057C890, void, __cdecl, hal_HookShutdown, (void));
RE_FUNC(0x005696C0, void, __cdecl, hal_TexFreeAll, (void));
RE_FUNC(0x00577950, void, __cdecl, glide_Shutdown, (void));
RE_FUNC(0x0057C240, void, __cdecl, d3d_Shutdown, (void));

#define g_halDebugChars     RE_ARRAY(0x0073a7a0, HalDebugChar)   // [0x800]
#define g_halDebugCharCount RE_GLOBAL(0x0073d7a0, s16)
#define g_halDebugEnable    RE_GLOBAL(0x0073d7a4, u8)
#define g_halDebugCursorX   RE_GLOBAL(0x0073d7a6, u16)
#define g_halDebugCursorY   RE_GLOBAL(0x0073d7a8, u16)
#define g_halDLCopyA        RE_GLOBAL(0x0073d7d0, void*)         // 0x6000-byte buffers allocated by hal_Init
#define g_halDLCopyB        RE_GLOBAL(0x0073d7d4, void*)
#define g_halBlitInvertAlpha RE_GLOBAL(0x006d26fc, u8)

// 0056ee50: tear everything down. (The 0xc000-byte buffers at 007905d0/d4 are not freed, like the original.)
u8 hal_Shutdown(void)
{
    hal_HookShutdown();
    hal_CloseFBSemaphore();
    hal_DLFreeChain(g_halFreeChainA);
    hal_DLFreeChain(g_halFreeChainB);
    if (g_halDLCopyA)
        gsys_free(g_halDLCopyA);
    if (g_halDLCopyB)
        gsys_free(g_halDLCopyB);
    hal_TexFreeAll();
    if (g_halDriverType == 0)
        glide_Shutdown();
    else if (g_halDriverType == 1)
        d3d_Shutdown();
#ifdef RE_MODERN_RENDERER
    else if (g_halDriverType == HAL_DRIVER_MODERN)
        modern_Shutdown();
#endif
    hal_CloseRenderSemaphore();
    return 1;
}
RE_HOOK(0x0056EE50, hal_Shutdown);

// 0056f570: queue one character (cell position x, y in pixels) for the debug text overlay; dropped when
// the overlay is off or the 0x800-character queue is full. `c` is a stack argument.
void __fastcall hal_DebugPutChar(s16 x, s16 y, char c)
{
    s16 n = g_halDebugCharCount;
    if (n >= 0x800 || !g_halDebugEnable)
        return;
    g_halDebugChars[n].x = x;
    g_halDebugChars[n].y = y;
    g_halDebugChars[n].c = c;
    g_halDebugCharCount = n + 1;
}
RE_HOOK(0x0056F570, hal_DebugPutChar);

// 0056f5c0: print a string at the debug cursor (8x8 cells; \t = next multiple of 64, \n = new line at x = 16,
// space advances without drawing). Leaves the cursor at the start of the next line.
void __fastcall hal_DebugPrint(char* s)
{
    if (!*s) {
        g_halDebugCursorY += 8;
        g_halDebugCursorX = 0x10;
        return;
    }
    u16 x = g_halDebugCursorX;
    for (; *s; s++) {
        switch (*s) {
        case '\t':
            x = (u16)((x & 0xffc0) + 0x40);
            break;
        case '\n':
            g_halDebugCursorY += 8;
            x = 0x10;
            break;
        case ' ':
            x += 8;
            break;
        default:
            hal_DebugPutChar((s16)x, (s16)g_halDebugCursorY, *s);
            x = (u16)(g_halDebugCursorX + 8);
            break;
        }
        g_halDebugCursorX = x;
    }
    g_halDebugCursorY += 8;
    g_halDebugCursorX = 0x10;
}
RE_HOOK(0x0056F5C0, hal_DebugPrint);

// 0057c8d0
void __fastcall hal_BlitSetInvertAlpha(u8 invert) { g_halBlitInvertAlpha = invert; }
RE_HOOK(0x0057C8D0, hal_BlitSetInvertAlpha);

// 00584550: dword copy then byte tail (n on the stack).
void __fastcall hal_MemCopy(void* dst, void* src, u32 n) { memcpy(dst, src, n); }
RE_HOOK(0x00584550, hal_MemCopy);

// 0056edb0: white fog, start 400.0, density 0.1.
void hal_SetDefaultFog(void) { hal_SetFog(0xff, 0xff, 0xff, 400.0f, 0.1f); }
RE_HOOK(0x0056EDB0, hal_SetDefaultFog);

// 0056ebd0: the render semaphore (initial 1, max 1) taken by hal_RenderLock.
void hal_CreateRenderSemaphore(void)
{
    g_halRenderSemaphore = CreateSemaphoreA(NULL, 1, 1, NULL);
    if (!g_halRenderSemaphore)
        hal_AssertFail((const char*)RE_ADDR(0x0063B150), (const char*)RE_ADDR(0x0063B04C), 0xa10);
}
RE_HOOK(0x0056EBD0, hal_CreateRenderSemaphore);
