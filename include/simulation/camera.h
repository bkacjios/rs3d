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
typedef enum CameraType CameraType;

enum CameraFlag {
    CAMF_ENABLED    = 0x0001,
    CAMF_LEASH      = 0x0008,   // keep within 2.5 of the pivot point, in front of the pivot
    CAMF_NO_SNAP    = 0x0010,   // no snap to the pivot when it gets 8.75 away
    CAMF_RESPAWN    = 0x0020,   // count respawnTimer down, then Camera_Respawn
    CAMF_FREE_LOOK  = 0x0080,   // dying camera: free look while paused / mission over
    CAMF_EULER_SRC  = 0x0200,   // attach: rebuild the matrix from the follow matrix's Euler angles
    CAMF_NO_SNAP2   = 0x0400,
    CAMF_LOOK_ANGLES = 0x0800,  // attach: view = target matrix * rot(lookYaw, lookPitch)
    CAMF_NO_ROLL    = 0x0002,   // Camera_Update: roll forced to 0
};
typedef enum CameraFlag CameraFlag;

typedef struct Camera Camera;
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
    HalMatrix* target;    // +0x74 "target_matrix": what the view looks at (Camera_Update), also the
                          //       leash / snap pivot (Camera_UpdateChase)
    HalVec3 targetOffset; // +0x78 look-at point in the target matrix's space
    HalVec3 lerpFrom;     // +0x84
    f32* eulerSrc;        // +0x90 attach: Euler angles to use instead of the matrix's
    f32 restDist;         // +0x94 chase: distance from the target point where the camera stops
    f32 speed;            // +0x98 chase: current speed
    f32 maxSpeed;         // +0x9c chase: speed limit (baseSpeed * zoom in mode 1)
    f32 baseSpeed;        // +0xa0
    f32 minDt;            // +0xa4 chase: smallest dt seen since Camera_ResetState (1/30 there)
    f32 blendTimer;       // +0xa8 look-back blend, 0..1 s (Camera_UpdateCraft, by dt)
    f32 rollRate;         // +0xac mode 1: fraction of the roll error removed per frame
                          //       (0.05 / 0.065 / 0.075 by craft type)
    u8 unk_b0[0xbc - 0xb0];
    Camera* blendA;       // +0xbc blend: from camera
    Camera* blendB;       // +0xc0 blend: to camera
    f32 blendTime;        // +0xc4
    f32 blendDuration;    // +0xc8
    f32 blendDelay;       // +0xcc blend runs once this is <= 0
    f32 lookYaw;          // +0xd0 cockpit look / shake orbit angle about Y (degrees)
    u8 unk_d4[0xe0 - 0xd4];
    f32 lookPitch;        // +0xe0 cockpit look angle about X (degrees)
    u8 unk_e4[0xec - 0xe4];
    f32 respawnTimer;     // +0xec flag 0x20: Camera_Respawn when it runs out (then 1000)
    s32 respawnRef;       // +0xf0 passed to Camera_Respawn
    void* targetList;     // +0xf4 Camera_ReleaseTarget frees it
};
_Static_assert(sizeof(Camera) == 0xf8, "Camera size");
_Static_assert(offsetof(Camera, view.t) == 0x4c, "Camera.view.t");
_Static_assert(offsetof(Camera, minDt) == 0xa4, "Camera.minDt");
_Static_assert(offsetof(Camera, lookYaw) == 0xd0, "Camera.lookYaw");
_Static_assert(offsetof(Camera, targetList) == 0xf4, "Camera.targetList");

#define g_Cameras        (((Camera (*)[16])(0x00705520)))   // [player][slot]
#define g_PauseActive    RE_GLOBAL(0x007051F5, u8)
#define g_PauseRequested RE_GLOBAL(0x007051F6, u8)
#define g_MissionOver    RE_GLOBAL(0x007064A0, u8)
#define g_CameraTracking RE_GLOBAL(0x0064AEA8, u8)   // tow cable cutscene view active

static inline Camera* Viewport_ActiveCamera(s32 vp)
{
    return *((Camera**)(0x00705004 + vp * 0x12C));
}

// Still original (camera.c).
RE_FUNC(0x0045D89B, void, __cdecl, Camera_SaveFov, (void));
RE_FUNC(0x0045EB30, void, __cdecl, Camera_ClipToWorld, (Camera* cam));
RE_FUNC(0x0045EEA3, void, __cdecl, Camera_Shake, (Camera* cam, f32 dt));
// Sets hpr[0..1] (heading, pitch) to look from eye->t at target->t, hpr[2] = roll.
RE_FUNC(0x0045DBC6, void, __cdecl, Camera_LookAt, (HalMatrix* eye, HalMatrix* target, f32* hpr, f32 roll));
RE_FUNC(0x0045F0D1, void, __cdecl, Camera_ReleaseTarget, (Camera* cam));
RE_FUNC(0x0045FD56, void, __cdecl, Camera_UpdateFreeLook, (Camera* cam, f32 dt));
RE_FUNC(0x004642DB, void, __cdecl, Camera_Respawn, (s32 vp, s32 ref));

// 0x0045f109 (camera.cpp). vp is the viewport record (0x705000 + vp * 0x12c; +4 = active camera).
void __cdecl Camera_Update(void* vp, Camera* cam, f32 dt);
