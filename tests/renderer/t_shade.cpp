// The ground's shadows worked out ahead (src/bgfx_glue/modern_shade.c) against the walk over the heights that raytrace.sh
// has for them (rtTerrain), and both against a walk with small steps, on every level's map. No game and no GPU.
// Usage: t_shade <the game's DATA/OUT>. Build: this, src/editor/asset_db.cpp and modern_shade.c (compiled as C, with
// -DRE_MODERN_RENDERER), with SDL3.
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <chrono>
#include <string>
#include <vector>
#include "editor/asset_db.h"
extern "C" {
#include "bgfx_glue/modern_shade.h"
}

static const char* s_dir;
extern "C" const char* ed_ArchiveDir(void) { return s_dir; }
extern "C" void re_Log(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

struct Map {
    std::vector<float> h;
    int w = 0, d = 0;
    float sun[3], up = -1, top = -3e38f;
};

static float At(const std::vector<float>& v, const Map& m, int x, int z, int step = 1, int k = 0)
{
    x = x < 0 ? 0 : x >= m.w ? m.w - 1 : x;
    z = z < 0 ? 0 : z >= m.d ? m.d - 1 : z;
    return v[(z * m.w + x) * step + k];
}

// raytrace.sh's rtHeight and rtTerrainMap: over the triangle of the quad
static float Tri(const std::vector<float>& v, const Map& m, float x, float z, int step = 1, int k = 0)
{
    const float cx = floorf(x), cz = floorf(z), fx = x - cx, fz = z - cz;
    const int i = (int)cx, j = (int)cz;
    if (fx - fz >= 0) {
        const float b = At(v, m, i + 1, j, step, k);
        return b + (1 - fx) * (At(v, m, i, j, step, k) - b) + fz * (At(v, m, i + 1, j + 1, step, k) - b);
    }
    const float b = At(v, m, i, j + 1, step, k);
    return b + fx * (At(v, m, i + 1, j + 1, step, k) - b) + (1 - fz) * (At(v, m, i, j, step, k) - b);
}

// rtTerrain; y upwards. fine: the same with small steps
static bool Walk(const Map& m, float x, float y, float z, bool terrain, bool fine, long* steps)
{
    float t = terrain ? 1.5f : 0.25f, dt = fine ? 0.05f : 0.25f;
    bool above = terrain;
    for (int i = 0; i < (fine ? 18000 : 128); i++) {
        const float qy = y + m.sun[1] * m.up * t;
        if (qy > m.top)
            break;
        ++*steps;
        const float under = Tri(m.h, m, x + m.sun[0] * 2 * t, z + m.sun[2] * 2 * t) * m.up - qy;
        if (above && under > 0.005f * t + 0.05f)
            return true;
        if (under < 0)
            above = true;
        t += dt;
        if (!fine)
            dt *= 1.04f;
    }
    return false;
}

static bool Look(const Map& m, const std::vector<float>& s, float x, float y, float z, bool terrain)
{
    const float a = Tri(s, m, x, z, 2, 0), b = Tri(s, m, x, z, 2, 1);
    if (terrain)
        return y < a;
    const float ground = Tri(m.h, m, x, z) * m.up;
    return y >= ground ? y < b : ground < a;
}

static bool Load(const std::vector<uint8_t>& b, Map& m)
{
    if (b.size() < 0x28)
        return false;
    float base, scale;
    uint32_t recs, lights;
    uint16_t w, h;
    memcpy(&base, &b[4], 4);
    memcpy(&scale, &b[0x10], 4);
    memcpy(&recs, &b[0x1c], 4);
    memcpy(&lights, &b[0x20], 4);
    memcpy(&w, &b[0x24], 2);
    memcpy(&h, &b[0x26], 2);
    if (!w || !h || lights + 12 > b.size())
        return false;
    m.w = w * 4 + 1;
    m.d = h * 4 + 1;
    m.h.resize((size_t)m.w * m.d);
    for (int z = 0; z < m.d; z++)
        for (int x = 0; x < m.w; x++) {
            const int cx = x / 4 < w ? x / 4 : w - 1, cz = z / 4 < h ? z / 4 : h - 1;
            uint16_t tile;
            memcpy(&tile, &b[0x28 + (cz * w + cx) * 2], 2);
            const size_t o = recs + (tile & 0x1fff) * 0x1eu + 5 + (z - cz * 4) * 5 + (x - cx * 4);
            if (o >= b.size())
                return false;
            m.h[z * m.w + x] = (int8_t)b[o] * scale + base;
        }
    int32_t count;
    memcpy(&count, &b[lights], 4);
    for (int i = 0; i < count; i++) {
        const uint8_t* r = &b[lights + 12 + i * 0x20];
        if (r[0xc])
            continue;
        float g[3];
        memcpy(g, r + 0x10, 12);
        // as modern_exec.c's ShadowSunWorld: from above, 20 degrees or more
        const float len = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
        float x = g[0] / len, down = fabsf(g[1] / len), y = g[2] / len;
        if (down < 0.342f) {
            const float k = sqrtf(1 - 0.342f * 0.342f) / sqrtf(x * x + y * y);
            x *= k, y *= k, down = 0.342f;
        }
        m.sun[0] = -x, m.sun[1] = -down, m.sun[2] = -y;   // toward it; the world's y is down
        for (float v : m.h)
            m.top = v * m.up > m.top ? v * m.up : m.top;
        return true;
    }
    return false;
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return 2;
    s_dir = argv[1];
    uint32_t seed = 1;
    auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; };
    int bad = 0, levels = 0;
    printf("%-20s %9s %8s | %-34s | %-34s | steps\n", "", "samples", "made ms", "terrain % in shadow, differs", "models");
    for (const assets::File& f : assets::Files()) {
        if (f.group != "data" || f.path.size() < 4 || f.path.compare(f.path.size() - 4, 4, "/hmp"))
            continue;
        std::vector<uint8_t> b;
        Map m;
        if (!assets::ReadPath(f.path, b) || !Load(b, m))
            continue;
        ModernShade s = {};
        const auto t0 = std::chrono::steady_clock::now();
        if (!modern_ShadeStart(&s, m.h.data(), m.w, m.d, m.sun, m.up)) {
            printf("%-20s no shadows with its sun\n", f.path.c_str());
            bad++;
            continue;
        }
        double worst = 0;
        for (int done = 0; !done;) {
            const auto a = std::chrono::steady_clock::now();
            done = modern_ShadeStep(&s, 1);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
            worst = ms > worst ? ms : worst;
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const std::vector<float> made(s.out, s.out + (size_t)m.w * m.d * 2);
        printf("%-20s %4dx%-4d %8.1f |", f.path.c_str(), m.w, m.d, ms);
        long steps = 0, unused = 0;
        for (int terrain = 1; terrain >= 0; terrain--) {
            const int n = 20000;
            int dark = 0, differ = 0, walkOff = 0, lookOff = 0;
            for (int i = 0; i < n; i++) {
                const float x = rnd() * (m.w - 1), z = rnd() * (m.d - 1);
                const float y = Tri(m.h, m, x, z) * m.up + (terrain ? 0.002f : rnd() * 5);
                const bool walk = Walk(m, x, y, z, terrain, false, &steps), look = Look(m, made, x, y, z, terrain);
                const bool exact = Walk(m, x, y, z, terrain, true, &unused);
                dark += exact;
                differ += walk != look;
                walkOff += walk != exact;
                lookOff += look != exact;
            }
            printf(" %5.1f%% new/old %4.1f%% wrong: old %4.1f%% new %4.1f%% |", dark * 100.0 / n, differ * 100.0 / n,
                   walkOff * 100.0 / n, lookOff * 100.0 / n);
            if (lookOff > n / 50 && lookOff > walkOff * 3 / 2)   // over 2 % and clearly worse than the walk
                bad++;
        }
        printf(" %.1f  row at most %.2f ms\n", steps / 40000.0, worst);
        levels++;
        modern_ShadeFree(&s);
    }
    printf("%d levels, %d bad\n", levels, bad);
    return bad || !levels;
}
