// RE_MODERN_RENDERER: ray-traced sun shadows (lighting "ray traced" on the video page). Not original code.
//
// modern_exec.c hands over the solid triangles in view space (modern_RtAddTri), in groups: the views seen through one
// camera (a mission draws the sky, the world, the cockpit ... as views of their own). At the end of the list
// modern_RtBuild makes a bounding volume hierarchy of each group and packs them into RGBA32F texels for the fragment shader
// (raytrace.sh), which sends one ray per pixel toward its group's sun.
//
// Texels: first the nodes, two each: (min x, y, z, first child or first triangle) and (max x, y, z, triangles; 0 = inner
// node, whose children are the node named and the one after it). Then the triangles, three each: their corners, the
// first one's w 1 if the triangle is terrain, the second's its front, the third's its object (modern_RtAddTri).
#ifdef RE_MODERN_RENDERER
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern.h"

enum { LEAF_TRIS = 4, STACK = 64 };

typedef struct Tri { f32 v[3][3]; u8 terrain; s8 front; u32 object; } Tri;
typedef struct Box { f32 lo[3], hi[3]; } Box;
typedef struct Node { Box box; u32 first, count; } Node;   // count 0: children first, first + 1

static Tri* s_tris;
static u32 s_triCount;
static f32 (*s_center)[3];
static u32* s_index;
static Node* s_nodes;
static u32 s_nodeCount;
static f32* s_texels;
static u32 s_groupCount, s_groupFirst[MODERN_RT_GROUPS];
static u8  s_groupSun[MODERN_RT_GROUPS];
static f32 s_sun[MODERN_RT_GROUPS][3];
static f32 s_reach[MODERN_RT_GROUPS], s_dark[MODERN_RT_GROUPS];

void modern_RtBegin(void)
{
    s_triCount = 0;
    s_groupCount = 0;
}

static int Allocate(void)
{
    if (s_tris)
        return 1;
    s_tris = malloc(MODERN_RT_MAX_TRIS * sizeof *s_tris);
    s_center = malloc(MODERN_RT_MAX_TRIS * sizeof *s_center);
    s_index = malloc(MODERN_RT_MAX_TRIS * sizeof *s_index);
    s_nodes = malloc((2 * MODERN_RT_MAX_TRIS + MODERN_RT_GROUPS) * sizeof *s_nodes);
    s_texels = malloc(MODERN_RT_TEXELS * 4 * sizeof *s_texels);
    if (!s_tris || !s_center || !s_index || !s_nodes || !s_texels) {
        modern_RtFree();
        return 0;
    }
    return 1;
}

int modern_RtGroup(void)
{
    if (s_groupCount == MODERN_RT_GROUPS || !Allocate())
        return -1;
    s_groupFirst[s_groupCount] = s_triCount;
    s_groupSun[s_groupCount] = 0;
    s_reach[s_groupCount] = 0.0f;
    s_dark[s_groupCount] = 0.0f;
    return (int)s_groupCount++;
}

void modern_RtSetSun(int group, const f32* toSun)
{
    memcpy(s_sun[group], toSun, sizeof s_sun[group]);
    s_groupSun[group] = 1;
}

void modern_RtSetReach(int group, f32 reach, f32 dark)
{
    s_reach[group] = reach;
    s_dark[group] = dark;
}

int modern_RtHasSun(int group)
{
    return s_groupSun[group];
}

void modern_RtAddTri(const f32* a, const f32* b, const f32* c, int terrain, int front, u32 object)
{
    if (s_triCount == MODERN_RT_MAX_TRIS || !s_groupCount || !s_tris)
        return;
    Tri* t = &s_tris[s_triCount];
    memcpy(t->v[0], a, 12);
    memcpy(t->v[1], b, 12);
    memcpy(t->v[2], c, 12);
    t->terrain = (u8)(terrain != 0);
    t->front = (s8)front;
    t->object = object;
    for (int k = 0; k < 3; k++)
        s_center[s_triCount][k] = (a[k] + b[k] + c[k]) * (1.0f / 3.0f);
    s_index[s_triCount] = s_triCount;
    s_triCount++;
}

static void Bounds(Box* b, u32 first, u32 count)
{
    for (int k = 0; k < 3; k++) {
        b->lo[k] = 3.0e38f;
        b->hi[k] = -3.0e38f;
    }
    for (u32 i = first; i < first + count; i++) {
        const Tri* t = &s_tris[s_index[i]];
        for (int c = 0; c < 3; c++)
            for (int k = 0; k < 3; k++) {
                if (t->v[c][k] < b->lo[k])
                    b->lo[k] = t->v[c][k];
                if (t->v[c][k] > b->hi[k])
                    b->hi[k] = t->v[c][k];
            }
    }
}

// Puts the k-th smallest centre on the axis at index k of [lo, hi), the smaller ones before it and the others after it.
static void Select(u32 lo, u32 hi, u32 k, int axis)
{
    while (hi - lo > 1) {
        const f32 pivot = s_center[s_index[lo + (hi - lo - 1) / 2]][axis];   // the lower middle: [lo, j] never all of it
        u32 i = lo, j = hi - 1;
        for (;;) {
            while (s_center[s_index[i]][axis] < pivot)
                i++;
            while (s_center[s_index[j]][axis] > pivot)
                j--;
            if (i >= j)
                break;
            const u32 t = s_index[i];
            s_index[i] = s_index[j];
            s_index[j] = t;
            i++;
            j--;
        }
        if (k <= j)
            hi = j + 1;
        else
            lo = j + 1;
    }
}

// Splits the node's triangles in two halves by their centres on the axis where those spread most, so the tree is
// at most about log2(triangles / LEAF_TRIS) deep: within the shader's stack.
static void Split(u32 node)
{
    u32 todo[STACK], n = 0;
    todo[n++] = node;
    while (n) {
        Node* nd = &s_nodes[todo[--n]];
        Bounds(&nd->box, nd->first, nd->count);
        if (nd->count <= LEAF_TRIS || n + 2 > STACK)
            continue;
        f32 lo[3] = {3.0e38f, 3.0e38f, 3.0e38f}, hi[3] = {-3.0e38f, -3.0e38f, -3.0e38f};
        for (u32 i = nd->first; i < nd->first + nd->count; i++)
            for (int k = 0; k < 3; k++) {
                const f32 c = s_center[s_index[i]][k];
                if (c < lo[k])
                    lo[k] = c;
                if (c > hi[k])
                    hi[k] = c;
            }
        int axis = 0;
        for (int k = 1; k < 3; k++)
            if (hi[k] - lo[k] > hi[axis] - lo[axis])
                axis = k;
        const u32 left = nd->count / 2;
        Select(nd->first, nd->first + nd->count, nd->first + left, axis);
        const u32 child = s_nodeCount;
        s_nodeCount += 2;
        s_nodes[child] = (Node){.first = nd->first, .count = left};
        s_nodes[child + 1] = (Node){.first = nd->first + left, .count = nd->count - left};
        nd->first = child;
        nd->count = 0;
        todo[n++] = child + 1;
        todo[n++] = child;
    }
}

int modern_RtBuild(ModernRt* out)
{
    out->texels = NULL;
    out->texelCount = 0;
    out->triBase = 0;
    int any = 0;
    s_nodeCount = 0;
    for (u32 g = 0; g < MODERN_RT_GROUPS; g++) {
        out->root[g] = -1;
        out->lit[g] = 0;
        out->reach[g] = 0.0f;
        out->dark[g] = 0.0f;
        if (g >= s_groupCount || !s_groupSun[g])
            continue;
        out->lit[g] = 1;   // the level's heights may shadow it, if no triangle does
        memcpy(out->toSun[g], s_sun[g], sizeof out->toSun[g]);
        out->reach[g] = s_reach[g];
        out->dark[g] = s_dark[g];
        any = 1;
        const u32 first = s_groupFirst[g], end = g + 1 < s_groupCount ? s_groupFirst[g + 1] : s_triCount;
        if (end == first)
            continue;
        out->root[g] = (s32)s_nodeCount;
        s_nodes[s_nodeCount] = (Node){.first = first, .count = end - first};
        s_nodeCount++;
        Split(s_nodeCount - 1);
    }
    if (!any)
        return 0;
    const u32 texels = s_nodeCount * 2 + s_triCount * 3;
    if (texels > MODERN_RT_TEXELS)
        return 0;
    f32* p = s_texels;
    for (u32 i = 0; i < s_nodeCount; i++, p += 8) {
        const Node* nd = &s_nodes[i];
        memcpy(p, nd->box.lo, 12);
        p[3] = (f32)nd->first;
        memcpy(p + 4, nd->box.hi, 12);
        p[7] = (f32)nd->count;
    }
    out->triBase = s_nodeCount * 2;
    for (u32 i = 0; i < s_triCount; i++, p += 12) {
        const Tri* t = &s_tris[s_index[i]];
        for (int c = 0; c < 3; c++) {
            memcpy(p + c * 4, t->v[c], 12);
            p[c * 4 + 3] = c == 0 ? (t->terrain ? 1.0f : 0.0f) : c == 1 ? (f32)t->front : (f32)t->object;
        }
    }
    out->texels = s_texels;
    out->texelCount = texels;
    return 1;
}

void modern_RtFree(void)
{
    free(s_tris);
    free(s_center);
    free(s_index);
    free(s_nodes);
    free(s_texels);
    s_tris = NULL;
    s_center = NULL;
    s_index = NULL;
    s_nodes = NULL;
    s_texels = NULL;
    s_triCount = 0;
}
#endif
