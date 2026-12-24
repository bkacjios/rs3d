// Draws eight 16x16 squares offscreen with the shaders of RE_MODERN_RENDERER and checks the pixels read back.
// Usage: bgfx_shaders.exe <dx11|dx12|gl|vk>. The window it creates is never shown. Run by run_bgfx_shaders.sh.
// With TEST_ES a native Linux program without a window, for Android's OpenGL ES: "es". It draws with the other programs too, for
// bgfx's own checks. Run by run_es_shaders.sh.
#ifndef TEST_ES
#include <windows.h>
#endif
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#ifdef TEST_ES
#include "bgfx_glue/shaders/shaders_es.h"
#else
#include "bgfx_glue/shaders/shaders.h"
#endif

typedef struct { float x, y, z, rhw; uint32_t color, specular; float u, v, pos[3], row, normal[3], view[4]; } Vertex;   // ModernVert

static const struct { const char* name; bgfx_renderer_type_t type; const uint8_t *vs, *fs; uint32_t vsSize, fsSize; }
s_apis[] = {
#define API(name, type, s) {name, type, vs_game_##s, fs_game_##s, sizeof(vs_game_##s), sizeof(fs_game_##s)}
#ifdef TEST_ES
    API("es", BGFX_RENDERER_TYPE_OPENGLES, es),
#else
    API("dx11", BGFX_RENDERER_TYPE_DIRECT3D11, dx11), API("dx12", BGFX_RENDERER_TYPE_DIRECT3D12, dx12),
    API("gl", BGFX_RENDERER_TYPE_OPENGL, gl), API("vk", BGFX_RENDERER_TYPE_VULKAN, vk),
#endif
};
enum { API_COUNT = sizeof s_apis / sizeof *s_apis };

static bgfx_vertex_layout_t s_layout;
static bgfx_program_handle_t s_program;
static bgfx_uniform_handle_t s_env, s_fog, s_screen, s_sampler;
static bgfx_texture_handle_t s_texture;
static float s_screenValue[4];

static void Square(int cell, float z, uint32_t color, uint8_t fog, const float env[4], uint64_t blend)
{
    float x = cell % 4 * 16.0f, y = cell / 4 * 16.0f, fogColor[4] = {0, 0, 1, 1};
    Vertex q[4];
    for (int i = 0; i < 4; i++)
        q[i] = (Vertex){x + (i & 1) * 16, y + (i >> 1) * 16, z, 0.25f, color, (uint32_t)fog << 24, i & 1, i >> 1, {0}, -1, {0}};
    Vertex v[6] = {q[0], q[1], q[2], q[1], q[3], q[2]};
    bgfx_transient_vertex_buffer_t vb;
    bgfx_alloc_transient_vertex_buffer(&vb, 6, &s_layout);
    memcpy(vb.data, v, sizeof v);
    bgfx_set_transient_vertex_buffer(0, &vb, 0, 6);
    bgfx_set_uniform(s_env, env, 1);
    bgfx_set_uniform(s_fog, fogColor, 1);
    bgfx_set_uniform(s_screen, s_screenValue, 1);
    bgfx_set_texture(0, s_sampler, s_texture, BGFX_SAMPLER_POINT);
    bgfx_set_state(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LEQUAL | blend, 0);
    bgfx_submit(0, s_program, 0, BGFX_DISCARD_ALL);
}

#ifdef TEST_ES
// One triangle with each of the other programs, into the kinds of target modern_dev.c gives them. A shader that does not
// compile or link, or a wrong call, stops the program or is in its trace (run_es_shaders.sh).
static void OtherPrograms(void)
{
    const bgfx_caps_t* caps = bgfx_get_caps();
    printf("es: blending per picture %s, RG32F targets %s\n", caps->supported & BGFX_CAPS_BLEND_INDEPENDENT ? "yes" : "no",
           bgfx_is_texture_valid(0, false, 1, BGFX_TEXTURE_FORMAT_RG32F, BGFX_TEXTURE_RT) ? "yes" : "no");
#define PROGRAM(v, f) bgfx_create_program(bgfx_create_shader(bgfx_copy(v, sizeof v)), bgfx_create_shader(bgfx_copy(f, sizeof f)), true)
    const bgfx_program_handle_t programs[4] = {PROGRAM(vs_game_es, fs_scene_es), PROGRAM(vs_game_es, fs_post_es),
                                               PROGRAM(vs_game_es, fs_depth_es), PROGRAM(vs_sun_es, fs_sun_es)};
    for (uint16_t i = 0; i < 4; i++) {
        const bgfx_texture_format_t color = i == 3 ? BGFX_TEXTURE_FORMAT_RG32F : BGFX_TEXTURE_FORMAT_RGBA8;
        bgfx_texture_handle_t t[3];
        int n = 0;
        t[n++] = bgfx_create_texture_2d(16, 16, false, 1, color, BGFX_TEXTURE_RT, NULL, 0);
        if (i == 0)
            t[n++] = bgfx_create_texture_2d(16, 16, false, 1, color, BGFX_TEXTURE_RT, NULL, 0);
        t[n++] = bgfx_create_texture_2d(16, 16, false, 1, BGFX_TEXTURE_FORMAT_D32F, BGFX_TEXTURE_RT_WRITE_ONLY, NULL, 0);
        const uint16_t view = (uint16_t)(2 + i);
        bgfx_set_view_frame_buffer(view, bgfx_create_frame_buffer_from_handles((uint8_t)n, t, true));
        bgfx_set_view_rect(view, 0, 0, 16, 16, 0, 1);
        bgfx_transient_vertex_buffer_t vb;
        bgfx_alloc_transient_vertex_buffer(&vb, 3, &s_layout);
        Vertex* v = (Vertex*)vb.data;
        for (int k = 0; k < 3; k++)
            v[k] = (Vertex){k == 1 ? 32 : 0, k == 2 ? 32 : 0, 0.5f, 1, ~0u, ~0u, 0, 0, {0}, -1, {0}, {0}};
        bgfx_set_transient_vertex_buffer(0, &vb, 0, 3);
        bgfx_set_texture(0, s_sampler, s_texture, BGFX_SAMPLER_POINT);
        bgfx_set_state(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_ALWAYS |
                           (i ? 0 : BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_ZERO, BGFX_STATE_BLEND_ONE) | BGFX_STATE_BLEND_INDEPENDENT), 0);
        bgfx_submit(view, programs[i], 0, BGFX_DISCARD_ALL);
    }
}
#endif

int main(int argc, char** argv)
{
    int a = 0;
    while (a < API_COUNT && (argc < 2 || strcmp(argv[1], s_apis[a].name)))
        a++;
    if (a == API_COUNT)
        return 2;
#ifndef TEST_ES
    WNDCLASSA wc = {.lpfnWndProc = DefWindowProcA, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "test"};
    RegisterClassA(&wc);
#endif
    bgfx_render_frame(-1);   // no render thread
    bgfx_init_t init;
    bgfx_init_ctor(&init);
    init.type = s_apis[a].type;
    init.fallback = false;
#ifndef TEST_ES
    init.swapChain.nwh = CreateWindowA("test", "", WS_POPUP, 0, 0, 64, 32, NULL, NULL, wc.hInstance, NULL);
    init.swapChain.width = 64;
    init.swapChain.height = 32;
#else
    init.swapChain.width = init.swapChain.height = 0;   // no window
#endif
    if (!bgfx_init(&init)) {
        printf("%s: not available\n", argv[1]);
        return 1;
    }
    const bgfx_caps_t* caps = bgfx_get_caps();
    s_screenValue[0] = 2.0f / 64;
    s_screenValue[1] = 2.0f / 32;
    s_screenValue[2] = caps->homogeneousDepth ? 2.0f : 1.0f;
    s_screenValue[3] = caps->homogeneousDepth ? -1.0f : 0.0f;

    bgfx_vertex_layout_begin(&s_layout, BGFX_RENDERER_TYPE_NOOP);
    bgfx_vertex_layout_add(&s_layout, BGFX_ATTRIB_POSITION, 4, BGFX_ATTRIB_TYPE_FLOAT, false, false);
    bgfx_vertex_layout_add(&s_layout, BGFX_ATTRIB_COLOR0, 4, BGFX_ATTRIB_TYPE_UINT8, true, false);
    bgfx_vertex_layout_add(&s_layout, BGFX_ATTRIB_COLOR1, 4, BGFX_ATTRIB_TYPE_UINT8, true, false);
    bgfx_vertex_layout_add(&s_layout, BGFX_ATTRIB_TEXCOORD0, 2, BGFX_ATTRIB_TYPE_FLOAT, false, false);
    bgfx_vertex_layout_add(&s_layout, BGFX_ATTRIB_TEXCOORD1, 4, BGFX_ATTRIB_TYPE_FLOAT, false, false);
    bgfx_vertex_layout_add(&s_layout, BGFX_ATTRIB_TEXCOORD2, 3, BGFX_ATTRIB_TYPE_FLOAT, false, false);
    bgfx_vertex_layout_add(&s_layout, BGFX_ATTRIB_TEXCOORD3, 4, BGFX_ATTRIB_TYPE_FLOAT, false, false);
    bgfx_vertex_layout_end(&s_layout);
    s_program = bgfx_create_program(bgfx_create_shader(bgfx_copy(s_apis[a].vs, s_apis[a].vsSize)),
                                    bgfx_create_shader(bgfx_copy(s_apis[a].fs, s_apis[a].fsSize)), true);
    s_env = bgfx_create_uniform("u_env", BGFX_UNIFORM_TYPE_VEC4, 1);
    s_fog = bgfx_create_uniform("u_fogColor", BGFX_UNIFORM_TYPE_VEC4, 1);
    s_screen = bgfx_create_uniform("u_screen", BGFX_UNIFORM_TYPE_VEC4, 1);
    s_sampler = bgfx_create_uniform("s_texture", BGFX_UNIFORM_TYPE_SAMPLER, 1);
    // top row red, green; bottom row blue, and white with alpha 0
    static const uint8_t texels[] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 0};
    s_texture = bgfx_create_texture_2d(2, 2, false, 1, BGFX_TEXTURE_FORMAT_RGBA8, 0, bgfx_copy(texels, 16), 0);
    // D32F: AMD's Vulkan driver has no 24-bit depth format, and everything stays black with D24S8
    bgfx_texture_handle_t target[2] = {
        bgfx_create_texture_2d(64, 32, false, 1, BGFX_TEXTURE_FORMAT_RGBA8, BGFX_TEXTURE_RT, NULL, 0),
        bgfx_create_texture_2d(64, 32, false, 1, BGFX_TEXTURE_FORMAT_D32F, BGFX_TEXTURE_RT, NULL, 0)};
    bgfx_texture_handle_t copy = bgfx_create_texture_2d(64, 32, false, 1, BGFX_TEXTURE_FORMAT_RGBA8,
                                                        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK, NULL, 0);
    bgfx_set_view_frame_buffer(0, bgfx_create_frame_buffer_from_handles(2, target, true));
    bgfx_set_view_rect(0, 0, 0, 64, 32, 0, 1);
    bgfx_set_view_mode(0, BGFX_VIEW_MODE_SEQUENTIAL);
    bgfx_set_view_clear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x000000ff, 1.0f, 0);

    static const float vertex[4] = {0, 0, 0, 0}, decal[4] = {1, 1, 0, 0}, both[4] = {2, 2, 0, 0}, key[4] = {1, 1, 1, 0},
                       fogged[4] = {0, 0, 0, 1};
    const uint64_t blend = BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA);
    Square(0, 0.5f, 0xffc86432, 255, vertex, 0);     // vertex colour
    Square(1, 0.5f, 0xff808080, 255, decal, 0);      // texture only
    Square(2, 0.5f, 0xff808080, 255, both, 0);       // texture * vertex colour
    Square(3, 0.5f, 0xff00ff00, 255, vertex, 0);     // colour key: the green stays where alpha is 0
    Square(3, 0.4f, 0xffffffff, 255, key, 0);
    Square(4, 0.2f, 0xffff0000, 255, vertex, 0);     // depth: red is nearer than the green drawn after it
    Square(4, 0.6f, 0xff00ff00, 255, vertex, 0);
    Square(5, 0.5f, 0xffff0000, 0, fogged, 0);       // all fog
    Square(6, 0.5f, 0xffff0000, 128, fogged, 0);     // half fog
    Square(7, 0.5f, 0xffff0000, 255, vertex, 0);     // half transparent green over red
    Square(7, 0.5f, 0x8000ff00, 255, vertex, blend);

#ifdef TEST_ES
    OtherPrograms();
#endif
    static uint8_t out[32][64][4];
    bgfx_texture_region_t dst = {.handle = copy}, src = {.handle = target[0]};
    bgfx_set_view_mode(1, BGFX_VIEW_MODE_SEQUENTIAL);
    bgfx_touch(1);
    bgfx_blit(1, &dst, &src);
    uint32_t ready = bgfx_read_texture(&dst, out);
    while (bgfx_frame(0) < ready) {}

    static const struct { int x, y; uint8_t rgb[3]; const char* what; } want[] = {
        {8, 8, {200, 100, 50}, "vertex colour"},
        {20, 4, {255, 0, 0}, "texture top left"}, {28, 4, {0, 255, 0}, "texture top right"},
        {20, 12, {0, 0, 255}, "texture bottom left"},
        {36, 4, {128, 0, 0}, "modulate"}, {44, 4, {0, 128, 0}, "modulate"},
        {52, 4, {255, 0, 0}, "colour key, solid"}, {60, 12, {0, 255, 0}, "colour key, hole"},
        {8, 24, {255, 0, 0}, "depth test"}, {24, 24, {0, 0, 255}, "full fog"}, {40, 24, {128, 0, 127}, "half fog"},
        {56, 24, {127, 128, 0}, "alpha blend"},
    };
    int bad = 0;
    for (size_t i = 0; i < sizeof want / sizeof *want; i++) {
        // OpenGL's offscreen images start at the bottom row
        const uint8_t* p = out[caps->originBottomLeft ? 31 - want[i].y : want[i].y][want[i].x];
        bool ok = true;
        for (int c = 0; c < 3; c++)
            ok &= abs(p[c] - want[i].rgb[c]) <= 2;
        if (!ok) {
            bad++;
            printf("%s: %s is %d,%d,%d, should be %d,%d,%d\n", argv[1], want[i].what, p[0], p[1], p[2], want[i].rgb[0],
                   want[i].rgb[1], want[i].rgb[2]);
        }
    }
    printf("%s (%s): %d of %d right\n", argv[1], bgfx_get_renderer_name(bgfx_get_renderer_type()),
           (int)(sizeof want / sizeof *want) - bad, (int)(sizeof want / sizeof *want));
    fflush(stdout);
    bgfx_shutdown();
    return bad != 0;
}
