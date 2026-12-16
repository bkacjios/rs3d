// main/sfx_holger.c (funcmap name): explosion and trail effects, 0047f124-00482081. Visual only.
// Every spawner fills a parameter block on the stack and creates an object with a handler (Obj_Create); the
// handlers that are not decompiled yet are referenced by address.
#include "sfx_local.h"

#define SFX_DEBRIS_HANDLER     ((void*)RE_CODE(0x0047F169))
#define SFX_SHOCKWAVE_HANDLER  ((void*)RE_CODE(0x0047FA1B))
#define SFX_TRAIL_HANDLER      ((void*)RE_CODE(0x0048003F))

// 0047f124: flying debris chunk ("debris1" model).
void __cdecl Sfx_SpawnDebris(HalVec3* pos, HalVec3* vel, f32 spin, f32 life, f32 scale)
{
    if (0) return;      // constant false in the original
    struct { HalVec3* pos; HalVec3* vel; f32 scale; f32 spin; f32 life; } p = {pos, vel, scale, spin, life};
    Obj_Create(SFX_DEBRIS_HANDLER, &p, 1, 0xf);
}
RE_HOOK(0x0047F124, Sfx_SpawnDebris);

// 0047f7d4: random direction in a cone: out = -(column of the rotation), dir = out * len. The yaw spin is a full
// rand() in degrees (original behaviour). spreadDeg == 0 gives a straight direction.
void __cdecl Sfx_RandomConeDir(HalVec3* dir, HalVec3* out, f32 len, s32 spreadDeg, s32 yawRange, s32 yawBase)
{
    HalMatrix m;
    s32 r = spreadDeg ? crt_rand() % spreadDeg : 0;
    hal_MtxSetRotX(&m, (f32)r);
    hal_MtxRotateY(&m, (f32)crt_rand());
    if (yawRange) hal_MtxRotateX(&m, (f32)yawRange);
    if (yawBase) hal_MtxRotateY(&m, (f32)yawBase);
    out->x = -m.m[1];
    out->y = -m.m[4];
    out->z = -m.m[7];
    dir->x = out->x * len;
    dir->y = out->y * len;
    dir->z = out->z * len;
}
RE_HOOK(0x0047F7D4, Sfx_RandomConeDir);

// 0047f894: as above with a minimum cone angle added to the random spread.
void __cdecl Sfx_RandomConeDirMin(HalVec3* dir, HalVec3* out, f32 len, s32 spreadDeg, s32 minDeg, s32 yawRange, s32 yawBase)
{
    HalMatrix m;
    s32 r = spreadDeg ? crt_rand() % spreadDeg : 0;
    hal_MtxSetRotX(&m, (f32)(minDeg + r));
    hal_MtxRotateY(&m, (f32)crt_rand());
    if (yawRange) hal_MtxRotateX(&m, (f32)yawRange);
    if (yawBase) hal_MtxRotateY(&m, (f32)yawBase);
    out->x = -m.m[1];
    out->y = -m.m[4];
    out->z = -m.m[7];
    dir->x = out->x * len;
    dir->y = out->y * len;
    dir->z = out->z * len;
}
RE_HOOK(0x0047F894, Sfx_RandomConeDirMin);

// 0047f95d: scales the vector *out by a random factor in [lo, hi] (steps of 1/4095).
void __cdecl Sfx_RandomRange(f32* out, f32 lo, f32 hi)
{
    f32 f = ((hi - lo) * (f32)(crt_rand() & 0xfff)) / 4095.0f + lo;
    out[0] = out[0] * f;
    out[1] = out[1] * f;
    out[2] = out[2] * f;
}
RE_HOOK(0x0047F95D, Sfx_RandomRange);

// 0047f9b6: expanding flash sprite. Types 0 and 1 are skipped in reduced-effects mode except in level 0x13.
void __cdecl Sfx_SpawnShockwave(s32 type, void* frame, void* color, f32 startScale, f32 endScale, f32 life)
{
    if (g_sfxReduced && (type == 0 || type == 1) && g_CurrentLevel != 0x13) return;
    struct { void* frame; void* color; s32 type; f32 startScale; f32 endScale; f32 life; } p = {frame, color, type,
                                                                                               startScale, endScale, life};
    Obj_Create(SFX_SHOCKWAVE_HANDLER, &p, 1, 0xf);
}
RE_HOOK(0x0047F9B6, Sfx_SpawnShockwave);

// Frame of a flash sprite: position, fwd = (1,1,1) - up (made perpendicular by Frame_Orthonormalize), up = dir or +Y.
static void Sfx_MakeFlashFrame(SfxFrame* fr, HalVec3* pos, HalVec3* dir, f32 lightScale)
{
    fr->f.pos = *pos;
    if (dir)
        fr->f.up = *dir;
    else
        fr->f.up = (HalVec3){0.0f, 1.0f, 0.0f};
    fr->f.fwd.x = 1.0f - fr->f.up.x;
    fr->f.fwd.y = 1.0f - fr->f.up.y;
    fr->f.fwd.z = 1.0f - fr->f.up.z;
    fr->scale[0] = 1.0f;
    fr->scale[1] = lightScale;
    fr->scale[2] = 1.0f;
}

// 0047fe00: dynamic light (rumble hook) plus a shockwave sprite.
void __cdecl Sfx_SpawnExplosionFlash(s32 type, HalVec3* pos, HalVec3* dir, void* color, f32 startScale, f32 endScale,
                                     f32 lightScale, f32 life)
{
    CraftFx_ExplosionRumble(NULL, &pos->x, startScale, endScale, life);
    SfxFrame fr;
    Sfx_MakeFlashFrame(&fr, pos, dir, lightScale);
    Frame_Orthonormalize(&fr.f);
    Sfx_SpawnShockwave(type, &fr, color, startScale, endScale, life);
}
RE_HOOK(0x0047FE00, Sfx_SpawnExplosionFlash);

// 0047fecd
void __cdecl Sfx_SpawnFlash(HalVec3* pos, HalVec3* dir, void* color, f32 startScale, f32 endScale, f32 life)
{
    SfxFrame fr;
    Sfx_MakeFlashFrame(&fr, pos, dir, 1.0f);
    Frame_Orthonormalize(&fr.f);
    Sfx_SpawnShockwave(0, &fr, color, startScale, endScale, life);
}
RE_HOOK(0x0047FECD, Sfx_SpawnFlash);

// 0047ff7d: flash with a tiny start scale (0x38d1b717 = 1e-4).
void __cdecl Sfx_SpawnFlashDefault(HalVec3* pos, HalVec3* dir, void* color, f32 endScale, f32 life)
{
    Sfx_SpawnFlash(pos, dir, color, 1e-4f, endScale, life);
}
RE_HOOK(0x0047FF7D, Sfx_SpawnFlashDefault);

// Creation block of Sfx_TrailHandler (message 1), 0x1c bytes.
typedef struct SfxTrailParams {
    u16 parent;
    s16 count;
    u8 sub;          // locator sub index (CreateTrailAtNode)
    u8 pad5[3];
    s32 index;       // locator index; -1 = free offset
    f32 width;
    f32* offset;     // free offset (CreateTrail) or NULL
    void* colours;
    u8 flagA, flagB;
    u8 pad1a[2];
} SfxTrailParams;
_Static_assert(sizeof(SfxTrailParams) == 0x1c, "SfxTrailParams");

// 0047ffa3: trail (smoke/vapour ribbon) that follows parentObj; returns the trail object id or 0xffff.
s16 __cdecl Sfx_CreateTrail(u16 parentObj, f32 width, s16 count, f32* offset, void* colours, u8 flagA, u8 flagB)
{
    GameObj* po = Obj_Get(parentObj);
    if (!po) return (s16)0xffff;
    if (0) return (s16)0xffff;      // constant false in the original
    SfxTrailParams p;
    p.parent = parentObj;
    p.count = count;
    if (p.count < 1) p.count = 1;
    p.index = -1;
    p.width = width;
    p.offset = offset;
    p.colours = colours;
    p.flagA = flagA;
    p.flagB = flagB;
    return (s16)Obj_Create(SFX_TRAIL_HANDLER, &p, 4, (s8)(po->priority + 1));
}
RE_HOOK(0x0047FFA3, Sfx_CreateTrail);

// 00481277: trail anchored on a named locator of the parent's model (name, sub index).
s16 __cdecl Sfx_CreateTrailAtNode(u16 parentObj, f32 width, s16 count, char* nodeName, u8 sub, void* colours, u8 flagA)
{
    GameObj* po = Obj_Get(parentObj);
    if (!po) return (s16)0xffff;
    if (0) return (s16)0xffff;      // constant false in the original
    if (!po->inst) return (s16)0xffff;
    SfxTrailParams p;
    ObjFrame loc;
    if (!Model_GetLocatorEx(po->inst, nodeName, sub, &p.index, &loc, NULL, 0)) return (s16)0xffff;
    p.flagA = flagA;
    p.flagB = 0;
    p.sub = sub;
    p.parent = parentObj;
    p.offset = NULL;
    p.count = count;
    if (p.count < 1) p.count = 1;
    p.width = width;
    p.colours = colours;
    return (s16)Obj_Create(SFX_TRAIL_HANDLER, &p, 4, (s8)(po->priority + 1));
}
RE_HOOK(0x00481277, Sfx_CreateTrailAtNode);

// 00481352: tells a trail to stop (message 0xc).
void __cdecl Sfx_KillTrail(s16 trailObj)
{
    if ((u16)trailObj != 0xffff) msg_SendToList((u16)trailObj, 0xc, NULL);
}
RE_HOOK(0x00481352, Sfx_KillTrail);
