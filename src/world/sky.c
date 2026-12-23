// Sky dome, clouds, moons and suns (original src/world/sky.c per the asserts; 0x004cc990..0x004cf5df).
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly (differential test
// tests/simulation/t_sky.c).
#include "re/hook.h"
#include "main/viewport.h"
#include "main/object.h"
#include "main/extern.h"
#include "main/game.h"
#include "tile_local.h"

#ifdef RE_EDITOR
RE_FUNC(0x00587390, u8, __stdcall, sky_ResourceExists, (s32 group, char* name));   // gsys_ResourceExists
#endif
#include <stdint.h>

#define SKY_C "D:\\Scoundrel\\Code\\RoguePC\\src\\world\\sky.c"

enum {
    SKY_SECTORS  = 8,           // dome slices of 45 degrees
    SKY_SEGS     = 16,          // [0..7] the model's slices, [8..15] the strips below them
    SKY_STRIPS   = 30,          // strip quads at most
    SKY_MAX_MOONS = 2,
    CLOUD_NODES  = 50,          // cloud tiles drawn at most
    CLOUD_SHAPES = 14,          // 7 textures in two colours
    CLOUD_LAYERS = 4
};
#define DOME_SCALE   18.0f
#define CLOUD_TILE   30.0f      // cloud tile size in world units

// Untextured gouraud quad (polygon record as in a model's mesh).
typedef struct SkyQuad {
    u32 flags;                  // +0x00
    u32 word1;                  // +0x04 record length and vertex index offset, as in the models
    u32 material;               // +0x08 material << 16
    u16 v[4];                   // +0x0c
    u32 rgba[4];                // +0x14
} SkyQuad;
_Static_assert(sizeof(SkyQuad) == 0x24, "SkyQuad");

// Textured quad with one colour.
typedef struct CloudQuad {
    u32 flags;                  // +0x00
    u32 word1;                  // +0x04
    u32 material;               // +0x08
    u16 v[4];                   // +0x0c
    u16 uv[4][2];               // +0x14 0x1000 = 1.0
    u8  rgba[4];                // +0x24
} CloudQuad;
_Static_assert(sizeof(CloudQuad) == 0x28, "CloudQuad");

typedef struct SkyVert {        // 8.8 fixed
    s16 x, y, z, w;
} SkyVert;

// One cloud layer: an endless 30-unit grid of which 4x4 cells around the viewer exist.
typedef struct CloudLayer {
    f32 height;                 // +0x00 relative to the dome centre
    f32 speed;                  // +0x04 parallax: layer movement per unit of viewer movement
    f32 offX, offZ;             // +0x08 viewer position inside the grid cell, 0..30
    f32 lastX, lastZ;           // +0x10 scaled viewer position of the last frame
    u8  cells[4][4];            // +0x18 [z][x] texture 0..6, 0xff = pick one when drawn
    u8  unk_28[0x10];
} CloudLayer;
_Static_assert(sizeof(CloudLayer) == 0x38, "CloudLayer");

typedef struct CloudVars {
    HalNode    nodes[CLOUD_NODES];      // +0x0000
    HalObject  objs[CLOUD_NODES];       // +0x0ed8 instances of the shapes
    HalObject  shapes[CLOUD_SHAPES];    // +0x1c20
    HalMesh    meshes[CLOUD_SHAPES];    // +0x1fd8
    CloudQuad  quads[CLOUD_SHAPES];     // +0x20b8
    u8         unk_22e8[0x25c];
    u16*       c_mat;                   // +0x2544
    u8         unk_2548[CLOUD_NODES];   // all 0xff; not read again
    u8         freeNodes[CLOUD_NODES];  // +0x257a 0, 1, 2...; not read again
    u8         numFree;                 // +0x25ac 49; not read again
    CloudLayer layers[CLOUD_LAYERS];    // +0x25b0
} CloudVars;
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(CloudVars, c_mat) == 0x2544), "CloudVars.materials");
_Static_assert(sizeof(void*) != 4 || (sizeof(CloudVars) == 0x2690), "CloudVars");

// Sky object variables (GameObj.data, its own allocation).
typedef struct SkyVars {
    u32        unk_00;          // +0x000 0
    f32        domeScale;       // +0x004 set each frame
    f32        heightOfs;       // +0x008 dome height = viewer height / heightDiv + heightOfs
    f32        heightDiv;       // +0x00c
    f32        horizonY;        // +0x010 largest y and x of the dome's quads, model units
    f32        horizonR;        // +0x014
    ModelInst* inst;            // +0x018 "sky" single instance; node.objects = the visible segments
    HalObject  seg[SKY_SEGS];   // +0x01c
    HalMesh    mesh[SKY_SEGS];  // +0x45c of seg
    SkyQuad    strips[SKY_STRIPS];      // +0x55c fog coloured quads that continue the dome
    SkyVert    stripVerts[SKY_STRIPS][4]; // +0x994 downwards to the terrain's horizon
    ModelInst* moons[SKY_MAX_MOONS];    // +0xd54
    s32        numMoons;        // +0xd5c
    HalVec3    moonDir[SKY_MAX_MOONS];  // +0xd60 Sky_SetupSun
    f32        moonScale[SKY_MAX_MOONS]; // +0xd78
    CloudVars* clouds;          // +0xd80 level 10 only
    HalVec3    lightDir;        // +0xd84 copy of the level light direction
    u32        unk_d90;
} SkyVars;
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(SkyVars, seg) == 0x1c), "SkyVars.seg");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(SkyVars, stripVerts) == 0x994), "SkyVars.stripVerts");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(SkyVars, moons) == 0xd54), "SkyVars.moons");
_Static_assert(sizeof(void*) != 4 || (sizeof(SkyVars) == 0xd94), "SkyVars");

#define g_LightDir          (world_hmap.sun[0]->pos)      // level light direction
#define kCloudVerts         RE_ARRAY(0x00602210, SkyVert) // 1x1 quad in the x/z plane
#define kCloudTilt          RE_ARRAY(0x00602230, f32)     // [4] 5, -5, 21, -21 degrees

RE_FUNC(0x00568670, void, __thiscall, sky_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568580, void, __thiscall, sky_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00568CE0, void, __fastcall, sky_QuatFromUnitAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x00569100, u32, __fastcall, sky_SphereInView, (void* view, HalMatrix* m, HalVec3* center, f32 radius, f32* outDepth));
RE_FUNC(0x00569B00, u16, __fastcall, sky_MaterialFind, (const char* name));
RE_FUNC(0x0056E960, u8, __fastcall, sky_ClearObjectViewFlags, (HalObject* obj));
RE_FUNC(0x00568020, f32, __stdcall, sky_Asin, (f32 x));
RE_FUNC(0x0059E3D0, double, __cdecl, sky_fmod, (double x, double y));
RE_FUNC(0x0059E334, double, __cdecl, sky_sin, (double x));
RE_FUNC(0x0059E094, double, __cdecl, sky_cos, (double x));
RE_FUNC(0x0059E470, int, __cdecl, sky_sprintf, (char* out, const char* fmt, ...));
RE_FUNC(0x0046C416, u16*, __cdecl, sky_TextureLoadSet, (const char* resName, const char* nameFmt, u16* ids, u16 flags, s32 shareEvery));
RE_FUNC(0x0046CA7A, u16, __cdecl, sky_GetScreenWidth, (void));
RE_FUNC(0x0046CA85, u16, __cdecl, sky_GetScreenHeight, (void));
RE_FUNC(0x0046C9B0, u32, __cdecl, sky_LevelDomeFlags, (void));      // Level_GetSkyDomeFlags
RE_FUNC(0x0046C9C5, u32, __cdecl, sky_LevelStripFlags, (void));     // Level_GetSkyStripFlags
RE_FUNC(0x0046C9DA, f32, __cdecl, sky_LevelHeightOfs, (void));      // Level_GetSkyHeightOfs
RE_FUNC(0x0046C9EF, f32, __cdecl, sky_LevelHeightDiv, (void));      // Level_GetSkyHeightDiv
RE_FUNC(0x0046CA4A, void, __cdecl, sky_LevelHorizonColor, (u32* color)); // Level_GetHorizonColor
RE_FUNC(0x0046CA64, s16, __cdecl, sky_LevelStripDepth, (void));     // Level_GetSkyStripDepth
RE_FUNC(0x0046F260, void, __cdecl, sky_FrameToMatrix, (HalMatrix* out, ObjFrame* f, f32 scale));
RE_FUNC(0x0046F44C, void, __cdecl, sky_FrameFromMatrix, (ObjFrame* out, HalMatrix* m));
RE_FUNC(0x0046F4C8, void, __cdecl, sky_FrameOrthonormalize, (ObjFrame* f));
RE_FUNC(0x0046FA6C, void, __cdecl, sky_ModelLoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004706D7, ModelInst*, __cdecl, sky_ModelCreateInst, (const char* name));
RE_FUNC(0x004710E0, void, __cdecl, sky_ModelFreeInst, (ModelInst* inst));
RE_FUNC(0x0047136C, ModelDef*, __cdecl, sky_ModelFindPooledDef, (const char* name));
RE_FUNC(0x00471D89, void, __cdecl, sky_ModelSetDrawFlags, (ModelInst* inst, void* objList, u32 set, u32 clear));

static HalNode* InstNode(ModelInst* inst)
{
    return (HalNode*)inst->nodes;
}

static void PushNode(HalNode** list, HalNode* node)
{
    node->next = *list;
    if (node->next != NULL)
        node->next->prev = node;
    node->prev = NULL;
    *list = node;
}

static void InitMesh(HalMesh* m, u32* polys, u32 count)
{
    m->prev = NULL;
    m->next = NULL;
    m->polys = polys;
    m->numPolys = count;
}

// 0x004cd254: level 10 (no terrain): 14 cloud quads (7 textures, the second set darker), 50 nodes to
// place them with and 4 layers: two near the dome centre, two further away that move at half speed.
void __cdecl Sky_LoadClouds(SkyVars* sv)
{
    CloudVars* cv = gsys_malloc(sizeof(CloudVars), 0);
    sv->clouds = cv;
    if (cv == NULL)
        Assert_Fail("cv != NULL", SKY_C, 0x78);
    cv->c_mat = sky_TextureLoadSet("gnrc_stuff/tl_clouds", NULL, NULL, 0, 0);
    if (cv->c_mat == NULL)
        Assert_Fail("cv->c_mat != NULL", SKY_C, 0x7a);

    for (s32 i = 0; i < CLOUD_NODES; i++) {
        HalNode* node = &cv->nodes[i];
        HalObject* o = &cv->objs[i];
        node->children = NULL;
        node->parent = NULL;
        node->prev = NULL;
        node->next = NULL;
        node->objects = o;
        node->unk_14 = 0;
        o->prev = NULL;
        o->next = NULL;
        o->source = NULL;           // the shape, set when drawn
        o->flags = HALOBJ_INSTANCE;
        o->fogDist = 0.0f;
        o->lights = NULL;
        o->numVerts = 4;
        o->numNormals = 0;
        o->prims = NULL;
        o->verts = kCloudVerts;
        o->normals = NULL;
        sky_ClearObjectViewFlags(o);
        cv->unk_2548[i] = 0xff;
        cv->freeNodes[i] = (u8)i;
    }

    for (s32 i = 0; i < CLOUD_SHAPES; i++) {
        HalObject* o = &cv->shapes[i];
        CloudQuad* q = &cv->quads[i];
        cv->objs[i].prev = NULL;     // [sic] the shape's own prev stays uninitialised
        o->next = NULL;
        o->source = NULL;
        o->flags = 0x02970000 | HALOBJ_CACHE;
        o->fogDist = 0.0f;
        o->lights = NULL;
        o->numVerts = 4;
        o->numNormals = 0;
        o->prims = &cv->meshes[i];
        o->verts = kCloudVerts;
        o->normals = NULL;
        sky_ClearObjectViewFlags(o);
        InitMesh(&cv->meshes[i], (u32*)q, 1);

        q->word1 = 0x0a0c9005;
        q->flags = HALPOLY_TRANSLUCENT | HALPOLY_TEXTURED | HALPOLY_QUAD | HALPOLY_ONE_SIDED;
        q->material = (u32)cv->c_mat[i % 7] << 16;
        q->v[0] = 0;
        q->v[3] = 1;
        q->v[2] = 2;
        q->v[1] = 3;
        q->uv[0][0] = 0;
        q->uv[0][1] = 0;
        q->uv[3][0] = 0x1000;
        q->uv[3][1] = 0;
        q->uv[2][0] = 0x1000;
        q->uv[2][1] = 0x1000;
        q->uv[1][0] = 0;
        q->uv[1][1] = 0x1000;
        if (i < 7) {
            q->rgba[0] = 0xc3;
            q->rgba[1] = 0xa3;
            q->rgba[2] = 0x77;
        } else {
            q->rgba[0] = 0xb6;
            q->rgba[1] = 0x8c;
            q->rgba[2] = 0x57;
        }
        q->rgba[3] = 0xff;
    }

    for (s32 l = 0; l < CLOUD_LAYERS; l++) {
        CloudLayer* layer = &cv->layers[l];
        layer->height = l == 0 ? 5.0f : l == 1 ? -5.0f : l == 2 ? 15.0f : -15.0f;
        layer->speed = l == 0 || l == 1 ? 1.0f : 0.5f;
        layer->offZ = 0.0f;
        layer->offX = 0.0f;
        layer->lastZ = 0.0f;
        layer->lastX = 0.0f;
        for (s32 i = 0; i < 16; i++)
            ((u8*)layer->cells)[i] = 0xff;
    }
    cv->numFree = CLOUD_NODES - 1;
}
RE_HOOK(0x004CD254, Sky_LoadClouds);

// Moves the viewer inside the layer's grid; when he leaves the cell, the 4x4 cells shift by one and
// the new row or column gets new clouds.
static void Cloud_ScrollLayer(CloudLayer* layer, const HalVec3* centre)
{
    f32 off = AsF32(centre->x * layer->speed - layer->lastX + layer->offX);
    layer->offX = off;
    if (!(off >= 0.0f)) {
        layer->offX = (f32)(30.0 - sky_fmod(-off, 30.0));
        for (s32 z = 0; z < 4; z++) {
            for (s32 x = 3; x > 0; x--)
                layer->cells[z][x] = layer->cells[z][x - 1];
            layer->cells[z][0] = 0xff;
        }
    } else if (off > 30.0f) {
        layer->offX = (f32)sky_fmod(off, 30.0);
        for (s32 z = 0; z < 4; z++) {
            for (s32 x = 1; x < 4; x++)
                layer->cells[z][x - 1] = layer->cells[z][x];
            layer->cells[z][3] = 0xff;
        }
    }
    layer->lastX = centre->x * layer->speed;

    off = AsF32(centre->z * layer->speed - layer->lastZ + layer->offZ);
    layer->offZ = off;
    if (!(off >= 0.0f)) {
        layer->offZ = (f32)(30.0 - sky_fmod(-off, 30.0));
        for (s32 z = 3; z > 0; z--)
            for (s32 x = 0; x < 4; x++)
                layer->cells[z][x] = layer->cells[z - 1][x];
        for (s32 x = 0; x < 4; x++)
            layer->cells[0][x] = 0xff;
    } else if (off > 30.0f) {
        layer->offZ = (f32)sky_fmod(off, 30.0);
        for (s32 z = 1; z < 4; z++)
            for (s32 x = 0; x < 4; x++)
                layer->cells[z - 1][x] = layer->cells[z][x];
        for (s32 x = 0; x < 4; x++)
            layer->cells[3][x] = 0xff;
    }
    layer->lastZ = centre->z * layer->speed;
}

// 0x004cd807: draws the visible cells of the 4 cloud layers around `centre` (the dome centre). The
// layers lean towards the view direction: by kCloudTilt degrees for a level view, less the steeper it is
// (not at all from |fwd.y| >= 0.999). At most 50 cells in all.
void __cdecl Sky_DrawClouds(HalNode** nodes, HalView* view, SkyVars* sv, ObjFrame* cam, HalVec3* centre)
{
    CloudVars* cv = sv->clouds;
    s32 used = 0;
    for (s32 l = 0; l < CLOUD_LAYERS; l++) {
        CloudLayer* layer = &cv->layers[l];
        f32 y = AsF32(centre->y + layer->height);
        Cloud_ScrollLayer(layer, centre);

        f32 tilt;
        HalMatrix lean;
        double steep = crt_fabs(cam->fwd.y);
        if (!(steep >= 0.999f)) {
            tilt = AsF32(1.0f - sky_Asin((f32)steep) * 0.63661975f);         // 2 / pi
            tilt = AsF32((f32)((1.0 - sky_sin((0.5f - tilt) * 3.1415927f)) * 0.5));
            HalVec3 dir;
            dir.x = cam->fwd.x;
            dir.y = 0.0f;
            dir.z = cam->fwd.z;
            hal_VecNormalize(&dir);
            HalVec3 axis;
            axis.x = dir.z;
            axis.y = 0.0f;
            axis.z = -dir.x;
            HalQuat q;
            sky_QuatFromUnitAxisAngle(&q, &axis, kCloudTilt[l] * tilt);
            hal_QuatToMtx(&q, &lean);
            sky_MtxAddTranslation(&lean, cam->pos.x, cam->pos.y, cam->pos.z);
        } else {
            tilt = 0.0f;
        }

        f32 cellZ = -CLOUD_TILE;
        for (s32 i = 0; i < 16 && used < CLOUD_NODES; cellZ += CLOUD_TILE) {
            f32 cellX = -CLOUD_TILE;
            for (s32 x = 0; x < 4; x++, i++, cellX += CLOUD_TILE) {
                u8* cell = &layer->cells[0][i];
                if (*cell == 0xff)
                    *cell = (u8)(crt_rand() % 7);
                HalVec3 pos;
                pos.x = centre->x - layer->offX + cellX;
                pos.y = y;
                pos.z = centre->z - layer->offZ + cellZ;
                if ((u8)sky_SphereInView(view, NULL, &pos, CLOUD_TILE, NULL) == 0)
                    continue;
                HalNode* node = &cv->nodes[used];
                cv->objs[used].source = &cv->shapes[l > 2 ? *cell + 7 : *cell];
                sky_MtxSetScale(&node->local, CLOUD_TILE, 1.0f, CLOUD_TILE);
                sky_MtxAddTranslation(&node->local, pos.x, pos.y, pos.z);
                if (tilt < 0.0f || tilt > 0.0f) {
                    sky_MtxAddTranslation(&node->local, -cam->pos.x, -cam->pos.y, -cam->pos.z);
                    hal_MtxMul(&lean, &node->local, &node->local);
                }
                PushNode(nodes, node);
                used++;
                if (used >= CLOUD_NODES)
                    break;
            }
        }
    }
}
RE_HOOK(0x004CD807, Sky_DrawClouds);

// Polygon records of a model mesh: the byte length and the place of the vertex indices are in word 1.
static u32 PolySize(const u32* poly)
{
    return (poly[1] & 0x3f000000) >> 22;
}

static u16* PolyVerts(u32* poly)
{
    return (u16*)((u8*)poly + ((poly[1] & 0x00fc0000) >> 16));
}

enum { POLY_QUAD = 8 };

static int crt_abs(int v)
{
    return v < 0 ? -v : v;
}

// 0x004cdf16: cuts the "sky" model into 8 slices of 45 degrees by the direction of each polygon (the middle
// of the edge between its vertices 1 and 2, halved towards vertex 0), so that only the slices in view
// are drawn (Sky_SunAngle). The slices' polygons are regrouped in place, in the model's own memory.
// Under each quad at the bottom of the dome (the largest y, horizonY) hangs a strip quad from the
// horizon colour to the fog colour, Level_GetSkyStripDepth units high; it belongs to segment slice + 8. Level 10
// has no strips.
// The original also looks up the material "sky_horizon" here and does not use it.
void __cdecl Sky_BuildDome(SkyVars* sv)
{
    s32 maxY = -20000;
    s32 maxX = -20000;
    u32 domeFlags = sky_LevelDomeFlags() | HALOBJ_CACHE | HALOBJ_NOFOG | HALOBJ_NOZWRITE | HALOBJ_FIXEDDEPTH |
                    HALOBJ_UNLIT | HALOBJ_UNK_200000;
    u32 stripFlags = sky_LevelStripFlags() | HALOBJ_CACHE | HALOBJ_NOFOG | HALOBJ_NOZWRITE | HALOBJ_FIXEDDEPTH |
                    HALOBJ_UNLIT | HALOBJ_UNK_200000;
    u32 horizonColor;
    sky_LevelHorizonColor(&horizonColor);
    ModelDef* def = sky_ModelFindPooledDef("sky");
    HalObject* model = ((HalNode*)def->root)->objects;
    HalMesh* mesh = model->prims;
    SkyVert* verts = model->verts;
    sky_MaterialFind("sky_horizon");

    u16* pie_faces[SKY_SEGS];   // byte offsets of the segment's polygons
    u16 count[SKY_SEGS];
    for (s32 i = 0; i < SKY_SEGS; i++) {
        pie_faces[i] = gsys_malloc(mesh->numPolys * 2, 0);
        if (pie_faces[i] == NULL)
            Assert_Fail("pie_faces[i] != NULL", SKY_C, 0x182);
        count[i] = 0;
    }

    u32* poly = mesh->polys;
    for (u32 i = 0; i < mesh->numPolys; i++) {
        u16* idx = PolyVerts(poly);
        if (poly[0] & POLY_QUAD) {
            for (s32 k = 0; k < 4; k++) {
                if (verts[idx[k]].y > maxY)
                    maxY = verts[idx[k]].y;
                if (verts[idx[k]].x > maxX)
                    maxX = verts[idx[k]].x;
            }
        }
        poly = (u32*)((u8*)poly + PolySize(poly));
    }
    sv->horizonY = (f32)maxY / 256.0f;
    sv->horizonR = (f32)maxX / 256.0f;

    s32 numStrips = 0;
    u16 ofs = 0;
    poly = mesh->polys;
    for (u32 i = 0; i < mesh->numPolys; i++) {
        u16* idx = PolyVerts(poly);
        const SkyVert* v0 = &verts[idx[0]];
        const SkyVert* v1 = &verts[idx[1]];
        const SkyVert* v2 = &verts[idx[2]];
        s16 x = (s16)(v0->x + (v1->x + v2->x - v0->x * 2) / 2);
        s16 z = (s16)(v0->z + (v1->z + v2->z - v0->z * 2) / 2);
        s32 slice = Ftol(Math_Atan2(x, z) / 0.7853982f) & 7;    // pi / 4
        pie_faces[slice][count[slice]] = ofs;
        count[slice]++;
        if ((poly[0] & POLY_QUAD) && numStrips < SKY_STRIPS) {
            for (s32 k = 0; k < 4; k++) {
                if (crt_abs(maxY - verts[idx[k]].y) < 10) {
                    pie_faces[slice + 8][count[slice + 8]] = ofs;
                    count[slice + 8]++;
                    numStrips++;
                    break;
                }
            }
        }
        ofs += (u16)PolySize(poly);
        poly = (u32*)((u8*)poly + PolySize(poly));
    }

    u8* nf = gsys_malloc(ofs, 0);
    if (nf == NULL)
        Assert_Fail("nf != NULL", SKY_C, 0x1bf);
    hal_MemCopy(nf, mesh->polys, ofs);
    u16 stripDepth = (u16)sky_LevelStripDepth();

    s32 n = 0;
    poly = mesh->polys;
    for (s32 i = 0; i < SKY_SEGS; i++) {
        HalObject* seg = &sv->seg[i];
        hal_MemCopy(seg, ((HalNode*)def->root)->objects, sizeof(HalObject));
        seg->next = NULL;
        seg->prev = NULL;
        seg->flags = i < SKY_SECTORS ? domeFlags : stripFlags;
        seg->fogDist = 1.0f;
        seg->prims = &sv->mesh[i];
        sky_ClearObjectViewFlags(seg);
        InitMesh(&sv->mesh[i], poly, count[i]);
        if (i < SKY_SECTORS) {
            for (s32 j = 0; j < count[i]; j++) {
                u32* src = (u32*)(nf + pie_faces[i][j]);
                hal_MemCopy(poly, src, PolySize(src));
                poly = (u32*)((u8*)poly + PolySize(poly));
            }
            continue;
        }
        sv->mesh[i].polys = (u32*)&sv->strips[n];
        seg->verts = sv->stripVerts[n];
        if (g_CurrentLevelId == LEVEL_TALORAAN) {
            sv->mesh[i].numPolys = 0;
            continue;
        }
        s32 j;
        for (j = 0; j < count[i]; j++, n++) {
            u16* idx = PolyVerts((u32*)(nf + pie_faces[i][j]));
            SkyQuad* q = &sv->strips[n];
            SkyVert* v = sv->stripVerts[n];
            q->word1 = 0x090c5000;
            q->material = 0;
            q->flags = HALPOLY_QUAD | HALPOLY_COLOURS | HALPOLY_ONE_SIDED;
            q->rgba[0] = *(u32*)g_WorldFogColor;
            q->rgba[1] = *(u32*)g_WorldFogColor;
            q->rgba[2] = horizonColor;
            q->rgba[3] = horizonColor;
            q->v[0] = (u16)(j * 4 + 3);
            q->v[1] = (u16)(j * 4 + 2);
            q->v[2] = (u16)(j * 4 + 1);
            q->v[3] = (u16)(j * 4);
            for (s32 k = 0; k < 4; k++) {
                if (crt_abs(maxY - verts[idx[k]].y) < 10) {
                    v[3] = verts[idx[k]];
                    v[0] = v[3];
                    v[2] = verts[idx[k + 1]];   // [sic] k = 3 reads the u16 after the indices
                    v[1] = v[2];
                    v[2].y += stripDepth;
                    v[3].y += stripDepth;
                    break;
                }
            }
        }
        seg->numVerts = (u32)j * 4;
    }
    gsys_free(nf);
    for (s32 i = 0; i < SKY_SEGS; i++)
        gsys_free(pie_faces[i]);
}
RE_HOOK(0x004CDF16, Sky_BuildDome);

// 0x004cea38: direction of a moon/sun model: opposite the level light direction horizontally,
// raised so that its slope is 1/scale below the horizon (y is down), then rotated by
// (rx, rz, ry) degrees in that order. Quirk kept: the "no horizontal direction" test checks x
// twice (z is never tested), so a light along z alone also gets x = 1.
void __cdecl Sky_SetupSun(HalVec3* out, f32 scale, f32 rx, f32 ry, f32 rz)
{
    HalVec3* light = &g_LightDir;
    HalVec3 dir;
    dir.x = -light->x;
    dir.z = -light->z;
    if (dir.x == 0.0f && dir.x == 0.0f)
        dir.x = 1.0f;
    dir.y = (f32)(-crt_sqrt((double)(dir.x * dir.x + dir.z * dir.z)) / scale);
    hal_VecNormalize(&dir);
    HalMatrix m;
    sky_MtxSetScale(&m, 18.0f, 18.0f, 18.0f);
    hal_MtxRotateX(&m, rx);
    hal_MtxRotateZ(&m, rz);
    hal_MtxRotateY(&m, ry);
    hal_MtxRotateVector(&m, &dir, out);
}
RE_HOOK(0x004CEA38, Sky_SetupSun);

// 0x004ce8d0: links the dome segments the camera can see into the dome's object list: the
// 45-degree sector of the view heading and two on each side, or all 8 when the view is
// steeper than |fwd.y| > 0.7. Each sector contributes seg[k] then seg[k + 8]; the chain is
// doubly linked (prev is the back link).
void __cdecl Sky_SunAngle(ObjFrame* cam, SkyVars* sv)
{
    s32 first, last;
    if (crt_fabs((double)cam->fwd.y) > 0.7) {
        first = 0;
        last = 7;
    } else {
        f32 a = Math_Atan2(cam->fwd.x, cam->fwd.z);
        first = ((s32)(a / 0.7853982f) & 7) - 2;
        last = first + 4;
    }
    for (s32 i = first; i <= last; i++) {
        s32 k = i & 7;
        sv->seg[k].prev = (i == first) ? NULL : &sv->seg[((i - 1) & 7) + 8];
        sv->seg[k].next = &sv->seg[k + 8];
        sv->seg[k + 8].prev = &sv->seg[k];
        sv->seg[k + 8].next = (i == last) ? NULL : &sv->seg[(i + 1) & 7];
    }
    sv->inst->nodes[0].objects = &sv->seg[first & 7];
}
RE_HOOK(0x004CE8D0, Sky_SunAngle);

static s32 ClampTo(s32 v, s32 lo, s32 end)
{
    if (v < lo)
        return lo;
    if (v >= end)
        return end - 1;
    return v;
}

// Rounds up to a multiple of 4 pixels (wraps at 65536).
static s32 AlignUp4(s32 v)
{
    if (v & 3)
        v = (v + 4) & 0xfffc;
    return v;
}

static s32 Min(s32 a, s32 b) { return a < b ? a : b; }
static s32 Max(s32 a, s32 b) { return a > b ? a : b; }

static void SetRect(ClearRect* r, s32 x0, s32 y0, s32 x1, s32 y1)
{
    r->x0 = (u16)x0;
    r->y0 = (u16)y0;
    r->x1 = (u16)x1;
    r->y1 = (u16)y1;
}

// 0x004ceb01 (was Sky_DrawSunFlare): adds two clear rectangles that cover the ground side of the
// screen below the horizon, so that the fog colour shows where neither the sky nor the terrain is
// drawn. Three points of the dome's lower edge, ahead and 25 degrees to each side, give the horizon
// line on the screen; the screen is split at its middle point into left and right rectangles, or
// into top and bottom ones when the view is rolled by more than 45 degrees. A margin (screen
// height / 30 or width / 20) moves them into the sky. Nothing when looking steeply up or down.
// [sic] In the rolled case the middle x moves by the vertical margin.
void __cdecl Sky_AddClearRects(DrawMsgArgs* msg, SkyVars* sv, ObjFrame* cam)
{
    s32 marginY = sky_GetScreenHeight() / 30;
    s32 marginX = sky_GetScreenWidth() / 20;
    f32 radius = AsF32((f32)(crt_sqrt(sv->horizonR * sv->horizonR + sv->horizonY * sv->horizonY) * sv->domeScale));
    HalVec3 dir;
    dir.x = cam->fwd.x;
    dir.y = 0.0f;
    dir.z = cam->fwd.z;
    double rawLen = crt_sqrt(dir.x * dir.x + dir.z * dir.z);
    f32 len = AsF32((f32)rawLen);
    if (!(rawLen >= 0.5f))
        return;
    dir.x = dir.x / len;
    dir.y = sv->horizonY / sv->horizonR / len;
    dir.z = dir.z / len;
    hal_VecNormalize(&dir);
    dir.x = dir.x * radius;
    dir.y = dir.y * radius;
    dir.z = dir.z * radius;

    HalView* view = msg->view;
    HalMatrix* viewMtx = &view->matrix;
    volatile double c = sky_cos(view->fovDeg * 0.008726646f);      // pi / 360
    f32 zoom = AsF32((f32)(c / sky_sin(AsF32(view->fovDeg * 0.008726646f))));
    volatile HalVec3 p[3];      // screen position (-1..1 from the centre) and depth
    for (s32 i = 0; i < 3; i++) {
        HalMatrix m;
        hal_MtxSetRotY(&m, i == 0 ? -25.0f : i == 2 ? 25.0f : 0.0f);
        HalVec3* pos = &InstNode(sv->inst)->local.t;
        sky_MtxAddTranslation(&m, pos->x, pos->y, pos->z);
        HalVec3 world, v;
        hal_MtxTransformPoint(&m, &dir, &world);
        hal_MtxTransformPoint(viewMtx, &world, &v);
#ifdef RE_ENHANCEMENTS
        p[i].x = v.x * zoom / v.z / g_halAspect;   // g_halAspect
#else
        p[i].x = v.x * zoom / v.z * 0.75f;
#endif
        p[i].y = v.y * zoom / v.z;
        p[i].z = v.z;
    }

    ClearRect* r = &msg->clear->rects[msg->clear->count];
    s32 w = view->width;
    s32 h = view->height;
    s32 x = Ftol((long double)(w / 2) + (long double)(w / 2) * p[1].x);
    s32 y = Ftol((long double)(h / 2) + (long double)(h / 2) * p[1].y);
    if (!(crt_fabs(viewMtx->m[3]) >= crt_fabs(viewMtx->m[4]))) {
        x = AlignUp4(x);
        s32 left = Ftol((long double)y - (long double)x * (((long double)p[1].y - p[0].y) / ((long double)p[1].x - p[0].x)));
        s32 right = Ftol((long double)y + (long double)(w - x) * (((long double)p[2].y - p[1].y) / ((long double)p[2].x - p[1].x)));
        s32 top = view->centerY - h / 2;
        s32 bottom = view->centerY + h / 2;
        if (!(p[0].x >= p[2].x)) {
            y = ClampTo(y - marginY, top, bottom);
            right = ClampTo(right - marginY, top, bottom);
            left = ClampTo(left - marginY, top, bottom);
            s32 lowest = bottom - h / 10;
            left = Min(left, lowest);
            right = Min(right, lowest);
            SetRect(&r[0], x, Min(right, y), w - 1, bottom - 1);
            SetRect(&r[1], 0, Min(left, y), x - 1, bottom - 1);
        } else {                // upside down
            y = ClampTo(y + marginY, top, bottom);
            right = ClampTo(right + marginY, top, bottom);
            left = ClampTo(left + marginY, top, bottom);
            s32 highest = top + h / 10;
            left = Max(left, highest);
            right = Max(right, highest);
            SetRect(&r[0], x, top, w - 1, Max(right, y));
            SetRect(&r[1], 0, top, x - 1, Max(left, y));
        }
    } else {
        s32 atTop = Ftol((long double)x - (long double)y * (((long double)p[1].x - p[0].x) / ((long double)p[1].y - p[0].y)));
        s32 atBottom = Ftol((long double)x + (long double)(h - y) * (((long double)p[2].x - p[1].x) / ((long double)p[2].y - p[1].y)));
        if (!(p[0].y >= p[2].y)) {      // ground on the left
            x = AlignUp4(ClampTo(x + marginY, 0, w));
            atTop = AlignUp4(ClampTo(atTop + marginX, 0, w));
            atBottom = AlignUp4(ClampTo(atBottom + marginX, 0, w));
            SetRect(&r[0], 0, 0, Max(atTop, x) - 1, y);
            SetRect(&r[1], 0, y + 1, Max(atBottom, x) - 1, h - 1);
        } else {
            x = ClampTo(x - marginY, 0, w) & 0xfffc;
            atTop = ClampTo(atTop - marginX, 0, w) & 0xfffc;
            atBottom = ClampTo(atBottom - marginX, 0, w) & 0xfffc;
            SetRect(&r[0], Min(atTop, x), 0, w - 1, y);
            SetRect(&r[1], Min(atBottom, x), y + 1, w - 1, h - 1);
        }
    }
    msg->clear->count += 2;
}
RE_HOOK(0x004CEB01, Sky_AddClearRects);

// Loads the moon (or sun) model `name` as moon i.
static void Sky_AddMoon(SkyVars* sv, s32 i, const char* name, const char* expr, s32 line)
{
    sv->moons[i] = sky_ModelCreateInst(name);
    if (sv->moons[i] == NULL)
        Assert_Fail(expr, SKY_C, line);
}

static void Sky_Create(GameObj* obj)
{
    SkyVars* sv = gsys_malloc(sizeof(SkyVars), 0);
    obj->data = sv;
    if (sv == NULL)
        Assert_Fail("sv != NULL", SKY_C, 0x332);

    // Sky model of the level: "level/sky_0".."sky_9", "sky_a"...; some levels share one.
    s32 level = g_GameInfo.level;
    if (g_InFrontend && level == LEVEL_TEST)
        level = LEVEL_MOS_EISLEY;
    if (g_InFrontend && g_MedalCutscene)
        level = LEVEL_BONUS_2;
    switch (level) {
    case LEVEL_KESSEL_2:    level = LEVEL_KESSEL_1; break;
    case LEVEL_BONUS_1: level = LEVEL_MOS_EISLEY; break;
    case LEVEL_BONUS_2: level = LEVEL_JADE_MOON; break;
    }
    char name[48];
    sky_sprintf(name, "level/sky_%c", level < 10 ? level + '0' : level + 'a' - 10);
#ifdef RE_EDITOR
    {   // Not original: a level with no sky of its own (the test level, 0x13) has Mos Eisley's, as the front end gives it.
        char hmt[56];
        sky_sprintf(hmt, "%s_HMT", name);
        if (sky_ResourceExists(g_LevelResGroup, hmt) != 1)
            sky_sprintf(name, "level/sky_0");
    }
#endif
    sky_ModelLoadPackage(name, NULL, 0, 0);
    sv->inst = sky_ModelCreateInst("sky");
    if (sv->inst == NULL)
        Assert_Fail("sv->inst != NULL", SKY_C, 0x34b);
    Sky_BuildDome(sv);

    if (g_InFrontend && g_MedalCutscene) {
        sv->heightOfs = 7.0f;
        sv->heightDiv = 1.5f;
    } else {
        sv->heightOfs = sky_LevelHeightOfs() * 18.0f / 18.0f;
        sv->heightDiv = sky_LevelHeightDiv() * 18.0f / 18.0f;
    }
    sv->unk_00 = 0;
    sv->numMoons = 0;
    sv->clouds = NULL;
    switch ((s32)g_CurrentLevelId) {
    case LEVEL_TALORAAN:
        Sky_LoadClouds(sv);
        break;
    case LEVEL_JADE_MOON:
        sky_ModelLoadPackage("gnrc_stuff/jade_moon", NULL, 0, 0);
        Sky_AddMoon(sv, 0, "jade_moon", "sv->moons[0] != NULL", 0x36e);
        Sky_SetupSun(&sv->moonDir[0], 2.0f, 0.0f, 0.0f, 13.0f);
        sv->moonScale[0] = 2.0f;
        sky_ModelSetDrawFlags(sv->moons[0], NULL, HALOBJ_NOFOG | HALOBJ_NOZTEST | HALOBJ_NOZWRITE | HALOBJ_QUALITY(1), 0);
        sv->numMoons = 1;
        break;
    case LEVEL_MOS_EISLEY:
    case LEVEL_BONUS_1:
        sky_ModelLoadPackage("gnrc_stuff/tat_sun", NULL, 0, 0);
        Sky_AddMoon(sv, 0, "tat_sun", "sv->moons[0] != NULL", 0x379);
        Sky_SetupSun(&sv->moonDir[0], 1.8f, 0.0f, 0.0f, 0.0f);
        sv->moonScale[0] = 1.4f;
        sky_ModelSetDrawFlags(sv->moons[0], NULL, HALOBJ_NOFOG | HALOBJ_NOZTEST | HALOBJ_NOZWRITE | HALOBJ_QUALITY_BOTH(4), 0);
        Sky_AddMoon(sv, 1, "tat_sun2", "sv->moons[1] != NULL", 0x37f);
        Sky_SetupSun(&sv->moonDir[1], 1.8f, -10.0f, 15.0f, 0.0f);
        sv->moonScale[1] = 1.5f;
        sky_ModelSetDrawFlags(sv->moons[1], NULL, HALOBJ_NOFOG | HALOBJ_NOZTEST | HALOBJ_NOZWRITE | HALOBJ_QUALITY_BOTH(4), 0);
        sv->numMoons = 2;
        break;
    case LEVEL_BARKHESH:
        sky_ModelLoadPackage("gnrc_stuff/bark_moon", NULL, 0, 0);
        Sky_AddMoon(sv, 0, "moon", "sv->moons[0] != NULL", 0x389);
        Sky_SetupSun(&sv->moonDir[0], 1.8f, 5.0f, 30.0f, 0.0f);
        sv->moonScale[0] = 1.0f;
        sky_ModelSetDrawFlags(sv->moons[0], NULL, HALOBJ_NOFOG | HALOBJ_NOZTEST | HALOBJ_NOZWRITE, 0);
        sv->numMoons = 1;
        break;
    }
    sv->lightDir = g_LightDir;
    sv->unk_d90 = 0;
}

static void Sky_Draw(SkyVars* sv, DrawMsgArgs* msg)
{
    ObjFrame cam;
    sky_FrameFromMatrix(&cam, &g_ViewCamera->view);
    if (sv->inst == NULL)
        return;
    sv->domeScale = DOME_SCALE;
    for (s32 i = 0; i < SKY_SEGS; i++)
        sv->seg[i].fogDist = msg->view->zFar - 0.2f;

    // The dome follows the viewer, but only partly in height.
    HalVec3 centre;
    centre.x = cam.pos.x;
    centre.y = AsF32(cam.pos.y / sv->heightDiv + sv->heightOfs);
    centre.z = cam.pos.z;

    for (s32 i = 0; i < sv->numMoons; i++) {
        HalNode* node = InstNode(sv->moons[i]);
        ObjFrame moon;          // faces the viewer
        moon.pos.x = AsF32(centre.x + sv->moonDir[i].x);
        moon.pos.y = AsF32(centre.y + sv->moonDir[i].y);
        moon.pos.z = AsF32(centre.z + sv->moonDir[i].z);
        moon.fwd.x = -(moon.pos.x - cam.pos.x);
        moon.fwd.y = -(moon.pos.y - cam.pos.y);
        moon.fwd.z = -(moon.pos.z - cam.pos.z);
        if (g_CurrentLevelId == LEVEL_MOS_EISLEY) {
            moon.up = cam.up;   // Tatooine's suns stay upright on the screen
        } else {
            moon.up.x = 0.0f;
            moon.up.y = 1.0f;
            moon.up.z = 0.0f;
        }
        sky_FrameOrthonormalize(&moon);
        sky_FrameToMatrix(&node->local, &moon, sv->moonScale[i]);
        PushNode(msg->drawList[VPLIST_FIRST], node);
    }
    if (sv->clouds != NULL)
        Sky_DrawClouds(msg->drawList[VPLIST_FIRST], msg->view, sv, &cam, &centre);

    HalNode* dome = InstNode(sv->inst);
    sky_MtxSetScale(&dome->local, sv->domeScale, sv->domeScale, sv->domeScale);
    sky_MtxAddTranslation(&dome->local, centre.x, centre.y, centre.z);
    Sky_SunAngle(&cam, sv);
    Sky_AddClearRects(msg, sv, &cam);
    PushNode(msg->drawList[VPLIST_FIRST], dome);     // in front of the moons and clouds in the list
}

// 0x004cc990: the sky object, created by World_Handler. Message 1 loads the level's sky, 2 frees the models
// and clouds (not the variables), 4 draws.
s32 __cdecl Sky_Handler(GameObj* obj, s16 msg, void* data)
{
    SkyVars* sv = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
        Sky_Create(obj);
        break;
    case MSG_DESTROY:
        for (s32 i = 0; i < sv->numMoons; i++)
            sky_ModelFreeInst(sv->moons[i]);
        sky_ModelFreeInst(sv->inst);
        if (sv->clouds != NULL) {
            gsys_free(sv->clouds->c_mat);
            gsys_free(sv->clouds);
        }
        break;
    case MSG_DRAW:
        Sky_Draw(sv, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004CC990, Sky_Handler);
