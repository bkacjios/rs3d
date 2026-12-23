// main/sfx_obj.c (funcmap name): detachable pieces, camera relative random directions and engine glows, 00481377-004876b9.
#include "sfx_local.h"
#include "sfx_vars.h"
#include "main/snd.h"
#include "world/level_actors.h"
#include "main/game_flags.h"

#define SFX_EMBER_HANDLER_ADDR ((void*)RE_CODE(0x00483DEC))

// 00486c70: world matrix of a node: product of the local matrices up to the root (ping-pong between two buffers).
void __cdecl SfxObj_GetWorldMatrix(void* nodePtr, HalMatrix* out)
{
    ModelNode* node = nodePtr;
    HalMatrix buf[2];
    s32 n = 0;
    if (!node->parent) {
        hal_MemCopy(out, &node->local, 0x30);
        return;
    }
    HalMatrix* acc = &node->local;
    for (;;) {
        node = node->parent;
        if (!node) break;
        HalMatrix* t;
        if (node->parent) {
            n++;
            t = &buf[n & 1];
        } else {
            t = out;
        }
        hal_MtxMul(&node->local, acc, t);
        acc = t;
    }
}
RE_HOOK(0x00486C70, SfxObj_GetWorldMatrix);

// 00486cfe: random unit direction (negated Y axis of a random rotation); the tilt is rand() % range degrees.
void __cdecl SfxObj_RandomDir(HalVec3* out, s16 range)
{
    HalMatrix m;
    hal_MtxSetRotX(&m, (f32)(crt_rand() % range));
    hal_MtxRotateY(&m, (f32)crt_rand());
    out->x = -m.m[1];
    out->y = -m.m[4];
    out->z = -m.m[7];
}
RE_HOOK(0x00486CFE, SfxObj_RandomDir);

// 00487627: defaults of a detached piece: random direction (x4), gravity 8, spin limit 360.
void __cdecl SfxObj_InitDetachParams(void* params)
{
    SfxDetachParams* p = params;
    SfxObj_RandomDir(&p->vel, 0x2d);
    p->vel.x = p->vel.x * 4.0f;
    p->vel.y = p->vel.y * 4.0f;
    p->vel.z = p->vel.z * 4.0f;
    p->gravity = 8.0f;
    p->spin = 360.0f;
    p->bounce = 0.5f;
    p->life = -2.0f;
    p->offset.x = 0.0f;
    p->offset.y = -0.05f;
    p->offset.z = 0.0f;
}
RE_HOOK(0x00487627, SfxObj_InitDetachParams);

// 004876b9: create the detach handler object for `obj` (priority one above the owner).
// Returns the id of the new object (Devastator_Handler keeps it).
u16 __cdecl SfxObj_Detach(void* params, GameObj* obj, const char* node)
{
    SfxDetachParams* p = params;
    p->objId = obj->id;
    p->node = node;
    return Obj_Create((void*)RE_CODE(0x00486D5D), p, OBJF_EXT_MEM, obj->priority + 1);
}
RE_HOOK(0x004876B9, SfxObj_Detach);

// 00484be7: random direction around the camera's up (mode 0) or forward (mode 1) axis, `spread` degrees at most,
// starting at `base`. *dir receives the unit direction, *outScaled (if not NULL) the direction times `scale`.
void __cdecl Sfx_RandomDirFromCamera(HalVec3* outScaled, HalVec3* dir, f32 scale, s32 spread, s32 base, u8 mode)
{
    ObjFrame cam;
    HalQuat q, q1, q2;
    Frame_FromMatrix(&cam, &Viewport_ActiveCamera(0)->view);
    if (mode == 0) {
        if (spread == 0) {
            hal_QuatFromUnitAxisAngle(&q, &cam.up, (f32)base);
        } else {
            s32 r = spread == 0 ? 0 : crt_rand() % spread;
            hal_QuatFromUnitAxisAngle(&q1, &cam.up, (f32)(base + r));
            hal_QuatFromUnitAxisAngle(&q2, &cam.fwd, (f32)crt_rand());
            hal_QuatMul(&q2, &q1, &q);
        }
        hal_QuatRotateVector(&q, &cam.fwd, dir);
    } else if (spread == 0) {
        HalVec3 worldUp = {0.0f, 1.0f, 0.0f};
        HalVec3 right, side;
        hal_VecCross(&right, &cam.up, &cam.fwd);
        hal_VecCross(&side, &worldUp, &cam.fwd);
        f32 len = hal_VecLength(&side);
        if (len > 9.999999747378752e-06f) {
            side.x /= len;
            side.y /= len;
            side.z /= len;
            hal_VecCross(&worldUp, &cam.fwd, &side);
            hal_VecNormalize(&worldUp);
            len = -Math_Asin(hal_VecDot(&right, &worldUp)) * 57.295780181884766f;
            hal_QuatFromUnitAxisAngle(&q, &cam.fwd, len);
            hal_QuatRotateVector(&q, &cam.up, &side);
        }
        hal_VecCross(&right, &side, &cam.fwd);
        if (hal_VecLength(&right) > 9.999999747378752e-06f) {
            hal_QuatFromAxisAngle(&q, &right, (f32)base);
            hal_QuatRotateVector(&q, &side, dir);
        }
    } else {
        s32 r = crt_rand() % spread;
        hal_QuatFromUnitAxisAngle(&q1, &cam.fwd, (f32)(base + r));
        hal_QuatFromUnitAxisAngle(&q2, &cam.up, (f32)crt_rand());
        hal_QuatMul(&q2, &q1, &q);
        hal_QuatRotateVector(&q, &cam.up, dir);
    }
    if (outScaled) {
        outScaled->x = dir->x * scale;
        outScaled->y = dir->y * scale;
        outScaled->z = dir->z * scale;
    }
}
RE_HOOK(0x00484BE7, Sfx_RandomDirFromCamera);

// ---- engine / light glows ----
// SfxGlow (renderfx.h): a group has up to SFXGLOW_MAX glows of its own; a single one is a sprite. The low bits of the type
// are the kind, the index into these tables.
#define g_glowRates      (((u16 (*)[4])(RE_ADDR(0x005FA818))))      // [kind][phase] the animation's speed
#define g_glowColours    (((u8 (*)[4])(RE_ADDR(0x005FA8B0))))       // [kind] rgba
#define g_glowSizes      RE_ARRAY(0x005FA900, f32)
#define g_glowDistances  RE_ARRAY(0x005FA950, f32)                  // how far it is drawn in front of its place
// A glow's place on a model that stands still, kept between frames.
typedef struct SfxGlowFrame { ObjFrame frame; u8 unk_24[0xc]; } SfxGlowFrame;
#define g_glowFreeCount RE_GLOBAL(0x0064BC74, u8)
#define g_sfxForceUnk64bce8 RE_GLOBAL(0x0064BCE8, ParticleForce)   // a third particle force: set to 1.5 upward, never used
#define g_sfxNextStrikeTime RE_GLOBAL(0x0064BCB4, f32)   // mission time of the next strike (Sfx_UpdateLevelStrikes)
RE_VAR(0x0064BC80, u8 *, g_glowFreeList);
RE_VAR_DEF(0x0064BC80, 0x4, u8 *, g_glowFreeList);
RE_VAR(0x0064BC78, SfxGlowFrame *, g_glowFrames);
RE_VAR_DEF(0x0064BC78, 0x4, SfxGlowFrame *, g_glowFrames);

// 00481377: attach the glow `name` of `inst` to a record. A group (or a flagged glow with several locators and
// sub < 0) allocates 12 records and recurses once per locator. Returns 1 for a group.
u8 __cdecl Sfx_AttachGlow(void* glowRec, ModelInst* inst, char* name, u32 flags, s32 sub, u16 phase)
{
    SfxGlow* gv = glowRec;
    s32 idx;
    s32 n = Model_FindLocator(inst, name, &idx);
    if (n <= 0) {
        gv->type = SFXGLOW_NONE;
        return 0;
    }
    if ((n > 1 || (flags & SFXGLOW_GROUP)) && sub < 0) {
        if (gv->type == SFXGLOW_NONE) {
            gv->type = SFXGLOW_GROUP;
            gv->count = 0;
            gv->more = gsys_malloc(sizeof(SfxGlow) * SFXGLOW_MAX, 0);
            if (!gv->more) Assert_Fail("gv->vars.more != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_holger.c", 0x4a3);
        }
        for (idx = 0; gv->count < SFXGLOW_MAX && idx < n; idx++, gv->count++) {
            gv->more[gv->count].type = SFXGLOW_NONE;
            Sfx_AttachGlow(&gv->more[gv->count], inst, name, flags & 0x7f, idx, phase);
        }
        return 1;
    }
    if (gv->type != SFXGLOW_NONE && (gv->type & SFXGLOW_GROUP)) {
        if (gv->count >= SFXGLOW_MAX) return 0;
        gv->count++;
        gv = &gv->more[gv->count - 1];
    }
    gv->type = (u8)flags;
    gv->animPhase = 0;
    gv->animCounter = phase;
    gv->count = (u8)idx;
    gv->sub = (u8)(sub < 0 ? 0 : sub);
    gv->frameSlot = 0;
    gv->spr.flags = HALSPR_ROTATE | HALSPR_TRANSLUCENT | HALSPR_OWN_COLOUR;
    gv->spr.angle = 45.0f;
    gv->spr.pivotY = 0;
    gv->spr.pivotX = 0;
    gv->spr.height = g_glowSizes[flags & SFXGLOW_KIND];
    gv->spr.width = gv->spr.height;
    gv->spr.rgba = *(u32*)g_glowColours[flags & SFXGLOW_KIND];
    gv->spr.material = g_ParticleSprites[0x24 / 2];
    return 0;
}
RE_HOOK(0x00481377, Sfx_AttachGlow);

typedef struct SfxGlowSlot {
    u32 mask;
    char* name;
    u32 type;
} SfxGlowSlot;

// 004815a1: attach every glow of the craft model that its root flags (bits 0-19) ask for; returns nonzero if any
// group was created. The rand() & 0x7ff phase is shared by all of them.
u32 __cdecl Sfx_AttachCraftGlows(void* glows, ModelInst* inst)
{
    SfxGlow* glow = glows;
    static const SfxGlowSlot slots[] = {
        {0x00001, (char*)RE_ADDR(0x005FAE04), 0x00}, {0x00200, (char*)RE_ADDR(0x005FAE0C), 0x0b}, {0x00020, (char*)RE_ADDR(0x005FAE14), 0x05},
        {0x04000, (char*)RE_ADDR(0x005FAE1C), 0x0f}, {0x00002, (char*)RE_ADDR(0x005FAE24), 0x03}, {0x00400, (char*)RE_ADDR(0x005FAE2C), 0x0c},
        {0x00004, (char*)RE_ADDR(0x005FAE34), 0x81}, {0x00004, (char*)RE_ADDR(0x005FAE3C), 0x81}, {0x00004, (char*)RE_ADDR(0x005FAE44), 0x81},
        {0x00008, (char*)RE_ADDR(0x005FAE4C), 0x04}, {0x00010, (char*)RE_ADDR(0x005FAE54), 0x06}, {0x00040, (char*)RE_ADDR(0x005FAE5C), 0x07},
        {0x00080, (char*)RE_ADDR(0x005FAE64), 0x00}, {0x00100, (char*)RE_ADDR(0x005FAE6C), 0x8a}, {0x00100, (char*)RE_ADDR(0x005FAE74), 0xc9},
        {0x00800, (char*)RE_ADDR(0x005FAE7C), 0x0c}, {0x01000, (char*)RE_ADDR(0x005FAE84), 0x0d}, {0x02000, (char*)RE_ADDR(0x005FAE8C), 0x0e},
        {0x08000, (char*)RE_ADDR(0x005FAE94), 0x50}, {0x10000, (char*)RE_ADDR(0x005FAE9C), 0x02}, {0x10000, (char*)RE_ADDR(0x005FAEA4), 0x0c},
        {0x20000, (char*)RE_ADDR(0x005FAEAC), 0x11}, {0x40000, (char*)RE_ADDR(0x005FAEB4), 0x12}, {0x80000, (char*)RE_ADDR(0x005FAEBC), 0x12},
    };
    s32 any = 0;
    u16 phase = crt_rand() & 0x7ff;
    glow->type = SFXGLOW_NONE;
    u32 flags = inst->def->root->glowFlags;
    if (!(flags & 0xfffff)) return 0;
    for (u32 i = 0; i < sizeof slots / sizeof slots[0]; i++) {
        if (flags & slots[i].mask) any |= Sfx_AttachGlow(glow, inst, slots[i].name, slots[i].type, -1, phase) & 0xff;
    }
    return any > 0;
}
RE_HOOK(0x004815A1, Sfx_AttachCraftGlows);

// 00481b7b: release the glow records and give their cache slots back.
void __cdecl Sfx_FreeGlows(void* glows)
{
    SfxGlow* glow = glows;
    if (glow->type == SFXGLOW_NONE) return;
    if (glow->type & SFXGLOW_GROUP) {
        for (s32 i = 0; i < glow->count; i++) {
            SfxGlow* g = &glow->more[i];
            if (g->frameSlot > 0) g_glowFreeList[g_glowFreeCount++] = g->frameSlot;
        }
        gsys_free(glow->more);
        glow->type = SFXGLOW_NONE;
    } else if (glow->frameSlot > 0) {
        g_glowFreeList[g_glowFreeCount++] = glow->frameSlot;
    }
}
RE_HOOK(0x00481B7B, Sfx_FreeGlows);

// 00481c4e: advance the glow blink animation: counter += rate[kind][phase] * dt, wrap at 256 to the next phase.
void __cdecl Sfx_AnimateGlows(void* glows, void* unused, f32 dt)
{
    SfxGlow* glow = glows;
    if (glow->type & SFXGLOW_GROUP) {
        for (s32 i = 0; i < glow->count; i++) Sfx_AnimateGlows(&glow->more[i], unused, dt);
        return;
    }
    s32 cur = (s16)glow->animCounter;
    u32 rate = g_glowRates[glow->type & SFXGLOW_KIND][glow->animPhase];
    glow->animCounter = (u16)(s32)((f32)cur + (f32)(s32)rate * dt);
    if ((s16)glow->animCounter > 0x100) {
        glow->animCounter = 0;
        glow->animPhase = (glow->animPhase + 1) & 3;
    }
}
RE_HOOK(0x00481C4E, Sfx_AnimateGlows);

// 00481d18: place the glow in view space and queue it on the view's list of sprites.
void __cdecl Sfx_DrawGlows(void* glows, ModelInst* inst, void* drawArgs)
{
    DrawMsgArgs* draw = drawArgs;
    SfxGlow* glow = glows;
    s32 idx = glow->count;
    if (glow->type & SFXGLOW_GROUP) {
        for (idx = 0; idx < glow->count; idx++) Sfx_DrawGlows(&glow->more[idx], inst, draw);
        return;
    }
    ObjFrame local;
    ObjFrame* fr;
    if (glow->frameSlot > 0) {
        fr = &g_glowFrames[glow->frameSlot].frame;
    } else if ((inst->flags & INSTF_KEEP_SPHERE) && g_glowFreeCount > 0) {
        g_glowFreeCount--;
        glow->frameSlot = g_glowFreeList[g_glowFreeCount];
        fr = &g_glowFrames[glow->frameSlot].frame;
        Model_GetLocatorEx(inst, NULL, glow->sub, &idx, fr, NULL, 0);
    } else {
        fr = &local;
        Model_GetLocatorEx(inst, NULL, glow->sub, &idx, fr, NULL, 0);
    }
    HalVec3 d = {fr->pos.x - draw->camera.pos.x, fr->pos.y - draw->camera.pos.y, fr->pos.z - draw->camera.pos.z};
    HalVec3 nrm;
    hal_VecNormalizeTo(&nrm, &d);
    f32 a = -(fr->fwd.x * nrm.x + fr->fwd.y * nrm.y + fr->fwd.z * nrm.z);
    if (!(glow->type & SFXGLOW_WIDE)) a = a + 0.6000000238418579f;
    else a = a + 0.949999988079071f;
    if (a < 0.0f) a = 0.0f;
    else if (!(a <= 1.0f)) a = 1.0f;
    switch (glow->animPhase) {
    case 0:
        break;
    case 1:
        a = (f32)(0x100 - (s16)glow->animCounter) / 256.0f * a;
        break;
    case 2:
        a = 0.0f;
        break;
    case 3:
        a = (f32)(s16)glow->animCounter / 256.0f * a;
        break;
    }
    u8* alpha = &((u8*)&glow->spr.rgba)[3];
    *alpha = (u8)(s32)((f32)g_glowColours[glow->type & SFXGLOW_KIND][3] * a);
    if (*alpha < 4) return;
    a = nrm.x * draw->camera.fwd.x + nrm.y * draw->camera.fwd.y + nrm.z * draw->camera.fwd.z;
    glow->spr.angle = 180.0f * a;
    f32 s = g_glowDistances[glow->type & SFXGLOW_KIND];
    glow->spr.pos[0] = (s16)(u16)(s32)((d.x - nrm.x * s) * 256.0f);
    glow->spr.pos[1] = (s16)(u16)(s32)((d.y - nrm.y * s) * 256.0f);
    glow->spr.pos[2] = (s16)(u16)(s32)((d.z - nrm.z * s) * 256.0f);
    HalObject* list = draw->overlay;
    glow->spr.next = list->prims;
    if (glow->spr.next) glow->spr.next->prev = &glow->spr;
    glow->spr.prev = NULL;
    list->prims = &glow->spr;
}
RE_HOOK(0x00481D18, Sfx_DrawGlows);

// 00485b34: level 13 only: when the strike timer has expired pick one of the level actors within 30 units in front of
// the camera and let it flash, burn and throw debris, then schedule the next strike (sooner with more candidates).
void __cdecl Sfx_UpdateLevelStrikes(void)
{
    if (g_CurrentLevelId != LEVEL_SULLUST) return;
    if (g_MissionTime <= g_sfxNextStrikeTime) return;
    HalMatrix* m = &Viewport_ActiveCamera(0)->view;
    HalVec3 camPos = m->t;
    HalVec3 fwd = {m->m[2], m->m[5], m->m[8]};
    LevelActorTable* level = g_LevelActors;
    u8 cand[12];
    s32 count = 0;
    for (u32 i = 0; count < 12 && i < level->numPoints; i++) {
        LevelActor* point = level->points[i];
        HalVec3 d = {point->pos.x - camPos.x, point->pos.y - camPos.y, point->pos.z - camPos.z};
        f32 distSq = d.x * d.x + d.y * d.y + d.z * d.z;
        if (distSq < 900.0f) {
            f32 dist = (f32)crt_sqrt((double)distSq);
            if (dist > 0.0f && !(hal_VecDot(&fwd, &d) / dist < 0.0f)) cand[count++] = (u8)i;
        }
    }
    if (count == 0) {
        g_sfxNextStrikeTime = g_MissionTime;
        return;
    }
    u8 colA[4] = {0xf2, 0x90, 0x90, 0xff};
    u8 colB[4] = {0xa6, 0x39, 0x1c, 0xff};
    LevelActor* point = level->points[cand[crt_rand() % count]];
    f32 size = 0.2f;
    f32 dist = Sfx_DistanceToCamera(&point->pos);
    if (!(dist > 4.0f)) dist = 4.0f;
    dist = dist / 2.5f;
    size = size * dist;
    s32 n = (s32)((dist > 0.0f) ? 12.0f / dist : 1.0f);
    if (n > 7) n = 12;
    HalVec3 pos;
    pos.x = point->pos.x;
    pos.z = point->pos.z;
    pos.y = World_GetHeight(pos.x, pos.z, g_HeightCache, NULL);
    struct { HalVec3* pos; void* colA; void* colB; f32 size; u16 id; u16 pad; } prm;
    HalVec3 p;
    prm.pos = &p;
    prm.colA = colA;
    prm.colB = colB;
    prm.id = NODE_NIL;
    p.y = pos.y;
    for (s32 i = 0; i < n; i++) {
        p.x = ((f32)(crt_rand() & 0x7f) - 64.0f) / 106.66666412353516f + pos.x;
        p.z = ((f32)(crt_rand() & 0x7f) - 64.0f) / 106.66666412353516f + pos.z;
        prm.size = ((f32)(crt_rand() & 0x7f) - 64.0f) / 640.0f + size;
        if (prm.size <= 0.0f) prm.size = 0.001f;
        Obj_Create(SFX_EMBER_HANDLER_ADDR, &prm, OBJF_SMALL_MEM, 0xa);
    }
    Sfx_SpawnExplosionFlash(0x8002, &pos, NULL, colA, 0.4f, 1.2999999523162842f, 0.4f, 0.5f);
    pos.y = pos.y - 0.30000001192092896f;
    Sfx_SpawnSmokePuff(&pos, 0.2f, 0.4f);
    Flash_Spawn((f32*)&pos, 2.5f, g_sfxRingColor);
    if (crt_rand() & 3) {
        HalVec3 vel;
        Sfx_RandomConeDir(&fwd, &vel, 0.6f, 0x28, 0, 0);
        pos.x = pos.x + fwd.x;
        pos.y = pos.y + fwd.y;
        pos.z = pos.z + fwd.z;
        Sfx_RandomRange((f32*)&vel, 0.5f, 1.5f);
        f32 scale = ((f32)(crt_rand() & 0x7f) - 64.0f) / 320.0f + 0.800000011920929f;
        f32 life = -(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f + 3.0f);
        Sfx_SpawnDebris(&pos, &vel, 10.0f, life, scale);
    }
    HalVec3 zero = {0.0f, 0.0f, 0.0f};
    sndAddEmitter(NULL, &pos, &zero, 18.0f, 0.5f, 0, 0x7d, 0x5a, 0x14);
    double t = (double)g_MissionTime;
    double r = crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f)) + 0.5;
    g_sfxNextStrikeTime = (f32)(r / (double)((f32)count / 3.0f) + t);
}
RE_HOOK(0x00485B34, Sfx_UpdateLevelStrikes);

// ---- initialisation ----
// The models with glows and what their root node's flags get for Sfx_AttachCraftGlows.
typedef struct SfxGlowModel { u32 name; u32 glows; } SfxGlowModel;    // name: RE_IMAGE_PTR, 0 ends the list
#define g_glowModels RE_IMAGE(0x005FA9A0, SfxGlowModel)

RE_VAR_DEF(0x0064BA68, 0x20c, SfxTrailBody, g_sfxTrailTemplate);

// 00482082: load the sfx package, reset the effect globals, build the template of the trails and tag the
// models listed in the glow table (g_glowModels) with their glow flags. Allocates the glow frame cache.
void __cdecl Sfx_Init(void)
{
    Model_LoadPackage((char*)RE_ADDR(0x005FAEC4), NULL, 0, 0);
    SfxTrailBody* t = &g_sfxTrailTemplate;
    HalNode* node = &t->hal.node;
    node->children = NULL;
    node->parent = NULL;
    node->prev = NULL;
    node->next = NULL;
    node->objects = &t->hal.obj;
    node->unk_14 = 0;
    hal_MtxIdentity(&node->local);
    HalObject* obj = &t->hal.obj;
    obj->prev = NULL;
    obj->next = NULL;
    obj->source = NULL;
    obj->flags = HALOBJ_UNLIT;
    obj->fogDist = 0.0f;
    obj->lights = NULL;
    obj->numVerts = 0;
    obj->numNormals = 0;
    obj->prims = &t->mesh;
    obj->verts = NULL;
    obj->normals = NULL;
    hal_ClearObjectViewFlags(obj);
    t->mesh.prev = NULL;
    t->mesh.next = NULL;
    t->mesh.polys = (u32*)t->quads;
    t->mesh.numPolys = 0;
    u16 tex = g_ParticleSprites[0x22 / 2];
    for (s32 i = 0; i < SFX_TRAIL_SEGMENTS; i++) {
        SfxTrailQuad* q = &t->quads[i];
        q->flags = HALPOLY_TRANSLUCENT | HALPOLY_TEXTURED | HALPOLY_QUAD | HALPOLY_COLOURS | HALPOLY_ONE_SIDED;
        q->offsets = 0x0d0c9005;
        q->pad_08 = 0;
        q->material = tex;
        q->uv[1][1] = (s16)(((7 - i) << 12) / 7);
        q->uv[0][1] = q->uv[1][1];
        q->uv[3][1] = (s16)(((7 - i - 1) << 12) / 7);
        q->uv[2][1] = q->uv[3][1];
        q->uv[3][0] = 0;
        q->uv[0][0] = 0;
        q->uv[2][0] = 0x1000;
        q->uv[1][0] = 0x1000;
        for (s32 k = 0; k < 16; k++) q->rgba[k / 4][k % 4] = 0xff;
    }
    g_sfxTrailCount = 0;
    for (s32 j = 0; g_glowModels[j].name != 0; j++) {
        char* name = RE_IMAGE_PTR(g_glowModels[j].name);
        if (Model_Exists(name) & 0xff) {
            ModelInst* mi = Model_CreateInst(name);
            mi->def->root->glowFlags |= g_glowModels[j].glows;
            Model_FreeInst(mi);
        }
    }
    if (1) {
        g_glowFreeCount = 0xff;
    } else {   // dead: a switch on the level behind an always true test
        switch (g_CurrentLevelId) {
        case LEVEL_MOS_EISLEY: case LEVEL_GERRARD_V: case LEVEL_KESSEL_2: case LEVEL_TALORAAN:
            g_glowFreeCount = 0xaa;
            break;
        default:
            g_glowFreeCount = 0;
            break;
        }
    }
    if (g_glowFreeCount > 0) {
        g_glowFreeList = gsys_malloc(g_glowFreeCount, 0);
        g_glowFrames = gsys_malloc(g_glowFreeCount * sizeof(SfxGlowFrame), 0);
        for (s32 i = 0; i < g_glowFreeCount; i++) g_glowFreeList[i] = (u8)i;
    }
}
RE_HOOK(0x00482082, Sfx_Init);

// 00482450: reset the spray state and load the water spray model, its material and animation.
void __cdecl Sfx_InitWaterSpray(void)
{
    g_lastDecalTime = 0.0f;
    g_sfxForceDust.isPoint = 0;
    g_sfxForceDust.accel[0] = 0.0f;
    g_sfxForceDust.accel[1] = 2.0f;
    g_sfxForceDust.accel[2] = 0.0f;
    g_sfxForceUnk64bce8.isPoint = 0;
    g_sfxForceUnk64bce8.accel[0] = 0.0f;
    g_sfxForceUnk64bce8.accel[1] = 1.5f;
    g_sfxForceUnk64bce8.accel[2] = 0.0f;
    g_sfxForceSmoke.isPoint = 0;
    g_sfxForceSmoke.accel[0] = 0.0f;
    g_sfxForceSmoke.accel[1] = 0.5f;
    g_sfxForceSmoke.accel[2] = 0.0f;
    Model_LoadPackage((char*)RE_ADDR(0x005FAED8), NULL, 0, 0);
    ModelInst* mi = Model_CreateInst((char*)RE_ADDR(0x005FAEEC));
    u16 id = hal_MaterialFind((char*)RE_ADDR(0x005FAEF8));
    if (id == HAL_MATERR) Assert_Fail("id != HAL_MATERR", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0x5e);
    hal_MaterialFree(id);
    BitmapRes* buf = Data_Load((char*)RE_ADDR(0x005FAF4C));
    struct { u16 a; u16 pad; f32 b; f32 c; u32 d; u8 e; u8 pad2[3]; char name[16]; } tmpl;
    tmpl.a = 1;
    tmpl.b = 1.0f;
    tmpl.c = 1.0f;
    tmpl.d = 0;
    tmpl.e = 1;
    crt_strcpy(tmpl.name, (char*)RE_ADDR(0x005FAF64));
    HalTexInfo info;
    HalTexInfo* tex = BITMAP_OPEN(&buf->tex, &info);
    u16 newid = hal_MaterialCreateAuto(&tmpl, tex, 0);
    if (newid == HAL_MATERR) Assert_Fail("newid != HAL_MATERR", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0x6b);
    gsys_free(buf);
    Model_RemapMaterial(mi->nodes[0].objects->source, id, newid);
    Model_FreeInst(mi);
    u16 anim = TexAnim_Load((char*)RE_ADDR(0x005FAFD0), (char*)RE_ADDR(0x005FAFB8));
    if (anim == TEX_ANIM_ERROR) Assert_Fail("id != TEX_ANIM_ERROR", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0x74);
    TexAnim_Play(anim, 12.0f, 0);
    g_sfxWaterSpray = 1;
    g_sfxNextStrikeTime = 0.0f;
    g_sfxNextImpactTime = 0.0f;
}
RE_HOOK(0x00482450, Sfx_InitWaterSpray);
