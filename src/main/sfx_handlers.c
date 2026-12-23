// main/sfx_handlers.c (funcmap name): Obj_Create handlers of the visual effects (embers, wreck smoke, sprites, ...).
#include "sfx_local.h"
#include "main/viewport.h"
#include "sfx_vars.h"
#include "main/game.h"
#include <string.h>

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
    SfxEmber* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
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
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 3: {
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
    case 4: {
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
    SfxWreckSmoke* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
        SfxWreckSmokeParams* p = data;
        m = gsys_malloc(sizeof(SfxWreckSmoke), 0);
        obj->mem = m;
        if (!obj->mem) Assert_Fail((char*)RE_ADDR(0x005FB108), (char*)RE_ADDR(0x005FB0D8), 0x49f);
        m->hal.node.children = NULL;
        m->hal.node.parent = NULL;
        m->hal.node.prev = NULL;
        m->hal.node.next = NULL;
        m->hal.node.unk_14 = 0;
        m->hal.node.objects = &m->hal.obj;
        m->hal.obj.source = NULL;
        m->hal.obj.prev = NULL;
        m->hal.obj.next = NULL;
        m->hal.obj.flags = 0x49000000;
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
        m->spr.material = RE_GLOBAL(0x00704190, u16);
        hal_ClearObjectViewFlags(&m->hal.obj);
        m->pos.x = -100.0f;
        m->pos.y = -100.0f;
        m->pos.z = -100.0f;
        m->phase = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 160.0f));
        m->frame = m->phase * 16.0f;
        m->alpha = 255.0f - m->phase * 255.0f * 2.0f;
        m->objId = p->objId;
        m->ref = Obj_MakeRef(0xffff, p->objId);
        if (m->ref == 0xffff) {
            Obj_Delete(obj->id);
            return 1;
        }
        m->surfaceScale = p->surfaceScale;
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        Sfx_RandomSurfacePointLocal(m->objId, &m->local.x, m->surfaceScale);
        return 1;
    }
    case 2:
        if (m->ref != 0xffff) List_Free(m->ref);
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        if (Ref_GetId(m->ref) == 0xffff) {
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
    case 4: {
        DrawMsgArgs* args = data;
        hal_MtxSetTranslation(&m->hal.node.local, m->pos.x, m->pos.y, m->pos.z);
        s32 n = (s32)m->frame;
        s32 a = n < 0 ? -n : n;
        s32 i = (a & 7);
        if (n < 0) i = -i;
        m->spr.material = RE_ARRAY(0x00704190, u16)[i];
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
    SfxSprite* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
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
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 3: {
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
    case 4: {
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

// 00486107: wake / surface spray (SfxWake, SfxWakeParams): two copies of the creator's frame (left and right edge of the wake)
// carrying a "wake" model each, spread sideways, rotated by 5 degrees and by the params' a and b, tinted and fading while
// growing.
s32 __cdecl Sfx_WakeHandler(GameObj* obj, s16 msg, void* data)
{
    SfxWake* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
        SfxWakeParams* p = data;
        if (obj->flags & OBJF_SMALL_MEM) Assert_Fail((char*)RE_ADDR(0x005FB14C), (char*)RE_ADDR(0x005FB11C), 0x85d);
        m->instL = Model_CloneSingleInst((char*)RE_ADDR(0x005FB17C));
        if (!m->instL) Assert_Fail((char*)RE_ADDR(0x005FB1B4), (char*)RE_ADDR(0x005FB184), 0x860);
        Model_SetDrawFlags(m->instL, NULL, 0x9010000, 0);
        m->instR = Model_CloneSingleInst((char*)RE_ADDR(0x005FB1C8));
        if (!m->instR) Assert_Fail((char*)RE_ADDR(0x005FB200), (char*)RE_ADDR(0x005FB1D0), 0x864);
        Model_SetDrawFlags(m->instR, NULL, 0x9010000, 0);
        m->left = *(const SfxFrame*)p->pos;
        HalVec3 right;
        hal_VecCross(&right, &m->left.f.up, &m->left.f.fwd);
        f32 off = ((f32)(crt_rand() & 0x7f) - 64.0f) / (64.0f / p->halfSize);
        HalVec3 at = {right.x * off + m->left.f.pos.x, right.y * off + m->left.f.pos.y, right.z * off + m->left.f.pos.z};
        Sfx_AttachEmitterToNode(p->objId, &at, (f32*)p->vel, p->scale, p->k, p->colB);
        m->fwd = m->left.f.fwd;
        m->up = m->left.f.up;
        m->left.f.pos.x = m->left.f.pos.x - right.x * p->halfSize;
        m->left.f.pos.y = m->left.f.pos.y - right.y * p->halfSize;
        m->left.f.pos.z = m->left.f.pos.z - right.z * p->halfSize;
        HalQuat q, q1, q2;
        hal_QuatFromUnitAxisAngle(&q, &right, 5.0f);
        hal_QuatFromUnitAxisAngle(&q1, &m->left.f.fwd, p->b);
        hal_QuatMul(&q, &q1, &q2);
        q1 = q2;
        hal_QuatFromUnitAxisAngle(&q2, &m->left.f.up, p->a);
        hal_QuatMul(&q1, &q2, &q);
        hal_QuatRotateVector(&q, &m->left.f.fwd, &m->left.f.fwd);
        hal_QuatRotateVector(&q, &m->left.f.up, &m->left.f.up);
        m->right = *(const SfxFrame*)p->pos;
        m->right.f.pos.x = right.x * p->halfSize + m->right.f.pos.x;
        m->right.f.pos.y = right.y * p->halfSize + m->right.f.pos.y;
        m->right.f.pos.z = right.z * p->halfSize + m->right.f.pos.z;
        hal_QuatFromUnitAxisAngle(&q, &right, 5.0f);
        hal_QuatFromUnitAxisAngle(&q1, &m->right.f.fwd, -p->b);
        hal_QuatMul(&q, &q1, &q2);
        q1 = q2;
        hal_QuatFromUnitAxisAngle(&q2, &m->right.f.up, -p->a);
        hal_QuatMul(&q1, &q2, &q);
        hal_QuatRotateVector(&q, &m->right.f.fwd, &m->right.f.fwd);
        hal_QuatRotateVector(&q, &m->right.f.up, &m->right.f.up);
        const u8* col = p->colA;
        m->tint[0] = col[0];
        m->tint[1] = col[1];
        m->tint[2] = col[2];
        m->tint[3] = 0xff;
        Model_TintInst(m->instL, m->tint);
        Model_TintInst(m->instR, m->tint);
        m->radius = m->instL->def->sphereScale;
        m->scale.x = 0.2f;
        m->scale.y = 0.2f;
        m->scale.z = 0.20000000298023224f * p->c;
        m->growth.x = 0.2f;
        m->growth.y = 0.2f;
        m->growth.z = 0.4000000059604645f * p->c;
        m->age = 0.0f;
        m->rate = p->invLife;
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 2:
        Model_FreeInst(m->instL);
        Model_FreeInst(m->instR);
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        m->age = dt * m->rate + m->age;
        if (!(m->age < 1.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        m->tint[3] = (u8)(s32)(255.0f - 255.0f * m->age);
        Model_TintInst(m->instL, m->tint);
        Model_TintInst(m->instR, m->tint);
        m->scale.x = m->growth.x * dt * m->rate + m->scale.x;
        m->scale.y = m->growth.y * dt * m->rate + m->scale.y;
        m->scale.z = m->growth.z * dt * m->rate + m->scale.z;
        m->left.f.pos.y = 0.20000000298023224f * dt + m->left.f.pos.y;
        m->right.f.pos.y = 0.20000000298023224f * dt + m->right.f.pos.y;
        return 1;
    }
    case 4: {
        DrawMsgArgs* args = data;
        Frame_ToMatrixScaled(&m->instL->nodes[0].local, &m->left.f, &m->scale);
        Model_Draw(args->view, m->instL, &m->left.f, m->radius);
        Frame_ToMatrixScaled(&m->instR->nodes[0].local, &m->right.f, &m->scale);
        Model_Draw(args->view, m->instR, &m->right.f, m->radius);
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
    SfxShockwave* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
        const SfxShockwaveParams* p = data;
        m->frame = *p->frame;
        obj->frame = &m->frame.f;
        m->type = p->type;
        m->inst = Model_CloneSingleInst(RE_IMAGE_PTR(RE_IMAGE(0x005FA808, u32)[m->type & 0xff]));
        ModelInst* inst = m->inst;
        HalObject* o = (HalObject*)&inst->nodes[1];   // a single model: its object follows the root node
        o->flags = (o->flags & 0xf03fffff) | 0x9000000;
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
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 2:
        Model_FreeInst(m->inst);
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        m->left = m->left - dt * m->rate;
        if (!(m->left > 0.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        m->spin = m->spinSpeed * dt + m->spin;
        return 1;
    }
    case 4: {
        DrawMsgArgs* args = data;
        ModelInst* inst = m->inst;
        m->tint[3] = (u8)(s32)(255.0f * m->left);
        Model_TintInst(inst, m->tint);
        if ((m->type & 0xff) == 2)
            Model_RemapMaterial(&inst->nodes[1], 0xffff, RE_ARRAY(0x00704120, u16)[(s32)((1.0f - m->left) * 20.0f)]);
        else if ((m->type & 0xff) == 3)
            Model_RemapMaterial(&inst->nodes[1], 0xffff, RE_ARRAY(0x007040C0, u16)[(s32)((1.0f - m->left) * 6.0f)]);
        f32 s;
        if (!(m->type & 0x8000)) {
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
    SfxDebris* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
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
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        f32 a = m->inst == NULL ? -p->smokeA : p->smokeA;
        m->smoke = Craft_SpawnSmoke(obj->id, obj->frame, a, p->smokeB, p->scale);
        return 1;
    }
    case 2:
        if (m->inst) Model_FreeInst(m->inst);
        return 1;
    case 3: {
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
            if (World_GetSurfaceType(m->body.frame.pos.x, m->body.frame.pos.z, NULL) == 1) {
                Sfx_SpawnGroundImpact(&m->body.frame.pos, &m->body.frame.fwd, 0xffff);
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
    case 4: {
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
// Created by SfxObj_Detach (SfxDetached, SfxDetachParams); a negative `life` is endless.
// Messages: 1 create, 2 destroy, 3 update, 14 draw-list registration (data = DrawMsgArgs). The node is unlinked from its
// parent's child list on creation and re-linked into the camera's draw list each frame it is visible.
s32 __cdecl SfxObj_DetachHandler(GameObj* obj, s16 msg, void* data)
{
    SfxDetached* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
        SfxDetachParams* p = data;
        if (obj->flags & OBJF_SMALL_MEM) Assert_Fail((char*)RE_ADDR(0x005FB288), (char*)RE_ADDR(0x005FB258), 0x62);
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
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        msg_SendToList(obj->id, 0xe, NULL);
        return 1;
    }
    case 2:
        List_Free(m->ref);
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        u16 ref = Ref_GetId(m->ref);
        if (ref == 0xffff) {
            Obj_Delete(obj->id);
            return 1;
        }
        if (!obj->frame) return 1;
        if (!(m->life < 0.0f)) {
            m->life = m->life - dt;
            if (m->life < 0.0f) {
                ref = Ref_GetId(m->ref);
                if (ref != 0xffff) {
                    SfxDetachedMsg q;
                    q.id = obj->id;
                    q.pos[0] = m->body.frame.pos.x + m->offset.x;
                    q.pos[1] = m->body.frame.pos.y + m->offset.y;
                    q.pos[2] = m->body.frame.pos.z + m->offset.z;
                    msg_SendToList(ref, 0xf, &q);
                    if (q.id == 0xffff) obj->frame = NULL;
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
    case 14: {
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
    SfxSpray* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
        SfxSprayParams* p = data;
        m->objId = p->parentObj;
        m->size = *(const HalVec3*)p->dims;
        f32 big = m->size.x > m->size.y ? m->size.x : m->size.y;
        if (!(m->size.z > big)) {
        } else {
            big = m->size.z;
        }
        m->type = (u8)p->type;
        u8 type = m->type;
        if (type == 0) {
            m->inst = Model_CreateInst((char*)RE_ADDR(0x005FB028));
            if (!m->inst) Assert_Fail((char*)RE_ADDR(0x005FB064), (char*)RE_ADDR(0x005FB034), 0xe0);
            Model_SetDrawFlags(m->inst, NULL, 0x9010000, 0);
            memcpy(&m->frame, Obj_GetFrame(m->objId), 0x30);
            m->frame.f.pos.y = World_GetHeight(m->frame.f.pos.x, m->frame.f.pos.z, g_HeightCache, NULL);
            m->frame.scale[2] = 0.0f;
            m->frame.scale[1] = 0.0f;
            m->frame.scale[0] = 0.0f;
            m->ref = Obj_MakeRef(0xffff, m->objId);
            if (m->ref == 0xffff) {
                Obj_Delete(obj->id);
                return 1;
            }
            m->radius = m->inst->def->sphereScale * big;
            m->arc = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f));
            m->arcSpeed = m->size.y;
            m->arcHeight = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f));
            m->flag = 1;
            m->strength = 1.0f;
        } else if (type >= 1 && type <= 3) {
            m->inst = Model_CloneSingleInst((char*)RE_ADDR(0x005FB080));
            if (!m->inst) Assert_Fail((char*)RE_ADDR(0x005FB0BC), (char*)RE_ADDR(0x005FB08C), 0xf8);
            Model_SetDrawFlags(m->inst, NULL, 0x9010000, 0);
            m->frame.f.pos = *(const HalVec3*)p->pos;
            m->frame.f.fwd.x = 0.0f;
            m->frame.f.fwd.y = 0.0f;
            m->frame.f.fwd.z = 1.0f;
            m->frame.f.up.x = 0.0f;
            m->frame.f.up.y = 1.0f;
            m->frame.f.up.z = 0.0f;
            m->frame.scale[2] = 0.0f;
            m->frame.scale[1] = 0.0f;
            m->frame.scale[0] = 0.0f;
            m->growth = p->grow;
            m->rate = p->invLife;
            m->age = 0.0f;
            if (type == 3) {
                memcpy(m->tint, p->dir, 4);
            } else {
                m->tint[0] = 0xff;
                m->tint[1] = 0xff;
                m->tint[2] = 0xff;
                m->tint[3] = 0xff;
            }
            Model_TintInst(m->inst, m->tint);
            m->ref = 0xffff;
            m->radius = m->inst->def->sphereScale * big;
            if (type == 2 || type == 3) {
                m->arcHeight = p->extra;
                m->arc = Math_Asin(m->size.y / m->arcHeight);
                m->arcSpeed = 3.1415927410125732f - m->arc;
                m->flag = 0;
                m->strength = m->size.x + m->growth;
            }
        }
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 2: {
        if (m->ref != 0xffff) List_Free(m->ref);
        if (m->inst && m->type <= 3) Model_FreeInst(m->inst);
        return 1;
    }
    case 3: {
        f32 dt = *(f32*)data;
        u8 type = m->type;
        if (type == 0) {
            u16 ref = Ref_GetId(m->ref);
            if (ref == 0xffff) {
                Obj_Delete(obj->id);
                return 1;
            }
            memcpy(&m->frame, Obj_GetFrame(m->objId), 0x30);
            m->frame.f.fwd.x = 0.0f;
            m->frame.f.fwd.y = 0.0f;
            m->frame.f.fwd.z = 1.0f;
            m->frame.f.up.x = 0.0f;
            m->frame.f.up.y = 1.0f;
            m->frame.f.up.z = 0.0f;
            m->frame.f.pos.y = World_GetHeight(m->frame.f.pos.x, m->frame.f.pos.z, g_HeightCache, NULL);
            m->flag = World_GetSurfaceType(m->frame.f.pos.x, m->frame.f.pos.z, g_HeightCache) != 0;
            if (!m->flag) {
                m->strength = m->strength - dt * 2.0f;
                if (!(m->strength > 0.0f)) m->strength = 0.0f;
            } else {
                m->strength = m->strength + dt;
                if (!(m->strength <= 1.0f)) m->strength = 1.0f;
            }
            m->arc = m->arc + dt;
            if (!(m->arc < 1.0f)) m->arc = m->arc - 1.0f;
            m->arcHeight = dt * 1.600000023841858f + m->arcHeight;
            if (!(m->arcHeight < 1.0f)) m->arcHeight = m->arcHeight - 1.0f;
            double base = (double)m->arcSpeed;
            double a = (crt_sin((double)(m->arc * 3.1415927410125732f * 2.0f)) + 1.0) / 2.0;
            double b = (crt_sin((double)(m->arcHeight * 3.1415927410125732f * 2.0f)) + 1.0) / 2.0;
            m->size.y = (f32)(b * 2.0 * a + base);
            if (!(m->size.y > 0.0f)) m->size.y = 0.0001f;
            return 1;
        }
        if (type >= 1 && type <= 3) {
            m->age = m->rate * dt + m->age;
            if (!(m->age < 1.0f)) {
                Obj_Delete(obj->id);
                return 1;
            }
            m->size.x = m->growth * m->rate * dt + m->size.x;
            m->size.z = m->growth * m->rate * dt + m->size.z;
            m->tint[3] = (u8)(s32)(255.0f - 255.0f * m->age);
            Model_TintInst(m->inst, m->tint);
            if (type == 2 || type == 3) {
                m->arc = m->arcSpeed * m->rate * dt + m->arc;
                m->size.y = (f32)crt_sin((double)m->arc) * m->arcHeight;
                if (!(m->size.y > 0.0f)) m->size.y = 0.01f;
            }
            if (type == 2 && !m->flag && m->age > 0.4000000059604645f) {
                m->flag = 1;
                HalVec3 pos;
                pos.x = m->frame.f.pos.x;
                pos.y = m->frame.f.pos.y - RE_GLOBAL(0x00703DC8, f32) - 0.05000000074505806f;
                pos.z = m->frame.f.pos.z;
                Sfx_SpawnFlash(&pos, NULL, NULL, 0.009999999776482582f, m->strength * 0.6000000238418579f,
                               1.0f / m->rate * 2.200000047683716f);
            }
            return 1;
        }
        return 1;
    }
    case 4: {
        DrawMsgArgs* args = data;
        u8 type = m->type;
        if (type == 0) {
            HalVec3 v = {m->size.x, m->size.y * m->strength, m->size.z};
            if (m->strength > 0.0f) {
                Frame_ToMatrixScaled(&m->inst->nodes[0].local, &m->frame.f, &v);
                Model_Draw(args->view, m->inst, &m->frame.f, m->radius);
            }
        } else if (type >= 1 && type <= 3) {
            Frame_ToMatrixScaled(&m->inst->nodes[0].local, &m->frame.f, &m->size);
            Model_Draw(args->view, m->inst, &m->frame.f, m->radius);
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

// 0048003f: ribbon trail behind an object or one of its model locators (SfxTrail, SfxTrailParams; see Sfx_CreateTrail). In the
// params `count` sets the sample rate (210 / count per second), with flagA the trail may outlive its parent, and with flagB
// `colours` holds one colour per point. Messages: 1 create, 2 destroy, 3 update, 4 draw, 12 start fading.
s32 __cdecl Sfx_TrailHandler(GameObj* obj, s16 msg, void* data)
{
    SfxTrail* m = obj->mem;
    switch ((u16)msg) {
    case 1: {
        SfxTrailParams* p = data;
        m = gsys_malloc(sizeof(SfxTrail), 0);
        obj->mem = m;
        if (!m) Assert_Fail((char*)RE_ADDR(0x005FAD30), (char*)RE_ADDR(0x005FAD00), 0x296);
        u16 ref = p->flagA ? 0xffff : (u16)Obj_MakeRef(0xffff, p->parent);
        m->ref = ref;
        if (!p->flagA && m->ref == 0xffff) Assert_Fail((char*)RE_ADDR(0x005FAD70), (char*)RE_ADDR(0x005FAD40), 0x29b);
        m->objId = p->parent;
        hal_MemCopy(&m->hal, &g_sfxTrailTemplate, sizeof(SfxTrailBody));
        m->hal.node.objects = &m->hal.obj;
        m->hal.obj.prims = &m->mesh;
        m->hal.obj.verts = m->points;
        m->mesh.polys = (u32*)m->quads;
        if (p->colours == NULL) {
            m->colour[2] = 0xff;
            m->colour[1] = 0xff;
            m->colour[0] = 0xff;
            m->colour[3] = 0x80;
        } else {
            memcpy(m->colour, p->colours, 4);
        }
        for (s32 i = 0; i < SFX_TRAIL_SEGMENTS; i++) {
            for (s32 k = 0; k < 4; k++) memcpy(m->quads[i].rgba[k], m->colour, 4);
        }
        m->moved = 0;
        m->dying = 0;
        m->fadeSpeed = 0;
        m->colours = p->flagB ? p->colours : NULL;
        m->numPoints = 0;
        m->segments = 6;
        m->width = p->width;
        m->locator = (u32)p->index;
        m->sub = p->sub;
        if (p->offset) m->offset = *(const HalVec3*)p->offset;
        m->samples = 0.0f;
        m->sampleRate = 210.0f / (f32)p->count;
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        RE_GLOBAL(0x0064BC7C, s32) = RE_GLOBAL(0x0064BC7C, s32) + 1;
        return 1;
    }
    case 2:
        List_Free(m->ref);
        RE_GLOBAL(0x0064BC7C, s32) = RE_GLOBAL(0x0064BC7C, s32) - 1;
        return 1;
    case 12:
        m->fadeSpeed = 0x80;
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        if (m->dying != 0 || (m->ref != 0xffff && Ref_GetId(m->ref) == 0xffff)) {
            m->segments = m->segments - 1;
            if (m->segments == 0) {
                Obj_Delete(obj->id);
                return 1;
            }
            return 1;
        }
        m->moved = 1;
        m->samples = m->sampleRate * dt + m->samples;
        if (m->fadeSpeed != 0) {
            f32 fade = (f32)m->fadeSpeed * 2.0f * dt;
            SfxTrailQuad* seg = m->quads;
            if ((f32)m->quads[0].rgba[0][3] <= fade) {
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
    case 4: {
        DrawMsgArgs* args = data;
        u16 parentId = m->ref != 0xffff ? Ref_GetId(m->ref) : m->objId;
        f32 v58[3], v80[3];
        if (m->moved && (m->ref == 0xffff || Ref_GetId(m->ref) != 0xffff)) {
            ObjFrame* frame = Obj_GetFrame(parentId);
            if (frame) {
                if (m->numPoints == 0) {
                    m->anchor = frame->pos;
                    hal_MtxSetTranslation(&m->hal.node.local, m->anchor.x, m->anchor.y, m->anchor.z);
                }
                if (m->locator >= 0) {
                    GameObj* owner = Obj_Get(parentId);
                    ObjFrame loc;
                    Model_GetLocatorEx(owner->inst, NULL, m->sub, &m->locator, &loc, NULL, 0);
                    hal_VecCross((HalVec3*)v58, (HalVec3*)&loc.fwd, (HalVec3*)&loc.up);
                    v80[0] = loc.pos.x;
                    v80[1] = loc.pos.y;
                    v80[2] = loc.pos.z;
                } else {
                    HalMatrix mat;
                    Frame_ToMatrix(&mat, frame, 1.0f);
                    hal_MtxTransformPoint(&mat, &m->offset, (HalVec3*)v80);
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
                v80[0] = v80[0] - m->anchor.x;
                v80[1] = v80[1] - m->anchor.y;
                v80[2] = v80[2] - m->anchor.z;
                if (v80[0] * v80[0] + v80[1] * v80[1] + v80[2] * v80[2] > 4096.0f) {
                    // Jumped too far (teleport): restart relative to the parent's position.
                    v80[0] = v80[0] - (frame->pos.x - m->anchor.x);
                    v80[1] = v80[1] - (frame->pos.y - m->anchor.y);
                    v80[2] = v80[2] - (frame->pos.z - m->anchor.z);
                }
                v58[0] *= m->width;
                v58[1] *= m->width;
                v58[2] *= m->width;
                if (m->numPoints == 0) {
                    Sfx_TrailStoreEntry(TRAIL_RING(m, 0), v80, v58);
                    m->samples = 0.0f;
                    m->numPoints = m->numPoints + 1;
                } else if (m->samples > 1.0f) {
                    SfxTrailPoint* prev = TRAIL_RING(m, (s32)m->numPoints - 1);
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
                    while (m->samples - t > 0.0f) {
                        f32 frac = t / m->samples;
                        SfxTrailPoint* e = TRAIL_RING(m, m->numPoints);
                        e->left[0] = (s16)(s32)((f32)pl[0] + dl[0] * frac);
                        e->left[1] = (s16)(s32)((f32)pl[1] + dl[1] * frac);
                        e->left[2] = (s16)(s32)((f32)pl[2] + dl[2] * frac);
                        e->right[0] = (s16)(s32)((f32)pr[0] + dr[0] * frac);
                        e->right[1] = (s16)(s32)((f32)pr[1] + dr[1] * frac);
                        e->right[2] = (s16)(s32)((f32)pr[2] + dr[2] * frac);
                        m->numPoints = m->numPoints + 1;
                        t += 1.0f;
                    }
                    m->samples = m->samples - (t - 1.0f);
                }
                if (m->samples > 0.0f) Sfx_TrailStoreEntry(TRAIL_RING(m, m->numPoints), v80, v58);
                m->moved = 0;
            }
        }
        // Submit the ribbon.
        s32 count, start;
        u16 pts;
        const SfxTrailPoint* head;
        if (m->numPoints > 1 || (m->numPoints > 0 && m->samples > 0.0f)) {
            if (m->samples > 0.0f) {
                count = m->numPoints;
                if (count > (s32)m->segments + 1) count = (s32)m->segments + 1;
                start = (s32)m->numPoints - count;
                head = TRAIL_RING(m, m->numPoints);
                pts = m->numPoints;
                if (pts > 8) pts = 8;
            } else {
                count = (s32)m->numPoints - 1;
                if (count > (s32)m->segments) count = m->segments;
                start = (s32)m->numPoints - (count + 1);
                head = TRAIL_RING(m, (s32)m->numPoints - 1);
                pts = m->numPoints;
                if (pts > 7) pts = 7;
            }
            start = start % 8;
            const SfxTrailPoint* first = &m->points[start];
            f32 d0 = (f32)(first->left[0] - head->left[0]) / 512.0f;
            f32 d1 = (f32)(first->left[1] - head->left[1]) / 512.0f;
            f32 d2 = (f32)(first->left[2] - head->left[2]) / 512.0f;
            v58[0] = (f32)head->left[0] / 256.0f + m->anchor.x + d0;
            v58[1] = (f32)head->left[1] / 256.0f + m->anchor.y + d1;
            v58[2] = (f32)head->left[2] / 256.0f + m->anchor.z + d2;
            f32 radius = (f32)crt_sqrt((double)(d0 * d0 + d1 * d1 + d2 * d2));
            if (hal_SphereInView(args->view, NULL, (HalVec3*)v58, radius, NULL) & 0xff) {
                SfxTrailQuad* seg = m->quads;
                const u8* col = m->colours;
                m->mesh.numPolys = count;
                m->hal.obj.numVerts = pts * 2 + 2;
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
                    && ((g_Players[0].craftVars.statusFlags & CRAFTST_HIDDEN) || g_Viewports[0].camera->mode == 3))
                    return 1;
                HalNode* node = &m->hal.node;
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
