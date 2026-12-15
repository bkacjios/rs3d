// Camera system (src/main/camera.c, 0x0045d6ff..0x004659d7). Decompiled from ROGUE SQUADRON.EXE
// v1.0. Only the per-camera follow update is decompiled so far; see docs/sim.md "Camera".
#include "simulation/camera.h"
#include "simulation/craft_fn.h"
#include "simulation/sim.h"

static const char k_cameraFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";

// x87 `fcomp 0.0; test ah,0x40`: C3 is set for 0 and for NaN, so NaN counts as zero.
static inline bool X87IsZero(f32 x)
{
    return !(x < 0.0f || x > 0.0f);
}

static inline bool X87IsZeroVec(const HalVec3& v)
{
    return X87IsZero(v.x) && X87IsZero(v.y) && X87IsZero(v.z);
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
    if (!X87IsZeroVec(off)) {
        HalVec3 p;
        hal_MtxTransformPoint(&m, &off, &p);
        m.t = p;
    }
    HalVec3 target = m.t;

#ifdef RE_ORIGINAL_CAMERA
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
    // Identical to the original at a steady 30 Hz. Build with -DRE_ORIGINAL_CAMERA for the
    // original behaviour.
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
    if (active->type == CAMTYPE_BLEND && active->blendB == cam)
        cam->speed = desired;

    *dtInOut = dt;
    return desired;
}

// 0x0045e03b: per-frame update of one camera (Camera_UpdateAll, Camera_SetMode, Camera_Switch).
// Builds the view matrix by camera type, then applies shake, the pivot leash and snap, and the
// terrain clip. The chase type may shorten dt (original only), and the rest of the function
// (Camera_Shake) sees the shortened value.
void __cdecl Camera_UpdateChase(Camera* cam, f32 dt)
{
    if (g_PauseActive != 0)
        return;
    if (g_PlayerDying != 0 && cam->type != CAMTYPE_BLEND)
        return;
    if (cam == nullptr)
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
        if (cam->eulerSrc != nullptr) {
            cam->euler[0] = cam->eulerSrc[0];
            cam->euler[1] = cam->eulerSrc[1];
            cam->euler[2] = cam->eulerSrc[2];
            cam->pos = cam->follow->t;
        } else {
            Mtx_ToEuler(&cam->view, &cam->pos, cam->euler);
        }
        off = cam->offset;
        if (!X87IsZeroVec(off)) {
            hal_MtxTransformPoint(&cam->view, &off, &p);
            cam->view.t = p;
        }
        break;

    case CAMTYPE_EULER:
        off = cam->offset;
        Mtx_FromPosEuler(&cam->view, &cam->pos, cam->euler);
        if (!X87IsZeroVec(off)) {
            hal_MtxTransformPoint(&cam->view, &off, &p);
            cam->view.t = p;
        }
        break;

    case CAMTYPE_CHASE:
        Camera_ChaseStep(cam, &dt);
        break;

    case CAMTYPE_BLEND:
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
                Camera_SaveFov();
        }
        break;
    }

    if (cam->mode == 4)
        Camera_Shake(cam, dt);

    if (cam->flags & CAMF_LEASH) {
        // Horizontal forward of the pivot and of the view.
        HalVec3 pf = { cam->target->m[2], cam->target->m[5], cam->target->m[8] };
        pf.y = 0.0f;
        Vec_SafeNormalize(&pf);
        HalVec3 vf = { cam->view.m[2], cam->view.m[5], cam->view.m[8] };
        vf.y = 0.0f;
        Vec_SafeNormalize(&vf);
        if (hal_VecDot(&pf, &vf) >= 0.0f) {
            // Keep within 2.5 of the pivot point.
            hal_MtxTransformPoint(cam->target, &cam->targetOffset, &p);
            HalVec3 d = { cam->pos.x - p.x, cam->pos.y - p.y, cam->pos.z - p.z };
            if (!X87IsZeroVec(d) && hal_VecLength(&d) >= 2.5f) {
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

    if (cam->mode == 0 && !(cam->flags & CAMF_NO_SNAP) && !(cam->flags & CAMF_NO_SNAP2)) {
        // Snap to the pivot when 8.75 or more away from its point.
        hal_MtxTransformPoint(cam->target, &cam->targetOffset, &p);
        HalVec3 d = { cam->pos.x - p.x, cam->pos.y - p.y, cam->pos.z - p.z };
        if (!X87IsZeroVec(d) && hal_VecLength(&d) >= 8.75f) {
            cam->view = *cam->target;
            cam->pos = cam->view.t;
            Camera_SaveFov();
        }
    }

    Camera_ClipToWorld(cam);
}
RE_HOOK(0x0045E03B, Camera_UpdateChase);
