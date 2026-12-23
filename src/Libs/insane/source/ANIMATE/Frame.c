// INSANE animation frame dispatcher (ANIMFRAME=insane): walks the chunks of one SANM FRME frame and
// hands each to the FLOBDEC codec that owns its tag. Original: F:\btm\INSANE\source\ANIMATE\Frame.c.
// Format: decomp/docs/smush.md.
#include <stdarg.h>
#include "re/hook.h"
#include "Libs/insane/source/ANIMATE/video.h"

#include <string.h>

RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, s32 n));

RE_VAR(0x00708684, LecShareHost *, g_animFrameHost);
RE_VAR_DEF(0x00708684, 0x4, LecShareHost *, g_animFrameHost);
RE_VAR(0x006B0B08, void *, g_animFrameHostParam);
RE_VAR_DEF(0x006B0B08, 0x4, void *, g_animFrameHostParam);
RE_VAR(0x0070867C, MemoryVtbl *, g_animFrameMemory);
RE_VAR_DEF(0x0070867C, 0x4, MemoryVtbl *, g_animFrameMemory);
RE_VAR(0x00708680, BitmapVtbl *, g_animFrameBitmapApi);
RE_VAR_DEF(0x00708680, 0x4, BitmapVtbl *, g_animFrameBitmapApi);
RE_VAR(0x00708688, VirthercVtbl *, g_animFrameDebugOut);
RE_VAR_DEF(0x00708688, 0x4, VirthercVtbl *, g_animFrameDebugOut);
RE_VAR(0x0070868C, VideoVtbl *, g_animFrameVideo);
RE_VAR_DEF(0x0070868C, 0x4, VideoVtbl *, g_animFrameVideo);
RE_VAR(0x0062D728, LecModule, g_animFrameModule);
RE_VAR(0x0062D738, AnimFrameVtbl, g_animFrameVtbl);
RE_VAR(0x0062D750, DebugVtbl, g_animFrameDebug);
#define g_animFrameDebugFlags RE_GLOBAL(0x006B0F10, u32)
#define g_animStoredCodec     RE_GLOBAL(0x0062D720, s32)
#define g_animLoadReadPos     RE_GLOBAL(0x0062D724, s32)
#define g_animCodecFlags      RE_ARRAY(0x006B0658, u32)
RE_VAR(0x006B07E8, FlobdecVtbl *[100], g_animCodecs);
RE_VAR_DEF(0x006B07E8, 0x190, FlobdecVtbl *[100], g_animCodecs);
#define g_animCodecTags       RE_ARRAY(0x006B0978, u32)
#define g_animCodecCount      RE_GLOBAL(0x006B0F14, s32)
#define g_animFadeTarget      RE_ARRAY(0x006B0B10, u32)
#define g_animFadeSteps       RE_GLOBAL(0x006B0F2C, u32)
RE_VAR(0x006B0F18, u8 *, g_animStoreBuf);
RE_VAR_DEF(0x006B0F18, 0x4, u8 *, g_animStoreBuf);
RE_VAR(0x006B0F1C, u8 *, g_animLoadBuf);
RE_VAR_DEF(0x006B0F1C, 0x4, u8 *, g_animLoadBuf);
#define g_animStoreSize       RE_GLOBAL(0x006B0F20, s32)
#define g_animLoadSize        RE_GLOBAL(0x006B0F24, s32)
#define g_animLoadUsed        RE_GLOBAL(0x006B0F28, s32)
#define g_animLoadSeq         RE_GLOBAL(0x006B0F30, s32)
#define g_animLoadId          RE_GLOBAL(0x006B0F34, s32)

static const char kSrc[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Frame.c";

enum { kMaxCodecs = 100 };
// Debug flags (AnimFrame_DebugSetFlags).
enum { DBG_BAD_HEADER = 0x20000, DBG_UNKNOWN_BLOCK = 0x40000, DBG_TRACE = 0x80000 };

void __cdecl AnimFrame_HandleLoad(const s16 *data, s32 size);

static u32 BE32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }

// @ 0x00508d40  AnimFrame_Register   (LECMODULE=insane_animframe, ANIMFRAME=insane, DEBUG=animframe)
s32 __cdecl AnimFrame_Register(LecShareHost *host, void *param)
{
    g_animFrameHost = host;
    g_animFrameHostParam = param;
    host->Publish((char *)"LECMODULE=insane_animframe", &g_animFrameModule);
    g_animFrameHost->Publish((char *)"ANIMFRAME=insane", &g_animFrameVtbl);
    g_animFrameHost->Publish((char *)"DEBUG=animframe", &g_animFrameDebug);
    return 0;
}
RE_HOOK(0x00508D40, AnimFrame_Register);

// @ 0x00508d96  AnimFrame_Config
// Tag list ended by 0. 1: size of the 'stor' buffer, 2: size of the 'load' buffer.
s32 __cdecl AnimFrame_Config(s32 tag, ...)
{
    va_list ap;   // (tag, value) pairs; the original walks the stack from &tag
    va_start(ap, tag);
    while (tag != 0) {
        const s32 arg = va_arg(ap, s32);
        if (tag == 1)
            g_animStoreSize = arg;
        else if (tag == 2)
            g_animLoadSize = arg;
        else {
            va_end(ap);
            return -1;
        }
        tag = va_arg(ap, s32);
    }
    va_end(ap);
    return 0;
}
RE_HOOK(0x00508D96, AnimFrame_Config);

// @ 0x00508e10  AnimFrame_Unregister
void __cdecl AnimFrame_Unregister(void)
{
    g_animFrameHost->Unpublish("ANIMFRAME=insane");
    g_animFrameHost->Unpublish("LECMODULE=insane_animframe");
    g_animFrameHost->Unpublish("DEBUG=animframe");
}
RE_HOOK(0x00508E10, AnimFrame_Unregister);

// @ 0x00508e47  AnimFrame_Startup
// Acquires BITMAP.buffers, MEMORY.workspace, VIRTHERC.debug, VIDEO.display; allocates the stor/load
// buffers; acquires every published FLOBDEC=* (max 100) and caches its tag and flags.
s32 __cdecl AnimFrame_Startup(void)
{
    const char *cfg = (const char *)g_animFrameHostParam;
    g_animFrameBitmapApi = (BitmapVtbl *)g_animFrameHost->Acquire("BITMAP.buffers", cfg);
    g_animFrameMemory = (MemoryVtbl *)g_animFrameHost->Acquire("MEMORY.workspace", cfg);
    if (g_animFrameBitmapApi == 0) {
        g_animFrameHost->Error("AnimFrame Module: Cannot allocate bitmap services.");
        return -1;
    }
    if (g_animFrameMemory == 0) {
        g_animFrameHost->Error("AnimFrame Module: Cannot allocate memory services.");
        return -1;
    }
    g_animFrameDebugOut = (VirthercVtbl *)g_animFrameHost->Acquire("VIRTHERC.debug", cfg);
    g_animFrameVideo = (VideoVtbl *)g_animFrameHost->Acquire("VIDEO.display", cfg);

    if (g_animStoreSize != 0) {
        g_animStoreBuf = (u8 *)g_animFrameMemory->Alloc(g_animStoreSize, kSrc, 0xcd);
        if (g_animStoreBuf == 0) {
            g_animFrameHost->Error("AnimFrame Module: Can't allocate overlay buffer (%ld bytes)", g_animStoreSize);
            return -1;
        }
    }
    if (g_animLoadSize != 0) {
        g_animLoadBuf = (u8 *)g_animFrameMemory->Alloc(g_animLoadSize, kSrc, 0xce);
        if (g_animLoadBuf == 0) {
            g_animFrameHost->Error("AnimFrame Module: Can't allocate preload buffer (%ld bytes)", g_animLoadSize);
            return -1;
        }
    }
    for (s32 i = 0; i < kMaxCodecs; i++)
        g_animCodecs[i] = 0;
    g_animCodecCount = g_animFrameHost->Exists("FLOBDEC");
    if (g_animCodecCount > kMaxCodecs)
        g_animCodecCount = kMaxCodecs;
    for (s32 i = 0; i < g_animCodecCount; i++) {
        const char *impl = g_animFrameHost->Enumerate("FLOBDEC", i);
        if (impl == 0)
            continue;
        // "FLOBDEC.temp" with the enumerated "FLOBDEC=impl" as config picks that implementation.
        g_animCodecs[i] = (FlobdecVtbl *)g_animFrameHost->Acquire("FLOBDEC.temp", impl);
        g_animCodecTags[i] = g_animCodecs[i]->GetTag();
        g_animCodecFlags[i] = g_animCodecs[i]->GetFlags();
    }
    return 0;
}
RE_HOOK(0x00508E47, AnimFrame_Startup);

// @ 0x0050909c  AnimFrame_Shutdown
void __cdecl AnimFrame_Shutdown(void)
{
    g_animFrameHost->Release(g_animFrameBitmapApi);
    g_animFrameHost->Release(g_animFrameMemory);
    if (g_animFrameVideo != 0)
        g_animFrameHost->Release(g_animFrameVideo);
    if (g_animFrameDebugOut != 0)
        g_animFrameHost->Release(g_animFrameDebugOut);
    if (g_animStoreBuf != 0) {
        g_animFrameMemory->Free(g_animStoreBuf, kSrc, 0x100);
        g_animStoreBuf = 0;
    }
    if (g_animLoadBuf != 0) {
        g_animFrameMemory->Free(g_animLoadBuf, kSrc, 0x101);
        g_animLoadBuf = 0;
    }
    for (s32 i = 0; i < g_animCodecCount; i++) {
        if (g_animCodecs[i] != 0)
            g_animFrameHost->Release(g_animCodecs[i]);
        g_animCodecs[i] = 0;
    }
    g_animCodecCount = 0;
}
RE_HOOK(0x0050909C, AnimFrame_Shutdown);

// @ 0x005091cb  AnimFrame_ResetCodecs   (ANIMFRAME+0x00)
void __cdecl AnimFrame_ResetCodecs(void)
{
    for (s32 i = 0; i < g_animCodecCount; i++) {
        if (g_animCodecs[i] != 0)
            g_animCodecs[i]->Reset();
    }
}
RE_HOOK(0x005091CB, AnimFrame_ResetCodecs);

// @ 0x0050920c  AnimFrame_ParseFlhd   (ANIMFRAME+0x04)
// The FLHD body is a list of {tag, big-endian size, body}; each body goes to the codec of that tag.
s32 __cdecl AnimFrame_ParseFlhd(const u8 *data, s32 size)
{
    while (size > 4) {
        u32 tag = BE32(data);
        u32 len = BE32(data + 4);
        for (s32 i = 0; i < g_animCodecCount; i++) {
            if (tag != 0 && tag == g_animCodecTags[i] && g_animCodecs[i] != 0)
                g_animCodecs[i]->SetHeader(data + 8);
        }
        data += len + 8;
        size -= (s32)(len + 8);
        if (len & 1) { // chunks are padded to even sizes
            data++;
            size--;
        }
    }
    return 0;
}
RE_HOOK(0x0050920C, AnimFrame_ParseFlhd);

// Folds the FLOB_* result bits of a decoder into the caller's drew / palette flags.
static void FoldResult(u32 r, u32 *drew, u32 *palFlags)
{
    if (r & FLOB_DREW)
        *drew |= 1;
    if (r & FLOB_PAL_CHANGED)
        *palFlags |= 1;
    if (r & FLOB_PAL_BLACK)
        *palFlags |= 2;
}

// One step of the 'npal' palette fade: every channel moves 1/steps of the way to the target.
// The original does this in unsigned arithmetic (the division of a wrapped difference is kept).
static void FadePalette(u32 *palette)
{
    u32 steps = g_animFadeSteps;
    for (s32 i = 0; i < 256; i++) {
        u32 p = palette[i], t = g_animFadeTarget[i];
        u32 b = p & 0xff, g = p >> 8 & 0xff, r = p >> 16 & 0xff, a = p >> 24;
        u32 nb = (b + ((t & 0xff) - b) / steps) & 0xff;
        u32 ng = (g + ((t >> 8 & 0xff) - g) / steps) & 0xff;
        u32 nr = (r + ((t >> 16 & 0xff) - r) / steps) & 0xff;
        u32 na = (a + ((t >> 24) - a) / steps) * 0x1000000;
        palette[i] = nb | ng << 8 | nr << 16 | na;
    }
}

// @ 0x0050931d  AnimFrame_RenderFrame   (ANIMFRAME+0x08)
// Walks the FRME sub-chunks: codec tags go to FLOBDEC Decode; 'npal', 'stor', 'ftch', 'load' are
// handled here; ends with one palette fade step. Result 2 = a codec asked to stop, 0x8000 = bad tag.
u32 __cdecl AnimFrame_RenderFrame(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, u32 *palette,
                                  u32 *drew, u32 *palFlags, u32 flags, s32 arg9, s32 arg10,
                                  const u8 *data, s32 size)
{
    bool storeNext = false; // 'stor' seen: keep the next codec chunk for 'ftch'
    u32 result = 0;
    // Decoder flags derived from the player flags.
    u32 decodeFlags = ((flags & 0x8000) ? FLOB_SKIP : 0) | (flags & 0x10) | (flags & 0x20);

    for (;;) {
        if (size < 5) {
            if (g_animFadeSteps != 0) {
                *palFlags |= 1;
                FadePalette(palette);
                g_animFadeSteps--;
            }
            return result;
        }
        u8 c0 = data[0], c1 = data[1], c2 = data[2], c3 = data[3];
        u32 tag = BE32(data);
        u32 len = BE32(data + 4);
        const u8 *body = data + 8;

        if (g_animFrameDebugOut != 0 && (g_animFrameDebugFlags & DBG_TRACE))
            g_animFrameDebugOut->Printf("Parsing Block '%c%c%c%c' (%ld)\n", c0, c1, c2, c3, (long)len);

        s32 i;
        for (i = 0; i < g_animCodecCount; i++) {
            if (tag != 0 && tag == g_animCodecTags[i] && g_animCodecs[i] != 0) {
                if (storeNext && g_animStoreBuf != 0 && (g_animCodecFlags[i] & 0x10)) {
                    if (len + 8 < (u32)g_animStoreSize) {
                        Mem_Copy(g_animStoreBuf, data, len + 8);
                        g_animStoredCodec = i;
                    } else {
                        g_animStoredCodec = -1;
                    }
                    storeNext = false;
                }
                u32 r = g_animCodecs[i]->Decode(dst, (s32 *)clip, x, y, palette, body, (s32)len,
                                                decodeFlags, arg9, arg10);
                FoldResult(r, drew, palFlags);
                if (r & FLOB_STOP)
                    result = 2;
                break;
            }
        }
        if (i >= g_animCodecCount) {
            if (tag == 0x6c6f6164) { // 'load'
                AnimFrame_HandleLoad((const s16 *)body, (s32)len);
            } else if (tag == 0x66746368) { // 'ftch': decode the stored chunk again
                if (g_animStoreBuf != 0 && g_animStoredCodec >= 0) {
                    u32 r = g_animCodecs[g_animStoredCodec]->Decode(
                        dst, (s32 *)clip, x, y, palette, g_animStoreBuf + 8,
                        (s32)BE32(g_animStoreBuf + 4), decodeFlags, arg9, arg10);
                    FoldResult(r, drew, palFlags);
                }
            } else if (tag == 0x6e70616c) { // 'npal': palette update, optionally faded in
                s16 fadeSteps = *(const s16 *)(body + 0xc);
                s16 first = *(const s16 *)(body + 0xe);
                s16 count = *(const s16 *)(body + 0x10);
                // Quirk kept from the original: the start offset is scaled by 16 bytes, the
                // length by 4 bytes.
                if (fadeSteps == 0) {
                    Mem_Copy((u8 *)palette + first * 16, body + 0x14, count * 4);
                    *palFlags |= *(const u32 *)(body + 8);
                    g_animFadeSteps = 0;
                } else {
                    Mem_Copy(g_animFadeTarget, palette, 0x400);
                    Mem_Copy((u8 *)g_animFadeTarget + first * 16, body + 0x14, count * 4);
                    g_animFadeSteps = (u32)(s32)fadeSteps;
                }
            } else if (tag == 0x73746f72) { // 'stor'
                storeNext = true;
            } else {
                if (g_animFrameDebugOut != 0 && (g_animFrameDebugFlags & DBG_UNKNOWN_BLOCK))
                    g_animFrameDebugOut->Printf("Found Unknown Block '%c%c%c%c'\n", c0, c1, c2, c3);
                // Not a printable FourCC: the stream is out of sync, give up on the frame.
                bool printable = c3 >= 0x30 && c3 <= 0x7a && c2 >= 0x30 && c2 <= 0x7a &&
                                 c1 >= 0x30 && c1 <= 0x7a && c0 >= 0x30 && c0 <= 0x7a;
                if (!printable) {
                    if (g_animFrameDebugOut != 0 && (g_animFrameDebugFlags & DBG_BAD_HEADER))
                        g_animFrameDebugOut->Printf("Bad Header Found '%c%c%c%c'\n", c0, c1, c2, c3);
                    return result | 0x8000;
                }
            }
        }
        data = body + len;
        size -= (s32)(len + 8);
        if (len & 1) {
            data++;
            size--;
        }
    }
}
RE_HOOK(0x0050931D, AnimFrame_RenderFrame);

// @ 0x00509a27  AnimFrame_HandleLoad   (ANIMFRAME+0x10)
// 'load' chunk {s16 id, s16 seq, s16, u32} + payload, appended to the load buffer (seq 0 restarts).
void __cdecl AnimFrame_HandleLoad(const s16 *data, s32 size)
{
    s32 seq = data[1];
    if (seq == 0) {
        g_animLoadUsed = 0;
        g_animLoadReadPos = 8;
        g_animLoadSeq = -1;
        g_animLoadId = data[0];
    }
    if (seq == g_animLoadSeq + 1) {
        if (g_animLoadUsed + size < g_animLoadSize) {
            Mem_Copy(g_animLoadBuf + g_animLoadUsed, data + 5, size - 10);
            g_animLoadUsed += size - 10;
        }
        g_animLoadSeq = seq;
    }
}
RE_HOOK(0x00509A27, AnimFrame_HandleLoad);

// @ 0x00509ae2  AnimFrame_ReadLoadData   (ANIMFRAME+0x14)
// Sequential reader over the load buffer; a negative size peeks backwards without moving.
u8 *__cdecl AnimFrame_ReadLoadData(s32 size)
{
    if (size < 0) {
        if (g_animLoadUsed < g_animLoadReadPos - size)
            return 0;
        return g_animLoadBuf + (g_animLoadReadPos - size);
    }
    if (g_animLoadUsed < g_animLoadReadPos + size) {
        g_animLoadReadPos = 8;
        return 0;
    }
    g_animLoadReadPos += size;
    return g_animLoadBuf + (g_animLoadReadPos - size);
}
RE_HOOK(0x00509AE2, AnimFrame_ReadLoadData);

// @ 0x00509b4d  AnimFrame_Present   (ANIMFRAME+0x0c)
// VIDEO: black palette first (palFlags & 2), Blit (drew & 1, unless flags 0x4000), PaletteShow
// (palFlags & 1, unless flags 0x2000).
void __cdecl AnimFrame_Present(InsaneBitmap *bm, InsaneRect *clip, s32 x, s32 y, u32 *palette,
                               u32 drew, u32 palFlags, u32 flags)
{
    if (g_animFrameVideo != 0 && (palFlags & 2)) {
        bool skip = false;
        if (bm != 0) {
            InsaneBitmap *screen = (InsaneBitmap *)g_animFrameVideo->GetScreenBitmap();
            skip = screen->kind != 0; // truecolour screen: no palette to black out
        }
        if (!skip && !(flags & 0x2000))
            g_animFrameVideo->PaletteFill(0, 0, 0x100);
    }
    if ((drew & 1) && !(flags & 0x4000) && g_animFrameVideo != 0)
        g_animFrameVideo->Blit(bm, x, y, (s32 *)clip);
    if ((palFlags & 1) && !(flags & 0x2000) && g_animFrameVideo != 0)
        g_animFrameVideo->PaletteShow(palette);
}
RE_HOOK(0x00509B4D, AnimFrame_Present);

// @ 0x00509c06  AnimFrame_DebugDescribe   (DEBUG=animframe +0)
const char *__cdecl AnimFrame_DebugDescribe(s32 what)
{
    if (what == 0)
        return "Insane AnimFrame";
    if (what == 1)
        return "Insane AnimFrame Debug Interface";
    if (what == 2)
        return "This is the debugging interface for the Insane Animation Frame module.";
    return (const char *)RE_ADDR(0x006B0F38); // empty string in .data
}
RE_HOOK(0x00509C06, AnimFrame_DebugDescribe);

// @ 0x00509c42  AnimFrame_DebugSetFlags
void __cdecl AnimFrame_DebugSetFlags(u32 flags) { g_animFrameDebugFlags = flags; }
RE_HOOK(0x00509C42, AnimFrame_DebugSetFlags);

// @ 0x00509c4f  AnimFrame_DebugGetFlags
u32 __cdecl AnimFrame_DebugGetFlags(void) { return g_animFrameDebugFlags; }
RE_HOOK(0x00509C4F, AnimFrame_DebugGetFlags);

RE_VAR_DATA(0x0062D728, 0x10, LecModule, g_animFrameModule,
{
    (void*)AnimFrame_Register, (void*)AnimFrame_Unregister, (void*)AnimFrame_Startup, (void*)AnimFrame_Shutdown,
});

RE_VAR_DATA(0x0062D738, 0x18, AnimFrameVtbl, g_animFrameVtbl,
{
    (void*)AnimFrame_ResetCodecs, (void*)AnimFrame_ParseFlhd, (void*)AnimFrame_RenderFrame, (void*)AnimFrame_Present,
    (void*)AnimFrame_HandleLoad, (void*)AnimFrame_ReadLoadData,
});

RE_VAR_DATA(0x0062D750, 0xc, DebugVtbl, g_animFrameDebug,
{
    (void*)AnimFrame_DebugDescribe, (void*)AnimFrame_DebugSetFlags, (void*)AnimFrame_DebugGetFlags,
});
