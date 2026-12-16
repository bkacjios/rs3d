// HAL debug text overlay (hal/hal.c, 0x0056f2d0 and 0x0056f650): the font loader and the display list emitter that
// draws the characters queued by hal_DebugPutChar / hal_DebugPrint (hal.c) as 8x7 pixel textured quads.
#include <string.h>
#include "re/hook.h"
#include "renderer/hal.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00586B90, int, __stdcall, gsys_RegisterResource, (const char* name));
RE_FUNC(0x00586D40, u8, __stdcall, gsys_UnregisterResource, (int group));
RE_FUNC(0x00586E60, int, __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, int group, const char* name, u16 flags));
RE_FUNC(0x005872D0, u8, __stdcall, gsys_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x005873F0, u32, __stdcall, gsys_GetResourceLength, (int group, const char* name));
RE_FUNC(0x00587500, u8, __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x00569E70, HalDLBlock*, __cdecl, hal_DLAllocBlock, (void));
RE_FUNC(0x0056A330, u8*, __fastcall, hal_EmitRenderMode, (u8* dl, u32 objFlags, HalView* view));
RE_FUNC(0x0057C4E0, u8*, __fastcall, d3d_EmitTextureOps, (u8* dl, u16 mat, u8 flags));
RE_FUNC(0x0057C590, u8*, __fastcall, d3d_EmitOpaqueOps, (u8* dl, u32 objFlags, u16 mat, u8 flags));

#define g_halDebugChars        RE_ARRAY(0x0073A7A0, HalDebugChar)   // [0x800]
#define g_halDebugCharCount    RE_GLOBAL(0x0073D7A0, s16)
#define g_halDebugFontMaterial RE_GLOBAL(0x0073D7A2, u16)
#define g_halDebugEnable       RE_GLOBAL(0x0073D7A4, u8)
#define g_halDebugCursorX      RE_GLOBAL(0x0073D7A6, u16)
#define g_halDebugCursorY      RE_GLOBAL(0x0073D7A8, u16)
#define g_halDebugFontW        RE_GLOBAL(0x0073D7AA, u16)           // font texture size
#define g_halDebugFontH        RE_GLOBAL(0x0073D7AC, u16)
#define g_halDLEnd             RE_GLOBAL(0x007ACE80, u8*)
#define g_halFogStart          RE_GLOBAL(0x00743164, f32)

static const char kDebugCharset[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-=()!\"$%&/:.,#\\_;<>";   // at 0063b19c

// 0056f650 (ecx thread id): load the "dbg_font" image from the "dbg_data" resource group, create its material and
// turn the overlay on with the cursor at (16, 16). The image is: +0 kind byte, +4 width, +6 height, +0xc palette,
// +0x3c texels. Leaves the overlay off if the resource group is missing.
void __fastcall hal_DebugFontInit(u32 thread)
{
    g_halDebugEnable = 0;
    g_halDebugCharCount = 0;
    int group = gsys_RegisterResource("dbg_data");
    if (group == -1)
        return;
    u32 len = gsys_GetResourceLength(group, "dbg_font");
    u8* img = gsys_malloc(len, 8);
    int slot = gsys_LoadResource(thread, NULL, group, "dbg_font", 0);
    gsys_GetData(thread, NULL, slot, 0, len, img);
    gsys_UnloadResource(thread, slot);

    HalMaterial mat;
    HalTexInfo tex;
    memset(&mat, 0, sizeof mat);
    memset(&tex, 0, sizeof tex);
    memcpy(mat.name, "dbg_fontmat", 12);
    tex.mip[0] = img + 0x3c;
    tex.palette = img + 0xc;
    tex.name = "dbg_fonttex";
    tex.width = *(u16*)(img + 4);
    tex.height = *(u16*)(img + 6);
    g_halDebugFontW = tex.width;
    g_halDebugFontH = tex.height;
    tex.mipCount = 1;
    tex.flags = (u16)(img[0] | 0x4000);
    g_halDebugFontMaterial = (u16)hal_MaterialCreateAuto(&mat, &tex, 1);
    gsys_free(img);
    gsys_UnregisterResource(group);
    g_halDebugEnable = 1;
    g_halDebugCursorX = 0x10;
    g_halDebugCursorY = 0x10;
}
RE_HOOK(0x0056F650, hal_DebugFontInit);

// Make room for n more bytes in the current display list block: if they do not fit, end the block with 0xff and
// continue in a new one.
static u8* DLReserve(u8* p, u32 n)
{
    if (p + n > g_halDLEnd) {
        *p = 0xff;
        p = (u8*)hal_DLAllocBlock() + 8;
        g_halDLEnd = p + 0xfff;
    }
    return p;
}

// 0056f2d0: append the queued debug characters to the frame display list: render state, the font material, then one
// 0x40 quad op per known character (letters are upper-cased; unknown characters are skipped), and clear the queue.
// The cursor is reset to (16, 16) either way. Returns the new end of the list.
u8* __fastcall hal_EmitDebugText(u8* dl)
{
    if (g_halDebugCharCount) {
        g_halFogStart = -1.0f;
        u8* p = hal_EmitRenderMode(dl, 0x98000, NULL);
        p = DLReserve(p, 4);
        p[0] = 8;
        p[1] = 0;
        p = d3d_EmitTextureOps(p + 4, g_halDebugFontMaterial, 0);
        p = d3d_EmitOpaqueOps(p, 0x98000, g_halDebugFontMaterial, 0);
        p = DLReserve(p, 4);
        p[0] = 0xd;
        p[1] = 0;
        p += 4;
        p = DLReserve(p, 4);
        p[0] = 9;
        p[1] = 0;
        p[2] = 0;
        p += 4;
        dl = p;
        for (s16 i = 0; i < g_halDebugCharCount; i++) {
            char c = g_halDebugChars[i].c;
            if (c >= 'a' && c <= 'z')
                c -= 0x20;
            const char* hit = strchr(kDebugCharset, c);
            if (!hit)
                continue;
            s32 idx = (s8)(hit - kDebugCharset);   // 21 characters per row of the font image
            s32 col = idx % 21;
            s32 row = idx / 21;
            f32 u0 = (f32)(col * 8) / (g_halDebugFontW - 1);
            f32 v0 = (f32)(row * 7) / (g_halDebugFontH - 1);
            dl = DLReserve(dl, 0x28);
            dl[0] = 0x40;
            *(f32*)(dl + 0x04) = (f32)g_halDebugChars[i].x;
            *(f32*)(dl + 0x08) = (f32)g_halDebugChars[i].y;
            *(f32*)(dl + 0x0c) = (f32)(g_halDebugChars[i].x + 8);
            *(f32*)(dl + 0x10) = (f32)(g_halDebugChars[i].y + 7);
            *(f32*)(dl + 0x14) = u0;
            *(f32*)(dl + 0x18) = v0;
            *(f32*)(dl + 0x1c) = 8.0f / g_halDebugFontW + u0;
            *(f32*)(dl + 0x20) = 7.0f / g_halDebugFontH + v0;
            dl[0x24] = dl[0x25] = dl[0x26] = dl[0x27] = 0xff;
            dl += 0x28;
        }
        g_halDebugCharCount = 0;
    }
    g_halDebugCursorX = 0x10;
    g_halDebugCursorY = 0x10;
    return dl;
}
RE_HOOK(0x0056F2D0, hal_EmitDebugText);

// ---- Screen capture ----

// hal.c
u8 __fastcall hal_LockFrameBuffer(u8 back, HalFrameBufferInfo* info);
u8 hal_UnlockFrameBuffer(void);
void hal_FBLockRelease(void);
void hal_RenderUnlock(void);

#define g_halWidth      RE_GLOBAL(0x007907E0, s16)
#define g_halModeHeight RE_GLOBAL(0x007907E6, s16)
#define g_AppActive     RE_GLOBAL(0x00796650, u8)

// One colour channel of a packed pixel widened to 8 bits by bit replication (e.g. 5 bits: v << 3 | v >> 2).
// Shift counts are used unclamped, as the x86 byte shifts in the original do.
static u8 ExpandChannel(u32 px, u8 shift, u8 bits)
{
    u8 mask = (u8)((1u << bits) - 1);
    u8 up = (u8)(8 - bits);
    u8 down = (u8)(bits - up);
    u8 v = (u8)(px >> shift) & mask;
    return (u8)(((u32)v << (up & 31)) | ((u32)v >> (down & 31)));
}

// 0056f060: grab the back buffer as a tightly packed RGB24 image (mallocs *outPixels, g_halWidth * modeHeight * 3
// bytes) for screenshots. Handles 15/16/24/32 bit buffers using the pixel format reported by the lock. Returns 0 when
// the app is inactive, the lock fails or the allocation fails.
u32 __fastcall hal_CaptureScreen(u8** outPixels, u16* outW, u16* outH, u8* outBpp)
{
    if (!g_AppActive)
        return 0;
    HalFrameBufferInfo fb;
    if (!hal_LockFrameBuffer(0x80, &fb))
        return 0;
    u8* dst = gsys_malloc((u32)(g_halModeHeight * g_halWidth * 3), 0);
    *outPixels = dst;
    if (!dst) {
        hal_UnlockFrameBuffer();
        return 0;
    }
    *outW = fb.width;
    *outH = fb.height;
    *outBpp = 0x18;
    u8* row = fb.pixels;
    u32 px = 0;
    for (u32 y = 0; y < fb.height; y++) {
        u8* src = row;
        for (u32 x = 0; x < fb.width; x++) {
            switch (fb.bpp) {
            case 0xf:
            case 0x10:
                px = *(u16*)src;
                src += 2;
                break;
            case 0x18:
                px = *(u32*)src;
                src += 3;
                break;
            case 0x20:
                px = *(u32*)src;
                src += 4;
                break;
            default:
                break;
            }
            *dst++ = ExpandChannel(px, fb.rShift, fb.rBits);
            *dst++ = ExpandChannel(px, fb.gShift, fb.gBits);
            *dst++ = ExpandChannel(px, fb.bShift, fb.bBits);
        }
        row += fb.pitch;
    }
    hal_UnlockFrameBuffer();
    hal_FBLockRelease();
    hal_RenderUnlock();
    return 1;
}
RE_HOOK(0x0056F060, hal_CaptureScreen);
