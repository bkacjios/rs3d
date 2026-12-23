// Glide backend, drawing (glide.c): vertex transform and projection, 2D sprites, triangles, vertex colours.
// 0x00574850..0x00575110 and 0x005755b0.
//
// Vertices are transformed into g_glideXfVerts (clip space plus outcode), projected into the Glide vertex array
// g_glideVerts (screen x / y snapped with the 786432.0 trick, oow = g_glideWScale / w) and drawn by index. All float
// math is x87: intermediates stay in extended precision and are rounded only where the original stores to memory
// (long double temporaries below; excess-precision=standard keeps them from being rounded early).
#pragma GCC optimize("excess-precision=standard")
#include <string.h>
#include "re/hook.h"
#include "glide_glue/glide.h"

RE_VAR_DEF(0x0072E0D4, 0x4, GlideTexture *, g_glideCurTex);
RE_VAR_DEF(0x0072E0DC, 0x4, void *, g_glideCurMaterial);
RE_VAR_DEF(0x006D0650, 0x4, f32 *, g_glideViewMatrixPtr);

RE_FUNC(0x00581510, void, __fastcall, light_ShadeVertices, (f32* out, const u16* vtx, const void* rgba, const u16* nrm, u32 polyFlags));

#define g_halWidth      RE_GLOBAL(0x007907e0, s16)
#define g_halHeight     RE_GLOBAL(0x007907e2, s16)
#define g_halBorderTop  RE_GLOBAL(0x007907e4, s16)
#define g_halTriCount   RE_GLOBAL(0x0073d7b4, u32)

static inline s32 fbits(f32 f)
{
    s32 r;
    memcpy(&r, &f, 4);
    return r;
}

static inline void copy32(f32* dst, const f32* src)
{
    memcpy(dst, src, 4);
}

static inline GrVertex* gv(u32 i)
{
    return g_glideVerts + i;
}

static inline GlideXfVertex* xv(u32 i)
{
    return g_glideXfVerts + i;
}

// 00574a70: outcode of a clip-space vertex and, when it is inside, the screen vertex. The outcode tests compare the float
// bit patterns as signed integers (z against 1.0, x / y against w and against -w with the sign bit flipped), which is
// wrong for negative floats: kept. A vertex with z < 0 gets only the near bit (0x20), x / y are not tested then.
void glide_ProjectVertex(GrVertex* out, GlideXfVertex* v)
{
    s32 zb = fbits(v->z);
    s32 wb = fbits(v->w);
    u8 bl;
    if (zb < 0 && !(zb > fbits(g_glideOne))) {
        bl = 0x20;
    } else {
        bl = (zb > fbits(g_glideOne)) ? 1 : 0;
        s32 b = fbits(v->x);
        if (b > wb)
            bl |= 2;
        else if ((s32)((u32)b ^ 0x80000000u) > wb)
            bl |= 4;
        b = fbits(v->y);
        if (b > wb)
            bl |= 8;
        else if ((s32)((u32)b ^ 0x80000000u) > wb)
            bl |= 0x10;
    }
    v->clip = bl;
    if (bl != 0)
        return;
    long double r = (long double)g_glideOne / v->w;
    long double oow = (long double)g_glideWScale * r;
    long double rx = r * v->x;
    long double ry = r * v->y;
    v->xow = (f32)rx;
    v->yow = (f32)ry;
    long double sx = rx * g_glideHalfW;
    long double sy = ry * g_glideHalfH;
    sx += g_glideCenterXSnap;
    sy += g_glideCenterYSnap;
    sx -= g_glideSnapBias;
    sy -= g_glideSnapBias;
    out->x = (f32)sx;
    out->y = (f32)sy;
    if (g_glideFlags & GLIDEF_CONST_OOW)
        copy32(&out->oow, &g_glideConstOow);
    else
        out->oow = (f32)oow;
    v->oow = (f32)oow;
    if (g_glideFlags & GLIDEF_FOG) {
        s32 z = fbits(v->z);
        if (fbits(g_glideFogStartN) > z)
            out->a = 0;
        else if (fbits(g_glideFogEndN) < z)
            out->a = g_glideFogAlphaMax;
        else
            out->a = (f32)(((long double)v->z - g_glideFogStartN) * g_glideFogScale);
    }
}
RE_HOOK(0x00574A70, glide_ProjectVertex);

// 00574850: transform `count` vertices (3 floats, or 4 s16 including padding, scaled by 1/256) by the current matrix into
// g_glideXfVerts and project them into g_glideVerts. count 0 loops 2^32 times, as in the original.
void glide_TransformVertices(void* src, s32 count, u8 isFloat)
{
    const f32* m = g_glideMatrix;
    GlideXfVertex* o = g_glideXfVerts;
    GrVertex* g = g_glideVerts;
    u32 n = count;
    const f32* sf = (const f32*)src;
    const s16* ss = (const s16*)src;
    do {
        long double x, y, z;
        if (isFloat) {
            x = sf[0];
            y = sf[1];
            z = sf[2];
            sf += 3;
        } else {
            x = (long double)ss[0] * g_glideS16VertScale;
            y = (long double)ss[1] * g_glideS16VertScale;
            z = (long double)ss[2] * g_glideS16VertScale;
            ss += 4;
        }
        o->x = (f32)((m[0] * x + m[1] * y) + (m[2] * z + m[3]));
        o->y = (f32)((m[4] * x + m[5] * y) + (m[6] * z + m[7]));
        o->z = (f32)((m[8] * x + m[9] * y) + (m[10] * z + m[11]));
        o->w = (f32)((x * m[12] + m[15]) + (z * m[14] + y * m[13]));
        glide_ProjectVertex(g, o);
        o++;
        g++;
    } while (--n);
    g_glideNextVert = count;
}
RE_HOOK(0x00574850, glide_TransformVertices);

// 00574bd0: screen-space textured rectangle (x0,y0)-(x1,y1) with texture rectangle (u0,v0)-(u1,v1), flat colour *rgba.
// The rectangle is clipped against 0..width / 0..height by interpolating the texture coordinates; fully outside or
// with the far corner left of / above 0 it draws nothing. thiscall: this = rgba.
void __fastcall glide_DrawSprite2D(u32* rgba, u32 edxUnused, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1)
{
    if (!(x0 >= 0.0f)) {
        if (!(x1 >= 0.0f))
            return;
        long double t = (long double)x1 - x0;
        x0 = 0.0f;
        long double k = 1.0L - (long double)x1 / t;
        u0 = (f32)(k * ((long double)u1 - u0) + u0);
    } else {
        long double w = (long double)g_halWidth;
        if (x1 > w) {
            if (x0 > w)
                return;
            long double t = (w - x0) * ((long double)u1 - u0);
            t = t / ((long double)x1 - x0);
            u1 = (f32)(t + u0);
            x1 = (f32)w;
        }
    }
    if (!(y0 >= 0.0f)) {
        if (!(y1 >= 0.0f))
            return;
        long double t = (long double)y1 - y0;
        y0 = 0.0f;
        long double k = 1.0L - (long double)y1 / t;
        v0 = (f32)(k * ((long double)v1 - v0) + v0);
    } else {
        long double h = (long double)g_halHeight;
        if (y1 > h) {
            if (y0 > h)
                return;
            long double t = (h - y0) * ((long double)v1 - v0);
            t = t / ((long double)y1 - y0);
            v1 = (f32)(t + v0);
            y1 = (f32)h;
        }
    }
    grConstantColorValue(*rgba);
    const long double B = 786432.0L;
    GrVertex* sv = g_glideSpriteVerts;
    long double bt = (long double)(s32)g_halBorderTop;
    long double X0 = ((long double)x0 + B) - B;
    sv[0].x = (f32)X0;
    long double Y0 = ((bt + y0) + B) - B;
    sv[0].y = (f32)Y0;
    long double X1 = ((long double)x1 + B) - B;
    sv[1].x = (f32)X1;
    sv[1].y = (f32)Y0;
    sv[2].x = (f32)X1;
    long double Y1 = ((bt + y1) + B) - B;
    sv[2].y = (f32)Y1;
    sv[3].x = (f32)X0;
    sv[3].y = (f32)Y1;
    volatile f32 a = (f32)((long double)g_glideConstOow * g_glideCurTex->sScale);
    volatile f32 b = (f32)((long double)g_glideConstOow * g_glideCurTex->tScale);
    u32 sel = g_glideTexTmuSel;
    sv[0].tmuvtx[sel].sow = (f32)((long double)a * u0);
    sv[0].tmuvtx[sel].tow = (f32)((long double)b * v0);
    sv[1].tmuvtx[sel].sow = (f32)((long double)a * u1);
    sv[1].tmuvtx[sel].tow = (f32)((long double)b * v0);
    sv[2].tmuvtx[sel].sow = (f32)((long double)a * u1);
    sv[2].tmuvtx[sel].tow = (f32)((long double)b * v1);
    sv[3].tmuvtx[sel].sow = (f32)((long double)a * u0);
    sv[3].tmuvtx[sel].tow = (f32)((long double)b * v1);
    for (int i = 0; i < 4; i++) {
        copy32(&sv[i].oow, &g_glideConstOow);
        copy32(&sv[i].tmuvtx[0].oow, &g_glideConstOow);
        copy32(&sv[i].tmuvtx[1].oow, &g_glideConstOow);
    }
    u32 type = g_glideHwConfig.SSTs[0].type;
    if (type == GR_SSTTYPE_SST96 || type == GR_SSTTYPE_AT3D)
        grDrawPolygonVertexList(4, sv);
    else
        grDrawPlanarPolygonVertexList(4, sv);
}
RE_HOOK(0x00574BD0, glide_DrawSprite2D);

// 00575110: clip the polygon in g_glideClipPoly (vertex indices, terminated by -1; the code first writes -1 to element 3, so it
// only handles triangles) against the six planes in g_glideClipPlaneOrder (Sutherland-Hodgman, ping-pong between
// g_glideClipPoly and g_glideClipPoly2). New vertices are appended to g_glideXfVerts / g_glideVerts from
// g_glideNextVert on (the counter is only kept in a local: g_glideNextVert itself is not advanced), interpolated with
// t stored as f32 and projected by glide_ProjectVertex. Draws with grDrawPolygon. Plane tests use the outcode bits.
void __fastcall glide_ClipDrawPolygon(u8 textured, u8 gouraud)
{
    s32 nextVert = g_glideNextVert;
    s32 count = 0;
    g_glideClipPoly[3] = -1;
    for (int p = 0; p < 6; p++) {
        u8 plane = g_glideClipPlaneOrder[p];
        s32* src = (p & 1) ? g_glideClipPoly2 : g_glideClipPoly;
        s32* dst = (p & 1) ? g_glideClipPoly : g_glideClipPoly2;
        if (src[0] == -1)
            return;
        count = 0;
        s32* sp = src;
        s32 cur = *sp;
        for (;;) {
            GlideXfVertex* C = xv(cur);
            if (!(plane & C->clip))
                dst[count++] = *sp;
            sp++;
            s32 nx = *sp;
            if (nx == -1)
                nx = src[0];
            GlideXfVertex* Nx = xv(nx);
            if ((u8)((Nx->clip ^ C->clip) & plane) != 0) {
                s32 ni = nextVert;
                dst[count++] = ni;
                nextVert++;
                GlideXfVertex* N = xv(ni);
                GrVertex* NG = gv(ni);
                GlideXfVertex *A, *B;
                GrVertex *AG, *BG;
                if (plane & C->clip) {
                    A = Nx;
                    AG = gv(nx);
                    B = C;
                    BG = gv(cur);
                } else {
                    A = C;
                    AG = gv(cur);
                    B = Nx;
                    BG = gv(nx);
                }
                f32 t = 0;
                switch (plane) {
                case 0x20:   // z = 0
                    t = (f32)((-(long double)A->z) / ((long double)B->z - A->z));
                    N->x = (f32)(((long double)B->x - A->x) * t + A->x);
                    N->z = 0.0f;
                    N->y = (f32)(((long double)B->y - A->y) * t + A->y);
                    N->w = (f32)(((long double)B->w - A->w) * t + A->w);
                    break;
                case 1:      // z = w, stored as z = 1.0
                    t = (f32)(((long double)1.0f - A->z) / ((long double)B->z - A->z));
                    N->x = (f32)(((long double)B->x - A->x) * t + A->x);
                    N->z = 1.0f;
                    N->y = (f32)(((long double)B->y - A->y) * t + A->y);
                    N->w = (f32)(((long double)B->w - A->w) * t + A->w);
                    break;
                case 2: {    // x = w
                    long double dw = (long double)B->w - A->w;
                    long double da = (long double)A->w - A->x;
                    long double dx = (long double)B->x - A->x;
                    t = (f32)(da / (dx - dw));
                    long double w = dw * t + A->w;
                    N->w = (f32)w;
                    N->x = (f32)w;
                    N->y = (f32)(((long double)B->y - A->y) * t + A->y);
                    N->z = (f32)(((long double)B->z - A->z) * t + A->z);
                    break;
                }
                case 4: {    // x = -w
                    long double dw = (long double)B->w - A->w;
                    long double sum = (long double)A->w + A->x;
                    long double d = (long double)A->x - B->x;
                    t = (f32)(sum / (d - dw));
                    long double w = dw * t + A->w;
                    N->w = (f32)w;
                    N->x = (f32)(-w);
                    N->y = (f32)(((long double)B->y - A->y) * t + A->y);
                    N->z = (f32)(((long double)B->z - A->z) * t + A->z);
                    break;
                }
                case 8: {    // y = w
                    long double da = (long double)A->w - A->y;
                    long double dy = (long double)B->y - A->y;
                    long double dw = (long double)B->w - A->w;
                    t = (f32)(da / (dy - dw));
                    N->x = (f32)(((long double)B->x - A->x) * t + A->x);
                    long double w = ((long double)B->w - A->w) * t + A->w;
                    N->w = (f32)w;
                    N->y = (f32)w;
                    N->z = (f32)(((long double)B->z - A->z) * t + A->z);
                    break;
                }
                case 0x10: { // y = -w
                    long double sum = (long double)A->w + A->y;
                    long double d = (long double)A->y - B->y;
                    long double dw = (long double)B->w - A->w;
                    t = (f32)(sum / (d - dw));
                    N->x = (f32)(((long double)B->x - A->x) * t + A->x);
                    long double w = ((long double)B->w - A->w) * t + A->w;
                    N->w = (f32)w;
                    N->y = (f32)(-w);
                    N->z = (f32)(((long double)B->z - A->z) * t + A->z);
                    break;
                }
                default:     // other plane codes never occur (t would be stale)
                    break;
                }
                if (gouraud) {
                    NG->r = (f32)(((long double)BG->r - AG->r) * t + AG->r);
                    NG->g = (f32)(((long double)BG->g - AG->g) * t + AG->g);
                    NG->b = (f32)(((long double)BG->b - AG->b) * t + AG->b);
                    NG->a = (f32)(((long double)BG->a - AG->a) * t + AG->a);
                }
                if (textured) {
                    N->u = (f32)(((long double)B->u - A->u) * t + A->u);
                    N->v = (f32)(((long double)B->v - A->v) * t + A->v);
                }
                glide_ProjectVertex(NG, N);
            }
            if (*sp == -1)
                break;
            cur = nx;
        }
        dst[count] = -1;
    }
    if (count == 0)
        return;
    s32* list = g_glideClipPoly;                // the last plane (5, odd) writes into g_glideClipPoly
    if (textured) {
        for (s32 i = 0; i < count; i++) {
            GrVertex* g = gv(list[i]);
            GlideXfVertex* v = xv(list[i]);
            g->tmuvtx[1].oow = v->oow;
            g->tmuvtx[0].oow = v->oow;
            g->tmuvtx[(u32)g_glideTexTmuSel & 0xff].sow = (f32)((long double)v->u * v->oow);
            g->tmuvtx[(u32)g_glideTexTmuSel & 0xff].tow = (f32)((long double)v->v * v->oow);
        }
    }
    grDrawPolygon(count, list, g_glideVerts);
}
RE_HOOK(0x00575110, glide_ClipDrawPolygon);


// 00574f30: draw one triangle given by three vertex indices (already transformed and projected): all inside ->
// grDrawTriangle (with the iterated texture coordinates s/w, t/w), partly inside -> clipped polygon, all outside one
// plane -> nothing.
void __fastcall glide_DrawTriangle(u16 i0, u16 i1, u32 i2arg, u8 textured, u8 gouraud)
{
    u32 a = i0, b = i1, c = i2arg & 0xffff;
    g_halTriCount++;
    GlideXfVertex* x = g_glideXfVerts;
    u8 c0 = x[a].clip, c1 = x[b].clip, c2 = x[c].clip;
    if ((u8)(c2 | c1 | c0) == 0) {
        if (textured) {
            u32 idx[3] = {a, b, c};
            for (int k = 0; k < 3; k++) {
                GrVertex* g = gv(idx[k]);
                GlideXfVertex* v = xv(idx[k]);
                g->tmuvtx[1].oow = v->oow;
                g->tmuvtx[0].oow = v->oow;
                g->tmuvtx[(u32)g_glideTexTmuSel & 0xff].sow = (f32)((long double)v->u * v->oow);
                g->tmuvtx[(u32)g_glideTexTmuSel & 0xff].tow = (f32)((long double)v->v * v->oow);
            }
        }
        grDrawTriangle(gv(a), gv(b), gv(c));
    } else if (!(c0 & c1 & c2)) {
        g_glideClipPoly[0] = a;
        g_glideClipPoly[1] = b;
        g_glideClipPoly[2] = c;
        glide_ClipDrawPolygon(textured, gouraud);
    }
}
RE_HOOK(0x00574F30, glide_DrawTriangle);

// 005755b0: write the vertex colours of a triangle (3 vertices) or quad (flags & 8) from `rgba` (4 bytes per vertex), or the
// lit colours when lighting is on and flags & 0x40. flags & 2: also the alpha (when fog is off; with fog the first
// colour is set as constant colour instead).
void __fastcall glide_SetVertexColours(GrVertex** v, u8* rgba, u32 flags, u16* idx, void* light)
{
    if (g_glideLightingOn && (flags & 0x40)) {
        f32 buf[16];
        light_ShadeVertices(buf, idx, rgba, (const u16*)light, flags);
        s32 n = (s32)(((flags & 8) | 0x10) >> 3);
        if (g_glideFlags & GLIDEF_FOG) {
            for (s32 i = n; i >= 0; i--) {
                copy32(&v[i]->r, &buf[i * 4 + 0]);
                copy32(&v[i]->g, &buf[i * 4 + 1]);
                copy32(&v[i]->b, &buf[i * 4 + 2]);
            }
            grConstantColorValue(*(u32*)rgba);
        } else {
            for (s32 i = n; i >= 0; i--) {
                copy32(&v[i]->r, &buf[i * 4 + 0]);
                copy32(&v[i]->g, &buf[i * 4 + 1]);
                copy32(&v[i]->b, &buf[i * 4 + 2]);
                copy32(&v[i]->a, &buf[i * 4 + 3]);
            }
        }
        return;
    }
    int nv = (flags & 8) ? 4 : 3;
    if (flags & 2) {
        if (!(g_glideFlags & GLIDEF_FOG)) {
            for (int i = 0; i < nv; i++)
                v[i]->a = (f32)rgba[i * 4 + 3];
        } else {
            grConstantColorValue(*(u32*)rgba);
        }
    }
    for (int i = 0; i < nv; i++) {
        v[i]->r = (f32)rgba[i * 4 + 0];
        v[i]->g = (f32)rgba[i * 4 + 1];
        v[i]->b = (f32)rgba[i * 4 + 2];
    }
}
RE_HOOK(0x005755B0, glide_SetVertexColours);

// 00574eb0: DL op: Gouraud triangle.
void __fastcall glide_DrawTriGouraud(HalDLTri* cmd)
{
    GrVertex* v[3];
    v[0] = gv(cmd->v[0]);
    v[1] = gv(cmd->v[1]);
    v[2] = gv(cmd->v[2]);
    glide_SetVertexColours(v, (u8*)cmd->rgba, cmd->polyFlags, cmd->v, cmd->n);
    glide_DrawTriangle(cmd->v[0], cmd->v[1], cmd->v[2], 0, 1);
}
RE_HOOK(0x00574EB0, glide_DrawTriGouraud);

// 00575a40: set the flat colour for the following triangle(s): the lit colour of the first vertex (light_ShadeVertices,
// each channel truncated like __ftol) when lighting is on and flags & 0x40, else *rgba.
void __fastcall glide_SetFlatColour(u8* rgba, u32 flags, u16* idx, void* light)
{
    if (g_glideLightingOn && (flags & 0x40)) {
        f32 buf[4];
        u8 c[4];
        light_ShadeVertices(buf, idx, rgba, (const u16*)light, flags);
        c[0] = (u8)(s32)(long long)buf[0];
        c[1] = (u8)(s32)(long long)buf[1];
        c[2] = (u8)(s32)(long long)buf[2];
        c[3] = (u8)(s32)(long long)buf[3];
        u32 col;
        memcpy(&col, c, 4);
        grConstantColorValue(col);
    } else {
        grConstantColorValue(*(u32*)rgba);
    }
}
RE_HOOK(0x00575A40, glide_SetFlatColour);

// 005758f0 / 005759c0: DL ops, textured triangles. The texture coordinates at cmd+0x20 (Gouraud) / cmd+0x14 (flat) are
// converted to s = (u + sBias) * sScale, t = (tBias + v) * tScale of the current texture.
static void set_uv(u16* idx, const f32* uv, int n)
{
    for (int k = 0; k < n; k++) {
        GlideXfVertex* x = xv(idx[k]);
        x->u = (f32)(((long double)uv[k * 2] + g_glideCurTex->sBias) * g_glideCurTex->sScale);
        x->v = (f32)(((long double)g_glideCurTex->tBias + uv[k * 2 + 1]) * g_glideCurTex->tScale);
    }
}

void __fastcall glide_DrawTriGouraudTex(HalDLTriTex* cmd)
{
    GrVertex* v[3];
    v[0] = gv(cmd->tri.v[0]);
    v[1] = gv(cmd->tri.v[1]);
    v[2] = gv(cmd->tri.v[2]);
    glide_SetVertexColours(v, (u8*)cmd->tri.rgba, cmd->tri.polyFlags, cmd->tri.v, cmd->tri.n);
    set_uv(cmd->tri.v, &cmd->uv[0][0], 3);
    glide_DrawTriangle(cmd->tri.v[0], cmd->tri.v[1], cmd->tri.v[2], 1, 1);
}
RE_HOOK(0x005758F0, glide_DrawTriGouraudTex);

void __fastcall glide_DrawTriFlatTex(HalDLTriFlatTex* cmd)
{
    // the normal indices come from the padding after the vertex indices, as in the original
    glide_SetFlatColour((u8*)&cmd->tri.rgba, cmd->tri.polyFlags, cmd->tri.v, &cmd->tri.pad);
    set_uv(cmd->tri.v, &cmd->uv[0][0], 3);
    glide_DrawTriangle(cmd->tri.v[0], cmd->tri.v[1], cmd->tri.v[2], 1, 0);
}
RE_HOOK(0x005759C0, glide_DrawTriFlatTex);

// 00575b60: draw a quad (4 indices): all inside -> grDrawPolygon; partly inside -> two clipped triangles
// (i0 i1 i2) and (i0 i2 i3); all outside one plane -> nothing. The outcode of the 4th vertex is part of the all-inside test.
void __fastcall glide_DrawQuad(u16 i0, u16 i1, u32 i2arg, u32 i3arg, u8 textured, u8 gouraud)
{
    u32 a = i0, b = i1, c = i2arg & 0xffff, d = i3arg & 0xffff;
    g_halTriCount += 2;
    GlideXfVertex* x = g_glideXfVerts;
    u8 c1 = x[b].clip, c2 = x[c].clip, c3 = x[d].clip, c0 = x[a].clip;
    if ((u8)(c3 | c2 | c1 | c0) == 0) {
        if (textured) {
            u32 idx[4] = {a, b, c, d};
            for (int k = 0; k < 4; k++) {
                GrVertex* g = gv(idx[k]);
                GlideXfVertex* v = xv(idx[k]);
                g->tmuvtx[1].oow = v->oow;
                g->tmuvtx[0].oow = v->oow;
                g->tmuvtx[(u32)g_glideTexTmuSel & 0xff].sow = (f32)((long double)v->u * v->oow);
                g->tmuvtx[(u32)g_glideTexTmuSel & 0xff].tow = (f32)((long double)v->v * v->oow);
            }
        }
        s32 list[4] = {(s32)a, (s32)b, (s32)c, (s32)d};
        grDrawPolygon(4, list, g_glideVerts);
    } else if (!(c0 & c1 & c2 & c3)) {
        g_glideClipPoly[0] = a;
        g_glideClipPoly[1] = b;
        g_glideClipPoly[2] = c;
        glide_ClipDrawPolygon(textured, gouraud);
        g_glideClipPoly[0] = a;
        g_glideClipPoly[1] = c;
        g_glideClipPoly[2] = d;
        glide_ClipDrawPolygon(textured, gouraud);
    }
}
RE_HOOK(0x00575B60, glide_DrawQuad);

// 00575ac0 / 00575de0 / 00575e20 / 00575f00: DL ops, quads.
void __fastcall glide_DrawQuadGouraud(HalDLQuad* cmd)
{
    GrVertex* v[4];
    for (int k = 0; k < 4; k++)
        v[k] = gv(cmd->v[k]);
    glide_SetVertexColours(v, (u8*)cmd->rgba, cmd->polyFlags, cmd->v, cmd->n);
    glide_DrawQuad(cmd->v[0], cmd->v[1], cmd->v[2], cmd->v[3], 0, 1);
}
RE_HOOK(0x00575AC0, glide_DrawQuadGouraud);

void __fastcall glide_DrawQuadFlat(HalDLQuadFlat* cmd)
{
    glide_SetFlatColour((u8*)&cmd->rgba, cmd->polyFlags, cmd->v, &cmd->n);
    glide_DrawQuad(cmd->v[0], cmd->v[1], cmd->v[2], cmd->v[3], 0, 0);
}
RE_HOOK(0x00575DE0, glide_DrawQuadFlat);

void __fastcall glide_DrawQuadGouraudTex(HalDLQuadTex* cmd)
{
    GrVertex* v[4];
    for (int k = 0; k < 4; k++)
        v[k] = gv(cmd->quad.v[k]);
    glide_SetVertexColours(v, (u8*)cmd->quad.rgba, cmd->quad.polyFlags, cmd->quad.v, cmd->quad.n);
    set_uv(cmd->quad.v, &cmd->uv[0][0], 4);
    glide_DrawQuad(cmd->quad.v[0], cmd->quad.v[1], cmd->quad.v[2], cmd->quad.v[3], 1, 1);
}
RE_HOOK(0x00575E20, glide_DrawQuadGouraudTex);

void __fastcall glide_DrawQuadFlatTex(HalDLQuadFlatTex* cmd)
{
    glide_SetFlatColour((u8*)&cmd->quad.rgba, cmd->quad.polyFlags, cmd->quad.v, &cmd->quad.n);
    set_uv(cmd->quad.v, &cmd->uv[0][0], 4);
    glide_DrawQuad(cmd->quad.v[0], cmd->quad.v[1], cmd->quad.v[2], cmd->quad.v[3], 1, 0);
}
RE_HOOK(0x00575F00, glide_DrawQuadFlatTex);

// 005763f0: insert triangle (i0, i1, i2) into the depth-sorted doubly linked list of g_glideSortTris (pool of 128 nodes,
// g_glideSortCount used, g_glideSortHead first node, g_glideSortCur the last inserted node = search start). The key is the
// mean z of the three vertices; g_glideSortDir selects the walk direction. A NaN depth compares as "less". Quirks kept: an
// empty list (Cur == -1) always uses node 0 and makes Cur = Count; there is no bounds check on the pool.
void __fastcall glide_SortTriInsert(s32 i0, s32 i1, s32 i2, u8 noCull)
{
    GlideXfVertex* xf = g_glideXfVerts;
    long double depth = (((long double)xf[i0].z + xf[i1].z) + xf[i2].z) * 0x1.555556p-2L;   // the f32 constant 0.33333334f (a plain float literal would be taken as the decimal value in long double)
    GlideSortTri* T = g_glideSortTris;
    s16 s = g_glideSortCur;
    if (s == -1) {
        T[0].depth = (f32)depth;
        T[0].next = -1;
        T[0].prev = -1;
        s16 cnt = g_glideSortCount;
        T[0].i0 = i0;
        g_glideSortCur = cnt;
        T[0].i2 = i2;
        g_glideSortHead = 0;
        T[0].i1 = i1;
        T[0].noCull = noCull;
        g_glideSortCount = cnt + 1;
        return;
    }
    u32 dir = g_glideSortDir;
    u32 lt = !(depth >= (long double)T[s].depth);          // fcom + test ah,1: also true for a NaN
    s16 b;
    s16 n;
    if ((dir ^ lt) != 0) {
        // walk towards .prev
        do {
            b = s;
            s = T[b].prev;
            g_glideSortPrev = b;
            if (s == -1)
                break;
            lt = !(depth >= (long double)T[s].depth);
        } while ((dir ^ lt) != 0);
        b = g_glideSortPrev;
        n = g_glideSortCount;
        T[n].depth = (f32)depth;
        T[n].i0 = i0;
        T[n].i1 = i1;
        T[n].i2 = i2;
        T[n].noCull = noCull;
        T[n].next = b;
        T[n].prev = s;
        if (s != -1)
            T[s].next = n;
        else
            g_glideSortHead = n;
        T[b].prev = n;
    } else {
        // walk towards .next
        u32 ge;
        do {
            b = s;
            s = T[b].next;
            g_glideSortPrev = b;
            if (s == -1)
                break;
            ge = (depth >= (long double)T[s].depth);
        } while ((dir ^ ge) != 0);
        n = g_glideSortCount;
        T[n].depth = (f32)depth;
        T[n].i0 = i0;
        T[n].i1 = i1;
        T[n].i2 = i2;
        T[n].noCull = noCull;
        T[n].prev = b;
        T[n].next = s;
        if (s != -1)
            T[s].prev = n;
        T[b].next = n;
    }
    g_glideSortCur = n;
    g_glideSortCount = n + 1;
}
RE_HOOK(0x005763F0, glide_SortTriInsert);

RE_FUNC(0x00582110, void, __fastcall, hmap_BuildGrid, (const s8* heights, const u8* colors, const u8* lod, const f32* scale, u32 colorShift, u32 size));
RE_FUNC(0x005837D0, s32, __cdecl, hmap_GenerateGrid, (s16 size, f32 sx, f32 sy, f32 sz));
#define g_hmapSide    RE_GLOBAL(0x0072b574, u16)
RE_VAR(0x0072B564, f32 *, g_hmapBufB);  // BufB: RGBA floats, 16 bytes per grid vertex
RE_VAR(0x0072B56C, f32 *, g_hmapBufC);  // BufC: x, y, z per grid vertex

// 00575f90: DL op: heightmap terrain patch. Builds the grid (hmap_BuildGrid / hmap_GenerateGrid), copies the vertex colours,
// optionally the texture coordinates ((column / (side-1) + sBias) * sScale, (row counter / (side-1) + tBias) * tScale with the
// row counter running DOWN from side-1), transforms and projects the grid, sorts the two triangles of every cell plus
// crack-fill triangles on the edges whose neighbour has another LOD, and draws them back to front (with culling switched
// off for the crack fillers when culling is enabled).
void __fastcall glide_DrawTerrainPatch(const HeightPatch* cmd, u8 textured)
{
    f32 scale[5];
    for (int k = 0; k < 5; k++)
        scale[k] = (f32)((long double)cmd->morph[k] * 1.52587890625e-05f);
    hmap_BuildGrid(cmd->heights, cmd->colors, &cmd->lod, scale, cmd->unk_15, cmd->unk_20);
    f32 sz = (f32)((long double)cmd->z * 0.00390625f);
    f32 sy = (f32)((long double)cmd->y * 0.00390625f);
    f32 sx = (f32)((long double)cmd->x * 0.00390625f);
    s32 total = hmap_GenerateGrid((s16)cmd->unk_22, sx, sy, sz);
    s32 v = 0;
    for (s32 r = (s32)g_hmapSide - 1; r >= 0; r--) {
        for (s32 j = 0; j < (s32)g_hmapSide; j++, v++) {
            GrVertex* g = g_glideVerts + v;
            const u32* col = (const u32*)((u8*)g_hmapBufB + v * 16);
            memcpy(&g->r, &col[0], 4);
            col = (const u32*)((u8*)g_hmapBufB + v * 16);
            memcpy(&g->g, (const u8*)col + 4, 4);
            memcpy(&g->b, (const u8*)col + 8, 4);
            memcpy(&g->a, (const u8*)col + 12, 4);
            if (textured) {
                GlideXfVertex* x = g_glideXfVerts + v;
                s32 den = (s32)g_hmapSide - 1;
                x->u = (f32)(((long double)j / den + g_glideCurTex->sBias) * g_glideCurTex->sScale);
                den = (s32)g_hmapSide - 1;
                x->v = (f32)(((long double)r / den + g_glideCurTex->tBias) * g_glideCurTex->tScale);
            }
        }
    }
    glide_TransformVertices(g_hmapBufC, total, 1);
    g_glideSortDir = (u8)(~cmd->unk_2e) & 1;
    g_glideSortCur = -1;
    g_glideSortCount = 0;
    s32 side = g_hmapSide;
    for (s32 r = 0; r < side - 1; r++) {
        for (s32 c = 0; c < side - 1; c++) {
            s32 idx = side * r + c;
            glide_SortTriInsert(idx, idx + 1, idx + side + 1, 0);
            side = g_hmapSide;
            glide_SortTriInsert(idx, idx + side + 1, idx + side, 0);
            side = g_hmapSide;
        }
    }
    side = g_hmapSide;
    if (cmd->lod != cmd->edgeLod[2] && side - 1 > 1) {
        for (s32 k = 1; k < side - 1; k += 2) {
            glide_SortTriInsert(k - 1, k + 1, k, 1);
            side = g_hmapSide;
        }
    }
    if (cmd->lod != cmd->edgeLod[3] && side - 1 > 1) {
        s32 idx = (side - 1) * side + 1;
        for (s32 k = 1; k < side - 1; k += 2, idx += 2) {
            glide_SortTriInsert(idx, idx + 1, idx - 1, 1);
            side = g_hmapSide;
        }
    }
    if (cmd->lod != cmd->edgeLod[0] && side - 1 > 1) {
        s32 idx = side;
        for (s32 k = 1; k < side - 1; k += 2) {
            glide_SortTriInsert(idx - side, idx, idx + side, 1);
            side = g_hmapSide;
            idx += side * 2;
        }
    }
    if (cmd->lod != cmd->edgeLod[1] && side - 1 > 1) {
        s32 idx = side * 2 - 1;
        for (s32 k = 1; k < side - 1; k += 2) {
            glide_SortTriInsert(idx, idx + side, idx - side, 1);
            side = g_hmapSide;
            idx += side * 2;
        }
    }
    s16 cur = g_glideSortHead;
    g_glideSortCur = cur;
    if (g_glideFlags & GLIDEF_CULL) {
        u8 culling = 1;
        for (;;) {
            GlideSortTri* t = &g_glideSortTris[cur];
            if (t->noCull) {
                if (culling) {
                    grCullMode(0);
                    culling = 0;
                    cur = g_glideSortCur;
                }
            } else if (!culling) {
                grCullMode(2);
                culling = 1;
                cur = g_glideSortCur;
            }
            t = &g_glideSortTris[cur];
            glide_DrawTriangle((u16)t->i0, (u16)t->i1, (u16)t->i2, textured, 1);
            cur = g_glideSortTris[g_glideSortCur].next;
            g_glideSortCur = cur;
            if (cur == -1)
                break;
        }
        if (!culling)
            grCullMode(2);
    } else {
        for (;;) {
            GlideSortTri* t = &g_glideSortTris[cur];
            glide_DrawTriangle((u16)t->i0, (u16)t->i1, (u16)t->i2, textured, 1);
            cur = g_glideSortTris[g_glideSortCur].next;
            g_glideSortCur = cur;
            if (cur == -1)
                break;
        }
    }
}
RE_HOOK(0x00575F90, glide_DrawTerrainPatch);

// ---------------------------------------------------------------------------------------------------------------------
// 00573da0: display list interpreter. A display list is a chain of blocks (HalDLBlock); the data is a
// stream of commands, byte 0 = opcode, each command has a fixed size. Original quirks kept: the call stack has room for 8
// levels with no check; an unknown opcode (> 0x53 or in a gap) is never skipped and
// loops forever; opcode 0x22 runs the Gouraud triangle; the clip window of opcode 4 is validated and rewritten in place.
RE_FUNC(0x00569F10, void, __cdecl, hal_TimerStartRender, (void));
RE_FUNC(0x00569F20, void, __cdecl, hal_TimerStopRender, (void));
RE_FUNC(0x00569F00, HalDLBlock*, __fastcall, hal_DLBlockFromData, (u8* data));
RE_FUNC(0x00576680, void, __cdecl, glide_UpdateFogRange, (void));
RE_FUNC(0x00568390, void, __fastcall, hal_Mtx44MulMtx, (const f32* proj, const void* m, f32* out));
RE_FUNC(0x0056FD90, u8, __fastcall, glide_TexBind, (GlideTexture* tex));
RE_FUNC(0x00581ED0, void, __cdecl, light_InitPool, (void));
RE_FUNC(0x00581EC0, void, __fastcall, light_SetAmbient, (void* ctx));
RE_FUNC(0x00581E50, void, __fastcall, light_SetVertexArrays, (void* verts, u32 numVerts, u8 vertsFloat, void* normals, u32 numNormals, u8 normalsFloat));
RE_FUNC(0x00581FB0, void, __cdecl, light_Prepare, (void));
RE_FUNC(0x00581F60, void, __fastcall, light_Add, (void* src, u8 viewLight));
RE_FUNC(0x00581F10, void, __cdecl, light_FreeObjectLights, (void));
RE_FUNC(0x00581E90, void, __fastcall, light_SetMatrix, (void* m));
#define g_halModeHeight RE_GLOBAL(0x007907e6, s16)
#define g_halMaterialsBase RE_ADDR(0x0079AE80)

static inline HalMaterial* material(u32 idx)
{
    return (HalMaterial*)g_halMaterialsBase + idx;
}

u8 __fastcall glide_ExecuteDisplayList(u8* dl)
{
    u8* esi = dl;
    HalDLBlock* blk;
    u8 depth = 0;
    struct { u8* pc; HalDLBlock* blk; } stack[8];

    hal_TimerStartRender();
    blk = hal_DLBlockFromData(dl);
    for (;;) {
        u8 op = *esi;
        switch (op) {
        case 0xff:
            blk = blk->next;
            esi = blk->data;
            break;
        case 0x00:
            if (depth == 0) {
                hal_TimerStopRender();
                return 1;
            }
            depth--;
            blk = stack[depth].blk;
            esi = stack[depth].pc;
            break;
        case 0x02:
            stack[depth].blk = blk;
            stack[depth].pc = esi + sizeof(HalDLPointer);
            depth++;
            // fall through
        case 0x01:
            esi = ((const HalDLPointer*)esi)->list;
            blk = hal_DLBlockFromData(esi);
            break;
        case 0x04: {
            HalDLViewport* vp = (HalDLViewport*)esi;
            u16 x0 = vp->x0, y0 = vp->y0, x1 = vp->x1, y1 = vp->y1;
            if ((s16)x0 < 0 || (s16)y0 < 0 || (s32)x1 >= (s32)g_halWidth || (s32)y1 >= (s32)g_halModeHeight || x0 > x1 || y0 > y1) {
                vp->y0 = 0;
                vp->x0 = 0;
                vp->x1 = (s16)(g_halWidth - 1);
                vp->y1 = (s16)(g_halModeHeight - 1);
            }
            grClipWindow((u16)vp->x0, (u16)vp->y0, (u32)(u16)vp->x1 + 1, (u32)(u16)vp->y1 + 1);
            copy32(&g_glideNear, &vp->zNear);
            copy32(&g_glideFar, &vp->zFar);
            g_glideWRatio = (f32)(((long double)g_glideNear * 52428.0f) / g_glideFar);
            g_glideWScale = (f32)(1.0L / g_glideWRatio);
            glide_UpdateFogRange();
            esi += 0x14;
            break;
        }
        case 0x05:
            hal_Mtx44MulMtx(g_glideViewMatrixPtr, ((const HalDLPointer*)esi)->matrix, g_glideMatrix);
            esi += sizeof(HalDLPointer);
            break;
        case 0x06:
            g_glideViewMatrixPtr = ((const HalDLPointer*)esi)->projection->m;
            esi += sizeof(HalDLPointer);
            break;
        case 0x03:
            grColorMask(((HalDLClear*)esi)->clearColor, 1);
            grDepthMask(((HalDLClear*)esi)->clearDepth);
            grBufferClear(*(u32*)&((HalDLClear*)esi)->r, 0, 0xffff);
            grColorMask(1, 0);
            grDepthMask(1);
            esi += 8;
            break;
        case 0x11:
            grDepthBufferMode(2);
            grAlphaTestReferenceValue(0x80);
            grColorMask(1, 0);
            esi += 4;
            light_InitPool();
            g_glideLightingOn = 0;
            if (g_glideBorderTop != 0) {
                grDepthMask(0);
                grClipWindow(0, 0, (s32)g_halWidth, (s32)g_glideBorderTop);
                grBufferClear(0, 0, 0xffff);
            }
            if (g_glideBorderBottom != 0) {
                grDepthMask(0);
                grClipWindow(0, (s32)g_halModeHeight - (s32)g_glideBorderBottom - 1, (s32)g_halWidth, (s32)g_halModeHeight);
                grBufferClear(0, 0, 0xffff);
            }
            grDepthMask(1);
            break;
        case 0x07: {
            const HalDLRenderMode* rm = (const HalDLRenderMode*)esi;
            if (rm->flags & 2) {
                long double t = (long double)rm->depthDen / ((long double)rm->depthNum * 52428.0f);
                if (rm->fogStart >= 0.0f)
                    t = t * rm->nearOverFog;
                g_glideConstOow = (f32)t;
                g_glideFlags |= 1;
                grHints(0, 0xa);
            } else {
                g_glideFlags &= ~1u;
                grHints(0, 0);
            }
            u32 f = !(rm->flags & 1);
            grTexFilterMode(0, f, f);
            if (g_glideNumTmus > 1)
                grTexFilterMode(1, f, f);
            if (rm->flags & 4) {
                grFogMode(1);
                g_glideFlags |= 0x10;
            } else {
                grFogMode(0);
                g_glideFlags &= ~0x10u;
            }
            switch (rm->dither) {
            case 0: grDitherMode(0); break;
            case 1: grDitherMode(1); break;
            case 2:
            case 3: grDitherMode(2); break;
            default: break;
            }
            esi += 0x14;
            break;
        }
        case 0x08:
            if (esi[1])
                g_glideFlags |= 2;
            else
                g_glideFlags &= ~2u;
            esi += 4;
            break;
        case 0x09:
            grDepthBufferFunction(esi[2] ? 3 : 7);
            grDepthMask(esi[1] ? 1 : 0);
            esi += 4;
            break;
        case 0x0a: {
            if (g_glideFlags & 2) {
                grColorCombine(1, 0, 0, 2, 0);
                grAlphaCombine(1, 0, (g_glideFlags & 0x10) ? 1 : 0, 2, 0);
            } else {
                grColorCombine(1, 0, 1, 2, 0);
                grAlphaCombine(1, 0, 1, 2, 0);
            }
            grAlphaTestFunction(7);
            void* m = material(((HalDLHeader*)esi)->w2);
            u8 on = g_glideLightingOn;
            g_glideCurMaterial = m;
            if (on)
                light_SetAmbient(m);
            esi += 4;
            break;
        }
        case 0x0b: {
            const HalDLVertices* v = (const HalDLVertices*)esi;
            glide_TransformVertices(v->verts, (s32)v->count, v->isFloat);
            if (g_glideLightingOn && v->normalCount != 0)
                light_SetVertexArrays(v->verts, v->count, v->isFloat, v->normals, v->normalCount, v->b2);
            esi += sizeof(HalDLVertices);
            break;
        }
        case 0x0c: {
            const HalDLScreen* o = (const HalDLScreen*)esi;
            esi += 0x14;
            copy32(&g_glideCenterX, &o->centerX);
            copy32(&g_glideCenterY, &o->centerY);
            g_glideHalfW = (f32)((long double)o->width * g_d3dTexelBias);
            g_glideHalfH = (f32)((long double)o->height * g_d3dTexelBias);
            g_glideCenterXSnap = (f32)((long double)g_glideCenterX + 786432.0f);
            g_glideCenterYSnap = (f32)((long double)g_glideCenterY + 786432.0f);
            break;
        }
        case 0x0d:
            if (esi[1]) {
                grCullMode(2);
                g_glideFlags |= 4;
            } else {
                grCullMode(0);
                g_glideFlags &= ~4u;
            }
            esi += 4;
            break;
        case 0x0e:
            switch (esi[1]) {
            case 0: grAlphaBlendFunction(4, 0, 4, 0); break;
            case 1: grAlphaBlendFunction(1, 5, 4, 0); break;
            case 2: grAlphaBlendFunction(4, 4, 4, 0); break;
            default: break;
            }
            esi += 4;
            break;
        case 0x0f: {
            GlideTexture* t = g_glideTextures[material(((HalDLHeader*)esi)->w2)->texture];
            g_glideCurTex = t;
            if (!glide_TexBind(t)) {
                esi += 4;
                break;
            }
            // TMU selection, texture sources, clamp modes, combine, alpha test and mip map mode of the bound texture
            t = g_glideCurTex;
            u8 bl;
            if (t->tmuBlock[0] != NULL) {
                g_glideTexTmuSel = 0;
                bl = 1;
            } else {
                g_glideTexTmuSel = 1;
                bl = 0;
            }
            if (t->tmuBlock[1] != NULL)
                bl |= 2;
            u8 m0 = bl & 1;
            if (m0) {
                grTexSource(0, t->tmuBlock[0]->start, 3, &t->info);
                t = g_glideCurTex;
            }
            u8 m1 = bl & 2;
            if (m1) {
                grTexSource(1, t->tmuBlock[1]->start, 3, t->splitTmu ? &t->info2 : &t->info);
                t = g_glideCurTex;
            }
            if (m0) {
                u32 x = (u16)~t->flags;
                grTexClampMode(0, (x >> 9) & 1, (x >> 8) & 1);
                t = g_glideCurTex;
            }
            if (m1) {
                u32 x = (u16)~t->flags;
                grTexClampMode(1, (x >> 9) & 1, (x >> 8) & 1);
                t = g_glideCurTex;
            }
            if (bl == 3) {
                if (t->splitTmu) {
                    grTexCombine(0, 8, 8, 8, 8, 0, 0);
                    grTexCombine(1, 1, 0, 1, 0, 0, 0);
                    t = g_glideCurTex;
                }
            } else if (m0) {
                grTexCombine(0, 1, 0, 1, 0, 0, 0);
                t = g_glideCurTex;
            } else {
                grTexCombine(0, 3, 8, 3, 8, 0, 0);
                grTexCombine(1, 1, 0, 1, 0, 0, 0);
                t = g_glideCurTex;
            }
            grAlphaTestFunction((t->flags & 0x4000) ? 4 : 7);
            if (m0)
                grTexMipMapMode(0, t->numLods == 1 ? 0 : 1, 0);
            if (m1) {
                t = g_glideCurTex;
                grTexMipMapMode(1, t->numLods == 1 ? 0 : 1, 0);
            }
            {
                void* m = material(((HalDLHeader*)esi)->w2);
                u8 on = g_glideLightingOn;
                g_glideCurMaterial = m;
                if (on)
                    light_SetAmbient(m);
            }
            esi += 4;
            break;
        }
        case 0x10: {
            u8 mode = esi[1];
            if (mode == 0) {
                grColorCombine(3, 8, 1, 1, 0);
                if (esi[2] != 0 || (g_glideCurTex->flags & 0x4000))
                    grAlphaCombine(3, 8, 1, 1, 0);
            } else if (mode == 1) {
                if (g_glideFlags & 2) {
                    grColorCombine(3, 1, 0, 1, 0);
                    if (esi[2]) {
                        if (g_glideCurTex->flags & 0xac00) {
                            if (g_glideFlags & 0x10)
                                grAlphaCombine(3, 1, 1, 1, 0);
                            else
                                grAlphaCombine(3, 1, 0, 1, 0);
                        } else {
                            if (g_glideFlags & 0x10)
                                grAlphaCombine(1, 0, 1, 2, 0);
                            else
                                grAlphaCombine(1, 0, 0, 2, 0);
                        }
                    } else if (g_glideCurTex->flags & 0x4000) {
                        grAlphaCombine(3, 8, 1, 1, 0);
                    }
                } else {
                    grColorCombine(3, 1, 1, 1, 0);
                    if (esi[2]) {
                        if (g_glideCurTex->flags & 0xac00)
                            grAlphaCombine(3, 1, 1, 1, 0);
                        else
                            grAlphaCombine(1, 0, 1, 2, 0);
                    } else if (g_glideCurTex->flags & 0x4000) {
                        grAlphaCombine(3, 8, 1, 1, 0);
                    }
                }
            }
            esi += 4;
            break;
        }
        case 0x20: glide_DrawTriGouraud((HalDLTri*)esi); esi += 0x20; break;
        case 0x21: glide_DrawTriGouraudTex((HalDLTriTex*)esi); esi += 0x38; break;
        case 0x22: glide_DrawTriGouraud((HalDLTri*)esi); esi += 0x14; break;
        case 0x23: glide_DrawTriFlatTex((HalDLTriFlatTex*)esi); esi += 0x2c; break;
        case 0x30: glide_DrawQuadGouraud((HalDLQuad*)esi); esi += 0x28; break;
        case 0x31: glide_DrawQuadGouraudTex((HalDLQuadTex*)esi); esi += 0x48; break;
        case 0x32: glide_DrawQuadFlat((HalDLQuadFlat*)esi); esi += 0x14; break;
        case 0x33: glide_DrawQuadFlatTex((HalDLQuadFlatTex*)esi); esi += 0x34; break;
        case 0x40: {
            HalDLRect* r = (HalDLRect*)esi;
            glide_DrawSprite2D((u32*)&r->r, 0, r->x0, r->y0, r->x1, r->y1, r->u0, r->v0, r->u1, r->v1);
            esi += 0x28;
            break;
        }
        case 0x41:
            glide_DrawTerrainPatch(&((HalDLHeightmap*)esi)->patch, ((HalDLHeightmap*)esi)->textured);
            esi += sizeof(HalDLHeightmap);
            break;
        case 0x50:
            light_Add(&((HalDLLight*)esi)->light, ((HalDLLight*)esi)->viewLight);
            esi += sizeof(HalDLLight);
            break;
        case 0x51:
            light_FreeObjectLights();
            esi += 4;
            break;
        case 0x52:
            g_glideLightingOn = esi[1];
            if (esi[1])
                light_Prepare();
            esi += 4;
            break;
        case 0x53:
            light_SetMatrix(((const HalDLPointer*)esi)->matrix);
            esi += sizeof(HalDLPointer);
            break;
        default:
            break;      // unknown opcode: the original keeps interpreting the same byte forever
        }
    }
}
RE_HOOK(0x00573DA0, glide_ExecuteDisplayList);
