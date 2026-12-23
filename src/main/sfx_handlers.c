// main/sfx_handlers.c (funcmap name): Obj_Create handlers of the visual effects (embers, wreck smoke, sprites, ...).
#include "sfx_local.h"
#include "main/viewport.h"
#include "sfx_vars.h"
#include "main/game.h"
#include <string.h>

#define g_sfxTrailCount RE_GLOBAL(0x0064BC7C, s32)   // trails that exist; never read but to count

// Put a sprite at the head of the view's sprite list.
static void Sfx_QueueDraw(HalSprite* spr, const DrawMsgArgs* args)
{
    HalObject* list = args->overlay;
    spr->next = list->prims;
    if (spr->next) spr->next->prev = spr;
    spr->prev = NULL;
    list->prims = spr;
}

// 00483dec: ember: a spark (SfxEmber, SfxEmberParams) that flies off in a random direction, is pulled down by gravity, turns
// with its flight and spawns a water column when it falls into the ground.
s32 __cdecl Sfx_EmberHandler(GameObj* obj, s16 msg, void* data)
{
    SfxEmber* m = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        SfxEmberParams* p = data;
        m->spr.flags = HALSPR_ROTATE | HALSPR_OWN_COLOUR;
        m->spr.rgba = *p->colour;
        m->spr.pivotY = 0;
        m->spr.pivotX = 0;
        m->spr.width = p->size;
        m->spr.height = p->size;
        m->spr.angle = 0.0f;
        m->body.frame.pos = *p->pos;
        m->age = 0.0f;
        m->splashColour = *p->splashColour;
        Sfx_RandomConeDir(&m->body.frame.up, &m->body.frame.fwd, 0.0f, 0x32, 0, 0);
        m->body.frame.up.x = 1.0f - m->body.frame.fwd.x;
        m->body.frame.up.y = 1.0f - m->body.frame.fwd.y;
        m->body.frame.up.z = 1.0f - m->body.frame.fwd.z;
        Frame_Orthonormalize(&m->body.frame);
        m->body.vel = m->body.frame.fwd;
        Sfx_RandomRange(&m->body.vel.x, 0.800000011920929f, 3.5f);
        m->unk_64 = 0;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        return 1;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        HalVec3 dn = {0.0f, -1.0f, 0.0f};
        m->body.frame.pos.x = m->body.vel.x * dt + m->body.frame.pos.x;
        m->body.frame.pos.y = m->body.vel.y * dt + m->body.frame.pos.y;
        m->body.frame.pos.z = m->body.vel.z * dt + m->body.frame.pos.z;
        m->body.vel.y = 5.0f * dt + m->body.vel.y;
        hal_VecNormalizeTo(&m->body.frame.fwd, &m->body.vel);
        f32 angle = Math_Acos(hal_VecDot(&dn, &m->body.frame.fwd)) * 57.295780181884766f;
        HalMatrix* cam = &Viewport_ActiveCamera(0)->view;
        HalVec3 d = {m->body.frame.pos.x - cam->t.x, m->body.frame.pos.y - cam->t.y, m->body.frame.pos.z - cam->t.z};
        HalVec3 cr;
        hal_VecCross(&cr, &d, &m->body.frame.fwd);
        if (cr.y < 0.0f) m->spr.angle = angle + 45.0f;
        else m->spr.angle = -angle + 45.0f;
        if (m->body.vel.y > 0.0f) {
            m->age = 10.0f * dt + m->age;
            if (m->age > 5.0f) m->age = 5.0f;
        }
        f32 h = World_GetHeight(m->body.frame.pos.x, m->body.frame.pos.z, g_HeightCache, NULL);
        if (h < m->body.frame.pos.y) {
            HalVec3 pos = {m->body.frame.pos.x, h - 0.20000000298023224f, m->body.frame.pos.z};
            Sfx_SpawnWaterColumn(&pos, (HalVec3*)&m->splashColour, 0.05f, 0.2f, 0.2f, 0.4f, 0.5f);
            Obj_Delete(obj->id);
            return 1;
        }
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* view = data;
        if (!(hal_SphereInView(view->view, NULL, &m->body.frame.pos, 1.0f, NULL) & 0xff)) return 1;
        m->spr.material = g_ParticleSprites[(s32)m->age + 6];
        m->spr.pos[0] = (u16)(s32)((m->body.frame.pos.x - view->camera.pos.x) * 256.0f);
        m->spr.pos[1] = (u16)(s32)((m->body.frame.pos.y - view->camera.pos.y) * 256.0f);
        m->spr.pos[2] = (u16)(s32)((m->body.frame.pos.z - view->camera.pos.z) * 256.0f);
        Sfx_QueueDraw(&m->spr, view);
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00483DEC, Sfx_EmberHandler);


// 00484534: smoke around a burning wreck (SfxWreckSmoke, SfxWreckSmokeParams). The effect follows the object through a weak
// reference and re-seeds a random surface point of it (`local`) every cycle; it is deleted when the object is gone.
s32 __cdecl Sfx_WreckSmokeHandler(GameObj* obj, s16 msg, void* data)
{
    SfxWreckSmoke* m = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        SfxWreckSmokeParams* p = data;
        m = gsys_malloc(sizeof(SfxWreckSmoke), 0);
        obj->data = m;
        if (!obj->data) Assert_Fail("obj->data != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0x49f);
        m->hal.node.children = NULL;
        m->hal.node.parent = NULL;
        m->hal.node.prev = NULL;
        m->hal.node.next = NULL;
        m->hal.node.unk_14 = 0;
        m->hal.node.objects = &m->hal.obj;
        m->hal.obj.source = NULL;
        m->hal.obj.prev = NULL;
        m->hal.obj.next = NULL;
        m->hal.obj.flags = HALOBJ_SPRITES | HALOBJ_QUALITY_BOTH(4);
        m->hal.obj.lights = NULL;
        m->hal.obj.numNormals = 0;
        m->hal.obj.numVerts = 0;
        m->hal.obj.prims = &m->spr;
        m->spr.prev = NULL;
        m->spr.next = NULL;
        m->spr.pos[2] = 0;
        m->spr.pos[1] = 0;
        m->spr.pos[0] = 0;
        m->spr.flags = HALSPR_TRANSLUCENT | HALSPR_OWN_COLOUR;
        m->spr.flags = m->spr.flags | (u16)(crt_rand() & HALSPR_RANDOM_FLIP);
        ((u8*)&m->spr.rgba)[2] = 0xff;
        ((u8*)&m->spr.rgba)[1] = 0xff;
        ((u8*)&m->spr.rgba)[0] = 0xff;
        ((u8*)&m->spr.rgba)[3] = 0xff;
        m->alpha = 255.0f;
        m->baseSize = p->size;
        m->size = (f32)((double)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 256.0f)) + 0.625) * m->baseSize;
        m->growth = m->size * 2.0f - m->size;
        m->spr.height = m->size + 9.999999747378752e-05f;
        m->spr.width = m->spr.height;
        m->spr.material = g_FireballTex2[0];
        hal_ClearObjectViewFlags(&m->hal.obj);
        m->pos.x = -100.0f;
        m->pos.y = -100.0f;
        m->pos.z = -100.0f;
        m->phase = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 160.0f));
        m->frame = m->phase * 16.0f;
        m->alpha = 255.0f - m->phase * 255.0f * 2.0f;
        m->objId = p->objId;
        m->ref = Obj_MakeRef(NODE_NIL, p->objId);
        if (m->ref == NODE_NIL) {
            Obj_Delete(obj->id);
            return 1;
        }
        m->surfaceScale = p->surfaceScale;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        Sfx_RandomSurfacePointLocal(m->objId, &m->local.x, m->surfaceScale);
        return 1;
    }
    case MSG_DESTROY:
        if (m->ref != NODE_NIL) List_Free(m->ref);
        return 1;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        if (Ref_GetId(m->ref) == NODE_NIL) {
            Obj_Delete(obj->id);
            return 1;
        }
        m->phase = m->phase + dt;
        m->frame = m->phase * 16.0f;
        m->alpha = 255.0f - m->phase * 255.0f * 2.0f;
        m->size = m->growth * dt * 2.0f + m->size;
        m->spr.height = m->baseSize;
        m->spr.width = m->spr.height;
        if (m->phase > 0.5f) {
            m->alpha = 255.0f;
            m->phase = 0.0f;
            m->frame = 0.0f;
            Sfx_RandomSurfacePointLocal(m->objId, &m->local.x, m->surfaceScale);
            m->size = (f32)(crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 256.0f)) + 0.625) * m->baseSize;
            m->growth = m->size * 2.0f - m->size;
            m->spr.height = m->size;
            m->spr.width = m->spr.height;
        } else {
            ((u8*)&m->spr.rgba)[3] = (u8)(s32)m->alpha;
        }
        HalMatrix fm;
        Frame_ToMatrix(&fm, Obj_GetFrame(m->objId), 1.0f);
        hal_MtxTransformPoint(&fm, &m->local, &m->pos);
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        hal_MtxSetTranslation(&m->hal.node.local, m->pos.x, m->pos.y, m->pos.z);
        s32 n = (s32)m->frame;
        s32 a = n < 0 ? -n : n;
        s32 i = (a & 7);
        if (n < 0) i = -i;
        m->spr.material = g_FireballTex2[i];
        if (hal_SphereInView(args->view, NULL, &m->pos, 1.0f, NULL) & 0xff) {
            HalNode* node = &m->hal.node;
            node->next = args->view->root;
            if (node->next) node->next->prev = node;
            args->view->root = (HalNode*)node;
            node->prev = NULL;
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00484534, Sfx_WreckSmokeHandler);

// 0048505f: billboard sprite (SfxSprite, SfxSpriteParams) that grows (1 - cos easing) while moving towards the camera and
// fades out.
s32 __cdecl Sfx_SpriteHandler(GameObj* obj, s16 msg, void* data)
{
    SfxSprite* m = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        SfxSpriteParams* p = data;
        m->spr.pos[2] = 0;
        m->spr.pos[1] = 0;
        m->spr.pos[0] = 0;
        m->spr.pivotY = 0;
        m->spr.pivotX = 0;
        m->spr.flags = HALSPR_ROTATE | HALSPR_TRANSLUCENT | HALSPR_OWN_COLOUR;
        ((u8*)&m->spr.rgba)[0] = 0xff;
        ((u8*)&m->spr.rgba)[1] = 0xff;
        ((u8*)&m->spr.rgba)[2] = 0xff;
        ((u8*)&m->spr.rgba)[3] = 0xff;
        m->spr.angle = 0.0f;
        m->size = p->size;
        m->speed = p->speed;
        m->spr.material = g_ParticleSprites[0x20 / 2];
        m->spr.width = 0.001f;
        m->spr.height = 0.001f;
        m->pos = *p->pos;
        m->age = 0.0f;
        m->rate = p->rate;
        m->width = 1.0f;
        m->height = 1.0f;
        m->growth = p->endSize - p->size;
        m->pull = p->pull;
        m->widthScale = p->width;
        m->heightScale = p->height;
        m->fadeLen = p->fadeLen;
        if (m->fadeLen == 0.0f) m->fadeLen = 0.033333335f;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        return 1;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        m->age = m->rate * dt + m->age;
        if (!(m->age < 1.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        double base = (double)m->size;
        m->width = (f32)((1.0 - crt_cos((double)(m->age * 3.1415927410125732f / 2.0f))) * m->growth * (m->speed * 3.0f) *
                             m->widthScale +
                         base);
        m->height = (f32)((1.0 - crt_cos((double)(m->age * 3.1415927410125732f / 2.0f))) * m->growth * (m->speed / 4.0f) *
                             m->heightScale +
                         base);
        m->spr.width = m->width;
        if (m->spr.width < 0.0010000000474974513f) m->spr.width = 0.0010000000474974513f;
        m->spr.height = m->height;
        if (m->spr.height < 0.0010000000474974513f) m->spr.height = 0.0010000000474974513f;
        if (m->age > m->fadeLen) ((u8*)&m->spr.rgba)[3] = (u8)(s32)((1.0f - m->age) * (1.0f / m->fadeLen) * 255.0f);
        if (m->pull > 0.0f) {
            HalMatrix* cam = &Viewport_ActiveCamera(0)->view;
            f32 dx = cam->t.x - m->pos.x;
            f32 dy = cam->t.y - m->pos.y;
            f32 dz = cam->t.z - m->pos.z;
            m->pos.x = dx * m->pull * dt + m->pos.x;
            m->pos.y = dy * m->pull * dt + m->pos.y;
            m->pos.z = dz * m->pull * dt + m->pos.z;
        }
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* view = data;
        f32 r = (m->width > m->height) ? m->width : m->height;
        if (hal_SphereInView(view->view, NULL, &m->pos, r, NULL) & 0xff) {
            m->spr.pos[0] = (u16)(s32)((m->pos.x - view->camera.pos.x) * 256.0f);
            m->spr.pos[1] = (u16)(s32)((m->pos.y - view->camera.pos.y) * 256.0f);
            m->spr.pos[2] = (u16)(s32)((m->pos.z - view->camera.pos.z) * 256.0f);
            Sfx_QueueDraw(&m->spr, view);
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0048505F, Sfx_SpriteHandler);

// 00486107: wake / surface spray (WAKE_VARS, SfxWakeParams): two copies of the creator's frame (left and right edge of the wake)
// carrying a "wake" model each, spread sideways, rotated by 5 degrees and by the params' a and b, tinted and fading while
// growing.
s32 __cdecl Sfx_WakeHandler(GameObj* obj, s16 msg, void* data)
{
    WAKE_VARS* wake = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        SfxWakeParams* p = data;
        if (obj->flags & OBJF_SMALL_MEM) Assert_Fail("sizeof(struct WAKE_VARS) <= OBJ_UMEM_SMALL_SIZE", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0x85d);
        wake->inst = Model_CloneSingleInst((char*)RE_ADDR(0x005FB17C));
        if (!wake->inst) Assert_Fail("wake->inst != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0x860);
        Model_SetDrawFlags(wake->inst, NULL, HALOBJ_NOFOG | HALOBJ_QUALITY_BOTH(4), 0);
        wake->inst2 = Model_CloneSingleInst((char*)RE_ADDR(0x005FB1C8));
        if (!wake->inst2) Assert_Fail("wake->inst2 != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0x864);
        Model_SetDrawFlags(wake->inst2, NULL, HALOBJ_NOFOG | HALOBJ_QUALITY_BOTH(4), 0);
        wake->left = *(const SfxFrame*)p->pos;
        HalVec3 right;
        hal_VecCross(&right, &wake->left.f.up, &wake->left.f.fwd);
        f32 off = ((f32)(crt_rand() & 0x7f) - 64.0f) / (64.0f / p->halfSize);
        HalVec3 at = {right.x * off + wake->left.f.pos.x, right.y * off + wake->left.f.pos.y, right.z * off + wake->left.f.pos.z};
        Sfx_AttachEmitterToNode(p->objId, &at, (f32*)p->vel, p->scale, p->k, p->colB);
        wake->fwd = wake->left.f.fwd;
        wake->up = wake->left.f.up;
        wake->left.f.pos.x = wake->left.f.pos.x - right.x * p->halfSize;
        wake->left.f.pos.y = wake->left.f.pos.y - right.y * p->halfSize;
        wake->left.f.pos.z = wake->left.f.pos.z - right.z * p->halfSize;
        HalQuat q, q1, q2;
        hal_QuatFromUnitAxisAngle(&q, &right, 5.0f);
        hal_QuatFromUnitAxisAngle(&q1, &wake->left.f.fwd, p->b);
        hal_QuatMul(&q, &q1, &q2);
        q1 = q2;
        hal_QuatFromUnitAxisAngle(&q2, &wake->left.f.up, p->a);
        hal_QuatMul(&q1, &q2, &q);
        hal_QuatRotateVector(&q, &wake->left.f.fwd, &wake->left.f.fwd);
        hal_QuatRotateVector(&q, &wake->left.f.up, &wake->left.f.up);
        wake->right = *(const SfxFrame*)p->pos;
        wake->right.f.pos.x = right.x * p->halfSize + wake->right.f.pos.x;
        wake->right.f.pos.y = right.y * p->halfSize + wake->right.f.pos.y;
        wake->right.f.pos.z = right.z * p->halfSize + wake->right.f.pos.z;
        hal_QuatFromUnitAxisAngle(&q, &right, 5.0f);
        hal_QuatFromUnitAxisAngle(&q1, &wake->right.f.fwd, -p->b);
        hal_QuatMul(&q, &q1, &q2);
        q1 = q2;
        hal_QuatFromUnitAxisAngle(&q2, &wake->right.f.up, -p->a);
        hal_QuatMul(&q1, &q2, &q);
        hal_QuatRotateVector(&q, &wake->right.f.fwd, &wake->right.f.fwd);
        hal_QuatRotateVector(&q, &wake->right.f.up, &wake->right.f.up);
        const u8* col = p->colA;
        wake->tint[0] = col[0];
        wake->tint[1] = col[1];
        wake->tint[2] = col[2];
        wake->tint[3] = 0xff;
        Model_TintInst(wake->inst, wake->tint);
        Model_TintInst(wake->inst2, wake->tint);
        wake->radius = wake->inst->def->sphereScale;
        wake->scale.x = 0.2f;
        wake->scale.y = 0.2f;
        wake->scale.z = 0.20000000298023224f * p->c;
        wake->growth.x = 0.2f;
        wake->growth.y = 0.2f;
        wake->growth.z = 0.4000000059604645f * p->c;
        wake->age = 0.0f;
        wake->rate = p->invLife;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        return 1;
    }
    case MSG_DESTROY:
        Model_FreeInst(wake->inst);
        Model_FreeInst(wake->inst2);
        return 1;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        wake->age = dt * wake->rate + wake->age;
        if (!(wake->age < 1.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        wake->tint[3] = (u8)(s32)(255.0f - 255.0f * wake->age);
        Model_TintInst(wake->inst, wake->tint);
        Model_TintInst(wake->inst2, wake->tint);
        wake->scale.x = wake->growth.x * dt * wake->rate + wake->scale.x;
        wake->scale.y = wake->growth.y * dt * wake->rate + wake->scale.y;
        wake->scale.z = wake->growth.z * dt * wake->rate + wake->scale.z;
        wake->left.f.pos.y = 0.20000000298023224f * dt + wake->left.f.pos.y;
        wake->right.f.pos.y = 0.20000000298023224f * dt + wake->right.f.pos.y;
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        Frame_ToMatrixScaled(&wake->inst->nodes[0].local, &wake->left.f, &wake->scale);
        Model_Draw(args->view, wake->inst, &wake->left.f, wake->radius);
        Frame_ToMatrixScaled(&wake->inst2->nodes[0].local, &wake->right.f, &wake->scale);
        Model_Draw(args->view, wake->inst2, &wake->right.f, wake->radius);
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00486107, Sfx_WakeHandler);

// 0047fa1b: expanding shockwave (SfxShockwave, SfxShockwaveParams): a cloned model (name per type, table 0x5fa808) scaled by an
// ease-out sine, spinning, fading and, for types 2 and 3, stepping through material frames.
s32 __cdecl Sfx_ShockwaveHandler(GameObj* obj, s16 msg, void* data)
{
    SfxShockwave* m = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        const SfxShockwaveParams* p = data;
        m->frame = *p->frame;
        obj->frame = &m->frame.f;
        m->type = p->type;
        m->inst = Model_CloneSingleInst(RE_IMAGE_PTR(RE_IMAGE(0x005FA808, u32)[m->type & 0xff]));
        ModelInst* inst = m->inst;
        HalObject* o = (HalObject*)&inst->nodes[1];   // a single model: its object follows the root node
        o->flags = (o->flags & ~(HALOBJ_QUALITY_MASK | HALOBJ_QUALITY_B_MASK)) | HALOBJ_QUALITY_BOTH(4);
        m->size = 1.0f * p->size;
        m->growth = p->endSize - p->size;
        m->left = 1.0f;
        m->spinSpeed = 6.4e+02f;
        m->spin = 0.0f;
        m->rate = 1.0f / p->life;
        if (p->colour == NULL) {
            m->tint[0] = 0xff;
            m->tint[1] = 0xff;
            m->tint[2] = 0xff;
        } else {
            memcpy(m->tint, p->colour, 4);
        }
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        return 1;
    }
    case MSG_DESTROY:
        Model_FreeInst(m->inst);
        return 1;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        m->left = m->left - dt * m->rate;
        if (!(m->left > 0.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        m->spin = m->spinSpeed * dt + m->spin;
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        ModelInst* inst = m->inst;
        m->tint[3] = (u8)(s32)(255.0f * m->left);
        Model_TintInst(inst, m->tint);
        if ((m->type & 0xff) == 2)
            Model_RemapMaterial(&inst->nodes[1], 0xffff, g_ExplosionTex[(s32)((1.0f - m->left) * 20.0f)]);
        else if ((m->type & 0xff) == 3)
            Model_RemapMaterial(&inst->nodes[1], 0xffff, g_FireballTex[(s32)((1.0f - m->left) * 6.0f)]);
        f32 s;
        if (!(m->type & SHOCKWAVE_RETURNS)) {
            s = (f32)(crt_sin((double)((1.0f - m->left) * 3.1415927410125732f / 2.0f)) * m->growth + (double)m->size);
        } else if (m->left > 0.5f) {
            s = (f32)(crt_sin((double)((1.0f - m->left) * 3.1415927410125732f)) * m->growth + (double)m->size);
        } else {
            s = (f32)(crt_sin((double)((1.0f - m->left) * 3.1415927410125732f)) * (double)(m->size + m->growth));
        }
        HalVec3 scale = {m->frame.scale[0] * s, m->frame.scale[1] * s, m->frame.scale[2] * s};
        Frame_ToMatrixScaled(&inst->nodes[0].local, &m->frame.f, &scale);
        HalMatrix rot;
        hal_MtxSetRotY(&rot, m->spin);
        hal_MtxMul(&inst->nodes[0].local, &rot, &inst->nodes[0].local);
        Model_Draw(args->view, inst, &m->frame.f, s * 2.0f);
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0047FA1B, Sfx_ShockwaveHandler);

// 0047f169: debris chunk (SfxDebris, SfxDebrisParams): a tumbling "debris1" model (or, for negative scale / one in four, only a
// smoke trail) that bounces on the ground, drags and dies after its lifetime.
s32 __cdecl Sfx_DebrisHandler(GameObj* obj, s16 msg, void* data)
{
    SfxDebris* m = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        SfxDebrisParams* p = data;
        m->body.frame.pos = *p->pos;
        m->body.vel = *p->vel;
        m->body.frame.fwd = m->body.vel;
        m->body.frame.fwd.z = 0.0f;
        if (m->body.frame.fwd.x == 0.0f && m->body.frame.fwd.z == 0.0f) {
            m->body.frame.fwd.x = 0.0f;
            m->body.frame.fwd.y = 0.0f;
            m->body.frame.fwd.z = 1.0f;
            m->spin = 360.0f;
        } else {
            m->spin = hal_VecNormalize(&m->body.frame.fwd) * 360.0f;
        }
        m->body.frame.up.x = 0.0f;
        m->body.frame.up.z = 0.0f;
        m->body.frame.up.y = 1.0f;
        obj->frame = &m->body.frame;
        m->axis.x = -m->body.vel.z;
        m->axis.y = 0.0f;
        m->axis.z = m->body.vel.x;
        if (m->axis.x == 0.0f && m->axis.z == 0.0f) m->axis.x = 1.0f;
        hal_VecNormalize(&m->axis);
        m->gravity = 4.0f;
        m->drag = 0.0f;
        m->bounce = 0.5f;
        m->life = 2.0f;
        m->age = 0.0f;
        m->scale = 0.05000000074505806f * p->scale;
        if (m->scale < 0.0f || (crt_rand() & 3) == 0) {
            if (m->scale < 0.0f) p->scale = -p->scale;
            m->gravity = 0.0f;
            m->drag = 0.800000011920929f;
            m->inst = NULL;
            m->life = m->life / 2.0f;
        } else {
            m->inst = Model_CreateInst((char*)RE_ADDR(0x005FACF8));
        }
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        f32 a = m->inst == NULL ? -p->smokeA : p->smokeA;
        m->smoke = Craft_SpawnSmoke(obj->id, obj->frame, a, p->smokeB, p->scale);
        return 1;
    }
    case MSG_DESTROY:
        if (m->inst) Model_FreeInst(m->inst);
        return 1;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        if (!(m->life < 0.0f)) {
            m->life = m->life - dt;
            if (m->life < 0.0f) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        m->age = m->age + dt;
        f32 hit[10];
        f32 h = World_GetHeight(m->body.frame.pos.x, m->body.frame.pos.z, g_HeightCache, hit);
        if (h < m->body.frame.pos.y) {
            if (World_GetSurfaceType(m->body.frame.pos.x, m->body.frame.pos.z, NULL) == SURFACE_WATER) {
                Sfx_SpawnGroundImpact(&m->body.frame.pos, &m->body.frame.fwd, NODE_NIL);
                m->life = 0.0f;
                return 1;
            }
            HalVec3 n;
            f32 len = hal_VecNormalizeTo(&n, &m->body.vel);
            f32 dot = (n.x * hit[3] + n.y * hit[4] + n.z * hit[5]) * 2.0f;
            if (dot > 0.0f) {
                if (m->age < 0.25f && m->body.vel.x * m->body.vel.x + m->body.vel.z * m->body.vel.z < 0.04000000283122063f) {
                    len = 0.0f;
                    m->age = 0.0f;
                }
                len = len * m->bounce;
                if (len < 0.009999999776482582f) {
                    m->body.vel.z = 0.0f;
                    m->body.vel.y = 0.0f;
                    m->body.vel.x = 0.0f;
                } else {
                    if (m->life < 0.0f) {
                        m->life = m->life + 1.0f;
                        if (!(m->life < 0.0f)) {
                            m->life = 0.0f;
                            return 1;
                        }
                    }
                    m->body.vel.x = (n.x - dot * hit[3]) * len;
                    m->body.vel.y = (n.y - dot * hit[4]) * len;
                    m->body.vel.z = (n.z - dot * hit[5]) * len;
                }
            }
        }
        m->body.frame.pos.x = m->body.vel.x * dt + m->body.frame.pos.x;
        m->body.frame.pos.y = m->body.vel.y * dt + m->body.frame.pos.y;
        m->body.frame.pos.z = m->body.vel.z * dt + m->body.frame.pos.z;
        m->body.vel.y = m->gravity * dt + m->body.vel.y;
        m->body.vel.x = m->body.vel.x - m->body.vel.x * m->drag * dt;
        m->body.vel.y = m->body.vel.y - m->body.vel.y * m->drag * dt;
        m->body.vel.z = m->body.vel.z - m->body.vel.z * m->drag * dt;
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &m->axis, m->spin * dt);
        HalVec3 tmp = m->body.frame.fwd;
        hal_QuatRotateVector(&q, &tmp, &m->body.frame.fwd);
        tmp = m->body.frame.up;
        hal_QuatRotateVector(&q, &tmp, &m->body.frame.up);
        Frame_Orthonormalize(&m->body.frame);
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (m->inst) {
            Frame_ToMatrix(&m->inst->nodes[0].local, &m->body.frame, m->scale);
            Model_Draw(args->view, m->inst, &m->body.frame, 1.0f);
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0047F169, Sfx_DebrisHandler);

// 00486d5d: detached model part (a node cut from its parent model) that flies off, bounces on the ground and spins.
// Created by SfxObj_Detach (SFX_DETACH_VARS, SfxDetachParams); a negative `life` is endless.
// Messages: 1 create, 2 destroy, 3 update, 14 draw-list registration (data = DrawMsgArgs). The node is unlinked from its
// parent's child list on creation and re-linked into the camera's draw list each frame it is visible.
s32 __cdecl SfxObj_DetachHandler(GameObj* obj, s16 msg, void* data)
{
    SFX_DETACH_VARS* m = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        SfxDetachParams* p = data;
        if (obj->flags & OBJF_SMALL_MEM) Assert_Fail("sizeof(SFX_DETACH_VARS) <= OBJ_UMEM_SMALL_SIZE", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_obj.c", 0x62);
        GameObj* owner = Obj_Get(p->objId);
        m->node = Model_FindNode(owner->inst, p->node, NULL);
        m->ref = Obj_MakeRef(obj->id, p->objId);
        SfxObj_GetWorldMatrix(m->node, &m->world);
        m->offset = p->offset;
        m->body.frame.pos.x = m->world.t.x;
        m->body.frame.pos.y = m->world.t.y;
        m->body.frame.pos.z = m->world.t.z;
        m->world.t.x = -m->offset.x;
        m->world.t.y = -m->offset.y;
        m->world.t.z = -m->offset.z;
        m->body.vel = p->vel;
        m->body.frame.fwd.y = 0.0f;
        m->body.frame.fwd.x = 0.0f;
        m->body.frame.fwd.z = 1.0f;
        m->body.frame.up.z = 0.0f;
        m->body.frame.up.x = 0.0f;
        m->body.frame.up.y = 1.0f;
        m->axis.x = -m->body.vel.z;
        m->axis.y = 0.0f;
        m->axis.z = m->body.vel.x;
        if (m->axis.x == 0.0f && m->axis.z == 0.0f) m->axis.x = 1.0f;
        hal_VecNormalize(&m->axis);
        m->spin = p->spin;
        m->gravity = p->gravity;
        m->life = p->life;
        m->bounce = p->bounce;
        m->age = 0.0f;
        // Unlink the node from its parent.
        ModelNode* node = m->node;
        ModelNode *next = node->drawNext, *prev = node->drawPrev;
        if (prev == NULL) {
            if (next) {
                next->drawPrev = NULL;
                node->parent->child = next;
            } else {
                node->parent->child = NULL;
            }
        } else {
            prev->drawNext = next;
            if (next) next->drawPrev = prev;
        }
        node->parent = NULL;
        node->drawPrev = NULL;
        node->drawNext = NULL;
        obj->frame = &m->body.frame;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        msg_SendToList(obj->id, MSG_DRAW_CHILD, NULL);
        return 1;
    }
    case MSG_DESTROY:
        List_Free(m->ref);
        return 1;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        u16 ref = Ref_GetId(m->ref);
        if (ref == NODE_NIL) {
            Obj_Delete(obj->id);
            return 1;
        }
        if (!obj->frame) return 1;
        if (!(m->life < 0.0f)) {
            m->life = m->life - dt;
            if (m->life < 0.0f) {
                ref = Ref_GetId(m->ref);
                if (ref != NODE_NIL) {
                    SfxDetachedMsg q;
                    q.id = obj->id;
                    q.pos[0] = m->body.frame.pos.x + m->offset.x;
                    q.pos[1] = m->body.frame.pos.y + m->offset.y;
                    q.pos[2] = m->body.frame.pos.z + m->offset.z;
                    msg_SendToList(ref, MSG_PIECE_LANDED, &q);
                    if (q.id == NODE_NIL) obj->frame = NULL;
                }
                if (obj->frame) Obj_Delete(obj->id);
                return 1;
            }
        }
        m->age = m->age + dt;
        f32 hit[10];
        f32 h = World_GetHeight(m->body.frame.pos.x + m->offset.x, m->body.frame.pos.z + m->offset.z, g_HeightCache, hit);
        if (m->body.frame.pos.y + m->offset.y + 0.0f > h) {
            HalVec3 n;
            f32 len = hal_VecNormalizeTo(&n, &m->body.vel);
            f32 dot = (n.x * hit[3] + n.y * hit[4] + n.z * hit[5]) * 2.0f;
            if (dot > 0.0f) {
                if (m->age < 0.25f && m->body.vel.x * m->body.vel.x + m->body.vel.z * m->body.vel.z < 0.04000000283122063f) {
                    len = 0.0f;
                    m->age = 0.0f;
                }
                len = len * m->bounce;
                if (len < 0.009999999776482582f) {
                    m->body.vel.z = 0.0f;
                    m->body.vel.y = 0.0f;
                    m->body.vel.x = 0.0f;
                    m->spin = 0.0f;
                } else {
                    if (m->life < 0.0f) {
                        m->life = m->life + 1.0f;
                        if (!(m->life < 0.0f)) {
                            m->life = 0.0f;
                            return 1;
                        }
                    }
                    m->body.vel.x = (n.x - dot * hit[3]) * len;
                    m->body.vel.y = (n.y - dot * hit[4]) * len;
                    m->body.vel.z = (n.z - dot * hit[5]) * len;
                    m->axis.x = -m->body.vel.z;
                    m->axis.y = 0.0f;
                    m->axis.z = m->body.vel.x;
                    if (m->axis.x == 0.0f && m->axis.z == 0.0f) m->axis.x = 1.0f;
                    hal_VecNormalize(&m->axis);
                    m->spin = m->spin * m->bounce;
                }
            }
        }
        m->body.frame.pos.x = m->body.vel.x * dt + m->body.frame.pos.x;
        m->body.frame.pos.y = m->body.vel.y * dt + m->body.frame.pos.y;
        m->body.frame.pos.z = m->body.vel.z * dt + m->body.frame.pos.z;
        m->body.vel.y = m->gravity * dt + m->body.vel.y;
        HalQuat qt;
        hal_QuatFromUnitAxisAngle(&qt, &m->axis, m->spin * dt);
        HalVec3 tmp = m->body.frame.fwd;
        hal_QuatRotateVector(&qt, &tmp, &m->body.frame.fwd);
        tmp = m->body.frame.up;
        hal_QuatRotateVector(&qt, &tmp, &m->body.frame.up);
        Frame_Orthonormalize(&m->body.frame);
        return 1;
    }
    case MSG_DRAW_CHILD: {
        DrawMsgArgs* args = data;
        ModelNode* node = m->node;
        HalMatrix mat;
        Frame_ToMatrix(&mat, &m->body.frame, 1.0f);
        hal_MtxAddTranslation(&mat, m->offset.x, m->offset.y, m->offset.z);
        hal_MtxMul(&mat, &m->world, &node->local);
        if (args) {
            HalVec3 pt = {m->body.frame.pos.x + m->offset.x, m->body.frame.pos.y + m->offset.y, m->body.frame.pos.z + m->offset.z};
            if (hal_SphereInView(args->view, NULL, &pt, 5.0f, NULL) & 0xff) {
                node->drawNext = args->view->root;
                if (node->drawNext) ((ModelNode*)node->drawNext)->drawPrev = node;
                args->view->root = (HalNode*)node;
            }
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00486D5D, SfxObj_DetachHandler);

// 004826c4: water spray (SfxSpray, SfxSprayParams). Type 0 = spray column that follows its owner and sits on the ground,
// 1 = growing water ring, 2 = jumping splash (spawns a flash at the apex), 3 = like 2 but with a caller supplied tint (`dir` of
// the params points to it) and without the flash. The size comes from `dims`, `pos` is for types 1-3, `extra` is the arc's height.
s32 __cdecl Sfx_WaterSprayHandler(GameObj* obj, s16 msg, void* data)
{
    SfxSpray* water = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        SfxSprayParams* p = data;
        water->objId = p->parentObj;
        water->size = *(const HalVec3*)p->dims;
        f32 big = water->size.x > water->size.y ? water->size.x : water->size.y;
        if (!(water->size.z > big)) {
        } else {
            big = water->size.z;
        }
        water->type = (u8)p->type;
        u8 type = water->type;
        if (type == SFX_SPRAY_ATTACHED) {
            water->inst = Model_CreateInst((char*)RE_ADDR(0x005FB028));
            if (!water->inst) Assert_Fail("water->inst.normal != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0xe0);
            Model_SetDrawFlags(water->inst, NULL, HALOBJ_NOFOG | HALOBJ_QUALITY_BOTH(4), 0);
            memcpy(&water->frame, Obj_GetFrame(water->objId), 0x30);
            water->frame.f.pos.y = World_GetHeight(water->frame.f.pos.x, water->frame.f.pos.z, g_HeightCache, NULL);
            water->frame.scale[2] = 0.0f;
            water->frame.scale[1] = 0.0f;
            water->frame.scale[0] = 0.0f;
            water->ref = Obj_MakeRef(NODE_NIL, water->objId);
            if (water->ref == NODE_NIL) {
                Obj_Delete(obj->id);
                return 1;
            }
            water->radius = water->inst->def->sphereScale * big;
            water->arc = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f));
            water->arcSpeed = water->size.y;
            water->arcHeight = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f));
            water->flag = 1;
            water->strength = 1.0f;
        } else if (type >= SFX_SPRAY_RING && type <= SFX_SPRAY_COLUMN) {
            water->inst = Model_CloneSingleInst((char*)RE_ADDR(0x005FB080));
            if (!water->inst) Assert_Fail("water->inst.simple != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_jens.c", 0xf8);
            Model_SetDrawFlags(water->inst, NULL, HALOBJ_NOFOG | HALOBJ_QUALITY_BOTH(4), 0);
            water->frame.f.pos = *(const HalVec3*)p->pos;
            water->frame.f.fwd.x = 0.0f;
            water->frame.f.fwd.y = 0.0f;
            water->frame.f.fwd.z = 1.0f;
            water->frame.f.up.x = 0.0f;
            water->frame.f.up.y = 1.0f;
            water->frame.f.up.z = 0.0f;
            water->frame.scale[2] = 0.0f;
            water->frame.scale[1] = 0.0f;
            water->frame.scale[0] = 0.0f;
            water->growth = p->grow;
            water->rate = p->invLife;
            water->age = 0.0f;
            if (type == SFX_SPRAY_COLUMN) {
                memcpy(water->tint, p->dir, 4);
            } else {
                water->tint[0] = 0xff;
                water->tint[1] = 0xff;
                water->tint[2] = 0xff;
                water->tint[3] = 0xff;
            }
            Model_TintInst(water->inst, water->tint);
            water->ref = NODE_NIL;
            water->radius = water->inst->def->sphereScale * big;
            if (type == SFX_SPRAY_SPLASH || type == SFX_SPRAY_COLUMN) {
                water->arcHeight = p->extra;
                water->arc = Math_Asin(water->size.y / water->arcHeight);
                water->arcSpeed = 3.1415927410125732f - water->arc;
                water->flag = 0;
                water->strength = water->size.x + water->growth;
            }
        }
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        return 1;
    }
    case MSG_DESTROY: {
        if (water->ref != NODE_NIL) List_Free(water->ref);
        if (water->inst && water->type <= SFX_SPRAY_COLUMN) Model_FreeInst(water->inst);
        return 1;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        u8 type = water->type;
        if (type == SFX_SPRAY_ATTACHED) {
            u16 ref = Ref_GetId(water->ref);
            if (ref == NODE_NIL) {
                Obj_Delete(obj->id);
                return 1;
            }
            memcpy(&water->frame, Obj_GetFrame(water->objId), 0x30);
            water->frame.f.fwd.x = 0.0f;
            water->frame.f.fwd.y = 0.0f;
            water->frame.f.fwd.z = 1.0f;
            water->frame.f.up.x = 0.0f;
            water->frame.f.up.y = 1.0f;
            water->frame.f.up.z = 0.0f;
            water->frame.f.pos.y = World_GetHeight(water->frame.f.pos.x, water->frame.f.pos.z, g_HeightCache, NULL);
            water->flag = World_GetSurfaceType(water->frame.f.pos.x, water->frame.f.pos.z, g_HeightCache) != SURFACE_LAND;
            if (!water->flag) {
                water->strength = water->strength - dt * 2.0f;
                if (!(water->strength > 0.0f)) water->strength = 0.0f;
            } else {
                water->strength = water->strength + dt;
                if (!(water->strength <= 1.0f)) water->strength = 1.0f;
            }
            water->arc = water->arc + dt;
            if (!(water->arc < 1.0f)) water->arc = water->arc - 1.0f;
            water->arcHeight = dt * 1.600000023841858f + water->arcHeight;
            if (!(water->arcHeight < 1.0f)) water->arcHeight = water->arcHeight - 1.0f;
            double base = (double)water->arcSpeed;
            double a = (crt_sin((double)(water->arc * 3.1415927410125732f * 2.0f)) + 1.0) / 2.0;
            double b = (crt_sin((double)(water->arcHeight * 3.1415927410125732f * 2.0f)) + 1.0) / 2.0;
            water->size.y = (f32)(b * 2.0 * a + base);
            if (!(water->size.y > 0.0f)) water->size.y = 0.0001f;
            return 1;
        }
        if (type >= SFX_SPRAY_RING && type <= SFX_SPRAY_COLUMN) {
            water->age = water->rate * dt + water->age;
            if (!(water->age < 1.0f)) {
                Obj_Delete(obj->id);
                return 1;
            }
            water->size.x = water->growth * water->rate * dt + water->size.x;
            water->size.z = water->growth * water->rate * dt + water->size.z;
            water->tint[3] = (u8)(s32)(255.0f - 255.0f * water->age);
            Model_TintInst(water->inst, water->tint);
            if (type == SFX_SPRAY_SPLASH || type == SFX_SPRAY_COLUMN) {
                water->arc = water->arcSpeed * water->rate * dt + water->arc;
                water->size.y = (f32)crt_sin((double)water->arc) * water->arcHeight;
                if (!(water->size.y > 0.0f)) water->size.y = 0.01f;
            }
            if (type == SFX_SPRAY_SPLASH && !water->flag && water->age > 0.4000000059604645f) {
                water->flag = 1;
                HalVec3 pos;
                pos.x = water->frame.f.pos.x;
                pos.y = water->frame.f.pos.y - g_WaterAmpY - 0.05000000074505806f;
                pos.z = water->frame.f.pos.z;
                Sfx_SpawnFlash(&pos, NULL, NULL, 0.009999999776482582f, water->strength * 0.6000000238418579f,
                               1.0f / water->rate * 2.200000047683716f);
            }
            return 1;
        }
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        u8 type = water->type;
        if (type == SFX_SPRAY_ATTACHED) {
            HalVec3 v = {water->size.x, water->size.y * water->strength, water->size.z};
            if (water->strength > 0.0f) {
                Frame_ToMatrixScaled(&water->inst->nodes[0].local, &water->frame.f, &v);
                Model_Draw(args->view, water->inst, &water->frame.f, water->radius);
            }
        } else if (type >= SFX_SPRAY_RING && type <= SFX_SPRAY_COLUMN) {
            Frame_ToMatrixScaled(&water->inst->nodes[0].local, &water->frame.f, &water->size);
            Model_Draw(args->view, water->inst, &water->frame.f, water->radius);
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x004826C4, Sfx_WaterSprayHandler);


// Entry i of the trail's ring of points, relative to its anchor.
#define TRAIL_RING(m, i) (&(m)->points[(s32)(i) % SFX_TRAIL_POINTS])

static void Sfx_TrailStoreEntry(SfxTrailPoint* e, const f32* d, const f32* w)
{
    e->left[0] = (s16)(s32)((d[0] - w[0]) * 256.0f);
    e->left[1] = (s16)(s32)((d[1] - w[1]) * 256.0f);
    e->left[2] = (s16)(s32)((d[2] - w[2]) * 256.0f);
    e->right[0] = (s16)(s32)((d[0] + w[0]) * 256.0f);
    e->right[1] = (s16)(s32)((d[1] + w[1]) * 256.0f);
    e->right[2] = (s16)(s32)((d[2] + w[2]) * 256.0f);
}

// 0048003f: ribbon trail behind an object or one of its model locators (SfxTrail, TRAIL_NEW_MSG; see Sfx_CreateTrail). In the
// params `count` sets the sample rate (210 / count per second), with flagA the trail may outlive its parent, and with flagB
// `colours` holds one colour per point. Messages: 1 create, 2 destroy, 3 update, 4 draw, 12 start fading.
s32 __cdecl Sfx_TrailHandler(GameObj* obj, s16 msg, void* data)
{
    SfxTrail* vars = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        TRAIL_NEW_MSG* p = data;
        vars = gsys_malloc(sizeof(SfxTrail), 0);
        obj->data = vars;
        if (!vars) Assert_Fail("vars != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_holger.c", 0x296);
        u16 ref = p->parent_cant_die ? NODE_NIL : (u16)Obj_MakeRef(NODE_NIL, p->parent);
        vars->watch_group = ref;
        if (!p->parent_cant_die && vars->watch_group == NODE_NIL) Assert_Fail("((TRAIL_NEW_MSG *)msg)->parent_cant_die || vars->watch_group != NODE_NIL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\sfx_holger.c", 0x29b);
        vars->objId = p->parent;
        hal_MemCopy(&vars->hal, &g_sfxTrailTemplate, sizeof(SfxTrailBody));
        vars->hal.node.objects = &vars->hal.obj;
        vars->hal.obj.prims = &vars->mesh;
        vars->hal.obj.verts = vars->points;
        vars->mesh.polys = (u32*)vars->quads;
        if (p->colours == NULL) {
            vars->colour[2] = 0xff;
            vars->colour[1] = 0xff;
            vars->colour[0] = 0xff;
            vars->colour[3] = 0x80;
        } else {
            memcpy(vars->colour, p->colours, 4);
        }
        for (s32 i = 0; i < SFX_TRAIL_SEGMENTS; i++) {
            for (s32 k = 0; k < 4; k++) memcpy(vars->quads[i].rgba[k], vars->colour, 4);
        }
        vars->moved = 0;
        vars->dying = 0;
        vars->fadeSpeed = 0;
        vars->colours = p->flagB ? p->colours : NULL;
        vars->numPoints = 0;
        vars->segments = 6;
        vars->width = p->width;
        vars->locator = (u32)p->index;
        vars->sub = p->sub;
        if (p->offset) vars->offset = *(const HalVec3*)p->offset;
        vars->samples = 0.0f;
        vars->sampleRate = 210.0f / (f32)p->count;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        g_sfxTrailCount = g_sfxTrailCount + 1;
        return 1;
    }
    case MSG_DESTROY:
        List_Free(vars->watch_group);
        g_sfxTrailCount = g_sfxTrailCount - 1;
        return 1;
    case MSG_RESET:
        vars->fadeSpeed = 0x80;
        return 1;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        if (vars->dying != 0 || (vars->watch_group != NODE_NIL && Ref_GetId(vars->watch_group) == NODE_NIL)) {
            vars->segments = vars->segments - 1;
            if (vars->segments == 0) {
                Obj_Delete(obj->id);
                return 1;
            }
            return 1;
        }
        vars->moved = 1;
        vars->samples = vars->sampleRate * dt + vars->samples;
        if (vars->fadeSpeed != 0) {
            f32 fade = (f32)vars->fadeSpeed * 2.0f * dt;
            SfxTrailQuad* seg = vars->quads;
            if ((f32)vars->quads[0].rgba[0][3] <= fade) {
                Obj_Delete(obj->id);
                return 1;
            }
            for (s32 i = SFX_TRAIL_SEGMENTS; i > 0; i--, seg++) {
                seg->rgba[0][3] = (u8)(s32)((f32)seg->rgba[0][3] - fade);
                seg->rgba[1][3] = (u8)(s32)((f32)seg->rgba[1][3] - fade);
                seg->rgba[2][3] = (u8)(s32)((f32)seg->rgba[2][3] - fade);
                seg->rgba[3][3] = (u8)(s32)((f32)seg->rgba[3][3] - fade);
            }
        }
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        u16 parentId = vars->watch_group != NODE_NIL ? Ref_GetId(vars->watch_group) : vars->objId;
        f32 v58[3], v80[3];
        if (vars->moved && (vars->watch_group == NODE_NIL || Ref_GetId(vars->watch_group) != NODE_NIL)) {
            ObjFrame* frame = Obj_GetFrame(parentId);
            if (frame) {
                if (vars->numPoints == 0) {
                    vars->anchor = frame->pos;
                    hal_MtxSetTranslation(&vars->hal.node.local, vars->anchor.x, vars->anchor.y, vars->anchor.z);
                }
                if (vars->locator >= 0) {
                    GameObj* owner = Obj_Get(parentId);
                    ObjFrame loc;
                    Model_GetLocatorEx(owner->inst, NULL, vars->sub, &vars->locator, &loc, NULL, 0);
                    hal_VecCross((HalVec3*)v58, (HalVec3*)&loc.fwd, (HalVec3*)&loc.up);
                    v80[0] = loc.pos.x;
                    v80[1] = loc.pos.y;
                    v80[2] = loc.pos.z;
                } else {
                    HalMatrix mat;
                    Frame_ToMatrix(&mat, frame, 1.0f);
                    hal_MtxTransformPoint(&mat, &vars->offset, (HalVec3*)v80);
                    const HalVec3* cam = &g_Viewports[0].camera->view.t;   // the camera's position
                    v58[0] = v80[0] - cam->x;
                    v58[1] = v80[1] - cam->y;
                    v58[2] = v80[2] - cam->z;
                    hal_VecCross((HalVec3*)v58, &frame->fwd, (HalVec3*)v58);
                    hal_VecNormalize((HalVec3*)v58);
                    if (v58[0] > 0.0f) {
                        v58[0] = -v58[0];
                        v58[1] = -v58[1];
                        v58[2] = -v58[2];
                    }
                }
                v80[0] = v80[0] - vars->anchor.x;
                v80[1] = v80[1] - vars->anchor.y;
                v80[2] = v80[2] - vars->anchor.z;
                if (v80[0] * v80[0] + v80[1] * v80[1] + v80[2] * v80[2] > 4096.0f) {
                    // Jumped too far (teleport): restart relative to the parent's position.
                    v80[0] = v80[0] - (frame->pos.x - vars->anchor.x);
                    v80[1] = v80[1] - (frame->pos.y - vars->anchor.y);
                    v80[2] = v80[2] - (frame->pos.z - vars->anchor.z);
                }
                v58[0] *= vars->width;
                v58[1] *= vars->width;
                v58[2] *= vars->width;
                if (vars->numPoints == 0) {
                    Sfx_TrailStoreEntry(TRAIL_RING(vars, 0), v80, v58);
                    vars->samples = 0.0f;
                    vars->numPoints = vars->numPoints + 1;
                } else if (vars->samples > 1.0f) {
                    SfxTrailPoint* prev = TRAIL_RING(vars, (s32)vars->numPoints - 1);
                    f32 dl[3], dr[3];
                    dl[0] = (v80[0] - v58[0]) * 256.0f - (f32)prev->left[0];
                    dl[1] = (v80[1] - v58[1]) * 256.0f - (f32)prev->left[1];
                    dl[2] = (v80[2] - v58[2]) * 256.0f - (f32)prev->left[2];
                    dr[0] = (v80[0] + v58[0]) * 256.0f - (f32)prev->right[0];
                    dr[1] = (v80[1] + v58[1]) * 256.0f - (f32)prev->right[1];
                    dr[2] = (v80[2] + v58[2]) * 256.0f - (f32)prev->right[2];
                    s16 pl[3] = {prev->left[0], prev->left[1], prev->left[2]};
                    s16 pr[3] = {prev->right[0], prev->right[1], prev->right[2]};
                    f32 t = 1.0f;
                    while (vars->samples - t > 0.0f) {
                        f32 frac = t / vars->samples;
                        SfxTrailPoint* e = TRAIL_RING(vars, vars->numPoints);
                        e->left[0] = (s16)(s32)((f32)pl[0] + dl[0] * frac);
                        e->left[1] = (s16)(s32)((f32)pl[1] + dl[1] * frac);
                        e->left[2] = (s16)(s32)((f32)pl[2] + dl[2] * frac);
                        e->right[0] = (s16)(s32)((f32)pr[0] + dr[0] * frac);
                        e->right[1] = (s16)(s32)((f32)pr[1] + dr[1] * frac);
                        e->right[2] = (s16)(s32)((f32)pr[2] + dr[2] * frac);
                        vars->numPoints = vars->numPoints + 1;
                        t += 1.0f;
                    }
                    vars->samples = vars->samples - (t - 1.0f);
                }
                if (vars->samples > 0.0f) Sfx_TrailStoreEntry(TRAIL_RING(vars, vars->numPoints), v80, v58);
                vars->moved = 0;
            }
        }
        // Submit the ribbon.
        s32 count, start;
        u16 pts;
        const SfxTrailPoint* head;
        if (vars->numPoints > 1 || (vars->numPoints > 0 && vars->samples > 0.0f)) {
            if (vars->samples > 0.0f) {
                count = vars->numPoints;
                if (count > (s32)vars->segments + 1) count = (s32)vars->segments + 1;
                start = (s32)vars->numPoints - count;
                head = TRAIL_RING(vars, vars->numPoints);
                pts = vars->numPoints;
                if (pts > 8) pts = 8;
            } else {
                count = (s32)vars->numPoints - 1;
                if (count > (s32)vars->segments) count = vars->segments;
                start = (s32)vars->numPoints - (count + 1);
                head = TRAIL_RING(vars, (s32)vars->numPoints - 1);
                pts = vars->numPoints;
                if (pts > 7) pts = 7;
            }
            start = start % 8;
            const SfxTrailPoint* first = &vars->points[start];
            f32 d0 = (f32)(first->left[0] - head->left[0]) / 512.0f;
            f32 d1 = (f32)(first->left[1] - head->left[1]) / 512.0f;
            f32 d2 = (f32)(first->left[2] - head->left[2]) / 512.0f;
            v58[0] = (f32)head->left[0] / 256.0f + vars->anchor.x + d0;
            v58[1] = (f32)head->left[1] / 256.0f + vars->anchor.y + d1;
            v58[2] = (f32)head->left[2] / 256.0f + vars->anchor.z + d2;
            f32 radius = (f32)crt_sqrt((double)(d0 * d0 + d1 * d1 + d2 * d2));
            if (hal_SphereInView(args->view, NULL, (HalVec3*)v58, radius, NULL) & 0xff) {
                SfxTrailQuad* seg = vars->quads;
                const u8* col = vars->colours;
                vars->mesh.numPolys = count;
                vars->hal.obj.numVerts = pts * 2 + 2;
                u16 vtx = 0x1000;
                u16 step = (u16)(0x1000 / count);
                for (s32 i = count; i > 0; i--, seg++) {
                    seg->vtx[0] = start * 2;
                    seg->vtx[1] = start * 2 + 1;
                    start = (start + 1) % 8;
                    seg->vtx[3] = start * 2;
                    seg->vtx[2] = start * 2 + 1;
                    seg->uv[1][1] = vtx;
                    seg->uv[0][1] = vtx;
                    vtx = vtx - step;
                    seg->uv[3][1] = vtx;
                    seg->uv[2][1] = vtx;
                    if (col) {
                        seg->rgba[1][0] = col[0];
                        seg->rgba[0][0] = seg->rgba[1][0];
                        seg->rgba[1][1] = col[1];
                        seg->rgba[0][1] = seg->rgba[1][1];
                        seg->rgba[1][2] = col[2];
                        seg->rgba[0][2] = seg->rgba[1][2];
                        col += 4;
                        seg->rgba[3][0] = col[0];
                        seg->rgba[2][0] = seg->rgba[3][0];
                        seg->rgba[3][1] = col[1];
                        seg->rgba[2][1] = seg->rgba[3][1];
                        seg->rgba[3][2] = col[2];
                        seg->rgba[2][2] = seg->rgba[3][2];
                    }
                }
                if (parentId == Player_GetObjId(0)
                    && ((g_Players[0].craftVars.statusFlags & CRAFTST_HIDDEN) || g_Viewports[0].camera->mode == CAMMODE_COCKPIT))
                    return 1;
                HalNode* node = &vars->hal.node;
                node->next = args->view->root;
                if (node->next) node->next->prev = node;
                args->view->root = (HalNode*)node;
                node->prev = NULL;
            }
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0048003F, Sfx_TrailHandler);
