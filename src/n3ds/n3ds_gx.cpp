// RE_3DS: textures and draws with CitroGX (third_party/citrogx). See n3ds.h.
#include <3ds.h>
extern "C" {
#include <bgfx/c99/bgfx.h>
}
#include <citrogx/cadence.hpp>
#include <citrogx/hand.hpp>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "n3ds.h"
#ifndef __3DS__
#include <chrono>
#include <cstdio>
#include <string>
#include "picture.hpp"
#endif

namespace gx = citrogx;
namespace native = citrogx::native;
using namespace citrogx::hand;

// ---- textures behind bgfx-like handles ----
// modern_tex.c gives RGBA8, the largest level last. They are kept with 16 bits per texel, as the game's own are.

namespace {

enum { MAX_HANDLES = 8192, MAX_LEVELS = 11, SAMPLERS = 8 };

struct Texture {
    bool used, changed;                    // changed: filled more than once, not worth a place in video memory
    std::uint16_t w, h;                    // as made; stored at least 8 x 8
    bool mips;
    std::uint8_t* block;                   // SAMPLERS images, then the texels, in linear memory
    std::size_t size;                      // of the texels
    unsigned lastUse;                      // step
    const bgfx_memory_t* waiting[MAX_LEVELS];
};
Texture g_tex[MAX_HANDLES];
unsigned g_firstFree;

struct Old { std::uint8_t* block; std::size_t size; unsigned step; };
std::vector<Old> g_old;                    // still read by the GPU, perhaps

constexpr std::size_t kHead = (SAMPLERS * sizeof(native::Image) + 127) & ~std::size_t(127);

void Release(Texture& t)
{
    if (t.block)
        g_old.push_back({t.block, t.size, t.lastUse});
    t.block = nullptr;
}

void FreeOld(bool all)
{
    std::size_t kept = 0;
    for (const Old& o : g_old) {
        if (!all && o.step != ~0u && !gx::drawn(o.step)) {
            g_old[kept++] = o;
            continue;
        }
        gx::memoryTaken(o.block + kHead, o.size);
        linearFree(o.block);
    }
    g_old.resize(kept);
}

unsigned Log2(unsigned v)
{
    unsigned n = 0;
    while (1u << n < v)
        n++;
    return n;
}

std::uint16_t Pack(const std::uint8_t* p, native::PixelFormat f)
{
    switch (f) {
    case native::PixelFormat::RGB565:
        return std::uint16_t(p[0] >> 3 << 11 | p[1] >> 2 << 5 | p[2] >> 3);
    case native::PixelFormat::RGBA5551:
        return std::uint16_t(p[0] >> 3 << 11 | p[1] >> 3 << 6 | p[2] >> 3 << 1 | p[3] >> 7);
    default:
        return std::uint16_t(p[0] >> 4 << 12 | p[1] >> 4 << 8 | p[2] >> 4 << 4 | p[3] >> 4);
    }
}

void Fill(Texture& t)                      // from the waiting levels
{
    const std::uint8_t* top = t.waiting[0]->data;
    bool cut = false, soft = false;
    for (unsigned i = 0; i < unsigned(t.w) * t.h; i++) {
        const std::uint8_t a = top[i * 4 + 3];
        cut |= a == 0;
        soft |= a != 0 && a != 255;
    }
    const auto format = soft ? native::PixelFormat::RGBA4 : cut ? native::PixelFormat::RGBA5551 : native::PixelFormat::RGB565;
    const unsigned lw = Log2(t.w < 8 ? 8 : t.w), lh = Log2(t.h < 8 ? 8 : t.h);
    unsigned levels = 1;
    while (t.mips && levels < (lw < lh ? lw : lh) - 2 && t.waiting[levels])
        levels++;
    std::size_t size = 0;
    for (unsigned m = 0; m < levels; m++)
        size += std::size_t(2) << (lw - m + lh - m);
    if (t.block && (t.size != size || (t.lastUse != ~0u && !gx::drawn(t.lastUse))))
        Release(t);
    if (!t.block) {
        t.block = static_cast<std::uint8_t*>(linearMemAlign(kHead + size, 128));
        t.lastUse = ~0u;
        if (!t.block)
            return;
        t.size = size;
    }
    auto* out = reinterpret_cast<std::uint16_t*>(t.block + kHead);
    for (unsigned m = 0; m < levels; m++) {
        const unsigned w = 1u << (lw - m), h = 1u << (lh - m), sw = t.w >> m ? t.w >> m : 1, sh = t.h >> m ? t.h >> m : 1;
        const std::uint8_t* in = t.waiting[m]->data;
        for (unsigned y = 0; y < h; y++)   // the first row in memory is the last of the picture
            for (unsigned x = 0; x < w; x++)
                out[native::texelIndex(x, h - 1 - y, w)] = Pack(in + (y * sh / h * sw + x * sw / w) * 4, format);
        out += w * h;
    }
    auto* image = reinterpret_cast<native::Image*>(t.block);
    std::memset(image, 0, kHead);
    for (unsigned i = 0; i < SAMPLERS; i++) {
        native::Image& d = image[i];
        const bool point = i & 4;
        d.format = format;
        d.alpha = soft ? 2 : cut ? 1 : 0;
        d.width = std::uint16_t(1u << lw), d.height = std::uint16_t(1u << lh);
        d.widthLog2 = std::uint8_t(lw), d.heightLog2 = std::uint8_t(lh);
        d.wrapS = !(i & 1), d.wrapT = !(i & 2);
        d.magFilter = !point;
        d.minFilter = std::uint8_t(levels > 1 ? (point ? 2 : 3) : !point);
        d.levels = std::uint8_t(levels);
        d.maxLevel = std::uint8_t((levels - 1) * 8);
        d.dataSize = std::uint32_t(size);
        d.data = std::int32_t(t.block + kHead - reinterpret_cast<std::uint8_t*>(&d));
    }
    GSPGPU_FlushDataCache(t.block, u32(kHead + size));
    if (t.changed)                         // not the old copy in video memory
        gx::memoryTaken(t.block + kHead, size);
    else
        gx::fileLoaded(t.block + kHead, size);
    t.changed = true;
}

} // namespace

extern "C" const bgfx_memory_t* bgfx_alloc(uint32_t size)
{
    auto* m = static_cast<bgfx_memory_t*>(std::malloc(sizeof(bgfx_memory_t) + size));
    if (!m)
        return nullptr;
    m->data = reinterpret_cast<uint8_t*>(m + 1);
    m->size = size;
    return m;
}

extern "C" bgfx_texture_handle_t bgfx_create_texture_2d(uint16_t width, uint16_t height, bool hasMips, uint16_t,
                                                        bgfx_texture_format_t, uint64_t, const bgfx_memory_t* mem, uint64_t)
{
    std::free(const_cast<bgfx_memory_t*>(mem));   // modern_tex.c fills them afterwards
    for (unsigned i = g_firstFree; i < MAX_HANDLES; i++)
        if (!g_tex[i].used) {
            g_tex[i] = {};
            g_tex[i].used = true;
            g_tex[i].w = width, g_tex[i].h = height;
            g_tex[i].mips = hasMips;
            g_tex[i].lastUse = ~0u;
            g_firstFree = i + 1;
            return {std::uint16_t(i)};
        }
    return {UINT16_MAX};
}

extern "C" void bgfx_update_texture_2d(bgfx_texture_handle_t handle, uint16_t, uint8_t mip, uint16_t, uint16_t, uint16_t,
                                       uint16_t, const bgfx_memory_t* mem, uint16_t)
{
    if (handle.idx >= MAX_HANDLES || !g_tex[handle.idx].used || mip >= MAX_LEVELS || !mem) {
        std::free(const_cast<bgfx_memory_t*>(mem));
        return;
    }
    Texture& t = g_tex[handle.idx];
    std::free(const_cast<bgfx_memory_t*>(t.waiting[mip]));
    t.waiting[mip] = mem;
    if (mip)
        return;
    Fill(t);
    for (auto& w : t.waiting) {
        std::free(const_cast<bgfx_memory_t*>(w));
        w = nullptr;
    }
}

extern "C" void bgfx_destroy_texture(bgfx_texture_handle_t handle)
{
    if (handle.idx >= MAX_HANDLES || !g_tex[handle.idx].used)
        return;
    Texture& t = g_tex[handle.idx];
    Release(t);
    for (auto& w : t.waiting)
        std::free(const_cast<bgfx_memory_t*>(w));
    t = {};
    if (handle.idx < g_firstFree)
        g_firstFree = handle.idx;
}

// ---- materials ----

namespace {

native::Look g_looks[3][3][2];             // colour, alpha: 0 vertex, 1 texture, 2 both; fog

Half Source(unsigned from)
{
    return from == 0 ? keep(Raster) : from == 1 ? keep(Image0) : times(Image0, Raster);
}

native::Image* g_ramp;                     // 256 x 8, the alpha goes from 0 to 1

bool MakeRamp()
{
    constexpr std::size_t size = 256 * 8 * 2;
    auto* const block = static_cast<std::uint8_t*>(linearMemAlign(128 + size, 128));
    if (!block)
        return false;
    g_ramp = reinterpret_cast<native::Image*>(block);
    *g_ramp = {};
    g_ramp->format = native::PixelFormat::LA8;
    g_ramp->alpha = 2;
    g_ramp->width = 256, g_ramp->height = 8;
    g_ramp->widthLog2 = 8, g_ramp->heightLog2 = 3;
    g_ramp->minFilter = g_ramp->magFilter = 1;
    g_ramp->levels = 1;
    g_ramp->data = 128;
    for (unsigned y = 0; y < 8; y++)
        for (unsigned x = 0; x < 256; x++) {
            std::uint8_t* p = block + 128 + native::texelIndex(x, y, 256) * 2;
            p[0] = std::uint8_t(x), p[1] = 255;
        }
    GSPGPU_FlushDataCache(block, u32(128 + size));
    return true;
}

void MakeLooks()
{
    for (unsigned c = 0; c < 3; c++)
        for (unsigned a = 0; a < 3; a++) {
            g_looks[c][a][0] = look({{Source(c), Source(a)}});
            // By the vertex's own number, as a place in g_ramp: the engine's fog (U_FogRamp) goes by its own distances.
            native::Look& f = g_looks[c][a][1];
            f = look({{Source(c), Source(a)}, {mix(Before, Fixed, alphaOf(Image1)), keep(Before), FogColor}});
            f.coordinate[1] = {native::Generator::Texture1, 0xFF, 0, 0};
        }
}

native::Factor Factor(unsigned bgfx, native::Factor none)
{
    using F = native::Factor;
    static constexpr F table[] = {F::One, F::Zero, F::One, F::Source, F::OneMinusSource, F::SourceAlpha, F::OneMinusSourceAlpha,
                                  F::DestinationAlpha, F::OneMinusDestinationAlpha, F::Destination, F::OneMinusDestination,
                                  F::SourceAlpha};
    return bgfx && bgfx < sizeof table / sizeof *table ? table[bgfx] : none;
}

native::PixelState Pixels(const N3dsState& d)
{
    using C = native::Compare;             // the engine's depth is 1 near and 0 far: the other way round
    static constexpr C depth[] = {C::Always, C::Greater, C::GreaterEqual, C::Equal, C::LessEqual, C::Less, C::NotEqual, C::Never,
                                  C::Always};
    const unsigned test = unsigned((d.state & BGFX_STATE_DEPTH_TEST_MASK) >> BGFX_STATE_DEPTH_TEST_SHIFT);
    const unsigned blend = unsigned((d.state & BGFX_STATE_BLEND_MASK) >> BGFX_STATE_BLEND_SHIFT);
    const auto alpha = d.dropAlpha0 ? native::alphaWord(C::Greater, 0) : native::alphaWord(C::Always, 0);
    const auto cull = (d.state & BGFX_STATE_CULL_CW) ? native::Cull::Front
                    : (d.state & BGFX_STATE_CULL_CCW) ? native::Cull::Back : native::Cull::None;
    const Depth z{test < 9 ? depth[test] : C::Always, (d.state & BGFX_STATE_WRITE_Z) != 0};
    if (!(d.state & BGFX_STATE_WRITE_RGB))
        return unseen(z, cull, alpha);
    const Blend b = blend ? Blend{Factor(blend & 15, native::Factor::One), Factor(blend >> 4 & 15, native::Factor::Zero)} : Opaque;
    return pixels(b, z, cull, alpha);
}

bool g_up;
int g_drawing;                             // eyes

struct Shell {                             // the shell's picture, in two halves used in turn
    std::uint8_t* block;
    unsigned step;
} g_shell[2];
unsigned g_shellNext;
constexpr unsigned kShellW = 1024, kShellH = 512;
constexpr std::size_t kShellSize = kShellW * kShellH * 2;

} // namespace

extern "C" int n3ds_Start(void)
{
    if (g_up)
        return 1;
    gfxInit(GSP_BGR8_OES, GSP_RGB565_OES, false);
    if (!gx::start(nullptr, false, true) && !gx::start()) {
        gfxExit();
        return 0;
    }
    if (!g_ramp && !MakeRamp()) {
        gx::stop();
        gfxExit();
        return 0;
    }
    MakeLooks();
    g_up = true;
    return 1;
}

extern "C" void n3ds_Stop(void)
{
    if (!g_up)
        return;
    n3ds_End();
    gx::finish();
    for (unsigned i = 0; i < MAX_HANDLES; i++)
        bgfx_destroy_texture({std::uint16_t(i)});
    FreeOld(true);
    gx::stop();
    linearFree(g_ramp);
    g_ramp = nullptr;
    for (Shell& s : g_shell) {
        if (s.block)
            linearFree(s.block);
        s = {};
    }
    gfxExit();
    g_up = false;
}

extern "C" void n3ds_Settle(void)
{
    if (g_up)
        gx::finish();
}

extern "C" int n3ds_Drawing(void) { return g_drawing; }

extern "C" float n3ds_Depth(void)
{
#ifdef __3DS__
    return gx::stereo() ? osGet3DSliderState() : 0.0f;
#else
    static const char* const slider = std::getenv("RE_3DS_SLIDER");   // as on the console, 0..1
    return slider ? float(std::atof(slider)) : 0.0f;
#endif
}

extern "C" void n3ds_Begin(int eyes)
{
    if (!g_up || g_drawing || gx::stopped())
        return;
    FreeOld(false);
    const bool deep = n3ds_Depth() > 0.0f;
    gx::deepScreen(deep);
    if (!deep)
        eyes = 1;
    gx::beginStep(unsigned(eyes));
    if (gx::stopped())
        return;
    gx::clearColor(0x000000FF);
    n3ds_Viewport(0, 0, N3DS_WIDTH, N3DS_HEIGHT);
    n3ds_Scissor(0, 0, N3DS_WIDTH, N3DS_HEIGHT);
    g_drawing = eyes;
}

#ifndef __3DS__
// On a computer: RE_3DS_SHOTS=DIR saves the screen there once a second, or every RE_3DS_SHOT_MS.
static void Shot()
{
    static const char* const dir = std::getenv("RE_3DS_SHOTS");
    static std::chrono::steady_clock::time_point last;
    static unsigned number;
    static const char* const every = std::getenv("RE_3DS_SHOT_MS");
    const auto now = std::chrono::steady_clock::now();
    if (!dir || now - last < std::chrono::milliseconds(every ? std::atoi(every) : 1000))
        return;
    last = now;
    gx::awaitLatest();
    char name[32];
    std::snprintf(name, sizeof name, "/%04u.png", number++);
    gx::host::writePng((std::string(dir) + name).c_str(), gx::host::lcd());
    static std::uint8_t bgr[N3DS_WIDTH * N3DS_HEIGHT * 3];
    if (gx::captureBetween(bgr)) {         // the left eye
        gx::host::Picture left{N3DS_WIDTH, N3DS_HEIGHT, {}};
        left.pixels.resize(N3DS_WIDTH * N3DS_HEIGHT * 4);
        for (unsigned y = 0; y < N3DS_HEIGHT; y++)
            for (unsigned x = 0; x < N3DS_WIDTH; x++) {
                const std::uint8_t* p = bgr + ((N3DS_HEIGHT - 1 - y) * N3DS_WIDTH + x) * 3;
                std::uint8_t* q = &left.pixels[(y * N3DS_WIDTH + x) * 4];
                q[0] = p[2], q[1] = p[1], q[2] = p[0], q[3] = 255;
            }
        gx::host::writePng((std::string(dir) + name + ".left.png").c_str(), left);
    }
    const auto n = gx::numbers(true);
    std::fprintf(stderr, "%s: %u draws, %u triangles, %u lost, %u crooked, record %u, vertices %u\n", name, n.draws, n.triangles,
                 n.lost, n.crooked, n.recordBytes, n.vertexBytes);
    for (const auto& what : gx::host::gpu()->missing())
        std::fprintf(stderr, "missing: %s\n", what.c_str());
    for (const auto& rule : gx::host::gpu()->broken())
        std::fprintf(stderr, "broken: %s\n", rule.c_str());
}
#endif

extern "C" void n3ds_End(void)
{
    if (!g_drawing)
        return;
    gx::endStep();
    g_drawing = 0;
#ifndef __3DS__
    Shot();
#endif
}

extern "C" void n3ds_Viewport(int x, int y, int w, int h) { gx::viewport(float(x), float(y), float(w), float(h)); }
extern "C" void n3ds_Scissor(int x, int y, int w, int h) { gx::scissor(x, y, w, h); }
extern "C" void n3ds_Projection(const float m[4][4], const float left[4][4])
{
    if (left && g_drawing == 2)
        gx::flat(m, left);
    else
        gx::flat(m);
}

extern "C" void* n3ds_Vertices(uint32_t count, int fog)
{
    return gx::vertexBytes(count * (fog ? sizeof(N3dsFogVert) : sizeof(N3dsVert)));
}

extern "C" void n3ds_Draw(const N3dsState* d, const void* verts, uint32_t count)
{
    const unsigned state = (d->sampler & BGFX_SAMPLER_U_CLAMP ? 1u : 0u) | (d->sampler & BGFX_SAMPLER_V_CLAMP ? 2u : 0u) |
                           (d->sampler & BGFX_SAMPLER_MIN_POINT ? 4u : 0u);
    Texture* t = d->texture < MAX_HANDLES && g_tex[d->texture].used && g_tex[d->texture].block ? &g_tex[d->texture] : nullptr;
    const unsigned c = t && d->colorSource < 3 ? d->colorSource : 0, a = t && d->alphaSource < 3 ? d->alphaSource : 0;
    gx::Surface s = surface(g_looks[c][a][d->fog != 0], Pixels(*d));
    if (t) {
        s.image[0] = reinterpret_cast<const native::Image*>(t->block) + state;
        t->lastUse = gx::step();
    }
    if (d->fog)
        s.image[1] = g_ramp;
    for (unsigned i = 0; i < 3; i++)
        s.colors.fog[i] = std::uint8_t(d->fogColor >> 8 * i);
    s.colors.fog[3] = 255;
    if (const gx::Surface* kept = gx::keepSurface(s)) {
        constexpr std::uint16_t plain = gx::Vertex::kFlags, fog = plain | native::ShapeTexture1 | native::ShapeTexture1Float;
        gx::batch(kept, gx::eye(), gx::Primitive::Triangles, d->fog ? fog : plain,
                  d->fog ? sizeof(N3dsFogVert) : sizeof(N3dsVert), verts, count);
    }
}

extern "C" void n3ds_DrawShell(const void* pixels, uint32_t w, uint32_t h, uint32_t bpp)
{
    Shell& shell = g_shell[g_shellNext];
    if (!g_drawing || w > kShellW || h > kShellH)
        return;
    if (!shell.block) {
        shell.block = static_cast<std::uint8_t*>(linearMemAlign(128 + kShellSize, 128));
        if (!shell.block)
            return;
        auto* d = reinterpret_cast<native::Image*>(shell.block);
        *d = {};
        d->format = native::PixelFormat::RGB565;
        d->width = kShellW, d->height = kShellH;
        d->widthLog2 = 10, d->heightLog2 = 9;
        d->minFilter = d->magFilter = 1;
        d->levels = 1;
        d->data = 128;                     // no dataSize: not into video memory
    } else {
        gx::waitDrawn(shell.step);
    }
    g_shellNext ^= 1;
    auto* out = reinterpret_cast<std::uint16_t*>(shell.block + 128);
    std::uint8_t place[8][8];
    for (unsigned y = 0; y < 8; y++)
        for (unsigned x = 0; x < 8; x++)
            place[y][x] = std::uint8_t(native::texelIndex(x, y, 8));
    for (unsigned y = 0; y < h; y++) {
        const unsigned row = kShellH - 1 - y;
        std::uint16_t* tiles = out + (row >> 3) * (kShellW >> 3) * 64;
        const std::uint8_t* in = place[row & 7];
        if (bpp == 16 && !(w & 7)) {
            const std::uint16_t* from = static_cast<const std::uint16_t*>(pixels) + y * w;
            for (unsigned x = 0; x < w; x += 8, from += 8, tiles += 64)
                for (unsigned i = 0; i < 8; i++)
                    tiles[in[i]] = from[i];
            continue;
        }
        for (unsigned x = 0; x < w; x += 8) {
            std::uint16_t* tile = tiles + (x >> 3) * 64;
            for (unsigned i = 0; i < 8 && x + i < w; i++) {
                std::uint16_t v;
                if (bpp == 16) {
                    v = static_cast<const std::uint16_t*>(pixels)[y * w + x + i];
                } else {
                    const std::uint32_t p = static_cast<const std::uint32_t*>(pixels)[y * w + x + i];
                    v = std::uint16_t((p >> 8 & 0xf800) | (p >> 5 & 0x7e0) | (p >> 3 & 0x1f));
                }
                tile[in[i]] = v;
            }
        }
    }
    GSPGPU_FlushDataCache(shell.block, u32(128 + kShellSize));
    shell.step = gx::step();
    n3ds_Scissor(0, 0, N3DS_WIDTH, N3DS_HEIGHT);
    static const float over[4][4] = {{2, 0, 0, -1}, {0, -2, 0, 1}, {0, 0, 0, -0.5f}, {0, 0, 0, 1}};
    n3ds_Projection(over, nullptr);
    gx::Surface s = surface(g_looks[1][0][0], citrogx::hand::pixels(Opaque, NoDepth));
    s.image[0] = reinterpret_cast<const native::Image*>(shell.block);
    auto* v = static_cast<N3dsVert*>(n3ds_Vertices(4, 0));
    const gx::Surface* kept = gx::keepSurface(s);
    if (!v || !kept)
        return;
    for (unsigned i = 0; i < 4; i++) {
        const bool right = i == 1 || i == 2, low = i >= 2;
        v[i] = {float(right), float(low), 0, right ? float(w) / kShellW : 0, low ? float(h) / kShellH : 0,
                {255, 255, 255, 255}};
    }
    gx::batch(kept, gx::eye(), gx::Primitive::Quads, gx::Vertex::kFlags, sizeof *v, v, 4);
}

extern "C" int n3ds_Read(uint8_t* bgr)
{
    return g_up && gx::awaitLatest() && gx::capture(bgr);
}
