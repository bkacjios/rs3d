// Direct3D 6 backend: vertex transform, projection and the 2D rectangle / triangle draw ops
// (0x005796b0..0x00579f40). Ported from the disassembly.
#include <math.h>
#include <string.h>
#include "re/hook.h"
#include "dx_glue/d3d.h"
#include "dx_glue/menu_scale.h"   // RE_ENHANCEMENTS: menus at the chosen resolution

#define g_halWidth     RE_GLOBAL(0x007907e0, s16)
#define g_halHeight    RE_GLOBAL(0x007907e2, s16)
#define g_halBorderTop RE_GLOBAL(0x007907e4, s16)
#define g_clipMatrix   RE_ARRAY(0x006d18b0, f32)          // 4x4 row-major, built by DLOP_LOAD_MATRIX
#define g_d3dTriCount  RE_GLOBAL(0x0073d7b4, u32)          // triangles submitted (stats)
#define g_rectVerts    RE_ARRAY(0x006d18f8, D3DTLVERTEX)   // [4] scratch for DrawRect2D
#define g_triVerts     RE_ARRAY(0x006d1520, D3DTLVERTEX)   // [4] scratch for DrawTriangle/DrawQuad
#define g_clipTri      RE_ARRAY(0x006d1978, u32)           // [3] vertex indices handed to d3d_ClipTriangle
#define g_clipListB    RE_ARRAY(0x006d19a0, u32)           // second ping-pong index list of the clipper
#define g_clipOut      RE_ARRAY(0x006d19c8, D3DTLVERTEX)   // clipped polygon handed to DrawPrimitive (fan)

// Clip-space vertex, 0x28 bytes, g_menuScaleD3D.clipVerts[] (written by d3d_TransformVertices, uv by the Op* handlers).
typedef struct D3DClipVert {
    f32 x, y, z, w;        /* +0x00 clip-space position */
    f32 u, v;              /* +0x10 texture coordinates (raw, before the material uv scale) */
    f32 ndcX, ndcY;        /* +0x18 x/w, y/w */
    f32 invW;              /* +0x20 */
    u8  code;              /* +0x24 outcode, see d3d_ProjectVertex */
    u8  pad[3];
} D3DClipVert;

enum { D3DF_FIXED_DEPTH = 0x01, D3DF_FOG = 0x08 };
enum { D3DFVF_TLVERTEX_ = 0x1c4, D3DDP_NOCLIP_NOLIGHT_ = 0x1c, D3DPT_TRIANGLELIST_ = 4, D3DPT_TRIANGLEFAN_ = 6 };

// The original stores the crossing position as a float before using it; gcc would keep it unrounded in an x87 register.
#ifdef __i386__
#define CLIP_F32(x) ({ volatile f32 r_ = (f32)(x); r_; })
#else
#define CLIP_F32(x) ((f32)(x))
#endif

// 00581510 (src/hal/light.c): software lighting of up to 4 vertices into out[4 per vertex] (r,g,b,a floats 0..255).
// ECX = out, EDX = vtx index array, stack: rgba (vertex colours from the command), nrm index array, polyFlags.
void __fastcall light_ShadeVertices(f32* out, const u16* vtx, const void* rgba, const u16* nrm, u32 polyFlags);
void __fastcall d3d_ClipTriangle(u8 textured, u8 gouraud);

static inline s32 Bits(f32 f)
{
    s32 i;
    memcpy(&i, &f, 4);
    return i;
}

// 005798d0: perspective divide + viewport mapping of one clip vertex into a D3DTLVERTEX.
// The outcode is computed by comparing the float bit patterns as signed ints: 1 = z > 1.0, 0x20 = z < 0
// (then x/y are not tested), 2 = x > w, 4 = -x > w, 8 = y > w, 0x10 = -y > w. Vertices with an outcode are
// not projected. Fog goes into the specular alpha (255 = none).
void __cdecl d3d_ProjectVertex(D3DTLVERTEX* out, D3DClipVert* c)
{
    s32 z = Bits(c->z), w = Bits(c->w), x = Bits(c->x), y = Bits(c->y);
    u8 code;
    if (z > Bits(1.0f)) {
        code = 1;
    } else if (z < 0) {
        c->code = 0x20;
        return;
    } else {
        code = 0;
    }
    if (x > w)
        code |= 2;
    else if ((x ^ (s32)0x80000000) > w)
        code |= 4;
    if (y > w)
        code |= 8;
    else if ((y ^ (s32)0x80000000) > w)
        code |= 0x10;
    c->code = code;
    if (code)
        return;

    f32 inv = 1.0f / c->w;
    c->ndcX = inv * c->x;
    c->ndcY = inv * c->y;
    out->sx = c->ndcX * g_menuScaleD3D.halfWidth + g_menuScaleD3D.screenX;
    out->sy = c->ndcY * g_menuScaleD3D.halfHeight + g_menuScaleD3D.screenY;
    if (g_menuScaleD3D.flags & D3DF_FIXED_DEPTH) {
        out->rhw = g_menuScaleD3D.fixedRhw;
        out->sz = g_menuScaleD3D.fixedZ;
    } else {
        out->rhw = inv;
        out->sz = c->z;
    }
    c->invW = inv;
    if ((g_menuScaleD3D.flags & D3DF_FOG) && g_menuScaleD3D.vertexFog) {
        s32 oz = Bits(out->sz);
        u8 alpha;
        if (Bits(g_menuScaleD3D.fogStartZ) > oz)
            alpha = 0xff;
        else if (Bits(g_menuScaleD3D.fogEndZ) < oz)
            alpha = 0;
        else
            alpha = (u8)lrint((double)(255.0f - (out->sz - g_menuScaleD3D.fogStartZ) * g_menuScaleD3D.fogScale));
        ((u8*)out)[0x17] = alpha;
    }
}
RE_HOOK(0x005798D0, d3d_ProjectVertex);

// 005796b0: transform and project `count` model vertices (s16 x,y,z,pad scaled by 1/256, or f32 xyz) into
// g_menuScaleD3D.clipVerts / tlVerts with the current clip matrix (rows = output components). Sets numVerts.
void __cdecl d3d_TransformVertices(void* verts, u32 count, u8 isFloat)
{
    const f32* m = g_clipMatrix;
    D3DClipVert* clip = (D3DClipVert*)g_menuScaleD3D.clipVerts;
    D3DTLVERTEX* tl = g_menuScaleD3D.tlVerts;
    const f32* fv = verts;
    const s16* sv = verts;
    for (u32 i = 0; i < count; i++) {
        f32 x, y, z;
        if (isFloat) {
            x = fv[0]; y = fv[1]; z = fv[2];
            fv += 3;
        } else {
            x = sv[0] * (1.0f / 256.0f);
            y = sv[1] * (1.0f / 256.0f);
            z = sv[2] * (1.0f / 256.0f);
            sv += 4;
        }
        clip->x = (x * m[0] + y * m[1]) + (z * m[2] + m[3]);
        clip->y = (x * m[4] + y * m[5]) + (z * m[6] + m[7]);
        clip->z = (x * m[8] + y * m[9]) + (z * m[10] + m[11]);
        clip->w = (x * m[12] + y * m[13]) + (z * m[14] + m[15]);
        d3d_ProjectVertex(tl, clip);
        clip++;
        tl++;
    }
    g_menuScaleD3D.numVerts = count;
}
RE_HOOK(0x005796B0, d3d_TransformVertices);

// 00579a30 DLOP_RECT2D: screen-space textured rectangle (triangle fan), clipped to the visible area
// (0..width, 0..height); uv is clipped proportionally. rgba = r,g,b,a bytes. y is offset by the top border.
void __fastcall d3d_DrawRect2D(u8* rgba, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1)
{
    if (x0 < 0.0f) {
        if (x1 < 0.0f)
            return;
        u0 = (1.0f - x1 / (x1 - x0)) * (u1 - u0) + u0;
        x0 = 0.0f;
    } else {
        f32 w = g_halWidth;
        if (!(x1 <= w)) {
            if (!(x0 <= w))
                return;
            u1 = (w - x0) * (u1 - u0) / (x1 - x0) + u0;
            x1 = w;
        }
    }
    if (y0 < 0.0f) {
        if (y1 < 0.0f)
            return;
        v0 = (1.0f - y1 / (y1 - y0)) * (v1 - v0) + v0;
        y0 = 0.0f;
    } else {
        f32 h = g_halHeight;
        if (!(y1 <= h)) {
            if (!(y0 <= h))
                return;
            v1 = (h - y0) * (v1 - v0) / (y1 - y0) + v0;
            y1 = h;
        }
    }

    D3DTLVERTEX* q = g_rectVerts;
    f32 top = g_halBorderTop;
    q[0].sx = x0; q[1].sx = x1; q[2].sx = x1; q[3].sx = x0;
    q[0].sy = top + y0; q[1].sy = top + y0;
    q[2].sy = top + y1; q[3].sy = top + y1;
    q[0].tu = (g_menuScaleD3D.uOffset + u0) * g_menuScaleD3D.uScale;
    q[0].tv = (g_menuScaleD3D.vOffset + v0) * g_menuScaleD3D.vScale;
    q[1].tu = (g_menuScaleD3D.uOffset + u1) * g_menuScaleD3D.uScale;
    q[1].tv = q[0].tv;
    q[2].tu = q[1].tu;
    q[2].tv = (g_menuScaleD3D.vOffset + v1) * g_menuScaleD3D.vScale;
    q[3].tu = q[0].tu;
    q[3].tv = q[2].tv;
    for (int i = 0; i < 4; i++) {
        q[i].sz = g_menuScaleD3D.fixedZ;
        q[i].rhw = g_menuScaleD3D.fixedRhw;
        u8* c = (u8*)&q[i].color;   // B, G, R, A in memory
        c[2] = rgba[0];
        c[1] = rgba[1];
        c[0] = rgba[2];
        c[3] = g_menuScaleD3D.invertAlpha ? (u8)(0xff - rgba[3]) : rgba[3];
    }
    menuScale_Verts(q, 4);
    g_menuScaleD3D.device->lpVtbl->DrawPrimitive(g_menuScaleD3D.device, D3DPT_TRIANGLEFAN_, D3DFVF_TLVERTEX_, q, 4,
                                        D3DDP_NOCLIP_NOLIGHT_);
}
RE_HOOK(0x00579A30, d3d_DrawRect2D);

// 00579d80: draw triangle (i0,i1,i2) of the loaded vertices. Fully inside: copy the three TL vertices to a
// scratch list (with uv for textured) and DrawPrimitive; fully outside one plane: dropped; else clipped by
// d3d_ClipTriangle. gouraud = 0: colours replaced by the flat colour. (The conv name `cull` was wrong:
// OpTriG passes 1, the flat ops 0.)
void __fastcall d3d_DrawTriangle(u32 i0, u32 i1, u32 i2, u8 textured, u8 gouraud)
{
    g_d3dTriCount++;
    i0 &= 0xffff;
    i1 &= 0xffff;
    i2 &= 0xffff;
    D3DClipVert* clip = (D3DClipVert*)g_menuScaleD3D.clipVerts;
    D3DClipVert *a = &clip[i0], *b = &clip[i1], *c = &clip[i2];
    if ((a->code | b->code | c->code) != 0) {
        if (a->code & b->code & c->code)
            return;
        g_clipTri[0] = i0;
        g_clipTri[1] = i1;
        g_clipTri[2] = i2;
        d3d_ClipTriangle(textured, gouraud);
        return;
    }
    D3DTLVERTEX* tl = g_menuScaleD3D.tlVerts;
    D3DTLVERTEX* t = g_triVerts;
    t[0] = tl[i0];
    t[1] = tl[i1];
    t[2] = tl[i2];
    if (textured) {
        t[0].tu = (g_menuScaleD3D.uOffset + a->u) * g_menuScaleD3D.uScale;
        t[0].tv = (g_menuScaleD3D.vOffset + a->v) * g_menuScaleD3D.vScale;
        t[1].tu = (g_menuScaleD3D.uOffset + b->u) * g_menuScaleD3D.uScale;
        t[1].tv = (g_menuScaleD3D.vOffset + b->v) * g_menuScaleD3D.vScale;
        t[2].tu = (g_menuScaleD3D.uOffset + c->u) * g_menuScaleD3D.uScale;
        t[2].tv = (g_menuScaleD3D.vOffset + c->v) * g_menuScaleD3D.vScale;
    }
    if (!gouraud)
        t[0].color = t[1].color = t[2].color = g_menuScaleD3D.flatColor;
    menuScale_Verts(t, 3);
    g_menuScaleD3D.device->lpVtbl->DrawPrimitive(g_menuScaleD3D.device, D3DPT_TRIANGLELIST_, D3DFVF_TLVERTEX_, t, 3,
                                        D3DDP_NOCLIP_NOLIGHT_);
}
RE_HOOK(0x00579D80, d3d_DrawTriangle);

void __fastcall d3d_DrawTriangle(u32 i0, u32 i1, u32 i2, u8 textured, u8 gouraud);
void __fastcall d3d_DrawQuad(u32 i0, u32 i1, u32 i2, u32 i3, u8 textured, u8 gouraud);

// 0057a4a0: write the vertex colours (ARGB bytes B,G,R,A at +0x10..+0x13) of the 3 or 4 TL vertices of a polygon.
// polyFlags: 0x40 lit (with lighting on, colours come from light_ShadeVertices), 0x8 quad, 0x2 per-vertex alpha
// (used for unlit polygons; lit polygons always take the lit alpha). With invertAlpha the alpha is 255 - a.
void __fastcall d3d_SetVertexColors(D3DTLVERTEX** verts, u32* rgba, u32 polyFlags, u16* vtx, u16* nrm)
{
    f32 buf[16];   // 0x40 bytes
    int n = (polyFlags & 8) ? 4 : 3;
    if (g_menuScaleD3D.lightingOn && (polyFlags & 0x40)) {
        light_ShadeVertices(buf, vtx, rgba, nrm, polyFlags);
        for (int k = n - 1; k >= 0; k--) {
            u8* c = (u8*)&verts[k]->color;
            c[2] = (u8)(int)buf[4 * k];
            c[1] = (u8)(int)buf[4 * k + 1];
            c[0] = (u8)(int)buf[4 * k + 2];
            c[3] = (u8)(int)(g_menuScaleD3D.invertAlpha ? 255.0f - buf[4 * k + 3] : buf[4 * k + 3]);
        }
        return;
    }
    const u8* src = (const u8*)rgba;
    if (polyFlags & 2) {
        for (int k = 0; k < n; k++)
            ((u8*)&verts[k]->color)[3] = g_menuScaleD3D.invertAlpha ? (u8)(0xff - src[4 * k + 3]) : src[4 * k + 3];
    }
    for (int k = 0; k < n; k++) {
        u8* c = (u8*)&verts[k]->color;
        c[2] = src[4 * k];
        c[1] = src[4 * k + 1];
        c[0] = src[4 * k + 2];
    }
}
RE_HOOK(0x0057A4A0, d3d_SetVertexColors);

// 0057a850: flat colour of a polygon into g_menuScaleD3D.flatColor (lit when lighting is on and polyFlags & 0x40).
void __fastcall d3d_SetFlatColor(u32* rgba, u32 polyFlags, u16* vtx, u16* nrm)
{
    f32 buf[4];   // 0x10 bytes
    u8* c = (u8*)&g_menuScaleD3D.flatColor;
    if (g_menuScaleD3D.lightingOn && (polyFlags & 0x40)) {
        light_ShadeVertices(buf, vtx, rgba, nrm, polyFlags);
        c[2] = (u8)(int)buf[0];
        c[1] = (u8)(int)buf[1];
        c[0] = (u8)(int)buf[2];
        c[3] = (u8)(int)(g_menuScaleD3D.invertAlpha ? 255.0f - buf[3] : buf[3]);
        return;
    }
    const u8* src = (const u8*)rgba;
    c[2] = src[0];
    c[1] = src[1];
    c[0] = src[2];
    c[3] = g_menuScaleD3D.invertAlpha ? (u8)(0xff - src[3]) : src[3];
}
RE_HOOK(0x0057A850, d3d_SetFlatColor);

// 00579d10 DLOP_TRI_G / DLOP_TRI_F (the original uses this for the 0x14-byte flat triangle too): set the three
// vertex colours (lit or from the command), then draw as a gouraud triangle.
void __fastcall d3d_OpTriG(HalDLTri* cmd)
{
    D3DTLVERTEX* tl = g_menuScaleD3D.tlVerts;
    D3DTLVERTEX* p[3] = { &tl[cmd->v[0]], &tl[cmd->v[1]], &tl[cmd->v[2]] };
    d3d_SetVertexColors(p, cmd->rgba, cmd->polyFlags, cmd->v, cmd->n);
    d3d_DrawTriangle(cmd->v[0], cmd->v[1], cmd->v[2], 0, 1);
}
RE_HOOK(0x00579D10, d3d_OpTriG);

// Load per-vertex uv from the command into the clip vertices of the polygon (texture coordinates are written
// at ClipVert +0x10/+0x14 and scaled by the material when the triangle is built).
static void LoadUV(const u16* idx, const f32* uv, int n)
{
    D3DClipVert* clip = (D3DClipVert*)g_menuScaleD3D.clipVerts;
    for (int i = 0; i < n; i++) {
        clip[idx[i]].u = uv[2 * i];
        clip[idx[i]].v = uv[2 * i + 1];
    }
}

// 0057a730 DLOP_TRI_GT
void __fastcall d3d_OpTriGT(HalDLTriTex* cmd)
{
    D3DTLVERTEX* tl = g_menuScaleD3D.tlVerts;
    D3DTLVERTEX* p[3] = { &tl[cmd->tri.v[0]], &tl[cmd->tri.v[1]], &tl[cmd->tri.v[2]] };
    d3d_SetVertexColors(p, cmd->tri.rgba, cmd->tri.polyFlags, cmd->tri.v, cmd->tri.n);
    LoadUV(cmd->tri.v, &cmd->uv[0][0], 3);
    d3d_DrawTriangle(cmd->tri.v[0], cmd->tri.v[1], cmd->tri.v[2], 1, 1);
}
RE_HOOK(0x0057A730, d3d_OpTriGT);

// 0057a7e0 DLOP_TRI_FT: the normal indices are passed from +0xe (the pad field), as in the original.
void __fastcall d3d_OpTriFT(HalDLTriFlatTex* cmd)
{
    d3d_SetFlatColor(&cmd->tri.rgba, cmd->tri.polyFlags, cmd->tri.v, (u16*)((u8*)cmd + 0xe));
    LoadUV(cmd->tri.v, &cmd->uv[0][0], 3);
    d3d_DrawTriangle(cmd->tri.v[0], cmd->tri.v[1], cmd->tri.v[2], 1, 0);
}
RE_HOOK(0x0057A7E0, d3d_OpTriFT);

// 0057a9b0: quad (fan v0 v1 v2 v3). Same cases as d3d_DrawTriangle; a clipped quad is split into the
// triangles (i0,i1,i2) and (i0,i2,i3). The triangle counter advances by 2.
void __fastcall d3d_DrawQuad(u32 i0, u32 i1, u32 i2, u32 i3, u8 textured, u8 gouraud)
{
    g_d3dTriCount += 2;
    i0 &= 0xffff;
    i1 &= 0xffff;
    i2 &= 0xffff;
    i3 &= 0xffff;
    D3DClipVert* clip = (D3DClipVert*)g_menuScaleD3D.clipVerts;
    D3DClipVert *a = &clip[i0], *b = &clip[i1], *c = &clip[i2], *d = &clip[i3];
    if ((a->code | b->code | c->code | d->code) != 0) {
        if (a->code & b->code & c->code & d->code)
            return;
        g_clipTri[0] = i0;
        g_clipTri[1] = i1;
        g_clipTri[2] = i2;
        d3d_ClipTriangle(textured, gouraud);
        g_clipTri[0] = i0;
        g_clipTri[1] = i2;
        g_clipTri[2] = i3;
        d3d_ClipTriangle(textured, gouraud);
        return;
    }
    D3DTLVERTEX* tl = g_menuScaleD3D.tlVerts;
    D3DTLVERTEX* t = g_triVerts;
    t[0] = tl[i0];
    t[1] = tl[i1];
    t[2] = tl[i2];
    t[3] = tl[i3];
    if (textured) {
        t[0].tu = (g_menuScaleD3D.uOffset + a->u) * g_menuScaleD3D.uScale;
        t[0].tv = (g_menuScaleD3D.vOffset + a->v) * g_menuScaleD3D.vScale;
        t[1].tu = (g_menuScaleD3D.uOffset + b->u) * g_menuScaleD3D.uScale;
        t[1].tv = (g_menuScaleD3D.vOffset + b->v) * g_menuScaleD3D.vScale;
        t[2].tu = (g_menuScaleD3D.uOffset + c->u) * g_menuScaleD3D.uScale;
        t[2].tv = (g_menuScaleD3D.vOffset + c->v) * g_menuScaleD3D.vScale;
        t[3].tu = (g_menuScaleD3D.uOffset + d->u) * g_menuScaleD3D.uScale;
        t[3].tv = (g_menuScaleD3D.vOffset + d->v) * g_menuScaleD3D.vScale;
    }
    if (!gouraud)
        t[0].color = t[1].color = t[2].color = t[3].color = g_menuScaleD3D.flatColor;
    menuScale_Verts(t, 4);
    g_menuScaleD3D.device->lpVtbl->DrawPrimitive(g_menuScaleD3D.device, D3DPT_TRIANGLEFAN_, D3DFVF_TLVERTEX_, t, 4,
                                        D3DDP_NOCLIP_NOLIGHT_);
}
RE_HOOK(0x0057A9B0, d3d_DrawQuad);

static void QuadTL(D3DTLVERTEX** p, const u16* v)
{
    D3DTLVERTEX* tl = g_menuScaleD3D.tlVerts;
    for (int i = 0; i < 4; i++)
        p[i] = &tl[v[i]];
}

// 0057a920 DLOP_QUAD_G
void __fastcall d3d_OpQuadG(HalDLQuad* cmd)
{
    D3DTLVERTEX* p[4];
    QuadTL(p, cmd->v);
    d3d_SetVertexColors(p, cmd->rgba, cmd->polyFlags, cmd->v, cmd->n);
    d3d_DrawQuad(cmd->v[0], cmd->v[1], cmd->v[2], cmd->v[3], 0, 1);
}
RE_HOOK(0x0057A920, d3d_OpQuadG);

// 0057ac10 DLOP_QUAD_F
void __fastcall d3d_OpQuadF(HalDLQuadFlat* cmd)
{
    d3d_SetFlatColor(&cmd->rgba, cmd->polyFlags, cmd->v, &cmd->n);
    d3d_DrawQuad(cmd->v[0], cmd->v[1], cmd->v[2], cmd->v[3], 0, 0);
}
RE_HOOK(0x0057AC10, d3d_OpQuadF);

// 0057ac50 DLOP_QUAD_GT
void __fastcall d3d_OpQuadGT(HalDLQuadTex* cmd)
{
    D3DTLVERTEX* p[4];
    QuadTL(p, cmd->quad.v);
    d3d_SetVertexColors(p, cmd->quad.rgba, cmd->quad.polyFlags, cmd->quad.v, cmd->quad.n);
    LoadUV(cmd->quad.v, &cmd->uv[0][0], 4);
    d3d_DrawQuad(cmd->quad.v[0], cmd->quad.v[1], cmd->quad.v[2], cmd->quad.v[3], 1, 1);
}
RE_HOOK(0x0057AC50, d3d_OpQuadGT);

// 0057ad10 DLOP_QUAD_FT
void __fastcall d3d_OpQuadFT(HalDLQuadFlatTex* cmd)
{
    d3d_SetFlatColor(&cmd->quad.rgba, cmd->quad.polyFlags, cmd->quad.v, &cmd->quad.n);
    LoadUV(cmd->quad.v, &cmd->uv[0][0], 4);
    d3d_DrawQuad(cmd->quad.v[0], cmd->quad.v[1], cmd->quad.v[2], cmd->quad.v[3], 1, 0);
}
RE_HOOK(0x0057AD10, d3d_OpQuadFT);

// 00579f40: Sutherland-Hodgman clip of the triangle g_clipTri[0..2] (clip-vertex indices, list terminated by -1)
// against the six planes given by the outcode bits {0x20 z<0, 2 x>w, 4 -x>w, 8 y>w, 0x10 -y>w, 1 z>1}, ping-ponging
// between index lists A (0x6d1978) and B (0x6d19a0, 10 entries each). Crossing edges create new vertices at
// index n = g_menuScaleD3D.numVerts++ (numVerts itself is not written back); the intersection is computed from the inside
// vertex P towards the outside vertex Q. gouraud: colour bytes interpolated (round to nearest); textured: raw uv
// interpolated. New vertices are projected with d3d_ProjectVertex. The result is drawn as a triangle fan.
void __fastcall d3d_ClipTriangle(u8 textured, u8 gouraud)
{
    static const u8 planeBits[6] = {0x20, 2, 4, 8, 0x10, 1};   // 0x63c1d4
    D3DClipVert* const clip = (D3DClipVert*)g_menuScaleD3D.clipVerts;
    D3DTLVERTEX* const tl = g_menuScaleD3D.tlVerts;
    u32* const listA = g_clipTri;
    u32* const listB = g_clipListB;
    u32 n = g_menuScaleD3D.numVerts;   // next free vertex index
    u32 count = 0;
    u32* dst = listA;

    listA[3] = 0xffffffff;
    for (int plane = 0; plane < 6; plane++) {
        u8 bit = planeBits[plane];
        u32* src = (plane & 1) ? listB : listA;
        dst = (plane & 1) ? listA : listB;
        if (src[0] == 0xffffffff)
            return;
        count = 0;
        const u32* p = src;
        u32 cur = src[0];
        D3DClipVert* cc = &clip[cur];
        D3DTLVERTEX* ct = &tl[cur];
        do {
            if (!(cc->code & bit))
                dst[count++] = cur;
            u32 nxt = *++p;
            if (nxt == 0xffffffff)
                nxt = src[0];
            D3DClipVert* nc = &clip[nxt];
            D3DTLVERTEX* nt = &tl[nxt];
            if ((nc->code ^ cc->code) & bit) {
                dst[count++] = n;
                D3DClipVert* nv = &clip[n];
                D3DTLVERTEX* nvt = &tl[n];
                n++;
                // P = inside vertex, Q = outside vertex (edge direction normalised)
                D3DClipVert *P, *Q;
                D3DTLVERTEX *pt, *qt;
                if (cc->code & bit) {
                    P = nc; Q = cc; pt = nt; qt = ct;
                } else {
                    P = cc; Q = nc; pt = ct; qt = nt;
                }
                f32 t = 0.0f;
                switch (bit) {
                case 0x20:   // z = 0
                    t = CLIP_F32((-P->z) / (Q->z - P->z));
                    nv->x = (Q->x - P->x) * t + P->x;
                    nv->y = (Q->y - P->y) * t + P->y;
                    nv->z = 0.0f;
                    nv->w = (Q->w - P->w) * t + P->w;
                    break;
                case 1:      // z = 1
                    t = CLIP_F32((1.0f - P->z) / (Q->z - P->z));
                    nv->x = (Q->x - P->x) * t + P->x;
                    nv->y = (Q->y - P->y) * t + P->y;
                    nv->z = 1.0f;
                    nv->w = (Q->w - P->w) * t + P->w;
                    break;
                case 2: {    // x = w
                    f32 a = Q->w - P->w;
                    t = CLIP_F32((P->w - P->x) / ((Q->x - P->x) - a));
                    nv->w = a * t + P->w;
                    nv->x = nv->w;
                    nv->y = (Q->y - P->y) * t + P->y;
                    nv->z = (Q->z - P->z) * t + P->z;
                    break;
                }
                case 4: {    // x = -w
                    f32 a = Q->w - P->w;
                    t = CLIP_F32((P->w + P->x) / ((P->x - Q->x) - a));
                    nv->w = a * t + P->w;
                    nv->x = -nv->w;
                    nv->y = (Q->y - P->y) * t + P->y;
                    nv->z = (Q->z - P->z) * t + P->z;
                    break;
                }
                case 8: {    // y = w
                    f32 a = Q->w - P->w;
                    t = CLIP_F32((P->w - P->y) / ((Q->y - P->y) - a));
                    nv->x = (Q->x - P->x) * t + P->x;
                    nv->w = a * t + P->w;
                    nv->y = nv->w;
                    nv->z = (Q->z - P->z) * t + P->z;
                    break;
                }
                case 0x10: { // y = -w
                    f32 a = Q->w - P->w;
                    t = CLIP_F32((P->w + P->y) / ((P->y - Q->y) - a));
                    nv->x = (Q->x - P->x) * t + P->x;
                    nv->w = a * t + P->w;
                    nv->y = -nv->w;
                    nv->z = (Q->z - P->z) * t + P->z;
                    break;
                }
                default:     // unreachable; the original leaves the position unwritten and t stale
                    break;
                }
                if (gouraud) {
                    // colour bytes B,G,R,A at +0x10..+0x13: P + (Q - P) * t, rounded to nearest
                    const u8* pc = (const u8*)&pt->color;
                    const u8* qc = (const u8*)&qt->color;
                    u8* oc = (u8*)&nvt->color;
                    static const u8 order[4] = {2, 1, 0, 3};
                    for (int k = 0; k < 4; k++) {
                        int o = order[k];
                        int d = (int)qc[o] - (int)pc[o];
                        oc[o] = (u8)((int)lrintf((f32)d * t) + pc[o]);
                    }
                }
                if (textured) {
                    nv->u = (Q->u - P->u) * t + P->u;
                    nv->v = (Q->v - P->v) * t + P->v;
                }
                d3d_ProjectVertex(nvt, nv);
            }
            cur = nxt;
            cc = nc;
            ct = nt;
        } while (*p != 0xffffffff);
        dst[count] = 0xffffffff;
    }
    if (count == 0)
        return;

    if (textured) {
        for (u32 i = 0; i < count; i++) {
            D3DClipVert* c = &clip[dst[i]];
            D3DTLVERTEX* t = &tl[dst[i]];
            t->tu = (g_menuScaleD3D.uOffset + c->u) * g_menuScaleD3D.uScale;
            t->tv = (g_menuScaleD3D.vOffset + c->v) * g_menuScaleD3D.vScale;
            if (!gouraud)
                t->color = g_menuScaleD3D.flatColor;
        }
    } else if (!gouraud) {
        for (u32 i = 0; i < count; i++)
            tl[dst[i]].color = g_menuScaleD3D.flatColor;
    }
    for (u32 i = 0; i < count; i++)
        g_clipOut[i] = tl[dst[i]];
    menuScale_Verts(g_clipOut, count);
    g_menuScaleD3D.device->lpVtbl->DrawPrimitive(g_menuScaleD3D.device, D3DPT_TRIANGLEFAN_, D3DFVF_TLVERTEX_, g_clipOut, count,
                                        D3DDP_NOCLIP_NOLIGHT_);
}
RE_HOOK(0x00579F40, d3d_ClipTriangle);
