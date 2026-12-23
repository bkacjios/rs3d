// Object type Devastator (original src/Objects/WorldDevastator.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/WorldDevastator.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004BA736: one-shot positional sound 0x23
void __cdecl Devastator_PlaySfx_23(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x23, 0x7F, 0x64);
}
RE_HOOK(0x004BA736, Devastator_PlaySfx_23);

// 0x004BEED3: signed XZ angle
f32 __cdecl Devastator_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004BEED3, Devastator_SignedAngleXZ);

// 0x004BEF78: signed pitch angle
f32 __cdecl Devastator_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004BEF78, Devastator_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004BF088: hit flash timer of a turret (flash) and its recoil
void __cdecl Devastator_UpdateTimers(WDEV_GUN_OBJECT_VARS* vars, f32 dt)
{
    Obj_StepFlashTimer(&vars->flash, &vars->recoil, dt);
}
RE_HOOK(0x004BF088, Devastator_UpdateTimers);

// 0x004BEFDB: formation following of a turret, with the frame turned to its pitch / yaw; returns 1 when the group code moved it
u8 __cdecl Devastator_UpdateFollowLeader(WDEV_GUN_OBJECT_VARS* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(vars->ai) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, vars->pitch, vars->yaw);
        if (AiGroup_UpdateFollow(vars->ai) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x004BEFDB, Devastator_UpdateFollowLeader);

// 0x004BB7E2: two one-shot sounds at once (0x75 and 0x77)
void __cdecl Devastator_PlaySfx_75_77(DevVars* vars)
{
    HalVec3* pos = &vars->body.frame.pos;
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x75, 0x7f, 0x64);
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x77, 0x7f, 0x64);
}
RE_HOOK(0x004BB7E2, Devastator_PlaySfx_75_77);

// 0x004BAC53: hover bob (hoverPhase, hoverRate, height from the actor's hoverHeight)
void __cdecl Devastator_UpdateSpin(DevVars* vars, f32 dt) { Obj_Hover(&vars->body.frame.pos, dt, &vars->hoverPhase, &vars->hoverRate, &vars->actor->hoverHeight); }
RE_HOOK(0x004BAC53, Devastator_UpdateSpin);

// 0x004B8B60: level reset hook, clears the type's static state byte
#define g_DevastatorLevelState RE_GLOBAL(0x0064C400, u8)
void __cdecl Devastator_ResetLevel() { g_DevastatorLevelState = 0; }
RE_HOOK(0x004B8B60, Devastator_ResetLevel);

// ---- round 11: the Devastator internals -----------------------------------------------------------------------------
static const char kDevFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, Player_GetFrame, (s32 player));
RE_FUNC(0x0047337B, void, __cdecl, Particle_AddForce, (s16 id, void* force));

// One row (0x3c bytes) per gun kind (WDEV_GUN_OBJECT_VARS.kind), table at 0x6004A8. The kinds are the five gun layouts of the hull
// (0 and 2 twin guns, 1 / 3 single mounts, 4 the heavy turret); the rows hold three node names, the aim point offset,
// the shot spread, the shot speed and the yaw / pitch limits of the body turn.
typedef struct DevastatorKind DevastatorKind;
struct DevastatorKind {
    const char* names[3];   // +0x00 the gun nodes of the model
    f32 aimOffset[3];   // +0x0c added (times the scale) to the leader direction in UpdateMove
    f32 spread[3];      // +0x18 shot spread given to Ai_FireWeapon
    f32 shotSpeed;      // +0x24 shot speed (steering lead and Ai_FireWeapon)
    f32 yawLo, yawHi;   // +0x28 / +0x2c body yaw limits (degrees)
    f32 pitchLo, pitchHi;   // +0x30 / +0x34
    f32 recoilDist;     // +0x38 how far the barrel moves back at full recoil
};
RE_LAYOUT32(DevastatorKind, 0x3c);
RE_VAR(0x006004A8, DevastatorKind[5], g_DevKinds);
#define DevKind(vars) (&g_DevKinds[(vars)->kind])

// Creation data of the water vortex (VortexHandler message 1, 0x44 bytes). `vel` and, outside the frontend, `ownerInst` are
// never written by SplitDebris.
typedef struct DevVortexInit {
    ObjFrame frame;       // +0x00 locator frame, up vector negated
    HalVec3 vel;          // +0x24 unset (the vortex clears its own velocity)
    f32 scale[3];         // +0x30
    u16 owner;            // +0x3c hull object (0xffff in the frontend)
    s16 locator;          // +0x3e locator number "0N"
    ModelInst* ownerInst; // +0x40 only set in the frontend (g_InFrontend)
} DevVortexInit;
RE_LAYOUT32(DevVortexInit, 0x44);

// Creation data of the turrets (TurretHandler message 1, 0x3c bytes); `vel` is never written.
typedef struct DevTurretInit {
    DevTurretActor* actor; // +0x00 actor record of the turret kind (Actor_Find of the hull actor's turretNames)
    ObjFrame frame;       // +0x04 locator frame
    HalVec3 vel;          // +0x28 unset (the turret clears its velocity)
    f32 scale;            // +0x34 of the hull actor (scale.x)
    u16 owner;            // +0x38 hull object
    u16 kind;             // +0x3a 0 "tpt", 1 "btg", 2 "sdh", 3 "spt", 4 "btm"
} DevTurretInit;
RE_LAYOUT32(DevTurretInit, 0x3c);

// Creation data of the shield generator (ShieldGenHandler message 1, 0x48 bytes); unset24 and the padding at the end are never written.
typedef struct DevShieldGenInit {
    ObjFrame frame;       // +0x00 locator "shld"
    f32 unset24[3];       // +0x24 unset (the generator clears its velocity)
    f32 scale;            // +0x30 of the hull actor (scale.x)
    s32 health;           // +0x34
    s32 unused[3];        // +0x38 what follows it in the actor record
    u16 owner;            // +0x44 hull object
} DevShieldGenInit;

void __cdecl Devastator_SpawnEffects_A(DevVars* vars);
void __cdecl Devastator_SpawnEffects_B(const HalVec3* pos);
void __cdecl Devastator_SpawnEffects_C(DevVars* vars);

// 0x004BAD35: tractor pull. The player is pushed toward the nozzle locator "vacu0" while inside its cone (dot of the nozzle
// direction with the direction to the player above pullCone) and nearer than pullRange; the force grows with the depth.
__attribute__((noinline)) void __cdecl Devastator_UpdateVacuumPull(DevVars* vars)
{
    ObjFrame nozzle;
    Model_GetLocator(vars->inst, "vacu0", 0, &nozzle, NULL, 0);
    ObjFrame* player = Player_GetFrame(0);
    HalVec3 toPlayer;
    toPlayer.x = player->pos.x - nozzle.pos.x;
    toPlayer.y = player->pos.y - nozzle.pos.y;
    toPlayer.z = player->pos.z - nozzle.pos.z;
    volatile f32 dist = hal_VecNormalize(&toPlayer);
    volatile f32 dot = hal_VecDot(&nozzle.fwd, &toPlayer);
    if (dot > vars->pullCone && !(dist >= vars->pullRange)) {
        volatile f32 depth = vars->pullRange - dist;
        volatile f32 pull = depth * vars->pullForce;
        // (the original negates the unrounded product and multiplies by the rounded copy)
        f32 force = -(depth * vars->pullForce) * pull;
        pull = force;
        toPlayer.x = toPlayer.x * pull;
        toPlayer.y = toPlayer.y * pull;
        toPlayer.z = toPlayer.z * pull;
        Craft_SetKnockback(0, &toPlayer.x);
    }
}
RE_HOOK(0x004BAD35, Devastator_UpdateVacuumPull);

// 0x004BBB40: damage tilt. The up vector turns back toward (0, 1, 0) about tiltAxis by at most 3 * dt degrees (quaternion
// tiltFrom, the forward vector follows), then scaleY eases from `scale` down to restScaleY (0.33 per second of the difference).
__attribute__((noinline)) void __cdecl Devastator_UpdateTilt(DevVars* vars, f32 dt)
{
    HalVec3 worldUp = {0.0f, 1.0f, 0.0f};
    volatile f32 cosAngle = hal_VecDot(&worldUp, &vars->body.frame.up);
    if (!(cosAngle >= 0.9996f)) {
        hal_VecCross(&vars->tiltAxis, &vars->body.frame.up, &worldUp);
        if (hal_VecLength(&vars->tiltAxis) > 1e-05f) {
            volatile f32 angle = Math_Acos(cosAngle) * 57.29578f;
            if (!(3.0f * dt >= angle))
                angle = 3.0f * dt;
            hal_QuatFromAxisAngle(&vars->tiltFrom, &vars->tiltAxis, angle);
            HalVec3 r;
            hal_QuatRotateVector(&vars->tiltFrom, &vars->body.frame.fwd, &r);
            vars->body.frame.fwd = r;
            hal_QuatRotateVector(&vars->tiltFrom, &vars->body.frame.up, &r);
            vars->body.frame.up = r;
            Frame_Orthonormalize(&vars->body.frame);
            vars->scaleY = vars->scaleY - (vars->scale - vars->restScaleY) * dt * 0.33f;
            if (!(vars->scaleY >= vars->restScaleY))   // (also taken for NaN: test ah,1 / je)
                vars->scaleY = vars->restScaleY;
        }
    }
}
RE_HOOK(0x004BBB40, Devastator_UpdateTilt);

// 0x004BB603: the falling wreck. The body (restored from `flown` first and saved back at the end) is moved by gravity 0.7
// and the velocity; on touching the ground (height <= y) it lands: DEV_LANDED, it starts to sag (scaleY = scale, restScaleY =
// 0.9 * scale), the four section objects are deleted, a message 5 (hit, kind 7) goes to the turrets, and the ground effects
// (Devastator_SpawnEffects_A) and two sounds are started.
__attribute__((noinline)) void __cdecl Devastator_UpdateDebrisFall(DevVars* vars, f32 dt)
{
    hal_MemCopy(&vars->body, &vars->flown, 0x30);
    Rounded(vars->body.vel.y) = 0.7f * dt + vars->body.vel.y;
    vars->body.frame.pos.x = vars->body.vel.x * dt + vars->body.frame.pos.x;
    vars->body.frame.pos.y = vars->body.vel.y * dt + vars->body.frame.pos.y;
    vars->body.frame.pos.z = vars->body.vel.z * dt + vars->body.frame.pos.z;
    volatile f32 ground = World_GetHeight(vars->body.frame.pos.x, vars->body.frame.pos.z, g_HeightCache, NULL);
    if (!(ground > vars->body.frame.pos.y)) {   // (also taken for NaN: test ah,0x41 / je)
        vars->body.frame.pos.y = ground;
        vars->state = DEV_LANDED;
        vars->scaleY = vars->scale;
        vars->restScaleY = vars->scale * 0.9f;
        for (s32 i = 0; i < 4; i++) {
            if (vars->section[i] != NODE_NIL) {
                Obj_Delete(vars->section[i]);
                vars->section[i] = NODE_NIL;
            }
        }
        ObjHitMsg hit;
        hit.sourceId = -1;
        hit.shooterId = NODE_NIL;
        hit.type = SHOT_NONE;
        hit.damage = 0xffff;
        hit.pos = NULL;
        for (s32 i = 0; i < vars->NumChildren; i++) {
            if (vars->turrets[i] != NODE_NIL) {
                msg_SendToList(vars->turrets[i], MSG_HIT, &hit);
                vars->turrets[i] = NODE_NIL;
            }
        }
        Devastator_SpawnEffects_A(vars);
        Devastator_PlaySfx_75_77(vars);
    }
    hal_MemCopy(&vars->flown, &vars->body, 0x30);
}
RE_HOOK(0x004BB603, Devastator_UpdateDebrisFall);

// 0x004BB9DC: dust puff at the ground point `pos` (x, y, z): a 3 second emitter drifting down, coloured by the surface.
__attribute__((noinline)) void __cdecl Devastator_SpawnEffects_B(const HalVec3* pos)
{
    ObjEmitterParams p;
    memset(&p, 0, sizeof p);
    const f32 sizeStartScale = 10.0f, sizeEndScale = 15.0f;
    p.radius = 5.0f;
    p.pos[0] = pos->x;
    p.pos[1] = pos->y;
    p.pos[2] = pos->z;
    p.vel[0] = 0.0f; p.vel[1] = -3.0f; p.vel[2] = 0.0f;
    p.speedVar = 0.0f;
    p.dir[0] = 0.0f; p.dir[1] = 0.0f; p.dir[2] = 1.0f;
    p.side[0] = 1.0f; p.side[1] = 0.0f; p.side[2] = 0.0f;
    p.spawnRadius = 0.1f;
    p.spreadDir = 0;
    p.spreadSide = 0;
    p.rate = 2.0f;
    p.rateVar = 0.0f;
    p.rateDecay = 0.0f;
    p.life = 3.0f;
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
    p.maxParticles = 4;
    p.meshFlags = HALOBJ_QUALITY_BOTH(4);
    p.flags = PF_TRANSLUCENT;
    Particle_CreateEmitter(&p);
}
RE_HOOK(0x004BB9DC, Devastator_SpawnEffects_B);

// 0x004BB82D: the wreck lands: dust puffs along the edges of the hull's footprint (face of the object at 1.05 scale):
// three along each long edge (both sides), then three along each short edge (both sides).
__attribute__((noinline)) void __cdecl Devastator_SpawnEffects_A(DevVars* vars)
{
    f32 origin[3], edgeU[3], edgeV[3];
    Sfx_GetObjectFace(vars->ai->MyID, origin, edgeU, edgeV, 1.0499999523162842f);
    for (s32 i = 0; i < 3; i++) {
        f32 p[3];
        p[0] = edgeU[0] / 3.0f * ((f32)(i)) + origin[0];
        p[2] = edgeU[2] / 3.0f * ((f32)(i)) + origin[2];
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B((HalVec3*)p);
        p[0] = origin[0] + edgeV[0] + edgeU[0] / 3.0f * ((f32)(i));
        p[2] = origin[2] + edgeV[2] + edgeU[2] / 3.0f * ((f32)(i));
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B((HalVec3*)p);
    }
    for (s32 i = 1; i < 4; i++) {
        f32 p[3];
        p[0] = edgeV[0] / 5.0f * ((f32)(i)) + origin[0];
        p[2] = edgeV[2] / 5.0f * ((f32)(i)) + origin[2];
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B((HalVec3*)p);
        p[0] = origin[0] + edgeU[0] + edgeV[0] / 5.0f * ((f32)(i));
        p[2] = origin[2] + edgeU[2] + edgeV[2] / 5.0f * ((f32)(i));
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B((HalVec3*)p);
    }
}
RE_HOOK(0x004BB82D, Devastator_SpawnEffects_A);

s32 __cdecl Devastator_DebrisHandler(GameObj* obj, s16 msg, void* data);

// 0x004BBCA5: smoke plumes of the burning hull, every 0.4 s (smokeTimer, counted down by 1/30 per call). A random
// vent "vacu<0|1|2|4|5>" (3 and 6 map to 0) is looked up; two emitters are started 6 units ahead of it, a short fat one that
// carries the debris child handler (flag 0x40) and a longer thinner one, each pulled by two of the four
// smokeForce records (gravity-like push along the vent direction).
// The second emitter reuses the first one's parameter block: it keeps the child handler.
__attribute__((noinline)) void __cdecl Devastator_SpawnEffects_C(DevVars* vars)
{
    vars->smokeTimer = vars->smokeTimer - 0.033333335f;
    if (vars->smokeTimer > 0.0f)
        return;
    vars->smokeTimer = 0.4f;
    char name[6] = {'v', 'a', 'c', 'u', ((char)(crt_rand() % 7 + 0x30)), 0};
    if (name[4] == '3' || name[4] == '6')
        name[4] = '0';
    ObjFrame vent;
    Model_GetLocator(vars->inst, name, 0, &vent, NULL, 0);
    volatile f32 px = vent.fwd.x * 6.0f + vent.pos.x;
    volatile f32 pz = vent.fwd.z * 6.0f + vent.pos.z;
    volatile f32 py = World_GetHeight(px, pz, g_HeightCache, NULL);
    ParticleForce* force = vars->smokeForce;
    // push A (0x228): from the vent, no accel, radius^2 144, strength 60
    force[0].pos[0] = vent.pos.x; force[0].pos[1] = vent.pos.y; force[0].pos[2] = vent.pos.z;
    force[0].accel[0] = 0.0f; force[0].accel[1] = 0.0f; force[0].accel[2] = 0.0f;
    force[0].radiusSq = 144.0f; force[0].strength = 60.0f; force[0].isPoint = 1;
    // push B (0x24c): 3 units in front of the vent, strength 60, accel 0 / -24
    force[1].pos[0] = vent.fwd.x * 3.0f + vent.pos.x;
    force[1].pos[1] = vent.fwd.y * 3.0f + vent.pos.y;
    force[1].pos[2] = vent.fwd.z * 3.0f + vent.pos.z;
    force[1].accel[0] = 0.0f; force[1].accel[1] = 0.0f; force[1].accel[2] = 0.0f;
    force[1].radiusSq = 60.0f; force[1].strength = -24.0f; force[1].isPoint = 1;
    force[2].pos[0] = vent.pos.x; force[2].pos[1] = vent.pos.y; force[2].pos[2] = vent.pos.z;
    force[2].accel[0] = 0.0f; force[2].accel[1] = 0.0f; force[2].accel[2] = 0.0f;
    force[2].radiusSq = 160.0f; force[2].strength = 80.0f; force[2].isPoint = 1;
    force[3].pos[0] = vent.fwd.x * 3.0f + vent.pos.x;
    force[3].pos[1] = vent.fwd.y * 3.0f + vent.pos.y;
    force[3].pos[2] = vent.fwd.z * 3.0f + vent.pos.z;
    force[3].accel[0] = 0.0f; force[3].accel[1] = 0.0f; force[3].accel[2] = 0.0f;
    force[3].radiusSq = 60.0f; force[3].strength = -35.0f; force[3].isPoint = 1;

    ObjEmitterParams p;
    memset(&p, 0, sizeof p);
    volatile f32 sizeStart = (f32)((crt_fabs(Obj_RandSigned(42.666668f)) + 0.5) * 0.699999988079071);
    volatile f32 sizeEnd = (f32)((crt_fabs(Obj_RandSigned(42.666668f)) + 0.5) * 0.30000001192092896);
    p.radius = 5.0f;
    p.pos[0] = px; p.pos[1] = py; p.pos[2] = pz;
    p.vel[0] = 0.0f; p.vel[1] = -2.0f; p.vel[2] = 0.0f;
    p.speedVar = 0.0f;
    p.dir[0] = 0.0f; p.dir[1] = 0.0f; p.dir[2] = 1.0f;
    p.side[0] = 1.0f; p.side[1] = 0.0f; p.side[2] = 0.0f;
    p.spawnRadius = 2.0f;
    p.rate = 10.0f;
    p.life = 1.8f;
    p.drag = 0.8f;
    p.unk58 = 1.0f;
    p.frames = g_ParticleSprites + 0xe;
    p.numFrames = 1;
    p.colors = (u32*)particle_colors;
    p.numColors = 16;
    p.sizeStart = ((u16)(((s32)(256.0f * sizeStart))));
    p.sizeEnd = ((u16)(((s32)(256.0f * sizeEnd))));
    p.maxParticles = ((s16)(((s32)(p.rate))));
    p.meshFlags = HALOBJ_QUALITY_BOTH(4);
    p.flags = PF_TRANSLUCENT | PF_CHILD_OBJECT;
    p.childHandler = (void*)Devastator_DebrisHandler;
    u16 em = Particle_CreateEmitter(&p);
    Particle_AddForce(em, &force[0]);
    Particle_AddForce(em, &force[1]);
    // second, longer and thinner emitter
    volatile f32 scale = (f32)(crt_fabs(Obj_RandSigned(64.0f)) + 0.6000000238418579);
    sizeStart = 0.7f * scale;
    sizeEnd = 0.1f;
    p.radius = 5.0f;
    p.pos[0] = px; p.pos[1] = py; p.pos[2] = pz;
    p.vel[0] = 0.0f; p.vel[1] = -1.7999999523162842f; p.vel[2] = 0.0f;
    p.speedVar = 0.0f;
    p.dir[0] = 0.0f; p.dir[1] = 0.0f; p.dir[2] = 1.0f;
    p.side[0] = 1.0f; p.side[1] = 0.0f; p.side[2] = 0.0f;
    p.spawnRadius = 0.800000011920929f;
    p.spreadDir = 0;
    p.spreadSide = 0;
    p.rate = 40.0f;
    p.rateVar = 0.0f;
    p.rateDecay = 0.0f;
    p.life = 1.0f;
    p.lifeVar = 0.0f;
    p.drag = 0.8f;
    p.unk58 = 1.0f;
    p.unk5c = 0.0f;
    p.frames = g_ParticleSprites + 0xe;
    p.numFrames = 1;
    p.colors = (u32*)particle_colors;
    p.numColors = 16;
    p.sizeStart = ((u16)(((s32)(256.0f * sizeStart))));
    p.sizeEnd = ((u16)(((s32)(256.0f * sizeEnd))));
    p.maxParticles = ((s16)(((s32)(p.rate))));
    p.meshFlags = HALOBJ_QUALITY_BOTH(4);
    p.flags = PF_TRANSLUCENT;
    em = Particle_CreateEmitter(&p);
    Particle_AddForce(em, &force[2]);
    Particle_AddForce(em, &force[3]);
}
RE_HOOK(0x004BBCA5, Devastator_SpawnEffects_C);

// 0x004BA556: AI reset of the main hull: sectionHealth (all four take the value Ai_InitHealth returns), hover bob start
// (random phase, rate from the actor), damage tilt (tiltRate = 1 / the actor's DamageTiltTime, asserted > 0), the pull of the vacuum
// by difficulty (pullCone as a cosine, pullRange, pullForce), and the AI mode.
__attribute__((noinline)) void __cdecl Devastator_OnAiReset_A(GameObj* obj)
{
    DevVars* vars = obj->data;
    DevActor* param = vars->actor;
    vars->state = DEV_NEW;
    vars->sectionHealth[3] = Ai_InitHealth(vars->ai, &vars->actor->health, vars->actor);
    vars->sectionHealth[2] = vars->sectionHealth[3];
    vars->sectionHealth[1] = vars->sectionHealth[2];
    vars->sectionHealth[0] = vars->sectionHealth[1];
    vars->sectionsGone = 0;
    vars->numGone = 0;
    vars->shielded = 1;
    vars->hoverPhase = Obj_RandSigned(64.0640640258789f);
    vars->hoverRate = param->hoverRate;
    vars->tilt = 0.0f;
    vars->tiltPhase = 0.0f;
    if (!(param->DamageTiltTime > 0.0f))
        Assert_Fail("param->DamageTiltTime > 0.0f", kDevFile, 0x127);
    vars->tiltRate = 1.0f / param->DamageTiltTime;
    vars->tiltAngle = param->tiltAngle;
    vars->tiltBlend = 0.0f;
    vars->firstGone = 0;
    vars->breaksUp = 0;
    vars->smokeTimer = 0.0f;
    vars->pullCone = (f32)crt_cos((double)(ByDifficulty(param->pullCone) * 0.017453292f));
    vars->pullRange = ByDifficulty(param->pullRange);
    vars->pullForce = ByDifficulty(param->pullForce);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
}
RE_HOOK(0x004BA556, Devastator_OnAiReset_A);

s32 __cdecl Devastator_AimGun_A(GameObj* obj);
s32 __cdecl Devastator_AimGun_B(GameObj* obj);
s32 __cdecl Devastator_AimGun_C(GameObj* obj, s32 which);
s32 __cdecl Devastator_AimGun_D(GameObj* obj, s32 which);
s32 __cdecl Devastator_AimGun_E(GameObj* obj);

// 0x004BDF56: AI reset of a gun turret of the hull ("wgun"): health, turn speed (the actor's trackSpeed by difficulty * 30,
// asserted > 0), the wander cones and ranges by difficulty (cones clamped to 70 degrees, ranges to 50, except for gun kind 4)
// and the gun timer with the aim callback of the kind: 0 A, 1 D, 2 B, 3 C (shot speed 15), 4 E (shot speed 50, shotsLeft from
// the actor's shots by difficulty).
__attribute__((noinline)) void __cdecl Devastator_OnAiReset_B(GameObj* obj)
{
    WDEV_GUN_OBJECT_VARS* wgun = obj->data;
    DevTurretActor* a = wgun->actor;
    wgun->dying = 0;
    wgun->ai->healthIsValue = 1;
    Ai_InitHealth(wgun->ai, (&a->health), NULL);
    wgun->TrackingSpeed = ByDifficulty(a->trackSpeed);
    wgun->TrackingSpeed = wgun->TrackingSpeed * 30.0f;
    if (!(wgun->TrackingSpeed > 0.0f))
        Assert_Fail("wgun->TrackingSpeed > 0.0f", kDevFile, 0x150);
    wgun->flash = 1.0f;
    wgun->recoil = 0.0f;
    wgun->barrel = 0;
    f32 coneA = ByDifficulty(a->cone);
    f32 coneB = ByDifficulty(a->range);
    f32 rateA = ByDifficulty(a->playerCone);
    f32 rateB = ByDifficulty(a->playerRange);
    if (wgun->kind != DEVTURRET_BTM) {
        if (coneB > 50.0f) coneB = 50.0f;
        if (rateB > 50.0f) rateB = 50.0f;
        if (coneA > 70.0f) coneA = 70.0f;
        if (rateA > 70.0f) rateA = 70.0f;
    }
    Ai_InitWander(wgun->ai, coneA, coneB, rateA, rateB);
    void* cb;
    f32 shotSpeed = 15.0f;
    switch (wgun->kind) {
    case DEVTURRET_TPT: cb = (void*)Devastator_AimGun_A; break;
    case DEVTURRET_BTG: cb = (void*)Devastator_AimGun_D; break;
    case DEVTURRET_SDH: cb = (void*)Devastator_AimGun_B; break;
    case DEVTURRET_SPT: cb = (void*)Devastator_AimGun_C; break;
    case DEVTURRET_BTM: cb = (void*)Devastator_AimGun_E; shotSpeed = 50.0f; break;
    default: cb = NULL; break;
    }
    if (cb) {
        Ai_SetupGun(wgun->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance, cb, 0,
                    DevKind(wgun)->shotSpeed, shotSpeed, 0);
        if (wgun->kind == DEVTURRET_BTM)
            wgun->shotsLeft = ByDifficulty(a->shots);
    }
    Ai_SetMode(wgun->ai, SIDE_ENEMY);
}
RE_HOOK(0x004BDF56, Devastator_OnAiReset_B);

// 0x004BF9A0: AI reset of the shield generator: healthIsValue of the AI, the health from its creation data (`user` is the
// DevShieldGenInit), mode 1, and `destroyed` cleared.
__attribute__((noinline)) void __cdecl Devastator_OnTurretAiReset(GameObj* obj, void* vars_, void* user)
{
    WDEV_SHLD_GEN_OBJECT_VARS* vars = obj->data;
    vars->ai->healthIsValue = 1;
    Ai_InitHealth(vars->ai, &((DevShieldGenInit*)user)->health, NULL);
    Ai_SetMode(vars->ai, SIDE_ENEMY);
    vars->destroyed = 0;
}
RE_HOOK(0x004BF9A0, Devastator_OnTurretAiReset);

// The shot sound of every Devastator gun (12 units, 0.3, id 0x16, volumes 0x6e / 0x3c), played from the hull.
#define Dev_GunSfx(vars) Obj_PlaySfx3D(&vars->body.frame.pos, 12.0f, 0.3f, 0x16, 0x6e, 0x3c)

// 0x004BE329: twin gun kind 0: both barrels ("a_b", sub 0 and 1, sharing one matrix) must have a lookahead before the
// pair fires weapon 2 (the hull's row of the kind table gives spread and speed). Always returns 0.
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_A(GameObj* obj)
{
    WDEV_GUN_OBJECT_VARS* vars = obj->data;
    ObjFrame gunA, gunB;
    HalMatrix m;
    f32 delayA, delayB;
    Model_GetLocator(vars->inst, "a_b", 0, &gunA, &m, 0);
    Model_GetLocator(vars->inst, "a_b", 1, &gunB, &m, 1);
    if (AiMove_Lookahead(vars->ai, (ObjBody*)&gunA, 0.5f, 0, &delayA) == 1 &&
        AiMove_Lookahead(vars->ai, (ObjBody*)&gunB, 0.5f, 0, &delayB) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunA, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayA);
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunB, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayB);
        Dev_GunSfx(vars);
        vars->flash = 0.0f;
    }
    return 0;
}
RE_HOOK(0x004BE329, Devastator_AimGun_A);

// 0x004BE4DC: the same for gun kind 2 (its own copies of the node names).
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_B(GameObj* obj)
{
    WDEV_GUN_OBJECT_VARS* vars = obj->data;
    ObjFrame gunA, gunB;
    HalMatrix m;
    f32 delayA, delayB;
    Model_GetLocator(vars->inst, "a_b", 0, &gunA, &m, 0);
    Model_GetLocator(vars->inst, "a_b", 1, &gunB, &m, 1);
    if (AiMove_Lookahead(vars->ai, (ObjBody*)&gunA, 0.5f, 0, &delayA) == 1 &&
        AiMove_Lookahead(vars->ai, (ObjBody*)&gunB, 0.5f, 0, &delayB) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunA, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayA);
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gunB, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayB);
        Dev_GunSfx(vars);
        vars->flash = 0.0f;
    }
    return 0;
}
RE_HOOK(0x004BE4DC, Devastator_AimGun_B);

// 0x004BE68F: gun kind 3: three barrels "a_b_c" (sub 0..2). Sub 0 and 1 re-arm the aim (Ai_SetGunTarget 1/15 s), sub 2 does not.
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_C(GameObj* obj, s32 which)
{
    WDEV_GUN_OBJECT_VARS* vars = obj->data;
    ObjFrame gun;
    f32 delay;
    if (which != 2) {
        Ai_SetGunTarget(vars->ai, 0.06666667014360428f, 0);
        Model_GetLocator(vars->inst, "a_b_c", which, &gun, NULL, 0);
    } else {
        Model_GetLocator(vars->inst, "a_b_c", which, &gun, NULL, 0);
    }
    if (AiMove_Lookahead(vars->ai, (ObjBody*)&gun, 0.5f, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gun, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delay);
        Dev_GunSfx(vars);
        vars->flash = 0.0f;
    }
    return 0;
}
RE_HOOK(0x004BE68F, Devastator_AimGun_C);

// 0x004BE7A7: gun kind 1: two barrels "a_b", sub 0 re-arms the aim (1/30 s). (For a sub other than 0 or 1 the original
// leaves the locator frame uninitialised; the AI only calls it with 0 and 1.)
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_D(GameObj* obj, s32 which)
{
    WDEV_GUN_OBJECT_VARS* vars = obj->data;
    ObjFrame gun;
    f32 delay;
    if (which == 0) {
        Ai_SetGunTarget(vars->ai, 0.033333335f, 0);
        Model_GetLocator(vars->inst, "a_b", which, &gun, NULL, 0);
    } else if (which == 1) {
        Model_GetLocator(vars->inst, "a_b", which, &gun, NULL, 0);
    }
    if (AiMove_Lookahead(vars->ai, (ObjBody*)&gun, 0.5f, 0, &delay) == 1) {
        Ai_FireWeapon(vars->ai, SHOT_LASER_GREEN, &gun, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delay);
        Dev_GunSfx(vars);
        vars->flash = 0.0f;
    }
    return 0;
}
RE_HOOK(0x004BE7A7, Devastator_AimGun_D);

// Parameter block of message 10 sent to the heavy shell of gun kind 4.
typedef struct DevShellInit DevShellInit;
struct DevShellInit {
    u16 type;       // +0x00 0, then 4
    u16 leader;     // +0x02 AI target id
    f32 life;       // +0x04 the actor's shellLife by difficulty / 30
    u32 p8;         // +0x08
    u32 pC;         // +0x0c
    f32 minusOne;   // +0x10
    u8  mode;       // +0x14
    u8  pad15[3];
    f32 f18;        // +0x18 the actor's shell_b8 for the second message (uninitialised for the first)
};

// 0x004BE8A4: heavy turret (kind 4). Only fires once the actor's fireFlag is set and its fireCounter has reached fireCount, and
// only while the target's y is at most a quarter of the actor's maxHeight. `barrel` cycles 0..3 ("a_b" for 0 and 1, "c_d" for
// 2 and 3, sub = index & 1). With the actor's `homing` the shell (weapon 0xb) gets two messages 10: the target with its life
// (shellLife), and one of type 4 with shell_b8. shotsLeft counts down; the function returns 1 when it reached zero (the gun is
// spent), else 0.
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_E(GameObj* obj)
{
    WDEV_GUN_OBJECT_VARS* vars = obj->data;
    DevTurretActor* a = vars->actor;
    s32 result = 0;
    if (a->fireFlag != 0 && g_ScriptFlags[a->fireFlag] == 0)
        return 0;
    if (a->fireCounter != 0 && g_GameCounters[a->fireCounter] < a->fireCount)
        return 0;
    ObjBody gun;   // (the target frame buffer is reused for the gun locator: its velocity part stays the target's)
    f32* target = Ai_GetTargetFrame(vars->ai, (f32*)&gun);
    if (!(a->maxHeight * 0.25f >= target[1]))
        return 0;
    s16 idx = vars->barrel;
    char* nodeName = idx < 2 ? "a_b" : "c_d";
    Model_GetLocator(vars->inst, nodeName, idx & 1, &gun.frame, NULL, 0);
    vars->barrel = (u16)((idx + 1) % 4);
    f32 delay;
    if (AiMove_Lookahead(vars->ai, &gun, 0.5f, 0, &delay) == 1) {
        DevShellInit init;
        init.type = SHOTMOD_TARGET;
        init.leader = Ai_GetTargetId(vars->ai);
        init.p8 = 0;
        init.life = ((f32)(ByDifficulty(a->shellLife))) * 0.033333335f;
        init.pC = 0;
        init.minusOne = -1.0f;
        init.mode = 0;
        u16 shot = Ai_FireWeapon(vars->ai, SHOT_AI_MISSILE, &gun.frame, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delay);
        if (a->homing != 0) {
            msg_SendToList(shot, MSG_MODIFY_SHOT, &init);
            init.type = SHOTMOD_HOME_DELAY;
            init.f18 = a->shell_b8;
            msg_SendToList(shot, MSG_MODIFY_SHOT, &init);
        }
        Dev_GunSfx(vars);
        vars->shotsLeft = vars->shotsLeft - 1;
        if (vars->shotsLeft == 0)
            result = 1;
    }
    return result;
}
RE_HOOK(0x004BE8A4, Devastator_AimGun_E);

// 0x004BEB1D: turn of a turret toward the target, every frame. With a target in range the aim point (target frame led by the
// shot speed of the kind, moved by the kind's aim offset * scale, in the turret's local frame) becomes the direction the turret
// (yaw, pitch) turns to at most dt * TrackingSpeed degrees; the angles are limited to the kind's limits. Without a target
// the AI target is cleared.
__attribute__((noinline)) void __cdecl Devastator_UpdateMove(WDEV_GUN_OBJECT_VARS* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x00600498)));   // (0, 0, 1)
    if (Ai_HasTarget(vars->ai) != 1 || Ai_TargetInRange(vars->ai) != 1) {
        Ai_ClearTarget(vars->ai);
        return;
    }
    f32 leaderBuf[12];
    f32* leader = Ai_GetTargetFrame(vars->ai, leaderBuf);
    HalVec3 steer;
    AiMove_SteerToward(vars, leader, DevKind(vars)->shotSpeed, &steer.x);
    HalMatrix m, inv;
    Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
    hal_MtxInverse(&inv, &m);
    HalVec3 local, dir, cur;
    hal_MtxTransformPoint(&inv, &steer, &local);
    local.x = DevKind(vars)->aimOffset[0] * vars->scale + local.x;
    local.y = DevKind(vars)->aimOffset[1] * vars->scale + local.y;
    local.z = DevKind(vars)->aimOffset[2] * vars->scale + local.z;
    hal_VecNormalizeTo(&dir, &local);
    hal_MtxSetRotX(&m, vars->pitch);
    hal_MtxRotateY(&m, vars->yaw);
    hal_MtxTransformPoint(&m, kForward, &cur);
    f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
    if (!(angle > 0.001f))
        return;
    if (!(vars->TrackingSpeed * dt >= angle))   // (also taken for NaN: test ah,1 / je)
        angle = vars->TrackingSpeed * dt;
    HalVec3 axis, target;
    hal_VecCross(&axis, &cur, &dir);
    hal_VecNormalize(&axis);
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, &axis, angle);
    hal_QuatRotateVector(&q, &cur, &target);
    axis.x = target.x;
    axis.y = 0.0f;
    axis.z = target.z;
    angle = Devastator_SignedAngleXZ(kForward, &axis);
    hal_MtxSetRotY(&m, -angle);
    hal_MtxTransformPoint(&m, &target, &axis);
    axis.x = 0.0f;
    // (the clamps copy the limit's bits and compare the stored, rounded angles)
    Rounded(vars->yaw) = angle;
    Rounded(vars->pitch) = Devastator_SignedAnglePitch(kForward, &axis);
    if (Rounded(vars->yaw) > DevKind(vars)->yawHi)
        vars->yaw = DevKind(vars)->yawHi;
    else if (!(Rounded(vars->yaw) >= DevKind(vars)->yawLo))   // (also taken for NaN)
        vars->yaw = DevKind(vars)->yawLo;
    if (Rounded(vars->pitch) > DevKind(vars)->pitchHi)
        vars->pitch = DevKind(vars)->pitchHi;
    else if (!(Rounded(vars->pitch) >= DevKind(vars)->pitchLo))   // (also taken for NaN)
        vars->pitch = DevKind(vars)->pitchLo;
}
RE_HOOK(0x004BEB1D, Devastator_UpdateMove);

// Rotates the forward and up vectors of the frame in `vars` by the quaternion q.
static inline void Dev_RotateFrame(DevVars* vars, HalQuat* q)
{
    HalVec3 r;
    hal_QuatRotateVector(q, &vars->body.frame.fwd, &r);
    vars->body.frame.fwd = r;
    hal_QuatRotateVector(q, &vars->body.frame.up, &r);
    vars->body.frame.up = r;
}

// 0x004BAE1B: tilt of the hull once sections are gone (numGone). The hull frame turns about the axis from point 1 to point 2
// (tiltAxis = p2 - p1); the two points are corners of the hull model (corner[], in the hull frame) picked by the bits of
// sectionsGone (bit 1 / bit 4 / bit 2) with one section gone, or by its value with two (3..12; 4, 7, 8 and 11 leave the points
// unset in the original, as does any value outside 3..12). The turn angle `tilt` is sin(pi * tiltPhase) * tiltAngle, with
// tiltPhase growing by dt * tiltRate:
//   1 gone: the phase is capped at 0.5, the frame turns by that angle (quaternion tiltFrom);
//   2 gone: the phase passes 0.5 and then either holds at 0.5 (breaksUp) or wraps by -2; tiltBlend from 0 to 1
//           slerps from the old turn (tiltFrom) to the new one (tiltTo);
//   3 and 4 gone: like 2 with the last axis and breaksUp set, the frame is orthonormalised afterwards.
__attribute__((noinline)) void __cdecl Devastator_UpdateState(DevVars* vars, f32 dt)
{
    HalMatrix m;
    HalVec3 p1, p2;
    HalQuat blended;
    Frame_ToMatrix(&m, &vars->body.frame, 1.0f);
    switch (vars->numGone) {
    case 0:
        return;
    case 1: {
        // p1 = start and p2 = end of the axis (corner points of the hull in the world)
#define DEV_PT(dst, i) hal_MtxTransformPoint(&m, &vars->corner[i], &(dst))
        u8 mask = vars->sectionsGone;
        vars->firstGone = mask;
        if (mask & 5) {
            if (mask & 1) { DEV_PT(p1, 1); DEV_PT(p2, 3); }
            else { DEV_PT(p2, 1); DEV_PT(p1, 3); }
        } else if (mask & 2) {
            DEV_PT(p2, 0); DEV_PT(p1, 2);
        } else {
            DEV_PT(p1, 0); DEV_PT(p2, 2);
        }
        Rounded(vars->tiltAxis.x) = p2.x - p1.x;
        Rounded(vars->tiltAxis.y) = p2.y - p1.y;
        Rounded(vars->tiltAxis.z) = p2.z - p1.z;
        Rounded(vars->tiltPhase) = dt * Rounded(vars->tiltRate) + Rounded(vars->tiltPhase);
        if (Rounded(vars->tiltPhase) > 0.5f)
            Rounded(vars->tiltPhase) = 0.5f;
        Rounded(vars->tilt) = (f32)(crt_sin((double)Rounded(vars->tiltPhase) * 3.1415927410125732) * Rounded(vars->tiltAngle));
        hal_QuatFromAxisAngle(&vars->tiltFrom, &vars->tiltAxis, Rounded(vars->tilt));
        Dev_RotateFrame(vars, &vars->tiltFrom);
        return;
    }
    case 2: {
        u8 mask = vars->sectionsGone;
        switch (mask) {
        case 3:  DEV_PT(p2, 0); DEV_PT(p1, 1); vars->breaksUp = 1; break;
        case 12: DEV_PT(p1, 0); DEV_PT(p2, 1); vars->breaksUp = 1; break;
        case 6:  DEV_PT(p1, 1); DEV_PT(p2, 2); vars->breaksUp = 1; break;
        case 9:  DEV_PT(p2, 1); DEV_PT(p1, 2); vars->breaksUp = 1; break;
        case 5:
            if ((vars->firstGone & 1) == 0) { DEV_PT(p2, 0); DEV_PT(p1, 2); }
            else { DEV_PT(p1, 0); DEV_PT(p2, 2); }
            break;
        case 10:
            if ((vars->firstGone & 2) == 0) { DEV_PT(p1, 1); DEV_PT(p2, 3); }
            else { DEV_PT(p2, 1); DEV_PT(p1, 3); }
            break;
        default:   // the points stay unset (stack garbage in the original); cannot happen: state 2 = exactly two mask bits
            p1 = (HalVec3){0, 0, 0};
            p2 = (HalVec3){0, 0, 0};
            break;
        }
#undef DEV_PT
        Rounded(vars->tiltAxis.x) = p2.x - p1.x;
        Rounded(vars->tiltAxis.y) = p2.y - p1.y;
        Rounded(vars->tiltAxis.z) = p2.z - p1.z;
        Rounded(vars->tiltPhase) = dt * Rounded(vars->tiltRate) + Rounded(vars->tiltPhase);
        if (Rounded(vars->tiltPhase) > 0.5f) {
            if (vars->breaksUp != 0)
                Rounded(vars->tiltPhase) = 0.5f;
            else
                Rounded(vars->tiltPhase) = Rounded(vars->tiltPhase) - 2.0f;
        }
        volatile f32 angle = (f32)(crt_sin((double)Rounded(vars->tiltPhase) * 3.1415927410125732) * Rounded(vars->tiltAngle));
        Rounded(vars->tilt) = angle;
        Rounded(vars->tiltBlend) = dt * Rounded(vars->tiltRate) + Rounded(vars->tiltBlend);
        if (Rounded(vars->tiltBlend) >= 1.0f) {
            hal_QuatFromAxisAngle(&vars->tiltFrom, &vars->tiltAxis, Rounded(vars->tilt));
            Dev_RotateFrame(vars, &vars->tiltFrom);
        } else {
            hal_QuatFromAxisAngle(&vars->tiltTo, &vars->tiltAxis, Rounded(vars->tilt));
            hal_QuatSlerp(&vars->tiltFrom, &vars->tiltTo, Rounded(vars->tiltBlend), &blended);
            Dev_RotateFrame(vars, &blended);
        }
        return;
    }
    case 3:
    case 4: {
        vars->breaksUp = 1;
        Rounded(vars->tiltPhase) = dt * Rounded(vars->tiltRate) + Rounded(vars->tiltPhase);
        if (Rounded(vars->tiltPhase) > 0.5f)
            Rounded(vars->tiltPhase) = 0.5f;
        volatile f32 angle = (f32)(crt_sin((double)Rounded(vars->tiltPhase) * 3.1415927410125732) * Rounded(vars->tiltAngle));
        Rounded(vars->tilt) = angle;
        Rounded(vars->tiltBlend) = dt * Rounded(vars->tiltRate) + Rounded(vars->tiltBlend);
        if (Rounded(vars->tiltBlend) >= 1.0f) {
            hal_QuatFromAxisAngle(&vars->tiltFrom, &vars->tiltAxis, Rounded(vars->tilt));
            Dev_RotateFrame(vars, &vars->tiltFrom);
        } else {
            hal_QuatFromAxisAngle(&vars->tiltTo, &vars->tiltAxis, Rounded(vars->tilt));
            hal_QuatSlerp(&vars->tiltFrom, &vars->tiltTo, Rounded(vars->tiltBlend), &blended);
            Dev_RotateFrame(vars, &blended);
        }
        Frame_Orthonormalize(&vars->body.frame);
        return;
    }
    default:
        return;
    }
}
RE_HOOK(0x004BAE1B, Devastator_UpdateState);

// Child object of the burning hull's smoke emitter (SpawnEffects_C): a tumbling chunk drawn at the particle (`data` of messages
// 1 and 4: ParticleChildMsg).
// 0x004BC353: handler of the debris chunk. Returns 1.
s32 __cdecl Devastator_DebrisHandler(GameObj* obj, s16 msg, void* data)
{
    DevDebrisVars* debris = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        const ParticleChildMsg* child = data;
        const ParticleEmitter* emitter = child->emitter;
        const Particle* particle = child->particle;
        debris->inst = Model_CreateInst("debris1");
        if (debris->inst == NULL)
            Assert_Fail("debris->inst != NULL", kDevFile, 0x5aa);
        debris->body.frame.pos.x = emitter->p.pos[0] + particle->pos[0];
        debris->body.frame.pos.y = emitter->p.pos[1] + particle->pos[1];
        debris->body.frame.pos.z = emitter->p.pos[2] + particle->pos[2];
        debris->body.frame.fwd.x = 0.0f;
        debris->body.frame.fwd.y = 0.0f;
        debris->body.frame.fwd.z = 1.0f;
        debris->body.frame.up.x = 0.0f;
        debris->body.frame.up.y = 1.0f;
        debris->body.frame.up.z = 0.0f;
        Rounded(debris->scale) = (f32)(emitter->p.sizeStart) / 256.0f * 0.2f;
        volatile f32 growth = (f32)(emitter->p.sizeEnd) / 256.0f * 0.2f - debris->scale;
        if (particle->life > 0.0f || particle->life < 0.0f)   // (zero and NaN take the else branch)
            debris->growth = growth / particle->life;
        else
            debris->growth = 0.0f;
        f32 len;
        do {
            debris->axis.x = Obj_RandSigned(64.0f);
            debris->axis.y = Obj_RandSigned(64.0f);
            debris->axis.z = Obj_RandSigned(64.0f);
            len = hal_VecLength(&debris->axis);
        } while (!(len > 0.0f || len < 0.0f));
        hal_VecNormalize(&debris->axis);
        debris->spin = Obj_RandSigned(0.35555556f);
        break;
    }
    case MSG_DESTROY:
        Model_FreeInst(debris->inst);
        break;
    case MSG_DRAW: {
        const ParticleChildMsg* child = data;
        const ParticleEmitter* emitter = child->emitter;
        const Particle* particle = child->particle;
        f32 age = child->age;
        debris->body.frame.pos.x = emitter->p.pos[0] + particle->pos[0];
        debris->body.frame.pos.y = emitter->p.pos[1] + particle->pos[1];
        debris->body.frame.pos.z = emitter->p.pos[2] + particle->pos[2];
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &debris->axis, debris->spin * age);
        hal_QuatRotateVector(&q, &debris->body.frame.fwd, &debris->body.frame.fwd);
        hal_QuatRotateVector(&q, &debris->body.frame.up, &debris->body.frame.up);
        f32 scale = debris->growth * age + debris->scale;
        if (scale > 0.0f || scale < 0.0f) {   // (zero and NaN draw nothing)
            Frame_ToMatrix(&debris->inst->nodes[0].local, &debris->body.frame, scale);
            Model_Draw(child->draw->view, debris->inst, &debris->body.frame, 1.0f);
        }
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004BC353, Devastator_DebrisHandler);

void __cdecl Model_SetDrawFlags(ModelInst* inst, void* objList, u32 set, u32 clear);   // src/main/object.c

// 0x004BF9F8: a whirling vortex of water spray under a section of the hull (SplitDebris creates four of them). The frame starts
// as a copy of the creation data, the velocity is the hull's.
// The messages: 3 sticks the vortex to the locator "0N" of the hull and grows / fades it, 5 is the hit that blows it up,
// 9 with NOTE_FADE makes it fade.
s32 __cdecl Devastator_VortexHandler(GameObj* obj, s16 msg, void* data)
{
    DevVortexVars* vortex = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        const DevVortexInit* init = data;
        vortex = gsys_malloc(sizeof(DevVortexVars), 0);
        obj->data = vortex;
        if (obj->data == NULL)
            Assert_Fail("obj->data != NULL", kDevFile, 0xb61);
        obj->flags |= OBJF_NO_TARGET;
        vortex->inst = Model_CreateInst("vortex");
        if (vortex->inst == NULL)
            Assert_Fail("vortex->inst != NULL", kDevFile, 0xb66);
        Model_SetDrawFlags(vortex->inst, NULL, HALOBJ_NOFOG, 0);
        memcpy(&vortex->body, &init->frame, sizeof vortex->body);
        vortex->body.vel.z = 0.0f;
        vortex->body.vel.y = 0.0f;
        vortex->body.vel.x = 0.0f;
        volatile f32 modelScale = vortex->inst->def->radius;
        Rounded(vortex->modelScale) = modelScale * init->scale[0];
        Rounded(vortex->scale.x) = modelScale * init->scale[0];
        Rounded(vortex->scale.y) = modelScale * init->scale[1];
        Rounded(vortex->scale.z) = modelScale * init->scale[2];
        Frame_ToMatrixScaled(&vortex->inst->nodes[0].local, &vortex->body.frame, &vortex->scale);
        obj->frame = &vortex->body.frame;
        obj->inst = vortex->inst;
        vortex->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        vortex->groupNode = List_Insert(g_ObjListIds[OBJLIST_ENEMY_BUILDING], obj);
        Rounded(vortex->radius) = vortex->inst->def->sphereScale * modelScale * init->scale[1] * 100.0f;
        vortex->fading = 0;
        vortex->hull = init->owner;
        vortex->hullInst = init->ownerInst;
        vortex->locator = init->locator;
        vortex->spin = 0.0f;
        vortex->soundOn = 1;
        sndAddEmitterEx(&vortex->sound, &vortex->body.frame.pos, &vortex->body.vel, 10.0f, 0.6f, 0xf, 0x66, 1, 0x78, 0x28);
        f32 dims[3];
        dims[0] = 0.9f * Rounded(vortex->modelScale);
        dims[1] = 0.6f * Rounded(vortex->modelScale);
        dims[2] = 0.9f * Rounded(vortex->modelScale);
        vortex->spray = Sfx_AttachWaterSpray(obj->id, dims);
        break;
    }
    case MSG_DESTROY:
        if (vortex->soundOn == 1)
            sndRemoveEmitter(&vortex->sound);
        Model_FreeInst(vortex->inst);
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        char name[3];
        name[0] = '0';
        name[1] = (char)(vortex->locator + 0x31);
        name[2] = 0;
        ModelInst* ownerInst = g_InFrontend ? vortex->hullInst : (ModelInst*)Obj_Get(vortex->hull)->inst;
        Model_GetLocator(ownerInst, name, 0, &vortex->body.frame, NULL, 0);
        Rounded(vortex->body.frame.up.x) = -Rounded(vortex->body.frame.up.x);
        Rounded(vortex->body.frame.up.y) = -Rounded(vortex->body.frame.up.y);
        Rounded(vortex->body.frame.up.z) = -Rounded(vortex->body.frame.up.z);
        if (!g_InFrontend) {
            const ObjBody* ownerFrame = (const ObjBody*)Obj_GetFrame(vortex->hull);
            vortex->body.vel.x = ownerFrame->vel.x;
            vortex->body.vel.y = ownerFrame->vel.y;
            vortex->body.vel.z = ownerFrame->vel.z;
        } else {
            vortex->body.vel.x = 0.0f;
            vortex->body.vel.y = 0.0f;
            vortex->body.vel.z = 0.0f;
        }
        Rounded(vortex->spin) = (f32)crt_fmod((double)Rounded(vortex->spin) + 2.0 * Frame_Steps(dt), 360.0);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, &vortex->body.frame.up, Rounded(vortex->spin));
        hal_QuatRotateVector(&q, &vortex->body.frame.fwd, &vortex->body.frame.fwd);
        if (vortex->fading == 0) {
            volatile f32 ground = World_GetHeight(Rounded(vortex->body.frame.pos.x), Rounded(vortex->body.frame.pos.z), g_HeightCache, NULL);
            Rounded(vortex->scale.y) = (ground - Rounded(vortex->body.frame.pos.y) + 0.7f) / Rounded(vortex->modelScale);
            if (g_InFrontend) {
                double was = (double)Rounded(vortex->scale.y);
                Rounded(vortex->scale.y) = (f32)((crt_sin((double)(g_MissionTime * 3.0f)) * 0.30000001192092896 + 2.5) * was);
            }
            if (!(Rounded(vortex->scale.y) > 0.0f))
                Rounded(vortex->scale.y) = 0.001f;
        } else {
            if (vortex->spray != NODE_NIL) {
                Obj_Delete(vortex->spray);
                vortex->spray = NODE_NIL;
            }
            Rounded(vortex->scale.y) = Rounded(vortex->scale.y) - 3.0f * dt;
            if (!(Rounded(vortex->scale.y) > 0.0f)) {
                if (!g_InFrontend) {
                    ActorNote note;
                    note.child.id = obj->id;
                    note.child.what = DEVCHILD_VORTEX;
                    note.kind = NOTE_CHILD_GONE;
                    msg_SendToList(vortex->hull, MSG_NOTE, &note);
                }
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Rounded(vortex->radius) = vortex->inst->def->sphereScale * Rounded(vortex->scale.y);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        ModelInst* inst = vortex->inst;
        Frame_ToMatrixScaled(&inst->nodes[0].local, &vortex->body.frame, &vortex->scale);
        if (g_InFrontend) {   // (no drawing: the model is only linked into the view's draw list)
            ModelNode* node = &inst->nodes[0];
            node->drawNext = args->view->root;
            if (node->drawNext != NULL)
                ((ModelNode*)node->drawNext)->drawPrev = node;
            node->drawPrev = NULL;
            args->view->root = (HalNode*)node;
        } else {
            Model_Draw(args->view, inst, &vortex->body.frame, 100.0f);
        }
        if (vortex->soundOn != 0)
            snd3d_SetEmitter(&vortex->sound, &vortex->body.frame.pos, &vortex->body.vel, 0x78);
        break;
    }
    case MSG_HIT: {   // the vortex is shot down
        ObjHitMsg* hit = data;
        if (hit->pos != NULL)
            Fireball_Spawn((HalVec3*)hit->pos, 0.4f);
        sndAddEmitter(NULL, &vortex->body.frame.pos, &vortex->body.vel, 20.0f, 0.4f, 0, 0x2a, 0x78, 0x50);
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_NOTE:
        if (((ActorNote*)data)->kind == NOTE_FADE)
            vortex->fading = 1;
        break;
    }
    return 1;
}
RE_HOOK(0x004BF9F8, Devastator_VortexHandler);

// Shield generator on the hull, created by UpdateGroundTargets. The frame starts as a copy of the creation data (DevShieldGenInit,
// also the user pointer of its AI) and then follows the hull through onHull; the velocity is the hull's.
// 0x004BF142: handler. Returns 1.
s32 __cdecl Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{
    WDEV_SHLD_GEN_OBJECT_VARS* wgen = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        const DevShieldGenInit* init = data;
        if ((obj->flags & OBJF_SMALL_MEM) != 0)
            Assert_Fail("sizeof(WDEV_SHLD_GEN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kDevFile, 0xa77);
        wgen->inst = Model_CreateInst("shldgen");
        if (wgen->inst == NULL)
            Assert_Fail("wgen->inst != NULL", kDevFile, 0xa7a);
        memcpy(&wgen->body, &init->frame, sizeof wgen->body);
        wgen->body.vel.z = 0.0f;
        wgen->body.vel.y = 0.0f;
        wgen->body.vel.x = 0.0f;
        volatile f32 invScale = 1.0f / wgen->inst->def->radius;
        Rounded(wgen->scale) = invScale * init->scale;
        Frame_ToMatrix(&wgen->inst->nodes[0].local, &wgen->body.frame, wgen->scale);
        obj->frame = &wgen->body.frame;
        obj->inst = wgen->inst;
        wgen->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        wgen->groupNode = List_Insert(g_ObjListIds[OBJLIST_ENEMY_BUILDING], obj);
        Rounded(wgen->radius) = wgen->inst->def->sphereScale * wgen->scale;
        AiSys_Create(&wgen->ai, 0, obj, (void*)Devastator_OnTurretAiReset, (u8*)init);
        wgen->hull = init->owner;
        ObjFrame* hull = Obj_GetFrame(init->owner);
        HalMatrix hullM, inv;
        f32 rel[9];
        Frame_ToMatrix(&hullM, hull, 1.0f);
        hullM.t.z = 0.0f;
        hullM.t.y = 0.0f;
        hullM.t.x = 0.0f;
        hal_MtxInverse(&inv, &hullM);
        HalVec3 d;
        volatile f32 dx = wgen->body.frame.pos.x - hull->pos.x;
        volatile f32 dy = wgen->body.frame.pos.y - hull->pos.y;
        volatile f32 dz = wgen->body.frame.pos.z - hull->pos.z;
        d.x = dx; d.y = dy; d.z = dz;
        hal_MtxTransformPoint(&inv, &d, (HalVec3*)(rel + 0));
        hal_MtxTransformPoint(&inv, &wgen->body.frame.fwd, (HalVec3*)(rel + 3));
        hal_MtxTransformPoint(&inv, &wgen->body.frame.up, (HalVec3*)(rel + 6));
        Frame_ToMatrix(&wgen->onHull, (ObjFrame*)rel, 1.0f);
        wgen->soundOn = 1;
        sndAddEmitterEx(&wgen->sound, &wgen->body.frame.pos, &wgen->body.vel, 18.0f, 0.6f, 7, 0x66, 1, 0x7d, 0x50);
        break;
    }
    case MSG_DESTROY:
        if (wgen->soundOn == 1)
            sndRemoveEmitter(&wgen->sound);
        AiSys_Destroy(&wgen->ai);
        Model_FreeInst(wgen->inst);
        break;
    case MSG_UPDATE: {
        const ObjBody* hull = (const ObjBody*)Obj_GetFrame(wgen->hull);
        HalMatrix hullM, world;
        Frame_ToMatrix(&hullM, (ObjFrame*)&hull->frame, 1.0f);
        hal_MtxMul(&hullM, &wgen->onHull, &world);
        Frame_FromMatrix(&wgen->body.frame, &world);
        wgen->body.vel.x = hull->vel.x;
        wgen->body.vel.y = hull->vel.y;
        wgen->body.vel.z = hull->vel.z;
        if ((s16)wgen->destroyed != 1) {   // intact (or any other state): the AI record is deleted if it owns the object
            Ai_DeleteIfOwned(wgen->ai);
            break;
        }
        // destroyed: a burst of debris, two flashes and a fireball, then the object is gone
        s32 pieces = crt_rand() % 3 + 7;
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, wgen->radius / 3.0f, 0x3c, 0, 0);
            p.x = p.x + wgen->body.frame.pos.x;
            p.y = p.y + wgen->body.frame.pos.y;
            p.z = p.z + wgen->body.frame.pos.z;
            Sfx_RandomRange(&v.x, 1.5f, 3.0f);
            f32 scale = (f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0) + 0.20000000298023224);
            f32 life = (f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 64.0) + 1.5);
            f32 spin = (f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 12.800000190734863) + 12.0);
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
            Sfx_SpawnSmokePuff(&p, 0.1f, 2.0f);
        }
        Sfx_SpawnExplosionFlash(2, &wgen->body.frame.pos, NULL, NULL, wgen->scale * 25.0f, wgen->scale * 30.0f, 1.0f, 1.0f);
        Sfx_SpawnExplosionFlash(3, &wgen->body.frame.pos, NULL, NULL, wgen->scale * 22.0f, wgen->scale * 34.0f, 1.0f, 0.8f);
        Explosion_Spawn(&wgen->body.frame.pos, wgen->radius * 4.0f);
        sndAddEmitter(NULL, &wgen->body.frame.pos, &wgen->body.vel, 24.0f, 0.7f, 0, 0x22, 0x7f, 0x50);
        Obj_Delete(obj->id);
        return 1;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        ModelInst* inst = wgen->inst;
        Frame_ToMatrix(&inst->nodes[0].local, &wgen->body.frame, wgen->scale);
        Model_Draw(args->view, inst, &wgen->body.frame, wgen->radius);
        if (wgen->soundOn != 0)
            snd3d_SetEmitter(&wgen->sound, &wgen->body.frame.pos, &wgen->body.vel, 0x7d);
        break;
    }
    case MSG_HIT: {   // data = ObjHitMsg
        ObjHitMsg* hit = data;
        if (!(hit->type == SHOT_NONE && Ai_GetHealth(wgen->ai) < 0)) {
            Sfx_SpawnImpactByType((u8*)hit);
            sndAddEmitter(NULL, &wgen->body.frame.pos, &wgen->body.vel, 20.0f, 0.4f, 0, 0x2a, 0x78, 0x3c);
            if (!(Ai_SubHealth(wgen->ai, hit->damage) > 0)) {
                wgen->destroyed = 1;
                Node_Remove(wgen->objNode, obj);
                Node_Remove(wgen->groupNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                Obj_SetFlag10(obj);
                ActorNote note;
                note.child.id = obj->id;
                note.child.what = DEVCHILD_GENERATOR;
                note.kind = NOTE_CHILD_GONE;
                msg_SendToList(wgen->hull, MSG_NOTE, &note);
                if (wgen->soundOn == 1)
                    sndRemoveEmitter(&wgen->sound);
                wgen->soundOn = 0;
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004BF142, Devastator_ShieldGenHandler);

// ---- round 12: SplitDebris, UpdateGroundTargets ---------------------------------------------------------------------------
// Both build creation blocks on the stack for Obj_Create. Parts of those blocks are never written by the original (stack
// garbage that the created handler overwrites or never reads); our C leaves the same parts unset. The differential test
// compares only the written bytes (stub kind 'X', see tests/missions/stub.h).
s32 __cdecl Shield_FxHandler(GameObj* obj, s16 msg, void* data);   // Shield.c (the shield glow that follows a hull part)
s32 __cdecl Devastator_TurretHandler(GameObj* obj, s16 msg, void* data);
RE_FUNC(0x0047244E, u8, __cdecl, Dev_LocatorIterFirst, (ModelInst* inst, void* iter));
RE_FUNC(0x004724C7, u8, __cdecl, Dev_LocatorIterNext, (void* iter));
RE_FUNC(0x0059E470, int, __cdecl, Dev_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0048C8DB, u16, __cdecl, Dev_TexAnim_Add, (const char* name, u8 a, u8 b, f32 speed, s16 c));
// SfxObj_Detach with the parameter types used here; returns the id of the new object.
RE_FUNC(0x004876B9, u16, __cdecl, Dev_Detach, (void* params, GameObj* obj, const char* node));

// Creation data of the shield glow Shield_FxHandler (0x44 bytes): the vortex frame, then the size, the owner and the node name.
typedef struct DevShieldFxInit DevShieldFxInit;
struct DevShieldFxInit {
    ObjFrame frame;       // +0x00 copy of the vortex frame (y raised by 0.08 * size y)
    HalVec3 vel;          // +0x24 copied from the unset velocity of the vortex block
    f32 size[3];          // +0x30 the hull actor's scale times 100
    u16 owner;            // +0x3c
    u16 unset3e;          // +0x3e never written
    const char* name;     // +0x40 "wshldN" (a stack buffer of the caller)
};
RE_LAYOUT32(DevShieldFxInit, 0x44);

// 0x004B8B6C: sets up the four sections of the hull. For each of the vortex locators "01".."04" of the hull model (the frontend
// model arg2 when g_InFrontend is set) a water vortex is created (frame of the locator with the up vector turned over) and
// sent an update of 1/30 s. In the frontend that is all. In the game its id is kept in VortexIDs[i], an attachment is created that
// follows the hull (section[i]), the locator point is stored in the hull's frame (corner[i], through the inverse of the hull
// matrix without translation) and a shield glow "wshld<i+1>" is created at the locator (shieldGlow[i]); oldVortex[i] and piece[i]
// are cleared to 0xffff. The asserts on the created ids only log; the following code runs with 0xffff anyway.
__attribute__((noinline)) void __cdecl Devastator_SplitDebris(DevVars* wdev, void* arg2)
{
    f32 dt = 0.033333335f;   // 0x3d088889: the update message data
    DevVortexInit vortex;
    char name[16];
    if (!g_InFrontend) {
        Rounded(vortex.scale[0]) = wdev->actor->scale.x * 100.0f;
        Rounded(vortex.scale[1]) = wdev->actor->scale.x * 100.0f;
        Rounded(vortex.scale[2]) = wdev->actor->scale.x * 100.0f;
        vortex.owner = wdev->ai->MyID;
    } else {
        vortex.scale[0] = 5.0f;
        vortex.scale[1] = 5.0f;
        vortex.scale[2] = 5.0f;
        vortex.owner = NODE_NIL;
        vortex.ownerInst = (ModelInst*)arg2;
    }
    for (s32 i = 0; i < 4; i++) {
        name[0] = '0';
        name[1] = (char)(i + 0x31);
        name[2] = 0;
        ModelInst* inst = g_InFrontend ? (ModelInst*)arg2 : wdev->inst;
        Model_GetLocator(inst, name, 0, &vortex.frame, NULL, 0);
        vortex.frame.up.x = -vortex.frame.up.x;
        vortex.frame.up.y = -vortex.frame.up.y;
        vortex.frame.up.z = -vortex.frame.up.z;
        vortex.locator = (s16)i;
        if (!g_InFrontend) {
            wdev->VortexIDs[i] = Obj_Create((void*)Devastator_VortexHandler, &vortex, OBJF_NO_MEM,
                                                          Obj_Get(wdev->ai->MyID)->priority + 1);
            if (wdev->VortexIDs[i] == NODE_NIL)
                Assert_Fail("wdev->VortexIDs[i] != NODE_NIL", kDevFile, 0x3c5);
            msg_SendToList(wdev->VortexIDs[i], MSG_UPDATE, &dt);
            wdev->oldVortex[i] = NODE_NIL;
        } else {
            u16 tmp = Obj_Create((void*)Devastator_VortexHandler, &vortex, OBJF_NO_MEM, 0x56);
            if (tmp == NODE_NIL)
                Assert_Fail("tmp != NODE_NIL", kDevFile, 0x3cd);
            msg_SendToList(tmp, MSG_UPDATE, &dt);
        }
        if (!g_InFrontend) {
            Rounded(vortex.frame.pos.y) = vortex.frame.pos.y - 0.25f * Rounded(vortex.scale[1]);
            wdev->section[i] = Attach_CreateRelative(wdev->ai->MyID, &vortex.frame);
            HalMatrix hullM, inv;
            Frame_ToMatrix(&hullM, &wdev->body.frame, 1.0f);
            hullM.t.z = 0.0f;   // (the translation row is cleared: a pure rotation)
            hullM.t.y = 0.0f;
            hullM.t.x = 0.0f;
            hal_MtxInverse(&inv, &hullM);
            HalVec3 d;
            d.x = vortex.frame.pos.x - wdev->body.frame.pos.x;
            d.y = Rounded(vortex.frame.pos.y) - wdev->body.frame.pos.y;
            d.z = vortex.frame.pos.z - wdev->body.frame.pos.z;
            hal_MtxTransformPoint(&inv, &d, &wdev->corner[i]);
            DevShieldFxInit fx;
            Rounded(fx.size[0]) = wdev->actor->scale.x * 100.0f;
            Rounded(fx.size[1]) = wdev->actor->scale.y * 100.0f;
            Rounded(fx.size[2]) = wdev->actor->scale.z * 100.0f;
            fx.owner = wdev->ai->MyID;
            fx.name = name;
            Dev_sprintf(name, "wshld%d", i + 1);
            memcpy(&fx, &vortex, 0x30);   // (12 dwords, the unset velocity included)
            fx.frame.pos.y = 0.08f * Rounded(fx.size[1]) + fx.frame.pos.y;
            wdev->shieldGlow[i] = Obj_Create((void*)Shield_FxHandler, &fx, OBJF_NO_MEM,
                                                          Obj_Get(wdev->ai->MyID)->priority + 1);
            msg_SendToList(wdev->shieldGlow[i], MSG_UPDATE, &dt);
            wdev->piece[i] = NODE_NIL;
        }
    }
}
RE_HOOK(0x004B8B6C, Devastator_SplitDebris);

// 0x004BA75E: creates the turrets and the shield generator on the hull from its locators. The five actor records named in the actor's
// turretNames must all exist (Actor_Find), otherwise nothing is made. Every locator group whose name
// starts "spt", "btm", "sdh", "tpt" or "btg" gets a turret (kind 3, 4, 2, 0, 1) that is sent an update of 1/30 s and
// remembered in turrets[NumChildren++] (the assert on the count of 0x20 only logs); then the "shld" locator gets the shield
// generator (its id in `GeneratorID`, asserted). Original oddities: the result of Model_GetLocator is ignored, and a failed Obj_Create is
// skipped for the turrets but only asserted for the generator.
__attribute__((noinline)) void __cdecl Devastator_UpdateGroundTargets(DevVars* wdev)
{
    f32 dt = 0.033333335f;
    DevTurretInit turret;
    DevActor* a = wdev->actor;
    turret.scale = a->scale.x;
    void* found[5];
    found[0] = Actor_Find((const char*)((const u8*)a + a->turretNames[0]));
    found[1] = Actor_Find((const char*)((const u8*)a + a->turretNames[1]));
    found[2] = Actor_Find((const char*)((const u8*)a + a->turretNames[2]));
    found[3] = Actor_Find((const char*)((const u8*)a + a->turretNames[3]));
    found[4] = Actor_Find((const char*)((const u8*)a + a->turretNames[4]));
    turret.owner = wdev->ai->MyID;
    for (s32 i = 0; i < 5; i++) {
        if (found[i] == NULL)
            return;
    }
    wdev->NumChildren = 0;
    struct { char name[6]; u16 count; void* next; } iter;
    for (u8 more = Dev_LocatorIterFirst(wdev->inst, &iter); more; more = Dev_LocatorIterNext(&iter)) {
        Model_GetLocator(wdev->inst, (char*)&iter, 0, &turret.frame, NULL, 0);
        u16 id;
        s32 slot;
        if (iter.name[0] == 's' && iter.name[1] == 'p' && iter.name[2] == 't') { turret.kind = DEVTURRET_SPT; slot = 4; }
        else if (iter.name[0] == 'b' && iter.name[1] == 't' && iter.name[2] == 'm') { turret.kind = DEVTURRET_BTM; slot = 3; }
        else if (iter.name[0] == 's' && iter.name[1] == 'd' && iter.name[2] == 'h') { turret.kind = DEVTURRET_SDH; slot = 1; }
        else if (iter.name[0] == 't' && iter.name[1] == 'p' && iter.name[2] == 't') { turret.kind = DEVTURRET_TPT; slot = 0; }
        else if (iter.name[0] == 'b' && iter.name[1] == 't' && iter.name[2] == 'g') { turret.kind = DEVTURRET_BTG; slot = 2; }
        else
            continue;
        turret.actor = found[slot];
        id = Obj_Create((void*)Devastator_TurretHandler, &turret, OBJF_EXT_MEM, Obj_Get(wdev->ai->MyID)->priority + 1);
        if (id != NODE_NIL) {
            msg_SendToList(id, MSG_UPDATE, &dt);
            wdev->turrets[wdev->NumChildren] = id;
            wdev->NumChildren = wdev->NumChildren + 1;
            if (wdev->NumChildren >= MAX_CHILD_OBJECTS)
                Assert_Fail("wdev->NumChildren < MAX_CHILD_OBJECTS", kDevFile, 0x371);
        }
    }
    DevShieldGenInit gen;
    gen.health = a->genHealth;
    memcpy(gen.unused, &a->genDestroyed, sizeof gen.unused);
    gen.scale = a->scale.x;
    gen.owner = wdev->ai->MyID;
    Model_GetLocator(wdev->inst, "shld", 0, &gen.frame, NULL, 0);
    wdev->GeneratorID = Obj_Create((void*)Devastator_ShieldGenHandler, &gen, OBJF_EXT_MEM,
                                          Obj_Get(wdev->ai->MyID)->priority + 1);
    if (wdev->GeneratorID == NODE_NIL)
        Assert_Fail("wdev->GeneratorID != NODE_NIL", kDevFile, 0x37b);
    msg_SendToList(wdev->GeneratorID, MSG_UPDATE, &dt);
}
RE_HOOK(0x004BA75E, Devastator_UpdateGroundTargets);


// ---- round 12: Devastator_Handler -------------------------------------------------------------------------------------
// 0x004B8FA2: message handler of the World Devastator's hull (actor type 0x37, model "wrld_dvstr").
// DEV_NEW becomes DEV_FLYING (path, sections, vortices) with the first update; the wreck is DEV_FALLING, then DEV_LANDED
// (tilting), and in DEV_DONE it explodes and deletes itself. The sections (sectionHealth) are the "f_N" nodes that can be shot
// off once the generator is destroyed. A vortex is told of the break up with NOTE_FADE; the turret, shield generator and vortex
// objects report their death with a NOTE_CHILD_GONE (child.what: 0 turret, 1 shield generator, 2 vortex).
// The asserts only log. A hit without a position does nothing but still deletes the shot.
s32 __cdecl Devastator_Handler(GameObj* obj, s16 msg, void* data)
{
    DevVars* wdev = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        DevActor* a = data;
        obj->data = gsys_malloc(sizeof(DevVars), 0);
        wdev = obj->data;
        if (obj->data == NULL)
            Assert_Fail("obj->data", kDevFile, 0x6ae);
        obj->flags |= OBJF_NO_TARGET;
        wdev->actor = a;
        wdev->inst = Model_CreateInst("wrld_dvstr");
        if (wdev->inst == NULL)
            Assert_Fail("wdev->inst != NULL", kDevFile, 0x6b7);
        if (g_DevastatorLevelState == 0) {
            g_DevastatorLevelState = 1;
            Dev_TexAnim_Add("vacuum", 0x80, 0x10, 10.0f, 1);
            Dev_TexAnim_Add("vacuum", 0x90, 0x10, 25.0f, 1);
            Dev_TexAnim_Add("vacuum", 0xa0, 0x10, 25.0f, 1);
            Dev_TexAnim_Add("vacuum", 0xb0, 0x10, 25.0f, 1);
        }
        wdev->body.frame.pos.x = a->hdr.pos.x;
        wdev->body.frame.pos.y = a->hdr.pos.y;
        wdev->body.frame.pos.z = a->hdr.pos.z;
        Frame_SetRotation(&wdev->body.frame, a->hdr.euler.x, a->hdr.euler.y, a->hdr.euler.z);
        wdev->body.vel.z = 0.0f;
        wdev->body.vel.y = 0.0f;
        wdev->body.vel.x = 0.0f;
        volatile f32 inv = 1.0f / wdev->inst->def->radius;
        wdev->scale = inv * a->scale.x;
        HalMatrix* mtx = &wdev->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->scale.x, inv * a->scale.y, inv * a->scale.z);
        hal_MtxRotateX(mtx, a->hdr.euler.x);
        hal_MtxRotateY(mtx, a->hdr.euler.y);
        hal_MtxRotateZ(mtx, a->hdr.euler.z);
        hal_MtxAddTranslation(mtx, wdev->body.frame.pos.x, wdev->body.frame.pos.y, wdev->body.frame.pos.z);
        obj->frame = &wdev->body.frame;
        obj->inst = wdev->inst;
        wdev->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        wdev->sideNode = List_Insert(g_ObjListIds[OBJLIST_RADAR_SHUTTLE(a->side)], obj);
        wdev->groupNode = List_Insert(g_ObjListIds[OBJLIST_ENEMY_AIR], obj);
        if (a->inRadarList != 0)
            wdev->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(a->side)], obj);
        else
            wdev->radarNode = NODE_NIL;
        wdev->radius = wdev->inst->def->sphereScale * wdev->scale;
        wdev->farTicks = 0;
        AiSys_Create(&wdev->ai, 0, obj, (void*)Devastator_OnAiReset_A, NULL);
        Devastator_UpdateGroundTargets(wdev);
        Devastator_SplitDebris(wdev, NULL);
        const char* pathName = (const char*)a + a->pathName;
        if (pathName[0] != '-') {
            u8* Spline = Actor_Find(pathName);
            if (Spline == NULL)
                Assert_Fail("Spline != NULL", kDevFile, 0x6f0);
            AiMove_StartPathA(wdev->ai, Spline, a->moveSpeed, a->pathStart, a->pathLiftDist, a->pathLiftRoll, 0);
            AiMove_SetVar40(wdev->ai, a->path_a0);
            AiMove_SetFlags(wdev->ai, MOVEF_GROUND, 0);
        }
        wdev->engineSoundOn = 1;
        sndAddEmitterEx(&wdev->engineSound, &wdev->body.frame.pos, &wdev->body.vel, 34.0f, 0.8f, 7, 0x38, 1, 0x7f, 0x50);
        wdev->vacuumSoundOn = 1;
        sndAddEmitterEx(&wdev->vacuumSound, &wdev->body.frame.pos, &wdev->body.vel, 14.0f, 0.6f, 7, 0x14, 1, 0x78, 0x28);
        Sfx_AttachCraftGlows(&wdev->glows, wdev->inst);
        break;
    }
    case MSG_DESTROY: {
        for (s32 i = 0; i < wdev->NumChildren; i++) {
            if (wdev->turrets[i] != NODE_NIL)
                Obj_Delete(wdev->turrets[i]);
        }
        for (s32 i = 0; i < 4; i++) {
            if (wdev->shieldGlow[i] != NODE_NIL)
                Obj_Delete(wdev->shieldGlow[i]);
            if (wdev->VortexIDs[i] != NODE_NIL)
                Obj_Delete(wdev->VortexIDs[i]);
        }
        if (wdev->GeneratorID != NODE_NIL)
            Obj_Delete(wdev->GeneratorID);
        if (wdev->engineSoundOn == 1)
            sndRemoveEmitter(&wdev->engineSound);
        if (wdev->vacuumSoundOn == 1)
            sndRemoveEmitter(&wdev->vacuumSound);
        Ai_OnDestroyed(wdev->ai, Ai_GetHealth(wdev->ai) <= 0, wdev->actor, 0, &wdev->actor->destroyed.counter);
        AiSys_Destroy(&wdev->ai);
        Sfx_FreeGlows(&wdev->glows);
        Model_FreeInst(wdev->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        DevActor* a = wdev->actor;
        switch ((s32)wdev->state) {
        case DEV_NEW:
            wdev->state = DEV_FLYING;
            // fall through
        case DEV_FLYING:
            L3d_CheckZone(&wdev->body, dt, a->zones);
            AiMove_Update(wdev->ai, dt);
            if (wdev->ai->moveMode == AIMOVE_NONE)
                Frame_SetRotation(&wdev->body.frame, a->hdr.euler.x, a->hdr.euler.y, a->hdr.euler.z);
            wdev->flown = wdev->body;
            Devastator_UpdateState(wdev, dt);
            Devastator_UpdateSpin(wdev, dt);
            Frame_ToMatrix(&wdev->inst->nodes[0].local, &wdev->body.frame, wdev->scale);
            Devastator_SpawnEffects_C(wdev);
            Devastator_UpdateVacuumPull(wdev);   // (the original also pushes dt, which the callee ignores)
            if (wdev->breaksUp != 0) {
                // the hull breaks apart: the vortices are told, the state goes to 2
                ActorNote note;
                note.kind = NOTE_FADE;
                note.child.id = obj->id;
                note.child.what = 0;
                for (s32 i = 0; i < 4; i++) {
                    if (wdev->VortexIDs[i] != NODE_NIL) {
                        msg_SendToList(wdev->VortexIDs[i], MSG_NOTE, &note);
                        wdev->VortexIDs[i] = NODE_NIL;
                    }
                }
                wdev->state = DEV_FALLING;
                if (wdev->vacuumSoundOn == 1) {
                    wdev->vacuumSoundOn = 0;
                    sndRemoveEmitter(&wdev->vacuumSound);
                }
                Actor_ApplyEvent(&a->destroyed);
                Node_Remove(wdev->sideNode, obj);
                wdev->sideNode = NODE_NIL;
                Obj_SetFlag10(obj);
                Ai_CountMode1(obj);
            }
            break;
        case DEV_FALLING:
            L3d_CheckZone(&wdev->body, dt, a->zones);
            Devastator_UpdateDebrisFall(wdev, dt);
            Devastator_UpdateState(wdev, dt);
            Frame_ToMatrix(&wdev->inst->nodes[0].local, &wdev->body.frame, wdev->scale);
            break;
        case DEV_LANDED: {
            Devastator_UpdateTilt(wdev, dt);
            f32 scale[3];
            scale[0] = wdev->scale;
            scale[2] = scale[0];
            scale[1] = wdev->scaleY;
            Frame_ToMatrixScaled(&wdev->inst->nodes[0].local, &wdev->body.frame, (HalVec3*)scale);
            break;
        }
        case DEV_DONE:
            Explosion_Spawn(&wdev->body.frame.pos, wdev->radius * 3.0f);
            Devastator_PlaySfx_23(&wdev->body.frame.pos);
            Obj_Delete(obj->id);
            return 1;
        default:
            break;
        }
        if (a->removeWhenFar == 0 || L3d_IsNearViewer(&wdev->body.frame.pos) != 0) {
            wdev->farTicks = 0;
        } else {
            wdev->farTicks = wdev->farTicks + g_FrameTicks;
            if (wdev->farTicks > 0x14) {   // out of sight for 21 updates: the hull is removed
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (wdev->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&wdev->glows, wdev->inst, *(f32*)data);
        Ai_DeleteIfOwned(wdev->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        ModelInst* inst = wdev->inst;
        if (Model_Draw(args->view, inst, &wdev->body.frame, wdev->radius) != 0 && wdev->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&wdev->glows, inst, (u8*)data);
        if (wdev->engineSoundOn != 0) {
            HalVec3 center;
            Object_GetCenter(inst, &center);
            snd3d_SetEmitter(&wdev->engineSound, &center, &wdev->body.vel, 0x7f);
        }
        if (wdev->vacuumSoundOn != 0) {
            ObjFrame vent;
            Model_GetLocator(inst, "vacu0", 0, &vent, NULL, 0);
            snd3d_SetEmitter(&wdev->vacuumSound, (HalVec3*)&vent, &wdev->body.vel, 0x78);
        }
        for (s32 i = 0; i < 4; i++) {
            if (wdev->piece[i] != NODE_NIL)
                msg_SendToList(wdev->piece[i], MSG_DRAW_CHILD, data);
        }
        break;
    }
    case MSG_HIT: {   // data = ObjHitMsg: sourceId is the shot, pos a WorldHit whose part names the node
        ObjHitMsg* hit = data;
        if (hit->pos != NULL) {
            if (wdev->shielded == 0) {
                Sfx_SpawnImpactByType((u8*)hit);
                sndAddEmitter(NULL, &wdev->body.frame.pos, &wdev->body.vel, 24.0f, 0.7f, 0, 0x2a, 0x7f, 0x50);
            } else {
                // (the shield is up: the shot ends in a fireball just before the point where it hit)
                f32 point[3];
                Sfx_BacktrackPos(hit->pos, NULL, point, 0.2f);
                Fireball_SpawnEx((HalVec3*)point, 0.2f, 0.8f, NULL);
                sndAddEmitter(NULL, &wdev->body.frame.pos, &wdev->body.vel, 24.0f, 0.3f, 0, 0x35, 0x7f, 0x46);
            }
            const char* name;
            if (wdev->state < DEV_LANDED && ((const WorldHit*)hit->pos)->part != NULL &&
                (name = ((const WorldHit*)hit->pos)->part->name, name[0] == 'f') && name[1] == '_' && wdev->shielded == 0) {
                // a hull section node "f_?N": its sectionHealth[N-1] takes the damage and at 0 it breaks off
                s32 which = (s8)name[3] - 0x31;
                if (which < 0 || which > 3)
                    Assert_Fail("which >= 0 && which <= 3", kDevFile, 0x7fb);
                if (wdev->sectionHealth[which] > 0) {
                    wdev->sectionHealth[which] = wdev->sectionHealth[which] - hit->damage;
                    if (!(wdev->sectionHealth[which] > 0)) {
                        if (wdev->VortexIDs[which] != NODE_NIL) {
                            // the section's vortex is told to fade (and is remembered in oldVortex until it reports back)
                            ActorNote note;
                            note.kind = NOTE_FADE;
                            note.child.id = obj->id;
                            note.child.what = 0;
                            msg_SendToList(wdev->VortexIDs[which], MSG_NOTE, &note);
                            wdev->oldVortex[which] = wdev->VortexIDs[which];
                            wdev->VortexIDs[which] = NODE_NIL;
                        }
                        if (wdev->section[which] != NODE_NIL) {
                            // the section's attachment object turns into a flying piece
                            f32 params[12];
                            SfxObj_InitDetachParams(params);
                            ObjFrame* piece = Obj_GetFrame(wdev->section[which]);
                            HalMatrix world;
                            SfxObj_GetWorldMatrix(Model_FindNode(wdev->inst, name, NULL), &world);
                            params[8] = piece->pos.x - world.t.x;   // (velocity: the piece's drift from the node)
                            params[9] = piece->pos.y - world.t.y;
                            params[10] = piece->pos.z - world.t.z;
                            params[2] = 0.0f;
                            params[3] = 0.3f;
                            params[4] = 0.0f;
                            params[5] = 1.2f;
                            params[11] = 45.0f;
                            params[6] = -1.0f;
                            wdev->piece[which] = Dev_Detach(params, obj, name);
                            Obj_Delete(wdev->section[which]);
                            wdev->section[which] = NODE_NIL;
                            wdev->sectionsGone = wdev->sectionsGone | (u8)(1 << which);
                            wdev->numGone = (u16)wdev->numGone + 1;
                        }
                    }
                }
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    case MSG_NOTE: {   // notes: kind 1 sets the path wait parameters, kind 0xf reports the death of a child
        ActorNote* note = data;
        if (note->kind == NOTE_PATH_WAIT) {
            AiMove_SetPathParams(wdev->ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
        } else if (note->kind == NOTE_CHILD_GONE) {
            switch (note->child.what) {
            case DEVCHILD_TURRET:   // a turret
                for (s32 i = 0; i < wdev->NumChildren; i++) {
                    if (wdev->turrets[i] == note->child.id)
                        wdev->turrets[i] = NODE_NIL;
                }
                break;
            case DEVCHILD_GENERATOR: {   // the shield generator: its glows go, the hull becomes vulnerable
                wdev->GeneratorID = NODE_NIL;
                wdev->shielded = 0;
                for (s32 i = 0; i < 4; i++) {
                    if (wdev->shieldGlow[i] != NODE_NIL) {
                        Obj_Delete(wdev->shieldGlow[i]);
                        wdev->shieldGlow[i] = NODE_NIL;
                    }
                }
                DevActor* a = wdev->actor;
                Actor_ApplyEvent(&a->genDestroyed);
                break;
            }
            case DEVCHILD_VORTEX:   // a vortex
                for (s32 i = 0; i < 4; i++) {
                    if (wdev->oldVortex[i] == note->child.id)
                        wdev->oldVortex[i] = NODE_NIL;
                }
                break;
            }
        }
        break;
    }
    case MSG_PIECE_LANDED: {   // a detached piece has landed (its id is data +0)
        SfxLanded* landed = data;
        for (s32 i = 0; i < 4; i++) {
            if (wdev->piece[i] != landed->objId)
                continue;
            u8 color[4] = {0xff, 0xff, 0xff, 0xff};
            wdev->piece[i] = NODE_NIL;
            if (wdev->oldVortex[i] != NODE_NIL) {
                Obj_Delete(wdev->oldVortex[i]);
                wdev->oldVortex[i] = NODE_NIL;
            }
            HalVec3 p0;
            p0 = landed->pos;
            const f32 big = 4.0f, three = 3.0f;
            Explosion_Spawn(&p0, 15.0f);
            Shockwave_Spawn(&p0);
            Devastator_PlaySfx_23(&wdev->body.frame.pos);
            Sfx_SpawnExplosionFlash(2, &p0, NULL, NULL, 0.75f * three, 1.2f * three, 1.0f, 0.6f);
            Sfx_SpawnExplosionFlash(1, &p0, NULL, color, 0.75f * three, 1.9f * three, 2.0f, 1.0f);
            for (s32 k = 0; k < 0x28; k++) {
                HalVec3 p, v;
                Sfx_RandomConeDir(&p, &v, big / 2.0f, 0x3c, 0, 0);
                p.x = p.x + p0.x;
                p.y = p.y + p0.y;
                p.z = p.z + p0.z;
                Sfx_RandomRange(&v.x, 1.5f, 2.8f);
                volatile f32 scale = (f32)(crt_fabs(((f32)(crt_rand() & 0x7f) - 64.0f) / 320.0) + 0.20000000298023224);
                volatile f32 life = (f32)(crt_fabs(((f32)(crt_rand() & 0x7f) - 64.0f) / 25.600000381469727) + 2.799999952316284);
                volatile f32 spin = (f32)(crt_fabs(((f32)(crt_rand() & 0x7f) - 64.0f) / 12.800000190734863) + 12.0);
                Sfx_SpawnDebris(&p, &v, spin, life, scale);
            }
            break;
        }
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004B8FA2, Devastator_Handler);

// ---- round 12: Devastator_TurretHandler -------------------------------------------------------------------------------
// The three node names of a gun kind (yaw, pitch, third node) come first in its row of g_DevKinds.
#define DevNodeName(kind, i) (g_DevKinds[(s32)(kind)].names[i])

// 0x004BC67C: handler of the hull's turrets (kinds 0 "tpt", 1 "btg", 2 "sdh", 3 "spt", 4 "btm"; made by UpdateGroundTargets,
// creation data DevTurretInit). The turret follows the hull through onHull, its velocity is the hull's. Dying: three small
// explosions at random points of the turret 0..2 frames apart, then a big one and the object is deleted. The hull is told of the
// death with a NOTE_CHILD_GONE (child.what = 0).
s32 __cdecl Devastator_TurretHandler(GameObj* obj, s16 msg, void* data)
{
    WDEV_GUN_OBJECT_VARS* wgun = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        const DevTurretInit* init = data;
        const char* modelName = NULL;
        if ((obj->flags & OBJF_SMALL_MEM) != 0)
            Assert_Fail("sizeof(WDEV_GUN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kDevFile, 0x8da);
        wgun->actor = init->actor;
        switch ((s16)init->kind) {
        case 0: modelName = "tpt"; break;
        case 1: modelName = "btg"; break;
        case 2: modelName = "sdh"; break;
        case 3: modelName = "spt"; break;
        case 4: modelName = "btm"; break;
        }
        wgun->inst = Model_CreateInst(modelName);
        if (wgun->inst == NULL)
            Assert_Fail("wgun->inst != NULL", kDevFile, 0x8e8);
        wgun->kind = init->kind;
        memcpy(&wgun->body, &init->frame, sizeof wgun->body);
        wgun->body.vel.z = 0.0f;
        wgun->body.vel.y = 0.0f;
        wgun->body.vel.x = 0.0f;
        volatile f32 inv = 1.0f / wgun->inst->def->radius;
        wgun->scale = inv * init->scale;
        Frame_ToMatrix(&wgun->inst->nodes[0].local, &wgun->body.frame, wgun->scale);
        obj->frame = &wgun->body.frame;
        obj->inst = wgun->inst;
        wgun->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
        wgun->groupNode = List_Insert(g_ObjListIds[OBJLIST_ENEMY_BUILDING], obj);
        wgun->node[0] = Model_FindNode(wgun->inst, DevNodeName(wgun->kind, 0), &wgun->nodeInfo[0]);
        wgun->node[1] = Model_FindNode(wgun->inst, DevNodeName(wgun->kind, 1), &wgun->nodeInfo[1]);
        wgun->node[2] = Model_FindNode(wgun->inst, DevNodeName(wgun->kind, 2), &wgun->nodeInfo[2]);
        wgun->yaw = 0.0f;
        wgun->pitch = 0.0f;
        wgun->radius = wgun->inst->def->sphereScale * wgun->scale;
        AiSys_Create(&wgun->ai, 0, obj, (void*)Devastator_OnAiReset_B, NULL);
        wgun->hull = init->owner;
        ObjFrame* hull = Obj_GetFrame(init->owner);
        HalMatrix hullM, inv2;
        f32 rel[9];
        Frame_ToMatrix(&hullM, hull, 1.0f);
        hullM.t.z = 0.0f;   // (the translation row is cleared: a pure rotation)
        hullM.t.y = 0.0f;
        hullM.t.x = 0.0f;
        hal_MtxInverse(&inv2, &hullM);
        HalVec3 d;
        volatile f32 dx = wgun->body.frame.pos.x - hull->pos.x;
        volatile f32 dy = wgun->body.frame.pos.y - hull->pos.y;
        volatile f32 dz = wgun->body.frame.pos.z - hull->pos.z;
        d.x = dx; d.y = dy; d.z = dz;
        hal_MtxTransformPoint(&inv2, &d, (HalVec3*)(rel + 0));
        hal_MtxTransformPoint(&inv2, &wgun->body.frame.fwd, (HalVec3*)(rel + 3));
        hal_MtxTransformPoint(&inv2, &wgun->body.frame.up, (HalVec3*)(rel + 6));
        Frame_ToMatrix(&wgun->onHull, (ObjFrame*)rel, 1.0f);
        break;
    }
    case MSG_DESTROY:
        AiSys_Destroy(&wgun->ai);
        Model_FreeInst(wgun->inst);
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        const ObjBody* hull = (const ObjBody*)Obj_GetFrame(wgun->hull);
        HalMatrix hullM, world;
        Frame_ToMatrix(&hullM, (ObjFrame*)&hull->frame, 1.0f);
        hal_MtxMul(&hullM, &wgun->onHull, &world);
        Frame_FromMatrix(&wgun->body.frame, &world);
        wgun->body.vel.x = hull->vel.x;
        wgun->body.vel.y = hull->vel.y;
        wgun->body.vel.z = hull->vel.z;
        DevTurretActor* a = wgun->actor;
        switch ((s32)wgun->dying) {
        case 0:
            Devastator_UpdateTimers(wgun, dt * 4.0f);
            Ai_SelectTarget(wgun->ai, a->targetMode1, a->targetMode2, dt);
            Devastator_UpdateMove(wgun, dt);
            if (Devastator_UpdateFollowLeader(wgun) == 1)
                Ai_UpdateGun(wgun->ai, dt, 0, 0);
            break;
        case 1:
            Devastator_UpdateTimers(wgun, dt * 4.0f);
            Rounded(wgun->explosionTimer) = wgun->explosionTimer - dt;
            if (wgun->explosionTimer > 0.0f)
                break;
            wgun->explosionsLeft = wgun->explosionsLeft - 1;
            if (wgun->explosionsLeft <= 0) {
                Explosion_Spawn(&wgun->body.frame.pos, wgun->radius * 5.0f);
                sndAddEmitter(NULL, &wgun->body.frame.pos, &wgun->body.vel, 24.0f, 0.6f, 0, 0x22, 0x7d, 0x50);
                Obj_Delete(obj->id);
                return 1;
            }
            wgun->explosionTimer = (f32)(crt_rand() % 3) * 0.033333335f;
            sndAddEmitter(NULL, &wgun->body.frame.pos, &wgun->body.vel, 24.0f, 0.4f, 0, 0x2a, 0x7e, 0x3c);
            {
                // a small explosion at a random point within +-radius / 2 of the turret (the y offset is always downward)
                f32 p[3];
                s32 n = crt_rand() & 0x7f;
                p[0] = ((f32)n - 64.0f) / (64.0f / (wgun->radius / 2.0f)) + wgun->body.frame.pos.x;
                volatile double y0 = wgun->body.frame.pos.y;
                n = crt_rand() & 0x7f;
                p[1] = (f32)(y0 - crt_fabs((double)(((f32)n - 64.0f) / (64.0f / (wgun->radius / 2.0f)))));
                n = crt_rand() & 0x7f;
                p[2] = ((f32)n - 64.0f) / (64.0f / (wgun->radius / 2.0f)) + wgun->body.frame.pos.z;
                Explosion_SpawnSmall((HalVec3*)p);
            }
            break;
        }
        Ai_DeleteIfOwned(wgun->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        ModelInst* inst = wgun->inst;
        Frame_ToMatrix(&inst->nodes[0].local, &wgun->body.frame, wgun->scale);
        HalMatrix* m;
        void* info;
        switch ((s32)wgun->kind) {
        case DEVTURRET_SDH:   // pitch node: pitch then yaw; third node: recoil
            m = &wgun->node[1]->local;
            info = wgun->nodeInfo[1];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, wgun->pitch);
            hal_MtxRotateY(m, wgun->yaw);
            Obj_NodeMatrixEnd(m, info);
            m = &wgun->node[2]->local;
            info = wgun->nodeInfo[2];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, wgun->recoil * DevKind(wgun)->recoilDist);
            Obj_NodeMatrixEnd(m, info);
            break;
        case DEVTURRET_BTM:   // yaw node, pitch node, third node pitched with the second
            m = &wgun->node[0]->local;
            info = wgun->nodeInfo[0];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, wgun->yaw);
            Obj_NodeMatrixEnd(m, info);
            m = &wgun->node[1]->local;
            info = wgun->nodeInfo[1];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, wgun->pitch);
            Obj_NodeMatrixEnd(m, info);
            m = &wgun->node[2]->local;
            info = wgun->nodeInfo[2];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, wgun->pitch);
            Obj_NodeMatrixEnd(m, info);
            break;
        default:   // yaw node, pitch node, third node: recoil
            m = &wgun->node[0]->local;
            info = wgun->nodeInfo[0];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, wgun->yaw);
            Obj_NodeMatrixEnd(m, info);
            m = &wgun->node[1]->local;
            info = wgun->nodeInfo[1];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, wgun->pitch);
            Obj_NodeMatrixEnd(m, info);
            m = &wgun->node[2]->local;
            info = wgun->nodeInfo[2];
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, wgun->recoil * DevKind(wgun)->recoilDist);
            Obj_NodeMatrixEnd(m, info);
            break;
        }
        Model_Draw(args->view, inst, &wgun->body.frame, wgun->radius);
        break;
    }
    case MSG_HIT: {   // data = ObjHitMsg
        ObjHitMsg* hit = data;
        if (Ai_GetHealth(wgun->ai) > 0) {
            Sfx_SpawnImpactByType((u8*)hit);
            sndAddEmitter(NULL, &wgun->body.frame.pos, &wgun->body.vel, 24.0f, 0.4f, 0, 0x2a, 0x7e, 0x3c);
            if (!(Ai_SubHealth(wgun->ai, hit->damage) > 0)) {
                wgun->dying = 1;
                wgun->explosionsLeft = 3;
                wgun->explosionTimer = 0.0f;
                Node_Remove(wgun->objNode, obj);
                Node_Remove(wgun->groupNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                DevTurretActor* a = wgun->actor;
                Actor_ApplyEvent(&a->destroyed);
                Ai_ClearTarget(wgun->ai);
                Obj_SetFlag10(obj);
                ActorNote note;
                note.kind = NOTE_CHILD_GONE;
                note.child.id = obj->id;
                note.child.what = DEVCHILD_TURRET;
                msg_SendToList(wgun->hull, MSG_NOTE, &note);
            }
        }
        if ((u16)hit->sourceId != NODE_NIL)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004BC67C, Devastator_TurretHandler);

RE_VAR_DATA(0x006004A8, 0x12c, DevastatorKind[5], g_DevKinds,
{
    {"top_tran", "barrel_t", "rohr_tra", 0.064567f, 7.99805f, -0.1937f, 1.0f, 1.0f, 1.0f, 10.0f, -181.0f, 181.0f, 0.0f, 60.0f, -2.0f},
    {"top_tran", "barrel_t", "rohr_tra", 1.74563f, 6.63377f, 0.0f, 1.0f, 1.0f, 1.0f, 10.0f, -181.0f, 181.0f, -10.0f, 181.0f, -2.0f},
    {"top_tran", "barrel_t", "rohr_tra", 0.0f, 0.0f, 0.802509f, 1.0f, 1.0f, 1.0f, 10.0f, -25.0f, 25.0f, -7.0f, 7.0f, -2.0f},
    {"top_tran", "barrel_t", "rohr_tra", -3.30829f, 13.6873f, 0.0f, 1.0f, 1.0f, 1.0f, 10.0f, -181.0f, 181.0f, -20.0f, 70.0f, -2.0f},
    {"top_tran", "larm_tra", "rarm_tra", -3.27379f, 5.40009f, 0.0f, 1.0f, 1.0f, 1.0f, 5.0f, -181.0f, 181.0f, 0.0f, 70.0f, 0.0f},
});
