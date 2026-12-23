// camera records (src/main/camera.c). 16 cameras per viewport at 0x705520 (stride 0xf8,
// 0xf80 per player); the viewport's active camera is Viewport.camera (0x705004 + vp * 0x12c).
// Field names are from Camera_UpdateChase / Camera_UpdateCraft / Camera_SetupForCraft; the rest
// of the record is not laid out yet. See docs/sim.md "Camera".
#pragma once
#include "main/extern.h"
#include "main/object.h"
#include "main/viewport.h"

#define MAX_CAMERAS 16             // of a viewport (Camera.slot)

enum CameraType {
    CAMTYPE_FIXED  = 0,   // position + Euler
    CAMTYPE_ATTACH = 1,   // copies the follow matrix (cockpit)
    CAMTYPE_EULER  = 2,   // position + Euler, then the offset in view space
    CAMTYPE_CHASE  = 3,   // flies after the follow matrix's offset point at a limited speed
    CAM_HAND_OFF   = 4,   // blends between two other cameras
};
typedef enum CameraType CameraType;

enum CameraMode {
    CAMMODE_FREE    = 0,  // not tied to the craft's course: outside views, free look, cutscenes
    CAMMODE_CHASE_1 = 1,  // behind the craft: turns straight at it, rolls after it by rollRate
    CAMMODE_CHASE_2 = 2,  // behind the craft: with an eulerSrc it takes the craft's rotation as it is
    CAMMODE_COCKPIT = 3,
    CAMMODE_ORBIT   = 4   // turns round the craft (Camera_UpdateOrbit): death views
};
typedef enum CameraMode CameraMode;

enum CameraFlag {
    CAMF_ENABLED    = 0x0001,
    CAMF_LEASH      = 0x0008,   // keep within 2.5 of the pivot point, in front of the pivot
    CAMF_NO_SNAP    = 0x0010,   // no snap to the pivot when it gets 8.75 away
    CAMF_RESPAWN    = 0x0020,   // count respawnTimer down, then Camera_Respawn
    CAMF_TRACKING   = 0x0040,   // Camera_UpdateTracking runs while it is the active one (death views)
    CAMF_FREE_LOOK  = 0x0080,   // dying camera: free look while paused / mission over
    CAMF_EULER_SRC  = 0x0200,   // attach: rebuild the matrix from the follow matrix's Euler angles
    CAMF_NO_SNAP2   = 0x0400,
    CAMF_LOOK_ANGLES = 0x0800,  // attach: view = target matrix * rot(lookYaw, lookPitch)
    CAMF_NO_ROLL    = 0x0002,   // Camera_Update: roll forced to 0
    CAMF_ORBIT_LOCAL = 0x0004,  // mode 4: orbit in the target matrix's space (else world axes)
};
typedef enum CameraFlag CameraFlag;

// One entry of a per-craft camera table (0x5f7810[craft type] points at 16 of them).
// Two per viewport at 0x705140 (g_CameraSlots). Camera_InitSlots (0x461624) is the only code
// that touches them: no reader in the EXE (the address appears once, at 0x461674). Fields are
// named by the values it writes.
typedef struct CameraSlot {
    u32 unk_00;           // +0x00 0
    u32 unk_04;           // +0x04 0
    u8  unk_08;           // +0x08 0
    u8  pad_09[3];
    f32 unk_0c[6];        // +0x0c 0
    f32 unk_24[3];        // +0x24 1.0 each
    f32 unk_30;           // +0x30 0
    f32 unk_34;           // +0x34 1.0
    u8  unk_38[0x20];     // not written
} CameraSlot;
RE_CHECK_LAYOUT(sizeof(CameraSlot) == 0x58, "CameraSlot size");

typedef struct CameraDef {
    u16 mode;             // +0x00 CameraMode
    u16 type;             // +0x02 CameraType
    u16 flags;            // +0x04 CameraFlag
    u16 pad_06;
    f32 speed;            // +0x08 speed, maxSpeed and baseSpeed
    HalVec3 pos;          // +0x0c scaled: start position
    f32 euler[3];         // +0x18 scaled (sic) into Camera.euler; unscaled: lookYaw, lookPitch
                          //       for CAMF_LOOK_ANGLES cameras
    HalVec3 offset;       // +0x24 scaled: offset and offsetAlt
    HalVec3 targetOffset; // +0x30 scaled: targetOffset and lerpFrom
} CameraDef;
RE_CHECK_LAYOUT(sizeof(CameraDef) == 0x3c, "CameraDef size");

// Cockpit look limits by craft type (0x5e8d98): yaw max, pitch min, pitch max (degrees).
typedef struct CockpitLookLimits {
    f32 yawMax;
    f32 pitchMin;
    f32 pitchMax;
} CockpitLookLimits;
#define g_CockpitLookLimits RE_ARRAY(0x005E8D98, CockpitLookLimits)

typedef struct Camera Camera;
struct Camera {
    u16 flags;            // +0x00 CameraFlag
    u16 type;             // +0x02 CameraType
    u16 mode;             // +0x04 CameraMode
    u16 pad_06;
    s32 slot;             // +0x08 index in g_Cameras[viewport] (< 2 for the speeder's look-back zoom)
    s32 viewport;         // +0x0c player / viewport index
    HalVec3 pos;          // +0x10 position the camera moves (chase: integrated each frame)
    f32 euler[3];         // +0x1c yaw, pitch, roll
    HalMatrix view;       // +0x28 view matrix; view.t (+0x4c) is the rendered position
    HalVec3 offset;       // +0x58 target offset in the follow matrix's space
    HalVec3 offsetAlt;    // +0x64 offset blended to by Camera_UpdateCraft (look-back)
    HalMatrix* follow;    // +0x70 matrix the camera follows (player craft orient)
    HalMatrix* target_matrix; // +0x74 "target_matrix": what the view looks at (Camera_Update), also the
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
    f32 unk_b0;           // +0xb0 10.0 after Camera_ResetState; no reader in camera.c
    f32 blockedTimer;     // +0xb4 Camera_UpdateTracking: time the view of the craft is blocked
    f32 groundClearance;  // +0xb8 Camera_GroundClearance keeps the eye this far above the ground
    Camera* blendA;       // +0xbc blend: from camera
    Camera* blendB;       // +0xc0 blend: to camera
    f32 blendTime;        // +0xc4
    f32 blendDuration;    // +0xc8
    f32 blendDelay;       // +0xcc blend runs once this is <= 0
    f32 lookYaw;          // +0xd0 cockpit look / shake orbit angle about Y (degrees)
    f32 lookYawMax;       // +0xd4 |lookYaw| limit (80; cockpit: g_CockpitLookLimits)
    f32 orbitYawRate;     // +0xd8 mode 4: lookYaw change per second (degrees)
    f32 orbitDistRate;    // +0xdc mode 4: restDist change per second (stops at 1.5)
    f32 lookPitch;        // +0xe0 cockpit look angle about X (degrees)
    f32 lookPitchMin;     // +0xe4 (-45; cockpit: g_CockpitLookLimits)
    f32 lookPitchMax;     // +0xe8 (45; cockpit: g_CockpitLookLimits)
    f32 respawnTimer;     // +0xec flag 0x20: Camera_Respawn when it runs out (then 1000)
    const char* respawnRef;   // +0xf0 passed to Camera_Respawn: the cutscene actor's name
    u16 targetRef;        // +0xf4 Obj_MakeRef list of the tracked object (0xffff none);
                          //       Camera_ReleaseTarget frees it
    u16 pad_f6;
};
RE_LAYOUT32(Camera, 0xf8);
RE_CHECK_LAYOUT(offsetof(Camera, view.t) == 0x4c, "Camera.view.t");
_Static_assert(sizeof(void*) != 4 || (offsetof(Camera, minDt) == 0xa4), "Camera.minDt");
_Static_assert(sizeof(void*) != 4 || (offsetof(Camera, lookYaw) == 0xd0), "Camera.lookYaw");
_Static_assert(sizeof(void*) != 4 || (offsetof(Camera, targetRef) == 0xf4), "Camera.targetRef");
_Static_assert(sizeof(void*) != 4 || (offsetof(Camera, groundClearance) == 0xb8), "Camera.groundClearance");

RE_VAR(0x00705520, Camera[1][16], g_Cameras);      // [player][slot]
RE_VAR(0x007064C0, Camera[1][4], g_TrackCameras);  // [viewport][4]: 0 = hand-off blend, 1..3 tracking

static inline Camera* Viewport_ActiveCamera(s32 vp)
{
    return g_Viewports[vp].camera;
}

// 0x0045f109 (camera.c). vp is the viewport record (0x705000 + vp * 0x12c; +4 = active camera).
void __cdecl Camera_Update(void* mv, Camera* cam, f32 dt);

// Decompiled in camera.c.
void __cdecl Camera_UpdateListener(f32 dt);
void __cdecl Camera_SaveListenerPos(void);
void __cdecl Camera_ApplyView(void* viewport, Camera* cam);
void __cdecl Camera_HandOff(s32 v, Camera* src, Camera* dst, HalMatrix* m, f32 duration, f32 delay);
void __cdecl Camera_SetMode(s32 vp, s32 mode, u8 keepView);
void __cdecl Camera_SetPosEuler(Camera* cam, HalVec3* pos, f32* hpr);
void __cdecl Camera_LookAt(HalMatrix* eye, HalMatrix* target, f32* hpr, f32 roll);
void __cdecl Camera_LookAtPoint(HalVec3* eye, HalVec3* target, f32* hpr, f32 roll);
void __cdecl Camera_GroundClearance(Camera* cam);
void __cdecl Camera_ClipToWorld(Camera* cam);
void __cdecl Camera_UpdateOrbit(Camera* cam, f32 dt);
void __cdecl Camera_UpdateFreeLook(Camera* cam, f32 dt);
void __cdecl Camera_Respawn(s32 vp, const char* ref);
void __cdecl Camera_UpdateAll(f32 dt);
void __cdecl Camera_Init(void);
void __cdecl Camera_Frame(f32 dt);
void __cdecl Camera_RenderViews(void);
void __cdecl Camera_UpdateTowView(s32 vp, f32 dt);
void __cdecl Camera_TrackObject(s32 vp, u16 target_id);
void __cdecl Camera_UpdateCutscene(s32 v, Camera* cam);
void __cdecl Camera_StartCutscene(s32 vp, const char* name);
void __cdecl Camera_UpdateCraft(s32 player, f32 camDist, f32 camHeight, HalMatrix* orient, f32 zoom, f32 dt);
void __cdecl Camera_UpdateTracking(Camera* cam, f32 dt);
struct WorldHit;
u16 __cdecl Camera_FindVisibleObject(HalVec3* from, HalVec3* delta, s32 player, u16 list, struct WorldHit* out);
void __cdecl Camera_ReleaseTarget(Camera* cam);
void __cdecl Camera_CheckTarget(Camera* cam);
void __cdecl Camera_LerpPos(HalVec3* out, HalVec3* to, HalVec3* from, f32 t);
void __cdecl Camera_InitSlots(void);
void __cdecl Camera_Setup(s32 v, s32 type, ObjBody* body);
void __cdecl Camera_RestoreMode(s32 vp);
void __cdecl Camera_StartTowCutscene(s32 vp);
void __cdecl Camera_OnRespawn(s32 vp);
void __cdecl Camera_ResetDrawList(void);
s32 __cdecl Camera_SetupAtstPlayer(s32 vp);
void __cdecl Camera_ResetViewport(s32 vp);
void __cdecl Camera_ResetState(Camera* cam);
void __cdecl Camera_SetupForCraft(CameraDef* table, s32 v, ObjBody* body, f32 scale, s32 num);
void __cdecl Camera_UpdateLook(Camera* cam, f32 dt);
void __cdecl Camera_Control(void);
void __cdecl Camera_Switch(s32 vp, s32 slot, u8 keepView);
struct CraftVars;
void __cdecl Camera_StartDeathView(struct CraftVars* craft);
void __cdecl Camera_StartExplodeView(struct CraftVars* craft);
