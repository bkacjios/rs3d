// main/sfx_obj.c (funcmap name): detachable pieces, camera relative random directions and engine glows, 00481377-004876b9.
#include "sfx_local.h"
#include "main/snd.h"

#define SFX_EMBER_HANDLER_ADDR ((void*)RE_CODE(0x00483DEC))

// Node of a model piece tree as used by SfxObj_GetWorldMatrix: parent at +8, local matrix at +0x1c.
typedef struct SfxNode {
    u8 pad0[8];
    struct SfxNode* parent;
    u8 pad1[0x10];
    HalMatrix local;
} SfxNode;
_Static_assert(__builtin_offsetof(SfxNode, local) == 0x1c, "SfxNode");

// 00486c70: world matrix of a node: product of the local matrices up to the root (ping-pong between two buffers).
void __cdecl SfxObj_GetWorldMatrix(void* nodePtr, HalMatrix* out)
{
    SfxNode* node = nodePtr;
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

// 00487627: defaults of a detached piece: random direction (x4), speed 8, spin limit 360.
void __cdecl SfxObj_InitDetachParams(f32* p)
{
    SfxObj_RandomDir((HalVec3*)(p + 2), 0x2d);
    p[2] = p[2] * 4.0f;
    p[3] = p[3] * 4.0f;
    p[4] = p[4] * 4.0f;
    p[5] = 8.0f;
    p[0xb] = 360.0f;
    p[7] = 0.5f;
    p[6] = -2.0f;
    p[8] = 0.0f;
    p[9] = -0.05f;
    p[10] = 0.0f;
}
RE_HOOK(0x00487627, SfxObj_InitDetachParams);

// 004876b9: create the detach handler object for `obj` (priority one above the owner).
// Returns the id of the new object (Devastator_Handler keeps it).
u16 __cdecl SfxObj_Detach(u16* out, GameObj* obj, void* params)
{
    out[0] = obj->id;
    *(void**)(out + 2) = params;
    return Obj_Create((void*)RE_CODE(0x00486D5D), out, 2, obj->priority + 1);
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
// Glow record, 0x38 bytes. type bit 7 = group (count at +4, array of records at +8), bit 6 = wide fade, low 5 bits =
// kind (table index). Single glows: +1 animation phase, +2 animation counter, +4 locator group, +5 locator sub index,
// +6 cache slot in g_glowFrames (0 = none), +0x10..0x14 s16 vector, +0x24 intensity, +0x37 alpha.
#define g_glowFreeCount RE_GLOBAL(0x0064BC74, u8)
#define g_glowFreeList  RE_GLOBAL(0x0064BC80, u8*)
#define g_glowFrames    RE_GLOBAL(0x0064BC78, u8*)
#define GLOW_SIZE       0x38
#define GLOW_MAX        12

// 00481377: attach the glow `name` of `inst` to a record. A group (or a flagged glow with several locators and
// sub < 0) allocates 12 records and recurses once per locator. Returns 1 for a group.
u8 __cdecl Sfx_AttachGlow(u8* glow, ModelInst* inst, char* name, u32 flags, s32 sub, u16 phase)
{
    s32 idx;
    s32 n = Model_FindLocator(inst, name, &idx);
    if (n <= 0) {
        glow[0] = 0xff;
        return 0;
    }
    if ((n > 1 || (flags & 0x80)) && sub < 0) {
        if (glow[0] == 0xff) {
            glow[0] = 0x80;
            glow[4] = 0;
            *(u8**)(glow + 8) = gsys_malloc(GLOW_SIZE * GLOW_MAX, 0);
            if (!*(u8**)(glow + 8)) Assert_Fail((char*)RE_ADDR(0x005FADEC), (char*)RE_ADDR(0x005FADBC), 0x4a3);
        }
        for (idx = 0; glow[4] < GLOW_MAX && idx < n; idx++, glow[4]++) {
            (*(u8**)(glow + 8))[glow[4] * GLOW_SIZE] = 0xff;
            Sfx_AttachGlow(*(u8**)(glow + 8) + glow[4] * GLOW_SIZE, inst, name, flags & 0x7f, idx, phase);
        }
        return 1;
    }
    if (glow[0] != 0xff && (glow[0] & 0x80)) {
        if (glow[4] >= GLOW_MAX) return 0;
        glow[4]++;
        glow = *(u8**)(glow + 8) + (glow[4] - 1) * GLOW_SIZE;
    }
    glow[0] = (u8)flags;
    glow[1] = 0;
    *(u16*)(glow + 2) = phase;
    glow[4] = (u8)idx;
    glow[5] = (u8)(sub < 0 ? 0 : sub);
    glow[6] = 0;
    *(u16*)(glow + 0x18) = 0x301;
    *(f32*)(glow + 0x24) = 45.0f;
    *(u16*)(glow + 0x32) = 0;
    *(u16*)(glow + 0x30) = 0;
    *(u32*)(glow + 0x2c) = RE_ARRAY(0x005FA900, u32)[flags & 0x1f];
    *(u32*)(glow + 0x28) = *(u32*)(glow + 0x2c);
    *(u32*)(glow + 0x34) = RE_ARRAY(0x005FA8B0, u32)[flags & 0x1f];
    *(u16*)(glow + 0x1a) = g_ParticleSprites[0x24 / 2];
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
u32 __cdecl Sfx_AttachCraftGlows(u8* glow, ModelInst* inst)
{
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
    glow[0] = 0xff;
    u32 flags = *(u32*)(*(u8**)((u8*)*(void**)inst + 0x10) + 0x18);
    if (!(flags & 0xfffff)) return 0;
    for (u32 i = 0; i < sizeof slots / sizeof slots[0]; i++) {
        if (flags & slots[i].mask) any |= Sfx_AttachGlow(glow, inst, slots[i].name, slots[i].type, -1, phase) & 0xff;
    }
    return any > 0;
}
RE_HOOK(0x004815A1, Sfx_AttachCraftGlows);

// 00481b7b: release the glow records and give their cache slots back.
void __cdecl Sfx_FreeGlows(u8* glow)
{
    if (glow[0] == 0xff) return;
    if (glow[0] & 0x80) {
        for (s32 i = 0; i < glow[4]; i++) {
            u8* g = *(u8**)(glow + 8) + i * GLOW_SIZE;
            if (g[6] > 0) g_glowFreeList[g_glowFreeCount++] = g[6];
        }
        gsys_free(*(u8**)(glow + 8));
        glow[0] = 0xff;
    } else if (glow[6] > 0) {
        g_glowFreeList[g_glowFreeCount++] = glow[6];
    }
}
RE_HOOK(0x00481B7B, Sfx_FreeGlows);

// 00481c4e: advance the glow blink animation: counter += rate[kind][phase] * dt, wrap at 256 to the next phase.
void __cdecl Sfx_AnimateGlows(u8* glow, void* unused, f32 dt)
{
    if (glow[0] & 0x80) {
        for (s32 i = 0; i < glow[4]; i++) Sfx_AnimateGlows(*(u8**)(glow + 8) + i * GLOW_SIZE, unused, dt);
        return;
    }
    s32 cur = *(s16*)(glow + 2);
    u32 rate = RE_ARRAY(0x005FA818, u16)[(glow[0] & 0x1f) * 4 + glow[1]];
    *(u16*)(glow + 2) = (u16)(s32)((f32)cur + (f32)(s32)rate * dt);
    if (*(s16*)(glow + 2) > 0x100) {
        *(u16*)(glow + 2) = 0;
        glow[1] = (glow[1] + 1) & 3;
    }
}
RE_HOOK(0x00481C4E, Sfx_AnimateGlows);

// 00481d18: place the glow in view space and queue it on the view's glow list (view+0x48 -> list head at +0x20).
// view: +0x18 camera position, +0x24 view direction.
void __cdecl Sfx_DrawGlows(u8* glow, ModelInst* inst, u8* view)
{
    s32 idx = glow[4];
    if (glow[0] & 0x80) {
        for (idx = 0; idx < glow[4]; idx++) Sfx_DrawGlows(*(u8**)(glow + 8) + idx * GLOW_SIZE, inst, view);
        return;
    }
    ObjFrame local;
    ObjFrame* fr;
    if (glow[6] > 0) {
        fr = (ObjFrame*)(g_glowFrames + glow[6] * 0x30);
    } else if ((inst->flags & 0x20) && g_glowFreeCount > 0) {
        g_glowFreeCount--;
        glow[6] = g_glowFreeList[g_glowFreeCount];
        fr = (ObjFrame*)(g_glowFrames + glow[6] * 0x30);
        Model_GetLocatorEx(inst, NULL, glow[5], &idx, fr, NULL, 0);
    } else {
        fr = &local;
        Model_GetLocatorEx(inst, NULL, glow[5], &idx, fr, NULL, 0);
    }
    HalVec3 d = {fr->pos.x - *(f32*)(view + 0x18), fr->pos.y - *(f32*)(view + 0x1c), fr->pos.z - *(f32*)(view + 0x20)};
    HalVec3 nrm;
    hal_VecNormalizeTo(&nrm, &d);
    f32 a = -(fr->fwd.x * nrm.x + fr->fwd.y * nrm.y + fr->fwd.z * nrm.z);
    if (!(glow[0] & 0x40)) a = a + 0.6000000238418579f;
    else a = a + 0.949999988079071f;
    if (a < 0.0f) a = 0.0f;
    else if (!(a <= 1.0f)) a = 1.0f;
    switch (glow[1]) {
    case 0:
        break;
    case 1:
        a = (f32)(0x100 - *(s16*)(glow + 2)) / 256.0f * a;
        break;
    case 2:
        a = 0.0f;
        break;
    case 3:
        a = (f32)*(s16*)(glow + 2) / 256.0f * a;
        break;
    }
    glow[0x37] = (u8)(s32)((f32)((u8*)RE_ARRAY(0x005FA8B0, u32))[(glow[0] & 0x1f) * 4 + 3] * a);
    if (glow[0x37] < 4) return;
    a = nrm.x * *(f32*)(view + 0x24) + nrm.y * *(f32*)(view + 0x28) + nrm.z * *(f32*)(view + 0x2c);
    *(f32*)(glow + 0x24) = 180.0f * a;
    f32 s = RE_ARRAY(0x005FA950, f32)[glow[0] & 0x1f];
    *(u16*)(glow + 0x10) = (u16)(s32)((d.x - nrm.x * s) * 256.0f);
    *(u16*)(glow + 0x12) = (u16)(s32)((d.y - nrm.y * s) * 256.0f);
    *(u16*)(glow + 0x14) = (u16)(s32)((d.z - nrm.z * s) * 256.0f);
    u8* list = *(u8**)(view + 0x48);
    *(void**)(glow + 8) = *(void**)(list + 0x20);
    if (*(u8**)(glow + 8)) *(void**)(*(u8**)(glow + 8) + 4) = glow + 8;
    *(u32*)(glow + 0xc) = 0;
    *(void**)(list + 0x20) = glow + 8;
}
RE_HOOK(0x00481D18, Sfx_DrawGlows);

// 00485b34: level 13 only: when the strike timer has expired pick one of the level actors within 30 units in front of
// the camera and let it flash, burn and throw debris, then schedule the next strike (sooner with more candidates).
void __cdecl Sfx_UpdateLevelStrikes(void)
{
    if (g_CurrentLevel != 13) return;
    if (g_missionTime <= RE_GLOBAL(0x0064BCB4, f32)) return;
    HalMatrix* m = &Viewport_ActiveCamera(0)->view;
    HalVec3 camPos = m->t;
    HalVec3 fwd = {m->m[2], m->m[5], m->m[8]};
    u8* actors = RE_GLOBAL(0x00704040, u8*);
    u8 cand[12];
    s32 count = 0;
    for (u32 i = 0; count < 12 && i < *(u32*)(actors + 0x10); i++) {
        u8* obj = (*(u8***)(actors + 0x14))[i];
        HalVec3 d = {*(f32*)(obj + 0x10) - camPos.x, *(f32*)(obj + 0x14) - camPos.y, *(f32*)(obj + 0x18) - camPos.z};
        f32 distSq = d.x * d.x + d.y * d.y + d.z * d.z;
        if (distSq < 900.0f) {
            f32 dist = (f32)crt_sqrt((double)distSq);
            if (dist > 0.0f && !(hal_VecDot(&fwd, &d) / dist < 0.0f)) cand[count++] = (u8)i;
        }
    }
    if (count == 0) {
        RE_GLOBAL(0x0064BCB4, f32) = g_missionTime;
        return;
    }
    u8 colA[4] = {0xf2, 0x90, 0x90, 0xff};
    u8 colB[4] = {0xa6, 0x39, 0x1c, 0xff};
    u8* obj = (*(u8***)(actors + 0x14))[cand[crt_rand() % count]];
    f32 size = 0.2f;
    f32 dist = Sfx_DistanceToCamera((HalVec3*)(obj + 0x10));
    if (!(dist > 4.0f)) dist = 4.0f;
    dist = dist / 2.5f;
    size = size * dist;
    s32 n = (s32)((dist > 0.0f) ? 12.0f / dist : 1.0f);
    if (n > 7) n = 12;
    HalVec3 pos;
    pos.x = *(f32*)(obj + 0x10);
    pos.z = *(f32*)(obj + 0x18);
    pos.y = World_GetHeight(pos.x, pos.z, g_HeightCache, NULL);
    struct { HalVec3* pos; void* colA; void* colB; f32 size; u16 id; u16 pad; } prm;
    HalVec3 p;
    prm.pos = &p;
    prm.colA = colA;
    prm.colB = colB;
    prm.id = 0xffff;
    p.y = pos.y;
    for (s32 i = 0; i < n; i++) {
        p.x = ((f32)(crt_rand() & 0x7f) - 64.0f) / 106.66666412353516f + pos.x;
        p.z = ((f32)(crt_rand() & 0x7f) - 64.0f) / 106.66666412353516f + pos.z;
        prm.size = ((f32)(crt_rand() & 0x7f) - 64.0f) / 640.0f + size;
        if (prm.size <= 0.0f) prm.size = 0.001f;
        Obj_Create(SFX_EMBER_HANDLER_ADDR, &prm, 1, 0xa);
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
    double t = (double)g_missionTime;
    double r = crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 64.0f)) + 0.5;
    RE_GLOBAL(0x0064BCB4, f32) = (f32)(r / (double)((f32)count / 3.0f) + t);
}
RE_HOOK(0x00485B34, Sfx_UpdateLevelStrikes);

// ---- initialisation ----
#define W32(addr) RE_AT(addr, u32)

// 00482082: load the sfx package, reset the effect globals, build the 7 ring polygons of the shockwave and tag the
// models listed in the glow table (0x5fa9a0: name, flag mask) with their glow flags. Allocates the glow frame cache.
void __cdecl Sfx_Init(void)
{
    Model_LoadPackage((char*)RE_ADDR(0x005FAEC4), NULL, 0, 0);
    W32(RE_ADDR(0x0064BA74)) = 0;
    W32(RE_ADDR(0x0064BA70)) = W32(RE_ADDR(0x0064BA74));
    W32(RE_ADDR(0x0064BA6C)) = W32(RE_ADDR(0x0064BA70));
    W32(RE_ADDR(0x0064BA68)) = W32(RE_ADDR(0x0064BA6C));
    W32(RE_ADDR(0x0064BA78)) = RE_ADDR(0x0064BAB4);
    W32(RE_ADDR(0x0064BA7C)) = 0;
    hal_MtxIdentity((HalMatrix*)RE_ADDR(0x0064BA84));
    W32(RE_ADDR(0x0064BAB8)) = 0;
    W32(RE_ADDR(0x0064BAB4)) = W32(RE_ADDR(0x0064BAB8));
    W32(RE_ADDR(0x0064BABC)) = 0;
    W32(RE_ADDR(0x0064BAC0)) = 0x100000;
    W32(RE_ADDR(0x0064BAD0)) = 0;
    W32(RE_ADDR(0x0064BAC4)) = 0;
    W32(RE_ADDR(0x0064BAC8)) = 0;
    W32(RE_ADDR(0x0064BACC)) = 0;
    W32(RE_ADDR(0x0064BAD4)) = RE_ADDR(0x0064BAF8);
    W32(RE_ADDR(0x0064BAD8)) = 0;
    W32(RE_ADDR(0x0064BADC)) = 0;
    hal_ClearObjectViewFlags((HalObject*)RE_ADDR(0x0064BAB4));
    W32(RE_ADDR(0x0064BAFC)) = 0;
    W32(RE_ADDR(0x0064BAF8)) = W32(RE_ADDR(0x0064BAFC));
    W32(RE_ADDR(0x0064BB00)) = RE_ADDR(0x0064BB08);
    W32(RE_ADDR(0x0064BB04)) = 0;
    u8* rec = (u8*)RE_ADDR(0x0064BB08);
    u16 tex = g_ParticleSprites[0x22 / 2];
    for (s32 i = 0; i < 7; i++) {
        *(u32*)(rec + 0x00) = 0x9e;
        *(u32*)(rec + 0x04) = 0x0d0c9005;
        *(u32*)(rec + 0x08) = (u32)tex << 16;
        *(u16*)(rec + 0x1a) = (u16)(((7 - i) << 12) / 7);
        *(u16*)(rec + 0x16) = *(u16*)(rec + 0x1a);
        *(u16*)(rec + 0x22) = (u16)(((7 - i - 1) << 12) / 7);
        *(u16*)(rec + 0x1e) = *(u16*)(rec + 0x22);
        *(u16*)(rec + 0x20) = 0;
        *(u16*)(rec + 0x14) = 0;
        *(u16*)(rec + 0x1c) = 0x1000;
        *(u16*)(rec + 0x18) = 0x1000;
        for (s32 k = 0x24; k <= 0x33; k++) rec[k] = 0xff;
        rec += 0x34;
    }
    W32(RE_ADDR(0x0064BC7C)) = 0;
    for (s32 j = 0; ((u32*)RE_ADDR(0x005FA9A0))[j * 2] != 0; j++) {
        char* name = (char*)((u32*)RE_ADDR(0x005FA9A0))[j * 2];
        if (Model_Exists(name) & 0xff) {
            ModelInst* mi = Model_CreateInst(name);
            u8* root = *(u8**)((u8*)*(void**)mi + 0x10);
            *(u32*)(root + 0x18) |= ((u32*)RE_ADDR(0x005FA9A0))[j * 2 + 1];
            Model_FreeInst(mi);
        }
    }
    if (1) {
        g_glowFreeCount = 0xff;
    } else {   // dead: a switch on the level behind an always true test
        switch (g_CurrentLevel) {
        case 0: case 4: case 9: case 10:
            g_glowFreeCount = 0xaa;
            break;
        default:
            g_glowFreeCount = 0;
            break;
        }
    }
    if (g_glowFreeCount > 0) {
        g_glowFreeList = gsys_malloc(g_glowFreeCount, 0);
        g_glowFrames = gsys_malloc(g_glowFreeCount * 0x30, 0);
        for (s32 i = 0; i < g_glowFreeCount; i++) g_glowFreeList[i] = (u8)i;
    }
}
RE_HOOK(0x00482082, Sfx_Init);

// 00482450: reset the spray state and load the water spray model, its material and animation.
void __cdecl Sfx_InitWaterSpray(void)
{
    g_lastDecalTime = 0.0f;
    RE_GLOBAL(0x0064BCD8, u8) = 0;
    W32(RE_ADDR(0x0064BCC4)) = 0;
    RE_GLOBAL(0x0064BCC8, f32) = 2.0f;
    W32(RE_ADDR(0x0064BCCC)) = 0;
    RE_GLOBAL(0x0064BD08, u8) = 0;
    W32(RE_ADDR(0x0064BCF4)) = 0;
    RE_GLOBAL(0x0064BCF8, f32) = 1.5f;
    W32(RE_ADDR(0x0064BCFC)) = 0;
    RE_GLOBAL(0x0064BCB0, u8) = 0;
    W32(RE_ADDR(0x0064BC9C)) = 0;
    RE_GLOBAL(0x0064BCA0, f32) = 0.5f;
    W32(RE_ADDR(0x0064BCA4)) = 0;
    Model_LoadPackage((char*)RE_ADDR(0x005FAED8), NULL, 0, 0);
    ModelInst* mi = Model_CreateInst((char*)RE_ADDR(0x005FAEEC));
    u16 id = hal_MaterialFind((char*)RE_ADDR(0x005FAEF8));
    if (id == 0xffff) Assert_Fail((char*)RE_ADDR(0x005FAF38), (char*)RE_ADDR(0x005FAF08), 0x5e);
    hal_MaterialFree(id);
    u8* buf = Data_Load((char*)RE_ADDR(0x005FAF4C));
    struct { u16 a; u16 pad; f32 b; f32 c; u32 d; u8 e; u8 pad2[3]; char name[16]; } tmpl;
    tmpl.a = 1;
    tmpl.b = 1.0f;
    tmpl.c = 1.0f;
    tmpl.d = 0;
    tmpl.e = 1;
    crt_strcpy(tmpl.name, (char*)RE_ADDR(0x005FAF64));
    Bitmap_Relocate(buf + 4, (s32)(buf + 4));
    u16 newId = hal_MaterialCreateAuto(&tmpl, buf + 4, 0);
    if (newId == 0xffff) Assert_Fail((char*)RE_ADDR(0x005FAFA4), (char*)RE_ADDR(0x005FAF74), 0x6b);
    gsys_free(buf);
    Model_RemapMaterial(*(void**)(*(u8**)((u8*)mi + 0x1c) + 8), id, newId);
    Model_FreeInst(mi);
    u16 anim = TexAnim_Load((char*)RE_ADDR(0x005FAFD0), (char*)RE_ADDR(0x005FAFB8));
    if (anim == 0xffff) Assert_Fail((char*)RE_ADDR(0x005FB010), (char*)RE_ADDR(0x005FAFE0), 0x74);
    TexAnim_Play(anim, 12.0f, 0);
    g_sfxWaterSpray = 1;
    RE_GLOBAL(0x0064BCB4, f32) = 0.0f;
    RE_GLOBAL(0x0064BCE0, f32) = 0.0f;
}
RE_HOOK(0x00482450, Sfx_InitWaterSpray);
