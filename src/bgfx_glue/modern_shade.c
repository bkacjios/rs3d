// RE_MODERN_RENDERER: the shadows a level's ground casts, worked out once for its sun (ray-traced shadows). Not original
// code.
//
// Without this every pixel in the sun walks over the heights toward it (raytrace.sh's rtTerrain, up to 128 steps). The
// ground and the sun stay where they are during a level, so the walk can be done ahead, once from every sample of the
// heights: how high above it does the shadow of the ground reach? A pixel is then in the shadow if it lies lower
// (rtTerrainMap), the soft limits of the walk included.
//
// Two of them per sample, as the walk has it: x with the ground nearer than 1.5 units left out, for terrain (which would
// shadow its own slopes), y with all of it, for models. Both count upwards, whichever way the world's y goes.
//
// It takes a few tenths of a second for a large level, so modern_exec.c has a few rows of it made in each frame
// (modern_ShadeStep), and the pixels walk until it is done.
#ifdef RE_MODERN_RENDERER
#include <math.h>
#include <stdlib.h>
#include "bgfx_glue/modern_shade.h"

static float Sample(const ModernShade* s, int32_t x, int32_t z)
{
    x = x < 0 ? 0 : x >= (int32_t)s->w ? (int32_t)s->w - 1 : x;
    z = z < 0 ? 0 : z >= (int32_t)s->h ? (int32_t)s->h - 1 : z;
    return s->heights[z * (int32_t)s->w + x] * s->up;
}

// The ground at (x, z) in samples: the two triangles of the quad, as World_GetHeight and the shader's rtHeight.
static float Ground(const ModernShade* s, float x, float z)
{
    const float cx = floorf(x), cz = floorf(z), fx = x - cx, fz = z - cz;
    const int32_t i = (int32_t)cx, j = (int32_t)cz;
    if (fx >= fz) {
        const float base = Sample(s, i + 1, j);
        return base + (1.0f - fx) * (Sample(s, i, j) - base) + fz * (Sample(s, i + 1, j + 1) - base);
    }
    const float base = Sample(s, i, j + 1);
    return base + fx * (Sample(s, i + 1, j + 1) - base) + (1.0f - fz) * (Sample(s, i, j) - base);
}

int modern_ShadeStart(ModernShade* s, const float* heights, uint32_t w, uint32_t h, const float sun[3], float up)
{
    s->row = s->h = 0;
    s->ready = 0;
    if (sun[1] * up < 0.05f)   // at the horizon or under it: the shadows have no end
        return 0;
    float* out = realloc(s->out, (size_t)w * h * 2 * sizeof *out);
    if (!out)
        return 0;
    s->out = out;
    s->heights = heights;
    s->w = w;
    s->h = h;
    s->up = up;
    for (int k = 0; k < 3; k++)
        s->sun[k] = sun[k];
    s->top = -3.0e38f;
    for (uint32_t i = 0; i < w * h; i++)
        if (heights[i] * up > s->top)
            s->top = heights[i] * up;
    return 1;
}

int modern_ShadeStep(ModernShade* s, uint32_t rows)
{
    if (s->ready || !s->h)
        return s->ready;
    const float dx = s->sun[0] * 2.0f, dz = s->sun[2] * 2.0f;   // in samples, which are 0.5 units apart
    // The ray t units on has risen by dy t, and the ground must be 0.05 units and half a percent of the way above it.
    const float fall = s->sun[1] * s->up + 0.005f, margin = 0.05f;
    for (; rows && s->row < s->h; rows--, s->row++) {
        float* o = s->out + (size_t)s->row * s->w * 2;
        for (uint32_t i = 0; i < s->w; i++, o += 2) {
            const float x = (float)i, z = (float)s->row;
            float distant = -3.0e38f, all = -3.0e38f;
            for (float t = 0.25f; t < 1.5f; t += 0.25f) {
                const float y = Ground(s, x + dx * t, z + dz * t) - t * fall - margin;
                if (y > all)
                    all = y;
            }
            float dt = 0.25f;
            // On until the highest ground could not reach higher than what is found.
            for (float t = 1.5f; t < 930.0f && s->top - t * fall - margin > distant; t += dt) {
                const float y = Ground(s, x + dx * t, z + dz * t) - t * fall - margin;
                if (y > distant)
                    distant = y;
                if (dt < 0.5f)
                    dt *= 1.04f;
            }
            o[0] = distant;
            o[1] = all > distant ? all : distant;
        }
    }
    if (s->row == s->h) {
        s->ready = 1;
        s->version++;
    }
    return s->ready;
}

void modern_ShadeFree(ModernShade* s)
{
    free(s->out);
    s->out = NULL;
    s->row = s->h = 0;
    s->ready = 0;
}
#endif
