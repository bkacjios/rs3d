// Heightmap scratch buffers (ddraw.c, 0x00583880 / 0x005838f0): three per-mode arrays used when
// drawing heightmap objects (hmap_BuildGrid / hmap_GenerateGrid and the backend draw ops).
#include "re/hook.h"
#include "platform/base.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));

#define g_hmapBufA RE_GLOBAL(0x0072b570, void*)   // 0x144 bytes
#define g_hmapBufB RE_GLOBAL(0x0072b564, void*)   // 0x510 bytes
#define g_hmapBufC RE_GLOBAL(0x0072b56c, void*)   // 0x3cc bytes

// 00583880: returns 1 on success; on failure frees what was allocated and returns 0.
u32 hmap_Init(void)
{
    g_hmapBufA = gsys_malloc(0x144, 0x80);
    if (!g_hmapBufA)
        return 0;
    g_hmapBufB = gsys_malloc(0x510, 0x80);
    if (!g_hmapBufB) {
        gsys_free(g_hmapBufA);
        return 0;
    }
    g_hmapBufC = gsys_malloc(0x3cc, 0x80);
    if (!g_hmapBufC) {
        gsys_free(g_hmapBufB);
        gsys_free(g_hmapBufA);
        return 0;
    }
    return 1;
}
RE_HOOK(0x00583880, hmap_Init);

// 005838f0
void hmap_Shutdown(void)
{
    gsys_free(g_hmapBufC);
    gsys_free(g_hmapBufB);
    gsys_free(g_hmapBufA);
}
RE_HOOK(0x005838f0, hmap_Shutdown);

#define g_hmapShift  RE_GLOBAL(0x0072b568, u8)    // log2 of the height-sample spacing (set by hmap_BuildGrid)
#define g_hmapSide   RE_GLOBAL(0x0072b574, u16)   // grid side in vertices (set by hmap_BuildGrid)

// 005837d0 (cdecl): lay out the n x n vertex grid in g_hmapBufC (x,y,z f32 triples, rows along z): spacing
// (size << shift) / 256, origin (sx, sy, sz), y = sy + height sample. Returns n * n.
s32 __cdecl hmap_GenerateGrid(s16 size, f32 sx, f32 sy, f32 sz)
{
    // the original loads the shifted size as an unsigned 64-bit integer
    f32 step = (f32)((double)((u32)((s32)size << (g_hmapShift & 31))) * (1.0 / 256.0));
    u32 n = g_hmapSide;
    f32* out = g_hmapBufC;
    const f32* h = g_hmapBufA;
    f32 z = sz;
    for (u32 r = 0; r < n; r++) {
        f32 x = sx;
        for (u32 i = 0; i < n - 1; i++) {
            out[0] = x;
            out[1] = sy + *h++;
            out[2] = z;
            out += 3;
            x += step;
        }
        out[0] = x;
        out[1] = sy + *h++;
        out[2] = z;
        out += 3;
        z += step;
    }
    return (s32)(g_hmapSide * g_hmapSide);
}
RE_HOOK(0x005837d0, hmap_GenerateGrid);
