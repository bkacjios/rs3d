// Texture downscaling used by the object resource loader (downscale.c, 0x00469130..0x00469b6f): halve an RGB24
// texture in place when the load flags ask for a lower texture quality.
#include "re/hook.h"
#include "main/renderfx.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059DCF0, void, __cdecl, hal_AssertFail, (const char* expr, const char* file, int line));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 size));

// 0046996d: average of the four texels at floor(x), floor(x + 0.5) by floor(y), floor(y + 0.5), per channel, rounded
// (u16 out[3]). With the integer coordinates the caller passes this is the texel itself.
void Downscale_Sample2x2(u16* out, const u8* src, s32 srcWidth, f32 x, f32 y)
{
    s32 x0 = (s32)((double)x + 0.0);
    s32 y0 = (s32)((double)y + 0.0);
    s32 x1 = (s32)((double)x + 0.5);
    s32 y1 = (s32)((double)y + 0.5);
    const u8* p;
    p = src + (x0 + y0 * srcWidth) * 3;
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    p = src + (x1 + y0 * srcWidth) * 3;
    out[0] += p[0];
    out[1] += p[1];
    out[2] += p[2];
    p = src + (x0 + y1 * srcWidth) * 3;
    out[0] += p[0];
    out[1] += p[1];
    out[2] += p[2];
    p = src + (x1 + y1 * srcWidth) * 3;
    out[0] += p[0];
    out[1] += p[1];
    out[2] += p[2];
    out[0] = (out[0] + 2) >> 2;
    out[1] = (out[1] + 2) >> 2;
    out[2] = (out[2] + 2) >> 2;
}
RE_HOOK(0x0046996D, Downscale_Sample2x2);

// Appends the sample at (x, y) to dst as three bytes (the original clamps most of them to 255; the average of bytes
// never exceeds that).
static u8* PutSample(u8* dst, const u8* copy, s32 w, f32 x, f32 y)
{
    u16 px[3];
    Downscale_Sample2x2(px, copy, w, x, y);
    *dst++ = (u8)px[0];
    *dst++ = (u8)px[1];
    *dst++ = (u8)px[2];
    return dst;
}

// 00469130: halve an RGB24 single-level texture (format & 0xf == 3, width even, > 2 in some direction) in place and
// update ti->width / ti->height. The output samples the first and last row/column exactly and the interior at
// steps of (w-2)/(w/2-2) (x, as float) and (h-2)/(h/2-2) (y, truncated to an integer). Returns 1 if it did.
int Downscale_HalveTexture(HalTexInfo* ti)
{
    static const char file1[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\downscale.c";
    if (ti->mipCount != 1)
        hal_AssertFail("ti->level==1", file1, 0x3f);
    s32 w = ti->width;
    s32 h = ti->height;
    if ((w <= 2 && h <= 2) || (ti->flags & HALTEXF_KIND_MASK) != HALTEX_RGBA32)
        return 0;
    if (w & 1)
        hal_AssertFail("(w & 1)==0", file1, 0x4a);
    s32 w2 = w >> 1;
    s32 h2 = h >> 1;
    if (ti->flags & HALTEXF_ALPHA) {
        hal_AssertFail("FALSE", file1, 0xa2);
    } else {
        u8* dest = ti->mip[0];
        u8* copy = gsys_malloc((u32)(w * h * 3), 0);
        if (!dest)
            hal_AssertFail("dest!=NULL", file1, 0x55);
        hal_MemCopy(copy, dest, (u32)(w * h * 3));
        u8* out = dest;
        f32 xStep = (f32)(w - 2) / (f32)(w2 - 2);
        s32 yStep = (s32)((double)(h - 2) / (double)(h2 - 2));

        // first row
        out = PutSample(out, copy, w, 0.0f, 0.0f);
        s32 x = 1;
        for (s32 i = 1; i < w2 - 1; i++) {
            out = PutSample(out, copy, w, (f32)x, 0.0f);
            x = (s32)((double)x + xStep);
        }
        out = PutSample(out, copy, w, (f32)(w - 1), 0.0f);

        // middle rows
        s32 y = 1;
        for (s32 r = 1; r < h2 - 1; r++) {
            out = PutSample(out, copy, w, 0.0f, (f32)y);
            x = 1;
            for (s32 i = 1; i < w2 - 1; i++) {
                out = PutSample(out, copy, w, (f32)x, (f32)y);
                x = (s32)((double)x + xStep);
            }
            out = PutSample(out, copy, w, (f32)w - 1.0f, (f32)y);
            y += yStep;
        }

        // last row
        out = PutSample(out, copy, w, 0.0f, (f32)(h - 1));
        x = 1;
        for (s32 i = 1; i < w2 - 1; i++) {
            out = PutSample(out, copy, w, (f32)x, (f32)(h - 1));
            x = (s32)((double)x + xStep);
        }
        PutSample(out, copy, w, (f32)(w - 1), (f32)(h - 1));
        gsys_free(copy);
    }
    ti->width = (s16)w2;
    ti->height = (s16)h2;
    return 1;
}
RE_HOOK(0x00469130, Downscale_HalveTexture);
