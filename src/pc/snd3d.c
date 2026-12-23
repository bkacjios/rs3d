// src/pc/snd3d.c: the two 3D-emitter helpers that the linker placed between gsys and musyx
// (0058a620..0058a6e3). Convention: __fastcall (ECX emitter, EDX pos, stack: vel, volume; callee pops).
#include "musyx/lib.h"

#define g_sndActive RE_GLOBAL(0x006E1940, u8)

// 0058a620: sets position, velocity and volume (0..127 scaled to 0..1, minVol only down to it) of a 3D emitter under the
// IRQ lock. Returns 1 when the sound system is active, else 0 (nothing written).
u8 __fastcall snd3d_SetEmitter(SND_EMITTER* emitter, const f32* pos, const f32* vel, u8 volume)
{
    if (!g_sndActive)
        return 0;
    hwDisableIrq();
    emitter->pos.x = pos[0];
    emitter->pos.y = pos[1];
    emitter->pos.z = pos[2];
    emitter->dir.x = vel[0];
    emitter->dir.y = vel[1];
    emitter->dir.z = vel[2];
    emitter->maxVol = (f32)volume / 127.0f;
    if (emitter->minVol > emitter->maxVol)
        emitter->minVol = emitter->maxVol;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058A620, snd3d_SetEmitter);

// 0058a6b8: true when the emitter's flag 0x10000 is set; 0 while the sound system is off.
u8 __fastcall snd3d_IsEmitterLooping(const SND_EMITTER* emitter)
{
    if (!g_sndActive)
        return 0;
    return (emitter->flags & 0x10000) != 0;
}
RE_HOOK(0x0058A6B8, snd3d_IsEmitterLooping);
