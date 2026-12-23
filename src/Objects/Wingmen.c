// Object type Wingman (original src/Objects/Wingmen.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Flyers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

#define k_wingGunRanges RE_ARRAY(0x006002E8, f32)   // [WINGMAN_OBJECT_VARS.kind] range of the guns: 16.0 for all eight

// 0x004B6DE6: one-shot positional sound 0x1b
__attribute__((noinline)) void __cdecl Wingman_PlaySfx_1b(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.4f, 0x1b, 0x7E, 0x5A);
}
RE_HOOK(0x004B6DE6, Wingman_PlaySfx_1b);

// 0x004B6E0E: one-shot positional sound 0x3e
__attribute__((noinline)) void __cdecl Wingman_PlaySfx_3e(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.4f, 0x3e, 0x7E, 0x5A);
}
RE_HOOK(0x004B6E0E, Wingman_PlaySfx_3e);

// 0x004B88D8: one-shot positional sound 0xc
void __cdecl Wingman_PlaySfx_c(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 14.0f, 0.2f, 0xc, 0x73, 0x28);
}
RE_HOOK(0x004B88D8, Wingman_PlaySfx_c);

// 0x004B8900: one-shot positional sound 0x22
void __cdecl Wingman_PlaySfx_22(HalVec3* pos)
{
    Obj_PlaySfx3D(pos, 24.0f, 0.5f, 0x22, 0x7E, 0x32);
}
RE_HOOK(0x004B8900, Wingman_PlaySfx_22);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004B8B10: stops the sound loop of an X-wing (the other kinds have none), and only when the emitter is still looping
__attribute__((noinline)) void __cdecl Wingman_StopLoopSfx(WINGMAN_OBJECT_VARS* vars)
{
    if (vars->kind == WINGMAN_X && vars->soundOn != 0 &&
        snd3d_IsEmitterLooping(&vars->sound) != 0) {
        vars->soundOn = 0;
        sndRemoveEmitter(&vars->sound);
    }
}
RE_HOOK(0x004B8B10, Wingman_StopLoopSfx);

// 0x004B781D: constant 1 (callback slot that always agrees)
s32 __cdecl Wingman_ReturnTrue() { return 1; }
RE_HOOK(0x004B781D, Wingman_ReturnTrue);

// ---- round 5 ------------------------------------------------------------------------------------------------------

static const f32 kWingGunRange = 16.0f;   // table at 0x006002E8, 16.0 for all eight types
static const f32 kWingSpread[8][3] = {{2, 2, 4}, {1, 1, 2}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}, {2, 2, 4}};

// 0x004B6FFB: fires the wingman's weapon from `frame` after turning toward the leader (the actor's aimTurn). Returns 1 when the
// aim allowed a shot. Weapon `kind`: 2 / 5 missiles (types 10 / 0xd), 3 a missile that is told its leader, 4 type 8
// (no ammo), others lasers (type 12 for kind 1, else 0). Each kind plays its own sound.
u8 __cdecl Wingman_PlaySfx_46_47(WINGMAN_OBJECT_VARS* vars, ObjFrame* frame, s32 arg3, s32 kind)
{
    (void)arg3;
    u8 fired = 0;
    void* ai = vars->ai;
    f32 rate = ByDifficulty(vars->actor->aimTurn);
    if (rate < 0.0f || rate > 0.0f)   // (the original skips equal and NaN: test ah,0x40)
        Ai_TurnToLeader(ai, frame, kWingGunRange, rate);
    f32 delay;
    if (AiMove_GunAimSpeed(ai, frame, 0, &delay) == 1) {
        fired = 1;
        HalVec3* pos = &vars->body.frame.pos;
        switch (kind) {
        case WINGWPN_MISSILE:
            Ai_FireWeapon(ai, SHOT_MISSILE, frame, NULL, 0, 6.0f, delay);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        case WINGWPN_HOMING_MISSILE: {
            ShellInit init;
            init.type = SHOTMOD_TARGET;
            init.leader = AiGroup_GetLeader(ai);
            init.life = 0.0f;
            init.p8 = 10.0f;
            init.pC = 6.0f;
            init.minusOne = -1.0f;
            init.mode = 0;
            u16 shot = Ai_FireWeapon(ai, SHOT_MISSILE, frame, NULL, 1, 6.0f, 0.0f);
            if (shot != NODE_NIL)
                msg_SendToList(shot, MSG_MODIFY_SHOT, &init);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        }
        case WINGWPN_BOMB:
            Ai_FireWeapon(ai, SHOT_BOMB, frame, NULL, 0, 0.0f, 0.0f);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x47, 0x78, 0);
            break;
        case WINGWPN_TORPEDO:
            Ai_FireWeapon(ai, SHOT_TORPEDO, frame, NULL, 1, 6.0f, delay);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        default:
            Ai_FireWeapon(ai, kind != WINGWPN_ION ? SHOT_LASER : SHOT_ION, frame, kWingSpread[vars->kind], 1, kWingGunRange, delay);
            break;
        }
    }
    return fired;
}
RE_HOOK(0x004B6FFB, Wingman_PlaySfx_46_47);

// Locator + fire shared by the callbacks; `sfx` plays when it fired.
static u8 Wingman_FireFrom(WINGMAN_OBJECT_VARS* vars, const char* locator, s32 sub)
{
    ObjFrame frame;
    Model_GetLocator(vars->inst, ((char*)(locator)), sub, &frame, NULL, 0);
    return Wingman_PlaySfx_46_47(vars, &frame, 0, vars->weapon);
}
static void Wingman_ShotSfx(WINGMAN_OBJECT_VARS* vars, u16 id, u8 maxVol, u8 minVol)
{
    Obj_PlaySfx3D(&vars->body.frame.pos, 20.0f, 0.2f, id, maxVol, minVol);
}

// 0x004B6E36: gun callback A (types 0): barrels "a","a","b","b" (subs 0,1,0,1) in turn, or "scnd" alternating for kinds 2/3.
s32 __cdecl Wingman_GunCallback_A(GameObj* obj)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    const char* name = NULL;
    s32 sub = 0;
    u8 kind = vars->weapon;
    if (kind < WINGWPN_MISSILE || (kind > WINGWPN_HOMING_MISSILE && kind != WINGWPN_TORPEDO)) {
        switch (vars->barrel) {
        case 0: name = "a"; sub = 0; break;
        case 1: name = "a"; sub = 1; break;
        case 2: name = "b"; sub = 0; break;
        case 3: name = "b"; sub = 1; break;
        }
        vars->barrel = (vars->barrel + 1) & 3;
        if (Wingman_FireFrom(vars, name, sub) == 1) {
            if (vars->weapon == WINGWPN_ION)
                Wingman_ShotSfx(vars, 0x34, 0x78, 0x3c);
            else
                Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
        }
    } else {
        vars->barrel = (vars->barrel & 1) ^ 1;
        Wingman_FireFrom(vars, "scnd", vars->barrel);
    }
    return 0;
}
RE_HOOK(0x004B6E36, Wingman_GunCallback_A);

// 0x004B727E: gun callback for type 1 wingmen (which = 0 re-arms the AI target)
s32 __cdecl Wingman_AimGun(GameObj* obj, s32 which)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    u8 kind = vars->weapon;
    if (kind == WINGWPN_ION) {
        const char* name = NULL;
        if (vars->barrel == 0)
            name = "scnd";
        if (Wingman_FireFrom(vars, name, 0) == 1)
            Wingman_ShotSfx(vars, 0x34, 0x78, 0x3c);
    } else if (kind == WINGWPN_BOMB) {
        Wingman_FireFrom(vars, "zb", 0);
    } else {
        const char* name = NULL;
        s32 sub = 0;
        u8 c = vars->barrel;
        if (c == 0) {
            name = "a";
            sub = 0;
        } else if (c == 1) {
            name = "a";
            sub = 1;
        }
        vars->barrel = vars->barrel ^ 1;
        u8 fired = Wingman_FireFrom(vars, name, sub);
        if (which == 0)
            Ai_SetGunTarget(vars->ai, 1.0f / 30.0f, 0);
        if (fired == 1)
            Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    }
    return 0;
}
RE_HOOK(0x004B727E, Wingman_AimGun);

// 0x004B7488: callback B: barrels "a" / "b" in turn
s32 __cdecl Wingman_GunCallback_B(GameObj* obj)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    const char* name = NULL;
    u8 c = vars->barrel;
    if (c == 0)
        name = "a";
    else if (c == 1)
        name = "b";
    vars->barrel = vars->barrel ^ 1;
    if (Wingman_FireFrom(vars, name, 0) == 1)
        Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    return 0;
}
RE_HOOK(0x004B7488, Wingman_GunCallback_B);

// 0x004B7567: callback C: "a_b" sub 0 / 1 in turn
s32 __cdecl Wingman_GunCallback_C(GameObj* obj)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    const char* name = NULL;
    s32 sub = 0;
    u8 c = vars->barrel;
    if (c == 0) {
        name = "a_b";
        sub = 0;
    } else if (c == 1) {
        name = "a_b";
        sub = 1;
    }
    vars->barrel = vars->barrel ^ 1;
    if (Wingman_FireFrom(vars, name, sub) == 1)
        Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    return 0;
}
RE_HOOK(0x004B7567, Wingman_GunCallback_C);

// 0x004B7646: callback D: both barrels "ab" (sub 0 and 1) fire together
s32 __cdecl Wingman_GunCallback_D(GameObj* obj)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    u8 fired = Wingman_FireFrom(vars, "ab", 0);
    fired = fired | Wingman_FireFrom(vars, "ab", 1);
    if (fired == 1)
        Wingman_ShotSfx(vars, 2, 0x5a, 0x28);
    return 0;
}
RE_HOOK(0x004B7646, Wingman_GunCallback_D);

// 0x004B7714: callback E: pair "a_b" or "c_d" (alternating), both subs fire
s32 __cdecl Wingman_GunCallback_E(GameObj* obj)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    const char* name = NULL;
    u8 c = vars->barrel;
    if (c == 0)
        name = "a_b";
    else if (c == 1)
        name = "c_d";
    vars->barrel = vars->barrel ^ 1;
    u8 fired = Wingman_FireFrom(vars, name, 0);
    fired = fired | Wingman_FireFrom(vars, name, 1);
    if (fired == 1)
        Wingman_ShotSfx(vars, 0x2f, 0x6e, 0x3c);
    return 0;
}
RE_HOOK(0x004B7714, Wingman_GunCallback_E);

// 0x004B7827: callback F: "a_b" sub 0 / 1 in turn, sound 0x31
s32 __cdecl Wingman_GunCallback_F(GameObj* obj)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    const char* name = NULL;
    s32 sub = 0;
    u8 c = vars->barrel;
    if (c == 0) {
        name = "a_b";
        sub = 0;
    } else if (c == 1) {
        name = "a_b";
        sub = 1;
    }
    vars->barrel = vars->barrel ^ 1;
    if (Wingman_FireFrom(vars, name, sub) == 1)
        Wingman_ShotSfx(vars, 0x31, 0x64, 0x32);
    return 0;
}
RE_HOOK(0x004B7827, Wingman_GunCallback_F);

// 0x004B6ABE: registers the gun callback of the wingman's kind with the AI
__attribute__((noinline)) void __cdecl Wingman_SetupGun(WINGMAN_OBJECT_VARS* vars)
{
    WingmanActor* a = vars->actor;
    vars->barrel = 0;
    vars->unk_5f = 0;
    u8 type = vars->kind;
    void* cb;
    switch (type) {
    case WINGMAN_X: cb = (void*)Wingman_GunCallback_A; break;
    case WINGMAN_Y: cb = (void*)Wingman_AimGun; break;
    case WINGMAN_A: cb = (void*)Wingman_GunCallback_B; break;
    case WINGMAN_V: cb = (void*)Wingman_GunCallback_C; break;
    case WINGMAN_SPEEDER: cb = (void*)Wingman_GunCallback_D; break;
    case WINGMAN_FALCON: cb = (void*)Wingman_GunCallback_E; break;
    case WINGMAN_TIE: cb = (void*)Wingman_ReturnTrue; break;
    case WINGMAN_T16: cb = (void*)Wingman_GunCallback_F; break;
    default: return;
    }
    Ai_SetupGun(vars->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance, cb, 0,
                k_wingGunRanges[type], 15.0f, 0);
}
RE_HOOK(0x004B6ABE, Wingman_SetupGun);

// 0x004B6930: AI reset. No health: WINGMAN_DOWN, and the intro line counts as said. Otherwise the wander/mode are set up. An
// X-wing (the actor's kind 0) also looks up its two wing nodes "wngrot_a" / "wngrot_b"; its wings start open (wingAngle 10,
// wingPhase 1) when the actor's wingsOpen is set.
__attribute__((noinline)) void __cdecl Wingman_OnAiReset(GameObj* obj)
{
    WINGMAN_OBJECT_VARS* vars = obj->data;
    WingmanActor* a = vars->actor;
    memset(&vars->speech, 0, sizeof vars->speech);
    if (Ai_InitHealth(vars->ai, &a->base.health, a) < 1) {
        vars->state = WINGMAN_DOWN;
        vars->speech.introSaid = 1;
    } else {
        Ai_InitWander(vars->ai, ByDifficulty(a->cone), ByDifficulty(a->range),
                      ByDifficulty(a->playerCone), ByDifficulty(a->playerRange));
        Ai_SetMode(vars->ai, (s16)a->side);
        vars->state = WINGMAN_NEW;
    }
    vars->weapon = WINGWPN_LASER;
    vars->dodging = 0;
    if (a->kind == WINGMAN_X) {
        if (a->wingsOpen == 0) {
            vars->wingAngle = 0.0f;
            vars->wingPhase = 0.0f;
        } else {
            vars->wingAngle = 10.0f;
            vars->wingPhase = 1.0f;
        }
        vars->wingRate = 0.0f;
        vars->wing1 = Model_FindNode(vars->inst, "wngrot_a", NULL);
        vars->wing2 = Model_FindNode(vars->inst, "wngrot_b", NULL);
        vars->soundOn = 0;
    }
}
RE_HOOK(0x004B6930, Wingman_OnAiReset);

// 0x004B8928: opens and closes the wings of the X-wing. wingRate > 0 opens, < 0 closes, wingPhase runs 0..1 and wingAngle =
// (1 - (cos(pi * phase) + 1) / 2) * 10 degrees; the nodes wing1 / wing2 turn about Z by +angle / -angle. Keeps the loop
// sound's emitter in step while it runs.
__attribute__((noinline)) void __cdecl Wingman_UpdateBank(WINGMAN_OBJECT_VARS* vars, f32 dt)
{
    f32* rate = &vars->wingRate;
    f32* phase = &vars->wingPhase;
    f32* angle = &vars->wingAngle;
    if ((*rate) <= 0.0f) {
        if ((*rate) < 0.0f) {
            (*phase) = (*rate) * dt + (*phase);
            if ((*phase) < 0.0f) {
                (*phase) = 0.0f;
                (*rate) = 0.0f;
            }
            (*angle) = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 10.0));
        }
    } else {
        (*phase) = (*rate) * dt + (*phase);
        if (1.0f < (*phase)) {
            (*phase) = 1.0f;
            (*rate) = 0.0f;
        }
        (*angle) = ((f32)((1.0 - (crt_cos((*phase) * 3.1415927410125732) + 1.0) / 2.0) * 10.0));
    }
    hal_MtxSetRotZ((&vars->wing1->local), (*angle));
    hal_MtxSetRotZ((&vars->wing2->local), -(*angle));
    if (vars->soundOn != 0) {
        vars->soundOn = snd3d_IsEmitterLooping(&vars->sound);
        if (vars->soundOn != 0)
            snd3d_SetEmitter(&vars->sound, &vars->body.frame.pos,
                             &vars->body.vel, vars->soundVolume);
    }
}
RE_HOOK(0x004B8928, Wingman_UpdateBank);

// 0x004B83D4: movement of a wingman that was shot down. WINGMAN_FALLING: gains 1.2/s downward speed, turns the nose toward
// straight down (while more than 67.5 degrees away, by at most 0.6 degrees per frame plus a 2 degree roll about Z), falls with
// the velocity and crashes when the ground is reached (`height` under the model): WINGMAN_SLIDING, the engine sound object and
// the shadow are freed. Other states: slides along the velocity for 3 seconds (downTime) over the ground, tilting to the ground
// normal by at most 5 degrees per frame, with a crash sound every 0.5 s (crashTimer), then WINGMAN_DOWN. Always ends by
// refreshing the model matrix.
__attribute__((noinline)) s32 __cdecl Wingman_UpdateMove(WINGMAN_OBJECT_VARS* vars, f32 dt)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    HalVec3* pos = &vars->body.frame.pos;
    HalVec3* vel = &vars->body.vel;
    HalVec3* fwd = &vars->body.frame.fwd;
    HalVec3* upAxis = &vars->body.frame.up;
    WorldHit hit;
    const f32 frames = Frame_Steps(dt);
    if (vars->state == WINGMAN_FALLING) {
        vars->body.vel.y = 1.2f * dt + vars->body.vel.y;
        f32 angle = Math_Acos(hal_VecDot(&up, fwd)) * 57.29578f;
        if (67.5f < angle) {
            HalVec3 axis;
            hal_VecCross(&axis, fwd, &up);
            if (0.0001f < hal_VecLength(&axis)) {
                HalQuat roll, turn, both;
                hal_QuatFromAxisIndex(&roll, 2, 2.0f * frames);
                hal_QuatFromAxisAngle(&turn, &axis, angle <= 0.6f * frames ? angle : 0.6f * frames);
                hal_QuatMul(&turn, &roll, &both);
                hal_QuatRotateVector(&both, fwd, fwd);
                hal_QuatRotateVector(&both, upAxis, upAxis);
            }
        }
        pos->x = vel->x * dt + pos->x;
        pos->y = vel->y * dt + pos->y;
        pos->z = vel->z * dt + pos->z;
        Ai_FindTargetNear(vars->ai, dt, 10);
        Frame_Orthonormalize(&vars->body.frame);
        f32 ground = World_GetHeight(pos->x, pos->z, g_HeightCache, &hit);
        if (ground <= pos->y - vars->height) {
            vars->groundY = ground;
            pos->y = ground - vars->height;
            vars->downTime = 0.0f;
            vars->state = WINGMAN_SLIDING;
            Wingman_PlaySfx_c(&vars->body.frame.pos);
            vars->crashTimer = 0.5f;
            if ((s16)vars->engineObj != -1) {
                Obj_Delete(vars->engineObj);
                vars->engineObj = NODE_NIL;
            }
            if (vars->shadow != NULL) {
                gsys_free(vars->shadow);
                vars->shadow = NULL;
            }
        }
    } else {
        vars->downTime = vars->downTime + dt;
        if (3.0f <= vars->downTime) {
            Ai_SaveState(vars->ai, vars->actor);
            vars->state = WINGMAN_DOWN;
            Wingman_PlaySfx_22(&vars->body.frame.pos);
        } else {
            pos->x = vars->body.vel.x * dt + pos->x;
            pos->z = vars->body.vel.z * dt + pos->z;
            pos->y = World_GetHeight(pos->x, pos->z, g_HeightCache, &hit) - vars->height;
            if (vars->groundY <= pos->y) {
                vel->x = vel->x * Frame_Factor(0.96f, frames);
                vel->z = vel->z * Frame_Factor(0.96f, frames);
            } else {
                if (vars->downTime < 2.0f) {
                    HalQuat q;
                    hal_QuatFromUnitAxisAngle(&q, upAxis, 2.0f * frames);
                    hal_QuatRotateVector(&q, fwd, fwd);
                    hal_QuatRotateVector(&q, upAxis, upAxis);
                    Frame_Orthonormalize(&vars->body.frame);
                }
                vars->groundY = pos->y;
                vel->x = vel->x * Frame_Factor(0.9f, frames);
                vel->z = vel->z * Frame_Factor(0.9f, frames);
            }
            f32 angle = Math_Acos(hal_VecDot(&hit.normal, upAxis)) * 57.29578f;
            if (2.0f < angle) {
                HalVec3 axis;
                hal_VecCross(&axis, upAxis, &hit.normal);
                if (0.0001f < hal_VecLength(&axis)) {
                    HalQuat q;
                    hal_QuatFromAxisAngle(&q, &axis, angle <= 5.0f * frames ? angle : 5.0f * frames);
                    hal_QuatRotateVector(&q, fwd, fwd);
                    hal_QuatRotateVector(&q, upAxis, upAxis);
                    Frame_Orthonormalize(&vars->body.frame);
                }
            }
            vars->crashTimer = vars->crashTimer - dt;
            if (vars->crashTimer <= 0.0f) {
                vars->crashTimer = 0.5f;
                Wingman_PlaySfx_c(&vars->body.frame.pos);
            }
            if (Ai_FindTargetNear(vars->ai, dt, 10) == 1)
                vars->downTime = 0.0f;
        }
    }
    Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
    return 0;
}
RE_HOOK(0x004B83D4, Wingman_UpdateMove);

// 0x004B80F4: smoke trail of a crippled wingman: three emitters attached to the AI's object (ai->MyID) just behind
// the nose: dark smoke, light smoke and a short upward puff.
__attribute__((noinline)) void __cdecl Wingman_SpawnEffects(WINGMAN_OBJECT_VARS* vars)
{
    u16 attachTo = vars->ai->MyID;
    f32 offset[3] = {0.0f, 0.05f, -0.2f};
    ObjEmitterParams p;
    // 1: big dark smoke
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 0xc;
    p.numFrames = 2;
    p.colors = (u32*)particle_colors;
    p.numColors = 16;
    p.sizeStart = 0x55;
    p.sizeEnd = 0x100;
    p.unk58 = 1.0f;
    p.flags |= PF_FOLLOW_ORIENT;
    p.vel[2] = -1.0f;
    p.vel[0] = -1.0f;
    p.vel[1] = -0.4f;
    p.spreadDir = 5;
    p.spreadSide = 5;
    p.spawnRadius = 0.1f;
    p.drag = 0.8f;
    p.meshFlags |= HALOBJ_QUALITY_BOTH(4);
    p.rate = 20.0f;
    p.life = 1.2f;
    p.maxParticles = 0x50;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.0f);
    // 2: small smoke
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 6;
    p.numFrames = 6;
    p.colors = (u32*)particle_colors;
    p.numColors = 16;
    p.sizeStart = 4;
    p.sizeEnd = 4;
    p.unk58 = 1.0f;
    p.flags = (p.flags & (u16)~PF_TRANSLUCENT) | PF_FOLLOW_ORIENT;
    p.vel[2] = -1.0f;
    p.vel[0] = -1.0f;
    p.vel[1] = -0.4f;
    p.spreadDir = 5;
    p.spreadSide = 5;
    p.spawnRadius = 0.1f;
    p.drag = 0.8f;
    p.rate = 20.0f;
    p.life = 1.2f;
    p.maxParticles = 0x50;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.0f);
    // 3: short upward puff
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites;
    p.numFrames = 6;
    p.colors = (u32*)particle_colors;
    p.numColors = 16;
    p.sizeStart = 8;
    p.sizeEnd = 0x15;
    p.unk58 = 1.0f;
    p.flags = (p.flags & (u16)~PF_TRANSLUCENT) | PF_FOLLOW_ORIENT;
    p.vel[2] = 0.0f;
    p.vel[0] = 0.0f;
    p.vel[1] = 0.5f;
    p.spreadDir = 5;
    p.spreadSide = 5;
    p.spawnRadius = 0.1f;
    p.drag = 0.0f;
    p.rate = 20.0f;
    p.life = 0.5f;
    p.maxParticles = 0x14;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.0f);
}
RE_HOOK(0x004B80F4, Wingman_SpawnEffects);

// Speech ids by the actor's pilot, 0..6: first call, repeat call, "badly damaged".
static const s32 kWingSpeechFirst[7] = {0x1e4, 0x26, 0x257, 0x96, 0xbc, 0x1af, 0x3b};
static const s32 kWingSpeechRepeat[7] = {0x221, 0x23, 0x254, 0x93, 0xb5, 0x1ac, 0x3e};
static const s32 kWingSpeechHurt[7] = {0x1ee, 0x29, 0x25a, 0x99, 0xcb, 0x1b2, 0x41};
static const s32 kWingSpeechIntro[7] = {0x1e7, 0x24, 0x255, 0x94, 0xbb, 0x1ad, 0x3c};

// 0x004B7906: chatter of a wingman (not while a cutscene runs, and never pilot 7). `what` 0 = in-flight lines: the first
// call speaks, once more after 30 s, then every 1e6 s (effectively never again); once the health is down to 50 percent a
// "damaged" line plays. 2 = a delayed (5 s + 0..7 * 3.5 s) opening line for pilots 0 and 4. 3 = a random acknowledgement per
// pilot. 4 = one delayed (3 s + |noise|) intro line per wingman (speech.introSaid).
__attribute__((noinline)) void __cdecl Wingman_PlaySpeech(WINGMAN_OBJECT_VARS* vars, s32 arg2, s32 what)
{
    (void)arg2;
    if (g_LoopMode != LOOPMODE_PLAY)
        return;
    s32 type = vars->actor->pilot;
    if (type == 7)
        return;
    f32* chatterTime = &vars->speech.chatterTime;
    f32 delay = 0.0f;
    s32 id = -1;
    switch (what) {
    case WINGSAY_CHATTER: {
        s32 hurt = -1;
        if (type >= 0 && type <= 6) {
            if (*chatterTime == 0.0f) {
                *chatterTime = g_MissionTime;
                vars->speech.chatterPause = 30.0f;
                id = kWingSpeechFirst[type];
            } else if (vars->speech.chatterPause <= g_MissionTime - *chatterTime) {
                *chatterTime = g_MissionTime;
                vars->speech.chatterPause = 1000000.0f;
                id = kWingSpeechRepeat[type];
            }
            if (vars->speech.damagedSaid == 0 && Ai_GetHealthFraction(vars->ai) <= 50.0f) {
                vars->speech.damagedSaid = 1;
                hurt = kWingSpeechHurt[type];
            }
        }
        if (id != -1)
            Speech_Queue(id, 's', delay, 0);
        if (hurt != -1)
            Speech_Queue(hurt, 's', delay, 0);
        break;
    }
    case WINGSAY_OPENING:
        if (vars->speech.openingSaid == 0) {
            if (vars->speech.openingTime == 0.0f) {
                f32 base = g_MissionTime + 5.0f;
                s32 r = crt_rand() & 7;
                vars->speech.openingTime = ((f32)(r)) * 3.5f + base;
            }
            if (vars->speech.openingTime <= g_MissionTime) {
                vars->speech.openingSaid = 1;
                if (type == 0)
                    id = 0x1ea;
                else if (type == 4)
                    id = 0xcc;
                if (id != -1)
                    Speech_Queue(id, 's', delay, SPEECH_F_SUBTITLE | SPEECH_F_IFEMPTY);
            }
        }
        break;
    case WINGSAY_SHOT_DOWN:
        switch (type) {
        case 0: id = crt_rand() % 6 + 0x1fd; break;
        case 1: id = crt_rand() % 5 + 0x1e; break;
        case 2: id = crt_rand() % 3 + 0x260; break;
        case 3: id = 0x9f; break;
        case 4: id = (crt_rand() & 3) + 0xd1; break;
        case 5: id = crt_rand() % 6 + 0x1b8; break;
        case 6: id = 0x47; break;
        }
        if (id != -1)
            Speech_Queue(id, 's', delay, SPEECH_F_SUBTITLE);
        break;
    case WINGSAY_CRASHED:
        if (vars->speech.introSaid == 0) {
            if (vars->speech.introTime == 0.0f) {
                double now = g_MissionTime;
                vars->speech.introTime =
                    ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 32.0f) + now + 3.0));
            }
            if (vars->speech.introTime <= g_MissionTime) {
                vars->speech.introSaid = 1;
                if (type >= 0 && type <= 6)
                    id = kWingSpeechIntro[type];
                if (id != -1)
                    Speech_Queue(id, 's', delay, SPEECH_F_SUBTITLE);
            }
        }
        break;
    }
}
RE_HOOK(0x004B7906, Wingman_PlaySpeech);

static const char kWingFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Wingmen.c";

// 0x004B5AC0: wingman / allied fighter (WingmanKind; models "wmxwng", "wmywng", "wmawng", "wmvwng", "wmspdr", "wmfalc", "tie",
// "t16"). `height` is that of the "zb" locator above the ground. Message 6 nudges the AI sideways away from the sender; message 9
// (the note's kind): 0 speed-up sound, 1 path parameters, 4 flag, 8 change side, 0xb speech; message 0xb reports the
// type 0x27. Always returns 1.
s32 __cdecl Wingman_Handler(GameObj* obj, s16 msg, void* data)
{
    WINGMAN_OBJECT_VARS* wman = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        WingmanActor* a = data;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(WINGMAN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kWingFile, 0x5ac);
        const char* model;
        switch (a->kind) {
        case WINGMAN_Y: model = "wmywng"; break;
        case WINGMAN_A: model = "wmawng"; break;
        case WINGMAN_V: model = "wmvwng"; break;
        case WINGMAN_SPEEDER: model = "wmspdr"; break;
        case WINGMAN_FALCON: model = "wmfalc"; break;
        case WINGMAN_TIE: model = "tie"; break;
        case WINGMAN_T16: model = "t16"; break;
        default: model = "wmxwng"; break;
        }
        wman->inst = Model_CreateInst(model);
        if (wman->inst == NULL)
            Assert_Fail("wman->inst != NULL", kWingFile, 0x5bb);
        wman->actor = a;
        wman->body.frame.pos.x = a->base.hdr.pos.x;
        wman->body.frame.pos.y = a->base.hdr.pos.y;
        wman->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&wman->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        wman->body.vel.z = 0.0f;
        wman->body.vel.y = 0.0f;
        wman->body.vel.x = 0.0f;
        ModelDef* def = wman->inst->def;
        f32 inv = 1.0f / def->radius;
        wman->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &wman->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, wman->body.frame.pos.x, wman->body.frame.pos.y, wman->body.frame.pos.z);
        obj->frame = &wman->body.frame;
        obj->inst = wman->inst;
        // original: draw scale from the actor scale (not from wman->scale)
        wman->radius = def->sphereScale * a->base.scale.x;
        // the original passes `msg != MSG_CREATE ? data : 0` as the init parameter, which is always 0 here
        AiSys_Create(&wman->ai, 0, obj, (void*)Wingman_OnAiReset,
                     ((u16)msg != MSG_CREATE) ? (u8*)data : NULL);
        wman->kind = (u8)a->kind;
        Wingman_SetupGun(wman);
        if (wman->state != WINGMAN_DOWN) {
            const char* pathName = (const char*)a + a->path.name;
            if (pathName[0] != '-') {
                u8* Spline = Actor_Find(pathName);
                if (Spline == NULL)
                    Assert_Fail("Spline != NULL", kWingFile, 0x5e6);
                AiMove_StartPathA(wman->ai, Spline, a->path.speed, a->path.start,
                                  a->path.liftDist, a->path.liftRoll, 0x3fc00000);
                AiMove_SetVariance(wman->ai, a->path.speedVariance, 2.0f, 10.0f);
                wman->state = WINGMAN_FLYING;
            }
            s32 cls = a->side;
            wman->objNode = List_Insert(g_ObjListIds[OBJLIST_SOLID], obj);
            wman->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR_WINGMEN], obj);
            wman->sideNode = List_Insert(g_ObjListIds[cls == SIDE_ENEMY ? OBJLIST_ENEMY_AIR : OBJLIST_FRIEND_AIR], obj);
            List_Insert(g_ObjListIds[OBJLIST_WINGMEN], obj);   // the id is not kept
            if (a->inRadarList != 0)
                wman->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(cls)], obj);
            else
                wman->radarNode = NODE_NIL;
            EngineSoundParams es;
            es.craftId = obj->id;
            es.craftType = wman->kind + 9;
            wman->engineObj = Obj_Create((void*)EngineSound_Handler, &es, OBJF_SMALL_MEM, 0x64);
        } else {
            List_Insert(g_ObjListIds[OBJLIST_RADAR_WINGMEN], obj);
            wman->engineObj = NODE_NIL;
        }
        switch (wman->kind) {
        case WINGMAN_X: wman->shadow = Shadow_Create(0.25f, 0.25f, SHADOW_X_WING); break;
        case WINGMAN_Y: wman->shadow = Shadow_Create(0.15f, 0.3f, SHADOW_Y_WING); break;
        case WINGMAN_A: wman->shadow = Shadow_Create(0.125f, 0.125f, SHADOW_A_WING); break;
        case WINGMAN_V: wman->shadow = Shadow_Create(0.2f, 0.15f, SHADOW_V_WING); break;
        case WINGMAN_SPEEDER: wman->shadow = Shadow_Create(0.125f, 0.125f, SHADOW_SPEEDER); break;
        case WINGMAN_FALCON: wman->shadow = NULL; break;
        case WINGMAN_TIE: wman->shadow = NULL; break;
        case WINGMAN_T16: wman->shadow = Shadow_Create(0.25f, 0.25f, SHADOW_T16); break;
        default: break;
        }
        wman->farTicks = 0;
        break;
    }
    case MSG_DESTROY: {
        WingmanActor* a = wman->actor;
        Wingman_StopLoopSfx(wman);
        if (wman->shadow != NULL)
            gsys_free(wman->shadow);
        Ai_OnDestroyed(wman->ai, 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&wman->ai);
        Model_FreeInst(wman->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        WingmanActor* a = wman->actor;
        // removed by the script: a game flag that must be set / a counter that must reach its limit
        if ((a->base.ValidateFlag != 0 && g_ScriptFlags[a->base.ValidateFlag] == 0) ||
            (a->base.ValidateCounter != 0 && g_GameCounters[a->base.ValidateCounter] < a->base.removeLimit)) {
            Obj_Delete(obj->id);
            return 1;
        }
        L3d_CheckZone(&wman->body, dt, a->base.zones);
        switch (wman->state) {
        case WINGMAN_FLYING:
            AiMove_Update(wman->ai, dt);
            if (wman->kind == WINGMAN_X)
                Wingman_UpdateBank(wman, dt);
            Frame_ToMatrix(&wman->inst->nodes[0].local, &wman->body.frame,
                           wman->scale);
            Ai_SelectTarget(wman->ai, a->targetMode1, a->targetMode2, dt);
            if (Ai_TargetInPlayerRange(wman->ai) == 1)
                Ai_UpdateGun(wman->ai, dt, 0, 0);
            Wingman_PlaySpeech(wman, *(s32*)data, WINGSAY_OPENING);
            break;
        case WINGMAN_FALLING:
        case WINGMAN_SLIDING:
            Wingman_UpdateMove(wman, dt);
            break;
        case WINGMAN_DOWN:
            Wingman_PlaySpeech(wman, *(s32*)data, WINGSAY_CRASHED);
            break;
        default: break;
        }
        if (a->removeWhenFar != 0) {
            if (wman->state == WINGMAN_FLYING || wman->state == WINGMAN_DOWN) {
                if (L3d_IsNearViewer(&wman->body.frame.pos) != 0) {
                    wman->farTicks = 0;
                } else {
                    wman->farTicks = (u8)wman->farTicks + g_FrameTicks;
                    if (wman->farTicks > 0x14) {
                        Obj_Delete(obj->id);
                        return 1;
                    }
                }
                Ai_DeleteIfOwned(wman->ai);
            }
        } else {
            wman->farTicks = 0;
            Ai_DeleteIfOwned(wman->ai);
        }
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        Model_Draw(args->view, wman->inst, &wman->body.frame, wman->radius);
        if (wman->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &wman->body.frame, wman->shadow);
        break;
    }
    case MSG_CONTACT: {
        // data: u16 id of the other object; the AI gets a half-length push away from it
        u16* d = (u16*)data;
        if (*d != NODE_NIL) {
            ObjFrame* other = Obj_GetFrame(*d);
            HalVec3 away = {wman->body.frame.pos.x - other->pos.x, wman->body.frame.pos.y - other->pos.y,
                            wman->body.frame.pos.z - other->pos.z};
            f32 len = hal_VecLength(&away);
            if (len > 0.0f) {
                away.x = away.x / len * 0.5f;
                away.y = away.y / len * 0.5f;
                away.z = away.z / len * 0.5f;
                AiMove_RandomOffset(wman->ai, &away);
            }
        }
        wman->dodging = 1;
        Wingman_PlaySfx_3e(&wman->body.frame.pos);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = wman->ai;
        if (Ai_GetHealth(ai) > 0) {
            WingmanActor* a;
            Sfx_SpawnImpactByType((u8*)hit);
            if (wman->dodging == 0)
                Wingman_PlaySfx_1b(&wman->body.frame.pos);
            wman->dodging = 0;
            if (hit->sourceId != -1 && hit->shooterId != (u16)Player_GetObjId(0))
                Wingman_PlaySpeech(wman, 0, WINGSAY_CHATTER);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                ObjFrame locator;
                a = wman->actor;
                Model_GetLocator(wman->inst, "zb", 0, &locator, NULL, 0);
                wman->height = locator.pos.y - wman->body.frame.pos.y;
                wman->state = WINGMAN_FALLING;
                Wingman_PlaySpeech(wman, 0, WINGSAY_SHOT_DOWN);
                Wingman_SpawnEffects(wman);
                Node_Remove(wman->objNode, obj);
                Node_Remove(wman->targetNode, obj);
                Node_Remove(wman->sideNode, obj);
                if (wman->radarNode != NODE_NIL)
                    Node_Remove(wman->radarNode, obj);
                List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case MSG_FORWARD_HIT:
        Ai_ForwardHit(obj, data);
        break;
    case MSG_NOTE: {
        ActorNote* note = data;
        AiRec* ai = wman->ai;
        switch ((s8)note->kind) {
        case NOTE_USER:
            if (note->User.what == 2 && wman->kind == WINGMAN_X) {
                if ((s32)note->User.param1 == 0) {
                    wman->wingRate = -1.0f;
                    Obj_PlaySfx3D(&wman->body.frame.pos, 20.0f, 0.0f, 0x20, 0x5a, 0);
                } else {
                    wman->wingRate = 1.0f;
                    Obj_PlaySfx3D(&wman->body.frame.pos, 20.0f, 0.0f, 0x1f, 0x5a, 0);
                }
            }
            break;
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_WEAPON:
            wman->weapon = note->weapon;
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = note->side;
                Node_Remove(wman->targetNode, obj);
                wman->targetNode = List_Insert(g_ObjListIds[OBJLIST_RADAR(side)], obj);
                Node_Remove(wman->sideNode, obj);
                wman->sideNode = List_Insert(g_ObjListIds[OBJLIST_GROUND(side)], obj);
                if (wman->radarNode != NODE_NIL) {
                    Node_Remove(wman->radarNode, obj);
                    if (wman->actor->inRadarList != 0)
                        wman->radarNode = List_Insert(g_ObjListIds[OBJLIST_MARKED(side)], obj);
                }
                Ai_SetMode(ai, (s16)side);
            }
            break;
        case NOTE_PLAYER_HIT:
            Wingman_PlaySpeech(wman, 0, WINGSAY_PLAYER_HIT);
            break;
        default: break;
        }
        break;
    }
    case MSG_QUERY:
        ((ActorQuery*)data)->type = ACTORTYPE_WINGMAN;
        return 1;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004B5AC0, Wingman_Handler);
