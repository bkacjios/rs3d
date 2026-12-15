// Camera system, part 2 (src/main/camera.c in the original, 0x0045d6ff..0x004645a1): the
// helpers around the per-camera update. Kept apart from camera.c so that the standalone chase
// camera fix (rogue_camfix.dll, which links camera.c alone) still hooks only the camera update;
// tools/camfix/orig_math.c forwards the helpers camera.c calls to the EXE there.
#include "simulation/camera.h"
#include "simulation/craft_fn.h"
#include "simulation/sim.h"

static const char k_cameraFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";

#define g_ListenerPrevPos  RE_GLOBAL(0x0064ADE0, HalVec3)   // Camera_UpdateListener: last position
#define g_ListenerPos      RE_GLOBAL(0x00707A80, HalVec3)
#define g_DrawPlayerList   RE_GLOBAL(0x007051F8, s32)      // 1: draw into g_AltViewport
#define g_AltViewport      RE_GLOBAL(0x007064A8, u8*)      // viewport-like record used instead
#define g_CurrentLevelId   RE_GLOBAL(0x00704264, u32)
#define g_LoopModeCam      RE_GLOBAL(0x00704D28, u32)
#define g_LoopEventsCam    RE_GLOBAL(0x00704D38, u32)
#define g_CutsceneCamName  RE_GLOBAL(0x0064AF08, const char*)
#define g_TowCutsceneName  RE_GLOBAL(0x005F7834, const char*)   // "@cable_cam"
#define g_CraftCameraTables RE_ARRAY(0x005F7810, void*)        // [craft type] Camera_SetupForCraft table
// Two 0x58-byte records per viewport at 0x705140 (purpose unknown; Camera_InitSlots resets them).
#define g_CameraSlots      ((u8*)0x00705140)

RE_FUNC(0x0059E160, double, __cdecl, cam_fabs, (double x));
RE_FUNC(0x00568020, f32, __stdcall, cam_Asin, (f32 x));   // Math_Asin (radians)
RE_FUNC(0x00477A9B, void, __cdecl, cam_AddScaled, (HalVec3* out, HalVec3* a, f32 s, HalVec3* b));   // Vec_AddScaled
RE_FUNC(0x004C8BA0, f32, __cdecl, cam_GetHeight, (f32 x, f32 z, void* cache, WorldHit* out));      // World_GetHeight
void __cdecl Camera_UpdateChase(Camera* cam, f32 dt);   // camera.c

#define g_ListenerVel      RE_GLOBAL(0x00707AC0, HalVec3)
#define g_ListenerHeading  RE_GLOBAL(0x00707AA0, HalVec3)
#define g_ListenerUp       RE_GLOBAL(0x00707AB0, HalVec3)
#define g_AudioListener    ((void*)0x0064AD58)   // SND_LISTENER (audio)
RE_FUNC(0x0058AEB7, u32, __fastcall, cam_sndUpdateListener, (void* li, HalVec3* pos, HalVec3* vel, HalVec3* heading,
                                                              HalVec3* up, u8 vol));   // sndUpdateListener

// 0x0045d6ff: the 3D sound listener follows viewport 0's camera. Its velocity is the position
// change over dt, scaled down to 37.5 when faster. Heading is the view's third column, up
// the negated second column (world y points down).
void __cdecl Camera_UpdateListener(f32 dt)
{
    Camera* cam = Viewport_ActiveCamera(0);
    g_ListenerPos = cam->view.t;
    if (dt > 0.0f) {
        g_ListenerVel.x = (g_ListenerPos.x - g_ListenerPrevPos.x) / dt;
        g_ListenerVel.y = (g_ListenerPos.y - g_ListenerPrevPos.y) / dt;
        g_ListenerVel.z = (g_ListenerPos.z - g_ListenerPrevPos.z) / dt;
    } else {
        g_ListenerVel.z = 0.0f;
        g_ListenerVel.y = g_ListenerVel.z;
        g_ListenerVel.x = g_ListenerVel.y;
    }
    f32 speed = hal_VecLength(&g_ListenerVel);
    if (speed > 37.5f) {
        speed = speed / 0.75f;
        g_ListenerVel.x = 50.0f / speed * g_ListenerVel.x;
        g_ListenerVel.y = 50.0f / speed * g_ListenerVel.y;
        g_ListenerVel.z = 50.0f / speed * g_ListenerVel.z;
    }
    g_ListenerPrevPos = g_ListenerPos;
    g_ListenerHeading.x = cam->view.m[2];
    g_ListenerHeading.y = cam->view.m[5];
    g_ListenerHeading.z = cam->view.m[8];
    g_ListenerUp.x = -cam->view.m[1];
    g_ListenerUp.y = -cam->view.m[4];
    g_ListenerUp.z = -cam->view.m[7];
    cam_sndUpdateListener(g_AudioListener, &g_ListenerPos, &g_ListenerVel, &g_ListenerHeading,
                          &g_ListenerUp, 0x7f);
}
RE_HOOK(0x0045D6FF, Camera_UpdateListener);

// 0x0045d89b (was Camera_SaveFov): the 3D sound listener jumps to viewport 0's camera (no
// velocity from the jump in Camera_UpdateListener).
void __cdecl Camera_SaveListenerPos(void)
{
    Camera* cam = Viewport_ActiveCamera(0);
    g_ListenerPrevPos.x = cam->view.t.x;
    g_ListenerPos.x = g_ListenerPrevPos.x;
    g_ListenerPrevPos.y = cam->view.t.y;
    g_ListenerPos.y = g_ListenerPrevPos.y;
    g_ListenerPrevPos.z = cam->view.t.z;
    g_ListenerPos.z = g_ListenerPrevPos.z;
}
RE_HOOK(0x0045D89B, Camera_SaveListenerPos);

// 0x0045d8f0 (was Camera_SetTargets): hand the view over from one camera to another. Tracking
// camera 0 becomes a blend (CAM_HAND_OFF) camera from src to dst over duration seconds after
// delay; m is its look-at matrix. dst starts from src's view at its base speed.
void __cdecl Camera_HandOff(s32 vp, Camera* src, Camera* dst, HalMatrix* m, f32 duration, f32 delay)
{
    if (src == dst)
        return;
    if (vp < 0 || vp >= 1 || src == NULL || dst == NULL)
        Assert_Fail("(0 <= v) && (v < MAX_VIEWPORTS) && src != NULL && dst != NULL", k_cameraFile, 0x446);
    if (src->type == CAMTYPE_BLEND || dst->type == CAMTYPE_BLEND)
        Assert_Fail("(src->type != CAM_HAND_OFF) && (dst->type != CAM_HAND_OFF)", k_cameraFile, 0x44a);
    Camera* hand = &g_TrackCameras[vp][0];
    hand->flags |= CAMF_ENABLED;
    hand->type = CAMTYPE_BLEND;
    hand->blendA = src;
    hand->blendB = dst;
    hand->blendTime = 0.0f;
    hand->blendDuration = duration;
    hand->blendDelay = delay;
    hand->target = m;
    if (g_DrawPlayerList == 1) {
        *(Camera**)(g_AltViewport + 4) = hand;
        *(Camera**)(0x00705004 + vp * 0x12C) = hand;
    } else {
        *(Camera**)(0x00705004 + vp * 0x12C) = hand;
    }
    hand->view = src->view;
    hand->pos = src->pos;
    hand->euler[0] = src->euler[0];
    hand->euler[1] = src->euler[1];
    hand->euler[2] = src->euler[2];
    src->flags |= CAMF_ENABLED;
    dst->flags |= CAMF_ENABLED;
    dst->view = src->view;
    dst->pos = dst->view.t;
    dst->speed = dst->baseSpeed;
    dst->maxSpeed = dst->baseSpeed;
    *(Camera**)(0x00705004 + vp * 0x12C) = hand;
    Camera_SaveListenerPos();
}
RE_HOOK(0x0045D8F0, Camera_HandOff);

// 0x0045de4d: switch the viewport to camera slot mode at once. A blend camera releases both
// of its cameras. With keepView the new camera starts from the old one's view. One 1/30 s
// update places it; in the cockpit view (mode 3) the cockpit object gets an update too.
void __cdecl Camera_SetMode(s32 vp, s32 mode, u8 keepView)
{
    Camera* old = Viewport_ActiveCamera(vp);
    Camera* cam = &g_Cameras[vp][mode];
    if (old == cam)
        return;
    old->flags &= ~CAMF_ENABLED;
    if (old->type == CAMTYPE_BLEND) {
        Camera_ReleaseTarget(old->blendA);
        old->blendA->flags &= ~CAMF_ENABLED;
        Camera_ReleaseTarget(old->blendB);
        old->blendB->flags &= ~CAMF_ENABLED;
    }
    Camera_ReleaseTarget(old);
    *(Camera**)(0x00705004 + vp * 0x12C) = cam;
    cam->flags |= CAMF_ENABLED;
    if (keepView) {
        cam->view = old->view;
        cam->pos = cam->view.t;
    }
    cam->speed = cam->baseSpeed;
    cam->maxSpeed = cam->baseSpeed;
    Camera_UpdateChase(cam, 1.0f / 30.0f);
    Camera_Update((void*)(0x00705000 + cam->viewport * 0x12C), cam, 1.0f / 30.0f);
    Camera_SaveListenerPos();
    if (Viewport_ActiveCamera(vp)->mode == 3 && Player_Craft(vp)->cockpitId != 0xffff) {
        f32 dt = 1.0f / 30.0f;
        msg_SendToList(Player_Craft(vp)->cockpitId, MSG_UPDATE, &dt);
    }
}
RE_HOOK(0x0045DE4D, Camera_SetMode);

// 0x0045daf0: make cam the viewport's camera and build the view matrix (+0x2c) from it.
void __cdecl Camera_ApplyView(void* viewport, Camera* cam)
{
    if (cam == NULL)
        Assert_Fail("cam != NULL", k_cameraFile, 0x499);
    if (g_DrawPlayerList == 1)
        *(Camera**)(g_AltViewport + 4) = cam;
    else
        *(Camera**)(0x00705004 + cam->viewport * 0x12C) = cam;
    hal_MtxInverse((HalMatrix*)((u8*)viewport + 0x2c), &cam->view);
}
RE_HOOK(0x0045DAF0, Camera_ApplyView);

// 0x0045db4f
void __cdecl Camera_SetPosEuler(Camera* cam, HalVec3* pos, f32* hpr)
{
    if (cam == NULL || pos == NULL || hpr == NULL)
        Assert_Fail("cam != NULL && pos != NULL && hpr != NULL", k_cameraFile, 0x4ad);
    Mtx_FromPosEuler(&cam->view, pos, hpr);
    cam->pos = *pos;
    cam->euler[0] = hpr[0];
    cam->euler[1] = hpr[1];
    cam->euler[2] = hpr[2];
}
RE_HOOK(0x0045DB4F, Camera_SetPosEuler);

// 0x0045dbc6: hpr = heading, pitch from eye to target, and roll (always written).
void __cdecl Camera_LookAt(HalMatrix* eye, HalMatrix* target, f32* hpr, f32 roll)
{
    if (eye == NULL)
        Assert_Fail("eye != NULL", k_cameraFile, 0x4ba);
    if (target == NULL)
        Assert_Fail("target != NULL", k_cameraFile, 0x4bb);
    if (hpr == NULL)
        Assert_Fail("hpr != NULL", k_cameraFile, 0x4bc);
    if (cam_fabs(roll) > 180.0)
        Assert_Fail("RS_ABSLE(roll,180)", k_cameraFile, 0x4bd);
    HalVec3 d = {target->t.x - eye->t.x, target->t.y - eye->t.y, target->t.z - eye->t.z};
    f32 len = hal_VecLength(&d);
    hpr[2] = roll;
    if (len > 0.0001f) {
        d.x = 1.0f / len * d.x;
        d.y = 1.0f / len * d.y;
        d.z = 1.0f / len * d.z;
        hpr[1] = cam_Asin(d.y) * 57.29578f;
        hpr[0] = Math_Atan2(-d.x, d.z) * 57.29578f;
    }
}
RE_HOOK(0x0045DBC6, Camera_LookAt);

// 0x0045dd0c (was Camera_LookAtEx): as Camera_LookAt for two points; roll is only written when
// the points are apart.
void __cdecl Camera_LookAtPoint(HalVec3* eye, HalVec3* target, f32* hpr, f32 roll)
{
    if (eye == NULL)
        Assert_Fail("eye != NULL", k_cameraFile, 0x4d9);
    if (target == NULL)
        Assert_Fail("target != NULL", k_cameraFile, 0x4da);
    if (hpr == NULL)
        Assert_Fail("hpr != NULL", k_cameraFile, 0x4db);
    if (cam_fabs(roll) > 180.0)
        Assert_Fail("RS_ABSLE(roll,180)", k_cameraFile, 0x4dc);
    HalVec3 d = {target->x - eye->x, target->y - eye->y, target->z - eye->z};
    f32 len = hal_VecLength(&d);
    if (len > 0.0001f) {
        d.x = 1.0f / len * d.x;
        d.y = 1.0f / len * d.y;
        d.z = 1.0f / len * d.z;
        hpr[1] = cam_Asin(d.y) * 57.29578f;
        hpr[2] = roll;
        hpr[0] = Math_Atan2(-d.x, d.z) * 57.29578f;
    }
}
RE_HOOK(0x0045DD0C, Camera_LookAtPoint);

// 0x0045edf0: keep the eye groundClearance above the ground (y points down), except on level 10
// and in the cockpit view (mode 3). The original returns nothing useful (it computes an unused
// distance to the ground point).
void __cdecl Camera_GroundClearance(Camera* cam)
{
    if (g_CurrentLevelId == 10 || cam->mode == 3)
        return;
    WorldHit hit;
    f32 h = cam_GetHeight(cam->view.t.x, cam->view.t.z, (void*)0x007064A4, &hit);
    f32 above = h - cam->view.t.y;
    if (!(above >= cam->groundClearance)) {   // x87: NaN counts as too low
        cam->view.t.y = hit.pos.y - cam->groundClearance;
        cam->pos.y = cam->view.t.y;
    }
}
RE_HOOK(0x0045EDF0, Camera_GroundClearance);

// 0x0045f0d1
void __cdecl Camera_ReleaseTarget(Camera* cam)
{
    if (cam->targetRef != 0xffff) {
        List_Free(cam->targetRef);
        cam->targetRef = 0xffff;
    }
}
RE_HOOK(0x0045F0D1, Camera_ReleaseTarget);

// 0x00461223: a camera whose tracked object is gone becomes a fixed camera.
void __cdecl Camera_CheckTarget(Camera* cam)
{
    if (cam->targetRef != 0xffff && Ref_GetId(cam->targetRef) == 0xffff) {
        cam->type = CAMTYPE_FIXED;
        cam->mode = 0;
        Camera_ReleaseTarget(cam);
    }
}
RE_HOOK(0x00461223, Camera_CheckTarget);

// 0x004615d7: out = from + t * (to - from).
void __cdecl Camera_LerpPos(HalVec3* out, HalVec3* to, HalVec3* from, f32 t)
{
    HalVec3 d = {to->x - from->x, to->y - from->y, to->z - from->z};
    cam_AddScaled(out, from, t, &d);
}
RE_HOOK(0x004615D7, Camera_LerpPos);

// 0x00461624
void __cdecl Camera_InitSlots(void)
{
    for (s32 vp = 0; vp < 1; vp++) {
        for (s32 i = 0; i < 2; i++) {
            u32* r = (u32*)(g_CameraSlots + i * 0x58 + vp * 0xb0);
            r[0] = 0;
            r[1] = 0;
            *(u8*)&r[2] = 0;
            for (s32 k = 3; k <= 8; k++)
                r[k] = 0;
            ((f32*)r)[11] = 1.0f;
            ((f32*)r)[10] = 1.0f;
            ((f32*)r)[9] = 1.0f;
            r[12] = 0;
            ((f32*)r)[13] = 1.0f;
        }
    }
}
RE_HOOK(0x00461624, Camera_InitSlots);

// 0x00462882 (was Camera_Attach): leave the special view in slot 13 and go back to the craft's
// camera mode (CraftVars.cameraMode), blending from the current camera.
void __cdecl Camera_RestoreMode(s32 vp)
{
    Camera* cam = &g_Cameras[vp][13];
    cam->flags |= CAMF_NO_SNAP2;
    *(Camera**)(0x00705004 + vp * 0x12C) = cam;
    Camera_Update((void*)(0x00705000 + vp * 0x12C), cam, 0.0f);
    Camera* to = &g_Cameras[vp][Player_Craft(vp)->cameraMode];
    if (Player_Craft(to->viewport)->craftType == 8)
        Camera_SetMode(vp, to->slot, 0);
    else
        Camera_HandOff(vp, Viewport_ActiveCamera(vp), to, &Player_Craft(vp)->orient, 1.0f, 1.0f);
}
RE_HOOK(0x00462882, Camera_RestoreMode);

// 0x00462e52: the 16 cameras of a viewport from the craft type's table (offsets scaled by 3/64).
void __cdecl Camera_Setup(s32 vp, s32 craftType, ObjBody* body)
{
    if (vp < 0 || vp >= 1)
        Assert_Fail("(0 <= v) && (v < MAX_VIEWPORTS)", k_cameraFile, 0xd88);
    if (craftType >= 9)
        Assert_Fail("type < MAX_PLAYER_CRAFTS", k_cameraFile, 0xd89);
    Camera_SetupForCraft(g_CraftCameraTables[craftType], vp, body, 0.046875f,
                         Player_Craft(vp)->cameraMode);
}
RE_HOOK(0x00462E52, Camera_Setup);

// 0x00463a47: request the tow-cable cutscene camera ("@cable_cam", loop event 0x40) unless the
// camera is the snapping kind (flag 0x10) outside view 3.
void __cdecl Camera_StartTowCutscene(s32 vp)
{
    if (g_LoopModeCam != 0)
        return;
    Camera* cam = Viewport_ActiveCamera(vp);
    if ((cam->flags & CAMF_NO_SNAP) && cam->slot != 3)
        return;
    g_CameraTracking = 1;
    g_CutsceneCamName = g_TowCutsceneName;
    g_LoopEventsCam |= 0x40;
}
RE_HOOK(0x00463A47, Camera_StartTowCutscene);

// 0x0046444d: after a respawn, rebuild the viewport's cameras for the craft.
void __cdecl Camera_OnRespawn(s32 vp)
{
    Camera* cam = Viewport_ActiveCamera(vp);
    cam->flags &= ~CAMF_ENABLED;
    Camera_ReleaseTarget(Viewport_ActiveCamera(vp));
    Camera_Setup(vp, Player_Craft(vp)->craftType, &Player_Craft(vp)->body);
}
RE_HOOK(0x0046444D, Camera_OnRespawn);

// 0x004644c2: clear the per-frame draw lists of the viewports (or of g_AltViewport).
void __cdecl Camera_ResetDrawList(void)
{
    if (g_DrawPlayerList == 1) {
        u8* v = g_AltViewport;
        *(u32*)(v + 0x08) = 0;
        *(u32*)(v + 0x14) = 0;
        *(u32*)(v + 0x10) = 0;
        *(u32*)(v + 0x70) = 0;
        *(u32*)(v + 0x6c) = 0;
        *(u32*)(v + 0x68) = 0;
        *(u32*)(v + 0x64) = 0;
        return;
    }
    for (s32 i = 0; i < 1; i++) {
        u8* v = (u8*)(0x00705000 + i * 0x12C);
        *(u32*)(v + 0x08) = 0;
        *(u32*)(v + 0x14) = 0;
        *(u32*)(v + 0x10) = 0;
        *(u32*)(v + 0x70) = 0;
        *(u32*)(v + 0x6c) = 0;
        *(u32*)(v + 0x68) = 0;
        *(u32*)(v + 0x64) = 0;
    }
}
RE_HOOK(0x004644C2, Camera_ResetDrawList);

RE_FUNC(0x0046FA6C, void*, __cdecl, cam_LoadPackage, (const char* path, void* mask, u32 flags, u32 size));   // Model_LoadPackage
RE_FUNC(0x0059E470, int, __cdecl, cam_sprintf, (char* dst, const char* fmt, ...));
#define PlayerAtst_Handler ((void*)0x004783A7)
#define Cockpit_HandlerFn  ((void*)0x0040D762)

// 0x00462421 (was Camera_LoadCockpitModel): with progress bit 0x8000 (AT-ST cheat), outside
// levels 10, 15 and 0x11, the player gets the AT-ST walker ("imp_stuff/atst_hi") and an X-wing
// cockpit object instead of the craft: craftSel = 0, cockpit object id in CraftVars.cockpitId.
// Returns nonzero when the caller must not create the usual craft. Quirk: the return values come
// from camera slot 0's index (always 0): 0, 0, and 1 when the walker was made.
s32 __cdecl Camera_SetupAtstPlayer(s32 vp)
{
    u32 slot0 = (u32)g_Cameras[vp][0].slot;
    if (!(g_GameInfoFlags3 & 0x8000))
        return slot0 & 0x100;
    if (g_CurrentLevelId == 10 || g_CurrentLevelId == 0xf || g_CurrentLevelId == 0x11)
        return slot0 & 0x10;
    CraftVars* cv = Player_Craft(vp);
    char path[80];
    u32 params[8];
    cv->craftSel = 0;
    cam_sprintf(path, "imp_stuff/atst_hi");
    cam_LoadPackage(path, NULL, 0, 0);
    params[0] = 0;
    Obj_Create(PlayerAtst_Handler, params, 2, 100);
    cam_sprintf(path, "pl_crafts/c_xwg");
    cam_LoadPackage(path, NULL, 0, 0);
    cv->cockpitId = Obj_Create(Cockpit_HandlerFn, params, 4, 100);
    return (g_Cameras[vp][0].slot & 8) == 0;
}
RE_HOOK(0x00462421, Camera_SetupAtstPlayer);

#define g_CamDefaultMtx   ((HalMatrix*)0x005F8468)           // identity: default follow/target
#define g_TowCamObj       RE_GLOBAL(0x005F7838, u16)
#define g_CamCutsceneMtx  RE_GLOBAL(0x0064AE78, HalMatrix)

// 0x0046253d: reset the 16 cameras and the 4 tracking cameras of a viewport; slot 2 becomes
// the active camera.
void __cdecl Camera_ResetViewport(s32 vp)
{
    *(Camera**)(0x00705004 + vp * 0x12C) = &g_Cameras[vp][2];   // 0x705710 = slot 2
    for (s32 i = 0; i < 16; i++) {
        Camera* cam = &g_Cameras[vp][i];
        cam->slot = i;
        cam->viewport = vp;
        Camera_ResetState(cam);
    }
    for (s32 i = 0; i < 4; i++) {
        Camera* cam = &g_TrackCameras[vp][i];
        cam->slot = i;
        cam->viewport = vp;
        Camera_ResetState(cam);
        cam->flags = CAMF_NO_SNAP;
    }
    Camera_SaveListenerPos();
    g_CameraTracking = 0;
    g_TowCamObj = 0xffff;
    hal_MtxIdentity(&g_CamCutsceneMtx);
}
RE_HOOK(0x0046253D, Camera_ResetViewport);

// 0x00462633
void __cdecl Camera_ResetState(Camera* cam)
{
    cam->type = 0;
    cam->mode = 0;
    cam->flags = 0;
    hal_MtxIdentity(&cam->view);
    cam->offset = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->offsetAlt = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->targetOffset = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->lerpFrom = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->pos = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->euler[0] = 0.0f;
    cam->euler[1] = 0.0f;
    cam->euler[2] = 0.0f;
    cam->follow = g_CamDefaultMtx;
    cam->target = g_CamDefaultMtx;
    cam->eulerSrc = NULL;
    cam->restDist = 0.0f;
    cam->speed = 0.0f;
    cam->maxSpeed = 0.0f;
    cam->baseSpeed = 0.0f;
    cam->blendA = &g_Cameras[0][0];
    cam->blendB = &g_Cameras[0][0];
    cam->blendTime = 0.0f;
    cam->blendDuration = 1.0f;
    cam->blendDelay = 0.0f;
    cam->lookYaw = 0.0f;
    cam->orbitYawRate = 0.0f;
    cam->lookPitch = 0.0f;
    cam->orbitDistRate = 0.0f;
    cam->lookYawMax = 80.0f;
    cam->lookPitchMin = -45.0f;
    cam->lookPitchMax = 45.0f;
    cam->minDt = 1.0f / 30.0f;
    cam->blendTimer = 0.0f;
    cam->rollRate = 0.075f;
    cam->unk_b0 = 10.0f;
    cam->respawnTimer = 0.0f;
    cam->targetRef = 0xffff;
    cam->respawnRef = 0;
    cam->unk_b4 = 0.0f;
    cam->groundClearance = 0.3515625f;
}
RE_HOOK(0x00462633, Camera_ResetState);

// 0x0046296c: fill the 16 cameras of a viewport from a craft's camera table, distances scaled
// by scale (3/64 from Camera_Setup). body and num are unused (num is only range-checked).
// Attach cameras follow the craft matrix (the cockpit, mode 3, looks within the craft's look
// limits and has no target); chase cameras start 1/4 of the table position from the craft.
void __cdecl Camera_SetupForCraft(CameraDef* table, s32 vp, ObjBody* body, f32 scale, s32 num)
{
    (void)body;
    Camera_ResetViewport(vp);
    if (table == NULL)
        Assert_Fail("table != NULL", k_cameraFile, 0xcf8);
    if (vp < 0)
        Assert_Fail("0 <= v", k_cameraFile, 0xcf9);
    if (vp >= 1)
        Assert_Fail("v < MAX_VIEWPORTS", k_cameraFile, 0xcfa);
    if (num < 0)
        Assert_Fail("0 <= num", k_cameraFile, 0xcfb);
    if (num >= 16)
        Assert_Fail("num < MAX_CAMERAS", k_cameraFile, 0xcfc);
    CraftVars* cv = Player_Craft(vp);
    for (s32 i = 0; i < 16; i++, table++) {
        Camera* cam = &g_Cameras[vp][i];
        cam->mode = table->mode;
        cam->type = table->type;
        cam->flags = table->flags;
        cam->maxSpeed = table->speed;
        cam->baseSpeed = table->speed;
        cam->speed = table->speed;
        Vec_Scale(&cam->pos, scale, &table->pos);
        cam->view.t = cam->pos;
        Vec_Scale((HalVec3*)cam->euler, scale, (HalVec3*)table->euler);
        Vec_Scale(&cam->offset, scale, &table->offset);
        Vec_Scale(&cam->offsetAlt, scale, &table->offset);
        Vec_Scale(&cam->targetOffset, scale, &table->targetOffset);
        Vec_Scale(&cam->lerpFrom, scale, &table->targetOffset);
        HalVec3 local, p;
        if (cam->type == CAMTYPE_ATTACH) {
            cam->follow = &cv->orient;
            if (cam->mode == 3) {
                cam->target = NULL;
                cam->lookYawMax = g_CockpitLookLimits[cv->craftType].yawMax;
                cam->lookPitchMin = g_CockpitLookLimits[cv->craftType].pitchMin;
                cam->lookPitchMax = 5.0f;
            } else {
                cam->target = &cv->orient;
            }
            cam->eulerSrc = cv->eulerCopy;
            cam->view = *cam->follow;
            local = cam->offset;
            hal_MtxTransformPoint(&cam->view, &local, &p);
            cam->view.t = p;
            cam->pos = p;
            if (cam->flags & CAMF_LOOK_ANGLES) {
                cam->lookYaw = table->euler[0];
                cam->lookPitch = table->euler[1];
            }
        } else if (cam->type == CAMTYPE_EULER || cam->type == CAMTYPE_CHASE) {
            if (cam->mode == 2)
                cam->eulerSrc = cv->eulerCopy;
            cam->speed = cam->maxSpeed;
            cam->follow = &cv->orient;
            cam->target = &cv->orient;
            cam->view = *cam->target;
            Vec_Scale(&local, 0.25f, &table->pos);
            hal_MtxTransformPoint(&cam->view, &local, &p);
            cam->view.t = p;
            cam->pos = p;
        } else {
            cam->target = g_CamDefaultMtx;
        }
        if (cv->craftType == 3)
            cam->rollRate = 0.05f;
        else if (cv->craftType == 4)
            cam->rollRate = 0.065f;
        else
            cam->rollRate = 0.075f;
        Camera_ClipToWorld(cam);
    }
    Camera_RestoreMode(vp);
    Camera_SaveListenerPos();
    g_CameraTracking = 0;
    g_TowCamObj = 0xffff;
    hal_MtxIdentity(&g_CamCutsceneMtx);
}
RE_HOOK(0x0046296C, Camera_SetupForCraft);

u8 __cdecl Secondary_GetAmmo(void);         // xwing.c
u8 __cdecl Ctrl_IsAxisActive(s32 device, s32 axis);   // controller.c
u8 __cdecl Secondary_IsType4Active(void);   // xwing.c

// True while the player looks around: the look modifier (action 3) with the stick off centre,
// the look keys (actions 0x16..0x19) or the look axes (3, 4) of either device.
static bool Camera_LookInput(s32 vp)
{
    return (Ctrl_IsActionDown(vp, 3) && (g_CtrlAxes[vp][1] != 0.0f || g_CtrlAxes[vp][0] != 0.0f)) ||
           Ctrl_IsActionDown(0, 0x16) || Ctrl_IsActionDown(0, 0x17) ||
           Ctrl_IsActionDown(0, 0x18) || Ctrl_IsActionDown(0, 0x19) ||
           Ctrl_IsAxisActive(0, 3) || Ctrl_IsAxisActive(1, 3) ||
           Ctrl_IsAxisActive(0, 4) || Ctrl_IsAxisActive(1, 4);
}

// 0x0046078c (was Camera_UpdateCockpit): look around from an attach or chase camera (modes
// 1..3). lookYaw/lookPitch follow the stick (with action 3) at 90 deg/s, the look axes at
// 90 deg/s or the look keys at 45 deg/s, within the look limits; with the auto-centre option
// (g_PlayerCtrlFlags 0x200) or outside the cockpit they spring back at 90 deg/s when released.
// Slots 14 and 15 are the fixed left/right cockpit looks. The cockpit view is the craft matrix
// turned by yaw and pitch; the other views turn their own matrix by yaw (not while paused).
void __cdecl Camera_UpdateLook(Camera* cam, f32 dt)
{
    if (cam->flags & CAMF_LOOK_ANGLES)
        return;
    s32 vp = cam->viewport;
    CraftVars* cv = Player_Craft(vp);
    if (cam->mode == 3) {
        cam->lookYawMax = g_CockpitLookLimits[cv->craftType].yawMax;
        cam->lookPitchMin = g_CockpitLookLimits[cv->craftType].pitchMin;
        cam->lookPitchMax = g_CockpitLookLimits[cv->craftType].pitchMax;
    } else {
        cam->lookYawMax = 80.0f;
        cam->lookPitchMin = -45.0f;
        cam->lookPitchMax = 45.0f;
    }
    if ((cam->flags & CAMF_NO_SNAP) || g_PlayerDying || !(cv->statusFlags & 1))
        return;
    if (g_LoopMode == 0) {
        if (cam->mode > 0 && cam->mode <= 3) {
            if (Ctrl_IsActionDown(vp, 3) && (g_CtrlAxes[vp][1] != 0.0f || g_CtrlAxes[vp][0] != 0.0f)) {
                if (g_CtrlAxes[vp][1] != 0.0f)
                    cam->lookYaw = -g_CtrlAxes[vp][1] * 90.0f * dt + cam->lookYaw;
                if (g_CtrlAxes[vp][0] != 0.0f)
                    cam->lookPitch = g_CtrlAxes[vp][0] * 90.0f * dt + cam->lookPitch;
            } else if (Ctrl_IsAxisActive(0, 3) || Ctrl_IsAxisActive(1, 3) ||
                       Ctrl_IsAxisActive(0, 4) || Ctrl_IsAxisActive(1, 4)) {
                if (g_CtrlAxes[0][4] != 0.0f)
                    cam->lookYaw = -g_CtrlAxes[0][4] * 90.0f * dt + cam->lookYaw;
                if (g_CtrlAxes[0][3] != 0.0f)
                    cam->lookPitch = g_CtrlAxes[0][3] * 90.0f * dt + cam->lookPitch;
            } else if (Ctrl_IsActionDown(0, 0x16) || Ctrl_IsActionDown(0, 0x17) ||
                       Ctrl_IsActionDown(0, 0x18) || Ctrl_IsActionDown(0, 0x19)) {
                if (Ctrl_IsActionDown(0, 0x16))
                    cam->lookYaw = 45.0f * dt + cam->lookYaw;
                if (Ctrl_IsActionDown(0, 0x17))
                    cam->lookYaw = cam->lookYaw - 45.0f * dt;
                if (Ctrl_IsActionDown(0, 0x18))
                    cam->lookPitch = cam->lookPitch - 45.0f * dt;
                if (Ctrl_IsActionDown(0, 0x19))
                    cam->lookPitch = 45.0f * dt + cam->lookPitch;
            }
            if (Camera_LookInput(vp)) {
                if (Viewport_ActiveCamera(vp)->mode == 3) {
                    if (!(cam->lookPitch >= cam->lookPitchMin))
                        cam->lookPitch = cam->lookPitchMin;
                } else if (!(cam_fabs(cam->lookPitchMin) >= cam_fabs(cam->lookPitch))) {
                    // Outside the cockpit the pitch limit is symmetric (|pitchMin|).
                    if (!(cam->lookPitch >= 0.0f))
                        cam->lookPitch = cam->lookPitchMin;
                    else
                        cam->lookPitch = -cam->lookPitchMin;
                }
                if (!(cam->lookYawMax >= cam_fabs(cam->lookYaw))) {
                    if (cam->lookYaw > 0.0f)
                        cam->lookYaw = cam->lookYawMax;
                    else
                        cam->lookYaw = -cam->lookYawMax;
                }
            }
            if (cam->lookPitch > cam->lookPitchMax)
                cam->lookPitch = cam->lookPitchMax;
            if ((g_PlayerCtrlFlags[vp] & 0x200) || Viewport_ActiveCamera(vp)->mode != 3) {
                if ((!Ctrl_IsActionDown(vp, 3) || g_CtrlAxes[vp][1] == 0.0f) &&
                    !Ctrl_IsActionDown(0, 0x16) && !Ctrl_IsActionDown(0, 0x17) &&
                    !Ctrl_IsAxisActive(0, 4) && !Ctrl_IsAxisActive(1, 4)) {
                    if (cam->lookYaw > 0.0f) {
                        cam->lookYaw = cam->lookYaw - 90.0f * dt;
                        if (!(cam->lookYaw >= 0.0f))
                            cam->lookYaw = 0.0f;
                    } else {
                        cam->lookYaw = 90.0f * dt + cam->lookYaw;
                        if (cam->lookYaw > 0.0f)
                            cam->lookYaw = 0.0f;
                    }
                }
                if ((!Ctrl_IsActionDown(vp, 3) || g_CtrlAxes[vp][0] == 0.0f) &&
                    !Ctrl_IsActionDown(0, 0x18) && !Ctrl_IsActionDown(0, 0x19) &&
                    !Ctrl_IsAxisActive(0, 3) && !Ctrl_IsAxisActive(1, 3)) {
                    if (cam->lookPitch > 0.0f) {
                        cam->lookPitch = cam->lookPitch - 90.0f * dt;
                        if (!(cam->lookPitch >= 0.0f))
                            cam->lookPitch = 0.0f;
                    } else {
                        cam->lookPitch = 90.0f * dt + cam->lookPitch;
                        if (cam->lookPitch > 0.0f)
                            cam->lookPitch = 0.0f;
                    }
                }
            }
            // X-wing with secondary ammo in the cockpit: look down at the torpedo display.
            if (cv->craftType == 1 && Secondary_GetAmmo() && Viewport_ActiveCamera(vp)->mode == 3 &&
                (Cockpit_GetHideTimer() > 0.0f || Secondary_IsType4Active()))
                cam->lookPitch = 45.0f;
        }
        if (cam->mode == 3) {
            if (cam->slot == 14) {
                cam->lookYaw = cam->lookYawMax;
                cam->lookPitch = 0.0f;
            }
            if (cam->slot == 15) {
                cam->lookYaw = -cam->lookYawMax;
                cam->lookPitch = 0.0f;
            }
        }
    }
    HalVec3 t = cam->view.t;
    cam->view.t = (HalVec3){0.0f, 0.0f, 0.0f};
    HalMatrix rot;
    if (Viewport_ActiveCamera(vp)->mode == 3) {
        Mtx_FromEuler(&rot, cam->lookYaw, cam->lookPitch, 0.0f);
        hal_MtxMul(cam->follow, &rot, &cam->view);
    } else if (!g_PauseActive) {
        Mtx_FromEuler(&rot, cam->lookYaw, 0.0f, 0.0f);
        hal_MtxMul(&cam->view, &rot, &cam->view);
    }
    cam->view.t = t;
}
RE_HOOK(0x0046078C, Camera_UpdateLook);

#define g_LoopFlagsCam   RE_GLOBAL(0x00704D24, u32)   // g_LoopFlags; 0x100: rear view held
#define LOOP_REAR_VIEW   0x100
#define g_PlayerActive(vp) (*(u8*)(0x00704D40 + (vp) * 0x2A0))   // PlayerState.active
void __cdecl Ctrl_SetActionHeldTime(s32 unused, s32 action, s32 seconds);   // controller.c

static void Camera_PickMode(s32 vp, CraftVars* cv, s32 mode)
{
    Camera_SetMode(vp, mode, 0);
    cv->cameraMode = mode;
    g_LoopFlagsCam &= ~LOOP_REAR_VIEW;
}

static void Camera_PickHandOff(s32 vp, CraftVars* cv, Camera* from, s32 slot)
{
    Camera_HandOff(vp, from, &g_Cameras[vp][slot], &cv->orient, 0.75f, 0.0f);
    cv->cameraMode = slot;
    g_LoopFlagsCam &= ~LOOP_REAR_VIEW;
}

// 0x004618b5: view keys of the player. Not while paused, dying, or with the craft inactive or
// out of control, and not from a snapping camera (flag 0x10) unless it is slot 3 without the
// respawn flag.
//   action 2 held: rear view (slot 13, from the craft matrix) until released.
//   action 1: next view. Slots 0..3 blend to the next of 0..5, 4..11 switch at once, 12..15
//             go back to slot 0; from a snapping slot 3 it returns to CraftVars.cameraMode.
//   actions 4, 5, 6: slots 5, 1 (blend), 2 (blend; at once for craft type 8).
//   actions 0x1e, 0x1f, 0x20: slots 11, 10, 12. 0x21: cockpit to slot 2, else slot 0.
//   actions 0x1a, 0x1b, 0x1c: cockpit look left/right/front (14, 15, 0), else 6, 8, 7.
//   action 0x1d: slot 9.
// The original ends with a compiled-out debug block (if (0)) that toggles a free-look pause.
void __cdecl Camera_Control(f32 dt)
{
    (void)dt;
    for (s32 vp = 0; vp < 1; vp++) {
        CraftVars* cv = Player_Craft(vp);
        if (cv == NULL)
            Assert_Fail("cv != NULL", k_cameraFile, 0xb18);
        Camera* from = Viewport_ActiveCamera(vp);
        if ((from->flags & CAMF_NO_SNAP) &&
            !((from->flags & CAMF_NO_SNAP) && from->slot == 3 && !(from->flags & CAMF_RESPAWN)))
            continue;
        if (!g_PlayerActive(vp) || (cv->statusFlags & 2) || g_PauseActive || g_PlayerDying ||
            !(cv->statusFlags & 1))
            continue;
        if (Ctrl_IsActionDown(vp, 2)) {
            Camera* rear = &g_Cameras[vp][13];
            rear->flags &= ~CAMF_NO_SNAP2;
            rear->pos = cv->orient.t;
            rear->view = cv->orient;
            if (from != rear) {
                Camera_SetMode(vp, rear->slot, 0);
                g_LoopFlagsCam |= LOOP_REAR_VIEW;
            }
            Camera_SaveListenerPos();
            Ctrl_SetActionHeldTime(vp, 2, 0);
        } else if (Ctrl_IsActionDown(vp, 1)) {
            if (from->mode == 0)
                g_LoopFlagsCam &= ~LOOP_REAR_VIEW;
            if (from->flags & CAMF_NO_SNAP) {
                if (from->slot == 3)
                    Camera_SetMode(vp, g_Cameras[vp][cv->cameraMode].slot, 1);
            } else {
                Camera* next;
                if (from->slot >= 12) {
                    next = &g_Cameras[vp][0];
                    next->pos = cv->orient.t;
                    next->view = cv->orient;
                    Camera_SetMode(vp, next->slot, 0);
                } else {
                    next = &g_Cameras[vp][(from->slot + 1) % 6];
                    if (from->slot >= 4)
                        Camera_SetMode(vp, next->slot, 0);
                    else
                        Camera_HandOff(vp, from, next, &cv->orient, 0.75f, 0.0f);
                }
                cv->cameraMode = next->slot;
            }
        } else if (Ctrl_IsActionDown(vp, 4)) {
            Camera_PickMode(vp, cv, 5);
        } else if (Ctrl_IsActionDown(vp, 5)) {
            Camera_PickHandOff(vp, cv, from, 1);
        } else if (Ctrl_IsActionDown(vp, 6)) {
            Camera* to = &g_Cameras[vp][2];
            if (Player_Craft(to->viewport)->craftType == 8)
                Camera_SetMode(vp, to->slot, 0);
            else
                Camera_HandOff(vp, from, to, &cv->orient, 0.75f, 0.0f);
            cv->cameraMode = 2;
            g_LoopFlagsCam &= ~LOOP_REAR_VIEW;
        } else if (Ctrl_IsActionDown(vp, 0x1e)) {
            Camera_PickMode(vp, cv, 11);
        } else if (Ctrl_IsActionDown(vp, 0x1f)) {
            Camera_PickMode(vp, cv, 10);
        } else if (Ctrl_IsActionDown(vp, 0x20)) {
            Camera_PickMode(vp, cv, 12);
        } else if (Ctrl_IsActionDown(vp, 0x21)) {
            if (Viewport_ActiveCamera(vp)->mode == 3)
                Camera_PickHandOff(vp, cv, from, 2);
            else
                Camera_PickMode(vp, cv, 0);
        } else if (Ctrl_IsActionDown(vp, 0x1a)) {
            Camera_PickMode(vp, cv, Viewport_ActiveCamera(vp)->mode == 3 ? 14 : 6);
        } else if (Ctrl_IsActionDown(vp, 0x1b)) {
            Camera_PickMode(vp, cv, Viewport_ActiveCamera(vp)->mode == 3 ? 15 : 8);
        } else if (Ctrl_IsActionDown(vp, 0x1c)) {
            Camera_PickMode(vp, cv, Viewport_ActiveCamera(vp)->mode == 3 ? 0 : 7);
        } else if (Ctrl_IsActionDown(vp, 0x1d)) {
            Camera_PickMode(vp, cv, 9);
        }
    }
}
RE_HOOK(0x004618B5, Camera_Control);

// 0x0046227f: switch the viewport to tracking camera slot (g_TrackCameras), like Camera_SetMode.
// With keepView, and unless the camera has CAMF_RESPAWN, it starts from the old view at its
// base speed.
void __cdecl Camera_Switch(s32 vp, s32 slot, u8 keepView)
{
    Camera* old = Viewport_ActiveCamera(vp);
    Camera* cam = &g_TrackCameras[vp][slot];
    if (old == cam)
        return;
    old->flags &= ~CAMF_ENABLED;
    if (old->type == CAMTYPE_BLEND) {
        Camera_ReleaseTarget(old->blendA);
        old->blendA->flags &= ~CAMF_ENABLED;
        Camera_ReleaseTarget(old->blendB);
        old->blendB->flags &= ~CAMF_ENABLED;
    }
    Camera_ReleaseTarget(old);
    *(Camera**)(0x00705004 + vp * 0x12C) = cam;
    cam->flags |= CAMF_ENABLED;
    if (!(cam->flags & CAMF_RESPAWN) && keepView) {
        cam->view = old->view;
        cam->pos = cam->view.t;
        cam->speed = cam->baseSpeed;
        cam->maxSpeed = cam->baseSpeed;
    }
    Camera_UpdateChase(cam, 1.0f / 30.0f);
    Camera_Update((void*)(0x00705000 + cam->viewport * 0x12C), cam, 1.0f / 30.0f);
    Camera_SaveListenerPos();
}
RE_HOOK(0x0046227F, Camera_Switch);

// (rand() & 0x7f) - 64 over div: a random value in [-64/div, 63/div].
static f32 Camera_RandSpread(f32 div)
{
    return ((f32)(crt_rand() & 0x7f) - 64.0f) / div;
}

// 0x0046314f: the view while the player's craft goes down, in tracking camera 1. From the
// cockpit only one time in four (else the cockpit view stays). Kind (rand() & 3, always 3 from
// chase view 2):
//   1: orbit (mode 4) at 2.5..4.5 from the craft, from the current view.
//   2: chase (mode 4) at speed 5, random yaw, from the current view.
//   3: chase (type 3, mode 1) behind and above at speed 6, 0.625 away.
//   0: fixed (type 2) beside the craft's path: 2 * speed ahead, then up to 90 degrees off to
//      one side 1..2 away; it keeps the craft within 2.5 (CAMF_LEASH).
// craft is the player's CraftVars.
void __cdecl Camera_StartDeathView(CraftVars* craft)
{
    s32 vp = craft->player;
    if (Viewport_ActiveCamera(vp)->mode == 3 && (crt_rand() & 3) != 0)
        return;
    HalMatrix* orient = &Player_Craft(vp)->orient;
    Camera* cam = &g_TrackCameras[vp][1];
    Camera_ResetState(cam);
    cam->flags |= CAMF_ENABLED | CAMF_NO_ROLL | CAMF_NO_SNAP | 0x40;
    cam->restDist = 1.0f;
    cam->groundClearance = 1.5f;
    u16 kind = (u16)(crt_rand() & 3);
    if (Viewport_ActiveCamera(vp)->mode == 2)
        kind = 3;
    HalVec3 dir = {orient->m[2], orient->m[5], orient->m[8]};
    switch (kind) {
    case 1:
        cam->type = CAMTYPE_EULER;
        cam->mode = 4;
        cam->restDist = (f32)((cam_fabs(Camera_RandSpread(6.4f)) + 10.0) * 0.25);
        cam->orbitDistRate = -0.125f;
        cam->lookYaw = (f32)cam_fabs(Camera_RandSpread(0.17777778f));
        if (cam_fabs(Camera_RandSpread(64.0f)) < 0.5)
            cam->orbitYawRate = 45.0f;
        else
            cam->orbitYawRate = -45.0f;
        cam->lookPitch = 45.0f;
        cam->offset = (HalVec3){0.0f, 0.0f, 0.0f};
        cam->view = Viewport_ActiveCamera(vp)->view;
        break;
    case 2:
        cam->type = CAMTYPE_EULER;
        cam->mode = 4;
        cam->maxSpeed = 5.0f;
        cam->speed = 5.0f;
        cam->restDist = (f32)((cam_fabs(Camera_RandSpread(6.4f)) + 10.0) * 0.25);
        cam->orbitDistRate = 0.0f;
        cam->rollRate = 0.075f;
        cam->flags |= 0x40;
        cam->lookYaw = (f32)cam_fabs(Camera_RandSpread(0.17777778f));
        cam->orbitYawRate = 0.0f;
        if (cam_fabs(Camera_RandSpread(64.0f)) < 0.5)
            cam->lookYaw = -cam->lookYaw;
        cam->lookPitch = (f32)cam_fabs(Camera_RandSpread(1.0666667f));
        cam->offset = (HalVec3){0.0f, 0.0f, 0.0f};
        cam->view = Viewport_ActiveCamera(vp)->view;
        break;
    case 3:
        cam->type = CAMTYPE_CHASE;
        cam->mode = 1;
        cam->maxSpeed = 6.0f;
        cam->speed = 6.0f;
        cam->restDist = 0.625f;
        cam->orbitDistRate = 0.0f;
        cam->offset.x = Camera_RandSpread(21.333334f) * 0.25f;
        cam->offset.y = -0.375f;
        cam->offset.z = -0.75f;
        cam->rollRate = 0.05f;
        cam->view = Viewport_ActiveCamera(vp)->view;
        break;
    default: {
        cam->type = CAMTYPE_EULER;
        cam->mode = 0;
        cam->flags |= CAMF_LEASH | 0x40;
        cam->view = *orient;
        cam->targetOffset = (HalVec3){0.0f, 0.0f, 0.0f};
        dir.y = 0.0f;
        Vec_SafeNormalize(&dir);
        HalVec3 d;
        Vec_Scale(&d, craft->speed * 2.0f, &dir);
        HalVec3 p = {d.x + orient->t.x, d.y + orient->t.y, d.z + orient->t.z};
        HalQuat q;
        hal_QuatFromAxisIndex(&q, 1, Camera_RandSpread(0.7111111f));
        dir.y = 0.0f;
        Vec_SafeNormalize(&dir);
        Vec_Scale(&dir, (f32)(cam_fabs(Camera_RandSpread(64.0f)) + 1.0), &dir);
        hal_QuatRotateVector(&q, &dir, &d);
        p.x = d.x + p.x;
        p.y = d.y + p.y;
        p.z = d.z + p.z;
        cam->view.t = p;
        Camera_ClipToWorld(cam);
        break;
    }
    }
    cam->pos = cam->view.t;
    cam->offsetAlt = cam->offset;
    Camera_ClipToWorld(cam);
    cam->follow = orient;
    cam->target = orient;
    cam->targetOffset = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->lerpFrom = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->groundClearance = 0.3515625f;
    cam->baseSpeed = cam->maxSpeed;
    cam->eulerSrc = NULL;
    cam->minDt = 0.0f;
    Camera_Switch(vp, 1, 0);
}
RE_HOOK(0x0046314F, Camera_StartDeathView);

// 0x0045eb30: keep the active camera out of the terrain. Rays go from the camera position to
// three corners of the near plane (the fourth corner is never tested: the loop runs to 3); a hit
// moves the camera back along the ray to d from the hit point. Then Camera_GroundClearance.
// Skipped on level 10 and in the cockpit view; other cameras only get the ground clearance.
// Quirk kept: d is 2 * viewport+0x2c, which is m[0] of the viewport's view matrix (written by
// Camera_ApplyView), not a near-plane distance, so the probe size changes with the heading.
void __cdecl Camera_ClipToWorld(Camera* cam)
{
    u8* v = (u8*)(0x00705000 + cam->viewport * 0x12C);
    if (g_CurrentLevelId == 10 || Viewport_ActiveCamera(cam->viewport)->mode == 3)
        return;
    if ((cam->flags & CAMF_RESPAWN) || (cam->flags & CAMF_LOOK_ANGLES)) {
        Camera_GroundClearance(cam);
        return;
    }
    if (cam == Viewport_ActiveCamera(cam->viewport)) {
        s32 w = *(s32*)(v + 0x18);
        s32 h = *(s32*)(v + 0x1c);
        f32 fov = *(f32*)(v + 0x28);
        HalVec3 c;
        c.x = (f32)((double)(-w) / 2.0 * (240.0 / (double)h));
        c.y = (f32)((double)(-h) / 2.0 * (240.0 / (double)h));
        f32 a = (fov + 2.0f) / 2.0f * 3.1415927f / 180.0f;
        f32 t = (f32)(crt_sin(a) / crt_cos(a));
        c.z = 120.0f / t;
        f32 d = *(f32*)(v + 0x2c) * 2.0f;
        hal_VecNormalize(&c);
        c.x = c.x * d;
        c.y = c.y * d;
        c.z = c.z * d;
        HalVec3 corner[4];
        hal_MtxTransformPoint(&cam->view, &c, &corner[0]);
        c.x = -c.x;
        hal_MtxTransformPoint(&cam->view, &c, &corner[1]);
        c.y = -c.y;
        hal_MtxTransformPoint(&cam->view, &c, &corner[2]);
        c.x = -c.x;
        hal_MtxTransformPoint(&cam->view, &c, &corner[3]);
        for (s32 i = 0; i < 3; i++) {
            HalVec3 dir = {corner[i].x - cam->pos.x, corner[i].y - cam->pos.y, corner[i].z - cam->pos.z};
            WorldHit hit;
            if (World_LineOfSight(&cam->pos, &dir, (void*)0x007064A4, &hit)) {
                Vec_SafeNormalize(&dir);
                dir.x = -dir.x;
                dir.y = -dir.y;
                dir.z = -dir.z;
                cam_AddScaled(&cam->pos, &hit.pos, d, &dir);
                cam->view.t = cam->pos;
            }
        }
    }
    Camera_GroundClearance(cam);
}
RE_HOOK(0x0045EB30, Camera_ClipToWorld);

RE_FUNC(0x0059E3D0, double, __cdecl, cam_fmod, (double x, double y));

// 0x0045eea3 (was Camera_Shake): mode 4, orbit around the target matrix at restDist, at angles
// lookYaw (about Y) and lookPitch (about X). restDist changes by orbitDistRate (down to 1.5),
// lookYaw by orbitYawRate. With CAMF_ORBIT_LOCAL the orbit turns with the target.
// Quirks kept: the target point (target * offset) is computed and never used (left out here, it
// has no side effects), and fmod(lookYaw, 180) is called and its result thrown away.
void __cdecl Camera_UpdateOrbit(Camera* cam, f32 dt)
{
    HalQuat yaw, pitch, q;
    HalMatrix rot;
    hal_QuatFromAxisIndex(&yaw, 1, cam->lookYaw);
    hal_QuatFromAxisIndex(&pitch, 0, cam->lookPitch);
    hal_QuatMul(&yaw, &pitch, &q);
    hal_QuatToMtx(&q, &rot);
    cam->restDist = cam->orbitDistRate * dt + cam->restDist;
    if (!(cam->restDist >= 1.5f)) {
        cam->restDist = 1.5f;
        cam->orbitDistRate = 0.0f;
    }
    HalVec3 p = {0.0f, 0.0f, cam->restDist};
    hal_MtxRotateVector(&rot, &p, &p);
    if (cam->flags & CAMF_ORBIT_LOCAL) {
        hal_MtxTransformPoint(cam->target, &p, &p);
    } else {
        p.x = p.x + cam->target->t.x;
        p.y = p.y + cam->target->t.y;
        p.z = p.z + cam->target->t.z;
    }
    cam->view.t = p;
    cam->pos = p;
    cam->lookYaw = cam->orbitYawRate * dt + cam->lookYaw;
    cam_fmod(cam->lookYaw, 180.0);
}
RE_HOOK(0x0045EEA3, Camera_UpdateOrbit);

s32 __cdecl Ctrl_IsJoyButtonPressed(s32 device, u32 mask);   // controller.c

// 0x0045fd56: free-look camera (mode 0; the dying camera while paused or after the mission).
// Turns the view by stick, look axes or look keys; with action 0x10 (and the free-look option
// or while dying) the stick rolls; otherwise stick Y moves it forward at 2.5 per second.
// Quirk kept: joystick button 1 multiplies the speed by 10 and then divides it by 10 again.
void __cdecl Camera_UpdateFreeLook(Camera* cam, f32 dt)
{
    if (cam->mode != 0)
        return;
    f32 speed = 0.0f, roll = 0.0f, pitch = 0.0f, yaw = 0.0f;
    if (Ctrl_IsActionDown(0, 3) &&
        (cam_fabs(g_CtrlAxes[0][1]) > 0.1 || cam_fabs(g_CtrlAxes[0][0]) > 0.1)) {
        if (cam_fabs(g_CtrlAxes[0][1]) > 0.1)
            yaw = g_CtrlAxes[0][1] * -90.0f * dt;
        if (cam_fabs(g_CtrlAxes[0][0]) > 0.1)
            pitch = g_CtrlAxes[0][0] * 90.0f * dt;
    } else if (Ctrl_IsAxisActive(0, 3) || Ctrl_IsAxisActive(1, 3) ||
               Ctrl_IsAxisActive(0, 4) || Ctrl_IsAxisActive(1, 4)) {
        if (cam_fabs(g_CtrlAxes[0][4]) > 0.1)
            yaw = g_CtrlAxes[0][4] * -90.0f * dt;
        if (cam_fabs(g_CtrlAxes[0][3]) > 0.1)
            pitch = g_CtrlAxes[0][3] * 90.0f * dt;
    } else if (Ctrl_IsActionDown(0, 0x16) || Ctrl_IsActionDown(0, 0x17) ||
               Ctrl_IsActionDown(0, 0x18) || Ctrl_IsActionDown(0, 0x19)) {
        if (Ctrl_IsActionDown(0, 0x16))
            yaw = 45.0f * dt;
        if (Ctrl_IsActionDown(0, 0x17))
            yaw = -45.0f * dt;
        if (Ctrl_IsActionDown(0, 0x18))
            pitch = -45.0f * dt;
        if (Ctrl_IsActionDown(0, 0x19))
            pitch = 45.0f * dt;
    } else if (Ctrl_IsActionDown(0, 0x10) && ((g_PlayerCtrlFlags[0] & 1) || g_PlayerDying)) {
        if (cam_fabs(g_CtrlAxes[0][1]) > 0.1)
            roll = g_CtrlAxes[0][1] * -90.0f * dt;
    } else {
        if (cam_fabs(g_CtrlAxes[0][0]) > 0.1)
            speed = (f32)(g_CtrlAxes[0][0] * 2.5);
        if (cam_fabs(g_CtrlAxes[0][1]) > 0.1)
            yaw = g_CtrlAxes[0][1] * -90.0f * dt;
    }
    if (Ctrl_IsJoyButtonPressed(0, 1))
        speed = speed * 10.0f;
    if (Ctrl_IsJoyButtonPressed(0, 1))
        speed = speed / 10.0f;
    HalMatrix rot;
    Mtx_FromEuler(&rot, yaw, pitch, roll);
    HalVec3 t = cam->view.t;
    hal_MtxMul(&cam->view, &rot, &cam->view);
    cam->view.t = t;
    Mtx_ToEuler(&cam->view, &cam->pos, cam->euler);
    if (speed != 0.0f) {
        cam->pos.x = speed * dt * cam->view.m[2] + cam->pos.x;
        cam->pos.y = speed * dt * cam->view.m[5] + cam->pos.y;
        cam->pos.z = speed * dt * cam->view.m[8] + cam->pos.z;
        cam->view.t = cam->pos;
    }
    Camera_ClipToWorld(cam);
}
RE_HOOK(0x0045FD56, Camera_UpdateFreeLook);

RE_FUNC(0x004CBA48, void*, __cdecl, cam_ActorFind, (const char* name));   // Actor_Find
void __cdecl Trails_KillAll(u8 player);                                  // trails.c
void __cdecl Craft_PlaceAtStart(CraftVars* cv, f32* respawnPos);         // cockpit.c
#define g_LoopEventsResp   RE_GLOBAL(0x00704D38, u32)

// 0x004642db: end of the dying camera. ref names a level actor whose name field (+0x68 offset
// from the record) names where to go on: actor type 1 = the craft's start, type 2 = copy the
// actor position into the craft body, type 0x26 = a cutscene camera (loop event 0x40). Every
// other case raises loop event 0x80 (respawn).
void __cdecl Camera_Respawn(s32 vp, s32 ref)
{
    CraftVars* cv = Player_Craft(vp);
    const char* name = NULL;
    Camera_ReleaseTarget(Viewport_ActiveCamera(vp));
    if (ref != 0) {
        u8* actor = cam_ActorFind((const char*)ref);
        name = (const char*)(actor + *(s32*)(actor + 0x68));
    }
    if (ref == 0 || *name == '-' || *name == '\0') {
        g_LoopEventsResp |= 0x80;
        return;
    }
    s16* gp = cam_ActorFind(name);
    if (gp == NULL)
        Assert_Fail("gp != NULL", k_cameraFile, 0x106f);
    switch ((u16)gp[0]) {
    case 2:
        *(f32*)((u8*)cv + 4) = *(f32*)((u8*)gp + 0x10);
        *(f32*)((u8*)cv + 8) = *(f32*)((u8*)gp + 0x14);
        *(f32*)((u8*)cv + 0xc) = *(f32*)((u8*)gp + 0x18);
        g_LoopEventsResp |= 0x80;
        break;
    case 1:
        Trails_KillAll(0);
        Craft_PlaceAtStart(cv, NULL);
        g_LoopEventsResp |= 0x80;
        break;
    case 0x26:
        g_CutsceneCamName = name;
        g_LoopEventsResp |= 0x40;
        break;
    default:
        g_LoopEventsResp |= 0x80;
        break;
    }
}
RE_HOOK(0x004642DB, Camera_Respawn);

