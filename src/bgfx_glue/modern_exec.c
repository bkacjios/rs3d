// RE_MODERN_RENDERER: runs the display lists. Transform, clipping, lighting, fog and states follow dx_glue/d3d_exec.c,
// d3d_draw.c and d3d_sort.c; instead of drawing, the triangles are collected in runs of equal states, which modern_dev.c
// gives to bgfx. Differences from the Direct3D 6 driver: no limits of old cards (there is always a z buffer, additive
// blending and an alpha test) and no dithering. Polygons at a real depth go to the GPU in clip space: it divides, clips,
// maps them to the screen and works out the fog (vs_game.sc). Those at a fixed depth (2D, sky) are still clipped and
// projected here, as the original does.
//
// Lighting (option on the video page): light_ShadeVertices here, as the original; or on the GPU per vertex or per pixel. Then
// the polygon carries the colour before lighting, the position and normal that light_ShadeVertices would read, and the row
// of the light texture with the lights of that moment (light_PackForGpu). The original keeps its sums per normal, so a
// point light gives every corner with that normal the result of the first one; the GPU lights each corner (or pixel) where
// it is. Fixed depths are still lit here.
#ifdef RE_MODERN_RENDERER
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"

#define g_halWidth      RE_GLOBAL(0x007907e0, s16)
#define g_halHeight     RE_GLOBAL(0x007907e2, s16)
#define g_halBorderTop  RE_GLOBAL(0x007907e4, s16)
#define g_halModeHeight RE_GLOBAL(0x007907e6, s16)
#define g_halMaterials  RE_ARRAY(0x0079ae80, HalMaterial)
#define g_hmapGridN     RE_GLOBAL(0x0072b574, u16)
#define g_hmapColors    RE_GLOBAL(0x0072b564, f32*)
#define g_hmapVerts     RE_GLOBAL(0x0072b56c, f32*)

void hal_TimerStartRender(void);
void hal_TimerStopRender(void);
void __fastcall hal_Mtx44MulMtx(HalMatrix44* proj, HalMatrix* m, HalMatrix44* out);
void light_InitPool(void);
void light_FreeObjectLights(void);
void light_Prepare(void);
void __fastcall light_SetAmbient(void* ctx);
void __fastcall light_SetMatrix(HalMatrix* m);
void __fastcall light_Add(HalLight* src, u8 viewLight);
void __fastcall light_SetVertexArrays(void* verts, void* vertsExtra, u8 vertsFloat, void* normals, void* arg5,
                                      u8 normalsFloat);
void __fastcall light_ShadeVertices(f32* out, const u16* vtx, const void* rgba, const u16* nrm, u32 polyFlags);
void __fastcall hmap_BuildGrid(const s8* heights, const u8* colors, const u8* lod, const f32* scale, u32 colorShift,
                               u32 size);
s32 __cdecl hmap_GenerateGrid(s16 size, f32 sx, f32 sy, f32 sz);

enum { MAX_VERTS = 0x1000, MAX_SORT = 0x1000 };
enum { CULL_NONE = 1, CULL_CW = 2, CULL_CCW = 3 };
enum { BLEND_OFF, BLEND_ALPHA, BLEND_ADD };
enum { OUT_FAR = 1, OUT_RIGHT = 2, OUT_LEFT = 4, OUT_TOP = 8, OUT_BOTTOM = 0x10, OUT_NEAR = 0x20 };

typedef struct Vert {
    f32 x, y, z, w;           // clip space
    f32 u, v;
    D3DTLVERTEX tl;           // colours stay from one use of the slot to the next, as in the original
    u8  code;                 // OUT_*
} Vert;

static Vert* s_verts;
static HalMatrix44* s_projection;
static HalMatrix44 s_clipMatrix;

static struct {
    u8  fixedDepth, linear, fogOn, lighting;
    u8  zTest, zWrite, blend, cull;
    u8  alphaTest, textured;
    u8  colorSource, alphaSource;   // of the texture stage: 1 texture, 2 multiplied, 0 vertex
    u16 texture;              // index of modern_tex.c
    u16 texFlags;
    ModernTexScale uv;
    f32 fixedZ, fixedRhw;
    f32 zNear, zFar;
    f32 screenX, screenY, halfW, halfH;
    f32 fogStart, fogEnd;     // view z
    f32 fogStartZ, fogEndZ, fogScale;
    u32 fogColor, flatColor;
    u16 viewport[4];          // x, y, width, height in real pixels
} g;

// What this frame draws.
static ModernVert* s_out;
static u32 s_outCount, s_outMax;
static ModernDraw* s_draws;
static u32 s_drawCount, s_drawMax;

// ---- output ----

static ModernVert* Reserve(const ModernDraw* key, u32 count)
{
    if (s_outCount + count > s_outMax) {
        u32 n = s_outMax ? s_outMax * 2 : 0x10000;
        void* p = realloc(s_out, n * sizeof *s_out);
        if (!p)
            return NULL;
        s_out = p;
        s_outMax = n;
    }
    if (!s_drawCount || memcmp(&s_draws[s_drawCount - 1], key, offsetof(ModernDraw, first)) != 0) {
        if (s_drawCount == s_drawMax) {
            u32 n = s_drawMax ? s_drawMax * 2 : 0x800;
            void* p = realloc(s_draws, n * sizeof *s_draws);
            if (!p)
                return NULL;
            s_draws = p;
            s_drawMax = n;
        }
        s_draws[s_drawCount] = *key;
        s_draws[s_drawCount].first = s_outCount;
        s_draws[s_drawCount].count = 0;
        s_drawCount++;
    }
    s_draws[s_drawCount - 1].count += count;
    ModernVert* out = s_out + s_outCount;
    s_outCount += count;
    return out;
}

static void MakeKey(ModernDraw* out)
{
    ModernDraw key;
    memset(&key, 0, sizeof key);
    key.state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                (g.zTest ? BGFX_STATE_DEPTH_TEST_LEQUAL : BGFX_STATE_DEPTH_TEST_ALWAYS);
    if (g.zWrite)
        key.state |= BGFX_STATE_WRITE_Z;
    if (g.blend == BLEND_ALPHA)
        key.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
    else if (g.blend == BLEND_ADD)
        key.state |= BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ONE);
    if (g.cull != CULL_NONE)
        key.state |= g.cull == CULL_CW ? BGFX_STATE_CULL_CW : BGFX_STATE_CULL_CCW;
    key.texture = UINT16_MAX;
    if (g.textured) {
        key.texture = g.texture;
        key.sampler = ((g.texFlags & 0x200) ? 0 : BGFX_SAMPLER_U_CLAMP) | ((g.texFlags & 0x100) ? 0 : BGFX_SAMPLER_V_CLAMP) |
                      (!g.linear ? BGFX_SAMPLER_POINT
                       : g_modernOptions.filter == MODERN_FILTER_ANISOTROPIC
                           ? BGFX_SAMPLER_MIN_ANISOTROPIC | BGFX_SAMPLER_MAG_ANISOTROPIC : 0);
        key.colorSource = g.colorSource;
        key.alphaSource = g.alphaSource;
    }
    key.dropAlpha0 = g.alphaTest;
    key.fog = g.fogOn;
    key.fogColor = g.fogOn ? g.fogColor : 0;
    memcpy(key.scissor, g.viewport, sizeof key.scissor);
    *out = key;
}

// ---- lighting on the GPU ----

typedef struct LitCorner { f32 pos[3], normal[3]; } LitCorner;

static u8  s_lightMode;                   // MODERN_LIGHT_*, for this frame
static f32* s_lightRows;                  // MODERN_LIGHT_ROWS rows of LIGHT_GPU_TEXELS texels
static u32 s_lightRowCount, s_lightVersion, s_rowVersion;
static s32 s_row;
static LitCorner s_lit[4];                // the corners of the next polygon, if s_polyRow >= 0
static s32 s_polyRow = -1;

static void LightsChanged(void) { s_lightVersion++; }

// The row with the lights as they are now; -1 if there is no room (the CPU lights then).
static s32 LightRow(void)
{
    if (s_rowVersion == s_lightVersion)
        return s_row;
    s_rowVersion = s_lightVersion;
    s_row = -1;
    if (!s_lightRows)
        s_lightRows = malloc(MODERN_LIGHT_ROWS * LIGHT_GPU_TEXELS * 4 * sizeof *s_lightRows);
    if (s_lightRows && s_lightRowCount < MODERN_LIGHT_ROWS &&
        light_PackForGpu(s_lightRows + s_lightRowCount * LIGHT_GPU_TEXELS * 4))
        s_row = (s32)s_lightRowCount++;
    return s_row;
}

static void ReadVec(f32* out, const void* array, u8 isFloat, u32 i)
{
    if (isFloat) {
        memcpy(out, (const u8*)array + i * 12, 12);
    } else {
        const s16* v = (const s16*)((const u8*)array + i * 8);
        for (int k = 0; k < 3; k++)
            out[k] = (f32)v[k] * (1.0f / 256.0f);
    }
}

// The polygon is lit on the GPU: s_lit and s_polyRow for it, what light_ShadeVertices would read for each corner (the
// colours, the vertex v[i] and the normal n[i], or the first ones where polyFlags has no 0x10, 0x20). A flat one has the first
// corner's everywhere. 0: light it here.
static int GpuLight(const u16* v, const u16* n, const u8* rgba, u32 polyFlags, int flat)
{
    if (!s_lightMode || !g.lighting || !(polyFlags & 0x40) || g.fixedDepth)
        return 0;
    const s32 row = LightRow();
    if (row < 0)
        return 0;
    const void *verts, *normals;
    u8 vertsFloat, normalsFloat;
    light_GpuArrays(&verts, &vertsFloat, &normals, &normalsFloat);
    if (!verts || !normals)
        return 0;
    const int count = (polyFlags & 8) ? 4 : 3;
    for (int k = 0; k < count; k++) {
        const int i = flat || !(polyFlags & 0x30) ? 0 : k;
        const int ci = !flat && (polyFlags & 0x10) ? k : 0, ni = !flat && (polyFlags & 0x20) ? k : 0;
        ReadVec(s_lit[k].pos, verts, vertsFloat, v[i]);
        ReadVec(s_lit[k].normal, normals, normalsFloat, n[ni]);
        u8* c = flat ? (u8*)&g.flatColor : (u8*)&s_verts[v[k] & (MAX_VERTS - 1)].tl.color;
        c[2] = rgba[ci * 4];
        c[1] = rgba[ci * 4 + 1];
        c[0] = rgba[ci * 4 + 2];
        c[3] = rgba[ci * 4 + 3];
    }
    s_polyRow = row;
    return 1;
}

static void Fan(const ModernDraw* key, const D3DTLVERTEX* v, u32 count, const LitCorner* lit, s32 row)
{
    ModernVert* out = Reserve(key, (count - 2) * 3);
    if (!out)
        return;
    for (u32 i = 2; i < count; i++) {
        const u32 corner[3] = {0, i - 1, i};
        for (int k = 0; k < 3; k++, out++) {
            out->tl = v[corner[k]];
            if (lit) {
                memcpy(out->pos, lit[corner[k]].pos, sizeof out->pos);
                memcpy(out->normal, lit[corner[k]].normal, sizeof out->normal);
                out->row = (f32)row;
            } else {
                memset(out->pos, 0, sizeof out->pos);
                memset(out->normal, 0, sizeof out->normal);
                out->row = -1.0f;
            }
        }
    }
}

// A convex polygon in the game's coordinates with the current states.
static void DrawFan(D3DTLVERTEX* v, u32 count)
{
    if (count < 3)
        return;
    ModernDraw key;
    MakeKey(&key);
    menuScale_Verts(v, count);
    for (u32 i = 0; i < count; i++) {   // Direct3D 6 has the pixel centres at whole numbers, the new ones at a half
        v[i].sx += 0.5f;
        v[i].sy += 0.5f;
    }
    Fan(&key, v, count, NULL, -1);
}

// A rectangle in real pixels, as Clear2 makes it: limited to the viewport, no other states.
static void Fill(s32 x0, s32 y0, s32 x1, s32 y1, u32 argb, u8 color, u8 depth, int wholeScreen)
{
    if (!color && !depth)
        return;
    ModernDraw key;
    memset(&key, 0, sizeof key);
    key.state = BGFX_STATE_DEPTH_TEST_ALWAYS | (color ? BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A : 0) |
                (depth ? BGFX_STATE_WRITE_Z : 0);
    key.texture = UINT16_MAX;
    memcpy(key.scissor, g.viewport, sizeof key.scissor);
    if (wholeScreen) {
        key.scissor[0] = key.scissor[1] = 0;
        key.scissor[2] = (u16)menuScale_Width();
        key.scissor[3] = (u16)menuScale_Height();
    }
    ModernVert* v = Reserve(&key, 6);
    if (!v)
        return;
    static const u8 corner[6] = {0, 1, 2, 1, 3, 2};
    for (int i = 0; i < 6; i++) {
        memset(&v[i], 0, sizeof v[i]);
        v[i].tl.sx = (f32)((corner[i] & 1) ? x1 : x0);
        v[i].tl.sy = (f32)((corner[i] & 2) ? y1 : y0);
        v[i].tl.sz = 1.0f;
        v[i].tl.rhw = 1.0f;
        v[i].tl.color = argb;
        v[i].tl.specular = 0xff000000u;
        v[i].row = -1.0f;
    }
}

// ---- transform and clipping (d3d_draw.c) ----

static u8 Classify(const Vert* c)
{
    if (signbit(c->z))
        return OUT_NEAR;
    u8 code = c->z > 1.0f ? OUT_FAR : 0;
    if (c->x > c->w)
        code |= OUT_RIGHT;
    else if (-c->x > c->w)
        code |= OUT_LEFT;
    if (c->y > c->w)
        code |= OUT_TOP;
    else if (-c->y > c->w)
        code |= OUT_BOTTOM;
    return code;
}

// Screen position and fog, for ClipPoly.
static void Project(Vert* c)
{
    c->code = Classify(c);
    if (c->code)
        return;
    f32 inv = 1.0f / c->w;
    c->tl.sx = inv * c->x * g.halfW + g.screenX;
    c->tl.sy = inv * c->y * g.halfH + g.screenY;
    c->tl.rhw = g.fixedDepth ? g.fixedRhw : inv;
    c->tl.sz = g.fixedDepth ? g.fixedZ : c->z;
    if (g.fogOn) {
        u8 a;
        if (g.fogStartZ > c->tl.sz)
            a = 0xff;
        else if (g.fogEndZ < c->tl.sz)
            a = 0;
        else
            a = (u8)lrint((double)(255.0f - (c->tl.sz - g.fogStartZ) * g.fogScale));
        ((u8*)&c->tl.specular)[3] = a;
    }
}

static void Transform(const void* verts, u32 count, u8 isFloat)
{
    const f32* m = s_clipMatrix.m;
    const f32* fv = verts;
    const s16* sv = verts;
    if (count > MAX_VERTS)
        count = MAX_VERTS;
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
        Vert* c = &s_verts[i];
        c->x = (x * m[0] + y * m[1]) + (z * m[2] + m[3]);
        c->y = (x * m[4] + y * m[5]) + (z * m[6] + m[7]);
        c->z = (x * m[8] + y * m[9]) + (z * m[10] + m[11]);
        c->w = (x * m[12] + y * m[13]) + (z * m[14] + m[15]);
        c->code = Classify(c);   // ClipPoly projects its copies
    }
}

static f32 Inside(const Vert* v, u8 plane)   // distance from the plane, negative outside
{
    switch (plane) {
    case OUT_NEAR:  return v->z;
    case OUT_FAR:   return 1.0f - v->z;
    case OUT_RIGHT: return v->w - v->x;
    case OUT_LEFT:  return v->w + v->x;
    case OUT_TOP:   return v->w - v->y;
    default:        return v->w + v->y;
    }
}

static void Cut(Vert* n, const Vert* p, const Vert* q, u8 plane, u8 gouraud)   // p inside, q outside
{
    f32 dp = Inside(p, plane), t = dp / (dp - Inside(q, plane));
    *n = *p;
    n->x = (q->x - p->x) * t + p->x;
    n->y = (q->y - p->y) * t + p->y;
    n->z = (q->z - p->z) * t + p->z;
    n->w = (q->w - p->w) * t + p->w;
    n->u = (q->u - p->u) * t + p->u;
    n->v = (q->v - p->v) * t + p->v;
    switch (plane) {
    case OUT_NEAR:  n->z = 0.0f; break;
    case OUT_FAR:   n->z = 1.0f; break;
    case OUT_RIGHT: n->x = n->w; break;
    case OUT_LEFT:  n->x = -n->w; break;
    case OUT_TOP:   n->y = n->w; break;
    default:        n->y = -n->w; break;
    }
    if (gouraud) {
        const u8 *a = (const u8*)&p->tl.color, *b = (const u8*)&q->tl.color;
        for (int k = 0; k < 4; k++)
            ((u8*)&n->tl.color)[k] = (u8)((int)lrintf((f32)((int)b[k] - a[k]) * t) + a[k]);
    }
    Project(n);
}

static void ClipPoly(const u16* idx, u32 count, u8 textured, u8 gouraud)
{
    static const u8 planes[6] = {OUT_NEAR, OUT_RIGHT, OUT_LEFT, OUT_TOP, OUT_BOTTOM, OUT_FAR};
    Vert buf[2][12];
    Vert* in = buf[0];
    u32 n = count;
    u8 any = 0, all = 0xff;
    for (u32 i = 0; i < count; i++) {
        in[i] = s_verts[idx[i] & (MAX_VERTS - 1)];
        Project(&in[i]);
        any |= in[i].code;
        all &= in[i].code;
    }
    if (all)
        return;
    for (int p = 0; any && p < 6; p++) {
        Vert* out = in == buf[0] ? buf[1] : buf[0];
        u32 m = 0;
        for (u32 i = 0; i < n; i++) {
            const Vert *a = &in[i], *b = &in[(i + 1) % n];
            const u8 aOut = a->code & planes[p], bOut = b->code & planes[p];
            if (!aOut)
                out[m++] = *a;
            if (aOut && !bOut)
                Cut(&out[m++], b, a, planes[p], gouraud);
            else if (bOut && !aOut)
                Cut(&out[m++], a, b, planes[p], gouraud);
        }
        in = out;
        n = m;
        if (!n)
            return;
    }
    D3DTLVERTEX t[12];
    for (u32 i = 0; i < n; i++) {
        t[i] = in[i].tl;
        if (textured) {
            t[i].tu = (g.uv.uBias + in[i].u) * g.uv.uScale;
            t[i].tv = (g.uv.vBias + in[i].v) * g.uv.vScale;
        }
        if (!gouraud)
            t[i].color = g.flatColor;
    }
    DrawFan(t, n);
}

// The polygon in clip space, for the GPU to clip. Wholly outside one plane: dropped here, as by ClipPoly.
static void GpuPoly(const u16* idx, u32 count, u8 textured, u8 gouraud)
{
    u8 all = 0xff;
    for (u32 i = 0; i < count; i++)
        all &= s_verts[idx[i] & (MAX_VERTS - 1)].code;
    if (all)
        return;
    ModernDraw key;
    MakeKey(&key);
    f32 sx, sy;
    menuScale_Factors(&sx, &sy);
    key.clipSpace = 1;
    key.pixel[0] = g.halfW * sx;                // as Project, menuScale_Verts and the half pixel of DrawFan
    key.pixel[1] = g.screenX * sx + 0.5f;
    key.pixel[2] = g.halfH * sy;
    key.pixel[3] = g.screenY * sy + 0.5f;
    if (g.fogOn) {
        key.fogZ[0] = g.fogStartZ;
        key.fogZ[1] = g.fogScale;
    }
    D3DTLVERTEX t[4];
    for (u32 i = 0; i < count; i++) {
        const Vert* c = &s_verts[idx[i] & (MAX_VERTS - 1)];
        t[i] = c->tl;
        t[i].sx = c->x;
        t[i].sy = c->y;
        t[i].sz = c->z;
        t[i].rhw = c->w;
        if (textured) {
            t[i].tu = (g.uv.uBias + c->u) * g.uv.uScale;
            t[i].tv = (g.uv.vBias + c->v) * g.uv.vScale;
        }
        if (!gouraud)
            t[i].color = g.flatColor;
    }
    Fan(&key, t, count, s_polyRow >= 0 ? s_lit : NULL, s_polyRow);
}

static void DrawPoly(const u16* idx, u32 count, u8 textured, u8 gouraud)
{
    if (g.fixedDepth)
        ClipPoly(idx, count, textured, gouraud);
    else
        GpuPoly(idx, count, textured, gouraud);
}

static void DrawQuad(const u16* v, u8 textured, u8 gouraud)
{
    if (!g.fixedDepth) {
        GpuPoly(v, 4, textured, gouraud);
        return;
    }
    // A clipped quad is two triangles, as in the original.
    u8 code = 0;
    for (int i = 0; i < 4; i++)
        code |= s_verts[v[i] & (MAX_VERTS - 1)].code;
    if (!code) {
        ClipPoly(v, 4, textured, gouraud);
        return;
    }
    const u16 second[3] = {v[0], v[2], v[3]};
    ClipPoly(v, 3, textured, gouraud);
    ClipPoly(second, 3, textured, gouraud);
}

// ---- colours ----

static void SetVertexColors(const u16* v, const u16* n, u32* rgba, u32 polyFlags)
{
    const int count = (polyFlags & 8) ? 4 : 3;
    s_polyRow = -1;
    if (GpuLight(v, n, (const u8*)rgba, polyFlags, 0))
        return;
    if (g.lighting && (polyFlags & 0x40)) {
        f32 lit[16];
        light_ShadeVertices(lit, v, rgba, n, polyFlags);
        for (int k = count - 1; k >= 0; k--) {
            u8* c = (u8*)&s_verts[v[k] & (MAX_VERTS - 1)].tl.color;
            c[2] = (u8)(int)lit[4 * k];
            c[1] = (u8)(int)lit[4 * k + 1];
            c[0] = (u8)(int)lit[4 * k + 2];
            c[3] = (u8)(int)lit[4 * k + 3];
        }
        return;
    }
    const u8* src = (const u8*)rgba;
    for (int k = 0; k < count; k++, src += 4) {
        u8* c = (u8*)&s_verts[v[k] & (MAX_VERTS - 1)].tl.color;
        c[2] = src[0];
        c[1] = src[1];
        c[0] = src[2];
        if (polyFlags & 2)
            c[3] = src[3];
    }
}

static void SetFlatColor(u32* rgba, u32 polyFlags, const u16* v, const u16* n)
{
    u8* c = (u8*)&g.flatColor;
    s_polyRow = -1;
    if (GpuLight(v, n, (const u8*)rgba, polyFlags, 1))
        return;
    if (g.lighting && (polyFlags & 0x40)) {
        f32 lit[16];
        light_ShadeVertices(lit, v, rgba, n, polyFlags);
        c[2] = (u8)(int)lit[0];
        c[1] = (u8)(int)lit[1];
        c[0] = (u8)(int)lit[2];
        c[3] = (u8)(int)lit[3];
        return;
    }
    const u8* src = (const u8*)rgba;
    c[2] = src[0];
    c[1] = src[1];
    c[0] = src[2];
    c[3] = src[3];
}

static void SetUV(const u16* v, const f32* uv, int count)
{
    for (int i = 0; i < count; i++) {
        s_verts[v[i] & (MAX_VERTS - 1)].u = uv[2 * i];
        s_verts[v[i] & (MAX_VERTS - 1)].v = uv[2 * i + 1];
    }
}

// ---- 2D rectangles (d3d_DrawRect2D, including its wrong u0/v0 for rectangles past the left or top edge) ----

static void DrawRect(const u8* rgba, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1)
{
    const f32 w = g_halWidth, h = g_halHeight, top = g_halBorderTop;
    if (x0 < 0.0f) {
        if (x1 < 0.0f)
            return;
        u0 = (1.0f - x1 / (x1 - x0)) * (u1 - u0) + u0;
        x0 = 0.0f;
    } else if (!(x1 <= w)) {
        if (!(x0 <= w))
            return;
        u1 = (w - x0) * (u1 - u0) / (x1 - x0) + u0;
        x1 = w;
    }
    if (y0 < 0.0f) {
        if (y1 < 0.0f)
            return;
        v0 = (1.0f - y1 / (y1 - y0)) * (v1 - v0) + v0;
        y0 = 0.0f;
    } else if (!(y1 <= h)) {
        if (!(y0 <= h))
            return;
        v1 = (h - y0) * (v1 - v0) / (y1 - y0) + v0;
        y1 = h;
    }
    D3DTLVERTEX q[4];
    memset(q, 0, sizeof q);
    for (int i = 0; i < 4; i++) {
        const int right = i == 1 || i == 2, low = i >= 2;
        q[i].sx = right ? x1 : x0;
        q[i].sy = top + (low ? y1 : y0);
        q[i].sz = g.fixedZ;
        q[i].rhw = g.fixedRhw;
        q[i].color = (u32)rgba[3] << 24 | (u32)rgba[0] << 16 | (u32)rgba[1] << 8 | rgba[2];
        q[i].tu = (g.uv.uBias + (right ? u1 : u0)) * g.uv.uScale;
        q[i].tv = (g.uv.vBias + (low ? v1 : v0)) * g.uv.vScale;
    }
    DrawFan(q, 4);
}

// ---- terrain and water patches (d3d_sort.c) ----

typedef struct SortNode {
    s16 prev, next;
    u16 v[3];
    u8  skirt;
    f32 depth;
} SortNode;

static SortNode s_sort[MAX_SORT];
static s32 s_sortCount, s_sortHint, s_sortTail;
static u32 s_sortDir;

// The search starts at the triangle inserted last, which also decides the order of equal depths.
static void SortInsert(u32 a, u32 b, u32 c, u8 skirt)
{
    if (s_sortCount == MAX_SORT)
        return;
    const s16 at = (s16)s_sortCount++;
    SortNode* n = &s_sort[at];
    n->depth = ((s_verts[a].z + s_verts[b].z) + s_verts[c].z) * (1.0f / 3.0f);
    n->v[0] = (u16)a;
    n->v[1] = (u16)b;
    n->v[2] = (u16)c;
    n->skirt = skirt;
    s16 prev = -1, next = -1, i = (s16)s_sortHint;
    if (i == -1) {
        s_sortTail = at;
    } else if (s_sortDir ^ (u32)!(n->depth >= s_sort[i].depth)) {
        do {
            prev = i;
            i = s_sort[i].next;
        } while (i != -1 && (s_sortDir ^ (u32)!(n->depth >= s_sort[i].depth)));
        next = i;
    } else {
        do {
            next = i;
            i = s_sort[i].prev;
        } while (i != -1 && (s_sortDir ^ (u32)(n->depth >= s_sort[i].depth)));
        prev = i;
    }
    n->prev = prev;
    n->next = next;
    if (prev != -1)
        s_sort[prev].next = at;
    if (next != -1)
        s_sort[next].prev = at;
    else
        s_sortTail = at;
    s_sortHint = at;
}

static void DrawHeightmap(const u8* c, u8 textured)
{
    f32 scales[5];
    for (int i = 0; i < 5; i++)
        scales[i] = (f32)((const u16*)(c + 0x16))[i] * (1.0f / 65536.0f);
    hmap_BuildGrid(*(const s8* const*)(c + 0x24), *(const u8* const*)(c + 0x28), c + 0x10, scales, c[0x15],
                   *(const u16*)(c + 0x20));
    const f32 k = 1.0f / 256.0f;
    s32 count = hmap_GenerateGrid(*(const s16*)(c + 0x22), *(const s16*)(c + 8) * k, *(const s16*)(c + 0xa) * k,
                                  *(const s16*)(c + 0xc) * k);
    Transform(g_hmapVerts, (u32)count, 1);

    const s32 n = g_hmapGridN;
    s32 v = 0;
    for (s32 j = n - 1; j >= 0; j--) {
        for (s32 i = 0; i < n; i++, v++) {
            const f32* col = g_hmapColors + v * 4;
            u8* cb = (u8*)&s_verts[v].tl.color;
            cb[3] = (u8)lrintf(col[3]);
            cb[0] = (u8)lrintf(col[2]);
            cb[1] = (u8)lrintf(col[1]);
            cb[2] = (u8)lrintf(col[0]);
            if (textured) {   // scaled here and again when drawn, as in the original
                s_verts[v].u = ((f32)i / (f32)(n - 1) + g.uv.uBias) * g.uv.uScale;
                s_verts[v].v = ((f32)j / (f32)(n - 1) + g.uv.vBias) * g.uv.vScale;
            }
        }
    }

    s_sortHint = s_sortTail = -1;
    s_sortCount = 0;
    s_sortDir = ~c[0x2e] & 1;
    for (s32 y = 0; y < n - 1; y++) {
        for (s32 x = 0; x < n - 1; x++) {
            s32 s = n * y + x;
            SortInsert(s, s + 1, n + s + 1, 0);
            SortInsert(s, n + s + 1, n + s, 0);
        }
    }
    const u8 level = c[0x10];   // edges to a patch of another level of detail get extra triangles
    if (level != c[0x13])
        for (s32 s = 1; s < n - 1; s += 2)
            SortInsert(s - 1, s + 1, s, 1);
    if (level != c[0x14])
        for (s32 e = 1, s = (n - 1) * n + 1; e < n - 1; e += 2, s += 2)
            SortInsert(s, s + 1, s - 1, 1);
    if (level != c[0x11])
        for (s32 e = 1, s = n; e < n - 1; e += 2, s += 2 * n)
            SortInsert(s - n, s, s + n, 1);
    if (level != c[0x12])
        for (s32 e = 1, s = 2 * n - 1; e < n - 1; e += 2, s += 2 * n)
            SortInsert(s, s + n, s - n, 1);

    const u8 cull = g.cull;
    s_polyRow = -1;
    for (s32 i = s_sortTail; i != -1; i = s_sort[i].prev) {
        if (cull == CULL_CW)
            g.cull = s_sort[i].skirt ? CULL_NONE : CULL_CW;
        DrawPoly(s_sort[i].v, 3, textured, 1);
    }
    g.cull = cull;
}

// ---- states (d3d_exec.c) ----

static void SetRenderMode(const u8* cmd)
{
    const u16 flags = *(const u16*)(cmd + 2);
    const f32* f = (const f32*)(cmd + 4);
    g.fixedDepth = (flags & 2) != 0;
    if (g.fixedDepth) {
        if (f[0] < 0.0f) {
            g.fixedZ = 0.0f;
            g.fixedRhw = 1.0f;
        } else {
            g.fixedZ = f[0];
            g.fixedRhw = f[1] / f[2] * g.zNear;
            if (g.fixedRhw < g.zNear / g.zFar)
                g.fixedRhw = g.zNear / g.zFar;
        }
    }
    g.linear = !(flags & 1);
    g.fogOn = (flags & 4) != 0;
}

static void SetMaterial(u16 idx)
{
    if (g.lighting) {
        light_SetAmbient(&g_halMaterials[idx]);
        LightsChanged();
    }
}

static void SetTexture(u16 idx)
{
    g.texture = g_halMaterials[idx].texture;
    g.textured = modern_TexInfo(g.texture, &g.texFlags, &g.uv);
    g.alphaTest = g.textured && (g.texFlags & HALTEXF_COLOURKEY);
    SetMaterial(idx);
}

static void SetTexEnv(const u8* cmd)
{
    if (cmd[1] == 0) {
        g.colorSource = 1;
        if ((g.texFlags & HALTEXF_COLOURKEY) || cmd[2])
            g.alphaSource = 1;
    } else if (cmd[1] == 1) {
        g.colorSource = 2;
        if (g.texFlags & HALTEXF_COLOURKEY)
            g.alphaSource = 1;
        else if (cmd[2])
            g.alphaSource = (g.texFlags & 0xac00) ? 2 : 0;
    }
}

static void SetViewport(HalDLViewport* cmd)
{
    if (cmd->x0 < 0 || cmd->y0 < 0 || (u16)cmd->x1 >= g_halWidth || (u16)cmd->y1 >= g_halModeHeight ||
        (u16)cmd->x0 > (u16)cmd->x1 || (u16)cmd->y0 > (u16)cmd->y1) {
        cmd->x0 = cmd->y0 = 0;
        cmd->x1 = (s16)(g_halWidth - 1);
        cmd->y1 = (s16)(g_halModeHeight - 1);
    }
    g.zNear = cmd->zNear;
    g.zFar = cmd->zFar;
    const s32 x = menuScale_X(cmd->x0), y = menuScale_Y(cmd->y0);
    g.viewport[0] = (u16)x;
    g.viewport[1] = (u16)y;
    g.viewport[2] = (u16)(menuScale_X(cmd->x1 + 1) - x);
    g.viewport[3] = (u16)(menuScale_Y(cmd->y1 + 1) - y);
    g.fogStartZ = (g.fogStart - g.zNear) / (g.zFar - g.zNear);
    g.fogEndZ = (g.fogEnd - g.zNear) / (g.zFar - g.zNear);
    g.fogScale = 255.0f / (g.fogEndZ - g.fogStartZ);
}

static void BeginView(void)
{
    light_InitPool();
    LightsChanged();
    g.lighting = 0;
    const s32 top = g_halBorderTop, bottom = g_halModeHeight - g_halHeight - top;
    if (top)
        Fill(0, 0, menuScale_X(g_halWidth), menuScale_Y(top + 1), 0, 1, 0, 1);
    if (bottom)
        Fill(0, menuScale_Y(g_halModeHeight - bottom - 1), menuScale_X(g_halWidth), menuScale_Y(g_halModeHeight), 0, 1, 0, 1);
    g.zTest = g.zWrite = 1;
}

void modern_SetFogColor(u8 r, u8 gr, u8 b)
{
    g.fogColor = r | (u32)gr << 8 | (u32)b << 16;
}

void modern_SetFogRange(f32 start, f32 density)
{
    g.fogStart = start;
    g.fogEnd = 32.0f / density + start;
}

void modern_ResetState(void)
{
    const u32 color = g.fogColor;
    const f32 start = g.fogStart, end = g.fogEnd;
    memset(&g, 0, sizeof g);
    g.fogColor = color;
    g.fogStart = start;
    g.fogEnd = end;
    g.zTest = g.zWrite = 1;
    g.cull = CULL_CCW;
    g.colorSource = 2;
    g.alphaSource = 1;
    g.texture = UINT16_MAX;
    g.fixedRhw = 1.0f;
    g.zNear = 1.0f;
    g.zFar = 2.0f;
    g.viewport[2] = (u16)menuScale_Width();
    g.viewport[3] = (u16)menuScale_Height();
}

void modern_ScaleView(s32 oldW, s32 oldH)
{
    const s32 now[2] = {menuScale_Width(), menuScale_Height()}, old[2] = {oldW, oldH};
    for (int i = 0; i < 4; i++)
        if (old[i & 1] > 0)
            g.viewport[i] = (u16)((s32)g.viewport[i] * now[i & 1] / old[i & 1]);
}

int modern_AllocVerts(void)
{
    s_verts = calloc(MAX_VERTS, sizeof *s_verts);
    return s_verts != NULL;
}

void modern_FreeVerts(void)
{
    free(s_lightRows);
    s_lightRows = NULL;
    free(s_verts);
    free(s_out);
    free(s_draws);
    s_verts = NULL;
    s_out = NULL;
    s_draws = NULL;
    s_outMax = s_drawMax = 0;
}

// The list. Commands and sizes: hal/hal.h. Runs on the game thread; modern_Submit hands the result to the render thread.
u8 modern_RenderFrame(u8* dl)
{
    struct { u8* ret; HalDLBlock* block; } stack[9];
    u32 depth = 0;
    HalDLBlock* block = (HalDLBlock*)(dl - 8);
    u8* p = dl;

    hal_TimerStartRender();
    s_outCount = s_drawCount = 0;
    s_lightMode = g_modernOptions.lighting;
    s_lightRowCount = 0;
    s_rowVersion = s_lightVersion - 1;
    s_polyRow = -1;
    for (;;) {
        switch (*p) {
        case DLOP_NEXT_BLOCK:
            block = block->next;
            p = block->data;
            break;
        case DLOP_END:
            if (depth == 0)
                goto done;
            depth--;
            p = stack[depth].ret;
            block = stack[depth].block;
            break;
        case DLOP_CALL:
            if (depth == 9)
                goto done;
            stack[depth].ret = p + 8;
            stack[depth++].block = block;
            [[fallthrough]];
        case DLOP_JUMP:
            p = *(u8**)(p + 4);
            block = (HalDLBlock*)(p - 8);
            break;
        case DLOP_CLEAR: {
            const HalDLClear* c = (const HalDLClear*)p;
            Fill(0, 0, menuScale_Width(), menuScale_Height(),
                 (u32)c->a << 24 | (u32)c->r << 16 | (u32)c->g << 8 | c->b, c->clearColor, c->clearDepth, 0);
            p += 8;
            break;
        }
        case DLOP_VIEWPORT:
            SetViewport((HalDLViewport*)p);
            p += 0x14;
            break;
        case DLOP_LOAD_MATRIX:
            hal_Mtx44MulMtx(s_projection, *(HalMatrix**)(p + 4), &s_clipMatrix);
            p += 8;
            break;
        case DLOP_PROJECTION:
            s_projection = *(HalMatrix44**)(p + 4);
            p += 8;
            break;
        case DLOP_RENDER_MODE:
            SetRenderMode(p);
            p += 0x14;
            break;
        case DLOP_SORT_PASS:   // only sets a flag nothing reads
            p += 4;
            break;
        case DLOP_DEPTH:       // the first argument of d3d_SetDepthState (the test) is b2, the second (the write) b1
            g.zTest = p[2] != 0;
            g.zWrite = p[1] != 0;
            p += 4;
            break;
        case DLOP_MATERIAL:
            g.textured = g.alphaTest = 0;
            SetMaterial(*(u16*)(p + 2));
            p += 4;
            break;
        case DLOP_VERTICES: {
            const HalDLVertices* v = (const HalDLVertices*)p;
            Transform(v->verts, v->count, v->isFloat);
            if (g.lighting && v->normalCount)
                light_SetVertexArrays(v->verts, (void*)v->count, v->isFloat, v->normals, (void*)v->normalCount, v->b2);
            s_polyRow = -1;
            p += 0x14;
            break;
        }
        case DLOP_SCREEN: {
            const f32* f = (const f32*)(p + 4);
            g.screenX = f[0];
            g.screenY = f[1];
            g.halfW = f[2] * 0.5f;
            g.halfH = f[3] * 0.5f;
            p += 0x14;
            break;
        }
        case DLOP_CULL:
            g.cull = p[1] ? CULL_CW : CULL_NONE;
            p += 4;
            break;
        case DLOP_BLEND:
            if (p[1] <= BLEND_ADD)
                g.blend = p[1];
            p += 4;
            break;
        case DLOP_TEXTURE:
            SetTexture(*(u16*)(p + 2));
            p += 4;
            break;
        case DLOP_TEXENV:
            SetTexEnv(p);
            p += 4;
            break;
        case DLOP_BEGIN_VIEW:
            BeginView();
            p += 4;
            break;
        case DLOP_TRI_G:
        case DLOP_TRI_F: {     // the original reads the short flat triangle as a gouraud one, too
            HalDLTri* t = (HalDLTri*)p;
            SetVertexColors(t->v, t->n, t->rgba, t->polyFlags);
            DrawPoly(t->v, 3, 0, 1);
            p += *p == DLOP_TRI_G ? 0x20 : 0x14;
            break;
        }
        case DLOP_TRI_GT: {
            HalDLTriTex* t = (HalDLTriTex*)p;
            SetVertexColors(t->tri.v, t->tri.n, t->tri.rgba, t->tri.polyFlags);
            SetUV(t->tri.v, &t->uv[0][0], 3);
            DrawPoly(t->tri.v, 3, 1, 1);
            p += 0x38;
            break;
        }
        case DLOP_TRI_FT: {
            HalDLTriFlatTex* t = (HalDLTriFlatTex*)p;
            SetFlatColor(&t->tri.rgba, t->tri.polyFlags, t->tri.v, (u16*)(p + 0xe));   // normals from the pad field (sic)
            SetUV(t->tri.v, &t->uv[0][0], 3);
            DrawPoly(t->tri.v, 3, 1, 0);
            p += 0x2c;
            break;
        }
        case DLOP_QUAD_G: {
            HalDLQuad* q = (HalDLQuad*)p;
            SetVertexColors(q->v, q->n, q->rgba, q->polyFlags);
            DrawQuad(q->v, 0, 1);
            p += 0x28;
            break;
        }
        case DLOP_QUAD_GT: {
            HalDLQuadTex* q = (HalDLQuadTex*)p;
            SetVertexColors(q->quad.v, q->quad.n, q->quad.rgba, q->quad.polyFlags);
            SetUV(q->quad.v, &q->uv[0][0], 4);
            DrawQuad(q->quad.v, 1, 1);
            p += 0x48;
            break;
        }
        case DLOP_QUAD_F: {
            HalDLQuadFlat* q = (HalDLQuadFlat*)p;
            SetFlatColor(&q->rgba, q->polyFlags, q->v, &q->n);
            DrawQuad(q->v, 0, 0);
            p += 0x14;
            break;
        }
        case DLOP_QUAD_FT: {
            HalDLQuadFlatTex* q = (HalDLQuadFlatTex*)p;
            SetFlatColor(&q->quad.rgba, q->quad.polyFlags, q->quad.v, &q->quad.n);
            SetUV(q->quad.v, &q->uv[0][0], 4);
            DrawQuad(q->quad.v, 1, 0);
            p += 0x34;
            break;
        }
        case DLOP_RECT2D: {
            const HalDLRect* r = (const HalDLRect*)p;
            DrawRect(&r->r, r->x0, r->y0, r->x1, r->y1, r->u0, r->v0, r->u1, r->v1);
            p += 0x28;
            break;
        }
        case DLOP_HEIGHTMAP:
            DrawHeightmap(p + 4, p[1]);
            p += 0x34;
            break;
        case DLOP_LIGHT:
            light_Add((HalLight*)(p + 4), p[1]);
            LightsChanged();
            p += 0x5c;
            break;
        case DLOP_POP_LIGHTS:
            light_FreeObjectLights();
            LightsChanged();
            p += 4;
            break;
        case DLOP_LIGHTING:
            g.lighting = p[1];
            if (p[1])
                light_Prepare();
            LightsChanged();
            p += 4;
            break;
        case DLOP_LIGHT_MATRIX:
            light_SetMatrix(*(HalMatrix**)(p + 4));
            p += 8;
            break;
        default:
            goto done;
        }
    }
done:
    modern_Submit(s_out, s_outCount, s_draws, s_drawCount, s_lightRows, s_lightRowCount, s_lightMode);
    hal_TimerStopRender();
    return 1;
}
#endif
