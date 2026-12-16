// main/sfx_handlers.c (funcmap name): Obj_Create handlers of the visual effects (embers, wreck smoke, sprites, ...).
#include "sfx_local.h"
#include <string.h>

// Queue node `node` (inside an effect's mem) on the glow/effect draw list of the view (view+0x48 -> head at +0x20).
static void Sfx_QueueDraw(u8* node, u8* view)
{
    u8* list = *(u8**)(view + 0x48);
    *(void**)node = *(void**)(list + 0x20);
    if (*(u8**)node) *(void**)(*(u8**)node + 4) = node;
    *(u32*)(node + 4) = 0;
    *(void**)(list + 0x20) = node;
}

// 00483dec: ember: a spark that flies along a random direction, rises (gravity pulls up), spins and spawns a water
// column when it falls into the ground. Mem: +0 frame, +0x24 velocity, +0x38 view position, +0x42 sprite, +0x4c angle,
// +0x50/0x54 size, +0x58/0x5a, +0x5c/+0x60 colours, +0x68 age.
s32 __cdecl Sfx_EmberHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8** p = (u8**)data;
        *(u16*)(m + 0x40) = 0x201;
        *(u32*)(m + 0x5c) = **(u32**)(p + 1);
        *(u16*)(m + 0x5a) = 0;
        *(u16*)(m + 0x58) = 0;
        *(u32*)(m + 0x50) = ((u32*)p)[3];
        *(u32*)(m + 0x54) = ((u32*)p)[3];
        *(u32*)(m + 0x4c) = 0;
        *(HalVec3*)m = *(HalVec3*)p[0];
        *(u32*)(m + 0x68) = 0;
        *(u32*)(m + 0x60) = **(u32**)(p + 2);
        Sfx_RandomConeDir((HalVec3*)(m + 0x18), (HalVec3*)(m + 0xc), 0.0f, 0x32, 0, 0);
        *(f32*)(m + 0x18) = 1.0f - *(f32*)(m + 0xc);
        *(f32*)(m + 0x1c) = 1.0f - *(f32*)(m + 0x10);
        *(f32*)(m + 0x20) = 1.0f - *(f32*)(m + 0x14);
        Frame_Orthonormalize((ObjFrame*)m);
        *(HalVec3*)(m + 0x24) = *(HalVec3*)(m + 0xc);
        Sfx_RandomRange((f32*)(m + 0x24), 0.800000011920929f, 3.5f);
        *(u32*)(m + 0x64) = 0;
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 3: {
        f32 dt = *(f32*)data;
        HalVec3 dn = {0.0f, -1.0f, 0.0f};
        *(f32*)m = *(f32*)(m + 0x24) * dt + *(f32*)m;
        *(f32*)(m + 4) = *(f32*)(m + 0x28) * dt + *(f32*)(m + 4);
        *(f32*)(m + 8) = *(f32*)(m + 0x2c) * dt + *(f32*)(m + 8);
        *(f32*)(m + 0x28) = 5.0f * dt + *(f32*)(m + 0x28);
        hal_VecNormalizeTo((HalVec3*)(m + 0xc), (HalVec3*)(m + 0x24));
        f32 angle = Math_Acos(hal_VecDot(&dn, (HalVec3*)(m + 0xc))) * 57.295780181884766f;
        HalMatrix* cam = &Viewport_ActiveCamera(0)->view;
        HalVec3 d = {*(f32*)m - cam->t.x, *(f32*)(m + 4) - cam->t.y, *(f32*)(m + 8) - cam->t.z};
        HalVec3 cr;
        hal_VecCross(&cr, &d, (HalVec3*)(m + 0xc));
        if (cr.y < 0.0f) *(f32*)(m + 0x4c) = angle + 45.0f;
        else *(f32*)(m + 0x4c) = -angle + 45.0f;
        if (*(f32*)(m + 0x28) > 0.0f) {
            *(f32*)(m + 0x68) = 10.0f * dt + *(f32*)(m + 0x68);
            if (*(f32*)(m + 0x68) > 5.0f) *(f32*)(m + 0x68) = 5.0f;
        }
        f32 h = World_GetHeight(*(f32*)m, *(f32*)(m + 8), g_HeightCache, NULL);
        if (h < *(f32*)(m + 4)) {
            HalVec3 pos = {*(f32*)m, h - 0.20000000298023224f, *(f32*)(m + 8)};
            Sfx_SpawnWaterColumn(&pos, (HalVec3*)(m + 0x60), 0.05f, 0.2f, 0.2f, 0.4f, 0.5f);
            Obj_Delete(obj->id);
            return 1;
        }
        return 1;
    }
    case 4: {
        u8* view = (u8*)data;
        if (!(hal_SphereInView(*(void**)view, NULL, (HalVec3*)m, 1.0f, NULL) & 0xff)) return 1;
        *(u16*)(m + 0x42) = g_ParticleSprites[(s32)*(f32*)(m + 0x68) + 6];
        *(u16*)(m + 0x38) = (u16)(s32)((*(f32*)m - *(f32*)(view + 0x18)) * 256.0f);
        *(u16*)(m + 0x3a) = (u16)(s32)((*(f32*)(m + 4) - *(f32*)(view + 0x1c)) * 256.0f);
        *(u16*)(m + 0x3c) = (u16)(s32)((*(f32*)(m + 8) - *(f32*)(view + 0x20)) * 256.0f);
        Sfx_QueueDraw(m + 0x30, view);
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00483DEC, Sfx_EmberHandler);

#define MF(o)  (*(f32*)(m + (o)))
#define MU16(o) (*(u16*)(m + (o)))
#define MU32(o) (*(u32*)(m + (o)))
#define MU8(o)  (*(u8*)(m + (o)))

// 00484534: smoke around a burning wreck. Creation params {u32 surfaceScale, f32 size, u16 objId}. The effect follows
// the object through a weak reference and re-seeds a random surface point of it every cycle; it is deleted when the
// object is gone. Mem 0xf8 bytes: +0 world position, +0xc phase*16, +0x10 draw list node, +0x2c matrix, +0x5c HalObject
// view flags, +0xb0 flags, +0xb2 sprite, +0xcf alpha, +0xd0 phase, +0xd4 alpha, +0xe8 local point, +0xf4 object, +0xf6 ref.
s32 __cdecl Sfx_WreckSmokeHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8* p = (u8*)data;
        m = gsys_malloc(0xf8, 0);
        obj->mem = m;
        if (!obj->mem) Assert_Fail((char*)RE_ADDR(0x005FB108), (char*)RE_ADDR(0x005FB0D8), 0x49f);
        MU32(0x1c) = 0;
        MU32(0x18) = 0;
        MU32(0x14) = 0;
        MU32(0x10) = 0;
        MU32(0x24) = 0;
        MU32(0x20) = (u32)(m + 0x5c);
        MU32(0x64) = 0;
        MU32(0x60) = 0;
        MU32(0x5c) = 0;
        MU32(0x68) = 0x49000000;
        MU32(0x6c) = 0;
        MU32(0x74) = 0;
        MU32(0x70) = 0;
        MU32(0x7c) = (u32)(m + 0xa0);
        MU32(0xa4) = 0;
        MU32(0xa0) = 0;
        MU16(0xac) = 0;
        MU16(0xaa) = 0;
        MU16(0xa8) = 0;
        MU16(0xb0) = 0x300;
        MU16(0xb0) = MU16(0xb0) | (u16)(crt_rand() & 0x1c00);
        MU8(0xce) = 0xff;
        MU8(0xcd) = 0xff;
        MU8(0xcc) = 0xff;
        MU8(0xcf) = 0xff;
        MF(0xd4) = 255.0f;
        MU32(0xd8) = *(u32*)(p + 4);
        MF(0xdc) = (f32)((double)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 256.0f)) + 0.625) * MF(0xd8);
        MF(0xe0) = MF(0xdc) * 2.0f - MF(0xdc);
        MF(0xc4) = MF(0xdc) + 9.999999747378752e-05f;
        MU32(0xc0) = MU32(0xc4);
        MU16(0xb2) = RE_GLOBAL(0x00704190, u16);
        hal_ClearObjectViewFlags((HalObject*)(m + 0x5c));
        MF(0) = -100.0f;
        MF(4) = -100.0f;
        MF(8) = -100.0f;
        MF(0xd0) = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 160.0f));
        MF(0xc) = MF(0xd0) * 16.0f;
        MF(0xd4) = 255.0f - MF(0xd0) * 255.0f * 2.0f;
        MU16(0xf4) = *(u16*)(p + 8);
        MU16(0xf6) = Obj_MakeRef(0xffff, *(u16*)(p + 8));
        if (MU16(0xf6) == 0xffff) {
            Obj_Delete(obj->id);
            return 1;
        }
        MU32(0xe4) = *(u32*)p;
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        Sfx_RandomSurfacePointLocal(MU16(0xf4), (f32*)(m + 0xe8), MF(0xe4));
        return 1;
    }
    case 2:
        if (MU16(0xf6) != 0xffff) List_Free(MU16(0xf6));
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        if (Ref_GetId(MU16(0xf6)) == 0xffff) {
            Obj_Delete(obj->id);
            return 1;
        }
        MF(0xd0) = MF(0xd0) + dt;
        MF(0xc) = MF(0xd0) * 16.0f;
        MF(0xd4) = 255.0f - MF(0xd0) * 255.0f * 2.0f;
        MF(0xdc) = MF(0xe0) * dt * 2.0f + MF(0xdc);
        MU32(0xc4) = MU32(0xd8);
        MU32(0xc0) = MU32(0xc4);
        if (MF(0xd0) > 0.5f) {
            MF(0xd4) = 255.0f;
            MF(0xd0) = 0.0f;
            MF(0xc) = 0.0f;
            Sfx_RandomSurfacePointLocal(MU16(0xf4), (f32*)(m + 0xe8), MF(0xe4));
            MF(0xdc) = (f32)(crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 256.0f)) + 0.625) * MF(0xd8);
            MF(0xe0) = MF(0xdc) * 2.0f - MF(0xdc);
            MU32(0xc4) = MU32(0xdc);
            MU32(0xc0) = MU32(0xc4);
        } else {
            MU8(0xcf) = (u8)(s32)MF(0xd4);
        }
        HalMatrix fm;
        Frame_ToMatrix(&fm, Obj_GetFrame(MU16(0xf4)), 1.0f);
        hal_MtxTransformPoint(&fm, (HalVec3*)(m + 0xe8), (HalVec3*)m);
        return 1;
    }
    case 4: {
        u8** args = (u8**)data;
        hal_MtxSetTranslation((HalMatrix*)(m + 0x2c), MF(0), MF(4), MF(8));
        s32 n = (s32)MF(0xc);
        s32 a = n < 0 ? -n : n;
        s32 i = (a & 7);
        if (n < 0) i = -i;
        MU16(0xb2) = RE_ARRAY(0x00704190, u16)[i];
        if (hal_SphereInView(args[0], NULL, (HalVec3*)m, 1.0f, NULL) & 0xff) {
            u8* head = *(u8**)args[0];
            MU32(0x10) = (u32)head;
            if (MU32(0x10)) *(void**)(head + 4) = m + 0x10;
            *(void**)args[0] = m + 0x10;
            MU32(0x14) = 0;
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00484534, Sfx_WreckSmokeHandler);

// 0048505f: billboard sprite that grows (1 - cos easing) while moving towards the camera and fades out. Creation params
// {HalVec3* pos, f32 base, f32 end, f32 rate, f32 a, f32 b, f32 c, f32 pull, f32 life}. Mem: +0 draw node, +8 view
// position, +0x12 sprite, +0x20/0x24 clamped size, +0x2f alpha, +0x30 world position, +0x3c base size, +0x58/0x5c size,
// +0x60 age, +0x64 life.
s32 __cdecl Sfx_SpriteHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8* p = (u8*)data;
        MU16(0xc) = 0;
        MU16(0xa) = 0;
        MU16(0x8) = 0;
        MU16(0x2a) = 0;
        MU16(0x28) = 0;
        MU16(0x10) = 0x301;
        MU8(0x2c) = 0xff;
        MU8(0x2d) = 0xff;
        MU8(0x2e) = 0xff;
        MU8(0x2f) = 0xff;
        MU32(0x1c) = 0;
        MU32(0x3c) = *(u32*)(p + 4);
        MU32(0x44) = *(u32*)(p + 0x10);
        MU16(0x12) = g_ParticleSprites[0x20 / 2];
        MU32(0x20) = 0x3a83126f;
        MU32(0x24) = 0x3a83126f;
        *(HalVec3*)(m + 0x30) = **(HalVec3**)p;
        MU32(0x60) = 0;
        MU32(0x40) = *(u32*)(p + 0xc);
        MU32(0x58) = 0x3f800000;
        MU32(0x5c) = 0x3f800000;
        MF(0x54) = *(f32*)(p + 8) - *(f32*)(p + 4);
        MU32(0x50) = *(u32*)(p + 0x1c);
        MU32(0x48) = *(u32*)(p + 0x14);
        MU32(0x4c) = *(u32*)(p + 0x18);
        MU32(0x64) = *(u32*)(p + 0x20);
        if (MF(0x64) == 0.0f) MU32(0x64) = 0x3d088889;
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 3: {
        f32 dt = *(f32*)data;
        MF(0x60) = MF(0x40) * dt + MF(0x60);
        if (!(MF(0x60) < 1.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        double base = (double)MF(0x3c);
        MF(0x58) = (f32)((1.0 - crt_cos((double)(MF(0x60) * 3.1415927410125732f / 2.0f))) * MF(0x54) * (MF(0x44) * 3.0f) *
                             MF(0x48) +
                         base);
        MF(0x5c) = (f32)((1.0 - crt_cos((double)(MF(0x60) * 3.1415927410125732f / 2.0f))) * MF(0x54) * (MF(0x44) / 4.0f) *
                             MF(0x4c) +
                         base);
        MU32(0x20) = MU32(0x58);
        if (MF(0x20) < 0.0010000000474974513f) MF(0x20) = 0.0010000000474974513f;
        MU32(0x24) = MU32(0x5c);
        if (MF(0x24) < 0.0010000000474974513f) MF(0x24) = 0.0010000000474974513f;
        if (MF(0x60) > MF(0x64)) MU8(0x2f) = (u8)(s32)((1.0f - MF(0x60)) * (1.0f / MF(0x64)) * 255.0f);
        if (MF(0x50) > 0.0f) {
            HalMatrix* cam = &Viewport_ActiveCamera(0)->view;
            f32 dx = cam->t.x - MF(0x30);
            f32 dy = cam->t.y - MF(0x34);
            f32 dz = cam->t.z - MF(0x38);
            MF(0x30) = dx * MF(0x50) * dt + MF(0x30);
            MF(0x34) = dy * MF(0x50) * dt + MF(0x34);
            MF(0x38) = dz * MF(0x50) * dt + MF(0x38);
        }
        return 1;
    }
    case 4: {
        u8* view = (u8*)data;
        f32 r = (MF(0x58) > MF(0x5c)) ? MF(0x58) : MF(0x5c);
        if (hal_SphereInView(*(void**)view, NULL, (HalVec3*)(m + 0x30), r, NULL) & 0xff) {
            MU16(0x8) = (u16)(s32)((MF(0x30) - *(f32*)(view + 0x18)) * 256.0f);
            MU16(0xa) = (u16)(s32)((MF(0x34) - *(f32*)(view + 0x1c)) * 256.0f);
            MU16(0xc) = (u16)(s32)((MF(0x38) - *(f32*)(view + 0x20)) * 256.0f);
            Sfx_QueueDraw(m, view);
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0048505F, Sfx_SpriteHandler);

// 00486107: wake / surface spray: two copies of the creator's frame (left and right edge of the wake) carrying a "wake"
// model each, spread sideways, rotated by (a, c) degrees, tinted and fading while growing. Params: SfxWakeParams of
// sfx_jens.c. Mem (0x80 small mem + extension): +0 / +0x30 frames, +0x60/+0x6c saved axes, +0x78/+0x7c model instances,
// +0x80 scale xyz of the left, +0x8c growth, +0x98 tint rgba, +0x9c model radius, +0xa0 inverse life, +0xa4 age.
s32 __cdecl Sfx_WakeHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8** p = (u8**)data;
        f32* pf = (f32*)data;
        if (obj->flags & 1) Assert_Fail((char*)RE_ADDR(0x005FB14C), (char*)RE_ADDR(0x005FB11C), 0x85d);
        *(ModelInst**)(m + 0x78) = Model_CloneSingleInst((char*)RE_ADDR(0x005FB17C));
        if (!*(void**)(m + 0x78)) Assert_Fail((char*)RE_ADDR(0x005FB1B4), (char*)RE_ADDR(0x005FB184), 0x860);
        Model_SetDrawFlags(*(ModelInst**)(m + 0x78), NULL, 0x9010000, 0);
        *(ModelInst**)(m + 0x7c) = Model_CloneSingleInst((char*)RE_ADDR(0x005FB1C8));
        if (!*(void**)(m + 0x7c)) Assert_Fail((char*)RE_ADDR(0x005FB200), (char*)RE_ADDR(0x005FB1D0), 0x864);
        Model_SetDrawFlags(*(ModelInst**)(m + 0x7c), NULL, 0x9010000, 0);
        __builtin_memcpy(m, p[0], 0x30);
        HalVec3 right;
        hal_VecCross(&right, (HalVec3*)(m + 0x18), (HalVec3*)(m + 0xc));
        f32 off = ((f32)(crt_rand() & 0x7f) - 64.0f) / (64.0f / pf[4]);
        HalVec3 at = {right.x * off + MF(0), right.y * off + MF(4), right.z * off + MF(8)};
        Sfx_AttachEmitterToNode(*(u16*)((u8*)p + 0x2c), &at, (f32*)p[1], pf[9], pf[10], (u32*)p[3]);
        *(HalVec3*)(m + 0x60) = *(HalVec3*)(m + 0xc);
        *(HalVec3*)(m + 0x6c) = *(HalVec3*)(m + 0x18);
        MF(0) = MF(0) - right.x * pf[4];
        MF(4) = MF(4) - right.y * pf[4];
        MF(8) = MF(8) - right.z * pf[4];
        HalQuat q, q1, q2;
        hal_QuatFromUnitAxisAngle(&q, &right, 5.0f);
        hal_QuatFromUnitAxisAngle(&q1, (HalVec3*)(m + 0xc), pf[7]);
        hal_QuatMul(&q, &q1, &q2);
        q1 = q2;
        hal_QuatFromUnitAxisAngle(&q2, (HalVec3*)(m + 0x18), pf[6]);
        hal_QuatMul(&q1, &q2, &q);
        hal_QuatRotateVector(&q, (HalVec3*)(m + 0xc), (HalVec3*)(m + 0xc));
        hal_QuatRotateVector(&q, (HalVec3*)(m + 0x18), (HalVec3*)(m + 0x18));
        __builtin_memcpy(m + 0x30, p[0], 0x30);
        MF(0x30) = right.x * pf[4] + MF(0x30);
        MF(0x34) = right.y * pf[4] + MF(0x34);
        MF(0x38) = right.z * pf[4] + MF(0x38);
        hal_QuatFromUnitAxisAngle(&q, &right, 5.0f);
        hal_QuatFromUnitAxisAngle(&q1, (HalVec3*)(m + 0x3c), -pf[7]);
        hal_QuatMul(&q, &q1, &q2);
        q1 = q2;
        hal_QuatFromUnitAxisAngle(&q2, (HalVec3*)(m + 0x48), -pf[6]);
        hal_QuatMul(&q1, &q2, &q);
        hal_QuatRotateVector(&q, (HalVec3*)(m + 0x3c), (HalVec3*)(m + 0x3c));
        hal_QuatRotateVector(&q, (HalVec3*)(m + 0x48), (HalVec3*)(m + 0x48));
        u8* col = p[2];
        MU8(0x98) = col[0];
        MU8(0x99) = col[1];
        MU8(0x9a) = col[2];
        MU8(0x9b) = 0xff;
        Model_TintInst(*(ModelInst**)(m + 0x78), m + 0x98);
        Model_TintInst(*(ModelInst**)(m + 0x7c), m + 0x98);
        MU32(0x9c) = *(u32*)(*(u8**)*(void**)(m + 0x78) + 0x44);
        MF(0x80) = 0.2f;
        MF(0x84) = 0.2f;
        MF(0x88) = 0.20000000298023224f * pf[5];
        MF(0x8c) = 0.2f;
        MF(0x90) = 0.2f;
        MF(0x94) = 0.4000000059604645f * pf[5];
        MU32(0xa4) = 0;
        MU32(0xa0) = ((u32*)p)[8];
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 2:
        Model_FreeInst(*(ModelInst**)(m + 0x78));
        Model_FreeInst(*(ModelInst**)(m + 0x7c));
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        MF(0xa4) = dt * MF(0xa0) + MF(0xa4);
        if (!(MF(0xa4) < 1.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        MU8(0x9b) = (u8)(s32)(255.0f - 255.0f * MF(0xa4));
        Model_TintInst(*(ModelInst**)(m + 0x78), m + 0x98);
        Model_TintInst(*(ModelInst**)(m + 0x7c), m + 0x98);
        MF(0x80) = MF(0x8c) * dt * MF(0xa0) + MF(0x80);
        MF(0x84) = MF(0x90) * dt * MF(0xa0) + MF(0x84);
        MF(0x88) = MF(0x94) * dt * MF(0xa0) + MF(0x88);
        MF(4) = 0.20000000298023224f * dt + MF(4);
        MF(0x34) = 0.20000000298023224f * dt + MF(0x34);
        return 1;
    }
    case 4: {
        void** args = (void**)data;
        Frame_ToMatrixScaled((HalMatrix*)(*(u8**)(m + 0x78) + 0x28), (ObjFrame*)m, (HalVec3*)(m + 0x80));
        Model_Draw(args[0], *(ModelInst**)(m + 0x78), (ObjFrame*)m, MF(0x9c));
        Frame_ToMatrixScaled((HalMatrix*)(*(u8**)(m + 0x7c) + 0x28), (ObjFrame*)(m + 0x30), (HalVec3*)(m + 0x80));
        Model_Draw(args[0], *(ModelInst**)(m + 0x7c), (ObjFrame*)(m + 0x30), MF(0x9c));
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00486107, Sfx_WakeHandler);

// 0047fa1b: expanding shockwave: a cloned model (name per type, table 0x5fa808) scaled by an ease-out sine, spinning,
// fading and, for types 2 and 3, stepping through material frames. Params {SfxFrame* frame, u8* colour, u32 type,
// f32 startScale, f32 endScale, f32 life}. Mem: +0 model, +4 frame copy (0x30), +0x34 tint, +0x38 type/flags, +0x3c start,
// +0x40 growth, +0x44 life left, +0x48 1/life, +0x4c spin speed, +0x50 spin angle.
s32 __cdecl Sfx_ShockwaveHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        f32* pf = (f32*)data;
        __builtin_memcpy(m + 4, *(void**)data, 0x30);
        obj->frame = m + 4;
        MU32(0x38) = ((u32*)data)[2];
        *(ModelInst**)m = Model_CloneSingleInst(((char**)RE_ADDR(0x005FA808))[MU32(0x38) & 0xff]);
        u8* inst = *(u8**)m;
        *(u32*)(inst + 0x64) = (*(u32*)(inst + 0x64) & 0xf03fffff) | 0x9000000;
        MF(0x3c) = 1.0f * pf[3];
        MF(0x40) = pf[4] - pf[3];
        MF(0x44) = 1.0f;
        MU32(0x4c) = 0x44200000;
        MU32(0x50) = 0;
        MF(0x48) = 1.0f / pf[5];
        if (((u32*)data)[1] == 0) {
            MU8(0x34) = 0xff;
            MU8(0x35) = 0xff;
            MU8(0x36) = 0xff;
        } else {
            MU32(0x34) = **(u32**)((u32*)data + 1);
        }
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 2:
        Model_FreeInst(*(ModelInst**)m);
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        MF(0x44) = MF(0x44) - dt * MF(0x48);
        if (!(MF(0x44) > 0.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        MF(0x50) = MF(0x4c) * dt + MF(0x50);
        return 1;
    }
    case 4: {
        void** args = (void**)data;
        u8* inst = *(u8**)m;
        MU8(0x37) = (u8)(s32)(255.0f * MF(0x44));
        Model_TintInst((ModelInst*)inst, m + 0x34);
        if ((MU32(0x38) & 0xff) == 2)
            Model_RemapMaterial(inst + 0x58, 0xffff, RE_ARRAY(0x00704120, u16)[(s32)((1.0f - MF(0x44)) * 20.0f)]);
        else if ((MU32(0x38) & 0xff) == 3)
            Model_RemapMaterial(inst + 0x58, 0xffff, RE_ARRAY(0x007040C0, u16)[(s32)((1.0f - MF(0x44)) * 6.0f)]);
        f32 s;
        if (!(MU32(0x38) & 0x8000)) {
            s = (f32)(crt_sin((double)((1.0f - MF(0x44)) * 3.1415927410125732f / 2.0f)) * MF(0x40) + (double)MF(0x3c));
        } else if (MF(0x44) > 0.5f) {
            s = (f32)(crt_sin((double)((1.0f - MF(0x44)) * 3.1415927410125732f)) * MF(0x40) + (double)MF(0x3c));
        } else {
            s = (f32)(crt_sin((double)((1.0f - MF(0x44)) * 3.1415927410125732f)) * (double)(MF(0x3c) + MF(0x40)));
        }
        HalVec3 scale = {MF(0x28) * s, MF(0x2c) * s, MF(0x30) * s};
        Frame_ToMatrixScaled((HalMatrix*)(inst + 0x28), (ObjFrame*)(m + 4), &scale);
        HalMatrix rot;
        hal_MtxSetRotY(&rot, MF(0x50));
        hal_MtxMul((HalMatrix*)(inst + 0x28), &rot, (HalMatrix*)(inst + 0x28));
        Model_Draw(args[0], (ModelInst*)inst, (ObjFrame*)(m + 4), s * 2.0f);
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0047FA1B, Sfx_ShockwaveHandler);

// 0047f169: debris chunk: a tumbling "debris1" model (or, for negative scale / one in four, only a smoke trail) that
// bounces on the ground, drags and dies after its lifetime. Params {HalVec3* pos, HalVec3* vel, f32 smokeA, f32 smokeB,
// f32 scale}. Mem: +0 frame (0x24), +0x24 velocity, +0x30 model, +0x34 spin axis, +0x40 spin speed, +0x44 age, +0x48
// bounce factor, +0x4c gravity, +0x50 drag, +0x54 life left, +0x58 model scale, +0x5c smoke emitter.
s32 __cdecl Sfx_DebrisHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8** p = (u8**)data;
        f32* pf = (f32*)data;
        *(HalVec3*)m = *(HalVec3*)p[0];
        *(HalVec3*)(m + 0x24) = *(HalVec3*)p[1];
        *(HalVec3*)(m + 0xc) = *(HalVec3*)(m + 0x24);
        MF(0x14) = 0.0f;
        if (MF(0xc) == 0.0f && MF(0x14) == 0.0f) {
            MF(0xc) = 0.0f;
            MF(0x10) = 0.0f;
            MF(0x14) = 1.0f;
            MF(0x40) = 360.0f;
        } else {
            MF(0x40) = hal_VecNormalize((HalVec3*)(m + 0xc)) * 360.0f;
        }
        MF(0x18) = 0.0f;
        MF(0x20) = 0.0f;
        MF(0x1c) = 1.0f;
        obj->frame = m;
        MF(0x34) = -MF(0x2c);
        MF(0x38) = 0.0f;
        MU32(0x3c) = MU32(0x24);
        if (MF(0x34) == 0.0f && MF(0x3c) == 0.0f) MF(0x34) = 1.0f;
        hal_VecNormalize((HalVec3*)(m + 0x34));
        MF(0x4c) = 4.0f;
        MF(0x50) = 0.0f;
        MF(0x48) = 0.5f;
        MF(0x54) = 2.0f;
        MF(0x44) = 0.0f;
        MF(0x58) = 0.05000000074505806f * pf[4];
        if (MF(0x58) < 0.0f || (crt_rand() & 3) == 0) {
            if (MF(0x58) < 0.0f) pf[4] = -pf[4];
            MF(0x4c) = 0.0f;
            MF(0x50) = 0.800000011920929f;
            MU32(0x30) = 0;
            MF(0x54) = MF(0x54) / 2.0f;
        } else {
            *(ModelInst**)(m + 0x30) = Model_CreateInst((char*)RE_ADDR(0x005FACF8));
        }
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        f32 a = MU32(0x30) == 0 ? -pf[2] : pf[2];
        MU16(0x5c) = Craft_SpawnSmoke(obj->id, obj->frame, a, pf[3], pf[4]);
        return 1;
    }
    case 2:
        if (MU32(0x30)) Model_FreeInst(*(ModelInst**)(m + 0x30));
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        if (!(MF(0x54) < 0.0f)) {
            MF(0x54) = MF(0x54) - dt;
            if (MF(0x54) < 0.0f) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        MF(0x44) = MF(0x44) + dt;
        f32 hit[10];
        f32 h = World_GetHeight(MF(0), MF(8), g_HeightCache, hit);
        if (h < MF(4)) {
            if (World_GetSurfaceType(MF(0), MF(8), NULL) == 1) {
                Sfx_SpawnGroundImpact((HalVec3*)m, (HalVec3*)(m + 0xc), 0xffff);
                MF(0x54) = 0.0f;
                return 1;
            }
            HalVec3 n;
            f32 len = hal_VecNormalizeTo(&n, (HalVec3*)(m + 0x24));
            f32 dot = (n.x * hit[3] + n.y * hit[4] + n.z * hit[5]) * 2.0f;
            if (dot > 0.0f) {
                if (MF(0x44) < 0.25f && MF(0x24) * MF(0x24) + MF(0x2c) * MF(0x2c) < 0.04000000283122063f) {
                    len = 0.0f;
                    MF(0x44) = 0.0f;
                }
                len = len * MF(0x48);
                if (len < 0.009999999776482582f) {
                    MF(0x2c) = 0.0f;
                    MF(0x28) = 0.0f;
                    MF(0x24) = 0.0f;
                } else {
                    if (MF(0x54) < 0.0f) {
                        MF(0x54) = MF(0x54) + 1.0f;
                        if (!(MF(0x54) < 0.0f)) {
                            MF(0x54) = 0.0f;
                            return 1;
                        }
                    }
                    MF(0x24) = (n.x - dot * hit[3]) * len;
                    MF(0x28) = (n.y - dot * hit[4]) * len;
                    MF(0x2c) = (n.z - dot * hit[5]) * len;
                }
            }
        }
        MF(0) = MF(0x24) * dt + MF(0);
        MF(4) = MF(0x28) * dt + MF(4);
        MF(8) = MF(0x2c) * dt + MF(8);
        MF(0x28) = MF(0x4c) * dt + MF(0x28);
        MF(0x24) = MF(0x24) - MF(0x24) * MF(0x50) * dt;
        MF(0x28) = MF(0x28) - MF(0x28) * MF(0x50) * dt;
        MF(0x2c) = MF(0x2c) - MF(0x2c) * MF(0x50) * dt;
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, (HalVec3*)(m + 0x34), MF(0x40) * dt);
        HalVec3 tmp = *(HalVec3*)(m + 0xc);
        hal_QuatRotateVector(&q, &tmp, (HalVec3*)(m + 0xc));
        tmp = *(HalVec3*)(m + 0x18);
        hal_QuatRotateVector(&q, &tmp, (HalVec3*)(m + 0x18));
        Frame_Orthonormalize((ObjFrame*)m);
        return 1;
    }
    case 4: {
        void** args = (void**)data;
        if (MU32(0x30)) {
            Frame_ToMatrix((HalMatrix*)(*(u8**)(m + 0x30) + 0x28), (ObjFrame*)m, MF(0x58));
            Model_Draw(args[0], *(ModelInst**)(m + 0x30), (ObjFrame*)m, 1.0f);
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0047F169, Sfx_DebrisHandler);

// 00486d5d: detached model part (a node cut from its parent model) that flies off, bounces on the ground and spins.
// Created by SfxObj_Detach. Params: +0 u16 owner object id, +4 node name, +8 velocity, +0x14 gravity, +0x18 life,
// +0x1c drag factor, +0x20 offset, +0x2c spin speed. Mem: +0 owner reference, +4 node, +8 frame (0x24), +0x2c velocity,
// +0x38 gravity, +0x3c bounce factor, +0x40 life left (negative = endless), +0x44 world matrix of the node,
// +0x74 node offset, +0x80 spin axis, +0x8c spin speed, +0x90 age.
// Messages: 1 create, 2 destroy, 3 update, 14 draw-list registration (data = DrawMsgArgs). The node is unlinked from its
// parent's child list on creation and re-linked into the camera's draw list each frame it is visible.
s32 __cdecl SfxObj_DetachHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8* p = (u8*)data;
        if (obj->flags & 1) Assert_Fail((char*)RE_ADDR(0x005FB288), (char*)RE_ADDR(0x005FB258), 0x62);
        GameObj* owner = Obj_Get(*(u16*)p);
        *(void**)(m + 4) = Model_FindNode(*(void**)((u8*)owner + 0xc), *(char**)(p + 4), NULL);
        MU16(0) = Obj_MakeRef(obj->id, *(u16*)p);
        SfxObj_GetWorldMatrix(*(void**)(m + 4), (HalMatrix*)(m + 0x44));
        *(HalVec3*)(m + 0x74) = *(HalVec3*)(p + 0x20);
        MU32(8) = MU32(0x68);
        MU32(0xc) = MU32(0x6c);
        MU32(0x10) = MU32(0x70);
        MF(0x68) = -MF(0x74);
        MF(0x6c) = -MF(0x78);
        MF(0x70) = -MF(0x7c);
        *(HalVec3*)(m + 0x2c) = *(HalVec3*)(p + 8);
        MF(0x18) = 0.0f;
        MF(0x14) = 0.0f;
        MF(0x1c) = 1.0f;
        MF(0x28) = 0.0f;
        MF(0x20) = 0.0f;
        MF(0x24) = 1.0f;
        MF(0x80) = -MF(0x34);
        MF(0x84) = 0.0f;
        MU32(0x88) = MU32(0x2c);
        if (MF(0x80) == 0.0f && MF(0x88) == 0.0f) MF(0x80) = 1.0f;
        hal_VecNormalize((HalVec3*)(m + 0x80));
        MU32(0x8c) = *(u32*)(p + 0x2c);
        MU32(0x38) = *(u32*)(p + 0x14);
        MU32(0x40) = *(u32*)(p + 0x18);
        MU32(0x3c) = *(u32*)(p + 0x1c);
        MF(0x90) = 0.0f;
        // Unlink the node from its parent: node {next, prev, parent, firstChild at parent+0xc}.
        u32* node = *(u32**)(m + 4);
        if (node[1] == 0) {
            if (node[0]) {
                ((u32*)node[0])[1] = 0;
                ((u32*)node[2])[3] = node[0];
            } else {
                ((u32*)node[2])[3] = 0;
            }
        } else {
            ((u32*)node[1])[0] = node[0];
            if (((u32*)node[1])[0]) ((u32*)node[0])[1] = node[1];
        }
        node[2] = 0;
        node[1] = 0;
        node[0] = 0;
        obj->frame = m + 8;
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        msg_SendToList(obj->id, 0xe, NULL);
        return 1;
    }
    case 2:
        List_Free(MU16(0));
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        u16 ref = Ref_GetId(MU16(0));
        if (ref == 0xffff) {
            Obj_Delete(obj->id);
            return 1;
        }
        if (!obj->frame) return 1;
        if (!(MF(0x40) < 0.0f)) {
            MF(0x40) = MF(0x40) - dt;
            if (MF(0x40) < 0.0f) {
                ref = Ref_GetId(MU16(0));
                if (ref != 0xffff) {
                    struct {
                        u16 id;
                        u16 pad;
                        f32 pos[3];
                    } q;
                    q.id = obj->id;
                    q.pos[0] = MF(8) + MF(0x74);
                    q.pos[1] = MF(0xc) + MF(0x78);
                    q.pos[2] = MF(0x10) + MF(0x7c);
                    msg_SendToList(ref, 0xf, &q);
                    if (q.id == 0xffff) obj->frame = NULL;
                }
                if (obj->frame) Obj_Delete(obj->id);
                return 1;
            }
        }
        MF(0x90) = MF(0x90) + dt;
        f32 hit[10];
        f32 h = World_GetHeight(MF(8) + MF(0x74), MF(0x10) + MF(0x7c), g_HeightCache, hit);
        if (MF(0xc) + MF(0x78) + 0.0f > h) {
            HalVec3 n;
            f32 len = hal_VecNormalizeTo(&n, (HalVec3*)(m + 0x2c));
            f32 dot = (n.x * hit[3] + n.y * hit[4] + n.z * hit[5]) * 2.0f;
            if (dot > 0.0f) {
                if (MF(0x90) < 0.25f && MF(0x2c) * MF(0x2c) + MF(0x34) * MF(0x34) < 0.04000000283122063f) {
                    len = 0.0f;
                    MF(0x90) = 0.0f;
                }
                len = len * MF(0x3c);
                if (len < 0.009999999776482582f) {
                    MF(0x34) = 0.0f;
                    MF(0x30) = 0.0f;
                    MF(0x2c) = 0.0f;
                    MF(0x8c) = 0.0f;
                } else {
                    if (MF(0x40) < 0.0f) {
                        MF(0x40) = MF(0x40) + 1.0f;
                        if (!(MF(0x40) < 0.0f)) {
                            MF(0x40) = 0.0f;
                            return 1;
                        }
                    }
                    MF(0x2c) = (n.x - dot * hit[3]) * len;
                    MF(0x30) = (n.y - dot * hit[4]) * len;
                    MF(0x34) = (n.z - dot * hit[5]) * len;
                    MF(0x80) = -MF(0x34);
                    MF(0x84) = 0.0f;
                    MU32(0x88) = MU32(0x2c);
                    if (MF(0x80) == 0.0f && MF(0x88) == 0.0f) MF(0x80) = 1.0f;
                    hal_VecNormalize((HalVec3*)(m + 0x80));
                    MF(0x8c) = MF(0x8c) * MF(0x3c);
                }
            }
        }
        MF(8) = MF(0x2c) * dt + MF(8);
        MF(0xc) = MF(0x30) * dt + MF(0xc);
        MF(0x10) = MF(0x34) * dt + MF(0x10);
        MF(0x30) = MF(0x38) * dt + MF(0x30);
        HalQuat qt;
        hal_QuatFromUnitAxisAngle(&qt, (HalVec3*)(m + 0x80), MF(0x8c) * dt);
        HalVec3 tmp = *(HalVec3*)(m + 0x14);
        hal_QuatRotateVector(&qt, &tmp, (HalVec3*)(m + 0x14));
        tmp = *(HalVec3*)(m + 0x20);
        hal_QuatRotateVector(&qt, &tmp, (HalVec3*)(m + 0x20));
        Frame_Orthonormalize((ObjFrame*)(m + 8));
        return 1;
    }
    case 14: {
        void** args = (void**)data;
        u32* node = *(u32**)(m + 4);
        HalMatrix mat;
        Frame_ToMatrix(&mat, (ObjFrame*)(m + 8), 1.0f);
        hal_MtxAddTranslation(&mat, MF(0x74), MF(0x78), MF(0x7c));
        hal_MtxMul(&mat, (HalMatrix*)(m + 0x44), (HalMatrix*)(node + 7));
        if (args) {
            HalVec3 pt = {MF(8) + MF(0x74), MF(0xc) + MF(0x78), MF(0x10) + MF(0x7c)};
            if (hal_SphereInView(args[0], NULL, &pt, 5.0f, NULL) & 0xff) {
                u32* head = (u32*)args[0];
                node[0] = head[0];
                if (node[0]) ((u32*)node[0])[1] = (u32)node;
                head[0] = (u32)node;
            }
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x00486D5D, SfxObj_DetachHandler);

// 004826c4: water spray. Type byte at +0x68: 0 = spray column that follows its owner and sits on the ground, 1 = growing
// water ring, 2 = jumping splash (spawns a flash at the apex), 3 = like 2 but with a caller supplied tint.
// Params: +0 HalVec3* size, +4 HalVec3* position (types 1-3), +8 u32* tint (type 3), +0xc f32 growth speed,
// +0x10 f32 rate, +0x18 f32 arc speed, +0x1c u16 owner, +0x1e u8 type.
// Mem: +0 frame copy (0x30), +0x30 model, +0x34 size, +0x40 tint rgba, +0x44 model scale, +0x48 progress,
// +0x4c/+0x50 wobble phases (type 0) or arc speed/angle, +0x54 arc base, +0x58 height scale, +0x5c growth, +0x60 rate,
// +0x64 owner object, +0x66 owner reference, +0x68 type, +0x69 flag.
s32 __cdecl Sfx_WaterSprayHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8* p = (u8*)data;
        MU16(0x64) = *(u16*)(p + 0x1c);
        *(HalVec3*)(m + 0x34) = **(HalVec3**)p;
        f32 big = MF(0x34) > MF(0x38) ? MF(0x34) : MF(0x38);
        if (!(MF(0x3c) > big)) {
        } else {
            big = MF(0x3c);
        }
        MU8(0x68) = p[0x1e];
        u8 type = MU8(0x68);
        if (type == 0) {
            *(ModelInst**)(m + 0x30) = Model_CreateInst((char*)RE_ADDR(0x005FB028));
            if (!MU32(0x30)) Assert_Fail((char*)RE_ADDR(0x005FB064), (char*)RE_ADDR(0x005FB034), 0xe0);
            Model_SetDrawFlags(*(ModelInst**)(m + 0x30), NULL, 0x9010000, 0);
            memcpy(m, Obj_GetFrame(MU16(0x64)), 0x30);
            MF(4) = World_GetHeight(MF(0), MF(8), g_HeightCache, NULL);
            MF(0x2c) = 0.0f;
            MF(0x28) = 0.0f;
            MF(0x24) = 0.0f;
            MU16(0x66) = Obj_MakeRef(0xffff, MU16(0x64));
            if (MU16(0x66) == 0xffff) {
                Obj_Delete(obj->id);
                return 1;
            }
            MF(0x44) = *(f32*)(**(u8***)(m + 0x30) + 0x44) * big;
            MF(0x50) = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f));
            MU32(0x54) = MU32(0x38);
            MF(0x4c) = (f32)crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f));
            MU8(0x69) = 1;
            MF(0x58) = 1.0f;
        } else if (type >= 1 && type <= 3) {
            *(ModelInst**)(m + 0x30) = Model_CloneSingleInst((char*)RE_ADDR(0x005FB080));
            if (!MU32(0x30)) Assert_Fail((char*)RE_ADDR(0x005FB0BC), (char*)RE_ADDR(0x005FB08C), 0xf8);
            Model_SetDrawFlags(*(ModelInst**)(m + 0x30), NULL, 0x9010000, 0);
            *(HalVec3*)m = **(HalVec3**)(p + 4);
            MF(0xc) = 0.0f;
            MF(0x10) = 0.0f;
            MF(0x14) = 1.0f;
            MF(0x18) = 0.0f;
            MF(0x1c) = 1.0f;
            MF(0x20) = 0.0f;
            MF(0x2c) = 0.0f;
            MF(0x28) = 0.0f;
            MF(0x24) = 0.0f;
            MU32(0x5c) = *(u32*)(p + 0xc);
            MU32(0x60) = *(u32*)(p + 0x10);
            MF(0x48) = 0.0f;
            if (type == 3) {
                MU32(0x40) = **(u32**)(p + 8);
            } else {
                MU8(0x40) = 0xff;
                MU8(0x41) = 0xff;
                MU8(0x42) = 0xff;
                MU8(0x43) = 0xff;
            }
            Model_TintInst(*(ModelInst**)(m + 0x30), m + 0x40);
            MU16(0x66) = 0xffff;
            MF(0x44) = *(f32*)(**(u8***)(m + 0x30) + 0x44) * big;
            if (type == 2 || type == 3) {
                MU32(0x4c) = *(u32*)(p + 0x18);
                MF(0x50) = Math_Asin(MF(0x38) / MF(0x4c));
                MF(0x54) = 3.1415927410125732f - MF(0x50);
                MU8(0x69) = 0;
                MF(0x58) = MF(0x34) + MF(0x5c);
            }
        }
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        return 1;
    }
    case 2: {
        if (MU16(0x66) != 0xffff) List_Free(MU16(0x66));
        if (MU32(0x30) && MU8(0x68) <= 3) Model_FreeInst(*(ModelInst**)(m + 0x30));
        return 1;
    }
    case 3: {
        f32 dt = *(f32*)data;
        u8 type = MU8(0x68);
        if (type == 0) {
            u16 ref = Ref_GetId(MU16(0x66));
            if (ref == 0xffff) {
                Obj_Delete(obj->id);
                return 1;
            }
            memcpy(m, Obj_GetFrame(MU16(0x64)), 0x30);
            MF(0xc) = 0.0f;
            MF(0x10) = 0.0f;
            MF(0x14) = 1.0f;
            MF(0x18) = 0.0f;
            MF(0x1c) = 1.0f;
            MF(0x20) = 0.0f;
            MF(4) = World_GetHeight(MF(0), MF(8), g_HeightCache, NULL);
            MU8(0x69) = World_GetSurfaceType(MF(0), MF(8), g_HeightCache) != 0;
            if (!MU8(0x69)) {
                MF(0x58) = MF(0x58) - dt * 2.0f;
                if (!(MF(0x58) > 0.0f)) MF(0x58) = 0.0f;
            } else {
                MF(0x58) = MF(0x58) + dt;
                if (!(MF(0x58) <= 1.0f)) MF(0x58) = 1.0f;
            }
            MF(0x50) = MF(0x50) + dt;
            if (!(MF(0x50) < 1.0f)) MF(0x50) = MF(0x50) - 1.0f;
            MF(0x4c) = dt * 1.600000023841858f + MF(0x4c);
            if (!(MF(0x4c) < 1.0f)) MF(0x4c) = MF(0x4c) - 1.0f;
            double base = (double)MF(0x54);
            double a = (crt_sin((double)(MF(0x50) * 3.1415927410125732f * 2.0f)) + 1.0) / 2.0;
            double b = (crt_sin((double)(MF(0x4c) * 3.1415927410125732f * 2.0f)) + 1.0) / 2.0;
            MF(0x38) = (f32)(b * 2.0 * a + base);
            if (!(MF(0x38) > 0.0f)) MU32(0x38) = 0x38d1b717;
            return 1;
        }
        if (type >= 1 && type <= 3) {
            MF(0x48) = MF(0x60) * dt + MF(0x48);
            if (!(MF(0x48) < 1.0f)) {
                Obj_Delete(obj->id);
                return 1;
            }
            MF(0x34) = MF(0x5c) * MF(0x60) * dt + MF(0x34);
            MF(0x3c) = MF(0x5c) * MF(0x60) * dt + MF(0x3c);
            MU8(0x43) = (u8)(s32)(255.0f - 255.0f * MF(0x48));
            Model_TintInst(*(ModelInst**)(m + 0x30), m + 0x40);
            if (type == 2 || type == 3) {
                MF(0x50) = MF(0x54) * MF(0x60) * dt + MF(0x50);
                MF(0x38) = (f32)crt_sin((double)MF(0x50)) * MF(0x4c);
                if (!(MF(0x38) > 0.0f)) MU32(0x38) = 0x3c23d70a;
            }
            if (type == 2 && !MU8(0x69) && MF(0x48) > 0.4000000059604645f) {
                MU8(0x69) = 1;
                HalVec3 pos;
                pos.x = MF(0);
                pos.y = MF(4) - RE_GLOBAL(0x00703DC8, f32) - 0.05000000074505806f;
                pos.z = MF(8);
                Sfx_SpawnFlash(&pos, NULL, NULL, 0.009999999776482582f, MF(0x58) * 0.6000000238418579f,
                               1.0f / MF(0x60) * 2.200000047683716f);
            }
            return 1;
        }
        return 1;
    }
    case 4: {
        void** args = (void**)data;
        u8 type = MU8(0x68);
        if (type == 0) {
            HalVec3 v = {MF(0x34), MF(0x38) * MF(0x58), MF(0x3c)};
            if (MF(0x58) > 0.0f) {
                Frame_ToMatrixScaled((HalMatrix*)(*(u8**)(m + 0x30) + 0x28), (ObjFrame*)m, &v);
                Model_Draw(args[0], *(ModelInst**)(m + 0x30), (ObjFrame*)m, MF(0x44));
            }
        } else if (type >= 1 && type <= 3) {
            Frame_ToMatrixScaled((HalMatrix*)(*(u8**)(m + 0x30) + 0x28), (ObjFrame*)m, (HalVec3*)(m + 0x34));
            Model_Draw(args[0], *(ModelInst**)(m + 0x30), (ObjFrame*)m, MF(0x44));
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x004826C4, Sfx_WaterSprayHandler);


// Trail ribbon entry i of the 8-entry ring at mem+0x248: 16 bytes, left point s16[3] (+0), right point s16[3] (+8), both
// in 1/256 world units relative to the trail's last anchor (mem+0x1c).
#define TRAIL_RING(m, i) ((s16*)((m) + 0x248 + (((s32)(i)) % 8) * 16))

static void Sfx_TrailStoreEntry(s16* e, const f32* d, const f32* w)
{
    e[0] = (s16)(s32)((d[0] - w[0]) * 256.0f);
    e[1] = (s16)(s32)((d[1] - w[1]) * 256.0f);
    e[2] = (s16)(s32)((d[2] - w[2]) * 256.0f);
    e[4] = (s16)(s32)((d[0] + w[0]) * 256.0f);
    e[5] = (s16)(s32)((d[1] + w[1]) * 256.0f);
    e[6] = (s16)(s32)((d[2] + w[2]) * 256.0f);
}

// 0048003f: ribbon trail behind an object or one of its model locators. Params (see Sfx_CreateTrail): +0 u16 parent,
// +2 s16 sample rate, +4 u8 locator sub, +8 s32 locator index, +0xc f32 width, +0x10 HalVec3* offset, +0x14 colour
// pointer, +0x18 u8 parent-may-die flag, +0x19 u8 per-segment colours.
// Mem (0x2c8): +0 parent reference, +2 parent id, +4 sample count, +6 segments left, +8 sampled-this-frame flag,
// +9 dying flag, +0xa fade rate, +0xb locator sub, +0xc locator index, +0x10 width, +0x14 sample accumulator,
// +0x18 samples per second, +0x1c last anchor, +0x28 offset, +0x34 colour, +0x38 colour table, +0x3c draw-list node,
// +0x58 translation matrix, +0x9c vertex count, +0xd8 segment count, +0xdc 7 segment records (0x34 each),
// +0x248 point ring. Messages: 1 create, 2 destroy, 3 update, 4 draw, 12 start fading.
s32 __cdecl Sfx_TrailHandler(GameObj* obj, s16 msg, void* data)
{
    u8* m = (u8*)obj->mem;
    switch ((u16)msg) {
    case 1: {
        u8* p = (u8*)data;
        m = (u8*)gsys_malloc(0x2c8, 0);
        obj->mem = m;
        if (!m) Assert_Fail((char*)RE_ADDR(0x005FAD30), (char*)RE_ADDR(0x005FAD00), 0x296);
        u16 ref = p[0x18] ? 0xffff : (u16)Obj_MakeRef(0xffff, *(u16*)p);
        MU16(0) = ref;
        if (!p[0x18] && MU16(0) == 0xffff) Assert_Fail((char*)RE_ADDR(0x005FAD70), (char*)RE_ADDR(0x005FAD40), 0x29b);
        MU16(2) = *(u16*)p;
        hal_MemCopy(m + 0x3c, (void*)RE_ADDR(0x0064BA68), 0x20c);
        MU32(0x4c) = (u32)(m + 0x88);
        MU32(0xa8) = (u32)(m + 0xcc);
        MU32(0xac) = (u32)(m + 0x248);
        MU32(0xd4) = (u32)(m + 0xdc);
        if (*(u32*)(p + 0x14) == 0) {
            MU8(0x36) = 0xff;
            MU8(0x35) = 0xff;
            MU8(0x34) = 0xff;
            MU8(0x37) = 0x80;
        } else {
            MU32(0x34) = **(u32**)(p + 0x14);
        }
        u8* seg = m + 0xdc;
        for (s32 i = 0; i < 7; i++) {
            *(u32*)(seg + 0x24) = MU32(0x34);
            *(u32*)(seg + 0x28) = MU32(0x34);
            *(u32*)(seg + 0x2c) = MU32(0x34);
            *(u32*)(seg + 0x30) = MU32(0x34);
            seg += 0x34;
        }
        MU8(8) = 0;
        MU8(9) = 0;
        MU8(0xa) = 0;
        MU32(0x38) = p[0x19] ? *(u32*)(p + 0x14) : 0;
        MU16(4) = 0;
        MU16(6) = 6;
        MU32(0x10) = *(u32*)(p + 0xc);
        MU32(0xc) = *(u32*)(p + 8);
        MU8(0xb) = p[4];
        if (*(u32*)(p + 0x10)) *(HalVec3*)(m + 0x28) = **(HalVec3**)(p + 0x10);
        MF(0x14) = 0.0f;
        MF(0x18) = 210.0f / (f32)*(s16*)(p + 2);
        List_Insert(RE_GLOBAL(0x007071B4, u16), obj);
        RE_GLOBAL(0x0064BC7C, s32) = RE_GLOBAL(0x0064BC7C, s32) + 1;
        return 1;
    }
    case 2:
        List_Free(MU16(0));
        RE_GLOBAL(0x0064BC7C, s32) = RE_GLOBAL(0x0064BC7C, s32) - 1;
        return 1;
    case 12:
        MU8(0xa) = 0x80;
        return 1;
    case 3: {
        f32 dt = *(f32*)data;
        if (MU8(9) != 0 || (MU16(0) != 0xffff && Ref_GetId(MU16(0)) == 0xffff)) {
            MU16(6) = MU16(6) - 1;
            if (MU16(6) == 0) {
                Obj_Delete(obj->id);
                return 1;
            }
            return 1;
        }
        MU8(8) = 1;
        MF(0x14) = MF(0x18) * dt + MF(0x14);
        if (MU8(0xa) != 0) {
            f32 fade = (f32)MU8(0xa) * 2.0f * dt;
            u8* seg = m + 0xdc;
            if ((f32)MU8(0x103) <= fade) {
                Obj_Delete(obj->id);
                return 1;
            }
            for (s32 i = 7; i > 0; i--, seg += 0x34) {
                seg[0x27] = (u8)(s32)((f32)seg[0x27] - fade);
                seg[0x2b] = (u8)(s32)((f32)seg[0x2b] - fade);
                seg[0x2f] = (u8)(s32)((f32)seg[0x2f] - fade);
                seg[0x33] = (u8)(s32)((f32)seg[0x33] - fade);
            }
        }
        return 1;
    }
    case 4: {
        void** args = (void**)data;
        u16 parentId = MU16(0) != 0xffff ? Ref_GetId(MU16(0)) : MU16(2);
        f32 v58[3], v80[3];
        if (MU8(8) && (MU16(0) == 0xffff || Ref_GetId(MU16(0)) != 0xffff)) {
            ObjFrame* frame = Obj_GetFrame(parentId);
            if (frame) {
                if (MU16(4) == 0) {
                    *(HalVec3*)(m + 0x1c) = *(HalVec3*)frame;
                    hal_MtxSetTranslation((HalMatrix*)(m + 0x58), MF(0x1c), MF(0x20), MF(0x24));
                }
                if ((s32)MU32(0xc) >= 0) {
                    GameObj* owner = Obj_Get(parentId);
                    ObjFrame loc;
                    Model_GetLocatorEx(*(ModelInst**)((u8*)owner + 0xc), NULL, MU8(0xb), (s32*)(m + 0xc), &loc, NULL, 0);
                    hal_VecCross((HalVec3*)v58, (HalVec3*)&loc.fwd, (HalVec3*)&loc.up);
                    v80[0] = loc.pos.x;
                    v80[1] = loc.pos.y;
                    v80[2] = loc.pos.z;
                } else {
                    HalMatrix mat;
                    Frame_ToMatrix(&mat, frame, 1.0f);
                    hal_MtxTransformPoint(&mat, (HalVec3*)(m + 0x28), (HalVec3*)v80);
                    u8* cam = RE_GLOBAL(0x00705004, u8*);
                    v58[0] = v80[0] - *(f32*)(cam + 0x4c);
                    v58[1] = v80[1] - *(f32*)(cam + 0x50);
                    v58[2] = v80[2] - *(f32*)(cam + 0x54);
                    hal_VecCross((HalVec3*)v58, &frame->fwd, (HalVec3*)v58);
                    hal_VecNormalize((HalVec3*)v58);
                    if (v58[0] > 0.0f) {
                        v58[0] = -v58[0];
                        v58[1] = -v58[1];
                        v58[2] = -v58[2];
                    }
                }
                v80[0] = v80[0] - MF(0x1c);
                v80[1] = v80[1] - MF(0x20);
                v80[2] = v80[2] - MF(0x24);
                if (v80[0] * v80[0] + v80[1] * v80[1] + v80[2] * v80[2] > 4096.0f) {
                    // Jumped too far (teleport): restart relative to the parent's position.
                    v80[0] = v80[0] - (frame->pos.x - MF(0x1c));
                    v80[1] = v80[1] - (frame->pos.y - MF(0x20));
                    v80[2] = v80[2] - (frame->pos.z - MF(0x24));
                }
                v58[0] *= MF(0x10);
                v58[1] *= MF(0x10);
                v58[2] *= MF(0x10);
                if (MU16(4) == 0) {
                    Sfx_TrailStoreEntry(TRAIL_RING(m, 0), v80, v58);
                    MF(0x14) = 0.0f;
                    MU16(4) = MU16(4) + 1;
                } else if (MF(0x14) > 1.0f) {
                    s16* prev = TRAIL_RING(m, (s32)MU16(4) - 1);
                    f32 dl[3], dr[3];
                    dl[0] = (v80[0] - v58[0]) * 256.0f - (f32)prev[0];
                    dl[1] = (v80[1] - v58[1]) * 256.0f - (f32)prev[1];
                    dl[2] = (v80[2] - v58[2]) * 256.0f - (f32)prev[2];
                    dr[0] = (v80[0] + v58[0]) * 256.0f - (f32)prev[4];
                    dr[1] = (v80[1] + v58[1]) * 256.0f - (f32)prev[5];
                    dr[2] = (v80[2] + v58[2]) * 256.0f - (f32)prev[6];
                    s16 pl[3] = {prev[0], prev[1], prev[2]};
                    s16 pr[3] = {prev[4], prev[5], prev[6]};
                    f32 t = 1.0f;
                    while (MF(0x14) - t > 0.0f) {
                        f32 frac = t / MF(0x14);
                        s16* e = TRAIL_RING(m, MU16(4));
                        e[0] = (s16)(s32)((f32)pl[0] + dl[0] * frac);
                        e[1] = (s16)(s32)((f32)pl[1] + dl[1] * frac);
                        e[2] = (s16)(s32)((f32)pl[2] + dl[2] * frac);
                        e[4] = (s16)(s32)((f32)pr[0] + dr[0] * frac);
                        e[5] = (s16)(s32)((f32)pr[1] + dr[1] * frac);
                        e[6] = (s16)(s32)((f32)pr[2] + dr[2] * frac);
                        MU16(4) = MU16(4) + 1;
                        t += 1.0f;
                    }
                    MF(0x14) = MF(0x14) - (t - 1.0f);
                }
                if (MF(0x14) > 0.0f) Sfx_TrailStoreEntry(TRAIL_RING(m, MU16(4)), v80, v58);
                MU8(8) = 0;
            }
        }
        // Submit the ribbon.
        s32 count, start;
        u16 pts;
        s16* head;
        if (MU16(4) > 1 || (MU16(4) > 0 && MF(0x14) > 0.0f)) {
            if (MF(0x14) > 0.0f) {
                count = MU16(4);
                if (count > (s32)MU16(6) + 1) count = (s32)MU16(6) + 1;
                start = (s32)MU16(4) - count;
                head = TRAIL_RING(m, MU16(4));
                pts = MU16(4);
                if (pts > 8) pts = 8;
            } else {
                count = (s32)MU16(4) - 1;
                if (count > (s32)MU16(6)) count = MU16(6);
                start = (s32)MU16(4) - (count + 1);
                head = TRAIL_RING(m, (s32)MU16(4) - 1);
                pts = MU16(4);
                if (pts > 7) pts = 7;
            }
            start = start % 8;
            s16* first = (s16*)(m + 0x248 + start * 16);
            f32 d0 = (f32)(first[0] - head[0]) / 512.0f;
            f32 d1 = (f32)(first[1] - head[1]) / 512.0f;
            f32 d2 = (f32)(first[2] - head[2]) / 512.0f;
            v58[0] = (f32)head[0] / 256.0f + MF(0x1c) + d0;
            v58[1] = (f32)head[1] / 256.0f + MF(0x20) + d1;
            v58[2] = (f32)head[2] / 256.0f + MF(0x24) + d2;
            f32 radius = (f32)crt_sqrt((double)(d0 * d0 + d1 * d1 + d2 * d2));
            if (hal_SphereInView(args[0], NULL, (HalVec3*)v58, radius, NULL) & 0xff) {
                u8* seg = m + 0xdc;
                u8* col = (u8*)MU32(0x38);
                MU32(0xd8) = count;
                MU32(0x9c) = pts * 2 + 2;
                u16 vtx = 0x1000;
                u16 step = (u16)(0x1000 / count);
                for (s32 i = count; i > 0; i--, seg += 0x34) {
                    *(u16*)(seg + 0xc) = start * 2;
                    *(u16*)(seg + 0xe) = start * 2 + 1;
                    start = (start + 1) % 8;
                    *(u16*)(seg + 0x12) = start * 2;
                    *(u16*)(seg + 0x10) = start * 2 + 1;
                    *(u16*)(seg + 0x1a) = vtx;
                    *(u16*)(seg + 0x16) = vtx;
                    vtx = vtx - step;
                    *(u16*)(seg + 0x22) = vtx;
                    *(u16*)(seg + 0x1e) = vtx;
                    if (col) {
                        seg[0x28] = col[0];
                        seg[0x24] = seg[0x28];
                        seg[0x29] = col[1];
                        seg[0x25] = seg[0x29];
                        seg[0x2a] = col[2];
                        seg[0x26] = seg[0x2a];
                        col += 4;
                        seg[0x30] = col[0];
                        seg[0x2c] = seg[0x30];
                        seg[0x31] = col[1];
                        seg[0x2d] = seg[0x31];
                        seg[0x32] = col[2];
                        seg[0x2e] = seg[0x32];
                    }
                }
                if (parentId == Player_GetObjId(0)
                    && ((RE_GLOBAL(0x00704EC4, u16) & 0x100) || *(u16*)(RE_GLOBAL(0x00705004, u8*) + 4) == 3))
                    return 1;
                u32** head_ = (u32**)args[0];
                MU32(0x3c) = (u32)head_[0];
                if (MU32(0x3c)) *(u32*)(MU32(0x3c) + 4) = (u32)(m + 0x3c);
                head_[0] = (u32*)(m + 0x3c);
                MU32(0x40) = 0;
            }
        }
        return 1;
    }
    }
    return 1;
}
RE_HOOK(0x0048003F, Sfx_TrailHandler);
