// RE_MODERN_RENDERER, not original code: maps for the game's textures, which has none. From the colours of a texture a second
// one is made, when it is first drawn on a ship: which way its surface leans (a normal map), where it is bare metal and how
// smooth it is. The artists painted the relief in: a dark line is a gap between plates, a light one a raised edge. Nothing of
// it is stored; it is made from what the player's own files have. game_fs.sh reads it.
#ifdef RE_MODERN_RENDERER
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "bgfx_glue/modern_maps.h"

static float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float Smooth(float a, float b, float v)
{
    v = Clamp((v - a) / (b - a), 0.0f, 1.0f);
    return v * v * (3.0f - 2.0f * v);
}

// One direction of a blur with weights k[-r..r], the edge repeated.
static void Blur1(float* out, const float* in, int n, int step, const float* k, int r)
{
    for (int i = 0; i < n; i++) {
        float s = 0.0f;
        for (int j = -r; j <= r; j++) {
            const int at = i + j < 0 ? 0 : i + j >= n ? n - 1 : i + j;
            s += in[at * step] * k[j];
        }
        out[i * step] = s;
    }
}

static void Blur(float* out, const float* in, float* tmp, int w, int h, float sigma)
{
    enum { R = 6 };
    float k[2 * R + 1], sum = 0.0f;
    for (int j = -R; j <= R; j++)
        sum += k[j + R] = expf(-(float)(j * j) / (2.0f * sigma * sigma));
    for (int j = 0; j <= 2 * R; j++)
        k[j] /= sum;
    for (int y = 0; y < h; y++)
        Blur1(tmp + y * w, in + y * w, w, 1, k + R, R);
    for (int x = 0; x < w; x++)
        Blur1(out + x, tmp + x, h, w, k + R, R);
}

// `scale` times as large, with cubic B-splines: no corners, so that the slopes are smooth too.
static void Enlarge1(float* out, int outStep, const float* in, int inStep, int n, int scale)
{
    for (int i = 0; i < n * scale; i++) {
        const float at = ((float)i + 0.5f) / (float)scale - 0.5f;
        const int i0 = (int)floorf(at);
        const float t = at - (float)i0, t2 = t * t, t3 = t2 * t;
        const float k[4] = {(1.0f - 3.0f * t + 3.0f * t2 - t3) / 6.0f, (4.0f - 6.0f * t2 + 3.0f * t3) / 6.0f,
                          (1.0f + 3.0f * t + 3.0f * t2 - 3.0f * t3) / 6.0f, t3 / 6.0f};
        float s = 0.0f;
        for (int j = 0; j < 4; j++) {
            const int p = i0 - 1 + j;
            s += in[(p < 0 ? 0 : p >= n ? n - 1 : p) * inStep] * k[j];
        }
        out[i * outStep] = s;
    }
}

static void Enlarge(float* out, const float* in, float* tmp, int w, int h, int scale)
{
    for (int y = 0; y < h; y++)
        Enlarge1(tmp + y * w * scale, 1, in + y * w, 1, w, scale);
    for (int x = 0; x < w * scale; x++)
        Enlarge1(out + x, w * scale, tmp + x, w * scale, h, scale);
}

// The relief without the grain: along a line it is averaged, and what runs in no direction, as dirt and speckles do, is
// lowered. `in` is what the direction is read from, t 4 x w * h.
static void Lines(float* height, const float* in, float* t, int w, int h)
{
    const int n = w * h;
    float *xx = t, *yy = t + n, *xy = t + 2 * n, *old = t + 3 * n;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float gx = in[y * w + (x + 1 < w ? x + 1 : x)] - in[y * w + (x ? x - 1 : x)];
            const float gy = in[(y + 1 < h ? y + 1 : y) * w + x] - in[(y ? y - 1 : y) * w + x];
            xx[y * w + x] = gx * gx;
            yy[y * w + x] = gy * gy;
            xy[y * w + x] = gx * gy;
        }
    Blur(xx, xx, old, w, h, 1.3f);
    Blur(yy, yy, old, w, h, 1.3f);
    Blur(xy, xy, old, w, h, 1.3f);
    memcpy(old, height, sizeof(float) * (size_t)n);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int i = y * w + x;
            const float d = xx[i] - yy[i], size = xx[i] + yy[i];
            const float one = sqrtf(d * d + 4.0f * xy[i] * xy[i]) / (size + 1e-4f);   // 1: all in one direction, 0: none
            const float along = 0.5f * atan2f(2.0f * xy[i], d) + 1.5707963f;           // across the slope: along the line
            const float dx = cosf(along), dy = sinf(along);
            float sum = 0.0f, weight = 0.0f;
            for (int k = -2; k <= 2; k++) {
                const float px = Clamp((float)x + dx * (float)k, 0.0f, (float)(w - 1));
                const float py = Clamp((float)y + dy * (float)k, 0.0f, (float)(h - 1));
                const int x0 = (int)px, y0 = (int)py, x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
                const float fx = px - (float)x0, fy = py - (float)y0, by = k == 0 ? 1.0f : k == 1 || k == -1 ? 0.75f : 0.4f;
                sum += by * ((old[y0 * w + x0] * (1.0f - fx) + old[y0 * w + x1] * fx) * (1.0f - fy) +
                             (old[y1 * w + x0] * (1.0f - fx) + old[y1 * w + x1] * fx) * fy);
                weight += by;
            }
            const float line = Smooth(0.2f, 0.65f, one);
            const float v = old[i] + (sum / weight - old[i]) * line;
            const float left = fabsf(v) - 0.025f * (1.0f - line);
            height[i] = left > 0.0f ? (v < 0.0f ? -left : left) * (0.3f + 0.7f * line) : 0.0f;
        }
}

int modern_MapScale(int w, int h)
{
    const int most = w > h ? w : h;
    return most <= 64 ? 4 : most <= 256 ? 2 : 1;
}

int modern_MakeMaps(uint8_t* out, uint32_t pitch, const uint8_t* rgba, uint32_t rgbaPitch, int w, int h)
{
    const int scale = modern_MapScale(w, h), n = w * h, big = n * scale * scale, W = w * scale, H = h * scale;
    float* mem = calloc((size_t)(10 * n + 4 * big), sizeof(float));
    if (!mem)
        return 0;
    float *lum = mem, *mean = lum + n, *tmp = mean + n, *height = tmp + n, *metal = height + n, *gloss = metal + n;
    float *bigTmp = gloss + 5 * n, *bigHeight = bigTmp + big, *bigMetal = bigHeight + big, *bigGloss = bigMetal + big;
    for (int i = 0; i < n; i++) {
        const uint8_t* c = rgba + (uint32_t)(i / w) * rgbaPitch + (uint32_t)(i % w) * 4;
        const float r = c[0] / 255.0f, g = c[1] / 255.0f, b = c[2] / 255.0f;
        const float most = fmaxf(r, fmaxf(g, b)), least = fminf(r, fminf(g, b));
        lum[i] = 0.299f * r + 0.587f * g + 0.114f * b;
        // Bare metal is grey and not too dark; a colour is paint, black is rubber or glass.
        metal[i] = (1.0f - Smooth(0.2f, 0.5f, (most - least) / fmaxf(most, 0.01f))) * Smooth(0.10f, 0.32f, most);
    }
    // Relief: how much lighter a place is than what is around it. Large light and dark parts are paint, and stay flat.
    Blur(mean, lum, tmp, w, h, 2.2f);
    for (int i = 0; i < n; i++) {
        const float d = lum[i] - mean[i];
        height[i] = d < 0.0f ? d / (1.0f - 2.0f * d) : 0.7f * d / (1.0f + 3.0f * d);
        gloss[i] = fabsf(d);
    }
    Lines(height, lum, gloss + n, w, h);
    // Smooth where the plates are clean, dull where grime and small parts make it uneven; black panes are glass.
    Blur(gloss, gloss, tmp, w, h, 1.4f);
    Blur(mean, lum, tmp, w, h, 1.0f);
    for (int i = 0; i < n; i++) {
        const float glass = (1.0f - Smooth(0.05f, 0.12f, mean[i])) * (1.0f - Smooth(0.06f, 0.14f, lum[i]));
        const float clean = 0.72f - 0.55f * Smooth(0.02f, 0.14f, gloss[i]);
        metal[i] *= 1.0f - 0.65f * Smooth(0.52f, 0.80f, mean[i]);   // light grey is painted: it shines less
        gloss[i] = fmaxf(clean * (0.6f + 0.4f * Smooth(0.1f, 0.45f, lum[i])), glass);
    }
    Enlarge(bigHeight, height, bigTmp, w, h, scale);
    Enlarge(bigMetal, metal, bigTmp, w, h, scale);
    Enlarge(bigGloss, gloss, bigTmp, w, h, scale);
    const float steep = 2.6f * (float)scale;              // the slope for a height of 1 per texel of the texture
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const int i = y * W + x;
            float sx = 0.5f * steep * (bigHeight[y * W + (x + 1 < W ? x + 1 : x)] - bigHeight[y * W + (x ? x - 1 : x)]);
            float sy = 0.5f * steep * (bigHeight[(y + 1 < H ? y + 1 : y) * W + x] - bigHeight[(y ? y - 1 : y) * W + x]);
            const float slope = sqrtf(sx * sx + sy * sy), most = 1.1f;
            const float k = 1.0f / (sqrtf(1.0f + slope * slope) * (slope > most ? slope / most : 1.0f));
            uint8_t* o = out + (uint32_t)y * pitch + (uint32_t)x * 4;
            o[0] = (uint8_t)(127.5f - 127.0f * sx * k + 0.5f);
            o[1] = (uint8_t)(127.5f - 127.0f * sy * k + 0.5f);
            o[2] = (uint8_t)(Clamp(bigMetal[i], 0.0f, 1.0f) * 255.0f + 0.5f);
            o[3] = (uint8_t)(Clamp(bigGloss[i], 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    free(mem);
    return 1;
}
#endif