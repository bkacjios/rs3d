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
#include "renderer/glide.h"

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
RE_HOOK(0x00574a70, glide_ProjectVertex);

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
RE_HOOK(0x00574bd0, glide_DrawSprite2D);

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
RE_HOOK(0x00574f30, glide_DrawTriangle);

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
RE_HOOK(0x005755b0, glide_SetVertexColours);

// 00574eb0: DL op: Gouraud triangle (cmd: +4 flags, +8 three vertex indices, +0xe normal indices, +0x14 colours).
void __fastcall glide_DrawTriGouraud(u8* cmd)
{
    GrVertex* v[3];
    v[0] = gv(*(u16*)(cmd + 8));
    v[1] = gv(*(u16*)(cmd + 0xa));
    v[2] = gv(*(u16*)(cmd + 0xc));
    glide_SetVertexColours(v, cmd + 0x14, *(u32*)(cmd + 4), (u16*)(cmd + 8), cmd + 0xe);
    glide_DrawTriangle(*(u16*)(cmd + 8), *(u16*)(cmd + 0xa), *(u16*)(cmd + 0xc), 0, 1);
}
RE_HOOK(0x00574eb0, glide_DrawTriGouraud);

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
RE_HOOK(0x00575a40, glide_SetFlatColour);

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

void __fastcall glide_DrawTriGouraudTex(u8* cmd)
{
    GrVertex* v[3];
    v[0] = gv(*(u16*)(cmd + 8));
    v[1] = gv(*(u16*)(cmd + 0xa));
    v[2] = gv(*(u16*)(cmd + 0xc));
    glide_SetVertexColours(v, cmd + 0x14, *(u32*)(cmd + 4), (u16*)(cmd + 8), cmd + 0xe);
    set_uv((u16*)(cmd + 8), (const f32*)(cmd + 0x20), 3);
    glide_DrawTriangle(*(u16*)(cmd + 8), *(u16*)(cmd + 0xa), *(u16*)(cmd + 0xc), 1, 1);
}
RE_HOOK(0x005758f0, glide_DrawTriGouraudTex);

void __fastcall glide_DrawTriFlatTex(u8* cmd)
{
    glide_SetFlatColour(cmd + 0x10, *(u32*)(cmd + 4), (u16*)(cmd + 8), cmd + 0xe);
    set_uv((u16*)(cmd + 8), (const f32*)(cmd + 0x14), 3);
    glide_DrawTriangle(*(u16*)(cmd + 8), *(u16*)(cmd + 0xa), *(u16*)(cmd + 0xc), 1, 0);
}
RE_HOOK(0x005759c0, glide_DrawTriFlatTex);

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
RE_HOOK(0x00575b60, glide_DrawQuad);

// 00575ac0 / 00575de0 / 00575e20 / 00575f00: DL ops, quads (cmd: +4 flags, +8 four vertex indices, +0x10 / 0x18 colours).
void __fastcall glide_DrawQuadGouraud(u8* cmd)
{
    GrVertex* v[4];
    for (int k = 0; k < 4; k++)
        v[k] = gv(*(u16*)(cmd + 8 + k * 2));
    glide_SetVertexColours(v, cmd + 0x18, *(u32*)(cmd + 4), (u16*)(cmd + 8), cmd + 0x10);
    glide_DrawQuad(*(u16*)(cmd + 8), *(u16*)(cmd + 0xa), *(u16*)(cmd + 0xc), *(u16*)(cmd + 0xe), 0, 1);
}
RE_HOOK(0x00575ac0, glide_DrawQuadGouraud);

void __fastcall glide_DrawQuadFlat(u8* cmd)
{
    glide_SetFlatColour(cmd + 0x10, *(u32*)(cmd + 4), (u16*)(cmd + 8), cmd + 2);
    glide_DrawQuad(*(u16*)(cmd + 8), *(u16*)(cmd + 0xa), *(u16*)(cmd + 0xc), *(u16*)(cmd + 0xe), 0, 0);
}
RE_HOOK(0x00575de0, glide_DrawQuadFlat);

void __fastcall glide_DrawQuadGouraudTex(u8* cmd)
{
    GrVertex* v[4];
    for (int k = 0; k < 4; k++)
        v[k] = gv(*(u16*)(cmd + 8 + k * 2));
    glide_SetVertexColours(v, cmd + 0x18, *(u32*)(cmd + 4), (u16*)(cmd + 8), cmd + 0x10);
    set_uv((u16*)(cmd + 8), (const f32*)(cmd + 0x28), 4);
    glide_DrawQuad(*(u16*)(cmd + 8), *(u16*)(cmd + 0xa), *(u16*)(cmd + 0xc), *(u16*)(cmd + 0xe), 1, 1);
}
RE_HOOK(0x00575e20, glide_DrawQuadGouraudTex);

void __fastcall glide_DrawQuadFlatTex(u8* cmd)
{
    glide_SetFlatColour(cmd + 0x10, *(u32*)(cmd + 4), (u16*)(cmd + 8), cmd + 2);
    set_uv((u16*)(cmd + 8), (const f32*)(cmd + 0x14), 4);
    glide_DrawQuad(*(u16*)(cmd + 8), *(u16*)(cmd + 0xa), *(u16*)(cmd + 0xc), *(u16*)(cmd + 0xe), 1, 0);
}
RE_HOOK(0x00575f00, glide_DrawQuadFlatTex);
