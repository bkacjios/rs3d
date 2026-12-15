// simulation: camera records (src/main/camera.c). 16 cameras per viewport at 0x705520 (stride 0xf8,
// 0xf80 per player); the viewport's active camera is Viewport.camera (0x705004 + vp * 0x12c).
// Field names are from Camera_UpdateChase / Camera_UpdateCraft / Camera_SetupForCraft; the rest
// of the record is not laid out yet. See docs/sim.md "Camera".
#pragma once
#include "simulation/extern.h"

enum CameraType {
    CAMTYPE_FIXED  = 0,   // position + Euler
    CAMTYPE_ATTACH = 1,   // copies the follow matrix (cockpit)
    CAMTYPE_EULER  = 2,   // position + Euler, then the offset in view space
    CAMTYPE_CHASE  = 3,   // flies after the follow matrix's offset point at a limited speed
    CAMTYPE_BLEND  = 4,   // blends between two other cameras
};

enum CameraFlag {
    CAMF_ENABLED    = 0x0001,
    CAMF_LEASH      = 0x0008,   // keep within 2.5 of the pivot point, in front of the pivot
    CAMF_NO_SNAP    = 0x0010,   // no snap to the pivot when it gets 8.75 away
    CAMF_EULER_SRC  = 0x0200,   // attach: rebuild the matrix from the follow matrix's Euler angles
    CAMF_NO_SNAP2   = 0x0400,
};

struct Camera {
    u16 flags;            // +0x00 CameraFlag
    u16 type;             // +0x02 CameraType
    u16 mode;             // +0x04 view mode: 1, 2 chase, 3 cockpit, 4 shake
    u16 pad_06;
    s32 unk_08;           // +0x08 (< 2 for the speeder's look-back zoom)
    s32 viewport;         // +0x0c player / viewport index
    HalVec3 pos;          // +0x10 position the camera moves (chase: integrated each frame)
    f32 euler[3];         // +0x1c yaw, pitch, roll
    HalMatrix view;       // +0x28 view matrix; view.t (+0x4c) is the rendered position
    HalVec3 offset;       // +0x58 target offset in the follow matrix's space
    HalVec3 offsetAlt;    // +0x64 offset blended to by Camera_UpdateCraft (look-back)
    HalMatrix* follow;    // +0x70 matrix the camera follows (player craft orient)
    HalMatrix* pivot;     // +0x74 matrix of the leash / snap pivot
    HalVec3 pivotOffset;  // +0x78
    HalVec3 lerpFrom;     // +0x84
    f32* eulerSrc;        // +0x90 attach: Euler angles to use instead of the matrix's
    f32 restDist;         // +0x94 chase: distance from the target point where the camera stops
    f32 speed;            // +0x98 chase: current speed
    f32 maxSpeed;         // +0x9c chase: speed limit (baseSpeed * zoom in mode 1)
    f32 baseSpeed;        // +0xa0
    f32 minDt;            // +0xa4 chase: smallest dt seen since Camera_ResetState (1/30 there)
    f32 blendTimer;       // +0xa8 look-back blend, 0..1 s
    f32 unk_ac;           // +0xac 0.05 / 0.065 / 0.075 by craft type
    u8 unk_b0[0xbc - 0xb0];
    Camera* blendA;       // +0xbc blend: from camera
    Camera* blendB;       // +0xc0 blend: to camera
    f32 blendTime;        // +0xc4
    f32 blendDuration;    // +0xc8
    f32 blendDelay;       // +0xcc blend runs once this is <= 0
    u8 unk_d0[0xf8 - 0xd0];
};
static_assert(sizeof(Camera) == 0xf8, "Camera size");
static_assert(offsetof(Camera, view.t) == 0x4c, "Camera.view.t");
static_assert(offsetof(Camera, minDt) == 0xa4, "Camera.minDt");

#define g_Cameras        (reinterpret_cast<Camera (*)[16]>(0x00705520))   // [player][slot]
#define g_PauseActive    RE_GLOBAL(0x007051F5, u8)

static inline Camera* Viewport_ActiveCamera(s32 vp)
{
    return *reinterpret_cast<Camera**>(0x00705004 + vp * 0x12C);
}

// Still original (camera.c).
RE_FUNC(0x0045D89B, void, __cdecl, Camera_SaveFov, (void));
RE_FUNC(0x0045EB30, void, __cdecl, Camera_ClipToWorld, (Camera* cam));
RE_FUNC(0x0045EEA3, void, __cdecl, Camera_Shake, (Camera* cam, f32 dt));
