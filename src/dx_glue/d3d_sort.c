// Direct3D 6 backend: depth-sorted triangle list and the heightmap grid patch (0x0057ad80, 0x0057b1e0).
// Ported from the disassembly.
#include <math.h>
#include "re/hook.h"
#include "renderer/d3d.h"

#define g_d3d          RE_GLOBAL(0x0073a500, D3DState)
#define g_hmapGridN    RE_GLOBAL(0x0072b574, u16)   // grid side (vertices per row), set by hmap_BuildGrid
#define g_hmapColors   RE_GLOBAL(0x0072b564, f32*)  // [n*n][4] r,g,b,a (0..255) per grid vertex
#define g_hmapVerts    RE_GLOBAL(0x0072b56c, f32*)  // [n*n][3] x,y,z per grid vertex

// Sorted triangle list: doubly linked, 0x18-byte nodes in a static array. Inserting starts the search at the
// node inserted last (head hint) and walks next or prev depending on the sort direction.
typedef struct SortNode {
    s16 prev, next;   /* +0x00 */
    u32 i0, i1, i2;   /* +0x04 vertex indices (kept as 32 bit, only the low 16 are used later) */
    f32 depth;        /* +0x10 mean clip z */
    u8  textured;     /* +0x14 */
    u8  pad[3];
} SortNode;

#define g_sortNodes  RE_ARRAY(0x006d1ae8, SortNode)
#define g_sortHead   RE_GLOBAL(0x006d18a8, s16)   // search hint: node inserted last; then the flush cursor
#define g_sortCount  RE_GLOBAL(0x006d18ac, s16)   // nodes used
#define g_sortTail   RE_GLOBAL(0x006d18ae, s16)   // last node in sort order (flush starts here and walks prev)
#define g_sortDir    RE_GLOBAL(0x006d18f0, u8)    // 1 = ascending

void __fastcall d3d_DrawTriangle(u32 i0, u32 i1, u32 i2, u8 textured, u8 gouraud);
void __cdecl d3d_TransformVertices(void* verts, u32 count, u8 isFloat);

// Original code, not ported yet (heightmap grid generation, cdecl / fastcall + 4 stack args, callee pops).
RE_FUNC(0x00582110, void, __fastcall, hmap_BuildGrid,
        (u32 a, u32 b, const u8* sel, f32* scales, u32 flag, u32 size));
RE_FUNC(0x005837d0, s32, __cdecl, hmap_GenerateGrid, (s32 size, f32 sx, f32 sy, f32 sz));

// 0057b1e0 (ECX = i0, EDX = i1, stack i2, textured; ret 8): insert triangle (i0,i1,i2) of the loaded clip
// vertices into the sorted list, keyed by (z0+z1+z2)/3. The first node is always written to slot 0 (the list
// is reset with head = -1, count = 0 before use). The compare treats "unordered" as less like the x87 fcom
// C0 flag.
void __fastcall d3d_SortInsert(u32 i0, u32 i1, u32 i2, u8 textured)
{
    const u8* clip = g_d3d.clipVerts;
#define CZ(i) (*(const f32*)(clip + (i) * 0x28 + 8))
    f32 depth = ((CZ(i0) + CZ(i1)) + CZ(i2)) * (1.0f / 3.0f);
#undef CZ
    SortNode* nodes = g_sortNodes;
    s16 si = g_sortHead;
    if (si == -1) {
        nodes[0].depth = depth;
        nodes[0].prev = -1;
        nodes[0].next = -1;
        s16 di = g_sortCount;
        nodes[0].i0 = i0;
        nodes[0].i1 = i1;
        nodes[0].i2 = i2;
        nodes[0].textured = textured;
        g_sortHead = di;
        g_sortTail = 0;
        g_sortCount = di + 1;
        return;
    }
    u32 dir = g_sortDir;
    s16 bx;
    s16 di;
    if (dir ^ (u32)!(depth >= nodes[si].depth)) {
        do {
            bx = si;
            si = nodes[si].next;
            if (si == -1)
                break;
        } while (dir ^ (u32)!(depth >= nodes[si].depth));
        di = g_sortCount;
        SortNode* n = &nodes[di];
        n->depth = depth;
        n->i0 = i0;
        n->i1 = i1;
        n->i2 = i2;
        n->textured = textured;
        n->prev = bx;
        n->next = si;
        if (si != -1)
            nodes[si].prev = di;
        else
            g_sortTail = di;
        nodes[bx].next = di;
    } else {
        do {
            bx = si;
            si = nodes[si].prev;
            if (si == -1)
                break;
        } while (dir ^ (u32)(depth >= nodes[si].depth));
        di = g_sortCount;
        SortNode* n = &nodes[di];
        n->depth = depth;
        n->i0 = i0;
        n->i1 = i1;
        n->i2 = i2;
        n->textured = textured;
        n->next = bx;
        n->prev = si;
        if (si != -1)
            nodes[si].next = di;
        nodes[bx].prev = di;
    }
    g_sortHead = di;
    g_sortCount = di + 1;
}
RE_HOOK(0x0057b1e0, d3d_SortInsert);

// 0057ad80 DLOP_HEIGHTMAP (ECX = command body at +4, EDX = textured): builds an n x n vertex grid
// (hmap_BuildGrid / hmap_GenerateGrid fill the g_hmap* buffers from the 8-bit height data), transforms it,
// writes the vertex colours (and raw uv for textured), then queues the grid triangles plus edge "skirt"
// triangles in the sorted list and draws them back to front. With the cull flag (0x4) the skirt triangles
// (textured = 1 in the list) are drawn with culling off.
void __fastcall d3d_DrawHeightmap(u32* cmd, u8 textured)
{
    u8* c = (u8*)cmd;
    f32 scales[5];
    const u16* sp = (const u16*)(c + 0x16);
    for (int i = 0; i < 5; i++)
        scales[i] = (f32)sp[i] * (1.0f / 65536.0f);   // 0x5e2ebc
    hmap_BuildGrid(*(u32*)(c + 0x24), *(u32*)(c + 0x28), c + 0x10, scales, c[0x15], *(u16*)(c + 0x20));
    const f32 k = (1.0f / 256.0f);   // 0x5e2ea0
    s32 count = hmap_GenerateGrid(*(s16*)(c + 0x22), *(s16*)(c + 8) * k, *(s16*)(c + 0xa) * k,
                                  *(s16*)(c + 0xc) * k);
    d3d_TransformVertices(g_hmapVerts, count, 1);

    s32 n = g_hmapGridN;
    D3DTLVERTEX* tl = g_d3d.tlVerts;
    u8* clip = g_d3d.clipVerts;
    s32 v = 0;
    for (s32 j = n - 1; j >= 0; j--) {
        for (s32 i = 0; i < n; i++, v++) {
            const f32* col = g_hmapColors + v * 4;
            u8* cb = (u8*)&tl[v].color;
            cb[3] = (u8)lrintf(col[3]);
            cb[0] = (u8)lrintf(col[2]);
            cb[1] = (u8)lrintf(col[1]);
            cb[2] = (u8)lrintf(col[0]);
            if (textured) {
                f32* uv = (f32*)(clip + v * 0x28 + 0x10);
                uv[0] = ((f32)i / (f32)(n - 1) + g_d3d.uOffset) * g_d3d.uScale;
                uv[1] = ((f32)j / (f32)(n - 1) + g_d3d.vOffset) * g_d3d.vScale;
            }
        }
    }

    g_sortHead = -1;
    g_sortDir = (u8)(~c[0x2e] & 1);
    g_sortCount = 0;
    for (s32 y = 0; y < n - 1; y++) {
        for (s32 x = 0; x < n - 1; x++) {
            s32 s = n * y + x;
            d3d_SortInsert(s, s + 1, n + s + 1, 0);
            d3d_SortInsert(s, n + s + 1, n + s, 0);
        }
    }
    u8 sel = c[0x10];
    if (sel != c[0x13]) {
        for (s32 s = 1; s < n - 1; s += 2)
            d3d_SortInsert(s - 1, s + 1, s, 1);
    }
    if (sel != c[0x14]) {
        if (n - 1 > 1) {
            s32 s = (n - 1) * n + 1;
            for (s32 e = 1; e < n - 1; e += 2, s += 2)
                d3d_SortInsert(s, s + 1, s - 1, 1);
        }
    }
    if (sel != c[0x11]) {
        s32 s = n;
        for (s32 e = 1; e < n - 1; e += 2, s += 2 * n)
            d3d_SortInsert(s - n, s, s + n, 1);
    }
    if (sel != c[0x12]) {
        s32 s = 2 * n - 1;
        for (s32 e = 1; e < n - 1; e += 2, s += 2 * n)
            d3d_SortInsert(s, s + n, s - n, 1);
    }

    g_sortHead = g_sortTail;
    SortNode* nodes = g_sortNodes;
    if (g_d3d.flags & 4) {
        u8 culling = 1;
        do {
            SortNode* nd = &nodes[g_sortHead];
            if (nd->textured) {
                if (culling) {
                    g_d3d.device->lpVtbl->SetRenderState(g_d3d.device, D3DRS_CULLMODE, 1);
                    culling = 0;
                }
            } else if (!culling) {
                g_d3d.device->lpVtbl->SetRenderState(g_d3d.device, D3DRS_CULLMODE, 2);
                culling = 1;
            }
            d3d_DrawTriangle(nd->i0, nd->i1, nd->i2, textured, 1);
            g_sortHead = nodes[g_sortHead].prev;
        } while (g_sortHead != -1);
        if (!culling)
            g_d3d.device->lpVtbl->SetRenderState(g_d3d.device, D3DRS_CULLMODE, 2);
    } else {
        do {
            SortNode* nd = &nodes[g_sortHead];
            d3d_DrawTriangle(nd->i0, nd->i1, nd->i2, textured, 1);
            g_sortHead = nodes[g_sortHead].prev;
        } while (g_sortHead != -1);
    }
}
RE_HOOK(0x0057ad80, d3d_DrawHeightmap);
