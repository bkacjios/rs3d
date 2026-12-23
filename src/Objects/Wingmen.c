// Object type Wingman (original src/Objects/Wingmen.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Flyers.h"
#include "main/viewport.h"
#include "main/frame_step.h"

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
__attribute__((noinline)) void __cdecl Wingman_StopLoopSfx(WingmanVars* vars)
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
u8 __cdecl Wingman_PlaySfx_46_47(WingmanVars* vars, ObjFrame* frame, s32 arg3, s32 kind)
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
        case 2:
            Ai_FireWeapon(ai, 10, frame, NULL, 0, 6.0f, delay);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        case 3: {
            ShellInit init;
            init.type = 0;
            init.leader = AiGroup_GetLeader(ai);
            init.life = 0.0f;
            init.p8 = 10.0f;
            init.pC = 6.0f;
            init.minusOne = -1.0f;
            init.mode = 0;
            u16 shot = Ai_FireWeapon(ai, 10, frame, NULL, 1, 6.0f, 0.0f);
            if (shot != 0xffff)
                msg_SendToList(shot, 10, &init);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        }
        case 4:
            Ai_FireWeapon(ai, 8, frame, NULL, 0, 0.0f, 0.0f);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x47, 0x78, 0);
            break;
        case 5:
            Ai_FireWeapon(ai, 0xd, frame, NULL, 1, 6.0f, delay);
            Obj_PlaySfx3D(pos, 18.0f, 0.2f, 0x46, 0x78, 0);
            break;
        default:
            Ai_FireWeapon(ai, kind != 1 ? 0 : 12, frame, kWingSpread[vars->kind], 1, kWingGunRange, delay);
            break;
        }
    }
    return fired;
}
RE_HOOK(0x004B6FFB, Wingman_PlaySfx_46_47);

// Locator + fire shared by the callbacks; `sfx` plays when it fired.
static u8 Wingman_FireFrom(WingmanVars* vars, const char* locator, s32 sub)
{
    ObjFrame frame;
    Model_GetLocator(vars->inst, ((char*)(locator)), sub, &frame, NULL, 0);
    return Wingman_PlaySfx_46_47(vars, &frame, 0, vars->weapon);
}
static void Wingman_ShotSfx(WingmanVars* vars, u16 id, u8 maxVol, u8 minVol)
{
    Obj_PlaySfx3D(&vars->body.frame.pos, 20.0f, 0.2f, id, maxVol, minVol);
}

// 0x004B6E36: gun callback A (types 0): barrels "a","a","b","b" (subs 0,1,0,1) in turn, or "scnd" alternating for kinds 2/3.
s32 __cdecl Wingman_GunCallback_A(GameObj* obj)
{
    WingmanVars* vars = obj->mem;
    const char* name = NULL;
    s32 sub = 0;
    u8 kind = vars->weapon;
    if (kind < 2 || (kind > 3 && kind != 5)) {
        switch (vars->barrel) {
        case 0: name = "a"; sub = 0; break;
        case 1: name = "a"; sub = 1; break;
        case 2: name = "b"; sub = 0; break;
        case 3: name = "b"; sub = 1; break;
        }
        vars->barrel = (vars->barrel + 1) & 3;
        if (Wingman_FireFrom(vars, name, sub) == 1) {
            if (vars->weapon == 1)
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
    WingmanVars* vars = obj->mem;
    u8 kind = vars->weapon;
    if (kind == 1) {
        const char* name = NULL;
        if (vars->barrel == 0)
            name = "scnd";
        if (Wingman_FireFrom(vars, name, 0) == 1)
            Wingman_ShotSfx(vars, 0x34, 0x78, 0x3c);
    } else if (kind == 4) {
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
    WingmanVars* vars = obj->mem;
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
    WingmanVars* vars = obj->mem;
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
    WingmanVars* vars = obj->mem;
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
    WingmanVars* vars = obj->mem;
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
    WingmanVars* vars = obj->mem;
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
__attribute__((noinline)) void __cdecl Wingman_SetupGun(WingmanVars* vars)
{
    WingmanActor* a = vars->actor;
    vars->barrel = 0;
    vars->unk_5f = 0;
    u8 type = vars->kind;
    void* cb;
    switch (type) {
    case 0: cb = (void*)Wingman_GunCallback_A; break;
    case 1: cb = (void*)Wingman_AimGun; break;
    case 2: cb = (void*)Wingman_GunCallback_B; break;
    case 3: cb = (void*)Wingman_GunCallback_C; break;
    case 4: cb = (void*)Wingman_GunCallback_D; break;
    case 5: cb = (void*)Wingman_GunCallback_E; break;
    case 6: cb = (void*)Wingman_ReturnTrue; break;
    case 7: cb = (void*)Wingman_GunCallback_F; break;
    default: return;
    }
    Ai_SetupGun(vars->ai, a->gunPeriod, a->gunPause, a->gunShots, a->gunVariance, cb, 0,
                RE_ARRAY(0x006002E8, f32)[type], 15.0f, 0);
}
RE_HOOK(0x004B6ABE, Wingman_SetupGun);

// 0x004B6930: AI reset. No health: WINGMAN_DOWN, and the intro line counts as said. Otherwise the wander/mode are set up. An
// X-wing (the actor's kind 0) also looks up its two wing nodes "wngrot_a" / "wngrot_b"; its wings start open (wingAngle 10,
// wingPhase 1) when the actor's wingsOpen is set.
__attribute__((noinline)) void __cdecl Wingman_OnAiReset(GameObj* obj)
{
    WingmanVars* vars = obj->mem;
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
    vars->weapon = 0;
    vars->dodging = 0;
    if (a->kind == 0) {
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
__attribute__((noinline)) void __cdecl Wingman_UpdateBank(WingmanVars* vars, f32 dt)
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
__attribute__((noinline)) s32 __cdecl Wingman_UpdateMove(WingmanVars* vars, f32 dt)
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
                vars->engineObj = 0xffff;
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

// 0x004B80F4: smoke trail of a crippled wingman: three emitters attached to the AI's object (ai->objId) just behind
// the nose: dark smoke, light smoke and a short upward puff.
__attribute__((noinline)) void __cdecl Wingman_SpawnEffects(WingmanVars* vars)
{
    u16 attachTo = vars->ai->objId;
    f32 offset[3] = {0.0f, 0.05f, -0.2f};
    ObjEmitterParams p;
    // 1: big dark smoke
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 0xc;
    p.numFrames = 2;
    p.colors = (u32*)g_ParticleColors;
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
    p.meshFlags |= 0x9000000;
    p.rate = 20.0f;
    p.life = 1.2f;
    p.maxParticles = 0x50;
    Particle_AttachEmitter(Particle_CreateEmitter(&p), attachTo, offset, 0.0f);
    // 2: small smoke
    Particle_InitParams(&p, vars, 0);
    p.frames = g_ParticleSprites + 6;
    p.numFrames = 6;
    p.colors = (u32*)g_ParticleColors;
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
    p.colors = (u32*)g_ParticleColors;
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

#define g_WingMissionTime RE_GLOBAL(0x00704268, f32)   // seconds since the mission start
// Speech ids by the actor's pilot, 0..6: first call, repeat call, "badly damaged".
static const s32 kWingSpeechFirst[7] = {0x1e4, 0x26, 0x257, 0x96, 0xbc, 0x1af, 0x3b};
static const s32 kWingSpeechRepeat[7] = {0x221, 0x23, 0x254, 0x93, 0xb5, 0x1ac, 0x3e};
static const s32 kWingSpeechHurt[7] = {0x1ee, 0x29, 0x25a, 0x99, 0xcb, 0x1b2, 0x41};
static const s32 kWingSpeechIntro[7] = {0x1e7, 0x24, 0x255, 0x94, 0xbb, 0x1ad, 0x3c};

// 0x004B7906: chatter of a wingman (not while a cutscene runs, and never pilot 7). `what` 0 = in-flight lines: the first
// call speaks, once more after 30 s, then every 1e6 s (effectively never again); once the health is down to 50 percent a
// "damaged" line plays. 2 = a delayed (5 s + 0..7 * 3.5 s) opening line for pilots 0 and 4. 3 = a random acknowledgement per
// pilot. 4 = one delayed (3 s + |noise|) intro line per wingman (speech.introSaid).
__attribute__((noinline)) void __cdecl Wingman_PlaySpeech(WingmanVars* vars, s32 arg2, s32 what)
{
    (void)arg2;
    if (g_LoopMode != 0)
        return;
    s32 type = vars->actor->pilot;
    if (type == 7)
        return;
    f32* chatterTime = &vars->speech.chatterTime;
    f32 delay = 0.0f;
    s32 id = -1;
    switch (what) {
    case 0: {
        s32 hurt = -1;
        if (type >= 0 && type <= 6) {
            if (*chatterTime == 0.0f) {
                *chatterTime = g_WingMissionTime;
                vars->speech.chatterPause = 30.0f;
                id = kWingSpeechFirst[type];
            } else if (vars->speech.chatterPause <= g_WingMissionTime - *chatterTime) {
                *chatterTime = g_WingMissionTime;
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
    case 2:
        if (vars->speech.openingSaid == 0) {
            if (vars->speech.openingTime == 0.0f) {
                f32 base = g_WingMissionTime + 5.0f;
                s32 r = crt_rand() & 7;
                vars->speech.openingTime = ((f32)(r)) * 3.5f + base;
            }
            if (vars->speech.openingTime <= g_WingMissionTime) {
                vars->speech.openingSaid = 1;
                if (type == 0)
                    id = 0x1ea;
                else if (type == 4)
                    id = 0xcc;
                if (id != -1)
                    Speech_Queue(id, 's', delay, 9);
            }
        }
        break;
    case 3:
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
            Speech_Queue(id, 's', delay, 1);
        break;
    case 4:
        if (vars->speech.introSaid == 0) {
            if (vars->speech.introTime == 0.0f) {
                double now = g_WingMissionTime;
                vars->speech.introTime =
                    ((f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 32.0f) + now + 3.0));
            }
            if (vars->speech.introTime <= g_WingMissionTime) {
                vars->speech.introSaid = 1;
                if (type >= 0 && type <= 6)
                    id = kWingSpeechIntro[type];
                if (id != -1)
                    Speech_Queue(id, 's', delay, 1);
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
    WingmanVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        WingmanActor* a = data;
        if (obj->flags & OBJF_SMALL_MEM)
            Assert_Fail("sizeof(WINGMAN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kWingFile, 0x5ac);
        const char* model;
        switch (a->kind) {
        case 1: model = "wmywng"; break;
        case 2: model = "wmawng"; break;
        case 3: model = "wmvwng"; break;
        case 4: model = "wmspdr"; break;
        case 5: model = "wmfalc"; break;
        case 6: model = "tie"; break;
        case 7: model = "t16"; break;
        default: model = "wmxwng"; break;
        }
        vars->inst = Model_CreateInst(model);
        if (vars->inst == NULL)
            Assert_Fail("wman->inst != NULL", kWingFile, 0x5bb);
        vars->actor = a;
        vars->body.frame.pos.x = a->base.hdr.pos.x;
        vars->body.frame.pos.y = a->base.hdr.pos.y;
        vars->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&vars->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        vars->body.vel.z = 0.0f;
        vars->body.vel.y = 0.0f;
        vars->body.vel.x = 0.0f;
        ModelDef* def = vars->inst->def;
        f32 inv = 1.0f / def->radius;
        vars->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &vars->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, vars->body.frame.pos.x, vars->body.frame.pos.y, vars->body.frame.pos.z);
        obj->frame = &vars->body.frame;
        obj->inst = vars->inst;
        // original: draw scale from the actor scale (not from vars->scale)
        vars->radius = def->sphereScale * a->base.scale.x;
        // the original passes `msg != MSG_CREATE ? data : 0` as the init parameter, which is always 0 here
        AiSys_Create(&vars->ai, 0, obj, (void*)Wingman_OnAiReset,
                     ((u16)msg != MSG_CREATE) ? (u8*)data : NULL);
        vars->kind = (u8)a->kind;
        Wingman_SetupGun(vars);
        if (vars->state != WINGMAN_DOWN) {
            const char* pathName = (const char*)a + a->path.name;
            if (pathName[0] != '-') {
                u8* spline = Actor_Find(pathName);
                if (spline == NULL)
                    Assert_Fail("Spline != NULL", kWingFile, 0x5e6);
                AiMove_StartPathA(vars->ai, spline, a->path.speed, a->path.start,
                                  a->path.liftDist, a->path.liftRoll, 0x3fc00000);
                AiMove_SetVariance(vars->ai, a->path.speedVariance, 2.0f, 10.0f);
                vars->state = WINGMAN_FLYING;
            }
            s32 cls = a->side;
            vars->objNode = List_Insert(g_ObjLists[0xe], obj);
            vars->targetNode = List_Insert(g_ObjLists[0x12], obj);
            vars->sideNode = List_Insert(g_ObjLists[cls == 1 ? 5 : 0], obj);
            List_Insert(g_ObjLists[0xf], obj);   // the id is not kept
            if (a->inRadarList != 0)
                vars->radarNode = List_Insert(g_ObjLists[0xd - (cls != 1)], obj);
            else
                vars->radarNode = 0xffff;
            EngineSoundParams es;
            es.craftId = obj->id;
            es.craftType = vars->kind + 9;
            vars->engineObj = Obj_Create((void*)EngineSound_Handler, &es, OBJF_SMALL_MEM, 0x64);
        } else {
            List_Insert(g_ObjLists[0x12], obj);
            vars->engineObj = 0xffff;
        }
        switch (vars->kind) {
        case WINGMAN_X: vars->shadow = Shadow_Create(0.25f, 0.25f, 2); break;
        case WINGMAN_Y: vars->shadow = Shadow_Create(0.15f, 0.3f, 3); break;
        case WINGMAN_A: vars->shadow = Shadow_Create(0.125f, 0.125f, 0); break;
        case WINGMAN_V: vars->shadow = Shadow_Create(0.2f, 0.15f, 1); break;
        case WINGMAN_SPEEDER: vars->shadow = Shadow_Create(0.125f, 0.125f, 4); break;
        case WINGMAN_FALCON: vars->shadow = NULL; break;
        case WINGMAN_TIE: vars->shadow = NULL; break;
        case WINGMAN_T16: vars->shadow = Shadow_Create(0.25f, 0.25f, 6); break;
        default: break;
        }
        vars->farTicks = 0;
        break;
    }
    case MSG_DESTROY: {
        WingmanActor* a = vars->actor;
        Wingman_StopLoopSfx(vars);
        if (vars->shadow != NULL)
            gsys_free(vars->shadow);
        Ai_OnDestroyed(vars->ai, 0, a, 0, &a->base.destroyed.counter);
        AiSys_Destroy(&vars->ai);
        Model_FreeInst(vars->inst);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        WingmanActor* a = vars->actor;
        // removed by the script: a game flag that must be set / a counter that must reach its limit
        if ((a->base.removeFlag != 0 && g_GameFlags[a->base.removeFlag] == 0) ||
            (a->base.removeCounter != 0 && g_GameCounters[a->base.removeCounter] < a->base.removeLimit)) {
            Obj_Delete(obj->id);
            return 1;
        }
        L3d_CheckZone(&vars->body, dt, a->base.zones);
        switch (vars->state) {
        case WINGMAN_FLYING:
            AiMove_Update(vars->ai, dt);
            if (vars->kind == WINGMAN_X)
                Wingman_UpdateBank(vars, dt);
            Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame,
                           vars->scale);
            Ai_SelectTarget(vars->ai, a->targetMode1, a->targetMode2, dt);
            if (Ai_TargetInPlayerRange(vars->ai) == 1)
                Ai_UpdateGun(vars->ai, dt, 0, 0);
            Wingman_PlaySpeech(vars, *(s32*)data, 2);
            break;
        case WINGMAN_FALLING:
        case WINGMAN_SLIDING:
            Wingman_UpdateMove(vars, dt);
            break;
        case WINGMAN_DOWN:
            Wingman_PlaySpeech(vars, *(s32*)data, 4);
            break;
        default: break;
        }
        if (a->removeWhenFar != 0) {
            if (vars->state == WINGMAN_FLYING || vars->state == WINGMAN_DOWN) {
                if (L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
                    vars->farTicks = 0;
                } else {
                    vars->farTicks = (u8)vars->farTicks + g_FrameTicks;
                    if (vars->farTicks > 0x14) {
                        Obj_Delete(obj->id);
                        return 1;
                    }
                }
                Ai_DeleteIfOwned(vars->ai);
            }
        } else {
            vars->farTicks = 0;
            Ai_DeleteIfOwned(vars->ai);
        }
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius);
        if (vars->shadow != NULL)
            Shadow_Draw(args->drawList[VPLIST_SECOND], args->view, &vars->body.frame, vars->shadow);
        break;
    }
    case 6: {
        // data: u16 id of the other object; the AI gets a half-length push away from it
        u16* d = (u16*)data;
        if (*d != 0xffff) {
            ObjFrame* other = Obj_GetFrame(*d);
            HalVec3 away = {vars->body.frame.pos.x - other->pos.x, vars->body.frame.pos.y - other->pos.y,
                            vars->body.frame.pos.z - other->pos.z};
            f32 len = hal_VecLength(&away);
            if (len > 0.0f) {
                away.x = away.x / len * 0.5f;
                away.y = away.y / len * 0.5f;
                away.z = away.z / len * 0.5f;
                AiMove_RandomOffset(vars->ai, &away);
            }
        }
        vars->dodging = 1;
        Wingman_PlaySfx_3e(&vars->body.frame.pos);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = data;
        AiRec* ai = vars->ai;
        if (Ai_GetHealth(ai) > 0) {
            WingmanActor* a;
            Sfx_SpawnImpactByType((u8*)hit);
            if (vars->dodging == 0)
                Wingman_PlaySfx_1b(&vars->body.frame.pos);
            vars->dodging = 0;
            if (hit->sourceId != -1 && hit->shooterId != (u16)Player_GetObjId(0))
                Wingman_PlaySpeech(vars, 0, 0);
            if (Ai_SubHealth(ai, hit->damage) <= 0) {
                ObjFrame locator;
                a = vars->actor;
                Model_GetLocator(vars->inst, "zb", 0, &locator, NULL, 0);
                vars->height = locator.pos.y - vars->body.frame.pos.y;
                vars->state = WINGMAN_FALLING;
                Wingman_PlaySpeech(vars, 0, 3);
                Wingman_SpawnEffects(vars);
                Node_Remove(vars->objNode, obj);
                Node_Remove(vars->targetNode, obj);
                Node_Remove(vars->sideNode, obj);
                if (vars->radarNode != 0xffff)
                    Node_Remove(vars->radarNode, obj);
                List_Insert(g_ObjLists[10], obj);
                Actor_ApplyEvent(&a->base.destroyed);
                Ai_CountMode1(obj);
                Obj_SetFlag10(obj);
            }
        }
        if (hit->sourceId != -1)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    case 9: {
        ActorNote* note = data;
        AiRec* ai = vars->ai;
        switch ((s8)note->kind) {
        case NOTE_USER:
            if (note->user.what == 2 && vars->kind == WINGMAN_X) {
                if ((s32)note->user.param1 == 0) {
                    vars->wingRate = -1.0f;
                    Obj_PlaySfx3D(&vars->body.frame.pos, 20.0f, 0.0f, 0x20, 0x5a, 0);
                } else {
                    vars->wingRate = 1.0f;
                    Obj_PlaySfx3D(&vars->body.frame.pos, 20.0f, 0.0f, 0x1f, 0x5a, 0);
                }
            }
            break;
        case NOTE_PATH_WAIT:
            AiMove_SetPathParams(ai, note->wait.waitTime, note->wait.flag, note->wait.flagValue, note->wait.counter, note->wait.count);
            break;
        case NOTE_WEAPON:
            vars->weapon = note->weapon;
            break;
        case NOTE_SIDE:
            if (Ai_GetHealth(ai) > 0) {
                u32 side = note->side;
                Node_Remove(vars->targetNode, obj);
                vars->targetNode = List_Insert(g_ObjLists[0x17 - (side != 1)], obj);
                Node_Remove(vars->sideNode, obj);
                vars->sideNode = List_Insert(g_ObjLists[7 + 2 * (side != 1)], obj);
                if (vars->radarNode != 0xffff) {
                    Node_Remove(vars->radarNode, obj);
                    if (vars->actor->inRadarList != 0)
                        vars->radarNode = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
                }
                Ai_SetMode(ai, (s16)side);
            }
            break;
        case 0xb:
            Wingman_PlaySpeech(vars, 0, 5);
            break;
        default: break;
        }
        break;
    }
    case 0xb:
        ((ActorQuery*)data)->type = 0x27;
        return 1;
    default: break;
    }
    return 1;
}
RE_HOOK(0x004B5AC0, Wingman_Handler);
