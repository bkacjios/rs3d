// Object type Atat (original src/Objects/ATAT.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Walkers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x0048F043: one-shot positional sound 0x2a
__attribute__((noinline)) void __cdecl Atat_PlaySfx_2a(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 20.0f, 0.5f, 0x2a, 0x78, 0x50);
}
RE_HOOK(0x0048F043, Atat_PlaySfx_2a);

// 0x0048F06B: one-shot positional sound 0x61
__attribute__((noinline)) void __cdecl Atat_PlaySfx_61_A(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x61, 0x7F, 0x7F);
}
RE_HOOK(0x0048F06B, Atat_PlaySfx_61_A);

// 0x0048F093: one-shot positional sound 0x61
__attribute__((noinline)) void __cdecl Atat_PlaySfx_61_B(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x61, 0x7F, 0x7F);
}
RE_HOOK(0x0048F093, Atat_PlaySfx_61_B);

// 0x0048F0BB: one-shot positional sound 0x77
__attribute__((noinline)) void __cdecl Atat_PlaySfx_77(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x77, 0x7D, 0x7D);
}
RE_HOOK(0x0048F0BB, Atat_PlaySfx_77);

// 0x0048F0E3: stops the looping sound emitter
__attribute__((noinline)) void __cdecl Atat_StopLoopSfx(ATAT_OBJECT_VARS* vars)
{
    Obj_StopLoopSfxOf(&vars->turnSoundOn, &vars->turnSound);
}
RE_HOOK(0x0048F0E3, Atat_StopLoopSfx);

// 0x0048F230: one-shot positional sound 8
__attribute__((noinline)) void __cdecl Atat_PlaySfx_8(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 8, 0x7F, 0x5A);
}
RE_HOOK(0x0048F230, Atat_PlaySfx_8);

// 0x0048F258: one-shot positional sound 9
__attribute__((noinline)) void __cdecl Atat_PlaySfx_9(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 15.0f, 0.6f, 9, 0x78, 0x28);
}
RE_HOOK(0x0048F258, Atat_PlaySfx_9);

// 0x0048F8EC: signed XZ angle
__attribute__((noinline)) f32 __cdecl Atat_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x0048F8EC, Atat_SignedAngleXZ);

// 0x0048F991: signed pitch angle
__attribute__((noinline)) f32 __cdecl Atat_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x0048F991, Atat_SignedAnglePitch);

// 0x0048FB88: one-shot positional sound 0x60
__attribute__((noinline)) void __cdecl Atat_PlaySfx_60(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.8f, 0x60, 0x7F, 0x7F);
}
RE_HOOK(0x0048FB88, Atat_PlaySfx_60);

// 0x004903D0: one-shot positional sound 0x21
__attribute__((noinline)) void __cdecl Atat_PlaySfx_21(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.6f, 0x21, 0x7D, 0x50);
}
RE_HOOK(0x004903D0, Atat_PlaySfx_21);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// Parameter block of message 10 sent to a freshly fired walker shell (only the used fields are set).
typedef struct WalkerShotInit WalkerShotInit;
struct WalkerShotInit {
    u16 field_00;     // 0
    u16 leader;       // group leader's object id
    u8  pad_04[8];
    f32 field_0c;     // 5.0
    f32 field_10;     // 10.0 (ATAT) or a difficulty scaled value (ATPT)
};

// 0x0048F280: AI gun callback. which 0 = the first barrel (locator "a", also re-arms the aim), else "b".
// Fires weapon type 5 when the aim allows it. Always returns 0.
__attribute__((noinline)) s32 __cdecl Atat_AimGun(GameObj* obj, s32 which)
{
    static const f32 kSpread[3] = {3.0f, 3.0f, 3.0f};
    ATAT_OBJECT_VARS* vars = obj->data;
    ObjFrame gun;
    if (which == 0) {
        Model_GetLocator(vars->inst, "a", 0, &gun, NULL, 0);
        Ai_SetGunTarget(vars->ai, 1.0f / 15.0f, 0);
    } else {
        Model_GetLocator(vars->inst, "b", 0, &gun, NULL, 0);
    }
    if (AiMove_GunAimSpeed(vars->ai, &gun, 0, NULL) == 1) {
        WalkerShotInit init;
        init.field_00 = 0;
        init.leader = AiGroup_GetLeader(vars->ai);
        init.field_0c = 5.0f;
        init.field_10 = 10.0f;
        u16 shot = Ai_FireWeapon(vars->ai, SHOT_LASER_ATAT, &gun, kSpread, 1, 10.0f, -1.0f);
        msg_SendToList(shot, MSG_MODIFY_SHOT, &init);
        Obj_PlaySfx3D(&vars->body.frame.pos, 20.0f, 0.4f, 0xd, 0x78, 0x28);
    }
    return 0;
}
RE_HOOK(0x0048F280, Atat_AimGun);

// 0x0048F9F4: starts the engine loop once (turnSound)
__attribute__((noinline)) void __cdecl Atat_StartLoopSfx_49(ATAT_OBJECT_VARS* vars)
{
    if (vars->turnSoundOn == 0) {
        vars->turnSoundOn = 1;
        Obj_StartLoopSfxAt(&vars->turnSound, &vars->body.frame.pos, 9.0f, 0.1f, 7, 0x49, 0x6e, 0x28);
    }
}
RE_HOOK(0x0048F9F4, Atat_StartLoopSfx_49);

// 0x0048F39B: formation following; the walker's frame is taken from model locator "a" while the group code runs.
// Returns 1 when the group code moved it.
__attribute__((noinline)) u8 __cdecl Atat_UpdateFollowLeader(ATAT_OBJECT_VARS* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(vars->ai) == 1) {
        ObjBody saved = vars->body;
        Model_GetLocator(vars->inst, "a", 0, &vars->body.frame, NULL, 0);
        if (AiGroup_UpdateFollow(vars->ai) == 1)
            followed = 1;
        vars->body = saved;
    }
    return followed;
}
RE_HOOK(0x0048F39B, Atat_UpdateFollowLeader);

// 0x0048F110: the footsteps of the walk clip (soundPhase and nextSound over clipLength, soundIndex the next event).
// Only runs while clip is ANIM_TYPE_WALK. Events alternate the two footstep sounds (tables at 0x5FC6C8 / 0x5FC6F0:
// times .139 .202 .378 .447 .632 .712 .881 .954 then 2.0, actions 0 1 0 1 0 1 0 1).
__attribute__((noinline)) void __cdecl Atat_AdvanceAnim(ATAT_OBJECT_VARS* vars, f32 dt, u8 hold)
{
    if (vars->clip == ANIM_TYPE_WALK)
        Obj_AdvanceAnim(s8, &vars->body.frame.pos, dt, hold, &vars->soundPhase, &vars->clipLength, &vars->phase, &vars->soundIndex,
                    &vars->nextSound, ((const f32*)(RE_ADDR(0x005FC6C8))),
                            ((const s8*)(RE_ADDR(0x005FC6F0))), Atat_PlaySfx_8, Atat_PlaySfx_9);
}
RE_HOOK(0x0048F110, Atat_AdvanceAnim);

// 0x0048FBB0: creates the two attached targets "sb" and "sh" on the walker (bodyTarget, headTarget),
// below the hull by 20 and 5 times its scale
__attribute__((noinline)) void __cdecl Atat_AttachEffects(ATAT_OBJECT_VARS* vars, GameObj* obj)
{
    HalVec3 offset = {0.0f, 0.0f, 0.0f};
    offset.y = -20.0f * vars->scale;
    vars->bodyTarget = Attach_CreateAtLocator(obj->id, "sb", &offset);
    offset.y = -5.0f * vars->scale;
    vars->headTarget = Attach_CreateAtLocator(obj->id, "sh", &offset);
}
RE_HOOK(0x0048FBB0, Atat_AttachEffects);

// 0x0048FC2B: deletes the attachments: mode < 2 the first, mode != 1 the second
__attribute__((noinline)) void __cdecl Atat_DetachEffects(ATAT_OBJECT_VARS* vars, s32 mode)
{
    if (mode < 2 && vars->bodyTarget != NODE_NIL) {
        Obj_Delete(vars->bodyTarget);
        vars->bodyTarget = NODE_NIL;
    }
    if (mode != 1 && vars->headTarget != NODE_NIL) {
        Obj_Delete(vars->headTarget);
        vars->headTarget = NODE_NIL;
    }
}
RE_HOOK(0x0048FC2B, Atat_DetachEffects);

static const char kAtatFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ATAT.c";

// 0x0048FA3E: switches to the clip of the fall: frees the old animation, rescales clipLength and stride, saves the AI
// state and rebuilds the animation object from the clip table.
__attribute__((noinline)) void __cdecl Atat_SwitchAnim(ATAT_OBJECT_VARS* atat)
{
    asys_DisableTrack(atat->AnimationHandle);
    asys_Free(atat->AnimationObjectHandle);
    atat->clip = ANIM_TYPE_DIE;
    atat->clipLength = 1.0f / (atat->clipLength * atat->stride);
    atat->stride = 0.101220004f / atat->scale;
    Atat_PlaySfx_60(&atat->body.frame.pos);
    atat->fallStep = 0;
    Ai_SaveState(atat->ai, atat->l3dParam);
    atat->clipLength = 1.0f / (atat->clipLength * atat->stride);
    atat->AnimationObjectHandle = asys_Create(atat->inst->nodes[0].child, atat->AnimationData[atat->clip]);
    if (atat->AnimationObjectHandle == 0)
        Assert_Fail("atat->AnimationObjectHandle != 0", kAtatFile, 0x2e4);
    atat->AnimationHandle = asys_EnableTrack(atat->AnimationObjectHandle, 0);
    if (atat->AnimationHandle == 0)
        Assert_Fail("atat->AnimationHandle != 0", kAtatFile, 0x2e6);
    asys_SetLength(atat->AnimationObjectHandle, atat->clipLength);
    Atat_AdvanceAnim(atat, 10.0f, 1);
    atat->nextClip = 0;
}
RE_HOOK(0x0048FA3E, Atat_SwitchAnim);

// ---- round 4 ---------------------------------------------------------------------------------------------------

// 0x0048EE89: AI reset callback. Ai_SetMode (the actor's side) runs before the state test. A live walker without
// ACTOR_DOWN in the actor's `saved` is fully set up: state ATAT_NEW, TrackingSpeed = three times the actor's (asserted
// > 0), wander, gun (callback Atat_AimGun) and the AI's +0x14c value (the actor's aiVar14c). A live walker with the flag
// gets state ATAT_DOWN (no AI), a dead one ATAT_HEADLESS.
__attribute__((noinline)) void __cdecl Atat_OnAiReset(GameObj* obj)
{
    ATAT_OBJECT_VARS* atat = obj->data;
    s32 health = Ai_InitHealth(atat->ai, &atat->l3dParam->base.health,
                               atat->l3dParam);
    Ai_SetMode(atat->ai, (s16)atat->l3dParam->side);
    if (health > 0 && (atat->l3dParam->base.saved & ACTOR_DOWN) == 0) {
        AtatActor* actor = atat->l3dParam;
        atat->state = ATAT_NEW;
        atat->TrackingSpeed = ByDifficulty(atat->l3dParam->trackSpeed);
        atat->TrackingSpeed = atat->TrackingSpeed * 3.0f;
        if (!(atat->TrackingSpeed > 0.0f))   // (the original asserts on NaN as well: test ah,0x41)
            Assert_Fail("atat->TrackingSpeed > 0.0f", kAtatFile, 0x126);
        Ai_InitWander(atat->ai, ByDifficulty(actor->cone),
                      ByDifficulty(actor->range), ByDifficulty(actor->playerCone),
                      ByDifficulty(actor->playerRange));
        Ai_SetupGun(atat->ai, actor->gunPeriod, actor->gunPause, actor->gunShots,
                    actor->gunVariance, (void*)Atat_AimGun, 0, 10.0f, 15.0f, 0);
        Ai_SetVar14c(atat->ai, actor->aiVar14c);
    } else if (health > 0) {
        atat->state = ATAT_DOWN;
    } else {
        atat->state = ATAT_HEADLESS;
    }
}
RE_HOOK(0x0048EE89, Atat_OnAiReset);

// 0x0048F41E: per-frame turning, like Atst_UpdateMove but with its own limits: yaw clamped to +-22, pitch
// to +-30 (formation branch only), TrackingSpeed in degrees per second without an extra factor. The walking loop sound runs
// while the remaining angle is above 5 degrees. The formation branch steers toward the leader (10 units) and aims at a
// body relative point multiplied by the model scale.
__attribute__((noinline)) void __cdecl Atat_UpdateMove(ATAT_OBJECT_VARS* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FC6A8)));   // (0, 0, 1)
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
        local.x = -0.851764976978302f * vars->scale + local.x;
        local.y = 55.25859832763672f * vars->scale + local.y;
        local.z = -33.59379959106445f * vars->scale + local.z;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, vars->pitch);
        hal_MtxRotateY(&m, vars->yaw);
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atat_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atat_StartLoopSfx_49(vars);
        else
            Atat_StopLoopSfx(vars);
        if (!(angle <= vars->TrackingSpeed * dt))   // (also taken for NaN: test ah,1 / je)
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
        angle = Atat_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        vars->yaw = angle;
        vars->pitch = Atat_SignedAnglePitch(kForward, &axis);
        if (vars->yaw > 22.0f)
            vars->yaw = 22.0f;
        else if (!(vars->yaw >= -22.0f))   // (also taken for NaN)
            vars->yaw = -22.0f;
        if (vars->pitch > 30.0f)
            vars->pitch = 30.0f;
        else if (!(vars->pitch >= -30.0f))   // (also taken for NaN)
            vars->pitch = -30.0f;
    } else {
        HalMatrix m;
        hal_MtxSetRotX(&m, vars->pitch);
        hal_MtxRotateY(&m, vars->yaw);
        HalVec3 cur, axis, dir;
        hal_MtxTransformPoint(&m, kForward, &cur);
        f32 angle = Math_Acos(hal_VecDot(kForward, &cur)) * 57.29578f;
        if (!(angle > 0.001f)) {
            Atat_StopLoopSfx(vars);
            return;
        }
        if (angle > 5.0f)
            Atat_StartLoopSfx_49(vars);
        else
            Atat_StopLoopSfx(vars);
        if (!(angle <= vars->TrackingSpeed * dt))   // (also taken for NaN: test ah,1 / je)
            angle = vars->TrackingSpeed * dt;
        hal_VecCross(&axis, &cur, kForward);
        hal_VecNormalize(&axis);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &axis, angle);
        hal_QuatRotateVector(&q, &cur, &dir);
        axis.x = dir.x;
        axis.y = 0.0f;
        axis.z = dir.z;
        angle = Atat_SignedAngleXZ(kForward, &axis);
        hal_MtxSetRotY(&m, -angle);
        hal_MtxTransformPoint(&m, &dir, &axis);
        axis.x = 0.0f;
        vars->yaw = angle;
        vars->pitch = Atat_SignedAnglePitch(kForward, &axis);
    }
}
RE_HOOK(0x0048F41E, Atat_UpdateMove);

// 0x0048FCA1: foot stomp. Cycles through the four feet ("sf1".."sf4", index `foot`): every object of OBJLIST_TROOPERS that is
// lower than 0.05 above the foot and within (scale / 0.042175) * 0.3239 of it in the ground plane gets message 9
// (a note of which only the kind, NOTE_STOMP, is set).
__attribute__((noinline)) void __cdecl Atat_StompNearby(ATAT_OBJECT_VARS* vars)
{
    char name[4] = {'s', 'f', ((char)(vars->foot + '1')), 0};
    ObjFrame foot;
    Model_GetLocator(vars->inst, name, 0, &foot, NULL, 0);
    ObjListIter it;
    ActorNote note = {};
    for (u16 id = List_First(g_ObjListIds[OBJLIST_TROOPERS], &it); id != NODE_NIL; id = List_Next(&it)) {
        ObjFrame* f = Obj_GetFrame(id);
        f32 dy = f->pos.y - foot.pos.y;
        if (!(dy >= 0.05f)) {                 // (a NaN height passes: test ah,1 / je)
            f32 dx = f->pos.x - foot.pos.x;
            f32 dz = f->pos.z - foot.pos.z;
            f32 radius = (vars->scale / 0.04217499867081642f) * 0.3239000141620636f;
            if (radius * radius >= dz * dz + dx * dx) {
                note.kind = NOTE_STOMP;
                msg_SendToList(id, MSG_NOTE, &note);
            }
        }
    }
    vars->foot = (vars->foot + 1) & 3;
}
RE_HOOK(0x0048FCA1, Atat_StompNearby);

// 0x0048FDC1: effects of a dying walker, kind 0 = the explosion (sprite, explosion, shockwave, three flashes, 80 debris
// pieces, two shadows under the wreck), kind 1 = the head ("sh" locator): small explosion, smoke, 12 pieces, shockwave,
// shadow, and actor flag 0x40000000. (The original keeps a dead switch on the level behind an always true test.)
__attribute__((noinline)) void __cdecl Atat_SpawnEffects_A(ATAT_OBJECT_VARS* vars, s32 kind)
{
    u8 flashColor[4] = {0x9c, 0x52, 0x10, 0xff};
    ObjFrame loc;
    if (kind == 0) {
        Model_GetLocator(vars->inst, "sb", 0, &loc, NULL, 0);
        HalVec3 pos = loc.pos;
        f32 s = vars->scale * 23.710729598999023f;
        Sfx_SpawnSpriteDefault(&pos, NODE_NIL, 10.0f * s, 30.0f * s, 0.5f);
        Explosion_Spawn(&pos, vars->radius * 4.0f);
        Shockwave_Spawn(&vars->body.frame.pos);
        Atat_PlaySfx_21(&vars->body.frame.pos);
        s32 pieces;
        if (1) {
            pieces = 0x50;
        } else {   // dead: a switch on the level behind an always true test
            switch (g_CurrentLevelId) {
            case LEVEL_CORELLIA: case LEVEL_CONSTRUCTION_YARDS: case LEVEL_KESSEL_2: case LEVEL_SULLUST:
                pieces = 0xf;
                goto spawnPieces;
            default:
                pieces = 0x28;
                break;
            }
        }
        Sfx_SpawnExplosionFlash(0x8002, &pos, NULL, NULL, 2.2f * s, 3.5f * s, 1.0f, 1.0f);
        Sfx_SpawnExplosionFlash(0x8003, &pos, NULL, NULL, 2.0f * s, 3.3f * s, 1.0f, 0.9f);
        Sfx_SpawnExplosionFlash(1, &pos, NULL, flashColor, 1.0f * s, 4.9f * s, 1.5f, 2.0f);
    spawnPieces:
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, vars->radius / 2.0f, 0xa0, 0, 0);
            p.x = p.x + pos.x;
            p.y = p.y + pos.y;
            p.z = p.z + pos.z;
            Sfx_RandomRange(&v.x, 1.5f, 3.0f);
            f32 scale = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 213.3333282470703f) + 0.30000001192092896));
            f32 life = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 25.600000381469727f) + 2.0));
            f32 spin = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 8.0f) + 15.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shadow_CreateObject(&loc, 38.400001525878906f * vars->scale, 64.0f * vars->scale, SHADOW_BURN);
        Model_GetLocator(vars->inst, "sh", 0, &loc, NULL, 0);
        Shadow_CreateObject(&loc, 30.0f * vars->scale, 35.0f * vars->scale, SHADOW_BURN);
    } else if (kind == 1) {
        Model_GetLocator(vars->inst, "sh", 0, &loc, NULL, 0);
        HalVec3 pos = loc.pos;
        f32 s = vars->scale * 23.710729598999023f;
        Atat_PlaySfx_21(&vars->body.frame.pos);
        pos.y = pos.y - 0.5f;
        Explosion_Spawn(&pos, s * 3.0f);
        Sfx_SpawnExplosionFlash(2, &pos, NULL, NULL, 0.4f * s, 0.7f * s, 1.0f, 1.0f);
        Sfx_SpawnSmokeEmitter(((HalVec3*)(&loc)), NODE_NIL, 2.0f, 1.0f * s, 0.800000011920929f, 0.6f);
        for (s32 i = 0; i < 12; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, vars->radius / 8.0f, 0xa0, 0, 0);
            p.x = p.x + pos.x;
            p.y = p.y + pos.y;
            p.z = p.z + pos.z;
            Sfx_RandomRange(&v.x, 1.5f, 3.0f);
            f32 scale = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0f) + 0.30000001192092896));
            f32 life = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 42.66666793823242f) + 1.0));
            f32 spin = ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 12.800000190734863f) + 12.0));
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
        }
        Shockwave_Spawn(&vars->body.frame.pos);
        Shadow_CreateObject(&loc, 30.0f * vars->scale, 35.0f * vars->scale, SHADOW_BURN);
        vars->l3dParam->base.saved |= ACTOR_HEADLESS;
    }
}
RE_HOOK(0x0048FDC1, Atat_SpawnEffects_A);

// 0x004903F8: dust puffs along the foot of the walker: the face of the AI's object (locator "sb" minus half the face
// edges) is walked in three steps along edge V and, offset by edge U, again; Atpt_SpawnEffects is called on each point
// with the ground height (World_GetHeight).
__attribute__((noinline)) void __cdecl Atat_SpawnEffects_B(ATAT_OBJECT_VARS* vars)
{
    ObjFrame loc;
    Model_GetLocator(vars->inst, "sb", 0, &loc, NULL, 0);
    f32 origin[3], edgeU[3], edgeV[3];
    Sfx_GetObjectFace(vars->ai->MyID, origin, edgeU, edgeV, 0.699999988079071f);
    origin[0] = (loc.pos.x - edgeU[0] / 2.0f) - edgeV[0] / 2.0f;
    origin[1] = (loc.pos.y - edgeU[1] / 2.0f) - edgeV[1] / 2.0f;
    origin[2] = (loc.pos.z - edgeU[2] / 2.0f) - edgeV[2] / 2.0f;
    for (s32 i = 0; i < 3; i++) {
        f32 p[3];
        p[0] = edgeV[0] / 2.0f * ((f32)(i)) + origin[0];
        p[2] = edgeV[2] / 2.0f * ((f32)(i)) + origin[2];
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Atpt_SpawnEffects((HalVec3*)p);
        p[0] = origin[0] + edgeU[0] + edgeV[0] / 2.0f * ((f32)(i));
        p[2] = origin[2] + edgeU[2] + edgeV[2] / 2.0f * ((f32)(i));
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Atpt_SpawnEffects((HalVec3*)p);
    }
}
RE_HOOK(0x004903F8, Atat_SpawnEffects_B);

// ---- round 10: the message handler -----------------------------------------------------------------------------

void* AnimSystem_Load(char* Name);   // src/main/misc.c
typedef void(__cdecl* AtatFreeGlowsFn)(u8* glow, ModelInst* inst);

// The wreck of a killed walker: the kill flags are announced unless that has happened already (`killed`), the
// explosion is spawned and the object removed. (The original has this block twice: for a body hit in the first states
// and for any hit that is not on the head or the neck.)
static inline void Atat_BlowUp(ATAT_OBJECT_VARS* vars, GameObj* obj)
{
    if (vars->killed == 0) {
        AtatActor* a = vars->l3dParam;
        Actor_ApplyEvent(&a->base.destroyed);
    }
    Atat_SpawnEffects_A(vars, 0);
    vars->destroyed = 1;
    Obj_Delete(obj->id);
}

// 0x0048D0B2: message handler of the Imperial all-terrain armoured transport (AT-AT).
s32 __cdecl Atat_Handler(GameObj* obj, s16 msg, void* data)
{
    ATAT_OBJECT_VARS* atat = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
    case MSG_CREATE_ALT: {
        AtatActor* a = data;
        SpawnAltParams* alt = (SpawnAltParams*)data;
        const char* pathName;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(ATAT_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kAtatFile, 0x3ff);
        obj->flags |= OBJF_NO_TARGET;
        if (!(obj->flags & OBJF_CLONE)) {
            atat->l3dParam = a;
            atat->body.frame.pos.x = a->base.hdr.pos.x;
            atat->body.frame.pos.y = a->base.hdr.pos.y;
            atat->body.frame.pos.z = a->base.hdr.pos.z;
            pathName = (const char*)a + a->path.name;
        } else {
            a = alt->l3dCloneParam;
            atat->l3dParam = a;
            if (((const LevelActor*)alt->AppearObj)->noHealth == 3) {
                atat->body.frame.pos = *alt->appearPos;
                pathName = alt->name;
            } else {
                atat->body.frame.pos.x = 0.0f;
                atat->body.frame.pos.y = 0.0f;
                atat->body.frame.pos.z = 0.0f;
                pathName = "-";
            }
        }
        s32 health = ByDifficulty(atat->l3dParam->base.health);   // a walker without health starts as a wreck
        atat->inst = Model_CreateInst("atat");
        if (atat->inst == NULL)
            Assert_Fail("atat->inst != NULL", kAtatFile, 0x421);
        atat->inst->lodDist = (f32*)RE_ADDR(0x005FC6A0);
        Frame_SetRotation(&atat->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        atat->body.vel.z = 0.0f;
        atat->body.vel.y = 0.0f;
        atat->body.vel.x = 0.0f;
        f32 inv = 1.0f / atat->inst->def->radius;
        atat->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &atat->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, atat->body.frame.pos.x, atat->body.frame.pos.y, atat->body.frame.pos.z);
        obj->frame = &atat->body.frame;
        obj->inst = atat->inst;
        if (health > 0) {
            s32 cls = a->side;
            atat->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
            atat->tnode_Neck = Model_FindNode(atat->inst, "joint_4", &atat->neckInfo);
            if (atat->tnode_Neck == NULL)
                Assert_Fail("atat->tnode_Neck != NULL", kAtatFile, 0x43a);
            atat->tnode_Head = Model_FindNode(atat->inst, "head", &atat->headInfo);
            if (atat->tnode_Head == NULL)
                Assert_Fail("atat->tnode_Head != NULL", kAtatFile, 0x43c);
            atat->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(cls)], obj);
            if (a->inRadarList != 0)
                atat->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
            else
                atat->radarNode = NODE_NIL;
            if (!(atat->l3dParam->base.saved & ACTOR_HEADLESS)) {
                Atat_AttachEffects(atat, obj);
            } else {
                atat->bodyTarget = NODE_NIL;
                atat->headTarget = NODE_NIL;
            }
            if (!(atat->l3dParam->base.saved & (ACTOR_DOWN | ACTOR_HEADLESS)))
                atat->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(cls)], obj);
            else
                atat->targetNode = NODE_NIL;
        } else {
            atat->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
            List_Insert(g_ObjListIds[OBJLIST_MISC], obj);               // (the node id is dropped)
            atat->tnode_Neck = Model_FindNode(atat->inst, "joint_4", &atat->neckInfo);
            if (atat->tnode_Neck == NULL)
                Assert_Fail("atat->tnode_Neck != NULL", kAtatFile, 0x458);
            atat->tnode_Head = Model_FindNode(atat->inst, "head", &atat->headInfo);
            if (atat->tnode_Head == NULL)
                Assert_Fail("atat->tnode_Head != NULL", kAtatFile, 0x45a);
            atat->bodyTarget = NODE_NIL;
            atat->headTarget = NODE_NIL;
        }
        atat->radius = atat->inst->def->sphereScale * atat->scale;
        atat->yaw = 0.0f;
        atat->pitch = 0.0f;
        atat->killed = 0;
        atat->scriptKill = 0;
        atat->destroyed = 0;
        atat->foot = 0;
        atat->farTicks = 0;
        atat->turnSoundOn = 0;
        atat->shadow = Shadow_Create(12.0f * atat->scale, 32.0f * atat->scale, SHADOW_BOX);
        atat->shadow->fadeHeight = 7.0f;
        atat->shadow->offsFwd = 0.0f * atat->scale;
        atat->shadow->heightShift = 0.0f;
        atat->shadow->maxAlpha = 0.6f;
        AiSys_Create(&atat->ai, 0, obj, (void*)Atat_OnAiReset, (u16)msg != MSG_CREATE ? (u8*)data : NULL);
        atat->lodTimer = 0.0f;
        if (health > 0) {
            atat->unk_d8 = 0;
            if ((atat->l3dParam->base.saved & ACTOR_DOWN) == 0 && pathName[0] != '-') {
                u8* Spline = Actor_Find(pathName);
                if (Spline == NULL)
                    Assert_Fail("Spline != NULL", kAtatFile, 0x483);
                AtatActor* act = atat->l3dParam;
                AiMove_StartPathA(atat->ai, Spline, act->path.SplineSpeed, act->path.start,
                                  act->path.liftDist, act->path.liftRoll, 0);
                AiMove_SetFlags(atat->ai, MOVEF_GROUND | MOVEF_NO_CHANGES, 0);
            }
        }
        atat->nextClip = 0;
        atat->AnimationData[ANIM_TYPE_WALK] = AnimSystem_Load("imp_stuff/atat_walk");
        if (atat->AnimationData[ANIM_TYPE_WALK] == NULL)
            Assert_Fail("atat->AnimationData[ANIM_TYPE_WALK] != NULL", kAtatFile, 0x48c);
        atat->AnimationData[ANIM_TYPE_DIE] = AnimSystem_Load("imp_stuff/atat_die");
        if (atat->AnimationData[ANIM_TYPE_DIE] == NULL)
            Assert_Fail("atat->AnimationData[ANIM_TYPE_DIE] != NULL", kAtatFile, 0x48e);
        if (health > 0 && (atat->l3dParam->base.saved & ACTOR_DOWN) == 0) {
            atat->clip = ANIM_TYPE_WALK;
            atat->stride = 0.0379575f / atat->scale;
            atat->soundPhase = 0.0f;
            atat->nextSound = *(f32*)RE_ADDR(0x005FC6C8);       // first event time of the walk clip
            atat->soundIndex = 0;
            atat->phase = (f32)crt_fabs(Obj_RandSigned(64.0f));      // random start phase of the walk cycle
            atat->walkerNode = List_Insert(g_ObjListIds[OBJLIST_TOWABLE], obj);
        } else {
            atat->clip = ANIM_TYPE_DIE;
            atat->stride = 0.101220004f / atat->scale;
            atat->soundPhase = 2.0f;
            atat->nextSound = *(f32*)RE_ADDR(0x005FC6C8);
            atat->soundIndex = 0;
            atat->phase = 1.0f;
            atat->inst->flags |= INSTF_BIG_SPHERE;
            atat->killed = 1;
            atat->walkerNode = NODE_NIL;
            Ai_ClearTarget(atat->ai);
            Obj_SetFlag10(obj);
        }
        atat->AnimationObjectHandle = asys_Create(atat->inst->nodes[0].child, atat->AnimationData[atat->clip]);
        if (atat->AnimationObjectHandle == 0)
            Assert_Fail("atat->AnimationObjectHandle != 0", kAtatFile, 0x4ab);
        atat->AnimationHandle = asys_EnableTrack(atat->AnimationObjectHandle, 0);
        if (atat->AnimationHandle == 0)
            Assert_Fail("atat->AnimationHandle != 0", kAtatFile, 0x4ad);
        {
            f32 splineSpeed = atat->l3dParam->path.SplineSpeed;
            if (!(splineSpeed < 0.0f || splineSpeed > 0.0f))     // (equal or NaN: test ah,0x40)
                Assert_Fail("atat->l3dParam->SplineSpeed != 0.0f", kAtatFile, 0x4ae);
        }
        atat->clipLength = 1.0f / (atat->l3dParam->path.SplineSpeed * atat->stride);
        if (atat->state == ATAT_HEADLESS || (atat->l3dParam->base.saved & ACTOR_HEADLESS)) {
            asys_SetLength(atat->AnimationObjectHandle, 1.0f);
            asys_SetTime(atat->AnimationObjectHandle, 1.0f);
            SfxDetachParams params;
            SfxObj_InitDetachParams((f32*)&params);
            params.life = 0.0f;
            SfxObj_Detach((u16*)&params, obj, (void*)"joint_4");
        } else {
            asys_SetLength(atat->AnimationObjectHandle, atat->clipLength);
            asys_SetTime(atat->AnimationObjectHandle, atat->phase);
        }
        break;
    }
    case MSG_DESTROY: {
        if (atat->AnimationData[ANIM_TYPE_WALK] != NULL) {
            atat->AnimationData[ANIM_TYPE_WALK] = NULL;
            asys_DisableTrack(atat->AnimationHandle);
            asys_Free(atat->AnimationObjectHandle);
        }
        Atat_StopLoopSfx(atat);
        gsys_free(atat->shadow);
        Atat_DetachEffects(atat, 0);
        AtatActor* a = atat->l3dParam;
        Ai_OnDestroyed(atat->ai, atat->destroyed, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&atat->ai);
        Model_FreeInst(atat->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        switch (atat->state) {
        case ATAT_NEW:
            atat->state = ATAT_WALKING;
            // fall through
        case ATAT_WALKING:
            if (atat->clip == ANIM_TYPE_WALK) {
                L3d_CheckZone(&atat->body, dt, atat->l3dParam->base.zones);
                AiMove_Update(atat->ai, dt);
                atat->phase = dt / atat->clipLength + atat->phase;
                if (atat->scriptKill == 1)
                    atat->phase = 1.0f;
                if (atat->phase >= 1.0f) {
                    atat->phase = atat->phase - 1.0f;
                    if (atat->killed == 1) {
                        if (atat->scriptKill != 0) {   // killed by a script event: tell its receiver the walker is down
                            ActorNote note;
                            note.kind = NOTE_KILL;
                            note.kill.id = obj->id;
                            note.kill.arg = atat->killArg;
                            msg_SendToList(atat->killReceiver, MSG_NOTE, &note);
                        }
                        atat->nextClip = 1;
                        atat->state = ATAT_FALLING;
                        atat->inst->flags |= INSTF_BIG_SPHERE;
                    }
                    if (atat->nextClip != 0)
                        Atat_SwitchAnim(atat);
                }
                Atat_AdvanceAnim(atat, dt, 0);
            }
            asys_SetTime(atat->AnimationObjectHandle, atat->phase * atat->clipLength);
            Ai_SelectTarget(atat->ai, atat->l3dParam->targetMode1,
                            atat->l3dParam->targetMode2, dt);
            Atat_UpdateMove(atat, dt);
            if (Atat_UpdateFollowLeader(atat) == 1)
                Ai_UpdateGun(atat->ai, dt, 0, 0);
            Atat_StompNearby(atat);
            break;
        case ATAT_FALLING:    // the dying clip: footsteps, then the fall
            atat->phase = dt / atat->clipLength + atat->phase;
            switch (atat->fallStep) {
            case 0:
                if (atat->phase > 0.42f) {
                    atat->fallStep = atat->fallStep + 1;
                    Atat_PlaySfx_61_A(&atat->body.frame.pos);
                }
                break;
            case 1:
                if (atat->phase > 0.68f) {
                    atat->fallStep = atat->fallStep + 1;
                    Atat_PlaySfx_61_B(&atat->body.frame.pos);
                }
                break;
            case 2:
                if (atat->phase > 0.75f) {
                    atat->fallStep = atat->fallStep + 1;
                    Atat_SpawnEffects_B(atat);
                }
                // fall through (the next step is tested in the same frame)
            case 3:
                if (atat->phase > 0.92f) {
                    atat->fallStep = atat->fallStep + 1;
                    Atat_PlaySfx_77(&atat->body.frame.pos);
                }
                break;
            default: break;
            }
            if (atat->phase > 1.0f) {
                if (atat->scriptKill != 0)
                    g_LoopEvents |= LOOPEV_RESPAWN;
                atat->phase = 1.0f;
                atat->state = ATAT_DOWN;
                s32 health = Ai_GetHealth(atat->ai);
                f32 fraction = atat->l3dParam->downHealth;
                if (fraction > 0.0f && fraction < 1.0f) {   // the actor value is the share of the health that is left
                    Ai_SubHealth(atat->ai, (s32)(health * fraction));
                } else if (!(fraction < 0.0f || fraction > 0.0f)) {
                    Ai_SubHealth(atat->ai, health + 10);
                    Atat_SpawnEffects_A(atat, 0);
                    atat->state = ATAT_BLOWN_UP;
                    atat->TrackingSpeed = 1.0f;
                    g_LoopEvents &= ~LOOPEV_RESPAWN;
                    atat->destroyed = 1;
                    return 1;
                } else if (health > (s32)atat->l3dParam->downHealth) {
                    Ai_SubHealth(atat->ai, health - (s32)atat->l3dParam->downHealth);
                }
                AtatActor* a = atat->l3dParam;
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Node_Remove(atat->targetNode, obj);
            }
            asys_SetTime(atat->AnimationObjectHandle, atat->phase * atat->clipLength);
            Ai_SelectTarget(atat->ai, AITARGET_NONE, AITARGET_NONE, dt);
            Atat_UpdateMove(atat, dt);
            break;
        case ATAT_DOWN:
            asys_SetLength(atat->AnimationObjectHandle, 1.0f);
            asys_SetTime(atat->AnimationObjectHandle, 1.0f);
            if (Ai_GetHealth(atat->ai) <= 0) {
                Atat_SpawnEffects_A(atat, 0);
                Obj_Delete(obj->id);
                return 1;
            }
            break;
        case ATAT_BLOWN_UP:    // gone, waiting for the delay
            atat->TrackingSpeed = atat->TrackingSpeed - dt;
            if (!(atat->TrackingSpeed > 0.0f)) {
                g_LoopEvents |= LOOPEV_RESPAWN;
                atat->destroyed = 1;
                Obj_Delete(obj->id);
            }
            return 1;
        default: break;
        }
        if (atat->lodTimer < 0.0f || atat->lodTimer > 0.0f) {   // effect timer (equal and NaN skip)
            atat->lodTimer = atat->lodTimer - dt;
            if (!(atat->lodTimer > 0.0f)) {
                atat->lodTimer = 0.0f;
                atat->inst->lodDist = (f32*)RE_ADDR(0x005FC6A0);
            }
        }
        if (atat->l3dParam->removeWhenFar == 0 || L3d_IsNearViewer(&atat->body.frame.pos) != 0) {
            atat->farTicks = 0;
        } else {
            atat->farTicks = (u16)atat->farTicks + g_FrameTicks;
            if (atat->farTicks > 0x14) {            // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Ai_DeleteIfOwned(atat->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (atat->state == ATAT_BLOWN_UP)
            return 1;
        if (Model_IsVisible(args->view, atat->inst, &atat->body.frame, atat->radius)) {
            if (atat->state != ATAT_HEADLESS) {
                // line of sight from the camera to a point well below the walker: hidden walkers keep their animation frozen
                // (volatile: the original rounds the point to f32 before subtracting the camera position)
                volatile f32 x = atat->body.frame.pos.x;
                volatile f32 y = atat->body.frame.pos.y - atat->scale * 80.0f;
                volatile f32 z = atat->body.frame.pos.z;
                HalVec3 from, delta;
                from = Viewport_ActiveCamera(0)->view.t;
                delta.x = x - from.x;
                delta.y = y - from.y;
                delta.z = z - from.z;
                if (World_LineOfSight(&from, &delta, g_HeightCache, NULL) == 0)
                    asys_Apply(atat->AnimationObjectHandle);
                // neck: half the pitch about X around its pivot, then a quarter of the head's yaw on top of it
                HalMatrix* m = &atat->tnode_Neck->local;
                const ModelNodeInfo* info = atat->neckInfo;
                hal_MtxAddTranslation(m, -info->pivot.x, -info->pivot.y, -info->pivot.z);
                hal_MtxRotateX(m, atat->pitch / 2.0f);
                hal_MtxAddTranslation(m, info->pivot.x, info->pivot.y, info->pivot.z);
                HalMatrix rot, node;
                hal_MtxSetRotY(&rot, atat->yaw / 4.0f);
                hal_MemCopy(&node, m, 0x30);
                hal_MtxMul(&node, &rot, m);
                // head: half the pitch and the yaw, composed onto its node matrix
                m = &atat->tnode_Head->local;
                info = atat->headInfo;
                Obj_NodeMatrixBegin(m, info);
                hal_MtxRotateX(m, atat->pitch / 2.0f);
                hal_MtxRotateY(m, atat->yaw);
                Obj_NodeMatrixEnd(m, info);
            }
            Frame_ToMatrix(&atat->inst->nodes[0].local, &atat->body.frame, atat->scale);
            Model_Draw(args->view, atat->inst, &atat->body.frame, atat->radius);
        } else {
            Model_ReleaseSphereSlot(atat->inst);
            Frame_ToMatrix(&atat->inst->nodes[0].local, &atat->body.frame, atat->scale);
        }
        if (atat->turnSoundOn != 0)
            snd3d_SetEmitter(&atat->turnSound, &atat->body.frame.pos, &atat->body.vel, 0x64);
        if (atat->shadow != NULL) {
            ObjFrame at;
            Model_GetLocator(atat->inst, "sb", 0, &at, NULL, 0);
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &at, atat->shadow);
        }
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = atat->ai;
        Sfx_SpawnImpactByType((u8*)data);
        Atat_PlaySfx_2a(&atat->body.frame.pos);
        if (Ai_GetHealth(ai) > 0) {
            bool headHit = false;                           // head and neck hits cut the head off
            f32 factor;                                     // damage factor of the hit part
            const char* part = hit->pos != NULL ? (const char*)((const WorldHit*)hit->pos)->part : NULL;   // (its name comes first)
            if (part != NULL) {
                if (strcmp(part, "body") == 0) {
                    factor = atat->state > ATAT_WALKING ? 0.2f : 0.1f;
                } else if (strcmp(part, "head") == 0) {
                    factor = 0.6f;
                    headHit = true;
                } else if (strcmp(part, "neck") == 0) {
                    factor = 1.0f;
                    headHit = true;
                } else {
                    factor = atat->state > ATAT_WALKING ? 0.2f : 0.1f;
                }
            } else {
                factor = atat->state > ATAT_WALKING ? 0.2f : 0.1f;
            }
            bool early = false;
            switch (atat->state) {
            case ATAT_NEW:
            case ATAT_WALKING:
                early = true;
                // fall through
            case ATAT_FALLING:
            case ATAT_DOWN:
                hit->damage = (u16)(s32)(hit->damage * factor);
                break;
            default: break;
            }
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                if (early) {
                    Atat_BlowUp(atat, obj);
                } else if (!headHit) {
                    Atat_BlowUp(atat, obj);
                } else {
                    Atat_StopLoopSfx(atat);
                    Atat_SpawnEffects_A(atat, 1);
                    SfxDetachParams params;
                    SfxObj_InitDetachParams((f32*)&params);
                    params.life = 0.0f;
                    SfxObj_Detach((u16*)&params, obj, (void*)"joint_4");
                    atat->state = ATAT_HEADLESS;
                    atat->inst->flags &= (u16)~INSTF_BIG_SPHERE;
                    Atat_DetachEffects(atat, 2);
                    s32 left = Ai_SubHealth(ai, 0);
                    Ai_SubHealth(ai, left - 0x1f4);
                }
                Ai_ClearTarget(ai);
                Obj_SetFlag10(obj);
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_NOTE: {
        ActorNote* note = data;
        switch ((s8)note->kind) {
        case NOTE_SIDE:                                             // side change
            if (Ai_GetHealth(atat->ai) > 0) {
                u32 side = note->side;
                Node_Remove(atat->targetNode, obj);
                atat->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(atat->sideNode, obj);
                atat->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (atat->radarNode != NODE_NIL) {
                    Node_Remove(atat->radarNode, obj);
                    if (atat->l3dParam->inRadarList != 0)
                        atat->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
                }
                Ai_SetMode(atat->ai, (s16)side);
            }
            break;
        case NOTE_HALT:                                           // stop (the walker stands still for 3 s after the next 0xd)
            atat->savedSpeed = AiMove_GetSpeed(atat->ai);
            AiMove_SetSpeed(atat->ai, 0.0f, 0.0f, 0.0f, 0);
            atat->inst->lodDist = (f32*)RE_ADDR(0x005FC6A4);
            atat->lodTimer = 0.0f;
            break;
        case NOTE_GO_ON:                                           // walk on at the saved speed
            AiMove_SetSpeed(atat->ai, atat->savedSpeed, 0.0f, 0.0f, 0);
            atat->lodTimer = 3.0f;
            break;
        case NOTE_KILL:                                           // kill by script: play the dying clip, report back when it ends
            atat->killed = 1;
            atat->l3dParam->base.saved |= ACTOR_DOWN;
            atat->killArg = note->kill.arg;
            atat->killReceiver = note->kill.id;
            atat->scriptKill = 1;
            atat->lodTimer = 3.0f;
            if (atat->walkerNode != NODE_NIL) {
                Node_Remove(atat->walkerNode, obj);
                atat->walkerNode = NODE_NIL;
            }
            Ai_ClearTarget(atat->ai);
            Obj_SetFlag10(obj);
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
RE_HOOK(0x0048D0B2, Atat_Handler);
