// Heightmap scratch buffers (ddraw.c, 0x00583880 / 0x005838f0): three per-mode arrays used when
// drawing heightmap objects (hmap_BuildGrid / hmap_GenerateGrid and the backend draw ops).
#include "re/hook.h"
#include "gsys/base.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));

RE_VAR(0x0072B570, void *, g_hmapBufA);  // 0x144 bytes
RE_VAR_DEF(0x0072B570, 0x4, void *, g_hmapBufA);
RE_VAR(0x0072B564, f32 *, g_hmapBufB);  // 0x510 bytes
RE_VAR_DEF(0x0072B564, 0x4, f32 *, g_hmapBufB);
RE_VAR(0x0072B56C, f32 *, g_hmapBufC);  // 0x3cc bytes
RE_VAR_DEF(0x0072B56C, 0x4, f32 *, g_hmapBufC);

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
RE_HOOK(0x005838F0, hmap_Shutdown);

#define g_hmapShift  RE_GLOBAL(0x0072b568, u8)    // log2 of the height-sample spacing (set by hmap_BuildGrid)
#define g_hmapSide   RE_GLOBAL(0x0072b574, u16)   // grid side in vertices (set by hmap_BuildGrid)

// Heightmap grid scratch state: BufA = n*n f32 heights, BufB = n*n*4 f32 colours (r,g,b,a 0..255).
#define g_hmapHeights g_hmapBufA
#define g_hmapColors  g_hmapBufB

// Edge stitching helpers for hmap_BuildGrid. An edge is the row/column of grid vertices v0 + c * stride (c = 0 ..
// n - 1). Only the odd positions c are touched; c - 1 and c + 1 (or c - 1 and c + 3) are always even positions.
// s is the blend scale of the edge, k0 = 1 - s.
static void hmap_EdgeAverage(f32* H, f32* C, u32 n, s32 v0, s32 stride)
{
    // neighbour has a different detail level: odd vertices become the mean of the two even neighbours
    if (n <= 1)
        return;
    u32 c = 1;
    do {
        s32 v = v0 + (s32)c * stride;
        H[v] = (H[v - stride] + H[v + stride]) * 0.5f;
        for (int j = 0; j < 4; j++)
            C[v * 4 + j] = (C[(v - stride) * 4 + j] + C[(v + stride) * 4 + j]) * 0.5f;
        c = (u16)(c + 2);
    } while (c < n);
}

static void hmap_EdgeSmooth(f32* H, f32* C, u32 n, s32 v0, s32 stride, f32 s)
{
    // neighbour at the same level: blend every odd vertex with the mean of its neighbours
    f32 k0 = 1.0f - s;
    if (n <= 1)
        return;
    u32 c = 1;
    do {
        s32 v = v0 + (s32)c * stride;
        H[v] = ((H[v - stride] + H[v + stride]) * 0.5f) * s + k0 * H[v];
        for (int j = 0; j < 4; j++)
            C[v * 4 + j] = ((C[(v - stride) * 4 + j] + C[(v + stride) * 4 + j]) * s) * 0.5f + k0 * C[v * 4 + j];
        c = (u16)(c + 2);
    } while (c < n);
}

static void hmap_EdgeBlend4(f32* H, f32* C, u32 n, s32 v0, s32 stride, f32 s)
{
    // different level: vertices c, c+1, c+2 of every group of four are interpolated between the (even) vertices c-1
    // and c+3 with weights 3/4:1/4, 1/2:1/2, 1/4:3/4, then blended by s
    f32 k0 = 1.0f - s;
    if (n <= 1)
        return;
    u32 c = 1;
    do {
        s32 v = v0 + (s32)c * stride;
        s32 pm = v - stride, p3 = v + 3 * stride;
        H[v] = (H[pm] * 0.75f + H[p3] * 0.25f) * s + k0 * H[v];
        H[v + stride] = ((H[p3] + H[pm]) * 0.5f) * s + k0 * H[v + stride];
        H[v + 2 * stride] = (H[p3] * 0.75f + H[pm] * 0.25f) * s + k0 * H[v + 2 * stride];
        for (int j = 0; j < 4; j++) {
            f32 a = C[pm * 4 + j], b = C[p3 * 4 + j];
            C[v * 4 + j] = (a * 0.75f + b * 0.25f) * s + k0 * C[v * 4 + j];
            C[(v + stride) * 4 + j] = ((a + b) * s) * 0.5f + k0 * C[(v + stride) * 4 + j];
            C[(v + 2 * stride) * 4 + j] = (a * 0.25f + b * 0.75f) * s + k0 * C[(v + 2 * stride) * 4 + j];
        }
        c = (u16)(c + 4);
    } while (c < n);
}

static void hmap_Edge(f32* H, f32* C, u32 n, s32 v0, s32 stride, int sameLevel, f32 s)
{
    if (sameLevel) {
        if (s != 0.0f && s == s)
            hmap_EdgeSmooth(H, C, n, v0, stride, s);
    } else {
        hmap_EdgeAverage(H, C, n, v0, stride);
        if (s != 0.0f && s == s)
            hmap_EdgeBlend4(H, C, n, v0, stride, s);
    }
}

// 00582110 (fastcall, ecx = heights, edx = colours, ret 0x10): sample the heightmap command data into the grid scratch
// buffers. heights: s8 square of `size` x `size` samples (1/16 unit each), colours: RGBA bytes, `size` >> colourShift + 1
// wide. lod[0] = log2 of the height sample spacing (sets g_hmapShift and the grid side n = ((size - 1) >> lod[0]) + 1),
// lod[1..4] = same for the four neighbouring tiles; they drive the edge column 0 (v0 = 0, stride n), column n - 1,
// row 0 (v0 = 0, stride 1) and row n - 1 respectively (processed in the order lod[3], lod[4], lod[1],
// lod[2]). scale[i] blends the vertices of edge i toward the neighbour's coarser sampling (scale[0] smooths the interior).
// The colours are only resampled if colourShift <= lod[0]; otherwise BufB keeps its old content.
void __fastcall hmap_BuildGrid(const s8* heights, const u8* colors, const u8* lod, const f32* scale, u32 colorShift,
                               u32 size)
{
    f32* H = g_hmapHeights;
    f32* C = g_hmapColors;
    colorShift &= 0xff;
    s32 sz = size & 0xffff;
    s32 last = sz - 1;
    u8 shift = lod[0];
    g_hmapShift = shift;
    u32 n = (u16)((last >> (shift & 31)) + 1);
    g_hmapSide = (u16)n;
    u32 step = 1u << (shift & 31);

    {
        f32* out = H;
        u32 ro = 0;
        for (u32 r = 0; r < n; r++, ro += step) {
            u32 co = 0;
            for (u32 i = 0; i < n; i++, co += step)
                *out++ = (f32)heights[(co & 0xffff) + (ro & 0xffff) * (u32)sz] * (1.0f / 16.0f);
        }
    }

    if (colorShift <= shift) {
        s32 cw = (last >> (colorShift & 31)) + 1;
        u32 cstep = 1u << ((shift - colorShift) & 31);
        f32* out = C;
        u32 ro = 0;
        for (u32 r = 0; r < n; r++, ro += cstep) {
            u32 co = 0;
            for (u32 i = 0; i < n; i++, co += cstep) {
                const u8* p = colors + ((co & 0xffff) + (u32)(cw & 0xffff) * (ro & 0xffff)) * 4;
                out[0] = p[0];
                out[1] = p[1];
                out[2] = p[2];
                out[3] = p[3];
                out += 4;
            }
        }
    }

    s32 sn = (s32)n;
    hmap_Edge(H, C, n, 0, 1, lod[3] == shift, scale[3]);
    hmap_Edge(H, C, n, (sn - 1) * sn, 1, lod[4] == shift, scale[4]);
    hmap_Edge(H, C, n, 0, sn, lod[1] == shift, scale[1]);
    hmap_Edge(H, C, n, sn - 1, sn, lod[2] == shift, scale[2]);

    // interior: blend with the mean of the two neighbours along the row, the column or the diagonal
    f32 s = scale[0];
    if (s != 0.0f && s == s && n > 2) {
        f32 k0 = 1.0f - s;
        for (s32 r = 1; r < sn - 1; r++) {
            for (s32 c = 1; c < sn - 1; c++) {
                s32 off = (c & 1) + ((r & 1) ? sn : 0);
                if (!off)
                    continue;
                s32 v = r * sn + c;
                H[v] = ((H[v - off] + H[v + off]) * 0.5f) * s + k0 * H[v];
                for (int j = 0; j < 4; j++)
                    C[v * 4 + j] = ((C[(v - off) * 4 + j] + C[(v + off) * 4 + j]) * s) * 0.5f + k0 * C[v * 4 + j];
            }
        }
    }
}
RE_HOOK(0x00582110, hmap_BuildGrid);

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
RE_HOOK(0x005837D0, hmap_GenerateGrid);
