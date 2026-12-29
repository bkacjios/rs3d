// Camera system, part 2 (src/main/camera.c in the original, 0x0045d6ff..0x00465e03): the
// helpers around the per-camera update, and the model ray tests at the end of the file. Kept
// apart from camera.c so that the standalone chase camera fix (rogue_camfix.dll, which links
// camera.c alone) still hooks only the camera update;
// tools/camfix/orig_math.c forwards the helpers camera.c calls to the EXE there.
#include <string.h>
#include "main/camera.h"
#include "craft/craft_fn.h"
#include "main/sim.h"
#include "main/game.h"
#include "world/level_actors.h"
#include "main/actions.h"
#include "musyx/types.h"
#include "vr/vr.h"
#ifdef RE_ENHANCEMENTS
#include "craft/scripted_ship.h"
#include "craft/tie_variants.h"
#endif

static const char k_cameraFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\camera.c";

#define g_ListenerPrevPos  RE_GLOBAL(0x0064ADE0, HalVec3)   // Camera_UpdateListener: last position
#define g_DrawPlayerList   RE_GLOBAL(0x007051F8, s32)      // 1: draw into g_AltViewport
RE_VAR(0x007064A8, Viewport *, g_AltViewport);  // viewport-like record used instead
RE_VAR_DEF(0x007064A8, 0x4, Viewport *, g_AltViewport);
RE_VAR(0x0064AF08, const char *, cut_scene_camera_name);
RE_VAR(0x005F7834, const char*, g_CableCamName);  // "@cable_cam"
RE_VAR(0x005F7810, void*[9], g_CraftCameraTables);  // [craft type] Camera_SetupForCraft table
// Two records per viewport, only written (Camera_InitSlots); see CameraSlot.
#define g_CameraSlots      RE_ARRAY(0x00705140, CameraSlot)

RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x00468688, void, __cdecl, Ctrl_UnlatchAction, (s32 player, s32 action));
#define g_JoystickButtons (*(volatile u32*)&g_JoystickStates[0].buttons)   // read again in each pass of a waiting loop
void __cdecl Camera_Switch(s32 vp, s32 slot, u8 keepView);
RE_FUNC(0x0059E160, double, __cdecl, cam_fabs, (double x));
RE_FUNC(0x00568020, f32, __stdcall, cam_Asin, (f32 x));   // Math_Asin (radians)
RE_FUNC(0x00477A9B, void, __cdecl, cam_AddScaled, (HalVec3* out, HalVec3* a, f32 s, HalVec3* b));   // Vec_AddScaled
RE_FUNC(0x004C8BA0, f32, __cdecl, cam_GetHeight, (f32 x, f32 z, void* cache, WorldHit* out));      // World_GetHeight
void __cdecl Camera_UpdateChase(Camera* cam, f32 dt);   // camera.c

#define g_ListenerVel      RE_GLOBAL(0x00707AC0, HalVec3)
RE_VAR(0x0064AD58, SND_LISTENER, g_audioListener);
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
    cam_sndUpdateListener(&g_audioListener, &g_ListenerPos, &g_ListenerVel, &g_ListenerHeading,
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
void __cdecl Camera_HandOff(s32 v, Camera* src, Camera* dst, HalMatrix* m, f32 duration, f32 delay)
{
    if (src == dst)
        return;
    if (v < 0 || v >= MAX_VIEWPORTS || src == NULL || dst == NULL)
        Assert_Fail("(0 <= v) && (v < MAX_VIEWPORTS) && src != NULL && dst != NULL", k_cameraFile, 0x446);
    if (src->type == CAM_HAND_OFF || dst->type == CAM_HAND_OFF)
        Assert_Fail("(src->type != CAM_HAND_OFF) && (dst->type != CAM_HAND_OFF)", k_cameraFile, 0x44a);
    Camera* hand = &g_TrackCameras[v][0];
    hand->flags |= CAMF_ENABLED;
    hand->type = CAM_HAND_OFF;
    hand->blendA = src;
    hand->blendB = dst;
    hand->blendTime = 0.0f;
    hand->blendDuration = duration;
    hand->blendDelay = delay;
    hand->target_matrix = m;
    if (g_DrawPlayerList == 1) {
        g_AltViewport->camera = hand;
        g_Viewports[v].camera = hand;
    } else {
        g_Viewports[v].camera = hand;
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
    g_Viewports[v].camera = hand;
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
    if (old->type == CAM_HAND_OFF) {
        Camera_ReleaseTarget(old->blendA);
        old->blendA->flags &= ~CAMF_ENABLED;
        Camera_ReleaseTarget(old->blendB);
        old->blendB->flags &= ~CAMF_ENABLED;
    }
    Camera_ReleaseTarget(old);
    g_Viewports[vp].camera = cam;
    cam->flags |= CAMF_ENABLED;
    if (keepView) {
        cam->view = old->view;
        cam->pos = cam->view.t;
    }
    cam->speed = cam->baseSpeed;
    cam->maxSpeed = cam->baseSpeed;
    Camera_UpdateChase(cam, 1.0f / 30.0f);
    Camera_Update(&g_Viewports[cam->viewport], cam, 1.0f / 30.0f);
    Camera_SaveListenerPos();
    if (Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT && Player_Craft(vp)->cockpitId != NODE_NIL) {
        f32 dt = 1.0f / 30.0f;
        msg_SendToList(Player_Craft(vp)->cockpitId, MSG_UPDATE, &dt);
    }
}
RE_HOOK(0x0045DE4D, Camera_SetMode);

// 0x0045daf0: make cam the viewport's camera and build the view matrix from it. viewport is
// a ViewportView (Camera_Frame passes the viewport's).
void __cdecl Camera_ApplyView(void* viewport, Camera* cam)
{
    if (cam == NULL)
        Assert_Fail("cam != NULL", k_cameraFile, 0x499);
    if (g_DrawPlayerList == 1)
        g_AltViewport->camera = cam;
    else
        g_Viewports[cam->viewport].camera = cam;
    hal_MtxInverse(&((ViewportView*)viewport)->matrix, &cam->view);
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
// and in the cockpit view (mode 3). It also computes an unused distance to the ground
// point, as the original does.
void __cdecl Camera_GroundClearance(Camera* cam)
{
    if (g_CurrentLevelId == LEVEL_TALORAAN || cam->mode == CAMMODE_COCKPIT)
        return;
    WorldHit hit;
    f32 h = cam_GetHeight(cam->view.t.x, cam->view.t.z, (void*)RE_ADDR(0x007064A4), &hit);
    f32 above = h - cam->view.t.y;
    HalVec3 d = {cam->pos.x - hit.pos.x, cam->pos.y - hit.pos.y, cam->pos.z - hit.pos.z};
    (void)hal_VecLength(&d);   // unused in the original too
    if (!(above >= cam->groundClearance)) {   // x87: NaN counts as too low
        cam->view.t.y = hit.pos.y - cam->groundClearance;
        cam->pos.y = cam->view.t.y;
    }
}
RE_HOOK(0x0045EDF0, Camera_GroundClearance);

// 0x0045f0d1
void __cdecl Camera_ReleaseTarget(Camera* cam)
{
    if (cam->targetRef != NODE_NIL) {
        List_Free(cam->targetRef);
        cam->targetRef = NODE_NIL;
    }
}
RE_HOOK(0x0045F0D1, Camera_ReleaseTarget);

// 0x00461223: a camera whose tracked object is gone becomes a fixed camera.
void __cdecl Camera_CheckTarget(Camera* cam)
{
    if (cam->targetRef != NODE_NIL && Ref_GetId(cam->targetRef) == NODE_NIL) {
        cam->type = CAMTYPE_FIXED;
        cam->mode = CAMMODE_FREE;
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
    for (s32 vp = 0; vp < MAX_VIEWPORTS; vp++) {
        for (s32 i = 0; i < 2; i++) {
            CameraSlot* r = &g_CameraSlots[vp * 2 + i];
            r->unk_00 = 0;
            r->unk_04 = 0;
            r->unk_08 = 0;
            for (s32 k = 0; k < 6; k++)
                r->unk_0c[k] = 0.0f;
            r->unk_24[2] = 1.0f;
            r->unk_24[1] = 1.0f;
            r->unk_24[0] = 1.0f;
            r->unk_30 = 0.0f;
            r->unk_34 = 1.0f;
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
    g_Viewports[vp].camera = cam;
    Camera_Update(&g_Viewports[vp], cam, 0.0f);
    Camera* to = &g_Cameras[vp][Player_Craft(vp)->cameraMode];
#ifndef RE_V10
    if (Player_Craft(to->viewport)->craftType == CRAFT_NABOO)
        Camera_SetMode(vp, to->slot, 0);
    else
#endif
        Camera_HandOff(vp, Viewport_ActiveCamera(vp), to, &Player_Craft(vp)->orient, 1.0f, 1.0f);
}
RE_HOOK(0x00462882, Camera_RestoreMode);

// 0x00462e52: the 16 cameras of a viewport from the craft type's table (offsets scaled by 3/64).
void __cdecl Camera_Setup(s32 v, s32 type, ObjBody* body)
{
    if (v < 0 || v >= MAX_VIEWPORTS)
        Assert_Fail("(0 <= v) && (v < MAX_VIEWPORTS)", k_cameraFile, 0xd88);
    if (type >= MAX_PLAYER_CRAFTS)
        Assert_Fail("type < MAX_PLAYER_CRAFTS", k_cameraFile, 0xd89);
#ifdef RE_ENHANCEMENTS
    if (modship_Flown((u32)type)) {
        Camera_SetupForCraft((CameraDef*)scripted_Cameras(modship_Flown((u32)type), g_CraftCameraTables[type]), v, body, 0.046875f,
                             Player_Craft(v)->cameraMode);
        return;
    }
#endif
    Camera_SetupForCraft(g_CraftCameraTables[type], v, body, 0.046875f,
                         Player_Craft(v)->cameraMode);
}
RE_HOOK(0x00462E52, Camera_Setup);

// 0x00463a47: request the tow-cable cutscene camera ("@cable_cam", loop event 0x40) unless the
// camera is the snapping kind (flag 0x10) outside view 3.
void __cdecl Camera_StartTowCutscene(s32 vp)
{
    if (g_LoopMode != LOOPMODE_PLAY)
        return;
    Camera* cam = Viewport_ActiveCamera(vp);
    if ((cam->flags & CAMF_NO_SNAP) && cam->slot != 3)
        return;
    g_CameraTracking = 1;
    cut_scene_camera_name = g_CableCamName;
    g_LoopEvents |= LOOPEV_CUTSCENE;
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
        Viewport* v = g_AltViewport;
        v->view.hal.root = NULL;
        v->view.hal.backBitmaps = NULL;
        v->view.hal.bitmaps = NULL;
        v->drawList[VPLIST_SCREEN] = NULL;
        v->drawList[VPLIST_COCKPIT] = NULL;
        v->drawList[VPLIST_SECOND] = NULL;
        v->drawList[VPLIST_FIRST] = NULL;
        return;
    }
    for (s32 i = 0; i < MAX_VIEWPORTS; i++) {
        Viewport* v = &g_Viewports[i];
        v->view.hal.root = NULL;
        v->view.hal.backBitmaps = NULL;
        v->view.hal.bitmaps = NULL;
        v->drawList[VPLIST_SCREEN] = NULL;
        v->drawList[VPLIST_COCKPIT] = NULL;
        v->drawList[VPLIST_SECOND] = NULL;
        v->drawList[VPLIST_FIRST] = NULL;
    }
}
RE_HOOK(0x004644C2, Camera_ResetDrawList);

RE_FUNC(0x0046FA6C, void*, __cdecl, cam_LoadPackage, (const char* path, void* mask, u32 flags, u32 size));   // Model_LoadPackage
RE_FUNC(0x0059E470, int, __cdecl, cam_sprintf, (char* dst, const char* fmt, ...));
#define PlayerAtst_Handler ((void*)RE_CODE(0x004783A7))
#define Cockpit_HandlerFn  ((void*)RE_CODE(0x0040D762))

// 0x00462421 (was Camera_LoadCockpitModel): with progress bit 0x8000 (AT-ST cheat), outside
// levels 10, 15 and 0x11, the player gets the AT-ST walker ("imp_stuff/atst_hi") and an X-wing
// cockpit object instead of the craft: craftSel = 0, cockpit object id in CraftVars.cockpitId.
// Returns nonzero when the caller must not create the usual craft. Quirk: the return values come
// from camera slot 0's index (always 0): 0, 0, and 1 when the walker was made.
s32 __cdecl Camera_SetupAtstPlayer(s32 vp)
{
    u32 slot0 = (u32)g_Cameras[vp][0].slot;
    if (!(g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_HEAD_9_ATST)))
        return slot0 & 0x100;
    if (g_CurrentLevelId == LEVEL_TALORAAN || g_CurrentLevelId == LEVEL_CALAMARI || g_CurrentLevelId == LEVEL_BONUS_2)
        return slot0 & 0x10;
    CraftVars* cv = Player_Craft(vp);
    char path[80];
    u32 params[8];
    cv->craftSel = 0;
    cam_sprintf(path, "imp_stuff/atst_hi");
    cam_LoadPackage(path, NULL, 0, 0);
    params[0] = 0;
    Obj_Create(PlayerAtst_Handler, params, OBJF_EXT_MEM, 100);
    cam_sprintf(path, "pl_crafts/c_xwg");
    cam_LoadPackage(path, NULL, 0, 0);
    cv->cockpitId = Obj_Create(Cockpit_HandlerFn, params, OBJF_NO_MEM, 100);
    return (g_Cameras[vp][0].slot & 8) == 0;
}
RE_HOOK(0x00462421, Camera_SetupAtstPlayer);

#define g_CamDefaultMtx   ((HalMatrix*)RE_ADDR(0x005F8468))           // identity: default follow/target
#define g_TowCamObj       RE_GLOBAL(0x005F7838, u16)
#define g_CamCutsceneMtx  RE_GLOBAL(0x0064AE78, HalMatrix)

RE_VAR_DEF(0x00705520, 0xf80, Camera[1][16], g_Cameras);
RE_VAR_DEF(0x007064C0, 0x3e0, Camera[1][4], g_TrackCameras);

// 0x0046253d: reset the 16 cameras and the 4 tracking cameras of a viewport; slot 2 becomes
// the active camera.
void __cdecl Camera_ResetViewport(s32 vp)
{
    g_Viewports[vp].camera = &g_Cameras[vp][2];   // 0x705710 = slot 2
    for (s32 i = 0; i < MAX_CAMERAS; i++) {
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
    g_TowCamObj = NODE_NIL;
    hal_MtxIdentity(&g_CamCutsceneMtx);
}
RE_HOOK(0x0046253D, Camera_ResetViewport);

// 0x00462633
void __cdecl Camera_ResetState(Camera* cam)
{
    cam->type = CAMTYPE_FIXED;
    cam->mode = CAMMODE_FREE;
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
    cam->target_matrix = g_CamDefaultMtx;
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
    cam->targetRef = NODE_NIL;
    cam->respawnRef = NULL;
    cam->blockedTimer = 0.0f;
    cam->groundClearance = 0.3515625f;
}
RE_HOOK(0x00462633, Camera_ResetState);

// 0x0046296c: fill the 16 cameras of a viewport from a craft's camera table, distances scaled
// by scale (3/64 from Camera_Setup). body and num are unused (num is only range-checked).
// Attach cameras follow the craft matrix (the cockpit, mode 3, looks within the craft's look
// limits and has no target); chase cameras start 1/4 of the table position from the craft.
void __cdecl Camera_SetupForCraft(CameraDef* table, s32 v, ObjBody* body, f32 scale, s32 num)
{
    (void)body;
    Camera_ResetViewport(v);
    if (table == NULL)
        Assert_Fail("table != NULL", k_cameraFile, 0xcf8);
    if (v < 0)
        Assert_Fail("0 <= v", k_cameraFile, 0xcf9);
    if (v >= MAX_VIEWPORTS)
        Assert_Fail("v < MAX_VIEWPORTS", k_cameraFile, 0xcfa);
    if (num < 0)
        Assert_Fail("0 <= num", k_cameraFile, 0xcfb);
    if (num >= MAX_CAMERAS)
        Assert_Fail("num < MAX_CAMERAS", k_cameraFile, 0xcfc);
    CraftVars* cv = Player_Craft(v);
    for (s32 i = 0; i < MAX_CAMERAS; i++, table++) {
        Camera* cam = &g_Cameras[v][i];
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
            if (cam->mode == CAMMODE_COCKPIT) {
                cam->target_matrix = NULL;
                cam->lookYawMax = g_CockpitLookLimits[cv->craftType].yawMax;
                cam->lookPitchMin = g_CockpitLookLimits[cv->craftType].pitchMin;
                cam->lookPitchMax = 5.0f;
            } else {
                cam->target_matrix = &cv->orient;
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
            if (cam->mode == CAMMODE_CHASE_2)
                cam->eulerSrc = cv->eulerCopy;
            cam->speed = cam->maxSpeed;
            cam->follow = &cv->orient;
            cam->target_matrix = &cv->orient;
            cam->view = *cam->target_matrix;
            Vec_Scale(&local, 0.25f, &table->pos);
            hal_MtxTransformPoint(&cam->view, &local, &p);
            cam->view.t = p;
            cam->pos = p;
        } else {
            cam->target_matrix = g_CamDefaultMtx;
        }
        if (cv->craftType == CRAFT_VWING)
            cam->rollRate = 0.05f;
        else if (cv->craftType == CRAFT_SPEEDER)
            cam->rollRate = 0.065f;
        else
            cam->rollRate = 0.075f;
        Camera_ClipToWorld(cam);
    }
    Camera_RestoreMode(v);
    Camera_SaveListenerPos();
    g_CameraTracking = 0;
    g_TowCamObj = NODE_NIL;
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
    return (Ctrl_IsActionDown(vp, ACT_LOOK) && (g_CtrlAxes[vp][1] != 0.0f || g_CtrlAxes[vp][0] != 0.0f)) ||
           Ctrl_IsActionDown(0, ACT_LOOK_YAW_PLUS) || Ctrl_IsActionDown(0, ACT_LOOK_YAW_MINUS) ||
           Ctrl_IsActionDown(0, ACT_LOOK_PITCH_MINUS) || Ctrl_IsActionDown(0, ACT_LOOK_PITCH_PLUS) ||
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
    if (cam->mode == CAMMODE_COCKPIT) {
        cam->lookYawMax = g_CockpitLookLimits[cv->craftType].yawMax;
        cam->lookPitchMin = g_CockpitLookLimits[cv->craftType].pitchMin;
        cam->lookPitchMax = g_CockpitLookLimits[cv->craftType].pitchMax;
    } else {
        cam->lookYawMax = 80.0f;
        cam->lookPitchMin = -45.0f;
        cam->lookPitchMax = 45.0f;
    }
    if ((cam->flags & CAMF_NO_SNAP) || g_PlayerDying || !(cv->statusFlags & CRAFTST_PLAYER))
        return;
    if (g_LoopMode == LOOPMODE_PLAY) {
        if (cam->mode > CAMMODE_FREE && cam->mode <= CAMMODE_COCKPIT) {
            if (Ctrl_IsActionDown(vp, ACT_LOOK) && (g_CtrlAxes[vp][1] != 0.0f || g_CtrlAxes[vp][0] != 0.0f)) {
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
            } else if (Ctrl_IsActionDown(0, ACT_LOOK_YAW_PLUS) || Ctrl_IsActionDown(0, ACT_LOOK_YAW_MINUS) ||
                       Ctrl_IsActionDown(0, ACT_LOOK_PITCH_MINUS) || Ctrl_IsActionDown(0, ACT_LOOK_PITCH_PLUS)) {
                if (Ctrl_IsActionDown(0, ACT_LOOK_YAW_PLUS))
                    cam->lookYaw = 45.0f * dt + cam->lookYaw;
                if (Ctrl_IsActionDown(0, ACT_LOOK_YAW_MINUS))
                    cam->lookYaw = cam->lookYaw - 45.0f * dt;
                if (Ctrl_IsActionDown(0, ACT_LOOK_PITCH_MINUS))
                    cam->lookPitch = cam->lookPitch - 45.0f * dt;
                if (Ctrl_IsActionDown(0, ACT_LOOK_PITCH_PLUS))
                    cam->lookPitch = 45.0f * dt + cam->lookPitch;
            }
            if (Camera_LookInput(vp)) {
                if (Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT) {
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
            if ((g_PlayerCtrlFlags[vp] & CTRLF_LOOK_CENTRE) || Viewport_ActiveCamera(vp)->mode != CAMMODE_COCKPIT) {
                if ((!Ctrl_IsActionDown(vp, ACT_LOOK) || g_CtrlAxes[vp][1] == 0.0f) &&
                    !Ctrl_IsActionDown(0, ACT_LOOK_YAW_PLUS) && !Ctrl_IsActionDown(0, ACT_LOOK_YAW_MINUS) &&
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
                if ((!Ctrl_IsActionDown(vp, ACT_LOOK) || g_CtrlAxes[vp][0] == 0.0f) &&
                    !Ctrl_IsActionDown(0, ACT_LOOK_PITCH_MINUS) && !Ctrl_IsActionDown(0, ACT_LOOK_PITCH_PLUS) &&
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
#ifdef RE_ENHANCEMENTS
            if ((cv->craftType == CRAFT_YWING || tie_HasBombs(cv->craftType)) && Secondary_GetAmmo()
#else
            if (cv->craftType == CRAFT_YWING && Secondary_GetAmmo()
#endif
                && Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT &&
                (Cockpit_GetHideTimer() > 0.0f || Secondary_IsType4Active()))
                cam->lookPitch = 45.0f;
        }
        if (cam->mode == CAMMODE_COCKPIT) {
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
    if (Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT) {
        Mtx_FromEuler(&rot, cam->lookYaw, cam->lookPitch, 0.0f);
        hal_MtxMul(cam->follow, &rot, &cam->view);
    } else if (!g_PauseActive) {
        Mtx_FromEuler(&rot, cam->lookYaw, 0.0f, 0.0f);
        hal_MtxMul(&cam->view, &rot, &cam->view);
    }
    cam->view.t = t;
}
RE_HOOK(0x0046078C, Camera_UpdateLook);

void __cdecl Ctrl_SetActionHeldTime(s32 unused, s32 action, s32 seconds);   // controller.c

static void Camera_PickMode(s32 vp, CraftVars* cv, s32 mode)
{
    Camera_SetMode(vp, mode, 0);
    cv->cameraMode = mode;
    g_LoopFlags &= ~LOOP_NO_HUD;
}

static void Camera_PickHandOff(s32 vp, CraftVars* cv, Camera* from, s32 slot)
{
    Camera_HandOff(vp, from, &g_Cameras[vp][slot], &cv->orient, 0.75f, 0.0f);
    cv->cameraMode = slot;
    g_LoopFlags &= ~LOOP_NO_HUD;
}

#ifdef RE_ENHANCEMENTS
s32 Ctrl_IsJoyActionHeld(s32 action);   // controller.c

// Not in the original, where the button leaves the view there: the joystick's look back (slot 9) lasts while it is held. The
// craft's own mode (CraftVars.cameraMode) stays as it is, and its camera comes back where it was, seen from the craft.
// True while held.
static bool Camera_HoldLookBack(s32 vp, CraftVars* cv, Camera* from)
{
    static bool held[MAX_VIEWPORTS];
    static HalMatrix place[MAX_VIEWPORTS];
    Camera* back = &g_Cameras[vp][9];
    const bool down = Ctrl_IsJoyActionHeld(ACT_VIEW_SLOT_9) && !(g_GameInfo.flags & GAMEF_DEMO);
    if (down && !held[vp] && from != back) {
        HalMatrix toCraft;
        hal_MtxInverse(&toCraft, &cv->orient);
        hal_MtxMul(&toCraft, &from->view, &place[vp]);
        Camera_SetMode(vp, back->slot, 0);
        g_LoopFlags &= ~LOOP_NO_HUD;
    } else if (!down && held[vp] && from == back && cv->cameraMode != back->slot) {
        Camera* to = &g_Cameras[vp][cv->cameraMode];
        hal_MtxMul(&cv->orient, &place[vp], &to->view);
        to->pos = to->view.t;
        Camera_SetMode(vp, to->slot, 0);
    }
    held[vp] = down;
    return down;
}
#endif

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
// The debug code at the end is constant false in the original (if (0)): a pause turns into the free-look
// camera (tracking camera 1 at the craft), and a second step goes back to the craft's own camera.
void __cdecl Camera_Control(void)
{
    for (s32 vp = 0; vp < MAX_VIEWPORTS; vp++) {
        CraftVars* cv = Player_Craft(vp);
        if (cv == NULL)
            Assert_Fail("cv != NULL", k_cameraFile, 0xb18);
        Camera* from = Viewport_ActiveCamera(vp);
        if ((from->flags & CAMF_NO_SNAP) &&
            !((from->flags & CAMF_NO_SNAP) && from->slot == 3 && !(from->flags & CAMF_RESPAWN)))
            continue;
        if (!g_Players[vp].active || (cv->statusFlags & CRAFTST_OUT_OF_BOUNDS) || g_PauseActive || g_PlayerDying ||
            !(cv->statusFlags & CRAFTST_PLAYER))
            continue;
#ifdef RE_ENHANCEMENTS
        if (Camera_HoldLookBack(vp, cv, from))
            continue;
        from = Viewport_ActiveCamera(vp);
#endif
        if (Ctrl_IsActionDown(vp, ACT_REAR_VIEW)) {
            Camera* rear = &g_Cameras[vp][13];
            rear->flags &= ~CAMF_NO_SNAP2;
            rear->pos = cv->orient.t;
            rear->view = cv->orient;
            if (from != rear) {
                Camera_SetMode(vp, rear->slot, 0);
                g_LoopFlags |= LOOP_NO_HUD;
            }
            Camera_SaveListenerPos();
            Ctrl_SetActionHeldTime(vp, ACT_REAR_VIEW, 0);
        } else if (Ctrl_IsActionDown(vp, ACT_NEXT_VIEW)) {
            if (from->mode == CAMMODE_FREE)
                g_LoopFlags &= ~LOOP_NO_HUD;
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
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_SLOT_5)) {
            Camera_PickMode(vp, cv, 5);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_SLOT_1)) {
            Camera_PickHandOff(vp, cv, from, 1);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_SLOT_2)) {
            Camera* to = &g_Cameras[vp][2];
#ifndef RE_V10
            if (Player_Craft(to->viewport)->craftType == CRAFT_NABOO)
                Camera_SetMode(vp, to->slot, 0);
            else
#endif
                Camera_HandOff(vp, from, to, &cv->orient, 0.75f, 0.0f);
            cv->cameraMode = 2;
            g_LoopFlags &= ~LOOP_NO_HUD;
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_SLOT_11)) {
            Camera_PickMode(vp, cv, 11);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_SLOT_10)) {
            Camera_PickMode(vp, cv, 10);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_SLOT_12)) {
            Camera_PickMode(vp, cv, 12);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_TOGGLE)) {
            if (Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT)
                Camera_PickHandOff(vp, cv, from, 2);
            else
                Camera_PickMode(vp, cv, 0);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_LEFT)) {
            Camera_PickMode(vp, cv, Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT ? 14 : 6);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_RIGHT)) {
            Camera_PickMode(vp, cv, Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT ? 15 : 8);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_FRONT)) {
            Camera_PickMode(vp, cv, Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT ? 0 : 7);
        } else if (Ctrl_IsActionDown(vp, ACT_VIEW_SLOT_9)) {
            Camera_PickMode(vp, cv, 9);
        }
    }
    if (0) {
        if (!g_PlayerDying) {
            Camera* old = Viewport_ActiveCamera(0);
            if (g_PauseActive) {
                if (old->type == CAM_HAND_OFF)
                    old->flags &= ~CAMF_ENABLED;
                Camera* cam = &g_TrackCameras[0][1];
                cam->flags |= CAMF_ENABLED | CAMF_NO_ROLL | CAMF_NO_SNAP | CAMF_FREE_LOOK;
                cam->type = CAMTYPE_EULER;
                cam->mode = CAMMODE_FREE;
                cam->pos = Player_Craft(0)->orient.t;
                cam->view = Player_Craft(0)->orient;
                g_Viewports[0].camera = cam;
                cam->blendTime = 0.0f;
                cam->blendDelay = 0.0f;
                g_PlayerDying = 1;
                g_PauseRequested = 1;
                g_PauseActive = 0;
                Ctrl_UnlatchAction(0, ACT_FIRE);
                Camera_Switch(0, 1, 0);
                do
                    gsys_PollInput();
                while (g_JoystickButtons != 0);
            }
        } else if (!g_MissionOver) {
            Camera_SetMode(0, Player_Craft(0)->cameraMode, 1);
            g_PlayerDying = 0;
            g_MissionOver = 0;
        }
    } else if (g_PlayerDying && 0) {
        if (!g_MissionOver) {
            g_PauseRequested = 0;
            g_MissionOver = 1;
        } else {
            g_PauseRequested = 1;
            g_MissionOver = 0;
        }
        do
            gsys_PollInput();
        while (g_JoystickButtons != 0);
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
    if (old->type == CAM_HAND_OFF) {
        Camera_ReleaseTarget(old->blendA);
        old->blendA->flags &= ~CAMF_ENABLED;
        Camera_ReleaseTarget(old->blendB);
        old->blendB->flags &= ~CAMF_ENABLED;
    }
    Camera_ReleaseTarget(old);
    g_Viewports[vp].camera = cam;
    cam->flags |= CAMF_ENABLED;
    if (!(cam->flags & CAMF_RESPAWN) && keepView) {
        cam->view = old->view;
        cam->pos = cam->view.t;
        cam->speed = cam->baseSpeed;
        cam->maxSpeed = cam->baseSpeed;
    }
    Camera_UpdateChase(cam, 1.0f / 30.0f);
    Camera_Update(&g_Viewports[cam->viewport], cam, 1.0f / 30.0f);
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
    if (Viewport_ActiveCamera(vp)->mode == CAMMODE_COCKPIT && (crt_rand() & 3) != 0)
        return;
    HalMatrix* orient = &Player_Craft(vp)->orient;
    Camera* cam = &g_TrackCameras[vp][1];
    Camera_ResetState(cam);
    cam->flags |= CAMF_ENABLED | CAMF_NO_ROLL | CAMF_NO_SNAP | CAMF_TRACKING;
    cam->restDist = 1.0f;
    cam->groundClearance = 1.5f;
    u16 kind = (u16)(crt_rand() & 3);
    if (Viewport_ActiveCamera(vp)->mode == CAMMODE_CHASE_2)
        kind = 3;
    HalVec3 dir = {orient->m[2], orient->m[5], orient->m[8]};
    switch (kind) {
    case 1:
        cam->type = CAMTYPE_EULER;
        cam->mode = CAMMODE_ORBIT;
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
        cam->mode = CAMMODE_ORBIT;
        cam->maxSpeed = 5.0f;
        cam->speed = 5.0f;
        cam->restDist = (f32)((cam_fabs(Camera_RandSpread(6.4f)) + 10.0) * 0.25);
        cam->orbitDistRate = 0.0f;
        cam->rollRate = 0.075f;
        cam->flags |= CAMF_TRACKING;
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
        cam->mode = CAMMODE_CHASE_1;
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
        cam->mode = CAMMODE_FREE;
        cam->flags |= CAMF_LEASH | CAMF_TRACKING;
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
    cam->target_matrix = orient;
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
// moves the camera back along the ray to d (twice the near distance) from the hit point. Then
// Camera_GroundClearance. Skipped on level 10 and in the cockpit view; other cameras only get
// the ground clearance.
void __cdecl Camera_ClipToWorld(Camera* cam)
{
    Viewport* v = &g_Viewports[cam->viewport];
    if (g_CurrentLevelId == LEVEL_TALORAAN || Viewport_ActiveCamera(cam->viewport)->mode == CAMMODE_COCKPIT)
        return;
    if ((cam->flags & CAMF_RESPAWN) || (cam->flags & CAMF_LOOK_ANGLES)) {
        Camera_GroundClearance(cam);
        return;
    }
    if (cam == Viewport_ActiveCamera(cam->viewport)) {
        s32 w = v->view.hal.width;
        s32 h = v->view.hal.height;
        f32 fov = v->view.hal.fovDeg;
        HalVec3 c;
        c.x = (f32)((double)(-w) / 2.0 * (240.0 / (double)h));
        c.y = (f32)((double)(-h) / 2.0 * (240.0 / (double)h));
        f32 a = (fov + 2.0f) / 2.0f * 3.1415927f / 180.0f;
        f32 t = (f32)(crt_sin(a) / crt_cos(a));
        c.z = 120.0f / t;
        f32 d = v->view.hal.zNear * 2.0f;   // 0.1171875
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
            if (World_LineOfSight(&cam->pos, &dir, (void*)RE_ADDR(0x007064A4), &hit)) {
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
// Quirks kept: the target point (target * offset, or an unset local when the offset is zero) is
// computed and never used, and fmod(lookYaw, 180) is called and its result thrown away.
void __cdecl Camera_UpdateOrbit(Camera* cam, f32 dt)
{
    HalQuat yaw, pitch, q;
    HalMatrix rot = *cam->target_matrix;
    HalVec3 offset = cam->offset;
    HalVec3 targetPoint, targetPointSaved;   // targetPointSaved is never set, as in the original
    if (offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f) {
        hal_MtxTransformPoint(&rot, &offset, &targetPoint);
        targetPointSaved = targetPoint;
    } else {
        targetPoint = targetPointSaved;
    }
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
        hal_MtxTransformPoint(cam->target_matrix, &p, &p);
    } else {
        p.x = p.x + cam->target_matrix->t.x;
        p.y = p.y + cam->target_matrix->t.y;
        p.z = p.z + cam->target_matrix->t.z;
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
    if (cam->mode != CAMMODE_FREE)
        return;
    f32 speed = 0.0f, roll = 0.0f, pitch = 0.0f, yaw = 0.0f;
    if (Ctrl_IsActionDown(0, ACT_LOOK) &&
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
    } else if (Ctrl_IsActionDown(0, ACT_LOOK_YAW_PLUS) || Ctrl_IsActionDown(0, ACT_LOOK_YAW_MINUS) ||
               Ctrl_IsActionDown(0, ACT_LOOK_PITCH_MINUS) || Ctrl_IsActionDown(0, ACT_LOOK_PITCH_PLUS)) {
        if (Ctrl_IsActionDown(0, ACT_LOOK_YAW_PLUS))
            yaw = 45.0f * dt;
        if (Ctrl_IsActionDown(0, ACT_LOOK_YAW_MINUS))
            yaw = -45.0f * dt;
        if (Ctrl_IsActionDown(0, ACT_LOOK_PITCH_MINUS))
            pitch = -45.0f * dt;
        if (Ctrl_IsActionDown(0, ACT_LOOK_PITCH_PLUS))
            pitch = 45.0f * dt;
    } else if (Ctrl_IsActionDown(0, ACT_VIEW) && ((g_PlayerCtrlFlags[0] & CTRLF_ALT_MODE) || g_PlayerDying)) {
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

// 0x004642db: end of the dying camera. ref names a cutscene camera actor whose nextOfs names
// where to go on: actor type 1 = the craft's start, type 2 = copy the
// actor position into the craft body, type 0x26 = a cutscene camera (loop event 0x40). Every
// other case raises loop event 0x80 (respawn).
void __cdecl Camera_Respawn(s32 vp, const char* ref)
{
    CraftVars* cv = Player_Craft(vp);
    const char* name = NULL;
    Camera_ReleaseTarget(Viewport_ActiveCamera(vp));
    if (ref != NULL) {
        CutsceneCamActor* actor = cam_ActorFind(ref);
        name = (const char*)actor + actor->nextOfs;
    }
    if (ref == NULL || *name == '-' || *name == '\0') {
        g_LoopEvents |= LOOPEV_RESPAWN;
        return;
    }
    LevelActor* gp = cam_ActorFind(name);
    if (gp == NULL)
        Assert_Fail("gp != NULL", k_cameraFile, 0x106f);
    switch (gp->BaseType) {
    case ACTORTYPE_CHECKPOINT:
        cv->body.frame.pos.x = gp->pos.x;
        cv->body.frame.pos.y = gp->pos.y;
        cv->body.frame.pos.z = gp->pos.z;
        g_LoopEvents |= LOOPEV_RESPAWN;
        break;
    case ACTORTYPE_START:
        Trails_KillAll(0);
        Craft_PlaceAtStart(cv, NULL);
        g_LoopEvents |= LOOPEV_RESPAWN;
        break;
    case ACTORTYPE_CUTSCENE_CAMERA:
        cut_scene_camera_name = name;
        g_LoopEvents |= LOOPEV_CUTSCENE;
        break;
    default:
        g_LoopEvents |= LOOPEV_RESPAWN;
        break;
    }
}
RE_HOOK(0x004642DB, Camera_Respawn);


// 0x004601d3: per-frame camera update. In loop mode 5 only the active camera; otherwise every
// enabled camera of the 16 slots and the 4 tracking cameras: the hand-off delay counts down
// (its overshoot starts the blend time), then the target check, the position (Camera_UpdateChase)
// and the orientation (Camera_Update). Then look control and, with flag 0x40, the tracking
// check of the active camera (also for an inactive viewport).
static void Camera_UpdateOne(void* viewport, Camera* cam, f32 dt)
{
    if (cam->blendDelay > 0.0f) {
        cam->blendDelay = cam->blendDelay - dt;
        if (!(cam->blendDelay >= 0.0f)) {
            cam->blendTime = -cam->blendDelay;
            cam->blendDelay = 0.0f;
        }
    } else {
        cam->blendTime = cam->blendTime + dt;
    }
    Camera_CheckTarget(cam);
    Camera_UpdateChase(cam, dt);
    Camera_Update(viewport, cam, dt);
}

#ifdef RE_ENHANCEMENTS
bool Secondary_BombSight(HalVec3* at, bool* known);     // xwing.c

// Not in the original, whose bomb sight looks down only from the cockpit (Camera_UpdateLook): with the sight of the Y-wing or the TIE
// bomber up, the cameras behind the ship look down as well, half way to where the bomb would land: it is in the lower half of the
// picture. The camera's own view, from which the next one is made, is put back before that (Camera_BombLookEnd).
static struct {
    Camera* cam;                // turned down now, or NULL
    HalMatrix own, turned;      // its views
    f32 pitch, speed;           // degrees down, and a second
} s_bombLook;

static void Camera_BombLookEnd(void)
{
    Camera* cam = s_bombLook.cam;
    if (cam != NULL && memcmp(&cam->view, &s_bombLook.turned, sizeof cam->view) == 0)
        cam->view = s_bombLook.own;
    s_bombLook.cam = NULL;
}

static void Camera_BombLook(Camera* cam, f32 dt)
{
    const CraftVars* cv = Player_Craft(cam->viewport);
    const HalMatrix* m = &cam->view;
    HalVec3 at;
    bool known;
    f32 goal = 0.0f;
    if (cv == NULL || (cv->craftType != CRAFT_YWING && !tie_HasBombs(cv->craftType)) || cam->type != CAMTYPE_CHASE || cam->mode == CAMMODE_COCKPIT || g_PlayerDying ||
        !(cv->statusFlags & CRAFTST_PLAYER)) {
        s_bombLook.pitch = s_bombLook.speed = 0.0f;
        return;
    }
    if (Secondary_BombSight(&at, &known)) {
        goal = 20.0f;
        if (known) {
            const HalVec3 d = {at.x - m->t.x, at.y - m->t.y, at.z - m->t.z};
            const f32 ahead = d.x * m->m[2] + d.y * m->m[5] + d.z * m->m[8];
            const f32 down = d.x * m->m[1] + d.y * m->m[4] + d.z * m->m[7];     // y goes down
            goal = Math_Atan2(down, ahead) * 57.295776f * 0.5f;
            goal = goal < 0.0f ? 0.0f : goal > 30.0f ? 30.0f : goal;
        }
    }
    if (g_LoopMode == LOOPMODE_PLAY) {      // a damped spring: starts and stops gently, most of the way in 1.3 s
        const f32 rate = 3.0f, off = s_bombLook.pitch - goal, step = (s_bombLook.speed + rate * off) * dt;
        const f32 left = (f32)__builtin_exp((double)(-rate * dt));
        s_bombLook.speed = (s_bombLook.speed - rate * step) * left;
        s_bombLook.pitch = goal + (off + step) * left;
    }
    if (!(s_bombLook.pitch > 0.05f))
        return;
    HalMatrix rot;
    s_bombLook.own = cam->view;
    Mtx_FromEuler(&rot, 0.0f, s_bombLook.pitch, 0.0f);
    hal_MtxMul(&cam->view, &rot, &cam->view);
    cam->view.t = s_bombLook.own.t;
    s_bombLook.turned = cam->view;
    s_bombLook.cam = cam;
}
#endif

void __cdecl Camera_UpdateAll(f32 dt)
{
#ifdef RE_ENHANCEMENTS
    Camera_BombLookEnd();
#endif
    for (s32 i = 0; i < MAX_VIEWPORTS; i++) {
        Viewport* viewport = &g_Viewports[i];
        if (viewport->active) {
            if (g_LoopMode == LOOPMODE_PAUSED) {
                Camera_CheckTarget(Viewport_ActiveCamera(i));
                Camera_UpdateChase(Viewport_ActiveCamera(i), dt);
                Camera_Update(viewport, Viewport_ActiveCamera(i), dt);
            } else {
                for (s32 k = 0; k < 16; k++) {
                    Camera* cam = &g_Cameras[i][k];
                    if (cam->flags & CAMF_ENABLED)
                        Camera_UpdateOne(viewport, cam, dt);
                }
                for (s32 k = 0; k < 4; k++) {
                    Camera* cam = &g_TrackCameras[i][k];
                    if (cam->flags & CAMF_ENABLED)
                        Camera_UpdateOne(viewport, cam, dt);
                }
            }
        }
        Camera_UpdateLook(Viewport_ActiveCamera(i), dt);
        if (Viewport_ActiveCamera(i)->flags & CAMF_TRACKING)
            Camera_UpdateTracking(Viewport_ActiveCamera(i), dt);
    }
#ifdef RE_ENHANCEMENTS
#ifdef RE_VR
    if (!vr_Running())          // the player's own head looks
#endif
    if (g_Viewports[0].active)
        Camera_BombLook(Viewport_ActiveCamera(0), dt);
#endif
}
RE_HOOK(0x004601D3, Camera_UpdateAll);

// 0x004606cb: first object of list (not the player's own object) whose model the ray
// from + delta hits; 0xffff if none or in loop mode 5.
u16 __cdecl Camera_FindVisibleObject(HalVec3* from, HalVec3* delta, s32 player, u16 list, WorldHit* out)
{
    if (g_LoopMode == LOOPMODE_PAUSED)
        return NODE_NIL;
    u16 self = g_Players[player].objId;
    ObjListIter it;
    for (u16 id = List_First(list, &it); id != NODE_NIL; id = List_Next(&it)) {
        GameObj* obj = Obj_Get(id);
        if (obj->inst != NULL && id != self && Model_RayTest(obj->inst, from, delta, out))
            return id;
    }
    return NODE_NIL;
}
RE_HOOK(0x004606CB, Camera_FindVisibleObject);

// 0x004604c6: cameras with flag 0x40 (death views) keep the craft in sight. When the ground
// is between the target point and the camera for over 0.5 s, the camera jumps to the hit point.
// When an object of list OBJLIST_SOLID is in the way for over 0.5 s, the camera rises at 1 per
// second (y points down). blockedTimer is the timer. Not on level 10 or in loop mode 5.
void __cdecl Camera_UpdateTracking(Camera* cam, f32 dt)
{
    if (g_CurrentLevelId == LEVEL_TALORAAN || g_LoopMode == LOOPMODE_PAUSED || cam->target_matrix == NULL)
        return;
    HalVec3 p, d;
    HalVec3 off = cam->targetOffset;
    hal_MtxTransformPoint(cam->target_matrix, &off, &p);
    d.x = cam->pos.x - p.x;
    d.y = cam->pos.y - p.y;
    d.z = cam->pos.z - p.z;
    WorldHit hit;
    if (World_LineOfSight(&p, &d, (void*)RE_ADDR(0x007064A4), &hit)) {
        cam->blockedTimer = cam->blockedTimer + dt;
        if (cam->blockedTimer > 0.5f) {
            cam->pos = hit.pos;
            cam->view.t = cam->pos;
            Camera_ClipToWorld(cam);
            Camera_SaveListenerPos();
            cam->blockedTimer = 0.0f;
        }
        return;
    }
    u16 id = Camera_FindVisibleObject(&p, &d, cam->viewport, g_ObjListIds[OBJLIST_SOLID], &hit);
    if (id == NODE_NIL) {
        cam->blockedTimer = 0.0f;
        return;
    }
    cam->blockedTimer = cam->blockedTimer + dt;
    if (cam->blockedTimer > 0.5f) {
        Obj_GetFrame(id);   // the original computes the distance to it and never uses it
        cam->pos.y = cam->pos.y - 1.0f * dt;
        cam->view.t.y = cam->pos.y;
        Camera_ClipToWorld(cam);
        Camera_SaveListenerPos();
    }
}
RE_HOOK(0x004604C6, Camera_UpdateTracking);

// 0x0046127b: per-frame camera settings from the craft's Control (not while paused or after
// the mission). For each enabled chase camera that looks at orient: the rest distance (mode 2:
// camHeight / 5, mode 3: camHeight, else camDist with maxSpeed = zoom * baseSpeed), and the
// look-back blend: with the look-back option (g_PlayerCtrlFlags 0x2000000), action 0x10 held,
// free look on (or dying), the craft in control and no snapping camera, blendTimer rises to
// 1 s, else falls to 0. offset and targetOffset blend from offsetAlt and lerpFrom to
// straight behind (x and y 0) by blendTimer. On the speeder (type 8) slots 0 and 1 use
// camHeight / 2 while looking back (camHeight with actions 0xa or 0xb).
void __cdecl Camera_UpdateCraft(s32 player, f32 camDist, f32 camHeight, HalMatrix* orient, f32 zoom, f32 dt)
{
    if (g_PauseRequested || g_MissionOver || g_PauseActive)
        return;
    for (s32 i = 0; i < MAX_CAMERAS; i++) {
        Camera* cam = &g_Cameras[player][i];
        if (!(cam->flags & CAMF_ENABLED) || cam->type != CAMTYPE_CHASE || cam->target_matrix != orient)
            continue;
        if (cam->mode == CAMMODE_CHASE_2) {
            cam->restDist = camHeight / 5.0f;
        } else if (cam->mode == CAMMODE_COCKPIT) {
            cam->restDist = camHeight;
        } else {
            cam->restDist = camDist;
            cam->maxSpeed = zoom * cam->baseSpeed;
        }
        if ((g_PlayerCtrlFlags[player] & CTRLF_ROLL_BUTTON) && Ctrl_IsActionDown(player, ACT_VIEW) &&
            ((g_PlayerCtrlFlags[player] & CTRLF_ALT_MODE) || g_PlayerDying) &&
            !(Player_Craft(player)->statusFlags & CRAFTST_OUT_OF_BOUNDS) && !(Viewport_ActiveCamera(player)->flags & CAMF_NO_SNAP)) {
            cam->blendTimer = cam->blendTimer + dt;
            if (cam->blendTimer > 1.0f)
                cam->blendTimer = 1.0f;
        } else {
            cam->blendTimer = cam->blendTimer - dt;
            if (!(cam->blendTimer >= 0.0f))
                cam->blendTimer = 0.0f;
        }
        if (Player_Craft(cam->viewport)->craftType == CRAFT_NABOO && cam->slot < 2 &&
            Ctrl_IsActionDown(cam->viewport, ACT_VIEW) &&
            ((g_PlayerCtrlFlags[cam->viewport] & CTRLF_ALT_MODE) || g_PlayerDying)) {
            cam->restDist = camHeight / 2.0f;
            if (Ctrl_IsActionDown(cam->viewport, ACT_AIRBRAKE_L) || Ctrl_IsActionDown(cam->viewport, ACT_AIRBRAKE_R))
                cam->restDist = camHeight;
        }
        HalVec3 back = {0.0f, 0.0f, cam->offsetAlt.z};
        HalVec3 backTarget = {0.0f, 0.0f, cam->lerpFrom.z};
        Camera_LerpPos(&cam->offset, &back, &cam->offsetAlt, cam->blendTimer / 1.0f);
        Camera_LerpPos(&cam->targetOffset, &backTarget, &cam->lerpFrom, cam->blendTimer / 1.0f);
    }
}
RE_HOOK(0x0046127B, Camera_UpdateCraft);

s16 __cdecl App_GetScreenWidth(void);    // main.c
s16 __cdecl App_GetScreenHeight(void);   // main.c
#define g_ViewportRects RE_ARRAY(0x005F5640, s32)   // [vp][4]: width, height, centre x, centre y

// 0x00461711: reset the viewports and their cameras. Viewport: inactive, camera slot 0, empty
// lists, size from g_ViewportRects, fov 65, near 0.1171875, far 93.75, identity view. In this
// build g_DrawPlayerList is set to 1 first, so viewport 0 (g_AltViewport) gets the screen size.
void __cdecl Camera_Init(void)
{
    g_DrawPlayerList = 1;
    for (s32 i = 0; i < MAX_VIEWPORTS; i++) {
        Camera_ResetViewport(i);
        Viewport* v = &g_Viewports[i];
        v->active = 0;
        v->camera = &g_Cameras[i][0];
        HalView* r = &v->view.hal;
        r->root = NULL;
        r->lights = NULL;
        r->backBitmaps = NULL;
        r->bitmaps = NULL;
        r->width = g_ViewportRects[i * 4 + 0];
        r->height = g_ViewportRects[i * 4 + 1];
        r->centerX = g_ViewportRects[i * 4 + 2];
        r->centerY = g_ViewportRects[i * 4 + 3];
        r->fovDeg = 65.0f;
        r->zNear = 0.1171875f;
        r->zFar = 93.75f;
        hal_MtxIdentity(&v->view.matrix);
    }
    g_AltViewport = &g_Viewports[0];
    if (g_DrawPlayerList == 1) {
        g_AltViewport->active = 1;
        HalView* r = &g_AltViewport->view.hal;
        r->width = (u16)App_GetScreenWidth();
        r->height = (u16)App_GetScreenHeight();
        r->centerX = r->width / 2;
        r->centerY = r->height / 2;
    } else {
        for (s32 i = 0; i < MAX_VIEWPORTS; i++)
            g_Viewports[i].active = 1;
    }
}
RE_HOOK(0x00461711, Camera_Init);

// 0x00462ec7: the view while the player's craft explodes: tracking camera 1 orbits the craft
// (Camera_UpdateOrbit) at 2.5..4.5, from the current view, at a random yaw and pitch.
void __cdecl Camera_StartExplodeView(CraftVars* craft)
{
    s32 vp = craft->player;
    HalMatrix* orient = &Player_Craft(vp)->orient;
    Camera* cam = &g_TrackCameras[vp][1];
    Camera_ResetState(cam);
    cam->flags = CAMF_ENABLED | CAMF_NO_ROLL | CAMF_NO_SNAP | CAMF_TRACKING;
    cam->restDist = 1.0f;
    cam->groundClearance = 1.5f;
    cam->type = CAMTYPE_EULER;
    cam->mode = CAMMODE_FREE;
    cam->maxSpeed = 0.0f;
    cam->speed = 0.0f;
    cam->restDist = (f32)((cam_fabs(Camera_RandSpread(6.4f)) + 10.0) * 0.25);
    cam->orbitDistRate = 0.0f;
    cam->rollRate = 0.075f;
    cam->lookYaw = (f32)cam_fabs(Camera_RandSpread(0.17777778f));
    cam->orbitYawRate = 0.0f;
    cam->lookPitch = (f32)cam_fabs(Camera_RandSpread(1.0666667f));
    cam->offset = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->offsetAlt = cam->offset;
    cam->view = Viewport_ActiveCamera(vp)->view;
    cam->pos = cam->view.t;
    Camera_ClipToWorld(cam);
    cam->follow = orient;
    cam->target_matrix = orient;
    cam->targetOffset = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->lerpFrom = (HalVec3){0.0f, 0.0f, 0.0f};
    Camera_UpdateOrbit(cam, 1.0f / 30.0f);
    Camera_Switch(vp, 1, 0);
}
RE_HOOK(0x00462EC7, Camera_StartExplodeView);

// 0x004638eb: tow cable view (tracking camera 3, set up by Camera_TrackObject): its follow
// matrix g_CamCutsceneMtx takes the craft matrix, moved to 1 above and 0.75 ahead of the craft,
// then 2 further out horizontally from the tracked object and 0.25 higher. Not while the tow
// cutscene camera (g_CameraTracking) runs. dt is unused.
void __cdecl Camera_UpdateTowView(s32 vp, f32 dt)
{
    (void)dt;
    if (g_CameraTracking)
        return;
    Camera* cam = &g_TrackCameras[vp][3];
    if (!(cam->flags & CAMF_ENABLED))
        return;
    *cam->follow = Player_Craft(vp)->orient;
    HalVec3 p = {0.0f, -1.0f, 0.75f};
    hal_MtxTransformPoint(cam->follow, &p, &p);
    HalVec3 t = cam->target_matrix->t;
    p.x = p.x - t.x;
    p.y = p.y - t.y;
    p.z = p.z - t.z;
    HalVec3 out = {p.x, 0.0f, p.z};
    Vec_SafeNormalize(&out);
    Vec_Scale(&out, 2.0f, &out);
    out.x = p.x + out.x;
    out.y = p.y + out.y;
    out.z = p.z + out.z;
    p.x = t.x + out.x;
    p.y = t.y + out.y;
    p.z = t.z + out.z;
    p.y = p.y - 0.25f;
    g_CamCutsceneMtx.t = p;
}
RE_HOOK(0x004638EB, Camera_UpdateTowView);

// 0x00463aa8: tow cable view: tracking camera 3 chases g_CamCutsceneMtx (Camera_UpdateTowView)
// and looks at the object target (7.5 above its origin; y points down), from the current view.
void __cdecl Camera_TrackObject(s32 vp, u16 target_id)
{
    if (target_id == NODE_NIL)
        Assert_Fail("target_id != NODE_NIL", k_cameraFile, 0xf11);
    Camera* cam = &g_TrackCameras[vp][3];
    Camera_ResetState(cam);
    GameObj* obj = Obj_Get(target_id);
    if (obj == NULL)
        Assert_Fail("obj != NULL", k_cameraFile, 0xf19);
    ModelInst* inst = obj->inst;
    if (inst == NULL)
        return;
    cam->targetRef = Obj_MakeRef(NODE_NIL, target_id);
    cam->flags = CAMF_ENABLED | CAMF_NO_ROLL | CAMF_NO_SNAP;
    cam->target_matrix = &inst->nodes[0].local;
    cam->follow = &g_CamCutsceneMtx;
    cam->offset = (HalVec3){0.0f, 0.0f, 0.0f};
    cam->offsetAlt = cam->offset;
    cam->targetOffset = (HalVec3){0.0f, -7.5f, 0.0f};
    cam->lerpFrom = cam->targetOffset;
    cam->eulerSrc = NULL;
    cam->blendTimer = 0.0f;
    cam->minDt = 0.0f;
    cam->respawnTimer = 0.0f;
    g_CameraTracking = 0;
    g_TowCamObj = target_id;
    Camera_UpdateTowView(vp, 0.0f);
    cam->type = CAMTYPE_CHASE;
    cam->mode = CAMMODE_CHASE_1;
    cam->restDist = 0.5f;
    cam->orbitDistRate = 0.0f;
    cam->speed = 0.0f;
    cam->maxSpeed = 3.5f;
    cam->baseSpeed = 3.5f;
    cam->groundClearance = 0.3515625f;
    cam->view = Viewport_ActiveCamera(vp)->view;
    Mtx_ToEuler(&cam->view, &cam->pos, cam->euler);
    if (Viewport_ActiveCamera(vp)->type == CAM_HAND_OFF)
        Camera_Switch(vp, 3, 1);
    else
        Camera_HandOff(vp, Viewport_ActiveCamera(vp), cam, NULL, 1.0f, 0.0f);
}
RE_HOOK(0x00463AA8, Camera_TrackObject);

void __cdecl Secondary_FreeAll(void);   // xwing.c

// 0x00463fe8 (vp, cam): the tow cable cutscene camera. cam takes a copy of the active camera
// (which hands its target ref over) and becomes a fixed camera beside the cable's anchor object
// g_TowCamObj: 37.5 to one side, 100 up, 150 ahead, or 50 to one side and 112.5 ahead looking
// 12.5 up and 50 ahead (random). It respawns (Camera_Respawn) after 7 s. Not while a snapping
// camera other than slot 3 is active (then g_CameraTracking is cleared).
void __cdecl Camera_UpdateCutscene(s32 v, Camera* cam)
{
    Camera* active = Viewport_ActiveCamera(v);
    if ((active->flags & CAMF_NO_SNAP) && active->slot != 3) {
        g_CameraTracking = 0;
        return;
    }
    if (v < 0)
        Assert_Fail("v >= 0", k_cameraFile, 0xf75);
    if (v >= MAX_VIEWPORTS)
        Assert_Fail("v < MAX_VIEWPORTS", k_cameraFile, 0xf76);
    *cam = *Viewport_ActiveCamera(v);
    Viewport_ActiveCamera(v)->targetRef = NODE_NIL;
    cam->slot = 2;
    cam->type = CAMTYPE_EULER;
    cam->mode = CAMMODE_FREE;
    cam->respawnTimer = 7.0f;
    cam->speed = 0.0f;
    cam->maxSpeed = 0.0f;
    HalVec3 local;
    f32 side;
    if (cam_fabs(Camera_RandSpread(64.0f)) > 0.5) {
        side = 37.5f;
        if (cam_fabs(Camera_RandSpread(64.0f)) > 0.5)
            side = side * -1.0f;
        local = (HalVec3){side, -100.0f, 150.0f};
        cam->targetOffset = (HalVec3){0.0f, 0.0f, 0.0f};
    } else {
        side = 50.0f;
        if (cam_fabs(Camera_RandSpread(64.0f)) > 0.5)
            side = side * -1.0f;
        local = (HalVec3){side, 0.0f, 112.5f};
        cam->targetOffset = (HalVec3){0.0f, -12.5f, 50.0f};
    }
    if (g_TowCamObj == NODE_NIL)
        return;
    ModelInst* inst = Obj_Get(g_TowCamObj)->inst;
    if (inst == NULL)
        return;
    cam->flags = CAMF_ENABLED | CAMF_NO_ROLL | CAMF_NO_SNAP | CAMF_RESPAWN;
    cam->target_matrix = &inst->nodes[0].local;
    hal_MtxTransformPoint(cam->target_matrix, &local, &cam->pos);
    cam->lerpFrom = cam->targetOffset;
    cam->follow = NULL;
    cam->eulerSrc = NULL;
    cam->view.t = cam->pos;
    Camera_ClipToWorld(cam);
}
RE_HOOK(0x00463FE8, Camera_UpdateCutscene);

// 0x00463d33 (vp, name): start a level cutscene camera (tracking camera 2) at the level actor
// name: its position and X/Y/Z rotation (+0x10, +0x1c..+0x24), its duration (+0x60) as the
// respawn timer, and the actor named at +0x64 (unless "-") as the object it looks at. While
// the tow cutscene runs (g_CameraTracking) the camera is set up by Camera_UpdateCutscene. Only
// in loop modes 0 and 7. The name is kept in respawnRef for Camera_Respawn.
void __cdecl Camera_StartCutscene(s32 vp, const char* name)
{
    Secondary_FreeAll();
    if (g_LoopMode != LOOPMODE_PLAY && g_LoopMode != LOOPMODE_CUTSCENE)
        return;
    Camera* cam = &g_TrackCameras[vp][2];
    if (Viewport_ActiveCamera(vp)->flags & CAMF_RESPAWN)
        g_CameraTracking = 0;
    Camera_ResetState(cam);
    cam->flags = CAMF_ENABLED | CAMF_NO_ROLL | CAMF_NO_SNAP | CAMF_RESPAWN;
    if (!g_CameraTracking) {
        CutsceneCamActor* cp = cam_ActorFind(name);
        if (cp == NULL)
            Assert_Fail("cp != NULL", k_cameraFile, 0xfee);
        cam->pos = cp->hdr.pos;
        Mtx_FromEuler(&cam->view, 0.0f, 0.0f, 0.0f);
        hal_MtxRotateX(&cam->view, cp->hdr.euler.x);
        hal_MtxRotateY(&cam->view, cp->hdr.euler.y);
        hal_MtxRotateZ(&cam->view, cp->hdr.euler.z);
        cam->view.t = cam->pos;
        HalVec3 unused;
        Mtx_ToEuler(&cam->view, &unused, cam->euler);
        Camera_ClipToWorld(cam);
        cam->respawnTimer = cp->duration;
        const char* lookName = (const char*)cp + cp->lookAtOfs;
        if (*lookName != '-') {
            LevelActor* look = cam_ActorFind(lookName);
            if (look != NULL) {
                u16 id = look->objId;
                if (id != NODE_NIL) {
                    ModelInst* inst = Obj_Get(id)->inst;
                    if (inst != NULL) {
                        cam->target_matrix = &inst->nodes[0].local;
                        cam->offset = (HalVec3){0.0f, 0.0f, 0.0f};
                        cam->targetOffset = (HalVec3){0.0f, 0.0f, 0.0f};
                        cam->lerpFrom = (HalVec3){0.0f, 0.0f, 0.0f};
                        cam->type = CAMTYPE_EULER;
                        cam->mode = CAMMODE_FREE;
                        cam->targetRef = Obj_MakeRef(NODE_NIL, id);
                    }
                }
            }
        }
    } else {
        Camera_UpdateCutscene(vp, cam);
    }
    Camera_Switch(vp, 2, 0);
    cam->respawnRef = name;
}
RE_HOOK(0x00463D33, Camera_StartCutscene);

// 0x004645a1: per-frame camera update, then each active viewport takes its camera's view.
void __cdecl Camera_Frame(f32 dt)
{
    Camera_UpdateAll(dt);
    for (s32 i = 0; i < MAX_VIEWPORTS; i++) {
        Viewport* v = &g_Viewports[i];
        if (v->active)
            Camera_ApplyView(&v->view, v->camera);
    }
}
RE_HOOK(0x004645A1, Camera_Frame);

// hal, hooked in src/hal.
s32 hal_GetVendorQuirk(void);
u8 hal_FinishView(void);
u8 __fastcall hal_SetClearRectList(ClearRectList* list);
u8 __fastcall hal_SetBorderFlagA(u8 on);
u8 __fastcall hal_SetBorderFlagB(u8 on);
u8 __fastcall hal_SetBorderFlagC(u8 on);
u8 __fastcall hal_RenderView(HalView* view);
void __cdecl Cockpit_GetClipRange(f32* nearZ, f32* farZ);   // cockpit.c

// 0x00464604: draw each active viewport. The view's root takes each of the viewport's draw
// lists in turn: list 0 and list 1 (bitmaps off; clear flag A off after each),
// then the root the view had before (bitmaps on), then list 2 if set (with the cockpit's
// near/far planes from Cockpit_GetClipRange, flags A and B on, C off), then list 3 with an
// identity view matrix. Before list 0 the viewport's rectangles are cleared; on level 7, or
// with vendor quirk bits 0-1, the whole screen is cleared; on level 10 nothing is cleared.
void __cdecl Camera_RenderViews(void)
{
    for (s32 i = 0; i < MAX_VIEWPORTS; i++) {
        Viewport* v = &g_Viewports[i];
        if (!v->active)
            continue;
        HalView* view = &v->view.hal;
        HalNode** lists = v->drawList;
        if (hal_GetVendorQuirk() & 3) {
            hal_SetClearRectList(NULL);
            hal_SetBorderFlagA(1);
        } else if (g_CurrentLevelId == LEVEL_TALORAAN) {
            hal_SetBorderFlagA(0);
        } else if (v->clear.count == 0) {
            if (g_CurrentLevelId == LEVEL_KILE_II) {
                hal_SetClearRectList(NULL);
                hal_SetBorderFlagA(1);
            } else {
                hal_SetBorderFlagA(0);
            }
        } else {
            hal_SetClearRectList(&v->clear);
            hal_SetBorderFlagA(1);
        }
        HalNode* overlay = view->root;
        view->root = lists[0];
        HalBitmap* bitmaps = view->bitmaps;
        HalBitmap* backBitmaps = view->backBitmaps;
        view->backBitmaps = NULL;
        view->bitmaps = NULL;
        hal_RenderView(view);
        hal_FinishView();
        hal_SetBorderFlagA(0);
        view->root = lists[1];
        view->backBitmaps = NULL;
        view->bitmaps = NULL;
        hal_RenderView(view);
        hal_FinishView();
        hal_SetBorderFlagA(0);
        view->root = overlay;
        hal_RenderView(view);
        view->root = lists[2];
        if (view->root != NULL) {
            hal_FinishView();
            f32 zNear = view->zNear;
            f32 zFar = view->zFar;
            Cockpit_GetClipRange(&view->zNear, &view->zFar);
            vr_SetView(VR_VIEW_COCKPIT);
            hal_SetBorderFlagA(1);
            hal_SetBorderFlagC(0);
            hal_SetBorderFlagB(1);
            hal_SetClearRectList(NULL);
            hal_RenderView(view);
            hal_SetBorderFlagC(1);
            hal_SetBorderFlagA(0);
            view->zNear = zNear;
            view->zFar = zFar;
        }
        hal_FinishView();
        view->bitmaps = bitmaps;
        view->backBitmaps = backBitmaps;
        view->root = lists[3];
        vr_SetView(VR_VIEW_HUD);
        HalMatrix* m = &v->view.matrix;
        HalMatrix saved = *m;
        hal_MtxIdentity(m);
        hal_RenderView(view);
        *m = saved;
        vr_SetView(VR_VIEW_WORLD);
    }
}
RE_HOOK(0x00464604, Camera_RenderViews);


// ---------------------------------------------------------------------------------------------
// Ray tests against models (0x00464840..0x00465e03). They follow the camera code in camera.c.

RE_FUNC(0x00465E74, f32*, __cdecl, mdl_GetBoundingSphere, (void* inst));   // Object_GetBoundingSphere
RE_FUNC(0x00465E03, HalMatrix*, __cdecl, mdl_GetWorldMatrix, (void* node, void* scratch));   // Object_GetWorldMatrix
RE_FUNC(0x00568AC0, f32, __fastcall, mdl_VecNormalizeTo, (HalVec3* out, HalVec3* in));   // hal_VecNormalizeTo

#define MDL_SPHERE_VOLUME 4.1887903f   // 4/3 pi (float at 0x5c02cc)
#define MDL_PI            3.1415927f   // float at 0x5c02e8

static f32 Mdl_Dot(const f32* n, const HalVec3* v) { return n[0] * v->x + n[1] * v->y + n[2] * v->z; }

// Squared length of column `c` of the matrix's 3x3 part.
static f32 Mdl_ColLen2(const HalMatrix* m, s32 c)
{
    return m->m[c] * m->m[c] + m->m[c + 3] * m->m[c + 3] + m->m[c + 6] * m->m[c + 6];
}

// Unit column `c`. The original scales x by the unrounded reciprocal and y, z by the
// reciprocal rounded to a float.
static void Mdl_UnitAxis(const HalMatrix* m, s32 c, f32* n)
{
    double inv = 1.0 / crt_sqrt(Mdl_ColLen2(m, c));
    f32 invf = (f32)inv;
    n[0] = (f32)(inv * m->m[c]);
    n[1] = m->m[c + 3] * invf;
    n[2] = invf * m->m[c + 6];
}

// True when a and b (distances of the box's two faces of one axis from the origin) are on the
// same side: a ray parallel to that axis's faces then misses the box.
static s32 Mdl_SameSide(f32 a, f32 b)
{
    return (!(a < 0.0f) && !(b < 0.0f)) || (a < 0.0f && b < 0.0f);
}

// Box shape: slab test along the node's three axes. `face` is the axis whose slab the ray
// enters last, +3 when it enters through the max face.
static s32 Mdl_RayBox(HalMatrix* m, ModelShape* s, HalVec3* origin, HalVec3* delta, WorldHit* out)
{
    HalVec3 lo, hi;   // the corners, relative to the origin
    hal_MtxTransformPoint(m, &s->box.min, &lo);
    lo.x -= origin->x;
    lo.y -= origin->y;
    lo.z -= origin->z;
    hal_MtxTransformPoint(m, &s->box.max, &hi);
    hi.x -= origin->x;
    hi.y -= origin->y;
    hi.z -= origin->z;

    f32 n[3], dd, t, tIn, tOut;
    s32 face;

    // x axis: sets the entry and exit.
    Mdl_UnitAxis(m, 0, n);
    dd = Mdl_Dot(n, delta);
    if (dd == 0.0f) {
        if (Mdl_SameSide(Mdl_Dot(n, &lo), Mdl_Dot(n, &hi)))
            return 0;
        tOut = 10000.0f;
        tIn = -10000.0f;
        // Quirk: the face picked for a ray parallel to x depends on delta.y. The y and z axes
        // replace it whenever they move the entry.
        face = delta->y == 0.0f ? 2 : 1;
    } else if (dd < 0.0f) {
        tOut = Mdl_Dot(n, &lo) / dd;
        tIn = Mdl_Dot(n, &hi) / dd;
        face = 3;
    } else {
        tIn = Mdl_Dot(n, &lo) / dd;
        tOut = Mdl_Dot(n, &hi) / dd;
        face = 0;
    }

    // y axis. A parallel ray skips the entry/exit check after it.
    Mdl_UnitAxis(m, 1, n);
    dd = Mdl_Dot(n, delta);
    if (dd == 0.0f) {
        if (Mdl_SameSide(Mdl_Dot(n, &lo), Mdl_Dot(n, &hi)))
            return 0;
    } else {
        if (dd < 0.0f) {
            t = Mdl_Dot(n, &lo) / dd;
            if (t < tOut)
                tOut = t;
            t = Mdl_Dot(n, &hi) / dd;
            if (t > tIn) {
                tIn = t;
                face = 4;
            }
        } else {
            t = Mdl_Dot(n, &lo) / dd;
            if (t > tIn) {
                tIn = t;
                face = 1;
            }
            t = Mdl_Dot(n, &hi) / dd;
            if (t < tOut)
                tOut = t;
        }
        if (tOut < tIn)
            return 0;
    }

    // z axis.
    Mdl_UnitAxis(m, 2, n);
    dd = Mdl_Dot(n, delta);
    if (dd == 0.0f) {
        if (Mdl_SameSide(Mdl_Dot(n, &lo), Mdl_Dot(n, &hi)))
            return 0;
    } else if (dd < 0.0f) {
        t = Mdl_Dot(n, &lo) / dd;
        if (t < tOut)
            tOut = t;
        t = Mdl_Dot(n, &hi) / dd;
        if (t > tIn) {
            tIn = t;
            face = 5;
        }
    } else {
        t = Mdl_Dot(n, &lo) / dd;
        if (t > tIn) {
            tIn = t;
            face = 2;
        }
        t = Mdl_Dot(n, &hi) / dd;
        if (t < tOut)
            tOut = t;
    }

    if (!(tIn < tOut) || tIn > 1.0f || !(tOut >= 0.0f))
        return 0;
    if (out == NULL)
        return 1;
    if (tIn < 0.0f) {
        // The origin is inside the box.
        tIn = 0.0f;
        mdl_VecNormalizeTo(&out->normal, delta);
        out->pos = *origin;
        out->dist = 0.0f;   // set again below
        out->frac = 0.0f;
    } else {
        // Normal of the entry face, pointing into the box.
        f32 scale;
        if (face < 3) {
            scale = (f32)(1.0 / crt_sqrt(Mdl_ColLen2(m, face)));
        } else {
            face -= 3;
            scale = (f32)(-1.0 / crt_sqrt(Mdl_ColLen2(m, face)));
        }
        out->normal.x = m->m[face] * scale;
        out->normal.y = m->m[face + 3] * scale;
        out->normal.z = m->m[face + 6] * scale;
        out->frac = tIn;
        out->pos.x = delta->x * tIn + origin->x;
        out->pos.y = delta->y * tIn + origin->y;
        out->pos.z = delta->z * tIn + origin->z;
    }
    out->dist = (f32)((double)tIn * crt_sqrt(delta->x * delta->x + delta->y * delta->y + delta->z * delta->z));
    // Volume of the box.
    f32 sx = (f32)(crt_sqrt(Mdl_ColLen2(m, 0)) * (double)(s->box.max.x - s->box.min.x));
    f32 sy = (f32)(crt_sqrt(Mdl_ColLen2(m, 1)) * (double)(s->box.max.y - s->box.min.y));
    f32 sz = (f32)(crt_sqrt(Mdl_ColLen2(m, 2)) * (double)(s->box.max.z - s->box.min.z));
    out->impact = sx * sy * sz;
    return 1;
}

// Cylinder shape, upright in world space: the caps first, then the side.
static s32 Mdl_RayCylinder(HalMatrix* m, ModelShape* s, HalVec3* origin, HalVec3* delta, WorldHit* out)
{
    HalVec3 base, rel;
    hal_MtxTransformPoint(m, &s->cyl.base, &base);
    rel.x = base.x - origin->x;
    rel.y = base.y - origin->y;
    rel.z = base.z - origin->z;
    f32 yScale = (f32)crt_sqrt(Mdl_ColLen2(m, 1));
    f32 top = s->cyl.height * yScale + rel.y;   // top cap height above the origin
    f32 r2 = Mdl_ColLen2(m, 0) * s->cyl.radius2;
    f32 tIn, tOut;

    if (delta->y == 0.0f) {
        if (rel.y > 0.0f || top < 0.0f)
            return 0;
        tIn = -1000.0f;
        tOut = 1000.0f;
    } else {
        f32 t0 = rel.y / delta->y;
        f32 t1 = top / delta->y;
        if (t0 < t1) {
            tIn = t0;
            tOut = t1;
        } else {
            tIn = t1;
            tOut = t0;
        }
        if (tIn > 0.0f && tIn < 1.0f) {
            f32 dx = rel.x - delta->x * tIn;
            // Quirk: the original keeps dz in top's variable. When the cap is missed, the
            // inside test and the inside volume below read dz instead of the top height.
            top = rel.z - delta->z * tIn;
            if (dx * dx + top * top < r2) {
                if (out == NULL)
                    return 1;
                out->frac = tIn;
                out->pos.x = delta->x * tIn + origin->x;
                out->pos.y = delta->y * tIn + origin->y;
                out->pos.z = delta->z * tIn + origin->z;
                out->normal.x = 0.0f;
                out->normal.z = 0.0f;
                out->normal.y = delta->y < 0.0f ? -1.0f : 1.0f;
                out->dist = (f32)((double)tIn *
                                  crt_sqrt(delta->x * delta->x + delta->y * delta->y + delta->z * delta->z));
                out->impact = (f32)(crt_sqrt(Mdl_ColLen2(m, 1)) * (double)(MDL_PI * r2 * s->cyl.height));
                return 1;
            }
        }
    }

    f32 along = rel.x * delta->x + rel.z * delta->z;
    f32 dist2 = rel.x * rel.x + rel.z * rel.z;
    if (dist2 < r2 && rel.y < 0.0f && top >= 0.0f) {
        // The origin is inside the cylinder.
        if (out == NULL)
            return 1;
        out->dist = 0.0f;
        out->frac = 0.0f;
        out->pos = *origin;
        out->normal.x = rel.x;
        out->normal.z = rel.z;
        out->normal.y = 0.0f;
        hal_VecNormalize(&out->normal);
        out->impact = MDL_PI * r2 * (top - rel.y);
        return 1;
    }
    if (dist2 > r2 && along < 0.0f)
        return 0;   // outside and moving away
    f32 dxz2 = delta->x * delta->x + delta->z * delta->z;
    if (dxz2 == 0.0f)
        return 0;
    f32 disc = (r2 - dist2) + along * along / dxz2;
    if (!(disc > 0.0f))
        return 0;
    f32 len = (f32)crt_sqrt(dxz2);
    f32 root = (f32)crt_sqrt(disc);
    f32 t = (along / len - root) / len;
    if (t < 0.0f || !(t < 1.0f) || t <= tIn || !(t < tOut))
        return 0;
    if (out == NULL)
        return 1;
    out->frac = t;
    out->pos.x = delta->x * t + origin->x;
    out->pos.y = delta->y * t + origin->y;
    out->pos.z = delta->z * t + origin->z;
    out->normal.x = base.x - out->pos.x;
    out->normal.y = 0.0f;
    out->normal.z = base.z - out->pos.z;
    hal_VecNormalize(&out->normal);
    out->dist = (f32)((double)t * crt_sqrt(delta->x * delta->x + delta->y * delta->y + delta->z * delta->z));
    out->impact = (f32)(crt_sqrt(Mdl_ColLen2(m, 1)) * (double)(MDL_PI * r2 * s->cyl.height));
    return 1;
}

// 0x00464ae4 (was Camera_ClipObject): the ray against the model's collision shapes. The first
// shape hit in list order wins, not the nearest. out (when not NULL) also gets the named node of
// that shape. An unknown shape type ends the test as a miss.
s32 __cdecl Model_RayTestShapes(void* inst, HalVec3* origin, HalVec3* delta, WorldHit* out)
{
    u8 scratch[0x60];   // two 0x30-byte matrices for Object_GetWorldMatrix, as in the original
    u32 node = 0;
    HalMatrix* m = &((ModelInst*)inst)->nodes[0].local;   // node 0's matrix
    ModelDef* def = ((ModelInst*)inst)->def;

    for (ModelShape* s = def->shapes; s->node != 0xff; s++) {
        if (s->node != node) {
            node = s->node;
            m = mdl_GetWorldMatrix(&((ModelInst*)inst)->nodes[node], scratch);
        }
        s32 hit;
        if (s->type == MODELSHAPE_BOX)
            hit = Mdl_RayBox(m, s, origin, delta, out);
        else if (s->type == MODELSHAPE_CYLINDER)
            hit = Mdl_RayCylinder(m, s, origin, delta, out);
        else
            return 0;
        if (!hit)
            continue;
        if (out != NULL) {
            out->part = NULL;
            ModelNodeName* nn = def->nodeNames;
            if (nn != NULL) {
                for (; nn->name[0] != 0; nn++) {
                    if (nn->node == node) {
                        out->part = nn;
                        break;
                    }
                }
            }
        }
        return 1;
    }
    return 0;
}
RE_HOOK(0x00464AE4, Model_RayTestShapes);

// 0x00464840: the ray origin..origin+delta against the model's bounding sphere, then its
// collision shapes when it has any. Quirk: the sphere test has no lower bound on t, so a
// sphere behind the origin still counts when the origin is inside it.
s32 __cdecl Model_RayTest(void* inst, HalVec3* origin, HalVec3* delta, WorldHit* out)
{
    f32* sphere = mdl_GetBoundingSphere(inst);   // centre xyz, radius squared
    f32 rx = sphere[0] - origin->x;
    f32 ry = sphere[1] - origin->y;
    f32 rz = sphere[2] - origin->z;
    f32 along = rx * delta->x + ry * delta->y + rz * delta->z;
    f32 dist2 = rx * rx + ry * ry + rz * rz;
    if (dist2 > sphere[3] && along < 0.0f)
        return 0;   // outside and moving away
    f32 dd = delta->x * delta->x + delta->y * delta->y + delta->z * delta->z;
    f32 disc = (sphere[3] - dist2) + along * along / dd;
    if (!(disc > 0.0f))
        return 0;
    double lenD = crt_sqrt(delta->x * delta->x + delta->y * delta->y + delta->z * delta->z);
    f32 len = (f32)lenD;
    f32 t = (f32)((double)(along / lenD) - crt_sqrt(disc));   // distance to the entry point
    if (t > len)
        return 0;
    if (((ModelDef*)((ModelInst*)inst)->def)->shapes != NULL)
        return Model_RayTestShapes(inst, origin, delta, out) != 0;
    if (out != NULL) {
        out->frac = t / len;
        out->pos.x = delta->x * out->frac + origin->x;
        out->pos.y = delta->y * out->frac + origin->y;
        out->pos.z = delta->z * out->frac + origin->z;
        out->normal.x = sphere[0] - out->pos.x;
        out->normal.y = sphere[1] - out->pos.y;
        out->normal.z = sphere[2] - out->pos.z;
        hal_VecNormalize(&out->normal);
        out->dist = (f32)crt_sqrt(dd * out->frac * out->frac);
        out->impact = (f32)((double)(MDL_SPHERE_VOLUME * sphere[3]) * crt_sqrt(sphere[3]));   // volume
        out->part = NULL;
    }
    return 1;
}
RE_HOOK(0x00464840, Model_RayTest);

RE_VAR_DATA(0x005F7810, 0x24, void*[9], g_CraftCameraTables,
{
    (void*)RE_ADDR(0x005F6910), (void*)RE_ADDR(0x005F6CD0), (void*)RE_ADDR(0x005F5650), (void*)RE_ADDR(0x005F7090),
    (void*)RE_ADDR(0x005F6190), (void*)RE_ADDR(0x005F5A10), (void*)RE_ADDR(0x005F5DD0), (void*)RE_ADDR(0x005F6550),
    (void*)RE_ADDR(0x005F7450),
});
