// crazyBastard "videoRogue": VIDEO=rogue (640x480 frame buffer through the HAL lock) and SPRITE=rogue.
// Original: D:\Scoundrel\Libs\crazyBastard\source\videoRogue\Pcvidi.c.
//
// Everything in Pcvidi.c is rewritten here: module plumbing, surface lock, sprite layer
// (004e5e00..004e758a), blits, grab, palette, brightness, gamma and the pixel copy routines.
// Sprite and blit argument lists come from the disassembly (Ghidra output for these has stack garbage).
#include <stdarg.h>
#include <windows.h>

#include "re/hook.h"
#include "Libs/insane/source/ANIMATE/video.h"

// ---- original callees ----
RE_FUNC(0x0056EF80, u32, __fastcall, hal_LockFrameBuffer, (u8 back, VideoLockInfo *info));
RE_FUNC(0x0056EFD0, u8, __cdecl, hal_UnlockFrameBuffer, (void));
RE_FUNC(0x0059DCF0, void, __cdecl, Assert_Fail, (const char *expr, const char *file, s32 line));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x0056EAD0, void, __stdcall, hal_SetGamma, (f32 gamma));
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x0052EE70, void, __cdecl, Bitmap_BlendBlit,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette, s16 alpha));
RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear, (InsaneBitmap *bm, u8 value));
RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, s32 n));
RE_FUNC(0x0052F520, s32, __cdecl, Bitmap_BuildPaletteLookup,
        (InsaneBitmap *src, InsaneBitmap *dst, void *lookup, u32 *palette));
RE_FUNC(0x0052F592, s32, __cdecl, Bitmap_ConvertPixels,
        (const u8 *src, InsaneBitmap *srcBm, s32 count, u32 *palette, u8 *dst, InsaneBitmap *dstBm,
         const void *lookup));
// 8-bit screen row copy (dead here: the screen is always direct colour, g_videoColorCount = 0xfff).
RE_FUNC(0x005307C0, void, __cdecl, Bitmap_CopyRows,
        (void *dst, void *src, s32 a, s32 b, s32 c, s32 d, s32 w, s32 h, s32 dstPitch, s32 srcPitch));

// ---- globals (touched by the EXE too: by address) ----
RE_VAR(0x00609A40, LecModule, g_videoModule);
RE_VAR(0x00609A50, VideoVtbl, g_videoVtbl);
RE_VAR(0x00609A80, SpriteVtbl, g_spriteVtbl);
#define g_videoConfigParam    RE_GLOBAL(0x00609A9C, s32)
#define g_videoCaps           RE_GLOBAL(0x00609AA0, s32)
RE_VAR(0x00657B60, VideoLockInfo, g_videoLockInfo);
RE_VAR_DEF(0x00657B60, 0x1c, VideoLockInfo, g_videoLockInfo);
#define g_videoLockedWidth    RE_GLOBAL(0x00657B7C, s32)
#define g_videoLockedHeight   RE_GLOBAL(0x00657C88, s32)
RE_VAR(0x00657B80, LecShareHost *, g_videoHost);
RE_VAR_DEF(0x00657B80, 0x4, LecShareHost *, g_videoHost);
RE_VAR(0x00657CB0, void *, g_videoHostParam);
RE_VAR_DEF(0x00657CB0, 0x4, void *, g_videoHostParam);
RE_VAR(0x00657CB4, HANDLE, g_videoMutex);
RE_VAR_DEF(0x00657CB4, 0x4, HANDLE, g_videoMutex);
#define g_videoSurfaceLocked  RE_GLOBAL(0x00657CB8, s32)
#define g_videoLockDepth      RE_GLOBAL(0x00657CC4, s32)
typedef struct ShellTileRef ShellTileRef;
RE_VAR(0x00703540, ShellTileRef *, g_ShellTiles);
RE_VAR_DEF(0x00703540, 0x4, ShellTileRef *, g_ShellTiles);
RE_VAR(0x00708160, MemoryVtbl *, g_videoMemory);
RE_VAR_DEF(0x00708160, 0x4, MemoryVtbl *, g_videoMemory);
RE_VAR(0x00708164, TimerVtbl *, g_videoTimer);
RE_VAR_DEF(0x00708164, 0x4, TimerVtbl *, g_videoTimer);
RE_VAR(0x00708580, InsaneBitmap, g_videoScreen);
RE_VAR_DEF(0x00708580, 0x54, InsaneBitmap, g_videoScreen);
#define g_videoScreenValid    RE_GLOBAL(0x007085D4, s32)
#define g_videoBlitDepth      RE_GLOBAL(0x007085D8, s32)
#define g_spriteSuppress      RE_GLOBAL(0x007085DC, s32)
#define g_videoColorCount     RE_GLOBAL(0x007085E0, s32)
#define g_videoColorCount2    RE_GLOBAL(0x007085E4, s32)
RE_VAR(0x007085E8, BitmapVtbl *, g_videoBitmapApi);
RE_VAR_DEF(0x007085E8, 0x4, BitmapVtbl *, g_videoBitmapApi);
RE_VAR(0x00653BE0, VidSprite[10], g_sprites);
RE_VAR_DEF(0x00653BE0, 0x2b70, VidSprite[10], g_sprites);
#define g_spriteUpdatePending RE_GLOBAL(0x00656750, s32)
#define g_spriteTimerId       RE_GLOBAL(0x00656754, s32)
#define g_spriteTimerRefs     RE_GLOBAL(0x00656758, s32)
#define g_videoPalette        RE_ARRAY(0x00708180, u32)
#define g_videoBrightness     RE_GLOBAL(0x00609AA4, s32)
#define g_videoBrightnessRamp RE_ARRAY(0x00657B88, u8)
#define g_videoUseBuffer      RE_GLOBAL(0x00657CBC, u8)

enum { kScreenWidth = 640, kScreenHeight = 480, kHalTexformRgba = 4, kHalTexformGray = 8 };

u8 __cdecl Video_Lock(const char *who);
void __cdecl Video_Unlock(const char *who);
s32 __cdecl Video_LockSurface(void);
s32 __cdecl Video_UnlockSurface(void);
s32 __cdecl Video_Init(s32 param);
void __cdecl Video_FreeBuffer(void);
void __cdecl Video_BlitLookup(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *clip, const u8 *lookup);
s32 __cdecl Sprite_StartTimer(void);
void __cdecl Sprite_StopTimer(void);
void __cdecl Sprite_PreBlit(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *area);
void __cdecl Sprite_PostBlit(InsaneBitmap *bm, s32 x, s32 y);
void __cdecl Sprite_FixGrab(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *area);
void __cdecl Sprite_UpdateAll(void);
void __cdecl Sprite_TimerProc(s32 timerId, void *user);
void __cdecl Video_SetBrightness(s32 level);
s32 __cdecl Video_GetCaps(void);
void __cdecl Video_PaletteShow(const u32 *pal);
void __cdecl Video_PaletteShowRange(const u32 *pal, s32 first, s32 count);
s32 __cdecl Video_PaletteApply(const u32 *pal, s32 first, s32 count);
void __cdecl Video_CopyToScreen(InsaneBitmap *bm, s32 screenX, s32 screenY, s32 srcX, s32 srcY, s32 w,
                                s32 h, const u8 *lookup);
void __cdecl Video_CopyFromScreen(InsaneBitmap *bm, s32 dstX, s32 dstY, s32 screenX, s32 screenY, s32 w,
                                  s32 h);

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
    va_list ap;   // (tag, value) pairs; the original walks the stack from &tag
    va_start(ap, tag);
    while (tag != 0) {
        if (tag != 1) {
            va_end(ap);
            return -1;
        }
        g_videoConfigParam = va_arg(ap, s32);
        tag = va_arg(ap, s32);
    }
    va_end(ap);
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

#ifdef RE_EDITOR
// main/GameLoop.c GameLoop_Editor: the mode change under the video mutex, without the frame buffer lock of Video_Lock
void Video_EditorHold(void)
{
    if (g_videoMutex)
        WaitForSingleObject(g_videoMutex, INFINITE);
}

void Video_EditorRelease(void)
{
    if (g_videoMutex)
        ReleaseMutex(g_videoMutex);
}
#endif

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
#ifdef RE_ENHANCEMENTS
    g_videoScreen.pitch = g_videoLockInfo.pitch;   // the menu surface changes with the resolution (menu_scale.c)
#endif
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
        InsaneBitmap * scr = &g_videoScreen;
        (*scr).width = kScreenWidth;
        (*scr).height = kScreenHeight;
        (*scr).bytesPerPixel = (g_videoLockInfo.bpp + 7) >> 3;
        (*scr).pitch = g_videoLockInfo.pitch;
        (*scr).bitsPerPixel = g_videoLockInfo.bpp;
        if (g_videoLockInfo.format != kHalTexformRgba && g_videoLockInfo.format != kHalTexformGray)
            Assert_Fail("lockInfo.format.flags == HAL_TEXFORM_RGBA || lockInfo.format.flags == HAL_TEXFORM_GRAY",
                        "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c", 0x2ae);
        g_videoColorCount = 0xfff;
        g_videoColorCount2 = 0xfff;
        (*scr).unk18 = 0;
        (*scr).unk1c = 0;
        (*scr).kind = 1; // direct colour
        (*scr).fmt24 = g_videoLockInfo.rBits;
        (*scr).fmt28 = g_videoLockInfo.gBits;
        (*scr).blueBits = g_videoLockInfo.bBits;
        (*scr).alphaBits = g_videoLockInfo.aBits;
        (*scr).redShift = g_videoLockInfo.rShift;
        (*scr).greenShift = g_videoLockInfo.gShift;
        (*scr).blueShift = g_videoLockInfo.bShift;
        (*scr).alphaShift = g_videoLockInfo.aShift;
        (*scr).redLoss = 8 - g_videoLockInfo.rBits;
        (*scr).greenLoss = 8 - g_videoLockInfo.gBits;
        (*scr).blueLoss = 8 - g_videoLockInfo.bBits;
        (*scr).alphaLoss = 8 - g_videoLockInfo.aBits;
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
    if (g_ShellTiles != 0)
        g_videoMemory->Free(g_ShellTiles, "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c", 0x346);
    g_ShellTiles = 0;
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


// ---------------------------------------------------------------------------------------------
// Sprite layer: software overlay sprites (mouse pointer) drawn on top of the VIDEO screen.
// Each slot keeps its image, a composite buffer and the screen pixels saved under the sprite.
// ---------------------------------------------------------------------------------------------

static const char kPcvidiSrc[] = "D:\\Scoundrel\\Libs\\crazyBastard\\source\\videoRogue\\Pcvidi.c";
enum { kSpriteTimerBusy = 0xf89, kSpriteTimerIdle = 0x9b5c, kSpriteTimerStart = 0x4dae };

static InsaneRect *DrawnRect(VidSprite *sp) { return (InsaneRect *)&sp->drawnX; }
static InsaneRect *ImageRect(VidSprite *sp) { return (InsaneRect *)&sp->x; }
static InsaneRect *ClipRect(VidSprite *sp) { return (InsaneRect *)&sp->clipX; }

// @ 0x004e5e00  Sprite_Create   (SPRITE+0x00)
// Takes the first free slot of 10. The image bitmap is 32-bit ARGB (type 12) when the screen is
// direct colour, else screen format. 0 ok (*id = slot + 1), -0x65 no memory, -1 no free slot.
s32 __cdecl Sprite_Create(s32 *id, s32 w, s32 h, s32 flags)
{
    InsaneBitmap *screen = (InsaneBitmap *)g_videoVtbl.GetScreenBitmap();
    for (s32 i = 0; i < VID_SPRITE_COUNT; i++) {
        VidSprite *sp = &g_sprites[i];
        if (sp->image != 0)
            continue;
        if (g_videoBitmapApi->Create((InsaneBitmap **)&sp->image, w, h, screen->kind != 0 ? 12 : -1) == 0) {
            if (g_videoBitmapApi->Create((InsaneBitmap **)&sp->composite, w, h, -1) == 0) {
                if (g_videoBitmapApi->Create((InsaneBitmap **)&sp->saveUnder, w, h, -1) == 0) {
                    sp->drawn = 0;
                    sp->visible = 0;
                    sp->dirty = 0;
                    sp->busy = 0;
                    sp->flags = flags;
                    sp->x = 0;
                    sp->y = 0;
                    sp->w = 1;
                    sp->h = 1;
                    sp->newX = 0;
                    sp->newY = 0;
                    *id = i + 1;
                    return 0;
                }
                g_videoBitmapApi->Free((InsaneBitmap **)&sp->composite);
            }
            g_videoBitmapApi->Free((InsaneBitmap **)&sp->image);
        }
        return -0x65;
    }
    return -1;
}
RE_HOOK(0x004E5E00, Sprite_Create);

// @ 0x004e5ffd  Sprite_Destroy   (SPRITE+0x04)
// Restores the screen under a drawn sprite (unless a blit is running), frees the bitmaps, *id = 0.
void __cdecl Sprite_Destroy(s32 *id)
{
    if (*id != 0) {
        VidSprite *sp = &g_sprites[*id - 1];
        if (g_videoBlitDepth == 0) {
            g_videoBlitDepth++;
            g_spriteSuppress = 1;
            if (sp->drawn != 0)
                g_videoVtbl.Blit(sp->saveUnder, sp->drawnX, sp->drawnY, (s32 *)DrawnRect(sp));
            g_spriteSuppress = 0;
            g_videoBlitDepth--;
        }
        g_videoBitmapApi->Free((InsaneBitmap **)&sp->image);
        g_videoBitmapApi->Free((InsaneBitmap **)&sp->composite);
        g_videoBitmapApi->Free((InsaneBitmap **)&sp->saveUnder);
    }
    *id = 0;
}
RE_HOOK(0x004E5FFD, Sprite_Destroy);

// @ 0x004e6128  Sprite_TrimTransparent: see SpriteTrim.c (kept apart from the Win32 code so it can be tested alone)

// @ 0x004e636d  Sprite_SetImage   (SPRITE+0x08)
// Copies `image` (or the rect `rect` of it) and its palette into the slot. An image without a palette
// takes the VIDEO palette with index 0xff made transparent.
void __cdecl Sprite_SetImage(s32 id, InsaneBitmap *image, InsaneRect *rect)
{
    VidSprite *sp = &g_sprites[id - 1];
    sp->busy++;
    if (image->kind == 0 && image->fmt24 != 0) {
        Mem_Copy(sp->palette, (void *)(uintptr_t)image->fmt24, 0x400);
    } else {
        Mem_Copy(sp->palette, g_videoVtbl.GetPalette(), 0x400);
        for (s32 i = 0; i < 0x100; i++)
            sp->palette[i] = (sp->palette[i] & 0xffffff) | (i != 0xff ? 0xff000000u : 0u);
    }
    Bitmap_Clear((InsaneBitmap *)sp->image, image->kind == 0 ? 0xff : 0);
    if (rect == 0) {
        Bitmap_Blit((InsaneBitmap *)sp->image, 0, 0, 0, image, sp->palette);
        sp->w = image->width;
        sp->h = image->height;
    } else {
        InsaneRect clip = {0, 0, rect->w, rect->h};
        Bitmap_Blit((InsaneBitmap *)sp->image, &clip, -rect->x, -rect->y, image, sp->palette);
        sp->w = rect->w;
        sp->h = rect->h;
    }
    sp->busy--;
    sp->dirty++;
    g_spriteUpdatePending = 1;
}
RE_HOOK(0x004E636D, Sprite_SetImage);

// @ 0x004e6615  Sprite_GetImage   (SPRITE+0x0c)
InsaneBitmap *__cdecl Sprite_GetImage(s32 id) { return (InsaneBitmap *)g_sprites[id - 1].image; }
RE_HOOK(0x004E6615, Sprite_GetImage);

// @ 0x004e662c  Sprite_Show   (SPRITE+0x10)
void __cdecl Sprite_Show(s32 id)
{
    g_sprites[id - 1].visible = 1;
    g_spriteUpdatePending = 1;
    g_videoTimer->SetPeriod(g_spriteTimerId, kSpriteTimerBusy);
}
RE_HOOK(0x004E662C, Sprite_Show);

// @ 0x004e6669  Sprite_Hide   (SPRITE+0x14)
void __cdecl Sprite_Hide(s32 id)
{
    g_sprites[id - 1].visible = 0;
    g_spriteUpdatePending = 1;
    g_videoTimer->SetPeriod(g_spriteTimerId, kSpriteTimerBusy);
}
RE_HOOK(0x004E6669, Sprite_Hide);

// @ 0x004e66a6  Sprite_Move   (SPRITE+0x18): stores the target position, Sprite_UpdateAll applies it
void __cdecl Sprite_Move(s32 id, s32 x, s32 y, s32 flags)
{
    VidSprite *sp = &g_sprites[id - 1];
    if (sp->x == x && sp->y == y)
        return;
    sp->busy++;
    sp->newX = x;
    sp->newY = y;
    sp->flags = flags;
    sp->busy--;
    sp->dirty++;
    g_spriteUpdatePending = 1;
    g_videoTimer->SetPeriod(g_spriteTimerId, kSpriteTimerBusy);
}
RE_HOOK(0x004E66A6, Sprite_Move);

// @ 0x004e67b3  Sprite_StartTimer
// Ref-counted. The first call adds the sprite timer (Sprite_TimerProc, flags 2) and starts it at
// 0x4dae ticks (one 16 ms tick). 0 ok, -1 when no timer is free (the count stays incremented).
s32 __cdecl Sprite_StartTimer(void)
{
    if (g_spriteTimerRefs++ != 0)
        return 0;
    g_spriteTimerId = g_videoTimer->Add((TimerCallback)Sprite_TimerProc, kSpriteTimerIdle, 2, 0);
    if (g_spriteTimerId == 0)
        return -1;
    g_videoTimer->SetPeriod(g_spriteTimerId, kSpriteTimerStart);
    return 0;
}
RE_HOOK(0x004E67B3, Sprite_StartTimer);

// @ 0x004e681b  Sprite_StopTimer
void __cdecl Sprite_StopTimer(void)
{
    g_spriteTimerRefs--;
    if (g_spriteTimerRefs == 0 && g_spriteTimerId != 0)
        g_videoTimer->Remove(g_spriteTimerId);
}
RE_HOOK(0x004E681B, Sprite_StopTimer);

// @ 0x004e6854  Sprite_UpdateAll
// Applies pending sprite changes. For each slot (not being modified): hide = put the saved pixels
// back; show = grab the background, compose image over it and blit; move/change = restore the old
// area (with the new image over the overlap), grab the new background, compose and blit.
void __cdecl Sprite_UpdateAll(void)
{
    g_spriteUpdatePending = 0;
    g_spriteSuppress = 1;
    for (s32 i = 0; i < VID_SPRITE_COUNT; i++) {
        VidSprite *sp = &g_sprites[i];
        if (sp->image == 0 || sp->busy != 0)
            continue;
        sp->x = sp->newX;
        sp->y = sp->newY;
        InsaneBitmap *image = (InsaneBitmap *)sp->image;
        InsaneBitmap *composite = (InsaneBitmap *)sp->composite;
        InsaneBitmap *saveUnder = (InsaneBitmap *)sp->saveUnder;

        if (sp->drawn != 0 && sp->visible == 0) {
            // hide
            g_videoVtbl.Blit(saveUnder, sp->drawnX, sp->drawnY, (s32 *)DrawnRect(sp));
            sp->drawn = 0;
            sp->dirty = 0;
        } else if (sp->drawn == 0 && sp->visible != 0) {
            // show
            g_videoVtbl.Grab(saveUnder, sp->x, sp->y, (s32 *)ImageRect(sp));
            *DrawnRect(sp) = *ImageRect(sp);
            sp->x = 0; // (original quirk: the position is cleared; the rect now starts at 0,0)
            sp->y = 0;
            Bitmap_Blit(composite, ImageRect(sp), 0, 0, saveUnder, 0);
            Bitmap_BlendBlit(composite, ImageRect(sp), 0, 0, image, sp->palette, 0xff);
            g_videoVtbl.Blit(composite, sp->drawnX, sp->drawnY, (s32 *)DrawnRect(sp));
            sp->drawn = 1;
        } else if (sp->dirty != 0 && sp->drawn != 0) {
            // moved or changed
            sp->dirty = 0;
            InsaneRect overlap;
            bool overlaps = Rect_Intersect(&overlap, DrawnRect(sp), ImageRect(sp)) == 0;
            if (overlaps) {
                overlap.x -= sp->drawnX;
                overlap.y -= sp->drawnY;
                Bitmap_Blit(composite, &overlap, 0, 0, saveUnder, 0);
                Bitmap_BlendBlit(saveUnder, &overlap, sp->x - sp->drawnX, sp->y - sp->drawnY, image,
                                 sp->palette, 0xff);
                overlap.x += sp->drawnX;
                overlap.y += sp->drawnY;
            }
            g_videoVtbl.Blit(saveUnder, sp->drawnX, sp->drawnY, (s32 *)DrawnRect(sp));
            g_videoVtbl.Grab(saveUnder, sp->x, sp->y, (s32 *)ImageRect(sp));
            if (overlaps) {
                overlap.x -= sp->x;
                overlap.y -= sp->y;
                Bitmap_Blit(saveUnder, &overlap, sp->drawnX - sp->x, sp->drawnY - sp->y, composite, 0);
            }
            *DrawnRect(sp) = *ImageRect(sp);
            Bitmap_Blit(composite, 0, 0, 0, saveUnder, 0);
            Bitmap_BlendBlit(composite, 0, 0, 0, image, sp->palette, 0xff);
            g_videoVtbl.Blit(composite, sp->x, sp->y, (s32 *)ImageRect(sp));
            sp->drawn = 1;
        }
    }
    g_spriteSuppress = 0;
}
RE_HOOK(0x004E6854, Sprite_UpdateAll);

// @ 0x004e6f13  Sprite_TimerProc
// If an update is pending: while a blit runs, retry at 0xf89 ticks; else update under the video lock
// (not while the "use buffer" mode is on). Re-arms at 0x9b5c ticks.
void __cdecl Sprite_TimerProc(s32 timerId, void *user)
{
    (void)timerId;
    (void)user;
    if (g_spriteUpdatePending != 0) {
        if (g_videoBlitDepth != 0) {
            g_videoTimer->SetPeriod(g_spriteTimerId, kSpriteTimerBusy);
            return;
        }
        if (g_videoUseBuffer == 0) {
            Video_Lock("vid_sprite_handler");
            Sprite_UpdateAll();
            Video_Unlock("vid_sprite_handler");
        }
    }
    g_videoTimer->SetPeriod(g_spriteTimerId, kSpriteTimerIdle);
}
RE_HOOK(0x004E6F13, Sprite_TimerProc);

// @ 0x004e6f87  Sprite_PreBlit
// Called before a VIDEO blit of `bm` at (x, y) covering `area`. Indexed bitmap on a direct-colour
// screen: put the saved pixels back under every overlapped sprite. Otherwise: draw the sprites into
// the source bitmap (restoring the background first) so the blit shows them in place.
void __cdecl Sprite_PreBlit(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *area)
{
    if (bm->kind == 0 && g_videoScreen.kind != 0) {
        for (s32 i = 0; i < VID_SPRITE_COUNT; i++) {
            VidSprite *sp = &g_sprites[i];
            if (sp->image == 0 || sp->drawn == 0)
                continue;
            if (Rect_Intersect(ClipRect(sp), DrawnRect(sp), area) == 0) {
                g_spriteSuppress++;
                g_videoVtbl.Blit((InsaneBitmap *)sp->saveUnder, sp->drawnX, sp->drawnY, (s32 *)DrawnRect(sp));
                g_spriteSuppress--;
            } else {
                sp->clipW = 0;
            }
        }
        return;
    }
    for (s32 i = 0; i < VID_SPRITE_COUNT; i++) {
        VidSprite *sp = &g_sprites[i];
        if (sp->image == 0 || sp->drawn == 0)
            continue;
        if (Rect_Intersect(ClipRect(sp), DrawnRect(sp), area) == 0) {
            sp->clipX -= sp->drawnX;
            sp->clipY -= sp->drawnY;
            Bitmap_Blit((InsaneBitmap *)sp->saveUnder, ClipRect(sp), x - sp->drawnX, y - sp->drawnY, bm, 0);
            sp->clipX += sp->drawnX;
            sp->clipY += sp->drawnY;
            sp->clipX -= x;
            sp->clipY -= y;
            Bitmap_BlendBlit(bm, ClipRect(sp), sp->drawnX - x, sp->drawnY - y, (InsaneBitmap *)sp->image,
                             sp->palette, 0xff);
        } else {
            sp->clipW = 0;
        }
    }
}
RE_HOOK(0x004E6F87, Sprite_PreBlit);

// @ 0x004e72e8  Sprite_PostBlit
// After the blit: indexed bitmap on a direct screen: re-grab the background under the restored
// sprites and mark them dirty (an update is queued). Otherwise copy the saved pixels back into bm
// and run a pending update.
void __cdecl Sprite_PostBlit(InsaneBitmap *bm, s32 x, s32 y)
{
    if (bm->kind == 0 && g_videoScreen.kind != 0) {
        for (s32 i = VID_SPRITE_COUNT - 1; i >= 0; i--) {
            VidSprite *sp = &g_sprites[i];
            if (sp->image == 0 || sp->drawn == 0 || sp->clipW == 0)
                continue;
            g_spriteSuppress++;
            g_videoVtbl.Grab((InsaneBitmap *)sp->saveUnder, sp->drawnX, sp->drawnY, (s32 *)DrawnRect(sp));
            g_spriteSuppress--;
            sp->dirty++;
            g_spriteUpdatePending = 1;
        }
        return;
    }
    for (s32 i = VID_SPRITE_COUNT - 1; i >= 0; i--) {
        VidSprite *sp = &g_sprites[i];
        if (sp->image == 0 || sp->drawn == 0 || sp->clipW == 0)
            continue;
        Bitmap_Blit(bm, ClipRect(sp), sp->drawnX - x, sp->drawnY - y, (InsaneBitmap *)sp->saveUnder, 0);
    }
    if (g_spriteUpdatePending != 0)
        Sprite_UpdateAll();
}
RE_HOOK(0x004E72E8, Sprite_PostBlit);

// @ 0x004e74b9  Sprite_FixGrab
// After a VIDEO Grab: paste each drawn sprite's saved background into bm so grabs do not contain sprites.
void __cdecl Sprite_FixGrab(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *area)
{
    for (s32 i = 0; i < VID_SPRITE_COUNT; i++) {
        VidSprite *sp = &g_sprites[i];
        if (sp->image == 0 || sp->drawn == 0)
            continue;
        InsaneRect r;
        if (Rect_Intersect(&r, DrawnRect(sp), area) == 0) {
            r.x -= x;
            r.y -= y;
            Bitmap_Blit(bm, &r, sp->drawnX - x, sp->drawnY - y, (InsaneBitmap *)sp->saveUnder, 0);
        }
    }
}
RE_HOOK(0x004E74B9, Sprite_FixGrab);

// @ 0x004e758a  Sprite_ClearAll
void __cdecl Sprite_ClearAll(void)
{
    for (s32 i = 0; i < VID_SPRITE_COUNT; i++) {
        VidSprite *sp = &g_sprites[i];
        if (sp->image != 0)
            Bitmap_Clear((InsaneBitmap *)sp->image, 0);
        if (sp->composite != 0)
            Bitmap_Clear((InsaneBitmap *)sp->composite, 0);
        if (sp->saveUnder != 0)
            Bitmap_Clear((InsaneBitmap *)sp->saveUnder, 0);
    }
}
RE_HOOK(0x004E758A, Sprite_ClearAll);

// ---------------------------------------------------------------------------------------------
// Grab, palette, brightness, gamma, pixel copies
// ---------------------------------------------------------------------------------------------

// @ 0x004e7cfe  Video_Grab   (VIDEO+0x0c): frame buffer -> bm at (x, y), clipped
void __cdecl Video_Grab(InsaneBitmap *bm, s32 x, s32 y, InsaneRect *clip)
{
    InsaneRect screen = {0, 0, g_videoScreen.width, g_videoScreen.height};
    InsaneRect area = {x, y, bm->width, bm->height};
    if (Rect_Intersect(&area, &area, &screen) != 0)
        return;
    if (clip != 0 && Rect_Intersect(&area, &area, clip) != 0)
        return;
    if (Video_Lock("vid_video_Grab") != 0) {
        g_videoBlitDepth++;
        Video_CopyFromScreen(bm, area.x - x, area.y - y, area.x, area.y, area.w, area.h);
        if (g_spriteSuppress == 0)
            Sprite_FixGrab(bm, x, y, &area);
        g_videoBlitDepth--;
    }
    Video_Unlock("vid_video_Grab");
}
RE_HOOK(0x004E7CFE, Video_Grab);

// @ 0x004e7e11  Video_PaletteShow   (VIDEO+0x10)
void __cdecl Video_PaletteShow(const u32 *pal) { Video_PaletteShowRange(pal, 0, 0x100); }
RE_HOOK(0x004E7E11, Video_PaletteShow);

// @ 0x004e7e29  Video_PaletteShowRange   (VIDEO+0x14)
// Copies pal[0..count) into g_videoPalette[first..) forcing alpha 0xff (entry 0 alpha 0). pal == 0
// re-applies the current palette.
void __cdecl Video_PaletteShowRange(const u32 *pal, s32 first, s32 count)
{
    if (first < 0 || first + count > 0x100) {
        Insane_ErrorPrintf("%s, %d:  vid_PaletteShowRange() index out of range.", kPcvidiSrc, 0x40c);
        return;
    }
    if (pal == 0) {
        pal = g_videoPalette;
    } else {
        for (s32 i = 0; i < count; i++)
            g_videoPalette[i + first] = (pal[i] & 0xffffff) | 0xff000000u;
        g_videoPalette[0] &= 0xffffff;
    }
    Video_PaletteApply(pal, first, count);
}
RE_HOOK(0x004E7E29, Video_PaletteShowRange);

// @ 0x004e7f0b  Video_PaletteApply: empty (no hardware palette); returns 0
s32 __cdecl Video_PaletteApply(const u32 *pal, s32 first, s32 count)
{
    (void)pal;
    (void)first;
    (void)count;
    return 0;
}
RE_HOOK(0x004E7F0B, Video_PaletteApply);

// @ 0x004e7f12  Video_PaletteFill   (VIDEO+0x18)
// Quirk kept: fills a local table and hands it to the (empty) Video_PaletteApply, so g_videoPalette
// is not changed. The colour keeps its alpha only for entry 0.
void __cdecl Video_PaletteFill(u32 color, s32 first, s32 count)
{
    u32 table[256];
    s32 firstSaved = first, countSaved = count;
    while (count-- != 0) {
        table[first] = color;
        color = (color & 0xffffff) | (first != 0 ? 0xff000000u : 0u);
        first++;
    }
    Video_PaletteApply(table, firstSaved, countSaved);
}
RE_HOOK(0x004E7F12, Video_PaletteFill);

// @ 0x004e7f87  Video_GetPalette   (VIDEO+0x1c)
u32 *__cdecl Video_GetPalette(void) { return g_videoPalette; }
RE_HOOK(0x004E7F87, Video_GetPalette);

// @ 0x004e7f91  Video_SetBrightness   (VIDEO+0x20)
// Builds the ramp: level <= 0x80 scales down (i * level / 128), above it a curve towards 255.
void __cdecl Video_SetBrightness(s32 level)
{
    g_videoBrightness = level;
    if (level > 0x80) {
        for (s32 i = 0; i < 0x100; i++)
            g_videoBrightnessRamp[i] = (u8)((level * 0xff * i) / ((level - 0x80) * i + 0x7f80));
    } else {
        for (s32 i = 0; i < 0x100; i++)
            g_videoBrightnessRamp[i] = (u8)((i * level) >> 7);
    }
    Video_PaletteShow(0);
}
RE_HOOK(0x004E7F91, Video_SetBrightness);

// @ 0x004e802f  Video_GetBrightness   (VIDEO+0x24)
s32 __cdecl Video_GetBrightness(void) { return g_videoBrightness; }
RE_HOOK(0x004E802F, Video_GetBrightness);

// @ 0x004e8039  Video_GetCaps
s32 __cdecl Video_GetCaps(void) { return 1; }
RE_HOOK(0x004E8039, Video_GetCaps);

// @ 0x004e8043  Video_CopyToScreen: rows of bm (srcX, srcY) -> frame buffer (screenX, screenY).
// Skipped while "use buffer" mode is 1. An indexed bm without a lookup gets one built from the palette.
void __cdecl Video_CopyToScreen(InsaneBitmap *bm, s32 screenX, s32 screenY, s32 srcX, s32 srcY, s32 w,
                                s32 h, const u8 *lookup)
{
    u8 table[1024];
    if (g_videoUseBuffer == 1)
        return;
    if (g_videoColorCount < 0x100) {
        if (bm->bytesPerPixel == 1)
            Bitmap_CopyRows(g_videoLockInfo.pixels, bm->bits, screenX, screenY, srcX, srcY, w, h,
                            g_videoScreen.width, bm->pitch);
        return;
    }
    u8 *src = bm->bits + bm->pitch * srcY + srcX * bm->bytesPerPixel;
    s32 dstOffset = screenY * g_videoScreen.pitch + screenX * g_videoScreen.bytesPerPixel;
    if (lookup == 0 && bm->bytesPerPixel == 1) {
        Bitmap_BuildPaletteLookup(bm, &g_videoScreen, table, g_videoPalette);
        lookup = table;
    }
    while (h-- != 0) {
        if (Bitmap_ConvertPixels(src, bm, w, g_videoPalette, (u8 *)g_videoLockInfo.pixels + dstOffset,
                                 &g_videoScreen, lookup) != 0)
            return;
        src += bm->pitch;
        dstOffset += g_videoScreen.pitch;
    }
}
RE_HOOK(0x004E8043, Video_CopyToScreen);

// @ 0x004e8198  Video_CopyFromScreen: frame buffer rows -> bm at (dstX, dstY)
void __cdecl Video_CopyFromScreen(InsaneBitmap *bm, s32 dstX, s32 dstY, s32 screenX, s32 screenY, s32 w,
                                  s32 h)
{
    u8 table[1024];
    const u8 *lookup = 0;
    if (g_videoColorCount < 0x100) {
        if (bm->bytesPerPixel == 1)
            Bitmap_CopyRows(bm->bits, g_videoLockInfo.pixels, dstX, dstY, screenX, screenY, w, h,
                            bm->pitch, g_videoLockInfo.width);
        return;
    }
    u8 *dst = bm->bits + bm->pitch * dstY + dstX * bm->bytesPerPixel;
    s32 srcOffset = screenY * g_videoScreen.pitch + screenX * g_videoScreen.bytesPerPixel;
    if (g_videoScreen.bytesPerPixel == 1) {
        Bitmap_BuildPaletteLookup(&g_videoScreen, bm, table, g_videoPalette);
        lookup = table;
    }
    while (h-- != 0) {
        Bitmap_ConvertPixels((u8 *)g_videoLockInfo.pixels + srcOffset, &g_videoScreen, w, g_videoPalette,
                             dst, bm, lookup);
        dst += bm->pitch;
        srcOffset += g_videoScreen.pitch;
    }
}
RE_HOOK(0x004E8198, Video_CopyFromScreen);

// @ 0x004e82e2  Video_SetGamma: HAL gamma = tenths / 10
void __cdecl Video_SetGamma(s32 tenths)
{
    if (Video_Lock("video_SetGamma") != 0)
        hal_SetGamma((f32)tenths / 10.0f);
    Video_Unlock("video_SetGamma");
}
RE_HOOK(0x004E82E2, Video_SetGamma);

// @ 0x004e831c  Video_SetUseBuffer: while on, blits and sprite updates are suppressed
void __cdecl Video_SetUseBuffer(u8 on)
{
    if (Video_Lock("video_useBuffer") != 0)
        g_videoUseBuffer = on;
    Video_Unlock("video_useBuffer");
}
RE_HOOK(0x004E831C, Video_SetUseBuffer);

RE_VAR_DATA(0x00609A40, 0x10, LecModule, g_videoModule,
{
    (void*)Video_Register, (void*)Video_Unregister, (void*)Video_Startup, (void*)Video_Shutdown,
});

RE_VAR_DATA(0x00609A50, 0x2c, VideoVtbl, g_videoVtbl,
{
    (void*)Video_GetSize, (void*)Video_GetScreenBitmap, (void*)Video_Blit, (void*)Video_Grab,
    (void*)Video_PaletteShow, (void*)Video_PaletteShowRange, (void*)Video_PaletteFill, (void*)Video_GetPalette,
    (void*)Video_SetBrightness, (void*)Video_GetBrightness, (void*)Video_BlitLookup,
});

RE_VAR_DATA(0x00609A80, 0x1c, SpriteVtbl, g_spriteVtbl,
{
    (void*)Sprite_Create, (void*)Sprite_Destroy, (void*)Sprite_SetImage, (void*)Sprite_GetImage, (void*)Sprite_Show,
    (void*)Sprite_Hide, (void*)Sprite_Move,
});
