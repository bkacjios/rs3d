// Object type Atpt (original src/Objects/ATPT.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Walkers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x00491FDD: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x00491FDD, Atpt_PlaySfx_21);

// 0x00492005: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x2a, 0x7D, 0x50);
}
RE_HOOK(0x00492005, Atpt_PlaySfx_2a);

// 0x00492155: one-shot positional sound 0x62
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_62(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.3f, 0x62, 0x78, 0x28);
}
RE_HOOK(0x00492155, Atpt_PlaySfx_62);

// 0x0049217D: one-shot positional sound 99
__attribute__((noinline)) void __cdecl Atpt_PlaySfx_63(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 12.0f, 0.3f, 99, 0x78, 0x28);
}
RE_HOOK(0x0049217D, Atpt_PlaySfx_63);

// 0x0049280C: signed XZ angle
f32 __cdecl Atpt_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0049280C, Atpt_SignedAngleXZ);

// 0x004928B1: signed pitch angle
f32 __cdecl Atpt_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004928B1, Atpt_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004922BB: like Atst_SelectTarget; finding one sets the state to ATPT_WALKING
__attribute__((noinline)) void __cdecl Atpt_SelectTarget(ATPT_OBJECT_VARS* vars, f32 dt)
{
    AtptActor* actor = vars->l3dParam;
    if (Ai_SelectTarget(vars->ai, actor->targetMode1, actor->targetMode2, dt) != 0)
        vars->state = ATPT_WALKING;
}
RE_HOOK(0x004922BB, Atpt_SelectTarget);

// 0x00492914: hit flash timer and its recoil
__attribute__((noinline)) void __cdecl Atpt_UpdateTimers(ATPT_OBJECT_VARS* vars, f32 dt)
{
    Obj_StepFlashTimer(&vars->flash, &vars->recoil, dt);
}
RE_HOOK(0x00492914, Atpt_UpdateTimers);

// 0x0049230A: formation following (pitch, yaw); returns 1 when the group code moved the walker
__attribute__((noinline)) u8 __cdecl Atpt_UpdateFollowLeader(ATPT_OBJECT_VARS* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(vars->ai) == 1) {
        ObjBody saved = vars->body;
        Obj_TiltFrameForFollow(&vars->body.frame, &saved.frame, vars->pitch, vars->yaw);
        if (AiGroup_UpdateFollow(vars->ai) == 1)
            followed = 1;
        vars->body = saved;
    }
    return followed;
}
RE_HOOK(0x0049230A, Atpt_UpdateFollowLeader);

// Parameter block of message 10 sent to a freshly fired walker shell (see ATAT.c).
typedef struct PtShotInit PtShotInit;
struct PtShotInit {
    u16 field_00;
    u16 leader;
    u8  pad_04[8];
    f32 field_0c;
    f32 field_10;
};

// 0x004921A5: AI gun callback. Locator "a_b" with sub index `which`; which 0 re-arms the aim and clears `flash`.
// Fires weapon type 4. Always returns 0.
__attribute__((noinline)) s32 __cdecl Atpt_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {2.0f, 2.0f, 2.0f};
    ATPT_OBJECT_VARS* vars = obj->data;
    ObjFrame gun;
    Model_GetLocator(vars->inst, "a_b", which, &gun, NULL, 0);
    if (which == 0) {
        Ai_SetGunTarget(vars->ai, 1.0f / 15.0f, 0);
        vars->flash = 0.0f;
    }
    if (AiMove_GunAimSpeed(vars->ai, &gun, 0, NULL) == 1) {
        PtShotInit init;
        init.field_00 = 0;
        init.leader = AiGroup_GetLeader(vars->ai);
        init.field_0c = 5.0f;
        init.field_10 = ByDifficulty(vars->l3dParam->shotTurn);
        u16 shot = Ai_FireWeapon(vars->ai, SHOT_LASER_TIE, &gun, kSpread, 1, 10.0f, -1.0f);
        msg_SendToList(shot, MSG_MODIFY_SHOT, &init);
        Obj_PlaySfx3D(&vars->body.frame.pos, 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x004921A5, Atpt_AimGun);

// 0x0049202D: the footsteps of the current clip (soundPhase and nextSound over clipLength, soundIndex the next event).
// Events alternate sounds 0x62 / 0x63.
__attribute__((noinline)) void __cdecl Atpt_AdvanceAnim(ATPT_OBJECT_VARS* vars, f32 dt, u8 hold)
{
    const f32* times;
    const s8* actions;
    switch (vars->clip) {
    case ANIM_TYPE_WALK: times = ((const f32*)(RE_ADDR(0x005FCCE0))); actions = ((const s8*)(RE_ADDR(0x005FCCF4))); break;
    case ANIM_TYPE_START: times = ((const f32*)(RE_ADDR(0x005FCCF8))); actions = ((const s8*)(RE_ADDR(0x005FCD08))); break;
    case ANIM_TYPE_STOP: times = ((const f32*)(RE_ADDR(0x005FCD10))); actions = ((const s8*)(RE_ADDR(0x0064C3B0))); break;
    default: return;
    }
    Obj_AdvanceAnim(s16, &vars->body.frame.pos, dt, hold, &vars->soundPhase, &vars->clipLength, &vars->phase, &vars->soundIndex,
                    &vars->nextSound, times, actions, Atpt_PlaySfx_62, Atpt_PlaySfx_63);
}
RE_HOOK(0x0049202D, Atpt_AdvanceAnim);

static const char kAtptFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATPT.c";

// 0x004929A9: starts the clip that `request` asks for (WALKER_REQ_START also starts it from phase 0; without a request
// it does nothing, but the old animation is already freed); same scheme as Atst_SwitchAnim.
__attribute__((noinline)) void __cdecl Atpt_SwitchAnim(ATPT_OBJECT_VARS* atpt)
{
    asys_DisableTrack(atpt->AnimationHandle);
    asys_Free(atpt->AnimationObjectHandle);
    switch (atpt->request) {
    case WALKER_REQ_STOP:
        atpt->clip = ANIM_TYPE_STOP;
        atpt->clipLength = 1.0f / (atpt->clipLength * atpt->stride);
        atpt->stride = 0.14399999380111694f / atpt->scale;
        break;
    case WALKER_REQ_START:
        atpt->phase = 0.0f;
        atpt->clip = ANIM_TYPE_START;
        atpt->clipLength = 1.0f / (atpt->clipLength * atpt->stride);
        atpt->stride = 0.07499999552965164f / atpt->scale;
        break;
    case WALKER_REQ_WALK:
        atpt->clip = ANIM_TYPE_WALK;
        atpt->clipLength = 1.0f / (atpt->clipLength * atpt->stride);
        atpt->stride = 0.05999999865889549f / atpt->scale;
        break;
    default:
        return;
    }
    atpt->clipLength = 1.0f / (atpt->clipLength * atpt->stride);
    atpt->AnimationObjectHandle = asys_Create(atpt->inst->nodes[0].child, atpt->AnimationData[atpt->clip]);
    if (atpt->AnimationObjectHandle == 0)
        Assert_Fail("atpt->AnimationObjectHandle != 0", kAtptFile, 0x278);
    atpt->AnimationHandle = asys_EnableTrack(atpt->AnimationObjectHandle, 0);
    if (atpt->AnimationHandle == 0)
        Assert_Fail("atpt->AnimationHandle != 0", kAtptFile, 0x27a);
    asys_SetLength(atpt->AnimationObjectHandle, atpt->clipLength);
    Atpt_AdvanceAnim(atpt, 10.0f, 1);
    atpt->request = WALKER_REQ_NONE;
}
RE_HOOK(0x004929A9, Atpt_SwitchAnim);

// 0x004906C0: level reset hook, clears the speech time
#define g_AtptSpeechTime RE_GLOBAL(0x0064C3AC, f32)   // mission time before the next "hit" speech
void __cdecl Atpt_ResetLevel() { *(u32*)&g_AtptSpeechTime = 0; }
RE_HOOK(0x004906C0, Atpt_ResetLevel);

// ---- round 4 ---------------------------------------------------------------------------------------------------

// 0x00491E4F: AI reset callback (same shape as Atst_OnAiReset). A dead walker gets state ATPT_DEAD. A live one:
// ATPT_NEW, flash 1, recoil 0, unk_6e 0, TrackingSpeed = ten times the actor's (asserted > 0).
__attribute__((noinline)) void __cdecl Atpt_OnAiReset(GameObj* obj)
{
    ATPT_OBJECT_VARS* atpt = obj->data;
    if (Ai_InitHealth(atpt->ai, &atpt->l3dParam->base.health,
                      atpt->l3dParam) < 1) {
        atpt->state = ATPT_DEAD;
        return;
    }
    AtptActor* actor = atpt->l3dParam;
    atpt->state = ATPT_NEW;
    atpt->flash = 1.0f;
    atpt->recoil = 0.0f;
    atpt->unk_6e = 0;
    atpt->TrackingSpeed = ByDifficulty(atpt->l3dParam->trackSpeed);
    atpt->TrackingSpeed = atpt->TrackingSpeed * 10.0f;
    if (atpt->TrackingSpeed <= 0.0f)
        Assert_Fail("atpt->TrackingSpeed > 0.0f", kAtptFile, 0xd4);
    AtptActor* a2 = atpt->l3dParam;
    Ai_InitWander(atpt->ai, ByDifficulty(a2->cone), ByDifficulty(a2->range),
                  ByDifficulty(a2->playerCone), ByDifficulty(a2->playerRange));
    Ai_SetupGun(atpt->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                actor->gunVariance, (void*)Atpt_AimGun, 0, 10.0f, 15.0f, 0);
    Ai_SetMode(atpt->ai, (s16)atpt->l3dParam->side);
}
RE_HOOK(0x00491E4F, Atpt_OnAiReset);

// 0x004923B1: per-frame turning (see Atst_UpdateMove). Yaw and pitch are both clamped to +-25 degrees, TrackingSpeed is the
// rate. With a formation the walker steers (AiMove_SteerToward, 10 units) toward the leader and aims at the point
// offset by a model-scale dependent vector (the gun muzzle, relative to the body); at most rate*dt degrees per frame.
// Without a formation the tilt eases back to straight ahead at dt*30*rate.
__attribute__((noinline)) void __cdecl Atpt_UpdateMove(ATPT_OBJECT_VARS* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FCCC0)));   // (0, 0, 1)
    if (AiGroup_Leave(vars->ai) == 1 && AiGroup_UpdateFormation(vars->ai) == 1) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(vars->ai, leaderBuf);
        HalVec3 steer;
        AiMove_SteerToward(&vars->body.frame, leader, 10.0f, &steer.x);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, &steer, &local);
        local.x = -0.03391199931502342f * vars->scale + local.x;
        local.y = 13.614700317382812f * vars->scale + local.y;
        local.z = -6.708089828491211f * vars->scale + local.z;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, vars->pitch);
        hal_MtxRotateY(&m, vars->yaw);
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f))
            return;
        if (vars->TrackingSpeed * dt < angle)
            angle = vars->TrackingSpeed * dt;
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atpt_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        vars->yaw = angle;
        vars->pitch = Atpt_SignedAnglePitch(kForward, &axis);
        if (vars->yaw > 25.0f)
            vars->yaw = 25.0f;
        else if (vars->yaw < -25.0f)
            vars->yaw = -25.0f;
        if (vars->pitch > 25.0f)
            vars->pitch = 25.0f;
        else if (vars->pitch < -25.0f)
            vars->pitch = -25.0f;
    } else {
        HalMatrix m;
        hal_MtxSetRotX(&m, vars->pitch);
        hal_MtxRotateY(&m, vars->yaw);
        HalVec3 cur, axis, dir;
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
        if (!(angle > 0.001f))
            return;
        if (dt * 30.0f * vars->TrackingSpeed < angle)
            angle = dt * 30.0f * vars->TrackingSpeed;
        hal_VecCross(&axis, &cur, kForward);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atpt_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        vars->yaw = angle;
        vars->pitch = Atpt_SignedAnglePitch(kForward, &axis);
    }
}
RE_HOOK(0x004923B1, Atpt_UpdateMove);

// 0x00490554: smoke/dust puff at the walker's feet: a short lived (1.5 s) downward drifting emitter, coloured by the
// surface under it (0x7040e0 over land, 0x704080 otherwise).
__attribute__((noinline)) void __cdecl Atpt_SpawnEffects(const HalVec3* pos)
{
    ObjEmitterParams p;
    memset(&p, 0, sizeof p);
    const f32 sizeStartScale = 1.5f, sizeEndScale = 2.25f;
    p.radius = 5.0f;
    p.pos[0] = pos->x;
    p.pos[1] = pos->y;
    p.pos[2] = pos->z;
    p.vel[0] = 0.0f; p.vel[1] = -2.0f; p.vel[2] = 0.0f;
    p.speedVar = 0.0f;
    p.dir[0] = 0.0f; p.dir[1] = 0.0f; p.dir[2] = 1.0f;
    p.side[0] = 1.0f; p.side[1] = 0.0f; p.side[2] = 0.0f;
    p.spawnRadius = 0.1f;
    p.spreadDir = 0;
    p.spreadSide = 0;
    p.rate = 16.0f;
    p.rateVar = 0.0f;
    p.rateDecay = 0.0f;
    p.life = 1.5f;
    p.lifeVar = 0.0f;
    p.drag = 0.8f;
    p.unk58 = 1.0f;
    p.unk5c = 0.0f;
    p.frames = g_ParticleSprites + 0xe;
    p.numFrames = 1;
    p.colors = World_GetSurfaceType(pos->x, pos->z, g_HeightCache) == SURFACE_LAND
                   ? ((u32*)(RE_ADDR(0x007040E0)))
                   : ((u32*)(RE_ADDR(0x00704080)));
    p.numColors = 16;
    p.sizeStart = ((u16)(((s32)(256.0f * sizeStartScale))));
    p.sizeEnd = ((u16)(((s32)(256.0f * sizeEndScale))));
    p.maxParticles = 8;
    p.meshFlags = HALOBJ_QUALITY_BOTH(4);
    p.flags = PF_TRANSLUCENT;
    Particle_CreateEmitter(&p);
}
RE_HOOK(0x00490554, Atpt_SpawnEffects);

// ---- round 9: the message handler ---------------------------------------------------------------------------------

void* AnimSystem_Load(char* Name);   // src/main/misc.c

// 0x004906CF: message handler of the Imperial all-terrain personnel transport walker (AT-PT).
s32 __cdecl Atpt_Handler(GameObj* obj, s16 msg, void* data)
{
    ATPT_OBJECT_VARS* atpt = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        AtptActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(ATPT_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kAtptFile, 0x29c);
        if (!(obj->flags & OBJF_CLONE)) {
            atpt->l3dParam = a;
            atpt->body.frame.pos.x = a->base.hdr.pos.x;
            atpt->body.frame.pos.y = a->base.hdr.pos.y;
            atpt->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->l3dCloneParam;
            atpt->l3dParam = a;
            if (((const LevelActor*)alt->AppearObj)->noHealth == 3) {            // appears at a point actor: its position and the generator's name
                atpt->body.frame.pos = *alt->appearPos;
                pathName = alt->name;
            } else {
                atpt->body.frame.pos.x = 0.0f;
                atpt->body.frame.pos.y = 0.0f;
                atpt->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        atpt->inst = Model_CreateInst("atpt_imp");
        if (atpt->inst == NULL)
            Assert_Fail("atpt->inst != NULL", kAtptFile, 0x2bb);
        atpt->inst->lodDist = (f32*)RE_ADDR(0x005FCCB0);
        Frame_SetRotation(&atpt->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        atpt->body.vel.z = 0.0f;
        atpt->body.vel.y = 0.0f;
        atpt->body.vel.x = 0.0f;
        f32 inv = 1.0f / atpt->inst->def->radius;
        atpt->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &atpt->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, atpt->body.frame.pos.x, atpt->body.frame.pos.y, atpt->body.frame.pos.z);
        obj->frame = &atpt->body.frame;
        obj->inst = atpt->inst;
        atpt->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        s32 cls = a->side;
        atpt->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
        atpt->tnode_Guns = Model_FindNode(atpt->inst, "rohr_tra", &atpt->gunsInfo);
        if (atpt->tnode_Guns == NULL)
            Assert_Fail("atpt->tnode_Guns != NULL", kAtptFile, 0x2d4);
        atpt->tnode_Barrels = Model_FindNode(atpt->inst, "barrel_t", &atpt->barrelsInfo);
        if (atpt->tnode_Barrels == NULL)
            Assert_Fail("atpt->tnode_Barrels != NULL", kAtptFile, 0x2d6);
        atpt->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
        if (a->inRadarList != 0)
            atpt->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
        else
            atpt->radarNode = NODE_NIL;
        atpt->radius = atpt->inst->def->sphereScale * atpt->scale;
        atpt->yaw = 0.0f;
        atpt->pitch = 0.0f;
        atpt->farTicks = 0;
        atpt->shadow = Shadow_Create(6.0f * atpt->scale, 10.0f * atpt->scale, SHADOW_BLOB);
        atpt->shadow->fadeHeight = 1.0f;
        atpt->shadow->offsFwd = 0.0f * atpt->scale;
        atpt->shadow->heightShift = 0.0f;
        atpt->shadow->maxAlpha = 0.6f;
        AiSys_Create(&atpt->ai, 0, obj, (void*)Atpt_OnAiReset, (u16)msg != MSG_CREATE ? (u8*)data : NULL);
        if (pathName[0] != '-') {
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kAtptFile, 0x2f6);
            AtptActor* act = atpt->l3dParam;
            AiMove_StartPathA(atpt->ai, Spline, act->path.SplineSpeed, act->path.start,
                              act->path.liftDist, act->path.liftRoll, 0);
            AiMove_SetFlags(atpt->ai, MOVEF_NOTE_SPEED | MOVEF_NOTE_WAITED | MOVEF_GROUND | MOVEF_GROUND_TILT, 0);
        }
        atpt->clip = ANIM_TYPE_WALK;
        atpt->stride = 0.05999999865889549f / atpt->scale;
        atpt->soundPhase = 0.0f;
        atpt->nextSound = *(f32*)RE_ADDR(0x005FCCE0);         // first event time of the walk clip
        atpt->soundIndex = 0;
        atpt->request = WALKER_REQ_NONE;
        atpt->AnimationData[ANIM_TYPE_WALK] = AnimSystem_Load("reb_stuff/atpt_walk");
        if (atpt->AnimationData[ANIM_TYPE_WALK] == NULL)
            Assert_Fail("atpt->AnimationData[ANIM_TYPE_WALK] != NULL", kAtptFile, 0x305);
        atpt->AnimationData[ANIM_TYPE_START] = AnimSystem_Load("reb_stuff/atpt_start");
        if (atpt->AnimationData[ANIM_TYPE_START] == NULL)
            Assert_Fail("atpt->AnimationData[ANIM_TYPE_START] != NULL", kAtptFile, 0x307);
        atpt->AnimationData[ANIM_TYPE_STOP] = AnimSystem_Load("reb_stuff/atpt_stop");
        if (atpt->AnimationData[ANIM_TYPE_STOP] == NULL)
            Assert_Fail("atpt->AnimationData[ANIM_TYPE_STOP] != NULL", kAtptFile, 0x309);
        atpt->AnimationObjectHandle = asys_Create(atpt->inst->nodes[0].child, atpt->AnimationData[atpt->clip]);
        if (atpt->AnimationObjectHandle == 0)
            Assert_Fail("atpt->AnimationObjectHandle != 0", kAtptFile, 0x30b);
        atpt->AnimationHandle = asys_EnableTrack(atpt->AnimationObjectHandle, 0);
        if (atpt->AnimationHandle == 0)
            Assert_Fail("atpt->AnimationHandle != 0", kAtptFile, 0x30d);
        atpt->phase = (f32)crt_fabs(Obj_RandSigned(64.0f));      // random start phase of the walk cycle
        f32 splineSpeed = atpt->l3dParam->path.SplineSpeed;
        if (splineSpeed == 0.0f || splineSpeed != splineSpeed)               // (the original's test also catches NaN)
            Assert_Fail("atpt->l3dParam->SplineSpeed != 0.0f", kAtptFile, 0x30f);
        atpt->clipLength = 1.0f / (atpt->l3dParam->path.SplineSpeed * atpt->stride);
        asys_SetLength(atpt->AnimationObjectHandle, atpt->clipLength);
        asys_SetTime(atpt->AnimationObjectHandle, 0.0f);
        break;
    }
    case MSG_DESTROY: {
        AtptActor* a = atpt->l3dParam;
        if (atpt->AnimationData[ANIM_TYPE_WALK] != NULL) {
            atpt->AnimationData[ANIM_TYPE_WALK] = NULL;
            asys_DisableTrack(atpt->AnimationHandle);
            asys_Free(atpt->AnimationObjectHandle);
        }
        gsys_free(atpt->shadow);
        Ai_OnDestroyed(atpt->ai, Ai_GetHealth(atpt->ai) <= 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&atpt->ai);
        Model_FreeInst(atpt->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Atpt_UpdateTimers(atpt, dt * 4.0f);
        switch (atpt->state) {
        case ATPT_NEW:
            atpt->state = ATPT_WALKING;
            // fall through
        case ATPT_WALKING:
            switch (atpt->clip) {
            case ANIM_TYPE_WALK:    // walk cycle: the clip wraps at 1.0
                L3d_CheckZone(&atpt->body, dt, atpt->l3dParam->base.zones);
                AiMove_Update(atpt->ai, dt);
                atpt->phase = dt / atpt->clipLength + atpt->phase;
                // volatile: the original reloads the rounded f32; GCC would subtract from the unrounded x87 sum
                if (Rounded(atpt->phase) >= 1.0f) {
                    atpt->phase = Rounded(atpt->phase) - 1.0f;
                    if (atpt->request != WALKER_REQ_NONE)
                        Atpt_SwitchAnim(atpt);
                }
                Atpt_AdvanceAnim(atpt, dt, 0);
                break;
            case ANIM_TYPE_START:    // start clip: when it ends the walk clip goes on
                L3d_CheckZone(&atpt->body, dt, atpt->l3dParam->base.zones);
                AiMove_Update(atpt->ai, dt);
                atpt->phase = dt / atpt->clipLength + atpt->phase;
                // volatile: the original reloads the rounded f32; GCC would subtract from the unrounded x87 sum
                if (Rounded(atpt->phase) >= 1.0f) {
                    atpt->phase = Rounded(atpt->phase) - 1.0f;
                    atpt->request = WALKER_REQ_WALK;
                    Atpt_SwitchAnim(atpt);
                }
                Atpt_AdvanceAnim(atpt, dt, 0);
                break;
            case ANIM_TYPE_STOP:    // stop clip: plays once, then the path parameters apply
                if (atpt->phase < 1.0f) {
                    atpt->phase = dt / atpt->clipLength + atpt->phase;
                    if (atpt->phase >= 1.0f) {
                        atpt->phase = 1.0f;
                        AiMove_SetPathParams(atpt->ai, atpt->waitTime, atpt->waitFlag,
                                             atpt->waitFlagValue, atpt->waitCounter, atpt->waitCount);
                    } else {
                        L3d_CheckZone(&atpt->body, dt, atpt->l3dParam->base.zones);
                        AiMove_Update(atpt->ai, dt);
                        Atpt_AdvanceAnim(atpt, dt, 0);
                    }
                } else {
                    AiMove_Update(atpt->ai, dt);
                    if (atpt->request != WALKER_REQ_NONE)
                        Atpt_SwitchAnim(atpt);
                }
                break;
            default: break;
            }
            asys_SetTime(atpt->AnimationObjectHandle, atpt->phase * atpt->clipLength);
            Atpt_SelectTarget(atpt, dt);
            Atpt_UpdateMove(atpt, dt);
            if (Atpt_UpdateFollowLeader(atpt) == 1)
                Ai_UpdateGun(atpt->ai, dt, 0, 0);
            break;
        case ATPT_DYING: {                                           // dying: one big explosion, then the object is gone
            u8 color[4] = {0x9c, 0x52, 0x10, 0xff};
            f32 size = atpt->scale * 13.333000183105469f;
            HalVec3 center;
            Object_GetCenter(atpt->inst, &center);
            Explosion_Spawn(&center, atpt->radius * 3.0f);
            Shockwave_Spawn(&atpt->body.frame.pos);
            Atpt_PlaySfx_21(&atpt->body.frame.pos);
            if (!1) {   // dead: a switch on the level behind an always true test skips the flashes on levels 3, 6, 9, 0xd
                switch (g_CurrentLevelId) {
                case LEVEL_CORELLIA: case LEVEL_CONSTRUCTION_YARDS: case LEVEL_KESSEL_2: case LEVEL_SULLUST:
                    goto smoke;
                default:
                    break;
                }
            }
            Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * size, 1.2000000476837158f * size, 1.0f, 0.6f);
            Sfx_SpawnExplosionFlash(0x8003, &center, NULL, color, 0.6000000238418579f * size, 1.0f * size, 1.0f, 0.6f);
        smoke:
            Sfx_SpawnSmokeEmitter(&atpt->body.frame.pos, (s16)NODE_NIL, 1.600000023841858f, 1.600000023841858f * size, 1.4f, 1.0f);
            s32 count = crt_rand() % 3 + 4;
            for (s32 i = 0; i < count; i++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, atpt->radius / 2.0f, 0x3c, 0, 0);
                p.x = p.x + center.x;
                p.y = p.y + center.y;
                p.z = p.z + center.z;
                Sfx_RandomRange(&v.x, 3.0f, 4.0f);
                f32 scale = ((f32)(crt_fabs(Obj_RandSigned(320.0f)) + 0.20000000298023224));
                f32 life = ((f32)(crt_fabs(Obj_RandSigned(128.0f)) + 1.399999976158142));
                f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            Shadow_CreateObject(&atpt->body.frame, 14.40000057220459f * atpt->scale, 20.0f * atpt->scale, SHADOW_BURN);
            atpt->state = ATPT_DEAD;
            Obj_Delete(obj->id);
            return 1;
        }
        default: break;
        }
        if (atpt->l3dParam->removeWhenFar == 0 || L3d_IsNearViewer(&atpt->body.frame.pos) != 0) {
            atpt->farTicks = 0;
        } else {
            atpt->farTicks = atpt->farTicks + g_FrameTicks;
            if (atpt->farTicks > 0x14) {            // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(atpt->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (Model_IsVisible(args->view, atpt->inst, &atpt->body.frame, atpt->radius)) {
            if (atpt->state != ATPT_DEAD) {
                // line of sight from the camera to a point just behind the walker: hidden walkers keep their animation frozen
                // (volatile: the original rounds the point to f32 before subtracting the camera position)
                volatile f32 x = atpt->body.frame.pos.x - atpt->body.frame.fwd.x * atpt->scale * 0.30000001192092896f;
                volatile f32 y = atpt->body.frame.pos.y - atpt->scale * 20.0f;
                volatile f32 z = atpt->body.frame.pos.z - atpt->body.frame.fwd.z * atpt->scale * 0.30000001192092896f;
                HalVec3 from, delta;
                from = Viewport_ActiveCamera(0)->view.t;
                delta.x = x - from.x;
                delta.y = y - from.y;
                delta.z = z - from.z;
                if (World_LineOfSight(&from, &delta, g_HeightCache, NULL) == 0)
                    asys_Apply(atpt->AnimationObjectHandle);
                // the guns pivot about their node origin (pitch about X, yaw about Y), the barrels slide back by the recoil
                HalMatrix* m = &atpt->tnode_Guns->local;
                const ModelNodeInfo* info = atpt->gunsInfo;
                hal_MtxAddTranslation(m, -info->pivot.x, -info->pivot.y, -info->pivot.z);
                hal_MtxRotateX(m, atpt->pitch);
                hal_MtxRotateY(m, atpt->yaw);
                hal_MtxAddTranslation(m, info->pivot.x, info->pivot.y, info->pivot.z);
                m = &atpt->tnode_Barrels->local;
                info = atpt->barrelsInfo;
                Obj_NodeMatrixBegin(m, info);
                hal_MtxAddTranslation(m, 0.0f, 0.0f, atpt->recoil * -2.0f);
                Obj_NodeMatrixEnd(m, info);
            }
            Frame_ToMatrix(&atpt->inst->nodes[0].local, &atpt->body.frame, atpt->scale);
            Model_Draw(args->view, atpt->inst, &atpt->body.frame, atpt->radius);
        } else {
            Model_ReleaseSphereSlot(atpt->inst);
            Frame_ToMatrix(&atpt->inst->nodes[0].local, &atpt->body.frame, atpt->scale);
        }
        if (atpt->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &atpt->body.frame, atpt->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = atpt->ai;
        if (Ai_GetHealth(ai) > 0) {
            Sfx_SpawnImpactByType((u8*)data);
            Atpt_PlaySfx_2a(&atpt->body.frame.pos);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                atpt->state = ATPT_DYING;
                Node_Remove(atpt->objNode, obj);
                Node_Remove(atpt->targetNode, obj);
                Node_Remove(atpt->sideNode, obj);
                if (atpt->radarNode != NODE_NIL)
                    Node_Remove(atpt->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);             // (the node id is dropped)
                AtptActor* a = atpt->l3dParam;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
            } else if (hit->shooterId != NODE_NIL && Ai_GetMode(ai) == SIDE_FRIEND && hit->shooterId == (u16)Player_GetObjId(0)
                       && g_AtptSpeechTime < g_MissionTime) {
                // the player shot a friendly-side walker: a speech line, at most every 20 seconds
                g_AtptSpeechTime = g_MissionTime + 20.0f;
                if (g_CurrentLevelId == LEVEL_FEST)
                    Speech_Queue((crt_rand() & 1) ? 0x1f0 : 0x217, 0x73, 0.0f, 0);
                else
                    Speech_Queue(0x217, 0x73, 0.0f, 0);
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_NOTE: {
        ActorNote* ev = data;
        switch ((s8)ev->kind) {
        case NOTE_PATH_WAIT:                                             // new path parameters, applied when the stop clip ends
            atpt->waitFlag = ev->wait.flag;
            atpt->waitFlagValue = ev->wait.flagValue;
            atpt->waitCounter = ev->wait.counter;
            atpt->waitCount = ev->wait.count;
            atpt->waitTime = ev->wait.waitTime;
            atpt->request = WALKER_REQ_STOP;
            break;
        case NOTE_CLIP_SPEED: {                                           // new walking speed
            f32 speed = ev->Now;
            if (speed == 0.0f || speed != speed)
                Assert_Fail("ev->Kind.Speed.Now != 0.0f", kAtptFile, 0x47e);
            atpt->clipLength = 1.0f / (ev->Now * atpt->stride);
            asys_SetLength(atpt->AnimationObjectHandle, atpt->clipLength);
            break;
        }
        case NOTE_WALK:
            atpt->request = WALKER_REQ_START;
            break;
        case NOTE_SIDE:                                             // side change
            if (Ai_GetHealth(atpt->ai) > 0) {
                u32 side = ev->side;
                Node_Remove(atpt->targetNode, obj);
                atpt->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(atpt->sideNode, obj);
                atpt->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (atpt->radarNode != NODE_NIL) {
                    Node_Remove(atpt->radarNode, obj);
                    if (atpt->l3dParam->inRadarList != 0)
                        atpt->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
                }
                Ai_SetMode(atpt->ai, (s16)side);
            }
            break;
        default: break;
        }
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004906CF, Atpt_Handler);
