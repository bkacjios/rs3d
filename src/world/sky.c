// Sky dome, moons and sun flare (original src/world/sky.c per the asserts; 0x004cc990..0x004cf5df).
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
// Not decompiled yet: Sky_Handler, LoadClouds, DrawClouds, BuildDome, DrawSunFlare.
#include "re/hook.h"
#include "simulation/object.h"
#include "simulation/extern.h"

#include <stdint.h>

// Sky object variables (0xd94 bytes, GameObj.mem). Only the fields used here are named.
typedef struct SkyVars {
    u8         unk_00[0x18];
    ModelInst* dome;            // +0x018 "sky" single instance; node.objects = the visible segments
    HalObject  seg[16];         // +0x01c dome segments: [0..7] one ring, [8..15] the other, by
                                //        45 degree heading sector
    u8         unk_45c[0xd54 - 0x45c];
    ModelInst* moons[2];        // +0xd54
    s32        numMoons;        // +0xd5c
    HalVec3    moonDir[2];      // +0xd60 Sky_SetupSun
    f32        moonScale[2];    // +0xd78
    void*      clouds;          // +0xd80 level 10 only
    HalVec3    lightDir;        // +0xd84 copy of the level light direction
    u32        unk_d90;
} SkyVars;
_Static_assert(__builtin_offsetof(SkyVars, seg) == 0x1c, "SkyVars.seg");
_Static_assert(__builtin_offsetof(SkyVars, moons) == 0xd54, "SkyVars.moons");
_Static_assert(sizeof(SkyVars) == 0xd94, "SkyVars");

#define g_lightDirObj       RE_GLOBAL(0x00703FE8, u8*)    // +0x10 level light direction (x, y, z)

RE_FUNC(0x00568670, void, __thiscall, sky_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));

// 0x004cea38: direction of a moon/sun model: opposite the level light direction horizontally,
// raised so that its slope is 1/scale below the horizon (y is down), then rotated by
// (rx, rz, ry) degrees in that order. Quirk kept: the "no horizontal direction" test checks x
// twice (z is never tested), so a light along z alone also gets x = 1.
void __cdecl Sky_SetupSun(HalVec3* out, f32 scale, f32 rx, f32 ry, f32 rz)
{
    f32* light = (f32*)(g_lightDirObj + 0x10);
    HalVec3 dir;
    dir.x = -light[0];
    dir.z = -light[2];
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
// doubly linked (unk_04 is the back link).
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
        sv->seg[k].unk_04 = (i == first) ? 0 : (u32)(uintptr_t)&sv->seg[((i - 1) & 7) + 8];
        sv->seg[k].next = &sv->seg[k + 8];
        sv->seg[k + 8].unk_04 = (u32)(uintptr_t)&sv->seg[k];
        sv->seg[k + 8].next = (i == last) ? NULL : &sv->seg[(i + 1) & 7];
    }
    *(HalObject**)((u8*)sv->dome + 0x1c) = &sv->seg[first & 7];
}
RE_HOOK(0x004CE8D0, Sky_SunAngle);
