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
//
// Lighting "ray traced" also gives sun shadows (modern_rt.c): the solid polygons go into a hierarchy in view space, and
// their pixels send a ray toward the sun, the first directional light. Views one after the other with the same lens and
// sun share a hierarchy, being one camera: a mission draws its sky, world, cockpit ... as views of their own.
#ifdef RE_MODERN_RENDERER
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <bgfx/c99/bgfx.h>
#include "bgfx_glue/modern.h"
#include "dx_glue/menu_scale.h"
#include "world/world_map.h"
#include "vr/vr.h"

RE_VAR(0x0072B564, f32 *, g_hmapBufB);
RE_VAR(0x0072B56C, f32 *, g_hmapBufC);

void hal_TimerStartRender(void);
void hal_TimerStopRender(void);
void __fastcall hal_Mtx44MulMtx(HalMatrix44* proj, HalMatrix* m, HalMatrix44* out);
void light_InitPool(void);
void light_FreeObjectLights(void);
void light_Prepare(void);
void __fastcall light_SetAmbient(void* ctx);
void __fastcall light_SetMatrix(HalMatrix* m);
void __fastcall light_Add(HalLight* src, u8 viewLight);
void __fastcall light_SetVertexArrays(void* verts, u32 numVerts, u8 vertsFloat, void* normals, u32 numNormals,
                                      u8 normalsFloat);
void __fastcall light_ShadeVertices(f32* out, const u16* vtx, const void* rgba, const u16* nrm, u32 polyFlags);
void __fastcall hmap_BuildGrid(const s8* heights, const u8* colors, const u8* lod, const f32* scale, u32 colorShift,
                               u32 size);
s32 __cdecl hmap_GenerateGrid(s16 size, f32 sx, f32 sy, f32 sz);
f32 __cdecl World_GetHeight(f32 x, f32 z, void* cache, void* out);   // world/world.c: the ground's height there
#define g_TileMap        world_hmap.tiles   // world/world.c: the level's heights
#define g_TileRecords    ((u8*)world_hmap.recs)
#define g_LevelBoxMinX   world_hmap.boxMinX
#define g_LevelBoxMinZ   world_hmap.boxMinZ
#define g_MapWidth       world_hmap.width    // map cells (2 units, 4 samples) along x
#define g_MapHeight      world_hmap.height

// The hills shadow the ground, and the sun lights it by its slope. RE_S30: neither, the models' shadows only.
#ifdef RE_SMALL
enum { GROUND_SHADOWS = 0 };
#else
enum { GROUND_SHADOWS = 1 };
#endif

enum { MAX_VERTS = 0x1000, MAX_SORT = 0x1000 };
enum { CULL_NONE = 1, CULL_CW = 2, CULL_CCW = 3 };
enum { BLEND_OFF, BLEND_ALPHA, BLEND_ADD };
enum { OUT_FAR = 1, OUT_RIGHT = 2, OUT_LEFT = 4, OUT_TOP = 8, OUT_BOTTOM = 0x10, OUT_NEAR = 0x20 };

typedef struct Vert {
    f32 x, y, z, w;           // clip space
    f32 view[3];              // view space, for ray-traced shadows, ambient occlusion and fog by distance (s_needView)
    f32 normal[3];            // terrain's, smooth, in view space (DrawHeightmap), for the sun on it
    f32 u, v;
    D3DTLVERTEX tl;           // colours stay from one use of the slot to the next, as in the original
    u8  code;                 // OUT_*
} Vert;

static Vert* s_verts;
static HalMatrix* s_modelView;            // object -> view of the vertices
static HalMatrix44* s_projection;
static HalMatrix44 s_clipMatrix;
#ifdef RE_3DS
static u8 s_far;                          // the 2D picture being drawn is aimed at something far away
#endif
u8 modern_drawingEyes;
#ifdef RE_VR
static const ModernEye* s_eye;            // VR: the eye that the frame is drawn for
static int s_viewKind;                    // VR_VIEW_*
static u8  s_reticle;                     // the 2D picture being drawn is aimed at something far away
static u8  s_objectVeiled;                // modern_Veil
static const void *s_veiled[8], *s_veiledMatrices[64];
static u32 s_veiledCount, s_veiledMatrixCount;
static u8  s_filmFog;                     // the opening: fog by the depth from the film's camera
static f32 s_rectDistance;                // where it stands, in metres; 0: not known yet
#define RETICLE_DISTANCE 100.0f

// The cockpit's polygons as the ship's camera sees them: x / z, y / z and 1 / z of the corners. The gauges, 2D pictures of
// the original that lie over the panel's screens, are put onto them.
enum { MAX_PANEL = 4096 };
static f32 s_panel[MAX_PANEL][3][3];
static u32 s_panelCount;

static f32 PanelDistance(f32 x, f32 y)
{
    f32 most = 0.0f;                      // 1 / z
    for (u32 i = 0; i < s_panelCount; i++) {
        const f32 (*c)[3] = s_panel[i];
        const f32 d = (c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[2][0] - c[0][0]) * (c[1][1] - c[0][1]);
        if (fabsf(d) < 1e-9f)
            continue;
        const f32 b = ((x - c[0][0]) * (c[2][1] - c[0][1]) - (c[2][0] - c[0][0]) * (y - c[0][1])) / d;
        const f32 a = ((c[1][0] - c[0][0]) * (y - c[0][1]) - (x - c[0][0]) * (c[1][1] - c[0][1])) / d;
        if (b < 0.0f || a < 0.0f || a + b > 1.0f)
            continue;
        most = fmaxf(most, c[0][2] + (c[1][2] - c[0][2]) * b + (c[2][2] - c[0][2]) * a);
    }
    if (most > 0.0f)
        return 1.0f / most;
    return s_panelCount ? 1.0f : vr_HudDistance();
}

// The clip matrix of an object for the eye instead of the view's own lens. The near and far distances stay.
static void EyeMatrix(const HalMatrix* m)
{
    const f32 (*e)[4] = s_viewKind == VR_VIEW_COCKPIT ? s_eye->cockpit : s_eye->world;
    const f32* p = s_projection->m;
    f32 row[3][4];
    for (int r = 0; r < 3; r++) {
        f32 a[4] = {e[r][0], e[r][1], e[r][2], e[r][3]};
        if (s_viewKind == VR_VIEW_HUD) {
            memcpy(a, s_eye->hud[r], sizeof a);
            a[2] += a[3] / vr_HudDistance();
            a[3] = 0.0f;
        }
        if (s_viewKind == VR_VIEW_ROOM)
            a[3] *= vr_RoomScale();
        for (int j = 0; j < 3; j++)
            row[r][j] = a[0] * m->m[j] + a[1] * m->m[3 + j] + a[2] * m->m[6 + j];
        row[r][3] = a[0] * m->t.x + a[1] * m->t.y + a[2] * m->t.z + a[3];
    }
    for (int j = 0; j < 4; j++) {
        s_clipMatrix.m[j] = row[0][j] * p[14];
        s_clipMatrix.m[4 + j] = row[1][j] * p[14];
        s_clipMatrix.m[8 + j] = row[2][j] * p[10] + (j == 3 ? p[11] : 0.0f);
        s_clipMatrix.m[12 + j] = row[2][j] * p[14];
    }
}
#endif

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
    f32 depthScale, depthNear;   // ModernDraw.depth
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

// Ray-traced shadows: the view's camera (its matrix, as hal_RenderView noted it, the screen rectangle and the
// projection's x and y scale) and sun, and its group (-1: none yet, -2: none). The pause screen's medallion is drawn
// through a camera of its own, with the world's lens.
enum { RT_CAMERAS = 64, RT_KEY = 12 + 6 };
static HalMatrix s_cameras[RT_CAMERAS];
static u32 s_cameraCount, s_viewOrdinal;
static f32 s_cameraSun[RT_CAMERAS][3];   // modern_RtNoteSun: the way its light goes, in the world
static u8 s_cameraHasSun[RT_CAMERAS];
static f32 s_cameraReach[RT_CAMERAS], s_nextReach, s_viewReach;
static f32 s_cameraDark[RT_CAMERAS], s_nextDark, s_viewDark;
static f32 s_nextSun[3];
// modern_RtNoCast: models that cast no shadows this frame, and the matrices their parts are drawn with (hal_DrawNodeList)
#define RT_NO_CAST 64
#define RT_NO_CAST_MATRICES 256
static const void* s_noCastObjects[RT_NO_CAST];
static const void* s_noCastMatrices[RT_NO_CAST_MATRICES];
static u32 s_noCastObjectCount, s_noCastMatrixCount;
static u8 s_objectNoCast;   // the matrix loaded is one of them
// modern_NotePackage, modern_MetalMatrix. The matrices lie side by side in a pool: each has a place of its own here.
enum { METAL_PACKAGES = 64, METAL_MATRICES = 8192 };
static struct { uintptr_t from, to; } s_metalPackages[METAL_PACKAGES];
static const void* s_metalMatrices[METAL_MATRICES];
static u8 s_anyMetal, s_objectMetal;      // s_objectMetal: the matrix loaded is one of them
static u8 s_haveNextSun;
static u8  s_viewHasCamera, s_noCast;   // s_noCast: the polygons drawn cast no shadow (terrain's skirts)
static u8  s_terrain;                   // the polygons drawn are terrain (a heightmap): painted with its own shading
static u32 s_object;                    // counts the matrices loaded: the object of the polygons, for the shadows
static double s_terrainSum;               // the brightness of the terrain drawn this frame, summed over its corners
static u32 s_terrainCount;
static f32 s_terrainLum = -1.0f;        // its mean, kept over frames (modern_rt.c's ModernRt.terrainLum); < 0 none yet
static f32* s_heights;                  // the level's heights (ModernRt.heights), and what they were made from
static u32 s_heightW, s_heightH, s_heightVersion;
static const void* s_heightMap;
static u32 s_heightHash;                // of the tile map they were made from: a new level may reuse its memory
static u8 s_heightsFrame;               // RtHeights has run this frame
static f32 s_heightMinX, s_heightMinZ;
static ModernShade s_shade;             // the shadows of the heights (modern_shade.c), and the heights' version they are of
static u32 s_shadeOf;
static f32 s_shadeSun[3];               // the last frame's sun
static f32 s_groupCamera[MODERN_RT_GROUPS][12];   // world -> view of each group (s_viewLens), and if known
static u8  s_groupHasCamera[MODERN_RT_GROUPS], s_groupTerrain[MODERN_RT_GROUPS];

// The editor changed the terrain: the heights are made again at the next frame's terrain.
void modern_RtHeightsChanged(void)
{
    s_heightMap = NULL;
}

// The heights of the level being played, at its 0.5 unit samples, made again when the level changes. Only from the
// first terrain of a frame (DrawHeightmap): before a level is loaded, or while it is, its tables are not to be read.
static void RtHeights(void)
{
    const u16* map = g_TileMap;
    const u32 w = (u32)g_MapWidth * 4 + 1, h = (u32)g_MapHeight * 4 + 1;
    if (!map || !g_TileRecords || w < 2 || h < 2 || w > 4096 || h > 4096) {
        s_heightMap = NULL;
        return;
    }
    u32 hash = 2166136261u ^ (u32)(uintptr_t)g_TileRecords;
    for (u32 i = 0, cells = (u32)g_MapWidth * g_MapHeight; i < cells; i++)
        hash = (hash ^ map[i]) * 16777619u;
    if (map == s_heightMap && hash == s_heightHash && w == s_heightW && h == s_heightH &&
        g_LevelBoxMinX == s_heightMinX && g_LevelBoxMinZ == s_heightMinZ)
        return;
    s_heightHash = hash;
    f32* hs = realloc(s_heights, (size_t)w * h * sizeof *hs);
    if (!hs) {
        s_heightMap = NULL;
        return;
    }
    s_heights = hs;
    s_heightMap = map;
    s_heightW = w;
    s_heightH = h;
    s_heightMinX = g_LevelBoxMinX;
    s_heightMinZ = g_LevelBoxMinZ;
    const f32 maxX = s_heightMinX + (f32)(w - 1) * 0.5f - 0.001f, maxZ = s_heightMinZ + (f32)(h - 1) * 0.5f - 0.001f;
    for (u32 j = 0; j < h; j++) {
        f32 z = s_heightMinZ + (f32)j * 0.5f;
        if (z > maxZ)
            z = maxZ;
        for (u32 i = 0; i < w; i++) {
            f32 x = s_heightMinX + (f32)i * 0.5f;
            if (x > maxX)
                x = maxX;
            hs[j * w + i] = World_GetHeight(x, z, NULL, NULL);
        }
    }
    s_heightVersion++;
}
static u8  s_rtView;
// The polygons carry their places in view space (ModernVert.view): for ray-traced shadows, ambient occlusion in screen
// space (the distance in the second picture, game_fs.sh) and fog by the distance from the eye. Options of the frame.
static u8  s_needView, s_frameAo, s_frameFog;
static f32 s_lens[4];                     // ModernRt.lens
static u32 s_lensArea;                    // of the view it is of
#ifdef RE_SMALL
static f32 s_sunLens[3];                  // ModernRt.sunLens
#endif
static s32 s_viewGroup, s_lastGroup;
static f32 s_viewLens[RT_KEY], s_lastLens[RT_KEY];   // camera, screen, x and y scale
static u8  s_viewHasSun, s_lastHasSun;
static f32 s_viewSun[3], s_lastSun[3];

// The way a level's sun light goes through the world (y is down, sky.c), as its shadows take it. The maps' suns were set
// for the game's own lighting, which casts no shadows from them: lv_6's light goes up from under the ground (everything
// was in shadow) and lv_f's lies 0.6 degrees over the horizon (a canyon was in shadow from wall to wall). For the shadows
// the sun is kept 20 degrees or more above the horizon, from the same compass direction.
static void ShadowSunWorld(const f32 going[3], f32 out[3])
{
    const f32 minUp = 0.342f;   // sin 20 degrees
    const f32 len = sqrtf(going[0] * going[0] + going[1] * going[1] + going[2] * going[2]);
    if (len <= 0.0f) {
        memcpy(out, going, 3 * sizeof *out);
        return;
    }
    f32 x = going[0] / len, down = going[1] / len, z = going[2] / len;   // down > 0: the light comes from above
    if (down < 0.0f)
        down = -down;
    if (down < minUp) {
        const f32 flat = sqrtf(x * x + z * z);
        const f32 k = flat > 0.0f ? sqrtf(1.0f - minUp * minUp) / flat : 0.0f;
        x *= k, z *= k;
        down = flat > 0.0f ? minUp : 1.0f;
    }
    out[0] = x * len, out[1] = down * len, out[2] = z * len;
}

// The group of the view's polygons: the last one if the view looks through the same camera, else a new one.
static s32 RtGroup(void)
{
    if (s_viewGroup != -1)
        return s_viewGroup;
    const int same = s_lastGroup >= 0 && !memcmp(s_viewLens, s_lastLens, sizeof s_viewLens) &&
                     (!s_viewHasSun || !s_lastHasSun ||
                      s_viewSun[0] * s_lastSun[0] + s_viewSun[1] * s_lastSun[1] + s_viewSun[2] * s_lastSun[2] > 0.999f);
    s_viewGroup = same ? s_lastGroup : modern_RtGroup();
    if (s_viewGroup < 0) {
        s_viewGroup = -2;
        return -2;
    }
    if (!same) {
        memcpy(s_groupCamera[s_viewGroup], s_viewLens, sizeof s_groupCamera[0]);
        s_groupHasCamera[s_viewGroup] = s_viewHasCamera;
        s_groupTerrain[s_viewGroup] = 0;
    }
    s_lastGroup = s_viewGroup;
    memcpy(s_lastLens, s_viewLens, sizeof s_lastLens);
    if (s_viewHasSun && !modern_RtHasSun(s_viewGroup)) {
        modern_RtSetSun(s_viewGroup, s_viewSun);
        modern_RtSetReach(s_viewGroup, s_viewReach, s_viewDark);
    }
    if (s_viewHasSun) {
        memcpy(s_lastSun, s_viewSun, sizeof s_lastSun);
        s_lastHasSun = 1;
    }
    return s_viewGroup;
}

static void LightsChanged(void) { s_lightVersion++; }

// ---- reflections (ModernOptions.reflections) ----

static u8  s_shine;                       // for this frame
static u8  s_skyOpen;                     // nothing solid is drawn yet: what is at a fixed depth is the sky
static f32 s_skySum[5][4];                // the frame's: ground, then the sky by height; [3] how many
static f32 s_surround[5][3];              // their slow means
static u8  s_surroundKnown[5];

// The inverse of the 3 x 3 in rows m; 0 if it has none.
static int Invert3(const f32* m, f32 out[9])
{
    const f32 co[9] = {m[4] * m[8] - m[5] * m[7], m[2] * m[7] - m[1] * m[8], m[1] * m[5] - m[2] * m[4],
                       m[5] * m[6] - m[3] * m[8], m[0] * m[8] - m[2] * m[6], m[2] * m[3] - m[0] * m[5],
                       m[3] * m[7] - m[4] * m[6], m[1] * m[6] - m[0] * m[7], m[0] * m[4] - m[1] * m[3]};
    const f32 det = m[0] * co[0] + m[1] * co[3] + m[2] * co[6];
    if (!(fabsf(det) > 1e-18f))
        return 0;
    for (int k = 0; k < 9; k++)
        out[k] = co[k] / det;
    return 1;
}

// The last texels of a row of lights: the turn from the object's space to the world in rows, each with a coordinate of the
// eye in the object's space. The second texel's y says that they are there.
static void PackEye(f32* row)
{
    static const f32 same[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    f32 inv[9], cam[9];
    if (!s_shine || !s_modelView || !Invert3(s_modelView->m, inv))
        return;
    if (!s_viewHasCamera || !Invert3(s_viewLens, cam))
        memcpy(cam, same, sizeof cam);
    const f32 *m = s_modelView->m, t[3] = {s_modelView->t.x, s_modelView->t.y, s_modelView->t.z};
    f32* out = row + LIGHT_GPU_EYE * 4;
    for (int k = 0; k < 3; k++) {
        for (int j = 0; j < 3; j++)
            out[k * 4 + j] = cam[k * 3] * m[j] + cam[k * 3 + 1] * m[3 + j] + cam[k * 3 + 2] * m[6 + j];
        out[k * 4 + 3] = -(inv[k * 3] * t[0] + inv[k * 3 + 1] * t[1] + inv[k * 3 + 2] * t[2]);
    }
    row[5] = 1.0f;
}

// The colour of a polygon of the sky or the ground at some places of it, for s_surround.
static void NoteSurround(const u16* idx, u32 count, u8 textured, u8 gouraud, int ground)
{
    static const f32 at[4][3] = {{0.34f, 0.33f, 0.33f}, {0.8f, 0.1f, 0.1f}, {0.1f, 0.8f, 0.1f}, {0.1f, 0.1f, 0.8f}};
    for (u32 i = 2; i < count; i++) {
        const Vert* v[3] = {&s_verts[idx[0] & (MAX_VERTS - 1)], &s_verts[idx[i - 1] & (MAX_VERTS - 1)],
                            &s_verts[idx[i] & (MAX_VERTS - 1)]};
        for (int p = 0; p < (ground ? 1 : 4); p++) {
            f32 dir[3] = {0, 0, 0}, rgb[3] = {0, 0, 0}, tex[3], u = 0, w = 0;
            for (int c = 0; c < 3; c++) {
                const u8* col = (const u8*)(gouraud ? &v[c]->tl.color : &g.flatColor);   // b, g, r
                for (int k = 0; k < 3; k++) {
                    dir[k] += v[c]->view[k] * at[p][c];
                    rgb[k] += (f32)col[2 - k] * at[p][c] * (1.0f / 255.0f);
                }
                u += v[c]->u * at[p][c];
                w += v[c]->v * at[p][c];
            }
            int bin = 0;
            if (!ground) {
                const f32 len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
                const f32 y = s_viewLens[1] * dir[0] + s_viewLens[4] * dir[1] + s_viewLens[7] * dir[2];   // down in the world
                if (!(len > 0.0f) || y > 0.05f * len)
                    continue;
                const f32 up = y < 0.0f ? -y / len : 0.0f;
                bin = 1 + (int)((up < 1.0f ? up : 1.0f) * 3.0f + 0.5f);
            }
            if (textured && g.colorSource &&
                modern_TexColor(g.texture, (g.uv.uBias + u) * g.uv.uScale, (g.uv.vBias + w) * g.uv.vScale, tex))
                for (int k = 0; k < 3; k++)
                    rgb[k] = g.colorSource == 1 ? tex[k] : rgb[k] * tex[k];
            for (int k = 0; k < 3; k++)
                s_skySum[bin][k] += rgb[k];
            s_skySum[bin][3] += 1.0f;
        }
    }
}

// At the end of a frame. Turned from the sky, or a part of it, its colour stays; indoors (no sky, no ground) an even grey.
static void Surround(f32 out[5][4])
{
    static const f32 indoors[5] = {0.10f, 0.18f, 0.26f, 0.34f, 0.40f};
    f32 any = 0.0f;
    for (int b = 0; b < 5; b++) {
        const f32 n = s_skySum[b][3];
        any += n;
        for (int k = 0; n > 0.0f && k < 3; k++) {
            const f32 now = s_skySum[b][k] / n;
            s_surround[b][k] = s_surroundKnown[b] ? s_surround[b][k] + (now - s_surround[b][k]) * 0.1f : now;
        }
        if (n > 0.0f)
            s_surroundKnown[b] = 1;
    }
    for (int b = 0; b < 5; b++) {
        int from = b;                     // a height not seen yet: as the one below it, or else above
        while (from > 1 && !s_surroundKnown[from])
            from--;
        while (from < 4 && !s_surroundKnown[from])
            from++;
        for (int k = 0; k < 3; k++)
            out[b][k] = any > 0.0f ? (s_surroundKnown[from] ? s_surround[from][k] : 0.0f) : indoors[b];
        for (int k = 0; b == 0 && any > 0.0f && !s_surroundKnown[0] && k < 3; k++)   // no ground seen: a darker sky
            out[0][k] = s_surroundKnown[1] ? s_surround[1][k] * 0.4f : 0.0f;
        out[b][3] = 0.0f;
    }
}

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
        light_PackForGpu(s_lightRows + s_lightRowCount * LIGHT_GPU_TEXELS * 4)) {
        PackEye(s_lightRows + s_lightRowCount * LIGHT_GPU_TEXELS * 4);
        s_row = (s32)s_lightRowCount++;
    }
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
#ifdef RE_SMALL
    return 0;
#endif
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

static void Fan(const ModernDraw* key, const D3DTLVERTEX* v, u32 count, const LitCorner* lit, s32 row,
                const f32 (*view)[3])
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
            if (view)
                memcpy(out->view, view[corner[k]], 3 * sizeof *out->view);
            else
                memset(out->view, 0, 3 * sizeof *out->view);
            out->view[3] = (f32)s_object;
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
#ifdef RE_3DS
    key.far = s_far && v[0].rhw == 1.0f;
#endif
    menuScale_Verts(v, count);
    for (u32 i = 0; i < count; i++) {   // Direct3D 6 has the pixel centres at whole numbers, the new ones at a half
        v[i].sx += 0.5f;
        v[i].sy += 0.5f;
#ifdef RE_VR
        if (s_eye) {                      // cut off at the edge, half a pixel would stay free, which shines through in a headset
            v[i].sx -= v[i].sx < 0.6f;
            v[i].sy -= v[i].sy < 0.6f;
        }
#endif
    }
    Fan(&key, v, count, NULL, -1, NULL);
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

// What is nearer than the view's near distance is cut away: close to a wall or a craft that shows. The world's views are
// cut at a quarter of it. Not the cockpit's, which ends at 23 to 39 and hides parts of itself that way, nor the small ones
// of the menus. The depth is that of a perspective, 0 at the near distance and 1 at the far one: only that is right all
// over a polygon that reaches from the camera into the distance. The game's own, in a straight line with the distance, is
// right at the corners alone.
#define NEAR_PART 0.25f
#define NEAR_MOST 0.5f     // views that begin nearer than this
#define EYE_NEAR 0.08f     // the game's near distance is 3.7 m: the ground beside a head was cut away
#define EYE_FAR 8.0f       // an eye sees past the end of the view, up to so many times as far: a head that turns sweeps it over
                           // the hills, and the wide view's end lies within the dome of the sky
#define FAR_LEAST 60.0f    // and end farther away than this

static void SetViewDepth(void)
{
    g.depthScale = g.depthNear = 0.0f;
    if (!s_projection || !(g.zNear > 0.0f) || !(g.zFar > g.zNear) || fabsf(s_projection->m[14] * g.zNear - 1.0f) > 0.001f)
        return;                           // no perspective, or not this view's
    f32 part = g.zNear < NEAR_MOST && g.zFar > FAR_LEAST ? NEAR_PART : 1.0f;
    f32 end = g.zFar;
#ifdef RE_VR
    if (s_eye) {
        end *= EYE_FAR;
        if (s_viewKind == VR_VIEW_WORLD)
            part = EYE_NEAR;
        if (s_viewKind == VR_VIEW_ROOM)
            part = fminf(EYE_NEAR * vr_RoomScale(), 1.0f);
    }
#endif
    g.depthScale = end / (end - g.zNear * part);
    g.depthNear = part;                   // w is the distance / zNear
}

// The same for something at a fixed depth z, 0..1 from the near to the far distance. 0 stays before everything.
static f32 FixedDepth(f32 z)
{
    if (g.depthScale == 0.0f || z <= 0.0f || z >= 1.0f)
        return z;
    const f32 w = (g.zNear + z * (g.zFar - g.zNear)) / g.zNear;
    return g.depthScale * (1.0f - g.depthNear / w);
}

static u8 Sides(const Vert* c)
{
    u8 code = c->z > 1.0f ? OUT_FAR : 0;
#ifdef RE_VR
    if (s_eye)
        code = 0;
#endif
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

static u8 Classify(const Vert* c)
{
    return signbit(c->z) ? OUT_NEAR : Sides(c);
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
        if (s_needView && s_modelView) {
            const HalMatrix* mv = s_modelView;
            c->view[0] = x * mv->m[0] + y * mv->m[1] + z * mv->m[2] + mv->t.x;
            c->view[1] = x * mv->m[3] + y * mv->m[4] + z * mv->m[5] + mv->t.y;
            c->view[2] = x * mv->m[6] + y * mv->m[7] + z * mv->m[8] + mv->t.z;
        } else {
            c->view[0] = c->view[1] = c->view[2] = 0.0f;
        }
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
        t[i].sz = FixedDepth(t[i].sz);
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
// A shadow caster. A model's casts from both sides: many are open where they are not seen (a speeder has no underside),
// and a ray up from the ground meets their top from behind. Culled terrain casts from the side that is drawn only: D3D
// culls by the winding on the screen (y down), clockwise with CULL_CW; that side is the one of (b - a) x (c - a) or the
// other as it is turned to the camera or not.
static void RtTri(const Vert* a, const Vert* b, const Vert* c)
{
    if (s_terrain && (s_heightMap || !GROUND_SHADOWS))   // terrain shadows from the level's heights
        return;
    int front = 0;
    if (s_terrain && g.cull != CULL_NONE && a->w > 0.0f && b->w > 0.0f && c->w > 0.0f) {
        const f32 ax = a->x / a->w, ay = a->y / a->w, bx = b->x / b->w, by = b->y / b->w;
        const f32 cx = c->x / c->w, cy = c->y / c->w;
        const f32 area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);   // > 0: clockwise
        const f32 e1[3] = {b->view[0] - a->view[0], b->view[1] - a->view[1], b->view[2] - a->view[2]};
        const f32 e2[3] = {c->view[0] - a->view[0], c->view[1] - a->view[1], c->view[2] - a->view[2]};
        const f32 n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const f32 toCamera = -(n[0] * a->view[0] + n[1] * a->view[1] + n[2] * a->view[2]);
        if (area != 0.0f && toCamera != 0.0f) {
            const int drawn = g.cull == CULL_CW ? area < 0.0f : area > 0.0f;
            front = (drawn == (toCamera > 0.0f)) ? 1 : -1;
        }
    }
    modern_RtAddTri(a->view, b->view, c->view, s_terrain, front, s_object);
}

#ifdef RE_VR
static void NotePanel(const u16* idx, u32 count)
{
    f32 p[4][3];
    for (u32 i = 0; i < count; i++) {
        vr_InShip(s_verts[idx[i] & (MAX_VERTS - 1)].view, p[i]);
        if (p[i][2] < 0.1f)
            return;
        p[i][2] = 1.0f / p[i][2];
        p[i][0] *= p[i][2];
        p[i][1] *= p[i][2];
    }
    for (u32 i = 2; i < count && s_panelCount < MAX_PANEL; i++, s_panelCount++) {
        memcpy(s_panel[s_panelCount][0], p[0], sizeof p[0]);
        memcpy(s_panel[s_panelCount][1], p[i - 1], sizeof p[0]);
        memcpy(s_panel[s_panelCount][2], p[i], sizeof p[0]);
    }
}
#endif

static void GpuPoly(const u16* idx, u32 count, u8 textured, u8 gouraud)
{
    // A shadow caster counts off screen too.
    const int solid = g.blend == BLEND_OFF;
#ifdef RE_VR
    if (s_eye && solid && s_viewKind == VR_VIEW_COCKPIT)
        NotePanel(idx, count);
#endif
    if (s_shine) {
        s_skyOpen = 0;
        if (s_terrain)
            NoteSurround(idx, count, textured, gouraud, 1);
    }
    const s32 group = s_rtView && solid ? RtGroup() : -2;
    if (group >= 0 && !g.alphaTest && !s_noCast && !s_objectNoCast)   // see-through texels would need the texture: they cast no shadow
        for (u32 i = 2; i < count; i++)
            RtTri(&s_verts[idx[0] & (MAX_VERTS - 1)], &s_verts[idx[i - 1] & (MAX_VERTS - 1)],
                  &s_verts[idx[i] & (MAX_VERTS - 1)]);
    u8 all = 0xff;
    for (u32 i = 0; i < count; i++) {
        const Vert* c = &s_verts[idx[i] & (MAX_VERTS - 1)];
        all &= (c->code & OUT_NEAR) && g.depthScale > 0.0f && c->w > g.depthNear ? Sides(c) : c->code;
    }
    if (all)
        return;
    ModernDraw key;
    MakeKey(&key);
    key.depth[0] = g.depthScale;
    key.depth[1] = g.depthNear;
    f32 sx, sy;
    menuScale_Factors(&sx, &sy);
    key.clipSpace = 1;
    key.pixel[0] = g.halfW * sx;                // as Project, menuScale_Verts and the half pixel of DrawFan
    key.pixel[1] = g.screenX * sx + 0.5f;
    key.pixel[2] = g.halfH * sy;
    key.pixel[3] = g.screenY * sy + 0.5f;
    int filmFog = 0;
    u32 hidden = 0;
    if (g.fogOn) {
        key.fogZ[0] = g.fogStartZ;
        key.fogZ[1] = g.fogScale;
#ifdef RE_VR
        filmFog = s_filmFog && s_modelView && g.depthScale > 0.0f;
#endif
        if (!filmFog && s_frameFog == MODERN_FOG_DISTANCE && g.fogEnd > g.fogStart && s_modelView) {
            key.fogZ[2] = g.fogStart;
            key.fogZ[3] = 1.0f / (g.fogEnd - g.fogStart);
        }
    }
    // The lens of the largest view, for the ambient occlusion: Mtx44_Perspective's projection (x = m[0] x, w = m[14] z)
    // then pixel = x / w * pixel[0] + pixel[1].
    const u32 area = (u32)g.viewport[2] * g.viewport[3];
    if (s_frameAo && s_projection && area > s_lensArea && s_projection->m[0] != 0.0f && s_projection->m[5] != 0.0f &&
        key.pixel[0] != 0.0f && key.pixel[2] != 0.0f) {
        s_lensArea = area;
        s_lens[0] = s_projection->m[14] / (s_projection->m[0] * key.pixel[0]);
        s_lens[1] = key.pixel[1];
        s_lens[2] = s_projection->m[14] / (s_projection->m[5] * key.pixel[2]);
        s_lens[3] = key.pixel[3];
#ifdef RE_VR
        if (s_eye) {
            s_lens[0] = 1.0f / (s_eye->world[0][0] * key.pixel[0]);
            s_lens[1] = key.pixel[1] + s_eye->world[0][2] * key.pixel[0];
            s_lens[2] = 1.0f / (s_eye->world[1][1] * key.pixel[2]);
            s_lens[3] = key.pixel[3] + s_eye->world[1][2] * key.pixel[2];
        }
#endif
    }
    key.shiny = !s_shine || !solid ? 0 : s_polyRow >= 0 ? 1 : s_objectMetal && !g.alphaTest && !s_terrain ? 2 : 0;
    if (key.shiny)
        for (int k = 0; k < 3; k++)   // y is down in the world
            key.up[k] = s_viewHasCamera ? -s_viewLens[k * 3 + 1] : k == 1 ? -1.0f : 0.0f;
    key.shadowed = (u8)(group + 1 > 0 ? (group + 1) | (s_terrain ? 0x80 : 0) : 0);
    f32 view[4][3];
    D3DTLVERTEX t[4];
    for (u32 i = 0; i < count; i++) {
        const Vert* c = &s_verts[idx[i] & (MAX_VERTS - 1)];
        t[i] = c->tl;
        t[i].sx = c->x;
        t[i].sy = c->y;
        t[i].sz = c->z;
#ifdef RE_VR
        if (filmFog) {                          // the depth itself comes from w then
            const f32* p = vr_InScene(c->view);
            t[i].sz = (p[2] - g.zNear) / (g.zFar - g.zNear);
            if (s_objectVeiled || s_terrain) {
                const f32 veil = s_terrain ? vr_GroundVeil() : vr_Veiled(p);
                hidden += veil >= 1.0f;
                t[i].sz = fmaxf(t[i].sz, g.fogStartZ + veil * (g.fogEndZ - g.fogStartZ));
            }
        }
#endif
        t[i].rhw = c->w;
        if (textured) {
            t[i].tu = (g.uv.uBias + c->u) * g.uv.uScale;
            t[i].tv = (g.uv.vBias + c->v) * g.uv.vScale;
        }
        if (!gouraud)
            t[i].color = g.flatColor;
        memcpy(view[i], c->view, sizeof view[i]);
    }
    if (hidden == count)                        // else it would hide what is behind it
        return;
    // Terrain under ray-traced shadows is lit by the sun here (game_fs.sh): its smooth normals go with it, unlit (row -1).
    LitCorner ground[4];
    if (GROUND_SHADOWS && s_terrain && group >= 0 && s_polyRow < 0) {
        for (u32 i = 0; i < count; i++) {
            const Vert* c = &s_verts[idx[i] & (MAX_VERTS - 1)];
            memcpy(ground[i].pos, c->view, sizeof ground[i].pos);
            memcpy(ground[i].normal, c->normal, sizeof ground[i].normal);
        }
        Fan(&key, t, count, ground, -1, (const f32 (*)[3])view);
        return;
    }
    Fan(&key, t, count, s_polyRow >= 0 ? s_lit : NULL, s_polyRow, s_needView ? (const f32 (*)[3])view : NULL);
}

static void DrawPoly(const u16* idx, u32 count, u8 textured, u8 gouraud)
{
    if (s_shine && s_skyOpen && g.fixedDepth && g.blend == BLEND_OFF && s_viewHasCamera)
        NoteSurround(idx, count, textured, gouraud, 0);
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
    if (s_shine && s_skyOpen && g.blend == BLEND_OFF && s_viewHasCamera)
        NoteSurround(v, 4, textured, gouraud, 0);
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

#ifdef RE_VR
// A rectangle of the HUD: as large and in the same direction as on the screen, but some metres ahead of the ship.
static void EyeRect(const D3DTLVERTEX q[4])
{
    const f32 lens = s_projection->m[14] * (s_viewKind == VR_VIEW_WORLD || s_viewKind == VR_VIEW_ROOM ? vr_RectScale() : 1.0f);
    const f32 toX = lens / s_projection->m[0] / g.halfW, toY = lens / s_projection->m[5] / g.halfH;
    if (s_rectDistance == 0.0f)           // all of a text at the distance of its first letter
        s_rectDistance = s_reticle ? RETICLE_DISTANCE :
            PanelDistance(((q[0].sx + q[2].sx) * 0.5f - g.screenX) * toX, ((q[0].sy + q[2].sy) * 0.5f - g.screenY) * toY);
    typedef struct { f32 p[3], u, v; } Corner;
    Corner c[4], out[8];
    for (int i = 0; i < 4; i++) {
        const f32 x = (q[i].sx - g.screenX) * toX, y = (q[i].sy - g.screenY) * toY;
        for (int r = 0; r < 3; r++)
            c[i].p[r] = s_eye->hud[r][0] * x + s_eye->hud[r][1] * y + s_eye->hud[r][2] + s_eye->hud[r][3] / s_rectDistance;
        c[i].u = q[i].tu;
        c[i].v = q[i].tv;
    }
    const f32 least = 0.05f;              // not what is behind the head
    u32 n = 0;
    for (int i = 0; i < 4; i++) {
        const Corner *a = &c[i], *b = &c[(i + 1) & 3];
        if (a->p[2] >= least)
            out[n++] = *a;
        if ((a->p[2] >= least) != (b->p[2] >= least)) {
            const f32 t = (least - a->p[2]) / (b->p[2] - a->p[2]);
            for (int r = 0; r < 3; r++)
                out[n].p[r] = a->p[r] + (b->p[r] - a->p[r]) * t;
            out[n].u = a->u + (b->u - a->u) * t;
            out[n++].v = a->v + (b->v - a->v) * t;
        }
    }
    D3DTLVERTEX t[8];
    for (u32 i = 0; i < n; i++) {
        t[i] = q[0];
        t[i].rhw = 1.0f / out[i].p[2];
        t[i].sx = out[i].p[0] * t[i].rhw * g.halfW + g.screenX;
        t[i].sy = out[i].p[1] * t[i].rhw * g.halfH + g.screenY;
        t[i].tu = out[i].u;
        t[i].tv = out[i].v;
    }
    DrawFan(t, n);
}
#endif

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
        q[i].sz = FixedDepth(g.fixedZ);
        q[i].rhw = g.fixedRhw;
        q[i].color = (u32)rgba[3] << 24 | (u32)rgba[0] << 16 | (u32)rgba[1] << 8 | rgba[2];
        q[i].tu = (g.uv.uBias + (right ? u1 : u0)) * g.uv.uScale;
        q[i].tv = (g.uv.vBias + (low ? v1 : v0)) * g.uv.vScale;
    }
#ifdef RE_VR
    if (s_eye && s_projection) {
        if (!(x0 < 2.0f && y0 < 2.0f && x1 > w - 2.0f && y1 > h - 2.0f)) {
            EyeRect(q);
            return;
        }
        for (int i = 0; i < 4; i++)       // but fades cover all, where there were black bars too
            q[i].sy = i >= 2 ? (f32)g_halModeHeight : 0.0f;
    }
#endif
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

static void DrawHeightmap(const HeightPatch* c, u8 textured)
{
#ifdef RE_SMALL
    if (s_rtView && s_projection && s_projection->m[0] != 0.0f && s_projection->m[5] != 0.0f && s_projection->m[14] != 0.0f) {
        s_sunLens[0] = 1.0f / s_projection->m[0];
        s_sunLens[1] = 1.0f / s_projection->m[5];
        s_sunLens[2] = 1.0f / s_projection->m[14];
    }
#endif
    if (GROUND_SHADOWS && s_rtView && !s_heightsFrame) {
        s_heightsFrame = 1;
        RtHeights();
    }
    f32 scales[5];
    for (int i = 0; i < 5; i++)
        scales[i] = (f32)c->morph[i] * (1.0f / 65536.0f);
    hmap_BuildGrid(c->heights, c->colors, &c->lod, scales, c->unk_15, c->unk_20);
    const f32 k = 1.0f / 256.0f;
    s32 count = hmap_GenerateGrid((s16)c->unk_22, c->x * k, c->y * k, c->z * k);
    Transform(g_hmapBufC, (u32)count, 1);

    const s32 n = g_hmapGridN;
    s32 v = 0;
    for (s32 j = n - 1; j >= 0; j--) {
        for (s32 i = 0; i < n; i++, v++) {
            const f32* col = g_hmapBufB + v * 4;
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

    if (GROUND_SHADOWS && s_rtView) {   // smooth normals across the grid, from the neighbours' places in view space; the terrain's brightness
        // From the world's heights where the view's camera is known: the same on both sides of a patch's edge, which its
        // own grid alone is not.
        const f32* cam = s_viewLens;   // HalMatrix: m[9] world -> view, then t
        // Over 1 unit (2 samples) whatever the patch's detail: a corner two patches share gets one normal.
        const f32 step = 1.0f;
        for (s32 r = 0; r < n; r++)
            for (s32 i = 0; i < n; i++) {
                if (s_viewHasCamera && s_heightMap && step > 0.0f) {   // the level's heights are good to read
                    const f32* v = s_verts[r * n + i].view;
                    const f32 d[3] = {v[0] - cam[9], v[1] - cam[10], v[2] - cam[11]};
                    const f32 wx = cam[0] * d[0] + cam[3] * d[1] + cam[6] * d[2];
                    const f32 wz = cam[2] * d[0] + cam[5] * d[1] + cam[8] * d[2];
                    const f32 gx = (World_GetHeight(wx + step, wz, NULL, NULL) - World_GetHeight(wx - step, wz, NULL, NULL)) / (2.0f * step);
                    const f32 gz = (World_GetHeight(wx, wz + step, NULL, NULL) - World_GetHeight(wx, wz - step, NULL, NULL)) / (2.0f * step);
                    const f32 w[3] = {-gx, 1.0f, -gz};   // the normal of y = height(x, z); its side game_fs.sh picks
                    f32* nv = s_verts[r * n + i].normal;
                    for (int k = 0; k < 3; k++)
                        nv[k] = cam[k * 3] * w[0] + cam[k * 3 + 1] * w[1] + cam[k * 3 + 2] * w[2];
                    const f32 len = sqrtf(nv[0] * nv[0] + nv[1] * nv[1] + nv[2] * nv[2]);
                    for (int k = 0; k < 3; k++)
                        nv[k] /= len;
                    const f32* col = g_hmapBufB + (r * n + i) * 4;
                    s_terrainSum += (col[0] * 0.299f + col[1] * 0.587f + col[2] * 0.114f) * (1.0f / 255.0f);
                    s_terrainCount++;
                    continue;
                }
                const f32* l = s_verts[r * n + (i > 0 ? i - 1 : i)].view;
                const f32* rt = s_verts[r * n + (i < n - 1 ? i + 1 : i)].view;
                const f32* dn = s_verts[(r > 0 ? r - 1 : r) * n + i].view;
                const f32* up = s_verts[(r < n - 1 ? r + 1 : r) * n + i].view;
                const f32 a[3] = {rt[0] - l[0], rt[1] - l[1], rt[2] - l[2]};
                const f32 b[3] = {up[0] - dn[0], up[1] - dn[1], up[2] - dn[2]};
                f32* nv = s_verts[r * n + i].normal;
                nv[0] = a[1] * b[2] - a[2] * b[1];
                nv[1] = a[2] * b[0] - a[0] * b[2];
                nv[2] = a[0] * b[1] - a[1] * b[0];
                const f32 len = sqrtf(nv[0] * nv[0] + nv[1] * nv[1] + nv[2] * nv[2]);
                if (len > 0.0f)
                    for (int k = 0; k < 3; k++)
                        nv[k] /= len;
                const f32* col = g_hmapBufB + (r * n + i) * 4;
                s_terrainSum += (col[0] * 0.299f + col[1] * 0.587f + col[2] * 0.114f) * (1.0f / 255.0f);
                s_terrainCount++;
            }
    }

    s_sortHint = s_sortTail = -1;
    s_sortCount = 0;
    s_sortDir = ~c->unk_2e & 1;
    for (s32 y = 0; y < n - 1; y++) {
        for (s32 x = 0; x < n - 1; x++) {
            s32 s = n * y + x;
            SortInsert(s, s + 1, n + s + 1, 0);
            SortInsert(s, n + s + 1, n + s, 0);
        }
    }
    const u8 level = c->lod;   // edges to a patch of another level of detail get extra triangles
    if (level != c->edgeLod[2])
        for (s32 s = 1; s < n - 1; s += 2)
            SortInsert(s - 1, s + 1, s, 1);
    if (level != c->edgeLod[3])
        for (s32 e = 1, s = (n - 1) * n + 1; e < n - 1; e += 2, s += 2)
            SortInsert(s, s + 1, s - 1, 1);
    if (level != c->edgeLod[0])
        for (s32 e = 1, s = n; e < n - 1; e += 2, s += 2 * n)
            SortInsert(s - n, s, s + n, 1);
    if (level != c->edgeLod[1])
        for (s32 e = 1, s = 2 * n - 1; e < n - 1; e += 2, s += 2 * n)
            SortInsert(s, s + n, s - n, 1);

    const u8 cull = g.cull;
    s_polyRow = -1;
    for (s32 i = s_sortTail; i != -1; i = s_sort[i].prev) {
        if (cull == CULL_CW)
            g.cull = s_sort[i].skirt ? CULL_NONE : CULL_CW;
        s_noCast = s_sort[i].skirt;   // the skirts close the seams between levels of detail: no shadows from them
        s_terrain = 1;
        if (s_rtView && (s_heightMap || !GROUND_SHADOWS)) {
            const s32 group = RtGroup();
            if (group >= 0)
                s_groupTerrain[group] = 1;
        }
        DrawPoly(s_sort[i].v, 3, textured, 1);
    }
    s_noCast = s_terrain = 0;
    g.cull = cull;
}

// ---- states (d3d_exec.c) ----

static void SetRenderMode(const HalDLRenderMode* cmd)
{
    const u16 flags = cmd->flags;
    const f32* f = &cmd->fogStart;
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
#ifdef RE_VR
    if (s_eye) {                          // the eye sees more than the view, and another part of it
        g.viewport[0] = g.viewport[1] = 0;
        g.viewport[2] = (u16)menuScale_Width();
        g.viewport[3] = (u16)menuScale_Height();
    }
#endif
    g.fogStartZ = (g.fogStart - g.zNear) / (g.zFar - g.zNear);
    g.fogEndZ = (g.fogEnd - g.zNear) / (g.zFar - g.zNear);
    g.fogScale = 255.0f / (g.fogEndZ - g.fogStartZ);
    SetViewDepth();
}

static void BeginView(void)
{
    light_InitPool();
    LightsChanged();
    s_rtView = s_lightMode >= MODERN_LIGHT_RAYTRACED;
    s_needView = s_rtView || s_frameAo || s_frameFog || s_shine;
    s_viewGroup = -1;
    s_viewHasSun = 0;
    s_viewReach = s_viewDark = 0.0f;
    memset(s_viewLens, 0, sizeof s_viewLens);
    s_viewHasCamera = s_viewOrdinal < s_cameraCount && s_viewOrdinal < RT_CAMERAS;
    if (s_viewHasCamera)
        memcpy(s_viewLens, &s_cameras[s_viewOrdinal], sizeof(HalMatrix));
    if (s_viewHasCamera && s_cameraHasSun[s_viewOrdinal]) {   // a sun of our own (modern_RtNoteSun), in view space
        const f32* w = s_cameraSun[s_viewOrdinal];
        f32 d[3];
        for (int k = 0; k < 3; k++)
            d[k] = s_viewLens[k * 3] * w[0] + s_viewLens[k * 3 + 1] * w[1] + s_viewLens[k * 3 + 2] * w[2];
        const f32 len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (len > 0.0f) {
            for (int k = 0; k < 3; k++)
                s_viewSun[k] = -d[k] / len;
            s_viewHasSun = 1;
            s_viewReach = s_cameraReach[s_viewOrdinal];
            s_viewDark = s_cameraDark[s_viewOrdinal];
        }
    }
#ifdef RE_VR
    s_viewKind = vr_ViewKind(s_viewOrdinal);
    s_needView = s_needView || s_eye;
#endif
    s_viewOrdinal++;
    g.lighting = 0;
    s32 top = g_halBorderTop, bottom = g_halModeHeight - g_halHeight - top;
#ifdef RE_VR
    if (s_eye)
        top = bottom = 0;
#endif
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

void modern_RtNoteCamera(const HalMatrix* camera)
{
    if (!camera) {   // the frame list is done with, drawn or not
        s_cameraCount = 0;
        s_noCastObjectCount = s_noCastMatrixCount = 0;
#ifdef RE_VR
        s_veiledCount = s_veiledMatrixCount = 0;
#endif
        if (s_anyMetal)
            memset(s_metalMatrices, 0, sizeof s_metalMatrices);
        s_anyMetal = 0;
        return;
    }
    if (s_cameraCount < RT_CAMERAS) {
        s_cameras[s_cameraCount] = *camera;
        s_cameraHasSun[s_cameraCount] = s_haveNextSun;
        memcpy(s_cameraSun[s_cameraCount], s_nextSun, sizeof s_nextSun);
        s_cameraReach[s_cameraCount] = s_haveNextSun ? s_nextReach : 0.0f;
        s_cameraDark[s_cameraCount] = s_haveNextSun ? s_nextDark : 0.0f;
    }
    s_haveNextSun = 0;
    s_cameraCount++;
}

void modern_NotePackage(const void* block, u32 size, int metal)
{
    const uintptr_t from = (uintptr_t)block, to = from + size;
    int place = -1;
    for (int i = 0; i < METAL_PACKAGES; i++) {
        if (s_metalPackages[i].from < to && from < s_metalPackages[i].to)   // that one is gone, its memory used again
            s_metalPackages[i].from = s_metalPackages[i].to = 0;
        if (!s_metalPackages[i].to)
            place = i;
    }
    if (metal && place >= 0) {
        s_metalPackages[place].from = from;
        s_metalPackages[place].to = to;
    }
}

int modern_IsMetal(const void* object)
{
    for (int i = 0; i < METAL_PACKAGES; i++)
        if ((uintptr_t)object >= s_metalPackages[i].from && (uintptr_t)object < s_metalPackages[i].to)
            return 1;
    return 0;
}

static u32 MetalPlace(const void* m) { return (u32)((uintptr_t)m / sizeof(HalMatrix)) % METAL_MATRICES; }

void modern_MetalMatrix(const void* modelView)
{
    s_metalMatrices[MetalPlace(modelView)] = modelView;
    s_anyMetal = 1;
}

void modern_RtNoCast(const void* object)
{
    if (s_noCastObjectCount < RT_NO_CAST)
        s_noCastObjects[s_noCastObjectCount++] = object;
}

int modern_RtIsNoCast(const void* object)
{
    for (u32 i = 0; i < s_noCastObjectCount; i++)
        if (s_noCastObjects[i] == object)
            return 1;
    return 0;
}

#ifdef RE_VR
void modern_Veil(const void* object)
{
    if (s_veiledCount < sizeof s_veiled / sizeof *s_veiled)
        s_veiled[s_veiledCount++] = object;
}
int modern_IsVeiled(const void* object)
{
    for (u32 i = 0; i < s_veiledCount; i++)
        if (s_veiled[i] == object)
            return 1;
    return 0;
}
void modern_VeilMatrix(const void* modelView)
{
    if (s_veiledMatrixCount < sizeof s_veiledMatrices / sizeof *s_veiledMatrices)
        s_veiledMatrices[s_veiledMatrixCount++] = modelView;
}
#endif

void modern_RtNoCastMatrix(const void* modelView)
{
    if (s_noCastMatrixCount < RT_NO_CAST_MATRICES)
        s_noCastMatrices[s_noCastMatrixCount++] = modelView;
}

void modern_RtNoteSun(const f32 along[3], f32 reach, f32 dark)
{
    memcpy(s_nextSun, along, sizeof s_nextSun);
    s_nextReach = reach;
    s_nextDark = dark;
    s_haveNextSun = 1;
}

int modern_RtShadows(void)
{
#ifdef RE_SMALL
    return g_modernOptions.lighting == MODERN_LIGHT_DYNAMIC;
#endif
    return s_verts && modern_Used().lighting >= MODERN_LIGHT_RAYTRACED;   // s_verts: the modern renderer is in use
}

void modern_FreeVerts(void)
{
    modern_RtFree();
    modern_ShadeFree(&s_shade);
    free(s_heights);
    s_heights = NULL;
    s_heightMap = NULL;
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
// RE_RT_STATS=1: once a second, what the ray-traced shadows cost (the frames' means): triangles and nodes, the game
// thread's time gathering the frame and making the hierarchy, the texels sent, and the GPU's time (modern_dev.c).
volatile f32 modern_gpuMs, modern_frameMs;   // modern_dev.c, the last frame's
u32 modern_RtTriCount(void);   // modern_rt.c
void re_Log(const char* fmt, ...);
static int RtStatsOn(void)
{
    static int on = -1;
    if (on < 0)
        on = getenv("RE_RT_STATS") != NULL;
    return on;
}
static double StatsNow(void)
{
    LARGE_INTEGER c, f;
    QueryPerformanceCounter(&c);
    QueryPerformanceFrequency(&f);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}
static struct { double gather, build, submit, gpu, frame, tris, texels; u32 frames; double since; } s_stats;
static void RtStatsFrame(double gather, double build, double submit, u32 tris, u32 texels)
{
    s_stats.gather += gather;
    s_stats.build += build;
    s_stats.submit += submit;
    s_stats.tris += tris;
    s_stats.texels += texels;
    s_stats.gpu += modern_gpuMs;
    s_stats.frame += modern_frameMs;
    s_stats.frames++;
    const double now = StatsNow();
    if (s_stats.since == 0.0)
        s_stats.since = now;
    if (now - s_stats.since < 1000.0)
        return;
    const double n = s_stats.frames;
    re_Log("rt stats: %.0f fps, tris %.0f, upload %.1f MB | ms: gather %.2f, build %.2f, submit %.2f, gpu %.2f, "
           "render thread frame %.2f\n", n * 1000.0 / (now - s_stats.since), s_stats.tris / n,
           s_stats.texels / n * 16.0 / 1048576.0, s_stats.gather / n, s_stats.build / n, s_stats.submit / n,
           s_stats.gpu / n, s_stats.frame / n);
    memset(&s_stats, 0, sizeof s_stats);
    s_stats.since = now;
}

static int SameSun(const f32 a[3], const f32 b[3])
{
    return fabsf(a[0] - b[0]) < 1e-3f && fabsf(a[1] - b[1]) < 1e-3f && fabsf(a[2] - b[2]) < 1e-3f;
}

// The ground's shadows worked out ahead for the first of the groups on the level, at most 3 ms of it in a frame. Begun
// again when the heights or the sun change, once the sun stays for a frame. rt has its heights, suns and cameras by now.
static void RtShade(ModernRt* rt)
{
    f32 suns[MODERN_RT_GROUPS][3];
    s32 first = -1;
    rt->shade = NULL;
    for (u32 g = 0; g < MODERN_RT_GROUPS; g++) {
        rt->shaded[g] = 0;
        if (!rt->heightfield[g])
            continue;
        const f32 *m = rt->toWorld[g], *v = rt->toSun[g];
        for (int k = 0; k < 3; k++)
            suns[g][k] = m[k * 4] * v[0] + m[k * 4 + 1] * v[1] + m[k * 4 + 2] * v[2];
        const f32 len = sqrtf(suns[g][0] * suns[g][0] + suns[g][1] * suns[g][1] + suns[g][2] * suns[g][2]);
        for (int k = 0; k < 3; k++)
            suns[g][k] /= len > 0.0f ? len : 1.0f;
        if (first < 0)
            first = (s32)g;
    }
    if (first < 0)
        return;
    const int stays = SameSun(suns[first], s_shadeSun);
    memcpy(s_shadeSun, suns[first], sizeof s_shadeSun);
    if (!s_shade.h || s_shadeOf != rt->heightVersion || s_shade.up != rt->up[first] || !SameSun(suns[first], s_shade.sun)) {
        s_shade.h = 0;
        s_shade.ready = 0;
        if (!stays || !modern_ShadeStart(&s_shade, rt->heights, rt->heightW, rt->heightH, suns[first], rt->up[first]))
            return;
        s_shadeOf = rt->heightVersion;
    }
    const double until = StatsNow() + 3.0;
    while (!modern_ShadeStep(&s_shade, 1))
        if (StatsNow() >= until)
            return;
    rt->shade = s_shade.out;
    rt->shadeVersion = s_shade.version;
    for (u32 g = 0; g < MODERN_RT_GROUPS; g++)
        rt->shaded[g] = rt->heightfield[g] && rt->up[g] == s_shade.up && SameSun(suns[g], s_shade.sun);
}

u8 modern_RenderFrame(u8* dl)
{
    const double statsStart = RtStatsOn() ? StatsNow() : 0.0;
    struct { u8* ret; HalDLBlock* block; } stack[9];
    u32 depth = 0;
    HalDLBlock* block = HAL_DL_BLOCK(dl);
    u8* p = dl;

    hal_TimerStartRender();
    s_outCount = s_drawCount = 0;
    const ModernOptions used = modern_Used();
    s_lightMode = used.lighting;
    s_lightRowCount = 0;
    s_rowVersion = s_lightVersion - 1;
    s_polyRow = -1;
    s_rtView = 0;
    s_frameAo = used.ao < MODERN_AOS ? used.ao : 0;
    // Distance fog leaves the opening logos alone: they fade into the fog on purpose, by the depth.
    s_frameFog = g_InFrontend && g_CurrentLevelId == 0x13 ? MODERN_FOG_ORIGINAL : g_modernOptions.fog;
#ifdef RE_SMALL
    if (s_lightMode != MODERN_LIGHT_DYNAMIC)   // s30/s30_dev.c draws none of the others, and of this one the shadows
        s_lightMode = MODERN_LIGHT_ORIGINAL;
    s_frameAo = 0;
    s_frameFog = MODERN_FOG_ORIGINAL;
#endif
    s_shine = used.reflections && s_lightMode >= MODERN_LIGHT_PIXEL;
    s_skyOpen = 1;
    memset(s_skySum, 0, sizeof s_skySum);
#ifdef RE_VR
    // By the depth it would come and go as the head turns. The opening has it by the depth from the film's camera.
    s_filmFog = s_eye && g_InFrontend && g_CurrentLevelId == 0x13;
    if (s_eye && s_frameFog == MODERN_FOG_ORIGINAL)
        s_frameFog = MODERN_FOG_DISTANCE;
#endif
    s_needView = s_frameAo || s_frameFog || s_shine;
    s_lensArea = 0;
    memset(s_lens, 0, sizeof s_lens);
    s_viewOrdinal = 0;
    s_terrainSum = 0.0;
    s_terrainCount = 0;
    s_heightsFrame = 0;
    if (s_lightMode < MODERN_LIGHT_RAYTRACED)
        s_heightMap = NULL;
    s_lastGroup = -1;
    s_lastHasSun = 0;
    s_modelView = NULL;
    modern_RtBegin();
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
            stack[depth].ret = p + sizeof(HalDLPointer);
            stack[depth++].block = block;
            [[fallthrough]];
        case DLOP_JUMP:
            p = ((HalDLPointer*)p)->list;
            block = HAL_DL_BLOCK(p);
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
            s_modelView = ((HalDLPointer*)p)->matrix;
            s_object = (s_object + 1) & 0xffffff;   // exact in a float
            s_objectNoCast = 0;
            if (s_shine)                  // the eye is somewhere else in the new object's space
                LightsChanged();
            s_objectMetal = s_shine && s_anyMetal && s_metalMatrices[MetalPlace(s_modelView)] == s_modelView;
            for (u32 i = 0; i < s_noCastMatrixCount; i++)
                if (s_noCastMatrices[i] == s_modelView)
                    s_objectNoCast = 1;
#ifdef RE_VR
            s_objectVeiled = 0;
            for (u32 i = 0; i < s_veiledMatrixCount; i++)
                if (s_veiledMatrices[i] == s_modelView)
                    s_objectVeiled = 1;
            if (s_eye)
                EyeMatrix(((HalDLPointer*)p)->matrix);
            else
#endif
            hal_Mtx44MulMtx(s_projection, ((HalDLPointer*)p)->matrix, &s_clipMatrix);
            p += sizeof(HalDLPointer);
            break;
        case DLOP_PROJECTION:
            s_projection = ((HalDLPointer*)p)->projection;
            s_viewLens[12] = s_projection->m[0];
            s_viewLens[13] = s_projection->m[5];
            p += sizeof(HalDLPointer);
            break;
        case DLOP_RENDER_MODE:
            SetRenderMode((HalDLRenderMode*)p);
            p += 0x14;
            break;
        case DLOP_SORT_PASS:   // only sets a flag nothing reads
#ifdef RE_3DS
            s_far = p[2];
#endif
#ifdef RE_VR
            s_reticle = p[2];
            s_rectDistance = 0.0f;
#endif
            p += 4;
            break;
        case DLOP_DEPTH:       // the first argument of d3d_SetDepthState (the test) is b2, the second (the write) b1
            g.zTest = p[2] != 0;
            g.zWrite = p[1] != 0;
            p += 4;
            break;
        case DLOP_MATERIAL:
            g.textured = g.alphaTest = 0;
            SetMaterial(((HalDLHeader*)p)->w2);
            p += 4;
            break;
        case DLOP_VERTICES: {
            const HalDLVertices* v = (const HalDLVertices*)p;
            Transform(v->verts, v->count, v->isFloat);
            if (g.lighting && v->normalCount)
                light_SetVertexArrays(v->verts, v->count, v->isFloat, v->normals, v->normalCount, v->b2);
            s_polyRow = -1;
            p += sizeof(HalDLVertices);
            break;
        }
        case DLOP_SCREEN: {
            const f32* f = &((const HalDLScreen*)p)->centerX;
            g.screenX = f[0];
            g.screenY = f[1];
            g.halfW = f[2] * 0.5f;
            g.halfH = f[3] * 0.5f;
            memcpy(s_viewLens + 12 + 2, f, 4 * sizeof *f);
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
            SetTexture(((HalDLHeader*)p)->w2);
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
            SetFlatColor(&t->tri.rgba, t->tri.polyFlags, t->tri.v, &t->tri.pad);   // normals from the pad field (sic)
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
            DrawHeightmap(&((HalDLHeightmap*)p)->patch, ((HalDLHeightmap*)p)->textured);
            p += sizeof(HalDLHeightmap);
            break;
        case DLOP_LIGHT:
            light_Add(&((HalDLLight*)p)->light, ((HalDLLight*)p)->viewLight);
            LightsChanged();
            if (s_rtView && ((HalDLLight*)p)->light.type == 1) {
                // Its direction before light_Transform is in the world (the light matrices leave the camera out, see
                // hal_DrawNodeList); the view's camera turns it into view space.
                f32 w[3];
                ShadowSunWorld(&((HalDLLight*)p)->light.worldDir.x, w);
                f32 d[3] = {w[0], w[1], w[2]};
                if (s_viewHasCamera)
                    for (int k = 0; k < 3; k++)
                        d[k] = s_viewLens[k * 3] * w[0] + s_viewLens[k * 3 + 1] * w[1] + s_viewLens[k * 3 + 2] * w[2];
                const f32 len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (len > 0.0f) {
                    f32 toSun[3];
                    for (int k = 0; k < 3; k++)
                        toSun[k] = -d[k] / len;   // the light goes along d
                    if (p[1] && !s_viewHasSun && s_viewGroup == -1) {   // a view light, before the view's polygons
                        memcpy(s_viewSun, toSun, sizeof s_viewSun);
                        s_viewHasSun = 1;
                    } else if (p[1] && s_viewGroup >= 0 && !modern_RtHasSun(s_viewGroup)) {   // one after some of them
                        modern_RtSetSun(s_viewGroup, toSun);
                    } else if (!p[1] && s_viewGroup >= 0 && !modern_RtHasSun(s_viewGroup)) {   // an object's
                        modern_RtSetSun(s_viewGroup, toSun);
                    } else if (!p[1] && s_viewGroup == -1 && !s_viewHasSun) {
                        RtGroup();
                        if (s_viewGroup >= 0 && !modern_RtHasSun(s_viewGroup))
                            modern_RtSetSun(s_viewGroup, toSun);
                    }
                }
            }
            p += sizeof(HalDLLight);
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
            light_SetMatrix(((HalDLPointer*)p)->matrix);
            p += sizeof(HalDLPointer);
            break;
        default:
            goto done;
        }
    }
done:;
    const double statsGathered = RtStatsOn() ? StatsNow() : 0.0;
    ModernRt rt;
    if (!s_rtView || !modern_RtBuild(&rt, s_lightMode == MODERN_LIGHT_DYNAMIC))
        rt.texels = NULL;
    const double statsBuilt = RtStatsOn() ? StatsNow() : 0.0;
    if (s_terrainCount) {   // a slow mean: the terrain keeps its brightness as it comes and goes
        const f32 mean = (f32)(s_terrainSum / s_terrainCount);
        s_terrainLum = s_terrainLum < 0.0f ? mean : s_terrainLum + (mean - s_terrainLum) * 0.05f;
    }
    rt.terrainLum = s_terrainLum < 0.0f ? 0.5f : s_terrainLum;
    rt.heights = s_heightMap ? s_heights : NULL;
    rt.heightW = s_heightW;
    rt.heightH = s_heightH;
    rt.heightVersion = s_heightVersion;
    rt.heightMinX = s_heightMinX;
    rt.heightMinZ = s_heightMinZ;
    for (u32 g = 0; g < MODERN_RT_GROUPS; g++) {
        static const f32 same[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        rt.heightfield[g] = 0;
        memcpy(rt.toWorld[g], same, sizeof same);
        if (!rt.texels || !rt.lit[g] || !s_groupHasCamera[g])
            continue;
        // world -> view: v = A w + t, with A's rows c[0..2], c[3..5], c[6..8] (as the sun is turned in BeginView); back:
        // w = A^-1 (v - t). A gameplay camera is a pure turn (A^-1 = A^T), but a cutscene's, made by the game's cutscene
        // code, need not be: the transpose put the terrain's shadows on itself in the wrong place there.
        const f32* c = s_groupCamera[g];
        const double a = c[0], b = c[1], cc = c[2], d = c[3], e = c[4], f = c[5], gg = c[6], h = c[7], i = c[8];
        const double co[9] = {e * i - f * h, cc * h - b * i, b * f - cc * e, f * gg - d * i, a * i - cc * gg,
                              cc * d - a * f, d * h - e * gg, b * gg - a * h, a * e - b * d};
        const double det = a * co[0] + b * co[3] + cc * co[6];
        if (fabs(det) < 1e-12)
            continue;
        f32* m = rt.toWorld[g];
        for (int k = 0; k < 3; k++) {
            for (int j = 0; j < 3; j++)
                m[k * 4 + j] = (f32)(co[k * 3 + j] / det);
            m[k * 4 + 3] = -(m[k * 4 + 0] * c[9] + m[k * 4 + 1] * c[10] + m[k * 4 + 2] * c[11]);
        }
        if (!GROUND_SHADOWS)
            rt.heightfield[g] = s_groupTerrain[g];
        if (!rt.heights || !s_groupTerrain[g])
            continue;
        // Which way is up: the camera is above the ground.
        const f32 ground = World_GetHeight(m[3], m[11], NULL, NULL);
        rt.up[g] = m[7] >= ground ? 1.0f : -1.0f;
        rt.heightfield[g] = 1;
    }
    if (GROUND_SHADOWS)
        RtShade(&rt);
#ifdef RE_SMALL
    memcpy(rt.sunLens, s_sunLens, sizeof rt.sunLens);
#endif
    rt.sunGroup = -1;
    if (rt.texels && s_lightMode == MODERN_LIGHT_DYNAMIC)
        modern_RtSunMap(&rt);
    rt.ao = s_lens[0] != 0.0f ? s_frameAo : MODERN_AO_OFF;
    memcpy(rt.lens, s_lens, sizeof rt.lens);
    Surround(rt.surround);
    modern_Submit(s_out, s_outCount, s_draws, s_drawCount, s_lightRows, s_lightRowCount, s_lightMode, &rt);
    if (RtStatsOn())
        RtStatsFrame(statsGathered - statsStart, statsBuilt - statsGathered, StatsNow() - statsBuilt,
                     modern_RtTriCount(), rt.texels ? rt.texelCount : 0);
    hal_TimerStopRender();
    return 1;
}

#ifdef RE_VR
// VR: the frame once for each eye, straight to the headset.
u8 modern_RenderEyes(u8* dl)
{
    u8 ok = 1;
    modern_drawingEyes = 1;
    for (int e = 0; e < 2 && ok; e++) {
        s_eye = vr_Eye(e);
        s_panelCount = 0;
        ok = modern_RenderFrame(dl);
        modern_ShowEye(e);
    }
    s_eye = NULL;
    modern_drawingEyes = 0;
    return ok;
}
#endif
#endif
