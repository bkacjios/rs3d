// Object type Atst (original src/Objects/ATST.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Walkers.h"
#include "main/viewport.h"
#include "main/frame_step.h"
#include "main/sfx.h"

// 0x004944CA: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atst_PlaySfx_21_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004944CA, Atst_PlaySfx_21_A);

// 0x004944F2: stops the looping sound emitter
__attribute__((noinline)) void __cdecl Atst_StopLoopSfx(ATST_OBJECT_VARS* vars)
{
    Obj_StopLoopSfxOf(&vars->turnSoundOn, &vars->turnSound);
}
RE_HOOK(0x004944F2, Atst_StopLoopSfx);

// 0x00494667: one-shot positional sound 5
__attribute__((noinline)) void __cdecl Atst_PlaySfx_5(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 18.0f, 0.6f, 5, 0x78, 0x32);
}
RE_HOOK(0x00494667, Atst_PlaySfx_5);

// 0x0049468F: one-shot positional sound 6
__attribute__((noinline)) void __cdecl Atst_PlaySfx_6(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 16.0f, 0.5f, 6, 0x78, 0x32);
}
RE_HOOK(0x0049468F, Atst_PlaySfx_6);

// 0x00494D61: signed XZ angle
__attribute__((noinline)) f32 __cdecl Atst_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x00494D61, Atst_SignedAngleXZ);

// 0x00494E06: signed pitch angle
__attribute__((noinline)) f32 __cdecl Atst_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x00494E06, Atst_SignedAnglePitch);

// 0x004952AF: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atst_PlaySfx_21_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.7f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004952AF, Atst_PlaySfx_21_B);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x00494804: asks the AI to pick a target using the actor's two target modes; finding one sets
// the state to ATST_WALKING.
__attribute__((noinline)) void __cdecl Atst_SelectTarget(ATST_OBJECT_VARS* vars, f32 dt)
{
    AtstActor* actor = vars->l3dParam;
    if (Ai_SelectTarget(vars->ai, actor->targetMode1, actor->targetMode2, dt) != 0)
        vars->state = ATST_WALKING;
}
RE_HOOK(0x00494804, Atst_SelectTarget);

// 0x004952D7: hit flash timer and its recoil
__attribute__((noinline)) void __cdecl Atst_UpdateTimers(ATST_OBJECT_VARS* vars, f32 dt)
{
    Obj_StepFlashTimer(&vars->flash, &vars->recoil, dt);
}
RE_HOOK(0x004952D7, Atst_UpdateTimers);

// 0x00494854: formation following; returns 1 when the group code moved the walker (AL)
__attribute__((noinline)) u8 __cdecl Atst_UpdateFollowLeader(ATST_OBJECT_VARS* vars)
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
RE_HOOK(0x00494854, Atst_UpdateFollowLeader);

// 0x004946B7: AI gun callback. which 0: locator "a", re-arms the aim, stores gunHeight and clears `flash`.
// Otherwise locator "b": when the actor's aimTurn is nonzero the walker turns toward
// the leader and wobbles. Fires weapon type 3 with the aim speed as delay. Always returns 0.
__attribute__((noinline)) s32 __cdecl Atst_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {0.5f, 0.5f, 0.9f};
    ATST_OBJECT_VARS* vars = obj->data;
    ObjFrame gun;
    if (which == 0) {
        Model_GetLocator(vars->inst, "a", 0, &gun, NULL, 0);
        Ai_SetGunTarget(vars->ai, 1.0f / 15.0f, 0);
        vars->gunHeight = gun.pos.y - vars->body.frame.pos.y;
        vars->flash = 0.0f;
    } else {
        Model_GetLocator(vars->inst, "b", 0, &gun, NULL, 0);
        f32 turn = ByDifficulty(vars->l3dParam->aimTurn);
        if (turn != 0.0f) {
            Ai_TurnToLeader(vars->ai, &gun, 10.0f, turn);
            Ai_Wobble(vars->ai, &gun, 0);
        }
    }
    f32 delay;
    if (AiMove_GunAimSpeed(vars->ai, &gun, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER_ATST, &gun, kSpread, 1, 10.0f, delay);
        Obj_PlaySfx3D(&vars->body.frame.pos, 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x004946B7, Atst_AimGun);

// 0x00494E69: starts the walking loop once (turnSound)
__attribute__((noinline)) void __cdecl Atst_StartLoopSfx_49(ATST_OBJECT_VARS* vars)
{
    if (vars->turnSoundOn == 0) {
        vars->turnSoundOn = 1;
        Obj_StartLoopSfxAt(&vars->turnSound, &vars->body.frame.pos, 8.0f, 0.5f, 7, 0x49, 0x6e, 0x28);
    }
}
RE_HOOK(0x00494E69, Atst_StartLoopSfx_49);

// 0x0049451F: the footsteps of the current clip (soundPhase and nextSound over clipLength, soundIndex the next event).
// Events alternate sounds 5 / 6.
__attribute__((noinline)) void __cdecl Atst_AdvanceAnim(ATST_OBJECT_VARS* vars, f32 dt, u8 hold)
{
    const f32* times;
    const s8* actions;
    switch (vars->clip) {
    case ANIM_TYPE_WALK: times = ((const f32*)(RE_ADDR(0x005FD278))); actions = ((const s8*)(RE_ADDR(0x005FD28C))); break;
    case ANIM_TYPE_START: times = ((const f32*)(RE_ADDR(0x005FD290))); actions = ((const s8*)(RE_ADDR(0x005FD298))); break;
    case ANIM_TYPE_STOP: times = ((const f32*)(RE_ADDR(0x005FD2A0))); actions = ((const s8*)(RE_ADDR(0x005FD2B0))); break;
    default: return;
    }
    Obj_AdvanceAnim(s8, &vars->body.frame.pos, dt, hold, &vars->soundPhase, &vars->clipLength, &vars->phase, &vars->soundIndex,
                    &vars->nextSound, times, actions, Atst_PlaySfx_5, Atst_PlaySfx_6);
}
RE_HOOK(0x0049451F, Atst_AdvanceAnim);

static const char kAtstFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATST.c";

// 0x0049536C: starts the clip that `request` asks for (WALKER_REQ_START also starts it from phase 0; without a request
// it does nothing, but the old animation is already freed). clipLength and stride are rescaled with the
// model scale, the animation is rebuilt from the clip table and advanced once.
__attribute__((noinline)) void __cdecl Atst_SwitchAnim(ATST_OBJECT_VARS* atst)
{
    asys_DisableTrack(atst->AnimationHandle);
    asys_Free(atst->AnimationObjectHandle);
    switch (atst->request) {
    case WALKER_REQ_STOP:
        atst->clip = ANIM_TYPE_STOP;
        atst->clipLength = 1.0f / (atst->clipLength * atst->stride);
        atst->stride = 0.35576921701431274f / atst->scale;
        break;
    case WALKER_REQ_START:
        atst->phase = 0.0f;
        atst->clip = ANIM_TYPE_START;
        atst->clipLength = 1.0f / (atst->clipLength * atst->stride);
        atst->stride = 1.6818181276321411f / atst->scale;
        break;
    case WALKER_REQ_WALK:
        atst->clip = ANIM_TYPE_WALK;
        atst->clipLength = 1.0f / (atst->clipLength * atst->stride);
        atst->stride = 0.5f / atst->scale;
        break;
    default:
        return;
    }
    atst->clipLength = 1.0f / (atst->clipLength * atst->stride);
    atst->AnimationObjectHandle = asys_Create(atst->inst->nodes[0].child, atst->AnimationData[atst->clip]);
    if (atst->AnimationObjectHandle == 0)
        Assert_Fail("atst->AnimationObjectHandle != 0", kAtstFile, 0x2f1);
    atst->AnimationHandle = asys_EnableTrack(atst->AnimationObjectHandle, 0);
    if (atst->AnimationHandle == 0)
        Assert_Fail("atst->AnimationHandle != 0", kAtstFile, 0x2f3);
    asys_SetLength(atst->AnimationObjectHandle, atst->clipLength);
    Atst_AdvanceAnim(atst, 10.0f, 1);
    atst->request = WALKER_REQ_NONE;
}
RE_HOOK(0x0049536C, Atst_SwitchAnim);

// ---- round 4 ---------------------------------------------------------------------------------------------------

// 0x00494365: AI reset callback. Restarts flash and recoil. Ai_InitHealth reads the actor's
// health; a dead walker gets state ATST_WRECK, a live one ATST_NEW with the actor's trackSpeed
// (asserted > 0), the wander values, the gun (callback Atst_AimGun) and the
// actor's side.
__attribute__((noinline)) void __cdecl Atst_OnAiReset(GameObj* obj)
{
    ATST_OBJECT_VARS* atst = obj->data;
    AtstActor* actor = atst->l3dParam;
    atst->flash = 1.0f;
    atst->recoil = 0.0f;
    if (Ai_InitHealth(atst->ai, &actor->base.health, actor) < 1) {
        atst->state = ATST_WRECK;
        return;
    }
    atst->state = ATST_NEW;
    atst->unk_7c = 0;
    atst->TrackingSpeed = ByDifficulty(actor->trackSpeed);
    if (atst->TrackingSpeed <= 0.0f)
        Assert_Fail("atst->TrackingSpeed > 0.0f", kAtstFile, 0xda);
    Ai_InitWander(atst->ai, ByDifficulty(actor->cone),
                  ByDifficulty(actor->range), ByDifficulty(actor->playerCone),
                  ByDifficulty(actor->playerRange));
    Ai_SetupGun(atst->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                actor->gunVariance, (void*)Atst_AimGun, 0, 10.0f, 15.0f, 0);
    Ai_SetMode(atst->ai, (s16)actor->side);
}
RE_HOOK(0x00494365, Atst_OnAiReset);

// 0x004948FB: per-frame turning of the head (yaw, pitch: degrees, relative to the body) at TrackingSpeed.
// With a formation (group code accepted the frame) the walker turns toward the leader's position (relative to the
// body, lowered by gunHeight); otherwise the current tilt is eased back to straight ahead. Each frame turns at most
// dt*30*rate degrees. The turn starts the walking loop above 5 degrees and stops it below 0.001.
__attribute__((noinline)) void __cdecl Atst_UpdateMove(ATST_OBJECT_VARS* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FD258)));   // (0, 0, 1)
    if (AiGroup_Leave(vars->ai) == 1 && AiGroup_UpdateFormation(vars->ai) == 1) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(vars->ai, leaderBuf);
        HalMatrix m, inv;
        Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local, dir, cur;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(leader)), &local);
        local.y = local.y - vars->gunHeight;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, vars->pitch);
        hal_MtxRotateY(&m, vars->yaw);
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atst_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atst_StartLoopSfx_49(vars);
        if (dt * 30.0f * vars->TrackingSpeed < angle)
            angle = dt * 30.0f * vars->TrackingSpeed;
        HalVec3 axis;
        hal_VecCross(&axis, &cur, &dir);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atst_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        vars->yaw = angle;
        vars->pitch = Atst_SignedAnglePitch(kForward, &axis);
        // clamp: yaw to +-360, pitch to +-20
        if (vars->yaw > 360.0f)
            vars->yaw = 360.0f;
        else if (vars->yaw < -360.0f)
            vars->yaw = -360.0f;
        if (vars->pitch > 20.0f)
            vars->pitch = 20.0f;
        else if (vars->pitch < -20.0f)
            vars->pitch = -20.0f;
    } else {
        HalMatrix m;
        hal_MtxSetRotX(&m, vars->pitch);
        hal_MtxRotateY(&m, vars->yaw);
        HalVec3 cur, axis, dir;
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atst_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atst_StartLoopSfx_49(vars);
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
        angle = Atst_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        vars->yaw = angle;
        vars->pitch = Atst_SignedAnglePitch(kForward, &axis);
    }
}
RE_HOOK(0x004948FB, Atst_UpdateMove);

// 0x00494EB3: death. Frees the walk animation, spawns the explosion (center of the model unless the actor's `wreck` is set),
// shockwave, flashes, smoke and 5..7 debris pieces. `wreck` chooses the aftermath: 0 swaps in the wreck model "atstdest"
// (ATST_WRECK, the AI saves its state), 1 puts a shadow under the corpse, anything else just goes to ATST_GONE.
// (The original keeps an unreachable switch on the level number behind an always true test.)
__attribute__((noinline)) void __cdecl Atst_SwapModel(ATST_OBJECT_VARS* atst)
{
    u8 flashColor[4] = {0x9c, 0x52, 0x10, 0xff};
    if (atst->AnimationData[ANIM_TYPE_WALK] != NULL) {
        atst->AnimationData[ANIM_TYPE_WALK] = NULL;
        asys_DisableTrack(atst->AnimationHandle);
        asys_Free(atst->AnimationObjectHandle);
    }
    HalVec3 center = atst->body.frame.pos;
    if (atst->l3dParam->wreck == 0)
        Object_GetCenter(atst->inst, &center);
    f32 scale = atst->scale * 2.0f;
    Explosion_Spawn(&center, atst->radius * 4.0f);
    Shockwave_Spawn(&atst->body.frame.pos);
    Atst_PlaySfx_21_B(&atst->body.frame.pos);
    Sfx_SpawnExplosionFlash(0x8002, &center, NULL, NULL, 0.75f * scale, 1.2f * scale, 1.0f, 0.6f);
    Sfx_SpawnExplosionFlash(0x8001, &center, NULL, flashColor, 0.75f * scale, 0.9f * scale, 1.0f, 0.4f);
    Sfx_SpawnSmokeEmitter(&center, NODE_NIL, 1.6f, 0.5f * scale, 1.5f, 1.0f);
    s32 pieces = crt_rand() % 3 + 5;
    for (s32 i = 0; i < pieces; i++) {
        HalVec3 pos, vel;
        Sfx_RandomConeDir(&pos, &vel, atst->radius / 2.0f, 0x3c, 0, 0);
        pos.x = pos.x + center.x;
        pos.y = pos.y + center.y;
        pos.z = pos.z + center.z;
        Sfx_RandomRange(&vel.x, 3.0f, 4.0f);
        f32 s = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f) + 0.20000000298023224));
        f32 life = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 128.0f) + 1.7999999523162842));
        f32 spin = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 12.800000190734863f) + 12.0));
        Sfx_SpawnDebris(&pos, &vel, spin, life, s);
    }
    s32 after = atst->l3dParam->wreck;
    if (after == 0) {
        Model_FreeInst(atst->inst);
        atst->inst = Model_CreateInst("atstdest");
        if (atst->inst == NULL)
            Assert_Fail("atst->inst", kAtstFile, 0x29c);
        Frame_ToMatrix(&atst->inst->nodes[0].local, &atst->body.frame,
                       atst->scale);
        Obj_Get(atst->ai->MyID)->inst = atst->inst;
        atst->state = ATST_WRECK;
        Ai_SaveState(atst->ai, atst->l3dParam);
    } else {
        if (after == 1)
            Shadow_CreateObject(&atst->body.frame, 1.75f * atst->scale, 2.25f * atst->scale, SHADOW_BURN);
        atst->state = ATST_GONE;
    }
}
RE_HOOK(0x00494EB3, Atst_SwapModel);

// ---- round 9: the message handler ---------------------------------------------------------------------------------

void* AnimSystem_Load(char* Name);   // src/main/misc.c

// 0x00492BC0: message handler of the Imperial all-terrain scout transport walker (AT-ST).
s32 __cdecl Atst_Handler(GameObj* obj, s16 msg, void* data)
{
    ATST_OBJECT_VARS* atst = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        AtstActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(ATST_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kAtstFile, 0x316);
        obj->flags |= OBJF_NO_TARGET;
        if (!(obj->flags & OBJF_CLONE)) {
            atst->l3dParam = a;
            atst->body.frame.pos.x = a->base.hdr.pos.x;
            atst->body.frame.pos.y = a->base.hdr.pos.y;
            atst->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->l3dCloneParam;
            atst->l3dParam = a;
            if (((const LevelActor*)alt->AppearObj)->noHealth == 3) {            // appears at a point actor: its position and the generator's name
                atst->body.frame.pos = *alt->appearPos;
                pathName = alt->name;
            } else {
                atst->body.frame.pos.x = 0.0f;
                atst->body.frame.pos.y = 0.0f;
                atst->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        s32 health = ByDifficulty(atst->l3dParam->base.health);     // a walker without health starts as a wreck
        const char* modelName = health > 0 ? "atst" : "atstdest";
        atst->inst = Model_CreateInst(modelName);
        if (atst->inst == NULL)
            Assert_Fail("atst->inst != NULL", kAtstFile, 0x339);
        atst->inst->lodDist = (f32*)RE_ADDR(0x005FD248);
        Frame_SetRotation(&atst->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        atst->body.vel.z = 0.0f;
        atst->body.vel.y = 0.0f;
        atst->body.vel.x = 0.0f;
        f32 inv = 1.0f / atst->inst->def->radius;
        atst->scale = inv * a->base.scale.x;
        atst->gunHeight = atst->scale / 0.25f * -0.5204769968986511f;
        HalMatrix* mtx = &atst->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, atst->body.frame.pos.x, atst->body.frame.pos.y, atst->body.frame.pos.z);
        obj->frame = &atst->body.frame;
        obj->inst = atst->inst;
        if (health > 0) {
            s32 cls = a->side;
            atst->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
            atst->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
            atst->tnode_Body = Model_FindNode(atst->inst, "atst_hed", &atst->headInfo);
            if (atst->tnode_Body == NULL)
                Assert_Fail("atst->tnode_Body != NULL", kAtstFile, 0x355);
            atst->tnode_Guns = Model_FindNode(atst->inst, "atst_chn", &atst->gunsInfo);
            if (atst->tnode_Guns == NULL)
                Assert_Fail("atst->tnode_Guns != NULL", kAtstFile, 0x357);
            atst->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
            if (a->inRadarList != 0)
                atst->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
            else
                atst->radarNode = NODE_NIL;
            HalVec3 off;                                    // the walker's centre: an attached object at the hull
            off.x = 0.0f * atst->scale;
            off.y = -1.7999999523162842f * atst->scale;
            off.z = 0.0f * atst->scale;
            atst->center = Attach_CreateOffset(obj->id, &off);
        } else {
            List_Insert(g_ObjListIds[OBJLIST_MISC], obj);               // (the node id is dropped)
            atst->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
            atst->center = NODE_NIL;
        }
        atst->radius = atst->inst->def->sphereScale * atst->scale;
        atst->yaw = 0.0f;
        atst->pitch = 0.0f;
        atst->farTicks = 0;
        atst->turnSoundOn = 0;
        atst->shadow = Shadow_Create(0.699999988079071f * atst->scale, 0.8999999761581421f * atst->scale, SHADOW_BLOB);
        atst->shadow->fadeHeight = 1.0f;
        atst->shadow->offsFwd = -0.6499999761581421f * atst->scale;
        atst->shadow->heightShift = 0.0f;
        atst->shadow->maxAlpha = 0.6f;
        AiSys_Create(&atst->ai, 0, obj, (void*)Atst_OnAiReset, (u16)msg != MSG_CREATE ? (u8*)data : NULL);
        if (health > 0) {
            if (pathName[0] != '-') {
                u8* Spline = Actor_Find(pathName);
                if (Spline == NULL)
                    Assert_Fail("Spline != NULL", kAtstFile, 0x387);
                AtstActor* act = atst->l3dParam;
                AiMove_StartPathA(atst->ai, Spline, act->path.SplineSpeed, act->path.start,
                                  act->path.liftDist, act->path.liftRoll, 0);
                AiMove_SetFlags(atst->ai, MOVEF_NOTE_SPEED | MOVEF_NOTE_WAITED | MOVEF_GROUND, 0);
            }
            atst->clip = ANIM_TYPE_WALK;
            atst->stride = 0.5f / atst->scale;
            atst->soundPhase = 0.0f;
            atst->nextSound = *(f32*)RE_ADDR(0x005FD278);       // first event time of the walk clip
            atst->soundIndex = 0;
            atst->request = WALKER_REQ_NONE;
            atst->AnimationData[ANIM_TYPE_WALK] = AnimSystem_Load("imp_stuff/atst_walk");
            if (atst->AnimationData[ANIM_TYPE_WALK] == NULL)
                Assert_Fail("atst->AnimationData[ANIM_TYPE_WALK] != NULL", kAtstFile, 0x396);
            atst->AnimationData[ANIM_TYPE_START] = AnimSystem_Load("imp_stuff/atst_start");
            if (atst->AnimationData[ANIM_TYPE_START] == NULL)
                Assert_Fail("atst->AnimationData[ANIM_TYPE_START] != NULL", kAtstFile, 0x398);
            atst->AnimationData[ANIM_TYPE_STOP] = AnimSystem_Load("imp_stuff/atst_stop");
            if (atst->AnimationData[ANIM_TYPE_STOP] == NULL)
                Assert_Fail("atst->AnimationData[ANIM_TYPE_STOP] != NULL", kAtstFile, 0x39a);
            atst->AnimationObjectHandle = asys_Create(atst->inst->nodes[0].child, atst->AnimationData[atst->clip]);
            if (atst->AnimationObjectHandle == 0)
                Assert_Fail("atst->AnimationObjectHandle != 0", kAtstFile, 0x39c);
            atst->AnimationHandle = asys_EnableTrack(atst->AnimationObjectHandle, 0);
            if (atst->AnimationHandle == 0)
                Assert_Fail("atst->AnimationHandle != 0", kAtstFile, 0x39e);
            atst->phase = (f32)crt_fabs(Obj_RandSigned(64.0f));      // random start phase of the walk cycle
            f32 splineSpeed = atst->l3dParam->path.SplineSpeed;
            if (splineSpeed == 0.0f || splineSpeed != splineSpeed)               // (the original's test also catches NaN)
                Assert_Fail("atst->l3dParam->SplineSpeed != 0.0f", kAtstFile, 0x3a0);
            atst->clipLength = 1.0f / (atst->l3dParam->path.SplineSpeed * atst->stride);
            asys_SetLength(atst->AnimationObjectHandle, atst->clipLength);
            asys_SetTime(atst->AnimationObjectHandle, 0.0f);
        } else {                                            // a wreck has no animations
            atst->AnimationData[ANIM_TYPE_STOP] = NULL;
            atst->AnimationData[ANIM_TYPE_START] = NULL;
            atst->AnimationData[ANIM_TYPE_WALK] = NULL;
        }
        break;
    }
    case MSG_DESTROY: {
        if (atst->AnimationData[ANIM_TYPE_WALK] != NULL) {
            atst->AnimationData[ANIM_TYPE_WALK] = NULL;
            asys_DisableTrack(atst->AnimationHandle);
            asys_Free(atst->AnimationObjectHandle);
        }
        Atst_StopLoopSfx(atst);
        if (atst->shadow != NULL)
            gsys_free(atst->shadow);
        if (atst->center != NODE_NIL) {
            Obj_Delete(atst->center);
            atst->center = NODE_NIL;
        }
        AtstActor* a = atst->l3dParam;
        if (!(obj->flags & OBJF_CLONE))
            Ai_OnDestroyed(atst->ai, a->wreck != 0, a, 0, &a->base.destroyed.counter);
        else
            Ai_OnDestroyed(atst->ai, Ai_GetHealth(atst->ai) <= 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&atst->ai);
        Model_FreeInst(atst->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Atst_UpdateTimers(atst, dt * 4.0f);
        switch (atst->state) {
        case ATST_NEW:
            atst->state = ATST_WALKING;
            // fall through
        case ATST_WALKING:
            switch (atst->clip) {
            case ANIM_TYPE_WALK:    // walk cycle: the clip wraps above 1.0
                L3d_CheckZone(&atst->body, dt, atst->l3dParam->base.zones);
                AiMove_Update(atst->ai, dt);
                atst->phase = dt / atst->clipLength + atst->phase;
                if (atst->phase > 1.0f) {
                    atst->phase = atst->phase - 1.0f;
                    if (atst->request != WALKER_REQ_NONE)
                        Atst_SwitchAnim(atst);
                }
                Atst_AdvanceAnim(atst, dt, 0);
                break;
            case ANIM_TYPE_START:    // start clip: when it ends the walk clip goes on
                L3d_CheckZone(&atst->body, dt, atst->l3dParam->base.zones);
                AiMove_Update(atst->ai, dt);
                atst->phase = dt / atst->clipLength + atst->phase;
                if (atst->phase > 1.0f) {
                    atst->phase = atst->phase - 1.0f;
                    atst->request = WALKER_REQ_WALK;
                    Atst_SwitchAnim(atst);
                }
                Atst_AdvanceAnim(atst, dt, 0);
                break;
            case ANIM_TYPE_STOP:    // stop clip: plays once, then the path parameters apply
                if (atst->phase < 1.0f) {
                    atst->phase = dt / atst->clipLength + atst->phase;
                    if (atst->phase >= 1.0f) {
                        atst->phase = 1.0f;
                        AiMove_SetPathParams(atst->ai, atst->waitTime, atst->waitFlag,
                                             atst->waitFlagValue, atst->waitCounter, atst->waitCount);
                    } else if (atst->phase < 0.25f) {    // (the walker only moves during the first quarter)
                        L3d_CheckZone(&atst->body, dt, atst->l3dParam->base.zones);
                        AiMove_Update(atst->ai, dt);
                        Atst_AdvanceAnim(atst, dt, 0);
                    }
                } else {
                    AiMove_Update(atst->ai, dt);
                    if (atst->request != WALKER_REQ_NONE)
                        Atst_SwitchAnim(atst);
                }
                break;
            default: break;
            }
            asys_SetTime(atst->AnimationObjectHandle, atst->phase * atst->clipLength);
            Atst_SelectTarget(atst, dt);
            Atst_UpdateMove(atst, dt);
            if (Atst_UpdateFollowLeader(atst) == 1)
                Ai_UpdateGun(atst->ai, dt, 0, 0);
            break;
        case ATST_GONE:                                             // gone
            Obj_Delete(obj->id);
            return 1;
        default: break;
        }
        if (atst->l3dParam->removeWhenFar == 0 || L3d_IsNearViewer(&atst->body.frame.pos) != 0) {
            atst->farTicks = 0;
        } else {
            atst->farTicks = atst->farTicks + g_FrameTicks;
            if (atst->farTicks > 0x14) {             // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(atst->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (Model_IsVisible(args->view, atst->inst, &atst->body.frame, atst->radius)) {
            if (atst->state != ATST_WRECK) {
                // line of sight from the camera to a point just behind the walker: hidden walkers keep their animation frozen
                // (volatile: the original rounds the point to f32 before subtracting the camera position)
                volatile f32 x = atst->body.frame.pos.x - atst->body.frame.fwd.x * atst->scale * 0.30000001192092896f;
                volatile f32 y = atst->body.frame.pos.y - atst->scale * 2.5999999046325684f;
                volatile f32 z = atst->body.frame.pos.z - atst->body.frame.fwd.z * atst->scale * 0.30000001192092896f;
                HalVec3 from, delta;
                from = Viewport_ActiveCamera(0)->view.t;
                delta.x = x - from.x;
                delta.y = y - from.y;
                delta.z = z - from.z;
                if (World_LineOfSight(&from, &delta, g_HeightCache, NULL) == 0)
                    asys_Apply(atst->AnimationObjectHandle);
                // head: pitch (sign flipped) about X, yaw about Y, composed onto its node matrix
                HalMatrix* m = &atst->tnode_Body->local;
                HalMatrix rot, node;
                hal_MtxSetRotX(&rot, -atst->pitch);
                hal_MtxRotateY(&rot, atst->yaw);
                hal_MemCopy(&node, m, 0x30);
                hal_MtxMul(&node, &rot, m);
                // chin guns: recoil (8 units per unit) along Z
                m = &atst->tnode_Guns->local;
                const ModelNodeInfo* info = atst->gunsInfo;
                Obj_NodeMatrixBegin(m, info);
                hal_MtxAddTranslation(m, 0.0f, 0.0f, atst->recoil * 8.0f);
                Obj_NodeMatrixEnd(m, info);
            }
            if (atst->turnSoundOn != 0)
                snd3d_SetEmitter(&atst->turnSound, &atst->body.frame.pos, &atst->body.vel, 0x64);
            Frame_ToMatrix(&atst->inst->nodes[0].local, &atst->body.frame, atst->scale);
            Model_Draw(args->view, atst->inst, &atst->body.frame, atst->radius);
        } else {
            if (atst->turnSoundOn != 0)
                snd3d_SetEmitter(&atst->turnSound, &atst->body.frame.pos, &atst->body.vel, 0x64);
            Model_ReleaseSphereSlot(atst->inst);
            Frame_ToMatrix(&atst->inst->nodes[0].local, &atst->body.frame, atst->scale);
        }
        if (atst->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &atst->body.frame, atst->shadow);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = atst->ai;
        if (atst->state == ATST_WRECK) {                   // shooting at the wreck: sparks or a small explosion at the hit point
            if (hit->pos != NULL) {
                // The original recomputes the size as "state == 2 ? 0.15 : 0.4" here, so the 0.4 and the
                // smoke-puff branch behind "state != 2" below are dead.
                f32 size = atst->state == ATST_WRECK ? 0.15000000596046448f : 0.4000000059604645f;
                if (hit->type == SHOT_ION) {
                    Sfx_SpawnBurningWreck((HalVec3*)hit->pos, NODE_NIL, size, 0);
                } else if (atst->state != ATST_WRECK) {
                    HalVec3 at;
                    Sfx_BacktrackPos((f32*)hit->pos, NULL, &at.x, 0.2f);
                    Sfx_SpawnSmokePuff(&at, 0.05f, 0.2f);
                    Explosion_Spawn(&at, 0.2f);
                } else {
                    Explosion_Spawn((HalVec3*)hit->pos, size);
                }
            }
        } else {
            Sfx_SpawnImpactByType((u8*)data);
        }
        if (Ai_GetHealth(ai) > 0) {
            Atst_PlaySfx_21_A(&atst->body.frame.pos);
            if (Ai_GetMode(ai) == SIDE_ENEMY && g_InFrontend == 0)
                Speech_Stub(0x1f4);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                Atst_SwapModel(atst);
                if (atst->shadow != NULL)
                    gsys_free(atst->shadow);
                atst->shadow = NULL;
                Node_Remove(atst->targetNode, obj);
                Node_Remove(atst->sideNode, obj);
                if (atst->radarNode != NODE_NIL)
                    Node_Remove(atst->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);             // (the node id is dropped)
                AtstActor* a = atst->l3dParam;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
                if (atst->center != NODE_NIL) {
                    Obj_Delete(atst->center);
                    atst->center = NODE_NIL;
                }
                Atst_StopLoopSfx(atst);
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
            atst->waitFlag = ev->wait.flag;
            atst->waitFlagValue = ev->wait.flagValue;
            atst->waitCounter = ev->wait.counter;
            atst->waitCount = ev->wait.count;
            atst->waitTime = ev->wait.waitTime;
            atst->request = WALKER_REQ_STOP;
            break;
        case NOTE_CLIP_SPEED: {                                           // new walking speed
            f32 speed = ev->Now;
            if (speed == 0.0f || speed != speed)
                Assert_Fail("ev->Kind.Speed.Now != 0.0f", kAtstFile, 0x50a);
            atst->clipLength = 1.0f / (ev->Now * atst->stride);
            asys_SetLength(atst->AnimationObjectHandle, atst->clipLength);
            break;
        }
        case NOTE_WALK:
            atst->request = WALKER_REQ_START;
            break;
        case NOTE_SIDE:                                             // side change
            if (Ai_GetHealth(atst->ai) > 0) {
                u32 side = ev->side;
                Node_Remove(atst->targetNode, obj);
                atst->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(atst->sideNode, obj);
                atst->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (atst->radarNode != NODE_NIL) {
                    Node_Remove(atst->radarNode, obj);
                    if (atst->l3dParam->inRadarList != 0)
                        atst->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
                }
                Ai_SetMode(atst->ai, (s16)side);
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
RE_HOOK(0x00492BC0, Atst_Handler);
