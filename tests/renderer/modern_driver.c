// Runs the RE_MODERN_RENDERER driver (src/bgfx_glue) without the game: small display lists, textures, the frame buffer and a
// change of size, and checks the pixels read back through modern_LockFrameBuffer.
// Usage: modern_driver.exe <d3d11|d3d12|opengl|vulkan>. The window it creates is never shown. Run by run_bgfx_shaders.sh.
// The game's variables (RE_GLOBAL) are in a zeroed stand-in for the original's image.
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"
#include "dx_glue/windowed.h"

enum { W = 320, H = 200, TOP = 20, BOTTOM = 20 };
#define g_hMainWnd    RE_GLOBAL(0x00796628, HWND)
#define g_halMaterials RE_ARRAY(0x0079ae80, HalMaterial)

// ---- what the driver uses of the rest of the game ----
unsigned char re_image[0x400000];
static void* __stdcall TestMalloc(u32 size, u32 tag) { (void)tag; return malloc(size); }
static void __stdcall TestFree(void* p) { free(p); }
static void __cdecl TestAssert(const char* e, const char* f, int l) { printf("assert %s, %s:%d\n", e, f, l); exit(1); }
void __fastcall hal_BlitSetInvertAlpha(u8 invert) { (void)invert; }
RE_HOOK(0x005846F0, TestMalloc);
RE_HOOK(0x00584960, TestFree);
RE_HOOK(0x0059DCF0, TestAssert);
RE_HOOK(0x0057C8D0, hal_BlitSetInvertAlpha);
static s32 s_realW, s_realH, s_wantW, s_wantH, s_gameW = W, s_gameH = H + TOP + BOTTOM;
void re_Log(const char* fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); }
void hal_TimerStartRender(void) {}
void hal_TimerStopRender(void) {}
void light_InitPool(void) {}
void light_FreeObjectLights(void) {}
void light_Prepare(void) {}
void __fastcall light_SetAmbient(void* c) { (void)c; }
void __fastcall light_SetMatrix(HalMatrix* m) { (void)m; }
void __fastcall light_Add(HalLight* l, u8 v) { (void)l; (void)v; }
void __fastcall light_SetVertexArrays(void* a, void* b, u8 c, void* d, void* e, u8 f)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; }
void __fastcall light_ShadeVertices(f32* o, const u16* v, const void* c, const u16* n, u32 f)
{ (void)o; (void)v; (void)c; (void)n; (void)f; }
u32 hmap_Init(void) { return 1; }
void hmap_Shutdown(void) {}
void __fastcall hmap_BuildGrid(const s8* a, const u8* b, const u8* c, const f32* d, u32 e, u32 f)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; }
s32 __cdecl hmap_GenerateGrid(s16 a, f32 b, f32 c, f32 d) { (void)a; (void)b; (void)c; (void)d; return 0; }
void __fastcall hal_Mtx44MulMtx(HalMatrix44* p, HalMatrix* m, HalMatrix44* out) {   // p after m
    HalMatrix44 o;
    const f32 t[3] = {m->t.x, m->t.y, m->t.z};
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 3; c++)
            o.m[r * 4 + c] = p->m[r * 4] * m->m[c] + p->m[r * 4 + 1] * m->m[3 + c] + p->m[r * 4 + 2] * m->m[6 + c];
        o.m[r * 4 + 3] = p->m[r * 4] * t[0] + p->m[r * 4 + 1] * t[1] + p->m[r * 4 + 2] * t[2] + p->m[r * 4 + 3];
    }
    *out = o;
}
void windowed_Resize(u32 w, u32 h) { (void)w; (void)h; }
void windowed_Pace(void) {}
int pad_IsSelected(void) { return 0; }
struct ProfileSettings;
void pad_UpdateUntouched(struct ProfileSettings* s) { (void)s; }
int ds_DeviceCount(void) { return 0; }
const char* ds_DeviceName(int i) { (void)i; return ""; }
int ds_DeviceInUse(void) { return -1; }
f32 __cdecl World_GetHeight(f32 x, f32 z, void* cache, void* out) { (void)x; (void)z; (void)cache; (void)out; return 0; }
// For lighting on the GPU: an ambient light of 0.25 and a directional one of 0.5 straight along the normals (0, 0, 1).
static int s_lights;
static const f32 (*s_meshVerts)[3], (*s_meshNormals)[3];   // instead of the two below
static f32 s_sunGoes[3] = {0, 0, 1};
static f32 s_litVerts[3][3], s_litNormals[1][3] = {{0, 0, 1}};
int light_PackForGpu(f32* out)
{
    if (!s_lights)
        return 0;
    memset(out, 0, LIGHT_GPU_TEXELS * 16);
    out[0] = out[1] = 1;                          // ambient and diffuse scale; no glow
    out[4] = 2;                                   // lights
    out[20] = out[21] = out[22] = 0.25f;          // ambient: type 0, colour
    out[24] = 1;                                  // directional
    memcpy(out + 32, s_sunGoes, sizeof s_sunGoes);
    out[36] = out[37] = out[38] = 0.5f;
    return 1;
}
void light_GpuArrays(const void** v, u8* vf, const void** n, u8* nf)
{
    *v = !s_lights ? NULL : s_meshVerts ? (const void*)s_meshVerts : s_litVerts;
    *n = !s_lights ? NULL : s_meshNormals ? (const void*)s_meshNormals : s_litNormals;
    *vf = *nf = 1;
}
int windowed_Display(void) { return 0; }
void windowed_SetDisplay(int d) { (void)d; }
int windowed_CanSwitchMode(void) { return 0; }
void windowed_AllowExclusive(int c) { (void)c; }
int windowed_Exclusive(u32* w, u32* h) { (void)w; (void)h; return 0; }
void windowed_ExclusiveState(int s) { (void)s; }
int menuScale_Outdated(s32 w, s32 h) { (void)w; (void)h; return 0; }
int windowed_ShotDue(void) { return -1; }
void windowed_SaveShot(int s, const u32* p, u32 w, u32 h) { (void)s; (void)p; (void)w; (void)h; }
void windowed_FitPicture(s32 cw, s32 ch, s32 sw, s32 sh, s32* x, s32* y, s32* w, s32* h)
{ (void)sw; (void)sh; *x = *y = 0; *w = cw; *h = ch; }
int menuScale_Pick(s32 w, s32 h)
{ (void)w; (void)h; s_realW = s_wantW ? s_wantW : s_gameW; s_realH = s_wantH ? s_wantH : s_gameH; return 0; }
s32 menuScale_Width(void) { return s_realW; }
s32 menuScale_Height(void) { return s_realH; }
s32 menuScale_X(s32 x) { return x * s_realW / s_gameW; }
s32 menuScale_Y(s32 y) { return y * s_realH / s_gameH; }
void menuScale_Factors(f32* x, f32* y) { *x = (f32)s_realW / s_gameW; *y = (f32)s_realH / s_gameH; }
void menuScale_Verts(D3DTLVERTEX* v, u32 n)
{ for (u32 i = 0; i < n; i++) { v[i].sx *= (f32)s_realW / s_gameW; v[i].sy *= (f32)s_realH / s_gameH; } }

// ---- building lists ----
static struct { HalDLBlock* link[2]; u8 data[0x100000]; } s_block;
static u8* s_p;
static void Put(const void* cmd, u32 size) { memcpy(s_p, cmd, size); s_p += size; }
static void Op(u8 op, u8 b1, u8 b2, u8 b3) { const u8 c[4] = {op, b1, b2, b3}; Put(c, 4); }
static void OpPtr(u8 op, void* p) { Op(op, 0, 0, 0); Put(&p, 4); }

static HalMatrix44 s_proj = {.m = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
static HalMatrix s_still = {.m = {1, 0, 0, 0, 1, 0, 0, 0, 1}};

static void View(int fog, int point)   // a view more in the list
{
    const HalDLViewport vp = {.op = DLOP_VIEWPORT, .x0 = 0, .y0 = TOP, .x1 = W - 1, .y1 = TOP + H - 1, .zNear = 1, .zFar = 101};
    const HalDLClear clear = {DLOP_CLEAR, 1, 1, 0, 0, 0, 255, 255};
    const struct { u8 op, pad[3]; f32 cx, cy, w, h; } screen = {DLOP_SCREEN, {0}, W / 2, TOP + H / 2, W, H};
    const HalDLRenderMode mode = {.op = DLOP_RENDER_MODE, .flags = (u16)((point ? 1 : 0) | 2 | (fog ? 4 : 0)), .fogStart = -1};
    Put(&vp, sizeof vp);
    Op(DLOP_BEGIN_VIEW, 0, 0, 0);
    Put(&clear, sizeof clear);
    Put(&screen, sizeof screen);
    Put(&mode, sizeof mode);
    Op(DLOP_CULL, 0, 0, 0);
    Op(DLOP_BLEND, 0, 0, 0);
    OpPtr(DLOP_PROJECTION, &s_proj);
    OpPtr(DLOP_LOAD_MATRIX, &s_still);
}

static void Begin(int fog, int point)
{
    s_p = s_block.data;
    View(fog, point);
}

static void Rect(int x, int y, int w, int h, u8 r, u8 g, u8 b, u8 a)
{
    const HalDLRect c = {DLOP_RECT2D, 0, 0, (f32)x, (f32)y, (f32)(x + w), (f32)(y + h), 0, 0, 1, 1, r, g, b, a};
    Put(&c, sizeof c);
}

static void Texture(u16 mat, u8 modulate, u8 alpha)
{
    const u8 c[4] = {DLOP_TEXTURE, 0, (u8)mat, (u8)(mat >> 8)};
    Put(c, 4);
    Op(DLOP_TEXENV, modulate, alpha, 0);
}

static f32 s_verts[12][3];   // rgba: r in the lowest byte
static void Triangle(const f32 v[3][3], int slot, u32 rgba)
{
    memcpy(s_verts[slot * 3], v, sizeof(f32) * 9);
    const HalDLVertices c = {.op = DLOP_VERTICES, .isFloat = 1, .verts = s_verts[slot * 3], .count = 3};
    Put(&c, sizeof c);
    const HalDLTri t = {.op = DLOP_TRI_G, .polyFlags = 2, .v = {0, 1, 2}, .rgba = {rgba, rgba, rgba}};
    Put(&t, sizeof t);
}

static void TriangleAt(const f32 v[3][3], u32 rgba)   // v has to stay until it is drawn
{
    const HalDLVertices c = {.op = DLOP_VERTICES, .isFloat = 1, .verts = (void*)v, .count = 3};
    Put(&c, sizeof c);
    const HalDLTri t = {.op = DLOP_TRI_G, .polyFlags = 2, .v = {0, 1, 2}, .rgba = {rgba, rgba, rgba}};
    Put(&t, sizeof t);
}

static void Show(void)   // draws, flips, and the picture is in front
{
    Op(DLOP_END, 0, 0, 0);
    modern_RenderFrame(s_block.data);
    modern_Flip();
}

// ---- checking ----
static const char* s_api;
static int s_bad, s_checks;
static HalFrameBufferInfo s_fb;

static void Pixel(const char* what, int x, int y, int r, int g, int b)   // y from the top border's end
{
    const u16 p = *(u16*)((u8*)s_fb.pixels + (y + TOP) * s_fb.pitch + x * 2);
    const int pr = (p >> 11) * 255 / 31, pg = (p >> 5 & 63) * 255 / 63, pb = (p & 31) * 255 / 31;
    s_checks++;
    if (abs(pr - r) > 12 || abs(pg - g) > 12 || abs(pb - b) > 12) {
        printf("%s: %s at %d,%d is %d,%d,%d and not %d,%d,%d\n", s_api, what, x, y, pr, pg, pb, r, g, b);
        s_bad++;
    }
}

// The pixel's brightness (its green), 0..255.
static int Green(int x, int y)
{
    const u16 p = *(u16*)((u8*)s_fb.pixels + (y + TOP) * s_fb.pitch + x * 2);
    return (p >> 5 & 63) * 255 / 63;
}

static void Darker(const char* what, int x, int y, int than)   // by 15 or more
{
    const int g = Green(x, y);
    s_checks++;
    if (g > than - 15) {
        printf("%s: %s at %d,%d is %d, not darker than %d\n", s_api, what, x, y, g, than);
        s_bad++;
    }
}

static void Lock(u8 back)
{
    s_checks++;
    if (!modern_LockFrameBuffer(back, &s_fb)) {
        printf("%s: no frame buffer\n", s_api);
        exit(1);
    }
}

// The ground's shadows, walked for in the shader and looked up in what modern_shade.c worked out, have to look alike: a
// plane seen from above, over it a ridge that is only in the heights. y is down, as in the game.
static void GroundShadows(void)
{
    enum { N = 129 };
    static f32 heights[N * N];
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
            heights[z * N + x] = x >= 60 && x < 64 && z > 20 && z < 90 ? 5.0f + z * 0.02f : 10.0f;
    static const f32 texel[4];
    ModernRt rt = {.texels = texel, .terrainLum = 0.8f, .heights = heights, .heightW = N, .heightH = N, .heightVersion = 77,
                   .heightMinX = -32, .heightMinZ = -32, .sunGroup = -1};
    const f32 len = sqrtf(1 + 0.25f + 0.04f), sun[3] = {-1 / len, -0.5f / len, 0.2f / len};
    rt.root[0] = -1;
    rt.lit[0] = rt.heightfield[0] = 1;
    memcpy(rt.toSun[0], sun, sizeof sun);
    rt.toWorld[0][0] = rt.toWorld[0][5] = rt.toWorld[0][10] = 1;
    rt.up[0] = -1;
    ModernShade shade = {0};
    if (!modern_ShadeStart(&shade, heights, N, N, sun, -1) || !modern_ShadeStep(&shade, N)) {
        printf("%s: no ground shadows made\n", s_api);
        s_bad++;
        return;
    }
    const u8 lighting = g_modernOptions.lighting;
    g_modernOptions.lighting = MODERN_LIGHT_RAYTRACED;
    for (int terrain = 0; terrain < 2; terrain++) {
        static u8 green[2][H][W];
        for (int map = 0; map < 2; map++) {
            ModernVert v[6] = {0};
            for (int i = 0; i < 6; i++) {
                static const u8 cx[6] = {0, 1, 0, 0, 1, 1}, cy[6] = {0, 0, 1, 1, 0, 1};
                v[i].tl.sx = (f32)(cx[i] * s_realW);
                v[i].tl.sy = (f32)(cy[i] * s_realH);
                v[i].tl.sz = 0.5f;
                v[i].tl.rhw = 1;
                v[i].tl.color = 0xffc0c0c0;
                v[i].tl.specular = 0xff000000;
                v[i].row = -1;
                v[i].normal[1] = -1;
                v[i].view[0] = cx[i] ? 30.0f : -30.0f;
                v[i].view[1] = terrain ? 10.0f : 9.0f;
                v[i].view[2] = cy[i] ? 30.0f : -30.0f;
                v[i].view[3] = 1;
            }
            ModernDraw d = {.state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_ALWAYS,
                            .scissor = {0, 0, (u16)s_realW, (u16)s_realH}, .texture = 0xffff,
                            .shadowed = (u8)(terrain ? 0x81 : 1), .count = 6};
            rt.shade = map ? shade.out : NULL;
            rt.shadeVersion = shade.version;
            rt.shaded[0] = (u8)map;
            modern_Submit(v, 6, &d, 1, NULL, 0, MODERN_LIGHT_RAYTRACED, &rt);
            modern_Flip();
            Lock(0);
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++)
                    green[map][y][x] = (u8)Green(x, y);
            modern_UnlockFrameBuffer();
        }
        int most = 0, dark = 0, differ = 0;
        const u8 *walk = &green[0][0][0], *look = &green[1][0][0];
        for (int i = 0; i < W * H; i++)
            most = walk[i] > most ? walk[i] : most;
        for (int i = 0; i < W * H; i++) {
            dark += look[i] < most - 40;
            differ += abs(walk[i] - look[i]) > 24;
        }
        s_checks++;
        const int ok = dark > W * H / 50 && dark < W * H / 2 && differ < W * H / 100;
        printf("%s: ground shadows on %s: %.1f%% dark, %.2f%% differ from the walk's%s\n", s_api, terrain ? "terrain" : "models",
               dark * 100.0 / (W * H), differ * 100.0 / (W * H), ok ? "" : "  WRONG");
        s_bad += !ok;
    }
    g_modernOptions.lighting = lighting;
    modern_ShadeFree(&shade);
}

// Reflections: a grey and a red ball under a sky, pale at the horizon and blue above, the sun from the upper left behind the
// eye. With them the grey one has a highlight and the sky on its top, the red one (paint) much less; without, neither.
extern volatile f32 modern_gpuMs;
static u8 s_ball[2][2][H][W][3];   // [red][reflections]
static void Balls(int bench)   // bench: the GPU's time for them instead, at the size set
{
    enum { RINGS = 24, SEGS = 32 };
    static f32 v[(RINGS + 1) * (SEGS + 1)][3], n[(RINGS + 1) * (SEGS + 1)][3];
    static HalMatrix identity = {.m = {1, 0, 0, 0, 1, 0, 0, 0, 1}};
    static HalMatrix44 lens = {.m = {1, 0, 0, 0, 0, 1.6f, 0, 0, 0, 0, 1 / 200.0f, -0.1f / 200.0f, 0, 0, 1, 0}};
    static const f32 bands[4] = {-60, -30, -12, 0};   // y is down
    static const u32 sky[4] = {0xffc05020u, 0xffd08040u, 0xffe0c0a0u, 0xffe8e0e0u};   // a, b, g, r
    static f32 dome[3][4][3];
    for (int i = 0; i <= RINGS; i++)
        for (int k = 0; k <= SEGS; k++) {
            const f32 a = 3.14159265f * (f32)i / RINGS, b = 6.2831853f * (f32)k / SEGS;
            const f32 d[3] = {sinf(a) * cosf(b), -cosf(a), sinf(a) * sinf(b)};
            for (int c = 0; c < 3; c++) {
                n[i * (SEGS + 1) + k][c] = -d[c];   // inward, as the game's
                v[i * (SEGS + 1) + k][c] = d[c] * 1.5f + (c == 2 ? 5.0f : 0.0f);
            }
        }
    for (int b = 0; b < 3; b++)
        for (int c = 0; c < 4; c++) {
            dome[b][c][0] = c & 1 ? 80.0f : -80.0f;
            dome[b][c][1] = bands[b + (c >> 1)];
            dome[b][c][2] = 40;
        }
    const u8 lighting = g_modernOptions.lighting;
    g_modernOptions.lighting = MODERN_LIGHT_PIXEL;
    s_sunGoes[0] = 0.508f, s_sunGoes[1] = 0.609f, s_sunGoes[2] = 0.609f;
    s_meshVerts = v, s_meshNormals = n;
    for (int red = 0; red < 2; red++)
        for (int on = 0; on < 2; on++) {
            g_modernOptions.reflections = (u8)on;
            double sum = 0;
            for (int frame = 0; frame < (bench ? 90 : 1); frame++) {
            modern_RtNoteCamera(&identity);
            Begin(0, 0);
            OpPtr(DLOP_PROJECTION, &lens);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            Op(DLOP_DEPTH, 0, 0, 0);
            Op(DLOP_MATERIAL, 0, 0, 0);
            for (int b = 0; b < 3; b++) {
                const HalDLVertices c = {.op = DLOP_VERTICES, .isFloat = 1, .verts = dome[b], .count = 4};
                Put(&c, sizeof c);
                const HalDLTri t[2] = {{.op = DLOP_TRI_G, .polyFlags = 0x12, .v = {0, 1, 2}, .rgba = {sky[b], sky[b], sky[b + 1]}},
                                       {.op = DLOP_TRI_G, .polyFlags = 0x12, .v = {1, 3, 2}, .rgba = {sky[b], sky[b + 1], sky[b + 1]}}};
                Put(t, sizeof t);
            }
            const HalDLRenderMode solid = {.op = DLOP_RENDER_MODE, .flags = 0};
            Put(&solid, sizeof solid);
            Op(DLOP_DEPTH, 1, 1, 0);
            Op(DLOP_LIGHTING, 1, 0, 0);
            const HalDLVertices c = {.op = DLOP_VERTICES, .isFloat = 1, .verts = v, .count = (RINGS + 1) * (SEGS + 1)};
            Put(&c, sizeof c);
            s_lights = 1;
            const u32 paint = red ? 0xff2020d0u : 0xffb0b0b0u;
            for (int i = 0; i < RINGS; i++)
                for (int k = 0; k < SEGS; k++) {
                    const u16 a = (u16)(i * (SEGS + 1) + k), b = (u16)(a + SEGS + 1), a1 = (u16)(a + 1), b1 = (u16)(b + 1);
                    const HalDLTri t[2] = {{.op = DLOP_TRI_G, .polyFlags = 0x70, .v = {a, a1, b}, .n = {a, a1, b}, .rgba = {paint, paint, paint}},
                                           {.op = DLOP_TRI_G, .polyFlags = 0x70, .v = {a1, b1, b}, .n = {a1, b1, b}, .rgba = {paint, paint, paint}}};
                    Put(t, sizeof t);
                }
            Op(DLOP_LIGHTING, 0, 0, 0);
            Show();
            s_lights = 0;
            modern_RtNoteCamera(NULL);
            if (frame >= 30)
                sum += modern_gpuMs;
            }
            if (bench) {
                printf("%s: %s ball, reflections %s %.2f ms\n", s_api, red ? "red" : "grey", on ? "on" : "off", sum / 60);
                continue;
            }
            Lock(0);
            for (int i = 0; i < W * H; i++) {
                const u16 q = *(u16*)((u8*)s_fb.pixels + (i / W + TOP) * s_fb.pitch + i % W * 2);
                u8* p = s_ball[red][on][i / W][i % W];
                p[0] = (u8)((q >> 11) * 255 / 31), p[1] = (u8)((q >> 5 & 63) * 255 / 63), p[2] = (u8)((q & 31) * 255 / 31);
            }
            modern_UnlockFrameBuffer();
        }
    s_meshVerts = s_meshNormals = NULL;
    s_sunGoes[0] = s_sunGoes[1] = 0, s_sunGoes[2] = 1;
    g_modernOptions.reflections = 0;
    g_modernOptions.lighting = lighting;
    if (bench)
        return;
    // the highlight: its normal halfway between the sun and the eye; the top, near its edge; beside the ball
    const u8 *g0 = s_ball[0][0][78][141], *g1 = s_ball[0][1][78][141], *r0 = s_ball[1][0][78][141], *r1 = s_ball[1][1][78][141];
    const u8 *t0 = s_ball[0][0][56][160], *t1 = s_ball[0][1][56][160];
    const struct { const char* what; int ok; } checks[] = {
        {"grey ball has a highlight", g1[1] > g0[1] + 40},
        {"red ball has a weaker one", r1[1] > r0[1] && r1[1] - r0[1] < (g1[1] - g0[1]) / 2},
        {"the blue sky on the grey ball's top", t1[2] - t0[2] > t1[0] - t0[0] + 6},
        {"the sky itself stays", !memcmp(s_ball[0][0][20], s_ball[0][1][20], sizeof s_ball[0][0][20])},
    };
    for (u32 i = 0; i < sizeof checks / sizeof *checks; i++) {
        s_checks++;
        s_bad += !checks[i].ok;
        if (!checks[i].ok)
            printf("%s: reflections: %s  WRONG (%d,%d,%d to %d,%d,%d; red %d to %d; top %d,%d to %d,%d)\n", s_api, checks[i].what, g0[0],
                   g0[1], g0[2], g1[0], g1[1], g1[2], r0[1], r1[1], t0[0], t0[2], t1[0], t1[2]);
    }
    FILE* f = getenv("BALLS_PICTURE") ? fopen(getenv("BALLS_PICTURE"), "wb") : NULL;
    if (f) {   // off and on, grey above red
        fprintf(f, "P6 %d %d 255\n", W * 2, H * 2);
        for (int y = 0; y < H * 2; y++)
            for (int on = 0; on < 2; on++)
                fwrite(s_ball[y / H][on][y % H], 1, W * 3, f);
        fclose(f);
    }
}

// modern_driver <api> models <out.ppm> <file>...: models (textures and triangles) from three
// sides, a row each, without reflections and with them, under Balls' sky and in the sun: to look at.
typedef struct { f32 pos[3], normal[3], uv[2]; u8 rgba[4]; } FileVert;
static void Models(const char* out, char** files, int count)
{
    enum { MOST = 0x1000, SIDES = 3 };
    static f32 v[MOST][3], n[MOST][3];
    static HalMatrix identity = {.m = {1, 0, 0, 0, 1, 0, 0, 0, 1}}, turn;
    static HalMatrix44 lens = {.m = {1.6f, 0, 0, 0, 0, 2.56f, 0, 0, 0, 0, 1 / 200.0f, -0.1f / 200.0f, 0, 0, 1, 0}};
    static const f32 bands[4] = {-60, -30, -12, 4};
    static const u32 sky[4] = {0xffa06038u, 0xffb08050u, 0xffc8b098u, 0xffd0c8c0u};
    static f32 dome[3][4][3], ground[4][3] = {{-80, 4, 39}, {80, 4, 39}, {-80, 60, 39}, {80, 60, 39}};
    for (int b = 0; b < 3; b++)
        for (int c = 0; c < 4; c++)
            dome[b][c][0] = c & 1 ? 80.0f : -80.0f, dome[b][c][1] = bands[b + (c >> 1)], dome[b][c][2] = 40;
    u8* sheet = calloc(1, (size_t)W * SIDES * 2 * H * count * 3);
    g_modernOptions.lighting = MODERN_LIGHT_DYNAMIC;
    for (int k = 0; k < count; k++) {
        FILE* f = fopen(files[k], "rb");
        if (!f)
            continue;
        s32 textures = 0, batches = 0, total = 0;
        fread(&textures, 4, 1, f);
        for (int i = 0; i < textures; i++) {
            s32 size[2];
            fread(size, 4, 2, f);
            u8* px = malloc((size_t)size[0] * size[1] * 3);
            fread(px, 3, (size_t)size[0] * size[1], f);
            u8* mips[8] = {px};
            g_halMaterials[10 + i].texture = modern_TexCreate(0xffff, mips, NULL, (u16)size[0], (u16)size[1],
                                                              HALTEX_RGBA32 | HALTEXF_SINGLELEVEL, 1, 0, NULL);
            free(px);
        }
        static FileVert fv[MOST];
        static s32 batch[256][3];   // texture, back faces are not drawn, vertices
        fread(&batches, 4, 1, f);
        for (int i = 0; i < batches && i < 256; i++) {
            fread(batch[i], 4, 3, f);
            if (total + batch[i][2] > MOST)
                batch[i][2] = 0;
            fread(fv + total, sizeof *fv, (size_t)batch[i][2], f);
            total += batch[i][2];
        }
        fclose(f);
        f32 lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, half = 0;
        for (int i = 0; i < total; i++)
            for (int c = 0; c < 3; c++) {
                lo[c] = fminf(lo[c], fv[i].pos[c]);
                hi[c] = fmaxf(hi[c], fv[i].pos[c]);
            }
        for (int c = 0; c < 3; c++)
            half = fmaxf(half, (hi[c] - lo[c]) * 0.5f);
        for (int i = 0; i < total; i++)
            for (int c = 0; c < 3; c++) {
                v[i][c] = (fv[i].pos[c] - (lo[c] + hi[c]) * 0.5f) / half;
                n[i][c] = fv[i].normal[c];
            }
        s_meshVerts = v, s_meshNormals = n;
        for (int side = 0; side < SIDES; side++) {
            static const f32 yaws[SIDES] = {0.6f, 2.5f, 4.0f}, pitches[SIDES] = {0.35f, 0.5f, -0.3f};
            const f32 cy = cosf(yaws[side]), sy = sinf(yaws[side]), cp = cosf(pitches[side]), sp = sinf(pitches[side]);
            const f32 m[9] = {cy, 0, sy, sp * sy, cp, -sp * cy, -cp * sy, sp, cp * cy};
            memcpy(turn.m, m, sizeof m);
            turn.t.x = turn.t.y = 0, turn.t.z = 2.9f;
            const f32 goes[3] = {0.508f, 0.609f, 0.609f};
            for (int c = 0; c < 3; c++)
                s_sunGoes[c] = m[c] * goes[0] + m[3 + c] * goes[1] + m[6 + c] * goes[2];
            for (int on = 0; on < 2; on++) {
                g_modernOptions.reflections = (u8)on;
                modern_RtNoteCamera(&identity);
                Begin(0, 0);
                OpPtr(DLOP_PROJECTION, &lens);
                OpPtr(DLOP_LOAD_MATRIX, &identity);
                Op(DLOP_DEPTH, 0, 0, 0);
                Op(DLOP_MATERIAL, 0, 0, 0);
                u8 sun[0x5c] = {DLOP_LIGHT, 1};
                sun[4 + 8] = 1;
                memcpy(sun + 4 + 0x18, goes, sizeof goes);
                Put(sun, sizeof sun);
                for (int b = 0; b < 4; b++) {
                    const HalDLVertices c = {.op = DLOP_VERTICES, .isFloat = 1, .verts = b < 3 ? dome[b] : ground, .count = 4};
                    Put(&c, sizeof c);
                    const u32 c0 = b < 3 ? sky[b] : 0xff406070u, c1 = b < 3 ? sky[b + 1] : 0xff406070u;
                    const HalDLTri t[2] = {{.op = DLOP_TRI_G, .polyFlags = 0x12, .v = {0, 1, 2}, .rgba = {c0, c0, c1}},
                                           {.op = DLOP_TRI_G, .polyFlags = 0x12, .v = {1, 3, 2}, .rgba = {c0, c1, c1}}};
                    Put(t, sizeof t);
                }
                const HalDLRenderMode solid = {.op = DLOP_RENDER_MODE, .flags = 0};
                Put(&solid, sizeof solid);
                Op(DLOP_DEPTH, 1, 1, 0);
                Op(DLOP_LIGHTING, 1, 0, 0);
                modern_MetalMatrix(&turn);
                OpPtr(DLOP_LOAD_MATRIX, &turn);
                const HalDLVertices c = {.op = DLOP_VERTICES, .isFloat = 1, .verts = v, .count = (u32)total};
                Put(&c, sizeof c);
                s_lights = 1;
                for (int i = 0, at = 0; i < batches; at += batch[i++][2]) {
                    Op(DLOP_CULL, (u8)batch[i][1], 0, 0);
                    if (batch[i][0] >= 0) {
                        Texture((u16)(10 + batch[i][0]), 2, 0);
                    } else {
                        Op(DLOP_MATERIAL, 0, 0, 0);
                    }
                    for (int j = at; j < at + batch[i][2]; j += 3) {
                        const FileVert* q = fv + j;
                        const int lit = q->normal[0] != 0 || q->normal[1] != 0 || q->normal[2] != 0;
                        HalDLTriTex t = {.tri = {.op = batch[i][0] >= 0 ? DLOP_TRI_GT : DLOP_TRI_G, .polyFlags = lit ? 0x70 : 0x30,
                                                 .v = {(u16)j, (u16)(j + 1), (u16)(j + 2)}, .n = {(u16)j, (u16)(j + 1), (u16)(j + 2)}}};
                        for (int c1 = 0; c1 < 3; c1++) {
                            memcpy(&t.tri.rgba[c1], q[c1].rgba, 4);
                            memcpy(t.uv[c1], q[c1].uv, 8);
                        }
                        Put(&t, batch[i][0] >= 0 ? sizeof t : sizeof t.tri);
                    }
                }
                Op(DLOP_LIGHTING, 0, 0, 0);
                Show();
                s_lights = 0;
                modern_RtNoteCamera(NULL);
                Lock(0);
                for (int i = 0; i < W * H; i++) {
                    const u16 q = *(u16*)((u8*)s_fb.pixels + (i / W + TOP) * s_fb.pitch + i % W * 2);
                    u8* p = sheet + (((size_t)k * H + i / W) * W * SIDES * 2 + (side * 2 + on) * W + i % W) * 3;
                    p[0] = (u8)((q >> 11) * 255 / 31), p[1] = (u8)((q >> 5 & 63) * 255 / 63), p[2] = (u8)((q & 31) * 255 / 31);
                }
                modern_UnlockFrameBuffer();
            }
        }
        for (int i = 0; i < textures; i++)
            modern_TexFree(g_halMaterials[10 + i].texture);
        printf("%s: %d vertices\n", files[k], total);
    }
    FILE* o = fopen(out, "wb");
    if (o) {
        fprintf(o, "P6 %d %d 255\n", W * SIDES * 2, H * count);
        fwrite(sheet, 3, (size_t)W * SIDES * 2 * H * count, o);
        fclose(o);
    }
    free(sheet);
}

// modern_driver <api> page <file>: the video page (video_P.slb) with our options, to the file's name + ".out".
static int Page(const char* path)
{
    FILE* f = fopen(path, "rb");
    static char text[0x80000];
    const size_t size = f ? fread(text, 1, sizeof text, f) : 0;
    char* out = modern_EditVideoPage(text, (u32)size);
    char name[MAX_PATH];
    snprintf(name, sizeof name, "%s.out", path);
    FILE* o = out ? fopen(name, "wb") : NULL;
    printf("page: %s\n", out ? "edited" : "NOT edited");
    if (o) {
        fputs(out, o);
        fclose(o);
    }
    return !out;
}

// modern_driver <api> bench: the GPU's time for a picture of 3840 x 2160 with 8x antialiasing, a floor with 400 boxes
// (4800 triangles) on it, by the kind of lighting.
static void Bench(void)
{
    static HalMatrix identity = {.m = {1, 0, 0, 0, 1, 0, 0, 0, 1}};
    static HalMatrix44 lens = {.m = {1, 0, 0, 0, 0, 1.6f, 0, 0, 0, 0, 1 / 200.0f, -0.1f / 200.0f, 0, 0, 1, 0}};
    static f32 ground[2][3][3] = {{{-150, -4, 1}, {150, -4, 1}, {-150, -4, 150}}, {{150, -4, 1}, {150, -4, 150}, {-150, -4, 150}}};
    static f32 box[400][12][3][3];
    static const u8 face[12][3] = {{0, 1, 2}, {1, 3, 2}, {4, 6, 5}, {5, 6, 7}, {0, 4, 1}, {1, 4, 5},
                                   {2, 3, 6}, {3, 7, 6}, {0, 2, 4}, {2, 6, 4}, {1, 5, 3}, {3, 5, 7}};
    for (int b = 0; b < 400; b++)
        for (int t = 0; t < 12; t++)
            for (int c = 0; c < 3; c++) {
                const int k = face[t][c];
                box[b][t][c][0] = (f32)(b % 20 - 10) * 4.0f + (k & 1 ? 1.2f : 0.0f);
                box[b][t][c][1] = -4.0f + (k & 2 ? 0.8f + (f32)(b * 7 % 5) * 0.4f : 0.0f);
                box[b][t][c][2] = 5.0f + (f32)(b / 20) * 4.0f + (k & 4 ? 1.2f : 0.0f);
            }
    g_modernOptions.samples = 8;
    s_wantW = 3840, s_wantH = 2160;
    modern_ShellResize();
    static const struct { u8 mode; const char* name; } modes[3] = {
        {MODERN_LIGHT_PIXEL, "per pixel"}, {MODERN_LIGHT_DYNAMIC, "dynamic"}, {MODERN_LIGHT_RAYTRACED, "ray traced"}};
    for (int m = 0; m < 3; m++) {
        g_modernOptions.lighting = modes[m].mode;
        double sum = 0;
        for (int frame = 0; frame < 90; frame++) {
            Begin(0, 1);
            OpPtr(DLOP_PROJECTION, &lens);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            const HalDLRenderMode mode = {.op = DLOP_RENDER_MODE, .flags = 0};
            Put(&mode, sizeof mode);
            Op(DLOP_DEPTH, 1, 1, 0);
            u8 sun[0x5c] = {DLOP_LIGHT, 1};
            sun[4 + 8] = 1;
            const f32 dir[3] = {1, 0.7f, 0.5f};
            for (int k = 0; k < 3; k++)
                ((f32*)(sun + 4 + 0x18))[k] = k == 1 ? -dir[k] : dir[k];
            Put(sun, sizeof sun);
            Op(DLOP_MATERIAL, 0, 0, 0);
            TriangleAt(ground[0], 0xffffffffu);
            TriangleAt(ground[1], 0xffffffffu);
            for (int b = 0; b < 400; b++) {
                OpPtr(DLOP_LOAD_MATRIX, &identity);
                for (int t = 0; t < 12; t++)
                    TriangleAt(box[b][t], 0xffb0b0b0u);
            }
            Show();
            if (frame >= 30)
                sum += modern_gpuMs;
        }
        printf("%s: %s %.2f ms\n", s_api, modes[m].name, sum / 60);
        if (getenv("BENCH_PICTURES")) {   // <the name in it><mode>.ppm
            char path[MAX_PATH];
            snprintf(path, sizeof path, "%s%d.ppm", getenv("BENCH_PICTURES"), m);
            FILE* f = fopen(path, "wb");
            Lock(0);
            if (f)
                fprintf(f, "P6 %d %d 255\n", W, H);
            for (int i = 0; f && i < W * H; i++) {
                const u16 q = *(u16*)((u8*)s_fb.pixels + (i / W + TOP) * s_fb.pitch + i % W * 2);
                const u8 rgb[3] = {(u8)((q >> 11) * 255 / 31), (u8)((q >> 5 & 63) * 255 / 63), (u8)((q & 31) * 255 / 31)};
                fwrite(rgb, 1, 3, f);
            }
            if (f)
                fclose(f);
            modern_UnlockFrameBuffer();
        }
    }
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2)
        return 2;
    s_api = argv[1];
    WNDCLASSA wc = {.lpfnWndProc = DefWindowProcA, .hInstance = GetModuleHandleA(NULL), .lpszClassName = "test"};
    RegisterClassA(&wc);
    g_hMainWnd = CreateWindowA("test", "", WS_POPUP, 0, 0, W, H + TOP + BOTTOM, NULL, NULL, wc.hInstance, NULL);
    RE_GLOBAL(0x007907e0, s16) = W;
    RE_GLOBAL(0x007907e2, s16) = H;
    RE_GLOBAL(0x007907e4, s16) = TOP;
    RE_GLOBAL(0x007907e6, s16) = H + TOP + BOTTOM;

    static VideoDeviceList list;
    modern_EnumerateDevices(&list);
    const int n = modern_SelectByName(&list, s_api);
    if (n < 0 || !modern_Init(W, H, 16, TOP, BOTTOM, 0, list.ddrawDevice[n]))
        return 1;
    modern_TexInit();
    if (argc > 4 && strcmp(argv[2], "models") == 0) {
        Models(argv[3], argv + 4, argc - 4);
        modern_TexFreeAll();
        modern_Shutdown();
        return 0;
    }
    if (argc > 3 && strcmp(argv[2], "page") == 0) {
        const int bad = Page(argv[3]);
        modern_Shutdown();
        return bad;
    }
    if (argc > 2 && strcmp(argv[2], "bench") == 0) {
        Bench();
        Balls(1);
        modern_TexFreeAll();
        modern_Shutdown();
        return 0;
    }

    // 2 x 2 blocks in 16 x 16: red, green / blue, white; and the same with a palette
    static u8 rgb[16 * 16 * 3], idx[16 * 16], pal[0x300] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255};
    for (int i = 0; i < 256; i++) {
        idx[i] = (u8)((i & 8) >> 3 | (i & 128) >> 6);
        memcpy(rgb + i * 3, pal + idx[i] * 3, 3);
    }
    u8* mips[8] = {rgb};
    g_halMaterials[1].texture = modern_TexCreate(0xffff, mips, NULL, 16, 16, HALTEX_RGBA32 | HALTEXF_SINGLELEVEL, 1, 0, NULL);
    mips[0] = idx;
    g_halMaterials[2].texture = modern_TexCreate(0xffff, mips, pal, 16, 16, HALTEX_CI8 | HALTEXF_SINGLELEVEL, 1, 0, NULL);
    static const u8 keyRgb[4] = {0, 255, 0, 0};
    u32 key;
    memcpy(&key, keyRgb, 4);
    mips[0] = rgb;
    g_halMaterials[3].texture = modern_TexCreate(0xffff, mips, NULL, 16, 16,
                                                 HALTEX_RGBA32 | HALTEXF_SINGLELEVEL | HALTEXF_COLOURKEY, 1, 0, &key);

    static const f32 near_[3][3] = {{-1, 0, 0.2f}, {0, 0, 0.2f}, {-1, -1, 0.2f}};     // left, above the middle
    static const f32 far_[3][3] = {{-1, 0, 0.8f}, {1, 0, 0.8f}, {-1, -1, 0.8f}};      // behind it, and wider
    static const f32 huge[3][3] = {{0.5f, 0.5f, 0.5f}, {9, 0.5f, 0.5f}, {0.5f, 9, 0.5f}};   // clipped right and below
    static const f32 behind[3][3] = {{-0.9f, 0.2f, -1}, {-0.2f, 0.2f, 1}, {-0.2f, 0.9f, 1}};   // cut where z = 0 (x -0.55)
    for (int size = 0; size < 2; size++) {   // the second time drawn in double size
        Begin(0, 1);
        Op(DLOP_MATERIAL, 0, 0, 0);
        Rect(10, 10, 20, 20, 255, 0, 0, 255);
        Op(DLOP_BLEND, 1, 0, 0);
        Rect(40, 10, 20, 20, 255, 255, 0, 128);
        Op(DLOP_BLEND, 2, 0, 0);
        Rect(70, 10, 20, 20, 255, 0, 0, 255);
        Op(DLOP_BLEND, 0, 0, 0);
        Texture(1, 0, 0);
        Rect(100, 10, 32, 32, 255, 255, 255, 255);
        Texture(1, 1, 0);
        Rect(140, 10, 32, 32, 128, 128, 128, 255);
        Texture(2, 0, 0);
        Rect(180, 10, 32, 32, 255, 255, 255, 255);
        Texture(3, 0, 0);
        Rect(220, 10, 32, 32, 255, 255, 255, 255);
        Op(DLOP_MATERIAL, 0, 0, 0);
        Rect(300, 180, 200, 200, 255, 0, 255, 255);   // past the edge
        {
            const HalDLRenderMode mode = {.op = DLOP_RENDER_MODE, .flags = 0};
            Put(&mode, sizeof mode);
        }
        Triangle(near_, 0, 0xff00ff00u);
        Triangle(far_, 1, 0xff0000ffu);
        Triangle(huge, 2, 0xffffffffu);
        Triangle(behind, 3, 0xff00ffffu);
        Show();
        Lock(0);
        Pixel("clear", 280, 5, 0, 0, 255);
        Pixel("border", 5, -5, 0, 0, 0);
        Pixel("border", 5, H + 5, 0, 0, 0);
        Pixel("rectangle", 11, 11, 255, 0, 0);
        Pixel("rectangle", 28, 28, 255, 0, 0);
        Pixel("outside", 95, 12, 0, 0, 255);
        Pixel("transparent", 50, 20, 128, 128, 127);
        Pixel("additive", 80, 20, 255, 0, 255);
        Pixel("texture 0", 104, 14, 255, 0, 0);
        Pixel("texture 1", 128, 14, 0, 255, 0);
        Pixel("texture 2", 104, 38, 0, 0, 255);
        Pixel("texture 3", 128, 38, 255, 255, 255);
        Pixel("modulated", 168, 38, 128, 128, 128);
        Pixel("palette 1", 208, 14, 0, 255, 0);
        Pixel("palette 2", 184, 38, 0, 0, 255);
        Pixel("keyed 0", 224, 14, 255, 0, 0);
        Pixel("keyed 1", 248, 14, 0, 0, 255);
        Pixel("edge", 310, 190, 255, 0, 255);
        Pixel("near triangle", 20, 90, 0, 255, 0);
        Pixel("far triangle", 200, 95, 255, 0, 0);
        Pixel("clipped triangle", 318, 160, 255, 255, 255);
        Pixel("clipped triangle", 245, 198, 255, 255, 255);
        Pixel("behind the near plane", 40, 125, 0, 0, 255);
        Pixel("in front of it", 112, 125, 255, 255, 0);
        modern_UnlockFrameBuffer();
        if (!size) {
            s_wantW = W * 2;
            s_wantH = (H + TOP + BOTTOM) * 2;
            modern_ShellResize();
            Lock(0);
            Pixel("kept picture", 20, 20, 255, 0, 0);
            modern_UnlockFrameBuffer();
        }
    }

    // a rotated palette shows in the next frame; fog
    modern_TexRotatePalette(g_halMaterials[2].texture, 0, 4, 1);
    modern_SetFogColor(0, 255, 0);
    modern_SetFogRange(2, 32);
    Begin(1, 1);
    Texture(2, 0, 0);
    Rect(180, 10, 32, 32, 255, 255, 255, 255);
    Op(DLOP_END, 0, 0, 0);
    modern_RenderFrame(s_block.data);
    Lock(1);                                          // the back picture, before it is shown
    Pixel("back, fogged", 190, 20, 0, 255, 0);
    modern_UnlockFrameBuffer();
    modern_Flip();

    // fog at a real depth, worked out by the GPU: halfway from its start to its end, half the fog colour
    g_modernOptions.fog = MODERN_FOG_ORIGINAL;       // whatever this PC has saved
    modern_SetFogRange(1, 0.32f);                    // view z 1..101, which is z 0..1
    Begin(1, 1);
    {
        const HalDLRenderMode mode = {.op = DLOP_RENDER_MODE, .flags = 4};
        Put(&mode, sizeof mode);
    }
    Op(DLOP_MATERIAL, 0, 0, 0);
    static const f32 mid[3][3] = {{-1, -1, 0.5f}, {1, -1, 0.5f}, {-1, 1, 0.5f}};
    Triangle(mid, 0, 0xff0000ffu);
    Show();
    Lock(0);
    Pixel("fogged by depth", 40, 40, 127, 128, 0);
    modern_UnlockFrameBuffer();
    // lighting on the GPU, per vertex and per pixel: white times (0.25 + 0.5)
    for (u8 mode = MODERN_LIGHT_VERTEX; mode <= MODERN_LIGHT_PIXEL; mode++) {
        g_modernOptions.lighting = mode;
        s_lights = 1;
        Begin(0, 1);
        {
            const HalDLRenderMode m = {.op = DLOP_RENDER_MODE, .flags = 0};
            Put(&m, sizeof m);
        }
        Op(DLOP_MATERIAL, 0, 0, 0);
        Op(DLOP_LIGHTING, 1, 0, 0);
        memcpy(s_litVerts, mid, sizeof mid);
        const HalDLVertices c = {.op = DLOP_VERTICES, .isFloat = 1, .verts = s_litVerts, .count = 3};
        Put(&c, sizeof c);
        const HalDLTri t = {.op = DLOP_TRI_G, .polyFlags = 0x40 | 0x10, .v = {0, 1, 2}, .n = {0, 0, 0},
                            .rgba = {0xffffffffu, 0xffffffffu, 0xffffffffu}};
        Put(&t, sizeof t);
        Show();
        Lock(0);
        Pixel(mode == MODERN_LIGHT_VERTEX ? "lit per vertex" : "lit per pixel", 40, 40, 191, 191, 191);
        modern_UnlockFrameBuffer();
        s_lights = 0;
    }
    // sun shadows, ray traced and from the shadow map: a square at z 0.1 shades a white wall at z 0.9, the sun behind it and to the left. The sun is
    // given level, and raised to 20 degrees (ShadowSunWorld): 0.412 on the way to the wall, which the square lies lower.
    const char* const api = s_api;
    for (int dynamic = 0; dynamic < 2; dynamic++) {
        static char name[32];
        snprintf(name, sizeof name, "%s %s", api, dynamic ? "dynamic" : "ray traced");
        s_api = name;
        g_modernOptions.lighting = dynamic ? MODERN_LIGHT_DYNAMIC : MODERN_LIGHT_RAYTRACED;
        static HalMatrix identity = {.m = {1, 0, 0, 0, 1, 0, 0, 0, 1}};
        Begin(0, 1);
        OpPtr(DLOP_LOAD_MATRIX, &identity);
        const HalDLRenderMode m = {.op = DLOP_RENDER_MODE, .flags = 0};
        Put(&m, sizeof m);
        u8 sun[0x5c] = {DLOP_LIGHT, 1};
        sun[4 + 8] = 1;                                // directional, its light going along +x and +z
        const f32 dir[3] = {1, 0, 1};
        memcpy(sun + 4 + 0x18, dir, sizeof dir);
        Put(sun, sizeof sun);
        Op(DLOP_MATERIAL, 0, 0, 0);
        static const f32 wall[2][3][3] = {{{-1, -1, 0.9f}, {1, -1, 0.9f}, {-1, 1, 0.9f}}, {{1, -1, 0.9f}, {1, 1, 0.9f}, {-1, 1, 0.9f}}};
        static const f32 square[2][3][3] = {{{0, -0.712f, 0.1f}, {0.3f, -0.712f, 0.1f}, {0, -0.112f, 0.1f}},
                                            {{0.3f, -0.712f, 0.1f}, {0.3f, -0.112f, 0.1f}, {0, -0.112f, 0.1f}}};
        Triangle(wall[0], 0, 0xffffffffu);
        Triangle(wall[1], 1, 0xffffffffu);
        OpPtr(DLOP_LOAD_MATRIX, &identity);            // another object
        Triangle(square[0], 2, 0xffff0000u);
        Triangle(square[1], 3, 0xffff0000u);
        Show();
        Lock(0);
        Pixel("in the sun", 80, 100, 255, 255, 255);
        Pixel("in the shadow", 304, 100, 102, 102, 102);   // 0.8 to the right of the square: as dark as the 60% at most
        {   // the shadow begins at 288; blurred, it fades in over pixels: between the light and the shadow
            const u16 q = *(u16*)((u8*)s_fb.pixels + (100 + TOP) * s_fb.pitch + 288 * 2);
            const int r = (q >> 11) * 255 / 31;
            s_checks++;
            if (r < 115 || r > 242) {
                printf("%s: blurred edge at 288,100 is %d, not between the shadow and the light\n", s_api, r);
                s_bad++;
            }
        }
        modern_UnlockFrameBuffer();

        // painted darker than the shadow already (0x30, under the shadow's 0.45 of the mean brightness 0.5): the same in it
        {
            Begin(0, 1);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            Put(&m, sizeof m);
            Put(sun, sizeof sun);
            Op(DLOP_MATERIAL, 0, 0, 0);
            Triangle(wall[0], 0, 0xff303030u);
            Triangle(wall[1], 1, 0xff303030u);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            Triangle(square[0], 2, 0xffff0000u);
            Triangle(square[1], 3, 0xffff0000u);
            Show();
            Lock(0);
            Pixel("painted dark, in the shadow no darker", 304, 100, 0x30, 0x30, 0x30);
            modern_UnlockFrameBuffer();
        }

        // turned from the sun (its light going along +x and -z, toward the camera): in a shadow of its own, as dark
        {
            u8 back[sizeof sun];
            memcpy(back, sun, sizeof sun);
            const f32 against[3] = {1, 0, -1};
            memcpy(back + 4 + 0x18, against, sizeof against);
            Begin(0, 1);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            Put(&m, sizeof m);
            Put(back, sizeof back);
            Op(DLOP_MATERIAL, 0, 0, 0);
            Triangle(wall[0], 0, 0xffffffffu);
            Triangle(wall[1], 1, 0xffffffffu);
            Show();
            Lock(0);
            Pixel("turned from the sun, as dark as a shadow", 80, 100, 102, 102, 102);
            modern_UnlockFrameBuffer();
        }

        // ambient occlusion in screen space: a floor meets the wall (along y 70 on the screen); with SSAO, HBAO or GTAO
        // the corner is darker, the wall far from it not, and without AO neither is
        int without = 0;
        for (int ao = 0; ao < MODERN_AOS; ao++) {
            static const char* const names[MODERN_AOS] = {"", "SSAO in the corner", "HBAO in the corner",
                                                          "GTAO in the corner"};
            g_modernOptions.ao = (u8)ao;
            // It needs a lens (the game's, Mtx44_Perspective: w = m[14] z): the wall at z 0.9 is where it was, the floor
            // goes from row 10 to the corner at row 70.
            static HalMatrix44 lens = {.m = {0.9f, 0, 0, 0, 0, 0.9f, 0, 0, 0, 0, 1 / 100.9f, -0.1f / 100.9f, 0, 0, 1, 0}};
            Begin(0, 1);
            OpPtr(DLOP_PROJECTION, &lens);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            Put(&m, sizeof m);
            Put(sun, sizeof sun);
            Op(DLOP_MATERIAL, 0, 0, 0);
            Triangle(wall[0], 0, 0xffffffffu);
            Triangle(wall[1], 1, 0xffffffffu);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            static const f32 floor_[2][3][3] = {{{-1, -0.3f, 0.3f}, {-1, -0.3f, 0.9f}, {1, -0.3f, 0.3f}},
                                                {{1, -0.3f, 0.3f}, {-1, -0.3f, 0.9f}, {1, -0.3f, 0.9f}}};
            Triangle(floor_[0], 2, 0xffffffffu);
            Triangle(floor_[1], 3, 0xffffffffu);
            Show();
            Lock(0);
            if (ao)
                Darker(names[ao], 120, 71, without);
            else
                without = Green(120, 71);
            Pixel("no ambient occlusion far from it", 120, 180, 255, 255, 255);
            modern_UnlockFrameBuffer();
        }
        g_modernOptions.ao = MODERN_AO_OFF;

        // no shadow of an object on itself; culled, a model's polygon casts from both sides: the square as wound is
        // clockwise on the screen, not drawn with CULL_CW; turned around it is
        static const f32 turned[2][3][3] = {{{0, -0.712f, 0.1f}, {0, -0.112f, 0.1f}, {0.3f, -0.712f, 0.1f}},
                                            {{0.3f, -0.712f, 0.1f}, {0, -0.112f, 0.1f}, {0.3f, -0.112f, 0.1f}}};
        for (int c = 0; c < 3; c++) {
            Begin(0, 1);
            OpPtr(DLOP_LOAD_MATRIX, &identity);
            Put(&m, sizeof m);
            Put(sun, sizeof sun);
            Op(DLOP_MATERIAL, 0, 0, 0);
            Triangle(wall[0], 0, 0xffffffffu);
            Triangle(wall[1], 1, 0xffffffffu);
            if (c > 0) {
                OpPtr(DLOP_LOAD_MATRIX, &identity);
                Op(DLOP_CULL, 1, 0, 0);
            }
            const f32 (*sq)[3][3] = c == 2 ? turned : square;
            Triangle(sq[0], 2, 0xffff0000u);
            Triangle(sq[1], 3, 0xffff0000u);
            Show();
            Lock(0);
            static const char* const what[3] = {"not shadowed by itself", "culled, cast from its front", "culled, cast from its back, too"};
            const int v = c ? 102 : 255;
            Pixel(what[c], 304, 100, v, v, v);
            modern_UnlockFrameBuffer();
        }

        // the square and the wall in views of their own: shadowed through one camera, not through two. The camera is
        // turned a quarter about y, and the sun given in the world: (-1, 0, 1) there is (1, 0, 1) in view space.
        u8 worldSun[sizeof sun];
        memcpy(worldSun, sun, sizeof sun);
        const f32 world[3] = {-1, 0, 1};
        memcpy(worldSun + 4 + 0x18, world, sizeof world);
        for (int cameras = 1; cameras <= 2; cameras++) {
            static HalMatrix camera[2] = {{.m = {0, 0, 1, 0, 1, 0, -1, 0, 0}}, {.m = {1, 0, 0, 0, 1, 0, 0, 0, 1}, .t = {5, 0, 0}}};
            s_p = s_block.data;
            for (int v = 0; v < 2; v++) {
                modern_RtNoteCamera(&camera[cameras == 2 ? v : 0]);
                View(0, 1);
                OpPtr(DLOP_LOAD_MATRIX, &identity);
                Put(&m, sizeof m);
                Put(worldSun, sizeof worldSun);
                Op(DLOP_MATERIAL, 0, 0, 0);
                if (v == 0) {
                    Triangle(square[0], 2, 0xffff0000u);
                    Triangle(square[1], 3, 0xffff0000u);
                } else {
                    Triangle(wall[0], 0, 0xffffffffu);
                    Triangle(wall[1], 1, 0xffffffffu);
                }
            }
            Show();
            modern_RtNoteCamera(NULL);
            Lock(0);
            Pixel(cameras == 1 ? "shadowed from another view" : "not from another camera's", 304, 100,
                  cameras == 1 ? 102 : 255, cameras == 1 ? 102 : 255, cameras == 1 ? 102 : 255);
            modern_UnlockFrameBuffer();
        }
    }
    s_api = api;
    g_modernOptions.lighting = MODERN_LIGHT_ORIGINAL;
    Begin(0, 1);                                     // only the clear again, for the shell's test
    Show();

    // the shell's pixels stay when the next lock reads them back
    Lock(0);
    for (int y = 0; y < 50; y++)
        for (int x = 0; x < W; x++)
            ((u16*)((u8*)s_fb.pixels + y * s_fb.pitch))[x] = 0xf81f;
    modern_UnlockFrameBuffer();
    modern_Flip();
    modern_Flip();
    Lock(0);
    Pixel("shell", 100, 10, 255, 0, 255);
    Pixel("below", 100, 40, 0, 0, 255);
    modern_UnlockFrameBuffer();

    GroundShadows();
    Balls(0);

    // antialiasing: pixels between the two colours along a slanted edge, none without it
    static const f32 slant[3][3] = {{-1, -0.9f, 0.5f}, {1, 0.8f, 0.5f}, {-1, 0.8f, 0.5f}};
    static u8 board[64 * 64 * 3];                     // one pixel black, one white: grey when made smaller
    for (int i = 0; i < 64 * 64; i++)
        memset(board + i * 3, ((i ^ i >> 6) & 1) ? 255 : 0, 3);
    mips[0] = board;
    g_halMaterials[4].texture = modern_TexCreate(0xffff, mips, NULL, 64, 64, HALTEX_RGBA32 | HALTEXF_SINGLELEVEL, 1, 0, NULL);
    s_wantW = W;
    s_wantH = H + TOP + BOTTOM;
    for (int samples = 0; samples <= 8; samples += samples ? samples : 2) {
        g_modernOptions.samples = (u8)samples;
        g_modernOptions.filter = samples == 0 ? MODERN_FILTER_ORIGINAL : samples == 2 ? MODERN_FILTER_MIPMAPS
                                                                                     : MODERN_FILTER_ANISOTROPIC;
        modern_ShellResize();
        s_checks++;
        if (modern_OptionsPending()) {
            printf("%s: antialiasing %d not taken\n", s_api, samples);
            s_bad++;
        }
        Begin(0, 0);
        Op(DLOP_MATERIAL, 0, 0, 0);
        Triangle(slant, 0, 0xff0000ffu);
        Texture(4, 0, 0);
        Rect(200, 150, 8, 8, 255, 255, 255, 255);
        Show();
        Lock(0);
        int between = 0;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < 190; x++) {
                const int r = *(u16*)((u8*)s_fb.pixels + (y + TOP) * s_fb.pitch + x * 2) >> 11;
                between += r > 3 && r < 28;
            }
        s_checks++;
        if (modern_Antialiasing() ? between < 50 : between != 0) {
            printf("%s: antialiasing %d (%d) has %d mixed pixels\n", s_api, samples, modern_Antialiasing(), between);
            s_bad++;
        }
        if (samples)
            Pixel("mipmap", 204, 154, 128, 128, 128);
        modern_UnlockFrameBuffer();
    }

    modern_TexFreeAll();
    modern_Shutdown();
    printf("%s: %d of %d right\n", s_api, s_checks - s_bad, s_checks);
    return s_bad != 0;
}
