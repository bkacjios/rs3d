// Object type ProbeDroid (original src/Objects/ProbeDroid.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

// 0x004A4214: one-shot positional sound 0x2a
void __cdecl ProbeDroid_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x004A4214, ProbeDroid_PlaySfx_2a);

// 0x004A423C: one-shot positional sound 0x24
void __cdecl ProbeDroid_PlaySfx_24(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.4f, 0x24, 0x7D, 0x28);
}
RE_HOOK(0x004A423C, ProbeDroid_PlaySfx_24);

// 0x004A4264: one-shot positional sound 0x73
void __cdecl ProbeDroid_PlaySfx_73(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.4f, 0x73, 0x7D, 0x28);
}
RE_HOOK(0x004A4264, ProbeDroid_PlaySfx_73);

// 0x004A428C: one-shot positional sound 0x4f
void __cdecl ProbeDroid_PlaySfx_4f(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x4f, 0x7D, 0x50);
}
RE_HOOK(0x004A428C, ProbeDroid_PlaySfx_4f);

// 0x004A4679: one-shot positional sound 0x1d
void __cdecl ProbeDroid_PlaySfx_1d(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x1d, 0x73, 0x00);
}
RE_HOOK(0x004A4679, ProbeDroid_PlaySfx_1d);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A46A1: target selection (actor modes +0x98 / +0x9c); passes "target found" on in AL
u8 __cdecl ProbeDroid_SelectTarget(void* vars, f32 dt)
{
    u8* actor = VarAt<u8*>(vars, 0x34);
    return Ai_SelectTarget(VarAt<void*>(vars, 0x38), *(s32*)(actor + 0x98), *(s32*)(actor + 0x9c), dt);
}
RE_HOOK(0x004A46A1, ProbeDroid_SelectTarget);

// 0x004A41E3: hover loop, emitter at +0x98 (no running flag)
void __cdecl ProbeDroid_StartLoopSfx_1e(void* vars)
{
    Obj_StartLoopSfx(vars, 0x98, 15.0f, 0.8f, 0xf, 0x1e, 0x6e, 0);
}
RE_HOOK(0x004A41E3, ProbeDroid_StartLoopSfx_1e);

// 0x004A42B4: periodic hum: every 5 s (timer at +0xdc) the sound is played when the first player is within 10 units
void __cdecl ProbeDroid_PlaySfx_1c(void* vars, f32 dt)
{
    f32& timer = VarAt<f32>(vars, 0xdc);
    timer = timer - dt;
    if (timer <= 0.0f) {
        timer = 5.0f;
        u16 player = List_First(g_ObjLists[1], nullptr);
        if (player != 0xffff) {
            ObjFrame* pf = Obj_GetFrame(player);
            HalVec3* me = static_cast<HalVec3*>(vars);
            HalVec3 d = {pf->pos.x - me->x, pf->pos.y - me->y, pf->pos.z - me->z};
            if (hal_VecLength(&d) <= 10.0f)
                Obj_PlaySfx3D(me, 10.0f, 0.2f, 0x1c, 0x78, 0x50);
        }
    }
}
RE_HOOK(0x004A42B4, ProbeDroid_PlaySfx_1c);
