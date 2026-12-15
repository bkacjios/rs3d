// crazyBastard "videoRogue": VIDEO=rogue (640x480 frame buffer through the HAL lock) and SPRITE=rogue.
// Original: D:\Scoundrel\Libs\crazyBastard\source\videoRogue\Pcvidi.c.
//
// Rewritten here: module plumbing, the surface lock and the screen bitmap description
// (Video_Register .. Video_Blit/BlitLookup). NOT YET REWRITTEN (still run from the EXE): the sprite
// layer 004e5e00..004e758a, palette/brightness/gamma 004e7cfe..004e82e2 with the copy routines
// Video_CopyToScreen / Video_CopyFromScreen / Video_Grab.
#include <windows.h>

#include "re/hook.h"
#include "insane/video.h"

// ---- original callees ----
RE_FUNC(0x0056EF80, u32, __fastcall, hal_LockFrameBuffer, (u8 back, VideoLockInfo *info));
RE_FUNC(0x0056EFD0, u8, __cdecl, hal_UnlockFrameBuffer, (void));
RE_FUNC(0x0059DCF0, void, __cdecl, Assert_Fail, (const char *expr, const char *file, s32 line));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x004E67B3, s32, __cdecl, Sprite_StartTimer, (void));
RE_FUNC(0x004E681B, void, __cdecl, Sprite_StopTimer, (void));
RE_FUNC(0x004E6F87, void, __cdecl, Sprite_PreBlit, (InsaneBitmap *bm, s32 x, s32 y, InsaneRect *area));
RE_FUNC(0x004E72E8, void, __cdecl, Sprite_PostBlit, (InsaneBitmap *bm, s32 x, s32 y));
RE_FUNC(0x004E7F91, void, __cdecl, Video_SetBrightness, (s32 level));
RE_FUNC(0x004E8039, s32, __cdecl, Video_GetCaps, (void));
RE_FUNC(0x004E8043, void, __cdecl, Video_CopyToScreen,
        (InsaneBitmap *bm, s32 screenX, s32 screenY, s32 srcX, s32 srcY, s32 w, s32 h, const u8 *lookup));

// ---- globals (touched by the EXE too: by address) ----
#define g_videoModule         RE_GLOBAL(0x00609A40, LecModule)
#define g_videoVtbl           RE_GLOBAL(0x00609A50, VideoVtbl)
#define g_spriteVtbl          RE_GLOBAL(0x00609A80, SpriteVtbl)
#define g_videoConfigParam    RE_GLOBAL(0x00609A9C, s32)
#define g_videoCaps           RE_GLOBAL(0x00609AA0, s32)
#define g_videoLockInfo       RE_GLOBAL(0x00657B60, VideoLockInfo)
#define g_videoLockedWidth    RE_GLOBAL(0x00657B7C, s32)
#define g_videoLockedHeight   RE_GLOBAL(0x00657C88, s32)
#define g_videoHost           RE_GLOBAL(0x00657B80, LecShareHost *)
#define g_videoHostParam      RE_GLOBAL(0x00657CB0, void *)
#define g_videoMutex          RE_GLOBAL(0x00657CB4, HANDLE)
#define g_videoSurfaceLocked  RE_GLOBAL(0x00657CB8, s32)
#define g_videoLockDepth      RE_GLOBAL(0x00657CC4, s32)
#define g_videoBuffer         RE_GLOBAL(0x00703540, void *)
#define g_videoMemory         RE_GLOBAL(0x00708160, MemoryVtbl *)
#define g_videoTimer          RE_GLOBAL(0x00708164, TimerVtbl *)
#define g_videoScreen         RE_GLOBAL(0x00708580, InsaneBitmap)
#define g_videoScreenValid    RE_GLOBAL(0x007085D4, s32)
#define g_videoBlitDepth      RE_GLOBAL(0x007085D8, s32)
#define g_spriteSuppress      RE_GLOBAL(0x007085DC, s32)
#define g_videoColorCount     RE_GLOBAL(0x007085E0, s32)
#define g_videoColorCount2    RE_GLOBAL(0x007085E4, s32)
#define g_videoBitmapApi      RE_GLOBAL(0x007085E8, BitmapVtbl *)

enum { kScreenWidth = 640, kScreenHeight = 480, kHalTexformRgba = 4, kHalTexformGray = 8 };

u8 __cdecl Video_Lock(const char *who);
void __cdecl Video_Unlock(const char *who);
s32 __cdecl Video_LockSurface(void);
s32 __cdecl Video_UnlockSurface(void);
s32 __cdecl Video_Init(s32 param);
void __cdecl Video_FreeBuffer(void);
void __cdecl Video_BlitLookup(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *clip, const u8 *lookup);

// @ 0x004e7640  Video_Register   (LECMODULE=rogue_video, VIDEO=rogue, SPRITE=rogue)
s32 __cdecl Video_Register(LecShareHost *host, void *param)
{
    g_videoHost = host;
    g_videoHostParam = param;
    host->Publish((char *)"LECMODULE=rogue_video", &g_videoModule);
    g_videoHost->Publish((char *)"VIDEO=rogue", &g_videoVtbl);
    g_videoHost->Publish((char *)"SPRITE=rogue", &g_spriteVtbl);
    return 0;
}
RE_HOOK(0x004E7640, Video_Register);

// @ 0x004e7696  Video_Config
// Tag list, 0-terminated. 1: value for g_videoConfigParam (handed to Video_Init, which ignores it).
s32 __cdecl Video_Config(s32 tag, ...)
{
    s32 *arg = (s32 *)(&tag + 1);
    while (tag != 0) {
        if (tag != 1)
            return -1;
        g_videoConfigParam = *arg;
        tag = arg[1];
        arg += 2;
    }
    return 0;
}
RE_HOOK(0x004E7696, Video_Config);

// @ 0x004e76f3  Video_Unregister
void __cdecl Video_Unregister(void)
{
    g_videoHost->Unpublish("SPRITE=rogue");
    g_videoHost->Unpublish("VIDEO=rogue");
    g_videoHost->Unpublish("LECMODULE=rogue_video");
}
RE_HOOK(0x004E76F3, Video_Unregister);

// @ 0x004e772a  Video_Startup
// Acquires MEMORY.workspace, TIMER.sprite_thread, BITMAP.workspace; Video_Init; Sprite_StartTimer.
s32 __cdecl Video_Startup(void)
{
    const char *cfg = (const char *)g_videoHostParam;
    g_videoMemory = (MemoryVtbl *)g_videoHost->Acquire("MEMORY.workspace", cfg);
    g_videoTimer = (TimerVtbl *)g_videoHost->Acquire("TIMER.sprite_thread", cfg);
    g_videoBitmapApi = (BitmapVtbl *)g_videoHost->Acquire("BITMAP.workspace", cfg);
    if (g_videoMemory == 0) {
        g_videoHost->Error("Video Module: Cannot allocate memory services.");
        return -1;
    }
    if (g_videoTimer == 0) {
        g_videoHost->Error("Video Module: Cannot allocate timer services.");
        return -1;
    }
    if (g_videoBitmapApi == 0) {
        g_videoHost->Error("Video Module: Cannot allocate bitmap services.");
        return -1;
    }
    s32 err = Video_Init(g_videoConfigParam);
    if (err == 0) {
        err = Sprite_StartTimer(); // the original returns this result, so a timer failure fails the module
        if (err != 0)
            g_videoHost->Error("Cannot allocate sprite timer");
    }
    return err;
}
RE_HOOK(0x004E772A, Video_Startup);

// @ 0x004e7821  Video_Shutdown
void __cdecl Video_Shutdown(void)
{
    g_videoHost->Release(g_videoMemory);
    g_videoHost->Release(g_videoTimer);
    g_videoHost->Release(g_videoBitmapApi);
    Sprite_StopTimer();
    Video_FreeBuffer();
}
RE_HOOK(0x004E7821, Video_Shutdown);

// @ 0x004e7867  Video_Lock
// Takes the video mutex (it nests); the outermost lock also locks the HAL frame buffer. Returns the
// lock depth (low byte), 0 when the frame buffer cannot be locked (the mutex stays held then, and
// the caller still calls Video_Unlock).
u8 __cdecl Video_Lock(const char *who)
{
    (void)who;
    WaitForSingleObject(g_videoMutex, INFINITE);
    if (g_videoLockDepth == 0 && Video_LockSurface() != 0)
        return 0;
    g_videoLockDepth++;
    return (u8)g_videoLockDepth;
}
RE_HOOK(0x004E7867, Video_Lock);

// @ 0x004e78ac  Video_Unlock
void __cdecl Video_Unlock(const char *who)
{
    (void)who;
    if (g_videoLockDepth != 0) {
        g_videoLockDepth--;
        if (g_videoLockDepth == 0)
            Video_UnlockSurface();
    }
    ReleaseMutex(g_videoMutex);
}
RE_HOOK(0x004E78AC, Video_Unlock);

// @ 0x004e78ea  Video_IsSurfaceLocked
s32 __cdecl Video_IsSurfaceLocked(void) { return g_videoSurfaceLocked; }
RE_HOOK(0x004E78EA, Video_IsSurfaceLocked);

// @ 0x004e78f4  Video_LockSurface
// hal_LockFrameBuffer(front, &g_videoLockInfo). 0 ok (or already locked), 1 failed.
s32 __cdecl Video_LockSurface(void)
{
    if (g_videoSurfaceLocked != 0)
        return 0;
    if ((hal_LockFrameBuffer(0, &g_videoLockInfo) & 0xff) == 0)
        return 1;
    // The original stores only the low 16 bits of the two dimension words.
    *(u16 *)&g_videoLockedWidth = g_videoLockInfo.width;
    *(u16 *)&g_videoLockedHeight = g_videoLockInfo.height;
    g_videoSurfaceLocked = 1;
    return 0;
}
RE_HOOK(0x004E78F4, Video_LockSurface);

// @ 0x004e7948  Video_UnlockSurface
s32 __cdecl Video_UnlockSurface(void)
{
    if (g_videoSurfaceLocked != 0) {
        hal_UnlockFrameBuffer();
        g_videoSurfaceLocked = 0;
    }
    return 0;
}
RE_HOOK(0x004E7948, Video_UnlockSurface);

// @ 0x004e796d  Video_Init
// Creates the mutex and fills g_videoScreen (640x480) from the HAL frame-buffer pixel format.
s32 __cdecl Video_Init(s32 param)
{
    (void)param;
    g_videoMutex = CreateMutexA(0, FALSE, 0);
    if (Video_Lock("video_Initialize") != 0) {
        InsaneBitmap &scr = g_videoScreen;
        scr.width = kScreenWidth;
        scr.height = kScreenHeight;
        scr.bytesPerPixel = (g_videoLockInfo.bpp + 7) >> 3;
        scr.pitch = g_videoLockInfo.pitch;
        scr.bitsPerPixel = g_videoLockInfo.bpp;
        if (g_videoLockInfo.format != kHalTexformRgba && g_videoLockInfo.format != kHalTexformGray)
            Assert_Fail("lockInfo.format.flags == HAL_TEXFORM_RGBA || lockInfo.format.flags == HAL_TEXFORM_GRAY",
                        "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c", 0x2ae);
        g_videoColorCount = 0xfff;
        g_videoColorCount2 = 0xfff;
        scr.unk18 = 0;
        scr.unk1c = 0;
        scr.kind = 1; // direct colour
        scr.fmt24 = g_videoLockInfo.rBits;
        scr.fmt28 = g_videoLockInfo.gBits;
        scr.blueBits = g_videoLockInfo.bBits;
        scr.alphaBits = g_videoLockInfo.aBits;
        scr.redShift = g_videoLockInfo.rShift;
        scr.greenShift = g_videoLockInfo.gShift;
        scr.blueShift = g_videoLockInfo.bShift;
        scr.alphaShift = g_videoLockInfo.aShift;
        scr.redLoss = 8 - g_videoLockInfo.rBits;
        scr.greenLoss = 8 - g_videoLockInfo.gBits;
        scr.blueLoss = 8 - g_videoLockInfo.bBits;
        scr.alphaLoss = 8 - g_videoLockInfo.aBits;
        g_videoScreenValid = 1;
    }
    Video_Unlock("video_Initialize");
    Video_SetBrightness(0x80);
    g_videoCaps = Video_GetCaps();
    g_videoBlitDepth = 0;
    g_spriteSuppress = 0;
    return 0;
}
RE_HOOK(0x004E796D, Video_Init);

// @ 0x004e7b45  Video_FreeBuffer
void __cdecl Video_FreeBuffer(void)
{
    if (g_videoBuffer != 0)
        g_videoMemory->Free(g_videoBuffer, "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c", 0x346);
    g_videoBuffer = 0;
}
RE_HOOK(0x004E7B45, Video_FreeBuffer);

// @ 0x004e7b79  Video_GetSize   (VIDEO+0x00)
void __cdecl Video_GetSize(s32 *w, s32 *h)
{
    if (w != 0)
        *w = g_videoScreen.width;
    if (h != 0)
        *h = g_videoScreen.height;
}
RE_HOOK(0x004E7B79, Video_GetSize);

// @ 0x004e7b9f  Video_GetScreenBitmap   (VIDEO+0x04)
InsaneBitmap *__cdecl Video_GetScreenBitmap(void) { return &g_videoScreen; }
RE_HOOK(0x004E7B9F, Video_GetScreenBitmap);

// @ 0x004e7ba9  Video_Blit   (VIDEO+0x08)
void __cdecl Video_Blit(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *clip)
{
    Video_BlitLookup(bm, x, y, clip, 0);
}
RE_HOOK(0x004E7BA9, Video_Blit);

// @ 0x004e7bc8  Video_BlitLookup   (VIDEO+0x28)
// Clips to the screen and to `clip`, hides the sprites that overlap, copies bm to the frame buffer
// and puts the sprites back. Sprite handling is skipped while a sprite blit itself is running.
void __cdecl Video_BlitLookup(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *clip, const u8 *lookup)
{
    InsaneRect screen = {0, 0, g_videoScreen.width, g_videoScreen.height};
    InsaneRect area = {x, y, bm->width, bm->height};
    if (Rect_Intersect(&area, &area, &screen) != 0)
        return;
    if (clip != 0 && Rect_Intersect(&area, &area, clip) != 0)
        return;

    if (Video_Lock("vid_video_BlitLookup") != 0) {
        g_videoBlitDepth++;
        if (g_spriteSuppress == 0)
            Sprite_PreBlit(bm, x, y, &area);
        Video_CopyToScreen(bm, area.x, area.y, area.x - x, area.y - y, area.w, area.h, lookup);
        if (g_spriteSuppress == 0)
            Sprite_PostBlit(bm, x, y);
        g_videoBlitDepth--;
    }
    Video_Unlock("vid_video_BlitLookup");
}
RE_HOOK(0x004E7BC8, Video_BlitLookup);
