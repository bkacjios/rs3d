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
RE_FUNC(0x0046296C, void, __cdecl, Camera_SetupForCraft, (void* table, s32 vp, ObjBody* body, f32 scale, s32 mode));
RE_FUNC(0x0045D8F0, void, __cdecl, Camera_SetTargets, (s32 vp, Camera* from, Camera* to, HalMatrix* m, f32 a, f32 b));
RE_FUNC(0x0045DE4D, void, __cdecl, Camera_SetMode, (s32 vp, s32 mode, s32 arg));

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
        Camera_SetTargets(vp, Viewport_ActiveCamera(vp), to, &Player_Craft(vp)->orient, 1.0f, 1.0f);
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

#define g_TrackCameras    (((Camera (*)[4])(0x007064C0)))   // [viewport][4] object-tracking cameras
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
    cam->unk_d8 = 0.0f;
    cam->lookPitch = 0.0f;
    cam->unk_dc = 0.0f;
    cam->unk_d4 = 80.0f;
    cam->unk_e4 = -45.0f;
    cam->unk_e8 = 45.0f;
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

