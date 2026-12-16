// src/pc/snd3d.c (platform): the two 3D-emitter helpers that the linker placed between gsys and musyx
// (0058a620..0058a6e3). Convention: __fastcall (ECX emitter, EDX pos, stack: vel, volume; callee pops).
#include "musyx/lib.h"

#define g_sndActive RE_GLOBAL(0x006E1940, u8)


typedef struct Snd3dEmitter {
    u8   unk_00[0x0c];
    f32  pos[3];        // +0x0c
    f32  vel[3];        // +0x18
    u32  unk_24;
    f32  volume;        // +0x28 target volume 0..1
    f32  volumeCur;     // +0x2c clamped down to `volume`, never raised here
} Snd3dEmitter;

// 0058a620: sets position, velocity and volume (0..127 scaled to 0..1) of a 3D emitter under the
// IRQ lock. Returns 1 when the sound system is active, else 0 (nothing written).
u8 __fastcall snd3d_SetEmitter(Snd3dEmitter* emitter, const f32* pos, const f32* vel, u8 volume)
{
    if (!g_sndActive)
        return 0;
    hwDisableIrq();
    emitter->pos[0] = pos[0];
    emitter->pos[1] = pos[1];
    emitter->pos[2] = pos[2];
    emitter->vel[0] = vel[0];
    emitter->vel[1] = vel[1];
    emitter->vel[2] = vel[2];
    emitter->volume = (f32)volume / 127.0f;
    if (emitter->volumeCur > emitter->volume)
        emitter->volumeCur = emitter->volume;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058A620, snd3d_SetEmitter);

// 0058a6b8: true when the emitter's flag 0x10000 (at +8) is set; 0 while the sound system is off.
u8 __fastcall snd3d_IsEmitterLooping(const u8* emitter)
{
    if (!g_sndActive)
        return 0;
    return (*(const u32*)(emitter + 8) & 0x10000) != 0;
}
RE_HOOK(0x0058A6B8, snd3d_IsEmitterLooping);
