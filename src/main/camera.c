// Camera system (src/main/camera.c, 0x0045d6ff..0x004659d7). Decompiled from ROGUE SQUADRON.EXE
// v1.0. Only the per-camera follow update is decompiled so far; see docs/sim.md "Camera".
#include "main/camera.h"
RE_VAR_DEF(0x00705000, 0x12c, Viewport[1], g_Viewports);
#include "craft/craft_fn.h"
#include "main/sim.h"
#include <math.h>   // pow (FIX only; the EXE has no pow)
#include "main/game.h"
#include "main/actions.h"
RE_VAR_DEF(0x00704D40, 0x2a0, PlayerState[1], g_Players);

static const char k_cameraFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";

// x87 `fcomp 0.0; test ah,0x40`: C3 is set for 0 and for NaN, so NaN counts as zero.
static inline bool X87IsZero(f32 x)
{
    return !(x < 0.0f || x > 0.0f);
}

static inline bool X87IsZeroVec(const HalVec3* v)
{
    return X87IsZero(v->x) && X87IsZero(v->y) && X87IsZero(v->z);
}

// Chase camera (type 3): moves cam->pos towards the target point (the follow matrix's offset
// point) at cam->speed. The speed is driven towards
//     desired = min(|dist - restDist|, 1) * maxSpeed
// by at most min(|desired - speed|, maxSpeed) * dt per frame, with a dead band; it never exceeds
// desired. Returns `desired`, which the caller needs for the blend camera.
//
// Original quirk (the "camera falls behind" bug): cam->minDt is the smallest dt seen since
// Camera_ResetState (which sets it to 1/30). A frame longer than minDt first moves the camera
// by (dt - minDt) * speed, then runs the speed controller and the rest of the move with minDt;
// minDt itself only ever goes down. The controller step is min(|desired - speed|, maxSpeed) *
// minDt, and steps below 0.01 are dropped. At the 30 Hz the code was written for this is a
// first-order lag (time constant 1 s) with a 0.3 unit/s dead band. Above 30 Hz minDt ratchets
// down to the shortest frame ever seen: the speed then rises (dt / minDt) times slower, and the
// dead band 0.01 / minDt grows until it exceeds maxSpeed - craft speed, at which point the
// camera speed can no longer reach the craft speed and the camera falls further behind every
// second. Speed drops (speed > desired) are immediate, so every slow-down loses ground for good.
static f32 Camera_ChaseStep(Camera* cam, f32* dtInOut)
{
    f32 dt = *dtInOut;
    f32 desired = 0.0f;

    HalMatrix m = *cam->follow;
    HalVec3 off = cam->offset;
    if (!X87IsZeroVec(&off)) {
        HalVec3 p;
        hal_MtxTransformPoint(&m, &off, &p);
        m.t = p;
    }
    HalVec3 target = m.t;

#ifndef RE_FIXES
    if (dt > cam->minDt && !X87IsZero(cam->minDt)) {
        // Move the extra time of this frame at the old speed.
        HalVec3 d = { target.x - cam->pos.x, target.y - cam->pos.y, target.z - cam->pos.z };
        Vec_SafeNormalize(&d);
        cam->pos.x = (dt - cam->minDt) * cam->speed * d.x + cam->pos.x;
        cam->pos.y = (dt - cam->minDt) * cam->speed * d.y + cam->pos.y;
        cam->pos.z = (dt - cam->minDt) * cam->speed * d.z + cam->pos.z;
        cam->view.t = cam->pos;
        dt = cam->minDt;
    }
    cam->minDt = dt;
    const f32 deadBand = 0.01f;
#else
    // FIX (not original): run the speed controller with the real frame time and express the
    // dead band as a rate (0.3 units/s, i.e. 0.01 per frame at 30 Hz). The original ratchets
    // cam->minDt down to the shortest frame ever seen and integrates the controller with it,
    // which makes the camera fall behind the craft at frame rates above 30 Hz (see above).
    // Identical to the original at a steady 30 Hz. RE_FIXES only; without it the original
    // behaviour.
    cam->minDt = dt;
    const f32 deadBand = 0.3f * dt;
#endif

    HalVec3 d = { target.x - cam->pos.x, target.y - cam->pos.y, target.z - cam->pos.z };
    f32 dist = hal_VecLength(&d);
    if (!(dist > 0.01f)) {
        cam->view.t = target;   // close enough: snap
        cam->pos = cam->view.t;
    } else {
        double errAbs = crt_fabs((double)(dist - cam->restDist));
        f32 err = (f32)errAbs;
        if (errAbs > 1.0)
            err = 1.0f;
        desired = err * cam->maxSpeed;
        f32 change = (f32)(crt_fabs((double)(desired - cam->speed)) * (long double)dt);
        long double maxStep = (long double)cam->maxSpeed * dt;
        f32 step = (f32)maxStep;
        if (maxStep > change)
            step = change;
        if (!(step >= deadBand))
            step = 0.0f;
        if (!(desired - cam->speed > 0.0f))
            cam->speed = cam->speed - step;
        else
            cam->speed = cam->speed + step;
        if (cam->speed > desired)
            cam->speed = desired;
        Vec_SafeNormalize(&d);
        cam->pos.x = cam->speed * dt * d.x + cam->pos.x;
        cam->pos.y = cam->speed * dt * d.y + cam->pos.y;
        cam->pos.z = cam->speed * dt * d.z + cam->pos.z;
        cam->view.t = cam->pos;
    }

    // A blend camera heading for this one takes over at the desired speed.
    Camera* active = Viewport_ActiveCamera(cam->viewport);
    if (active->type == CAM_HAND_OFF && active->blendB == cam)
        cam->speed = desired;

    *dtInOut = dt;
    return desired;
}

// 0x0045e03b: per-frame update of one camera (Camera_UpdateAll, Camera_SetMode, Camera_Switch).
// Builds the view matrix by camera type, then applies shake, the pivot leash and snap, and the
// terrain clip. The chase type may shorten dt (original only), and the rest of the function
// (Camera_UpdateOrbit) sees the shortened value.
void __cdecl Camera_UpdateChase(Camera* cam, f32 dt)
{
    if (g_PauseActive != 0)
        return;
    if (g_PlayerDying != 0 && cam->type != CAM_HAND_OFF)
        return;
    if (cam == NULL)
        Assert_Fail("cam != NULL", k_cameraFile, 0x309);

    HalVec3 saved = cam->pos;
    HalVec3 off, p;

    switch (cam->type) {
    case CAMTYPE_FIXED:
        Mtx_FromPosEuler(&cam->view, &cam->pos, cam->euler);
        break;

    case CAMTYPE_ATTACH:
        if (!(cam->flags & CAMF_EULER_SRC)) {
            cam->view = *cam->follow;
        } else {
            Mtx_ToEuler(cam->follow, &cam->pos, cam->euler);   // heading only
            cam->euler[1] = 0.0f;
            cam->euler[2] = 0.0f;
            Mtx_FromPosEuler(&cam->view, &cam->pos, cam->euler);
        }
        if (cam->eulerSrc != NULL) {
            cam->euler[0] = cam->eulerSrc[0];
            cam->euler[1] = cam->eulerSrc[1];
            cam->euler[2] = cam->eulerSrc[2];
            cam->pos = cam->follow->t;
        } else {
            Mtx_ToEuler(&cam->view, &cam->pos, cam->euler);
        }
        off = cam->offset;
        if (!X87IsZeroVec(&off)) {
            hal_MtxTransformPoint(&cam->view, &off, &p);
            cam->view.t = p;
        }
        break;

    case CAMTYPE_EULER:
        off = cam->offset;
        Mtx_FromPosEuler(&cam->view, &cam->pos, cam->euler);
        if (!X87IsZeroVec(&off)) {
            hal_MtxTransformPoint(&cam->view, &off, &p);
            cam->view.t = p;
        }
        break;

    case CAMTYPE_CHASE:
        Camera_ChaseStep(cam, &dt);
        break;

    case CAM_HAND_OFF:
        if (!(cam->blendDelay > 0.0f)) {
            long double tl = (long double)cam->blendTime / cam->blendDuration;
            f32 t = (f32)tl;
            if (tl > 1.0)
                t = 1.0f;
            HalVec3 a = cam->blendA->view.t;
            HalVec3 b = cam->blendB->view.t;
            cam->pos.x = b.x - a.x;
            cam->pos.y = b.y - a.y;
            cam->pos.z = b.z - a.z;
            Vec_AddScaled(&cam->pos, &a, t, &cam->pos);
            cam->view.t = cam->pos;
            if (cam == Viewport_ActiveCamera(cam->viewport))
                Camera_SaveListenerPos();
        }
        break;
    }

    if (cam->mode == CAMMODE_ORBIT)
        Camera_UpdateOrbit(cam, dt);

    if (cam->flags & CAMF_LEASH) {
        // Horizontal forward of the pivot and of the view.
        HalVec3 pf = { cam->target_matrix->m[2], cam->target_matrix->m[5], cam->target_matrix->m[8] };
        pf.y = 0.0f;
        Vec_SafeNormalize(&pf);
        HalVec3 vf = { cam->view.m[2], cam->view.m[5], cam->view.m[8] };
        vf.y = 0.0f;
        Vec_SafeNormalize(&vf);
        if (hal_VecDot(&pf, &vf) >= 0.0f) {
            // Keep within 2.5 of the pivot point.
            hal_MtxTransformPoint(cam->target_matrix, &cam->targetOffset, &p);
            HalVec3 d = { cam->pos.x - p.x, cam->pos.y - p.y, cam->pos.z - p.z };
            if (!X87IsZeroVec(&d) && hal_VecLength(&d) >= 2.5f) {
                Vec_SafeNormalize(&d);
                Vec_AddScaled(&cam->pos, &p, 2.5f, &d);
                cam->view.t = cam->pos;
            }
        } else {
            // Looking against the pivot: undo this frame's move.
            cam->pos = saved;
            cam->view.t = cam->pos;
        }
    }

    if (cam->mode == CAMMODE_FREE && !(cam->flags & CAMF_NO_SNAP) && !(cam->flags & CAMF_NO_SNAP2)) {
        // Snap to the pivot when 8.75 or more away from its point.
        hal_MtxTransformPoint(cam->target_matrix, &cam->targetOffset, &p);
        HalVec3 d = { cam->pos.x - p.x, cam->pos.y - p.y, cam->pos.z - p.z };
        if (!X87IsZeroVec(&d) && hal_VecLength(&d) >= 8.75f) {
            cam->view = *cam->target_matrix;
            cam->pos = cam->view.t;
            Camera_SaveListenerPos();
        }
    }

    Camera_ClipToWorld(cam);
}
RE_HOOK(0x0045E03B, Camera_UpdateChase);

// ---- orientation -----------------------------------------------------------------------------

static const f32 k_radToDeg = 57.29578f;

// rsmath.c helpers called through their EXE addresses, so that camera.c also links into the
// standalone rogue_camfix.dll. In rogue_re.dll both addresses are hooked to src/main/rsmath.c
// (Mtx_SetEulerRot, Euler_Lerp), so the same code runs either way.
RE_FUNC(0x00477D7B, void, __cdecl, Cam_MtxSetEulerRot, (HalMatrix* m, f32 yaw, f32 pitch, f32 roll));
RE_FUNC(0x00477F1A, void, __cdecl, Cam_EulerLerp, (f32* a, f32* b, f32 t, f32* out));

// Angle in degrees between two unit vectors, as the original computes it: 90 - asin(a.b).
// The x87 value (not rounded to f32) is returned; callers compare it before storing.
static long double Camera_AngleBetween(HalVec3* a, HalVec3* b)
{
    f32 s = Math_Asin(hal_VecDot(a, b));
    return 90.0f - (long double)s * k_radToDeg;
}

// view = rot * view, keeping the view position (rot.t is zeroed first).
static void Camera_RotateView(Camera* cam, HalMatrix* rot)
{
    rot->t.x = 0.0f;
    rot->t.y = 0.0f;
    rot->t.z = 0.0f;
    HalVec3 t = cam->view.t;
    hal_MtxMul(rot, &cam->view, &cam->view);
    cam->view.t = t;
}

// Mode 1 applies a fraction of the remaining roll error each frame (Camera.rollRate, or the
// look-back blend timer). The original uses the fraction as is, once per frame, so the view
// rolls in faster the higher the frame rate.
static f32 Camera_PerFrameFraction(f32 k, f32 dt)
{
#ifndef RE_FIXES
    (void)dt;
    return k;
#else
    // FIX (not original): convert the per-frame fraction k (tuned for 30 Hz) to the fraction
    // for a frame of dt seconds, 1 - (1 - k)^(dt * 30), so the roll converges at the same rate
    // in seconds at any frame rate. dt * 30 rounds to exactly 1 in f32 for dt = 1/30, where
    // this returns k (1 - k and 1 - (1 - k) are exact in double for these k).
    f32 frames = dt * 30.0f;
    if (frames == 1.0f)
        return k;
    return (f32)(1.0 - pow(1.0 - (double)k, (double)frames));
#endif
}

// 0x0045f109: orientation of one camera, after Camera_UpdateChase placed it (Camera_UpdateAll,
// Camera_SetMode with dt = 1/30, Camera_Switch, Camera_Attach). vp is the camera's viewport
// record; the blend type writes the camera it finished on into vp+4.
void __cdecl Camera_Update(void* mv, Camera* cam, f32 dt)
{
    if (g_PauseActive != 0)
        return;
    if (mv == NULL || cam == NULL)
        Assert_Fail("mv != NULL && cam != NULL", k_cameraFile, 0x605);

    // (The original also copies cam->euler[2] to a local it never reads.)
    long double tl = (long double)cam->blendTime / cam->blendDuration;
    f32 blendT = (f32)tl;
    if (tl > 1.0)
        blendT = 1.0f;

    if (cam->flags & CAMF_RESPAWN) {
        cam->respawnTimer = cam->respawnTimer - dt;
        if (!(cam->respawnTimer > 0.0f)) {
            if (g_CameraTracking != 0 && cam->slot == 3) {
                g_CameraTracking = 0;
                Camera_Respawn(cam->viewport, NULL);
            } else {
                Camera_Respawn(cam->viewport, cam->respawnRef);
            }
            cam->respawnTimer = 1000.0f;
        }
    }

    if ((g_PauseRequested != 0 || g_MissionOver != 0) && g_PlayerDying != 0 &&
        (cam->flags & CAMF_FREE_LOOK)) {
        Camera_UpdateFreeLook(cam, dt);
        return;
    }

    HalMatrix m;
    HalVec3 off, p;

    switch (cam->type) {
    case CAMTYPE_ATTACH:
        if (cam->target_matrix != NULL) {
            m = *cam->target_matrix;
            off = cam->targetOffset;
            if (!X87IsZeroVec(&off)) {
                hal_MtxTransformPoint(&m, &off, &p);
                m.t = p;
            }
            HalVec3 tpos;
            f32 te[3];
            Mtx_ToEuler(&m, &tpos, te);
            if (!(cam->flags & CAMF_LOOK_ANGLES)) {
                // Look at the target point with the target's roll.
                Camera_LookAt(&cam->view, &m, cam->euler, te[2]);
                Cam_MtxSetEulerRot(&cam->view, cam->euler[0], cam->euler[1], cam->euler[2]);
            } else {
                // Cockpit look: target orientation turned by lookYaw (Y) and lookPitch (X).
                HalVec3 t = cam->view.t;
                cam->view.t.x = 0.0f;
                cam->view.t.y = 0.0f;
                cam->view.t.z = 0.0f;
                HalQuat qy, qx, q;
                hal_QuatFromAxisIndex(&qy, 1, cam->lookYaw);
                hal_QuatFromAxisIndex(&qx, 0, cam->lookPitch);
                hal_QuatMul(&qy, &qx, &q);
                HalMatrix r;
                hal_QuatToMtx(&q, &r);
                hal_MtxMul(&m, &r, &cam->view);
                cam->view.t = t;
            }
        }
        break;

    case CAMTYPE_EULER:
    case CAMTYPE_CHASE:
        if (cam->target_matrix == NULL)
            Assert_Fail("cam->target_matrix != NULL", k_cameraFile, 0x64b);
        m = *cam->target_matrix;
        off = cam->targetOffset;
        hal_MtxTransformPoint(&m, &off, &p);
        m.t = p;

        if (cam->mode == CAMMODE_CHASE_1) {
            HalVec3 fwd, dir, axis;
            HalQuat q;

            // 1. Turn the view straight at the target point (immediate).
            fwd = (HalVec3){ cam->view.m[2], cam->view.m[5], cam->view.m[8] };
            Vec_SafeNormalize(&fwd);
            axis = m.t;
            dir = (HalVec3){ m.t.x - cam->view.t.x, m.t.y - cam->view.t.y, m.t.z - cam->view.t.z };
            Vec_SafeNormalize(&dir);
            hal_VecCross(&axis, &fwd, &dir);
            Vec_SafeNormalize(&axis);
            long double al = Camera_AngleBetween(&fwd, &dir);
            f32 angle = (f32)al;
            if (crt_fabs((double)al) > (double)0.01f) {
                HalMatrix r;
                hal_QuatFromAxisAngle(&q, &axis, angle);
                hal_QuatToMtx(&q, &r);
                Camera_RotateView(cam, &r);
            }

            // 2. Roll error: the view's up vector, swung so the view faces along the target's
            //    forward, against the target's up; signed by the target's forward.
            fwd = (HalVec3){ cam->view.m[2], cam->view.m[5], cam->view.m[8] };
            Vec_SafeNormalize(&fwd);
            HalVec3 tf = { m.m[2], m.m[5], m.m[8] };
            Vec_SafeNormalize(&tf);
            hal_VecCross(&axis, &tf, &fwd);
            Vec_SafeNormalize(&axis);
            al = Camera_AngleBetween(&fwd, &tf);
            hal_QuatFromAxisAngle(&q, &axis, (f32)-al);
            HalVec3 up = { cam->view.m[1], cam->view.m[4], cam->view.m[7] };
            Vec_SafeNormalize(&up);
            HalVec3 swung;
            hal_QuatRotateVector(&q, &up, &swung);
            Vec_SafeNormalize(&swung);
            HalVec3 tu = { m.m[1], m.m[4], m.m[7] };
            Vec_SafeNormalize(&tu);
            angle = (f32)Camera_AngleBetween(&swung, &tu);
            hal_VecCross(&swung, &swung, &tu);
            tf = (HalVec3){ m.m[2], m.m[5], m.m[8] };
            Vec_SafeNormalize(&tf);
            if (!(hal_VecDot(&swung, &tf) >= 0.0f))   // x87: NaN negates too
                angle = -angle;

            // 3. Remove a fraction of the roll error this frame: rollRate normally; with the
            //    roll button held (alt steering or dying) none at all, or the look-back blend
            //    timer while it runs.
            const s32 v = cam->viewport;
            if (!(g_PlayerCtrlFlags[v] & CTRLF_ROLL_BUTTON)) {
                angle = angle * Camera_PerFrameFraction(cam->rollRate, dt);
            } else if ((Ctrl_IsActionDown(v, ACT_VIEW) == 0 ||
                        (!(g_PlayerCtrlFlags[v] & CTRLF_ALT_MODE) && g_PlayerDying == 0)) &&
                       X87IsZero(cam->blendTimer)) {
                angle = angle * Camera_PerFrameFraction(cam->rollRate, dt);
            }
            if ((g_PlayerCtrlFlags[v] & CTRLF_ROLL_BUTTON) && Ctrl_IsActionDown(v, ACT_VIEW) != 0 &&
                ((g_PlayerCtrlFlags[v] & CTRLF_ALT_MODE) || g_PlayerDying != 0) &&
                !X87IsZero(cam->blendTimer) &&
                !(Player_Craft(v)->statusFlags & CRAFTST_OUT_OF_BOUNDS)) {
                angle = Camera_PerFrameFraction(cam->blendTimer / 1.0f, dt) * angle;
            }

            if (crt_fabs((double)angle) > (double)0.01f) {
                axis = (HalVec3){ cam->view.m[2], cam->view.m[5], cam->view.m[8] };
                Vec_SafeNormalize(&axis);
                hal_QuatFromAxisAngle(&q, &axis, angle);
                hal_QuatToMtx(&q, &m);   // (m is not needed after this in mode 1)
                Camera_RotateView(cam, &m);
            }
        } else {
            Camera_LookAt(&cam->view, &m, cam->euler, 0.0f);
            Cam_MtxSetEulerRot(&cam->view, cam->euler[0], cam->euler[1], 0.0f);
        }

        if (cam->eulerSrc != NULL && cam->mode == CAMMODE_CHASE_2) {
            // Take the target's rotation as is.
            for (int i = 0; i < 9; i++)
                cam->view.m[i] = m.m[i];
            Mtx_ToEuler(&cam->view, &cam->pos, cam->euler);
        }
        break;

    case CAM_HAND_OFF:
        if (cam->blendDelay > 0.0f) {
            cam->view = cam->blendA->view;
        } else if (!(blendT >= 1.0f)) {
            Camera* a = cam->blendA;
            Camera* b = cam->blendB;
            if (a->type == CAMTYPE_EULER && b->type == CAMTYPE_EULER && a->target_matrix == b->target_matrix) {
                m = *a->target_matrix;
                off = a->targetOffset;
                if (!X87IsZeroVec(&off)) {
                    hal_MtxTransformPoint(&m, &off, &p);
                    m.t = p;
                }
                Camera_LookAt(&cam->view, &m, cam->euler, cam->euler[2]);
                Cam_MtxSetEulerRot(&cam->view, cam->euler[0], cam->euler[1], cam->euler[2]);
            } else {
                HalVec3 tpos;
                f32 ea[3], eb[3];
                Mtx_ToEuler(&a->view, &tpos, ea);
                Mtx_ToEuler(&b->view, &tpos, eb);
                Cam_EulerLerp(ea, eb, blendT, cam->euler);
                Cam_MtxSetEulerRot(&cam->view, cam->euler[0], cam->euler[1], cam->euler[2]);
            }
        } else {
            // Blend done: the viewport switches to the destination camera.
            cam->flags &= ~CAMF_ENABLED;
            Camera_ReleaseTarget(cam);
            ((Viewport*)mv)->camera = cam->blendB;
            cam->blendA->flags &= ~CAMF_ENABLED;
            Camera_ReleaseTarget(cam->blendA);
        }
        break;

    default:
        Mtx_FromPosEuler(&cam->view, &cam->pos, cam->euler);
        break;
    }

    Mtx_ToEuler(&cam->view, &cam->pos, cam->euler);
    // Roll locked to 0 by flag 2, or by player option 0x40 outside the cockpit view.
    if ((cam->flags & CAMF_NO_ROLL) ||
        ((g_PlayerCtrlFlags[cam->viewport] & CTRLF_NO_FREE_CAMERA) && cam->mode != CAMMODE_COCKPIT && cam->slot <= 4)) {
        cam->euler[2] = 0.0f;
        Cam_MtxSetEulerRot(&cam->view, cam->euler[0], cam->euler[1], cam->euler[2]);
    }
}
RE_HOOK(0x0045F109, Camera_Update);
