#pragma once
#include "re/prelude.h"

// Constants of the "scaled" throttle shared by the Falcon, T-16 and TIE Interceptor Control functions
// (each craft inlines the same code with its own literals).
typedef struct ScaledThrottle ScaledThrottle;
struct ScaledThrottle {
    f32 camDist;           // chase distance (also the camera height)
    f32 step;              // brake step and cruise-creep step per frame
    f32 camStep;           // camDist change on brake
    f32 minSpeed;          // x scale
    f32 holdGain;          // target += boost hold time (s) * holdGain
    f32 cruise;            // creep back up to this when no throttle input (x scale)
    f32 maxSpeed;          // x scale
    f32 zoomRange;         // camera zoom = (speed - min) / (zoomRange * scale) + 1
    bool engineGlow;       // [I] drive the boost effect state (Craft_SetSFoil mode 1); not the Interceptor
#ifdef RE_ENHANCEMENTS
    f32 burst;             // speed of the burst on ACT_SPECIAL (Tie_Burst); 0: none
#endif
};
