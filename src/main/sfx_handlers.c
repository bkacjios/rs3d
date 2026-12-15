// main/sfx_handlers.c (funcmap name): Obj_Create handlers of the visual effects (embers, wreck smoke, sprites, ...).
#include "audio/sfx.h"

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
        if (!obj->mem) Assert_Fail((char*)0x005FB108, (char*)0x005FB0D8, 0x49f);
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
        if (obj->flags & 1) Assert_Fail((char*)0x005FB14C, (char*)0x005FB11C, 0x85d);
        *(ModelInst**)(m + 0x78) = Model_CloneSingleInst((char*)0x005FB17C);
        if (!*(void**)(m + 0x78)) Assert_Fail((char*)0x005FB1B4, (char*)0x005FB184, 0x860);
        Model_SetDrawFlags(*(ModelInst**)(m + 0x78), NULL, 0x9010000, 0);
        *(ModelInst**)(m + 0x7c) = Model_CloneSingleInst((char*)0x005FB1C8);
        if (!*(void**)(m + 0x7c)) Assert_Fail((char*)0x005FB200, (char*)0x005FB1D0, 0x864);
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
        *(ModelInst**)m = Model_CloneSingleInst(((char**)0x005FA808)[MU32(0x38) & 0xff]);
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
            *(ModelInst**)(m + 0x30) = Model_CreateInst((char*)0x005FACF8);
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
        if (obj->flags & 1) Assert_Fail((char*)0x005FB288, (char*)0x005FB258, 0x62);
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
