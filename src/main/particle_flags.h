// ParticleEmitterParams.flags (main/renderfx.h, and the views of it in main/sfx_local.h and Objects/objects.h).
#pragma once

enum {
    PF_TRANSLUCENT = 0x01,
    PF_FOLLOW_ORIENT = 0x02,        // orientation of the object it is attached to
    PF_RANDOM_FLIP = 0x08,
    PF_CLAMP_ANIM = 0x10,
    PF_FRAME_RATE_FIXED = 0x20,     // with PF_CLAMP_ANIM: frame speed is the emitter's fixed rate instead of one loop per life
    PF_CHILD_OBJECT = 0x40,
    PF_CHILD_MODE2 = 0x80,
};
