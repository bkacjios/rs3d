// Object type Devastator (original src/Objects/WorldDevastator.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "missions/objects.h"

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

// 0x004BF088: hit flash timer (+0x98) and its ramp (+0x9c)
void __cdecl Devastator_UpdateTimers(void* vars, f32 dt)
{
    Obj_StepFlashTimer(&VarAt(f32, vars, 0x98), &VarAt(f32, vars, 0x9c), dt);
}
RE_HOOK(0x004BF088, Devastator_UpdateTimers);

// 0x004BEFDB: formation following (pitch +0x90, yaw +0x8c); returns 1 when the group code moved the ship
u8 __cdecl Devastator_UpdateFollowLeader(void* vars)
{
    u8 followed = 0;
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1) {
        u8 saved[0x30];
        memcpy(saved, vars, sizeof saved);
        Obj_TiltFrameForFollow(vars, saved, VarAt(f32, vars, 0x90), VarAt(f32, vars, 0x8c));
        if (AiGroup_UpdateFollow(VarAt(void*, vars, 0x38)) == 1)
            followed = 1;
        memcpy(vars, saved, sizeof saved);
    }
    return followed;
}
RE_HOOK(0x004BEFDB, Devastator_UpdateFollowLeader);

// 0x004BB7E2: two one-shot sounds at once (0x75 and 0x77)
void __cdecl Devastator_PlaySfx_75_77(void* vars)
{
    HalVec3* pos = ((HalVec3*)(vars));
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x75, 0x7f, 0x64);
    Obj_PlaySfx3D(pos, 25.0f, 0.8f, 0x77, 0x7f, 0x64);
}
RE_HOOK(0x004BB7E2, Devastator_PlaySfx_75_77);

// 0x004BAC53: hover bob (phase +0x54, rate +0x58, amplitude actor +0xa4)
void __cdecl Devastator_UpdateSpin(void* vars, f32 dt) { Obj_UpdateHoverSpin(vars, dt, 0x54, 0x58, 0xa4); }
RE_HOOK(0x004BAC53, Devastator_UpdateSpin);

// 0x004B8B60: level reset hook, clears the type's static state byte
#define g_DevastatorLevelState RE_GLOBAL(0x0064C400, u8)
void __cdecl Devastator_ResetLevel() { g_DevastatorLevelState = 0; }
RE_HOOK(0x004B8B60, Devastator_ResetLevel);

// ---- round 11: the Devastator (star destroyer) internals ------------------------------------------------------------
// Vars of the main hull (the first six are the shared ObjVarsHeader): +0x00 frame, +0x24 velocity, +0x30 model, +0x34 actor
// record, +0x38 AI; +0x54 hover phase / +0x58 rate, +0x64 / +0x68 damage tilt timing, +0x84 scale, +0x8c / +0x90 body
// yaw / pitch, +0xa4 gun kind (s16, row of the table at 0x6004B4), +0xe8..+0xf4 hull health copies, +0x1b2 state,
// +0x1f8 saved frame (0x30 bytes), +0x228..+0x2b4 four particle force records, +0x2b8 debris spawn timer.
static const char kDevFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\WorldDevastator.c";
RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, Player_GetFrame, (s32 player));
RE_FUNC(0x0047337B, void, __cdecl, Particle_AddForce, (s16 id, void* force));
#define g_ParticleColorsDev RE_GLOBAL(0x00704CC8, u32*)

// One row (0x3c bytes) per gun kind (vars +0xa4), table at 0x6004B4. The kinds are the five gun layouts of the hull
// (0 and 2 twin guns, 1 / 3 single mounts, 4 the heavy turret); the rows hold the aim point offset, the shot spread,
// the shot speed, the yaw / pitch limits of the body turn and three node names (never read by the code ported here).
typedef struct DevastatorKind DevastatorKind;
struct DevastatorKind {
    f32 aimOffset[3];   // +0x00 added (times the scale +0x84) to the leader direction in UpdateMove
    f32 spread[3];      // +0x0c shot spread given to Ai_FireWeapon
    f32 shotSpeed;      // +0x18 shot speed (steering lead and Ai_FireWeapon)
    f32 yawLo, yawHi;   // +0x1c / +0x20 body yaw limits (degrees)
    f32 pitchLo, pitchHi;   // +0x24 / +0x28
    f32 unk2c;          // +0x2c
    const char* names[3];   // +0x30
};
_Static_assert(sizeof(DevastatorKind) == 0x3c, "DevastatorKind");
#define g_DevKinds RE_ARRAY(0x006004B4, DevastatorKind)
#define DevKind(vars) (&g_DevKinds[VarAt(s16, (vars), 0xa4)])

void __cdecl Devastator_SpawnEffects_A(void* vars);
void __cdecl Devastator_SpawnEffects_B(void* vars);
void __cdecl Devastator_SpawnEffects_C(void* vars);

// 0x004BAD35: tractor pull. The player is pushed toward the nozzle locator "vacu0" while inside its cone (dot of the nozzle
// direction with the direction to the player above +0xdc) and nearer than the range +0xe0; the force grows with depth.
__attribute__((noinline)) void __cdecl Devastator_UpdateVacuumPull(void* vars)
{
    ObjFrame nozzle;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("vacu0")), 0, &nozzle, NULL, 0);
    ObjFrame* player = Player_GetFrame(0);
    HalVec3 toPlayer;
    toPlayer.x = player->pos.x - nozzle.pos.x;
    toPlayer.y = player->pos.y - nozzle.pos.y;
    toPlayer.z = player->pos.z - nozzle.pos.z;
    volatile f32 dist = hal_VecNormalize(&toPlayer);
    volatile f32 dot = hal_VecDot(&nozzle.fwd, &toPlayer);
    if (dot > VarAt(f32, vars, 0xdc) && !(dist >= VarAt(f32, vars, 0xe0))) {
        volatile f32 depth = VarAt(f32, vars, 0xe0) - dist;
        volatile f32 pull = depth * VarAt(f32, vars, 0xe4);
        // (the original negates the unrounded product and multiplies by the rounded copy)
        f32 force = -(depth * VarAt(f32, vars, 0xe4)) * pull;
        pull = force;
        toPlayer.x = toPlayer.x * pull;
        toPlayer.y = toPlayer.y * pull;
        toPlayer.z = toPlayer.z * pull;
        Craft_SetKnockback(0, &toPlayer.x);
    }
}
RE_HOOK(0x004BAD35, Devastator_UpdateVacuumPull);

// 0x004BBB40: damage tilt. The up vector (+0x18) turns back toward (0, 1, 0) about the axis +0x90 by at most
// 3 * dt degrees (quaternion at +0x70, the forward vector follows), then the dip +0x44 eases from +0x40 toward the rest
// value +0x48 (0.33 per second of the difference).
__attribute__((noinline)) void __cdecl Devastator_UpdateTilt(void* vars, f32 dt)
{
    HalVec3 worldUp = {0.0f, 1.0f, 0.0f};
    volatile f32 cosAngle = hal_VecDot(&worldUp, (HalVec3*)((u8*)vars + 0x18));
    if (!(cosAngle >= 0.9996f)) {
        hal_VecCross((HalVec3*)((u8*)vars + 0x90), (HalVec3*)((u8*)vars + 0x18), &worldUp);
        if (hal_VecLength((HalVec3*)((u8*)vars + 0x90)) > 1e-05f) {
            volatile f32 angle = Math_Acos(cosAngle) * 57.29578f;
            if (!(3.0f * dt >= angle))
                angle = 3.0f * dt;
            hal_QuatFromAxisAngle((HalQuat*)((u8*)vars + 0x70), (HalVec3*)((u8*)vars + 0x90), angle);
            HalVec3 r;
            hal_QuatRotateVector((HalQuat*)((u8*)vars + 0x70), (HalVec3*)((u8*)vars + 0xc), &r);
            VarAt(HalVec3, vars, 0xc) = r;
            hal_QuatRotateVector((HalQuat*)((u8*)vars + 0x70), (HalVec3*)((u8*)vars + 0x18), &r);
            VarAt(HalVec3, vars, 0x18) = r;
            Frame_Orthonormalize((ObjFrame*)vars);
            VarAt(f32, vars, 0x44) = VarAt(f32, vars, 0x44) - (VarAt(f32, vars, 0x40) - VarAt(f32, vars, 0x48)) * dt * 0.33f;
            if (!(VarAt(f32, vars, 0x44) >= VarAt(f32, vars, 0x48)))   // (also taken for NaN: test ah,1 / je)
                VarAt(u32, vars, 0x44) = VarAt(u32, vars, 0x48);
        }
    }
}
RE_HOOK(0x004BBB40, Devastator_UpdateTilt);

// 0x004BB603: a falling wreck piece. The frame (restored from the copy at +0x1f8 first and saved back at the end) is
// moved by gravity 0.7 and the velocity; on touching the ground (height <= y) the piece lands: state 3, tilt dip
// +0x44 = +0x40 / rest +0x48 = 0.9 * +0x40, the four attached effect objects (u16 ids at +0x114) are deleted, a message 5
// (hit, kind 7) goes to the up to +0x1b4 objects at +0x1b6, and the two effect spawners run.
__attribute__((noinline)) void __cdecl Devastator_UpdateDebrisFall(void* vars, f32 dt)
{
    hal_MemCopy(vars, (u8*)vars + 0x1f8, 0x30);
    VarAt(volatile f32, vars, 0x28) = 0.7f * dt + VarAt(f32, vars, 0x28);
    VarAt(f32, vars, 0) = VarAt(f32, vars, 0x24) * dt + VarAt(f32, vars, 0);
    VarAt(f32, vars, 4) = VarAt(f32, vars, 0x28) * dt + VarAt(f32, vars, 4);
    VarAt(f32, vars, 8) = VarAt(f32, vars, 0x2c) * dt + VarAt(f32, vars, 8);
    volatile f32 ground = World_GetHeight(VarAt(f32, vars, 0), VarAt(f32, vars, 8), g_HeightCache, NULL);
    if (!(ground > VarAt(f32, vars, 4))) {   // (also taken for NaN: test ah,0x41 / je)
        VarAt(u32, vars, 4) = *(u32*)&ground;
        VarAt(u16, vars, 0x1b2) = 3;
        VarAt(f32, vars, 0x44) = VarAt(f32, vars, 0x40);
        VarAt(f32, vars, 0x48) = VarAt(f32, vars, 0x40) * 0.9f;
        for (s32 i = 0; i < 4; i++) {
            if (VarAt(u16, vars, 0x114 + i * 2) != 0xffff) {
                Obj_Delete(VarAt(u16, vars, 0x114 + i * 2));
                VarAt(u16, vars, 0x114 + i * 2) = 0xffff;
            }
        }
        ObjHitMsg hit;
        hit.sourceId = -1;
        hit.unk_02 = 0xffff;
        hit.type = 7;
        hit.damage = 0xffff;
        hit.pos = NULL;
        for (s32 i = 0; i < VarAt(s16, vars, 0x1b4); i++) {
            if (VarAt(u16, vars, 0x1b6 + i * 2) != 0xffff) {
                msg_SendToList(VarAt(u16, vars, 0x1b6 + i * 2), 5, &hit);
                VarAt(u16, vars, 0x1b6 + i * 2) = 0xffff;
            }
        }
        Devastator_SpawnEffects_A(vars);
        Devastator_PlaySfx_75_77(vars);
    }
    hal_MemCopy((u8*)vars + 0x1f8, vars, 0x30);
}
RE_HOOK(0x004BB603, Devastator_UpdateDebrisFall);

// 0x004BB9DC: dust puff at the ground point `pos` (x, y, z): a 3 second emitter drifting down, coloured by the surface.
__attribute__((noinline)) void __cdecl Devastator_SpawnEffects_B(void* pos)
{
    ObjEmitterParams p;
    memset(&p, 0, sizeof p);
    const f32 sizeStartScale = 10.0f, sizeEndScale = 15.0f;
    p.radius = 5.0f;
    p.pos[0] = VarAt(f32, pos, 0);
    p.pos[1] = VarAt(f32, pos, 4);
    p.pos[2] = VarAt(f32, pos, 8);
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
    p.colors = World_GetSurfaceType(VarAt(f32, pos, 0), VarAt(f32, pos, 8), g_HeightCache) == 0
                   ? ((u32*)(0x007040E0))
                   : ((u32*)(0x00704080));
    p.numColors = 16;
    p.sizeStart = ((u16)(((s32)(256.0f * sizeStartScale))));
    p.sizeEnd = ((u16)(((s32)(256.0f * sizeEndScale))));
    p.maxParticles = 4;
    p.meshFlags = 0x9000000;
    p.flags = 1;
    Particle_CreateEmitter(&p);
}
RE_HOOK(0x004BB9DC, Devastator_SpawnEffects_B);

// 0x004BB82D: the wreck lands: dust puffs along the edges of the hull's footprint (face of the object at 1.05 scale):
// three along each long edge (both sides), then three along each short edge (both sides).
__attribute__((noinline)) void __cdecl Devastator_SpawnEffects_A(void* vars)
{
    f32 origin[3], edgeU[3], edgeV[3];
    Sfx_GetObjectFace(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198), origin, edgeU, edgeV, 1.0499999523162842f);
    for (s32 i = 0; i < 3; i++) {
        f32 p[3];
        p[0] = edgeU[0] / 3.0f * ((f32)(i)) + origin[0];
        p[2] = edgeU[2] / 3.0f * ((f32)(i)) + origin[2];
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B(p);
        p[0] = origin[0] + edgeV[0] + edgeU[0] / 3.0f * ((f32)(i));
        p[2] = origin[2] + edgeV[2] + edgeU[2] / 3.0f * ((f32)(i));
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B(p);
    }
    for (s32 i = 1; i < 4; i++) {
        f32 p[3];
        p[0] = edgeV[0] / 5.0f * ((f32)(i)) + origin[0];
        p[2] = edgeV[2] / 5.0f * ((f32)(i)) + origin[2];
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B(p);
        p[0] = origin[0] + edgeU[0] + edgeV[0] / 5.0f * ((f32)(i));
        p[2] = origin[2] + edgeU[2] + edgeV[2] / 5.0f * ((f32)(i));
        p[1] = World_GetHeight(p[0], p[2], g_HeightCache, NULL);
        Devastator_SpawnEffects_B(p);
    }
}
RE_HOOK(0x004BB82D, Devastator_SpawnEffects_A);

// Force record handed to Particle_AddForce (ParticleForce, 0x24 bytes): point attractor / constant acceleration.
typedef struct DevForce DevForce;
struct DevForce {
    f32 pos[3];
    f32 accel[3];
    f32 radiusSq;
    f32 strength;
    u8  isPoint;
    u8  pad[3];
};
_Static_assert(sizeof(DevForce) == 0x24, "DevForce");
s32 __cdecl Devastator_DebrisHandler(GameObj* obj, s16 msg, void* data);

// 0x004BBCA5: smoke plumes of the burning hull, every 0.4 s (timer +0x2b8, counted down by 1/30 per call). A random
// vent "vacu<0|1|2|4|5>" (3 and 6 map to 0) is looked up; two emitters are started 6 units ahead of it, a short fat one that
// carries the debris child handler (flag 0x40) and a longer thinner one, each pulled by two force records in the vars
// (+0x228 / +0x24c and +0x270 / +0x294: gravity-like push along the vent direction).
// The second emitter reuses the first one's parameter block: it keeps the child handler.
__attribute__((noinline)) void __cdecl Devastator_SpawnEffects_C(void* vars)
{
    VarAt(f32, vars, 0x2b8) = VarAt(f32, vars, 0x2b8) - 0.033333335f;
    if (VarAt(f32, vars, 0x2b8) > 0.0f)
        return;
    VarAt(f32, vars, 0x2b8) = 0.4f;
    char name[6] = {'v', 'a', 'c', 'u', ((char)(crt_rand() % 7 + 0x30)), 0};
    if (name[4] == '3' || name[4] == '6')
        name[4] = '0';
    ObjFrame vent;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), name, 0, &vent, NULL, 0);
    volatile f32 px = vent.fwd.x * 6.0f + vent.pos.x;
    volatile f32 pz = vent.fwd.z * 6.0f + vent.pos.z;
    volatile f32 py = World_GetHeight(px, pz, g_HeightCache, NULL);
    DevForce* force = (DevForce*)((u8*)vars + 0x228);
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
    p.colors = g_ParticleColorsDev;
    p.numColors = 16;
    p.sizeStart = ((u16)(((s32)(256.0f * sizeStart))));
    p.sizeEnd = ((u16)(((s32)(256.0f * sizeEnd))));
    p.maxParticles = ((s16)(((s32)(p.rate))));
    p.meshFlags = 0x9000000;
    p.flags = 1 | 0x40;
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
    p.colors = g_ParticleColorsDev;
    p.numColors = 16;
    p.sizeStart = ((u16)(((s32)(256.0f * sizeStart))));
    p.sizeEnd = ((u16)(((s32)(256.0f * sizeEnd))));
    p.maxParticles = ((s16)(((s32)(p.rate))));
    p.meshFlags = 0x9000000;
    p.flags = 1;
    em = Particle_CreateEmitter(&p);
    Particle_AddForce(em, &force[2]);
    Particle_AddForce(em, &force[3]);
}
RE_HOOK(0x004BBCA5, Devastator_SpawnEffects_C);

// 0x004BA556: AI reset of the main hull: health (+0xe8..+0xf4 all take the value Ai_InitHealth returns), hover bob start
// (phase from a random value, rate from the actor), damage tilt time (+0x64 = 1 / actor +0xb0, asserted > 0), the
// difficulty dependent cone (cos of actor +0xdc[difficulty]) and range / rate from +0xd8 / +0xe0, and the AI mode.
__attribute__((noinline)) void __cdecl Devastator_OnAiReset_A(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    VarAt(u16, vars, 0x1b2) = 0;
    VarAt(s32, vars, 0xf4) = Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(VarAt(u8*, vars, 0x34) + 0x6c)), VarAt(u8*, vars, 0x34));
    VarAt(s32, vars, 0xf0) = VarAt(s32, vars, 0xf4);
    VarAt(s32, vars, 0xec) = VarAt(s32, vars, 0xf0);
    VarAt(s32, vars, 0xe8) = VarAt(s32, vars, 0xec);
    VarAt(u8, vars, 0xf9) = 0;
    VarAt(u16, vars, 0xfa) = 0;
    VarAt(u8, vars, 0xf8) = 1;
    VarAt(f32, vars, 0x54) = Obj_RandSigned(64.0640640258789f);
    VarAt(u32, vars, 0x58) = *(u32*)(a + 0xa8);
    VarAt(u32, vars, 0x5c) = 0;
    VarAt(u32, vars, 0x60) = 0;
    if (!(*(f32*)(a + 0xb0) > 0.0f))
        Assert_Fail("param->DamageTiltTime > 0.0f", kDevFile, 0x127);
    VarAt(f32, vars, 0x64) = 1.0f / *(f32*)(a + 0xb0);
    VarAt(u32, vars, 0x68) = *(u32*)(a + 0xac);
    VarAt(u32, vars, 0x6c) = 0;
    VarAt(u8, vars, 0xd8) = 0;
    VarAt(u8, vars, 0xd9) = 0;
    VarAt(u32, vars, 0x2b8) = 0;
    VarAt(f32, vars, 0xdc) = (f32)crt_cos((double)(*(f32*)(a + g_Difficulty * 4 + 0xdc) * 0.017453292f));
    VarAt(u32, vars, 0xe0) = *(u32*)(a + g_Difficulty * 4 + 0xd8);
    VarAt(u32, vars, 0xe4) = *(u32*)(a + g_Difficulty * 4 + 0xe0);
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), *(s16*)(VarAt(u8*, vars, 0x34) + 0xb4));
}
RE_HOOK(0x004BA556, Devastator_OnAiReset_A);

s32 __cdecl Devastator_AimGun_A(GameObj* obj);
s32 __cdecl Devastator_AimGun_B(GameObj* obj);
s32 __cdecl Devastator_AimGun_C(GameObj* obj, s32 which);
s32 __cdecl Devastator_AimGun_D(GameObj* obj, s32 which);
s32 __cdecl Devastator_AimGun_E(GameObj* obj);

// 0x004BDF56: AI reset of a gun turret of the hull ("wgun"): health table +0x60, turn speed from the actor (+0x88[difficulty]
// * 30, asserted > 0), the wander cone / rate pairs (+0x84 / +0x8c / +0x90 / +0x94 [difficulty]; clamped to 50 / 70 degrees
// except for gun kind 4) and the gun timer with the aim callback of the kind: 0 A, 1 D, 2 B, 3 C (shot speed 15), 4 E (shot
// speed 50, shot counter +0xa0 from actor +0xa8[difficulty]).
__attribute__((noinline)) void __cdecl Devastator_OnAiReset_B(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    VarAt(u16, vars, 0xac) = 0;
    VarAt(u8, VarAt(u8*, vars, 0x38), 0x1a7) = 1;
    Ai_InitHealth(VarAt(void*, vars, 0x38), ((s32*)(a + 0x60)), NULL);
    VarAt(u32, vars, 0x94) = *(u32*)(a + g_Difficulty * 4 + 0x88);
    VarAt(f32, vars, 0x94) = VarAt(f32, vars, 0x94) * 30.0f;
    if (!(VarAt(f32, vars, 0x94) > 0.0f))
        Assert_Fail("wgun->TrackingSpeed > 0.0f", kDevFile, 0x150);
    VarAt(u32, vars, 0x98) = 0x3f800000;
    VarAt(u32, vars, 0x9c) = 0;
    VarAt(u16, vars, 0xae) = 0;
    f32 coneA = *(f32*)(a + g_Difficulty * 4 + 0x84);
    f32 coneB = *(f32*)(a + g_Difficulty * 4 + 0x8c);
    f32 rateA = *(f32*)(a + g_Difficulty * 4 + 0x90);
    f32 rateB = *(f32*)(a + g_Difficulty * 4 + 0x94);
    if (VarAt(s16, vars, 0xa4) != 4) {
        if (coneB > 50.0f) coneB = 50.0f;
        if (rateB > 50.0f) rateB = 50.0f;
        if (coneA > 70.0f) coneA = 70.0f;
        if (rateA > 70.0f) rateA = 70.0f;
    }
    Ai_InitWander(VarAt(void*, vars, 0x38), coneA, coneB, rateA, rateB);
    void* cb;
    f32 shotSpeed = 15.0f;
    switch (VarAt(s16, vars, 0xa4)) {
    case 0: cb = (void*)Devastator_AimGun_A; break;
    case 1: cb = (void*)Devastator_AimGun_D; break;
    case 2: cb = (void*)Devastator_AimGun_B; break;
    case 3: cb = (void*)Devastator_AimGun_C; break;
    case 4: cb = (void*)Devastator_AimGun_E; shotSpeed = 50.0f; break;
    default: cb = NULL; break;
    }
    if (cb) {
        Ai_SetupGun(VarAt(void*, vars, 0x38), *(s32*)(a + 0x98), *(s32*)(a + 0x9c), *(s32*)(a + 0xa0), *(s32*)(a + 0xa4), cb, 0,
                    DevKind(vars)->shotSpeed, shotSpeed, 0);
        if (VarAt(s16, vars, 0xa4) == 4)
            VarAt(u32, vars, 0xa0) = *(u32*)(a + g_Difficulty * 4 + 0xa8);
    }
    Ai_SetMode(VarAt(AiRec*, vars, 0x38), 1);
}
RE_HOOK(0x004BDF56, Devastator_OnAiReset_B);

// 0x004BF9A0: AI reset of the shield generator turret: only the AI byte +0x1a7, health from the table in the user block
// (user +0x34), mode 1, and the burst counter +0x7c cleared. Called with the AI's user pointer as its second argument.
__attribute__((noinline)) void __cdecl Devastator_OnTurretAiReset(GameObj* obj, s32 arg2, s32 user)
{
    void* vars = obj->mem;
    VarAt(u8, VarAt(u8*, vars, 0x34), 0x1a7) = 1;
    Ai_InitHealth(VarAt(void*, vars, 0x34), ((s32*)((u8*)user + 0x34)), NULL);
    Ai_SetMode(VarAt(AiRec*, vars, 0x34), 1);
    VarAt(u16, vars, 0x7c) = 0;
}
RE_HOOK(0x004BF9A0, Devastator_OnTurretAiReset);

// The shot sound of every Devastator gun (12 units, 0.3, id 0x16, volumes 0x6e / 0x3c), played from the hull.
#define Dev_GunSfx(vars) Obj_PlaySfx3D(((HalVec3*)(vars)), 12.0f, 0.3f, 0x16, 0x6e, 0x3c)

// 0x004BE329: twin gun kind 0: both barrels ("a_b", sub 0 and 1, sharing one matrix) must have a lookahead before the
// pair fires weapon 2 (the hull's row of the kind table gives spread and speed). Always returns 0.
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_A(GameObj* obj)
{
    void* vars = obj->mem;
    ObjFrame gunA, gunB;
    HalMatrix m;
    f32 delayA, delayB;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 1, &gunB, &m, 1);
    if (AiMove_Lookahead(VarAt(void*, vars, 0x38), (ObjBody*)&gunA, 0.5f, 0, &delayA) == 1 &&
        AiMove_Lookahead(VarAt(void*, vars, 0x38), (ObjBody*)&gunB, 0.5f, 0, &delayB) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunA, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayA);
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunB, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayB);
        Dev_GunSfx(vars);
        VarAt(u32, vars, 0x98) = 0;
    }
    return 0;
}
RE_HOOK(0x004BE329, Devastator_AimGun_A);

// 0x004BE4DC: the same for gun kind 2 (its own copies of the node names).
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_B(GameObj* obj)
{
    void* vars = obj->mem;
    ObjFrame gunA, gunB;
    HalMatrix m;
    f32 delayA, delayB;
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 0, &gunA, &m, 0);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), 1, &gunB, &m, 1);
    if (AiMove_Lookahead(VarAt(void*, vars, 0x38), (ObjBody*)&gunA, 0.5f, 0, &delayA) == 1 &&
        AiMove_Lookahead(VarAt(void*, vars, 0x38), (ObjBody*)&gunB, 0.5f, 0, &delayB) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunA, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayA);
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gunB, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delayB);
        Dev_GunSfx(vars);
        VarAt(u32, vars, 0x98) = 0;
    }
    return 0;
}
RE_HOOK(0x004BE4DC, Devastator_AimGun_B);

// 0x004BE68F: gun kind 3: three barrels "a_b_c" (sub 0..2). Sub 0 and 1 re-arm the aim (Ai_SetGunTarget 1/15 s), sub 2 does not.
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_C(GameObj* obj, s32 which)
{
    void* vars = obj->mem;
    ObjFrame gun;
    f32 delay;
    if (which != 2) {
        Ai_SetGunTarget(VarAt(void*, vars, 0x38), 0.06666667014360428f, 0);
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b_c")), which, &gun, NULL, 0);
    } else {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b_c")), which, &gun, NULL, 0);
    }
    if (AiMove_Lookahead(VarAt(void*, vars, 0x38), (ObjBody*)&gun, 0.5f, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delay);
        Dev_GunSfx(vars);
        VarAt(u32, vars, 0x98) = 0;
    }
    return 0;
}
RE_HOOK(0x004BE68F, Devastator_AimGun_C);

// 0x004BE7A7: gun kind 1: two barrels "a_b", sub 0 re-arms the aim (1/30 s). (For a sub other than 0 or 1 the original
// leaves the locator frame uninitialised; the AI only calls it with 0 and 1.)
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_D(GameObj* obj, s32 which)
{
    void* vars = obj->mem;
    ObjFrame gun;
    f32 delay;
    if (which == 0) {
        Ai_SetGunTarget(VarAt(void*, vars, 0x38), 0.033333335f, 0);
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), which, &gun, NULL, 0);
    } else if (which == 1) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), ((char*)("a_b")), which, &gun, NULL, 0);
    }
    if (AiMove_Lookahead(VarAt(void*, vars, 0x38), (ObjBody*)&gun, 0.5f, 0, &delay) == 1) {
        Ai_FireWeapon(VarAt(void*, vars, 0x38), 2, &gun, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delay);
        Dev_GunSfx(vars);
        VarAt(u32, vars, 0x98) = 0;
    }
    return 0;
}
RE_HOOK(0x004BE7A7, Devastator_AimGun_D);

// Parameter block of message 10 sent to the heavy shell of gun kind 4.
typedef struct DevShellInit DevShellInit;
struct DevShellInit {
    u16 type;       // +0x00 0, then 4
    u16 leader;     // +0x02 AI target id
    f32 life;       // +0x04 actor +0xb0[difficulty] / 30
    u32 p8;         // +0x08
    u32 pC;         // +0x0c
    f32 minusOne;   // +0x10
    u8  mode;       // +0x14
    u8  pad15[3];
    u32 pad18;      // +0x18 actor +0xb8 for the second message (uninitialised for the first)
};

// 0x004BE8A4: heavy turret (kind 4). Only fires once the mission flag actor +0xbc is set and the counter actor +0xc0 has
// reached actor +0xc4, and only while the target is below the turret's height * 0.25 (actor +0xb4). The barrel index +0xae
// cycles 0..3 ("a_b" for 0 and 1, "c_d" for 2 and 3, sub = index & 1). The shell (weapon 0xb) gets message 10 (life from the
// actor); with actor flag +0xac a second message 10 of type 4 carries actor +0xb8. The shot counter +0xa0 counts down; the
// function returns 1 when it reached zero (the gun is spent), else 0.
__attribute__((noinline)) s32 __cdecl Devastator_AimGun_E(GameObj* obj)
{
    void* vars = obj->mem;
    u8* a = VarAt(u8*, vars, 0x34);
    s32 result = 0;
    if (*(s32*)(a + 0xbc) != 0 && g_GameFlags[*(s32*)(a + 0xbc)] == 0)
        return 0;
    if (*(s32*)(a + 0xc0) != 0 && g_GameCounters[*(s32*)(a + 0xc0)] < *(s32*)(a + 0xc4))
        return 0;
    ObjBody gun;   // (the target frame buffer is reused for the gun locator: its velocity part stays the target's)
    f32* target = Ai_GetTargetFrame(VarAt(void*, vars, 0x38), (f32*)&gun);
    if (!(*(f32*)(a + 0xb4) * 0.25f >= target[1]))
        return 0;
    s16 idx = VarAt(s16, vars, 0xae);
    char* nodeName = idx < 2 ? ((char*)("a_b")) : ((char*)("c_d"));
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), nodeName, idx & 1, &gun.frame, NULL, 0);
    VarAt(u16, vars, 0xae) = (u16)((idx + 1) % 4);
    f32 delay;
    if (AiMove_Lookahead(VarAt(void*, vars, 0x38), &gun, 0.5f, 0, &delay) == 1) {
        DevShellInit init;
        init.type = 0;
        init.leader = Ai_GetTargetId(VarAt(void*, vars, 0x38));
        init.p8 = 0;
        init.life = ((f32)(*(s32*)(a + g_Difficulty * 4 + 0xb0))) * 0.033333335f;
        init.pC = 0;
        init.minusOne = -1.0f;
        init.mode = 0;
        u16 shot = Ai_FireWeapon(VarAt(void*, vars, 0x38), 0xb, &gun.frame, DevKind(vars)->spread, 0, DevKind(vars)->shotSpeed, delay);
        if (*(s32*)(a + 0xac) != 0) {
            msg_SendToList(shot, 10, &init);
            init.type = 4;
            init.pad18 = *(u32*)(a + 0xb8);
            msg_SendToList(shot, 10, &init);
        }
        Dev_GunSfx(vars);
        VarAt(s32, vars, 0xa0) = VarAt(s32, vars, 0xa0) - 1;
        if (VarAt(s32, vars, 0xa0) == 0)
            result = 1;
    }
    return result;
}
RE_HOOK(0x004BE8A4, Devastator_AimGun_E);

// 0x004BEB1D: body turn toward the target, every frame. With a target in range the aim point (target frame led by the shot speed
// of the kind, moved by the kind's aim offset * scale +0x84, in the hull's local frame) becomes the direction the body
// (yaw +0x8c, pitch +0x90) turns to at most dt * 30 * +0x94 degrees; the angles are limited to the kind's limits. Without a target
// the AI target is cleared.
__attribute__((noinline)) void __cdecl Devastator_UpdateMove(void* vars, f32 dt)
{
    static HalVec3* const kForward = ((HalVec3*)(0x00600498));   // (0, 0, 1)
    if (Ai_HasTarget(VarAt(void*, vars, 0x38)) != 1 || Ai_TargetInRange(VarAt(void*, vars, 0x38)) != 1) {
        Ai_ClearTarget(VarAt(AiRec*, vars, 0x38));
        return;
    }
    f32 leaderBuf[12];
    f32* leader = Ai_GetTargetFrame(VarAt(void*, vars, 0x38), leaderBuf);
    HalVec3 steer;
    AiMove_SteerToward(vars, leader, DevKind(vars)->shotSpeed, &steer.x);
    HalMatrix m, inv;
    Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
    hal_MtxInverse(&inv, &m);
    HalVec3 local, dir, cur;
    hal_MtxTransformPoint(&inv, &steer, &local);
    local.x = DevKind(vars)->aimOffset[0] * VarAt(f32, vars, 0x84) + local.x;
    local.y = DevKind(vars)->aimOffset[1] * VarAt(f32, vars, 0x84) + local.y;
    local.z = DevKind(vars)->aimOffset[2] * VarAt(f32, vars, 0x84) + local.z;
    hal_VecNormalizeTo(&dir, &local);
    hal_MtxSetRotX(&m, VarAt(f32, vars, 0x90));
    hal_MtxRotateY(&m, VarAt(f32, vars, 0x8c));
    hal_MtxTransformPoint(&m, kForward, &cur);
    f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
    if (!(angle > 0.001f))
        return;
    if (!(VarAt(f32, vars, 0x94) * dt >= angle))   // (also taken for NaN: test ah,1 / je)
        angle = VarAt(f32, vars, 0x94) * dt;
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
    VarAt(volatile f32, vars, 0x8c) = angle;
    VarAt(volatile f32, vars, 0x90) = Devastator_SignedAnglePitch(kForward, &axis);
    if (VarAt(volatile f32, vars, 0x8c) > DevKind(vars)->yawHi)
        VarAt(u32, vars, 0x8c) = *(u32*)&DevKind(vars)->yawHi;
    else if (!(VarAt(volatile f32, vars, 0x8c) >= DevKind(vars)->yawLo))   // (also taken for NaN)
        VarAt(u32, vars, 0x8c) = *(u32*)&DevKind(vars)->yawLo;
    if (VarAt(volatile f32, vars, 0x90) > DevKind(vars)->pitchHi)
        VarAt(u32, vars, 0x90) = *(u32*)&DevKind(vars)->pitchHi;
    else if (!(VarAt(volatile f32, vars, 0x90) >= DevKind(vars)->pitchLo))   // (also taken for NaN)
        VarAt(u32, vars, 0x90) = *(u32*)&DevKind(vars)->pitchLo;
}
RE_HOOK(0x004BEB1D, Devastator_UpdateMove);

// Rotates the forward (+0xc) and up (+0x18) vectors of the frame in `vars` by the quaternion q.
static inline void Dev_RotateFrame(void* vars, HalQuat* q)
{
    HalVec3 r;
    hal_QuatRotateVector(q, (HalVec3*)((u8*)vars + 0xc), &r);
    VarAt(HalVec3, vars, 0xc) = r;
    hal_QuatRotateVector(q, (HalVec3*)((u8*)vars + 0x18), &r);
    VarAt(HalVec3, vars, 0x18) = r;
}

// 0x004BAE1B: turning of the hull (the wreck sliding, a hull section collapsing). The hull frame turns about the axis from
// point 1 to point 2 (+0x90 = p2 - p1); the two points are corner points of the hull model (vectors at +0xa8, +0xb4, +0xc0,
// +0xcc in the hull frame) picked by the corner mask +0xf9 (bit 1 / bit 4 / bit 2) in state +0xfa == 1, or by the mask
// value in state 2 (a state machine of masks 3..12; 4, 7, 8 and 11 leave the points unset in the original, as does any value
// outside 3..12). The turn angle is sin(pi * progress) * +0x68 with the progress +0x60 growing by dt * +0x64:
//   state 1: progress capped at 0.5, the frame turns by that angle (quaternion +0x70);
//   state 2: the progress passes 0.5 and then either holds at 0.5 (flag +0xd9) or wraps by -2; a blend +0x6c from 0 to 1
//            slerps from the old turn (+0x70) to the new one (+0x80);
//   states 3 and 4: like 2 without the corner mask, the frame is orthonormalised afterwards.
__attribute__((noinline)) void __cdecl Devastator_UpdateState(void* vars, f32 dt)
{
    HalMatrix m;
    HalVec3 p1, p2;
    HalQuat blended;
    Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
    switch (VarAt(s16, vars, 0xfa)) {
    case 0:
        return;
    case 1: {
        // p1 = start and p2 = end of the axis (corner points of the hull in the world)
#define DEV_PT(dst, ofs) hal_MtxTransformPoint(&m, (HalVec3*)((u8*)vars + (ofs)), &(dst))
        u8 mask = VarAt(u8, vars, 0xf9);
        VarAt(u8, vars, 0xd8) = mask;
        if (mask & 5) {
            if (mask & 1) { DEV_PT(p1, 0xb4); DEV_PT(p2, 0xcc); }
            else { DEV_PT(p2, 0xb4); DEV_PT(p1, 0xcc); }
        } else if (mask & 2) {
            DEV_PT(p2, 0xa8); DEV_PT(p1, 0xc0);
        } else {
            DEV_PT(p1, 0xa8); DEV_PT(p2, 0xc0);
        }
        VarAt(volatile f32, vars, 0x90) = p2.x - p1.x;
        VarAt(volatile f32, vars, 0x94) = p2.y - p1.y;
        VarAt(volatile f32, vars, 0x98) = p2.z - p1.z;
        VarAt(volatile f32, vars, 0x60) = dt * VarAt(volatile f32, vars, 0x64) + VarAt(volatile f32, vars, 0x60);
        if (VarAt(volatile f32, vars, 0x60) > 0.5f)
            VarAt(volatile f32, vars, 0x60) = 0.5f;
        VarAt(volatile f32, vars, 0x5c) = (f32)(crt_sin((double)VarAt(volatile f32, vars, 0x60) * 3.1415927410125732) * VarAt(volatile f32, vars, 0x68));
        hal_QuatFromAxisAngle((HalQuat*)((u8*)vars + 0x70), (HalVec3*)((u8*)vars + 0x90), VarAt(volatile f32, vars, 0x5c));
        Dev_RotateFrame(vars, (HalQuat*)((u8*)vars + 0x70));
        return;
    }
    case 2: {
        u8 mask = VarAt(u8, vars, 0xf9);
        switch (mask) {
        case 3:  DEV_PT(p2, 0xa8); DEV_PT(p1, 0xb4); VarAt(u8, vars, 0xd9) = 1; break;
        case 12: DEV_PT(p1, 0xa8); DEV_PT(p2, 0xb4); VarAt(u8, vars, 0xd9) = 1; break;
        case 6:  DEV_PT(p1, 0xb4); DEV_PT(p2, 0xc0); VarAt(u8, vars, 0xd9) = 1; break;
        case 9:  DEV_PT(p2, 0xb4); DEV_PT(p1, 0xc0); VarAt(u8, vars, 0xd9) = 1; break;
        case 5:
            if ((VarAt(u8, vars, 0xd8) & 1) == 0) { DEV_PT(p2, 0xa8); DEV_PT(p1, 0xc0); }
            else { DEV_PT(p1, 0xa8); DEV_PT(p2, 0xc0); }
            break;
        case 10:
            if ((VarAt(u8, vars, 0xd8) & 2) == 0) { DEV_PT(p1, 0xb4); DEV_PT(p2, 0xcc); }
            else { DEV_PT(p2, 0xb4); DEV_PT(p1, 0xcc); }
            break;
        default:   // the points stay unset (stack garbage in the original); cannot happen: state 2 = exactly two mask bits
            p1 = (HalVec3){0, 0, 0};
            p2 = (HalVec3){0, 0, 0};
            break;
        }
#undef DEV_PT
        VarAt(volatile f32, vars, 0x90) = p2.x - p1.x;
        VarAt(volatile f32, vars, 0x94) = p2.y - p1.y;
        VarAt(volatile f32, vars, 0x98) = p2.z - p1.z;
        VarAt(volatile f32, vars, 0x60) = dt * VarAt(volatile f32, vars, 0x64) + VarAt(volatile f32, vars, 0x60);
        if (VarAt(volatile f32, vars, 0x60) > 0.5f) {
            if (VarAt(u8, vars, 0xd9) != 0)
                VarAt(volatile f32, vars, 0x60) = 0.5f;
            else
                VarAt(volatile f32, vars, 0x60) = VarAt(volatile f32, vars, 0x60) - 2.0f;
        }
        volatile f32 angle = (f32)(crt_sin((double)VarAt(volatile f32, vars, 0x60) * 3.1415927410125732) * VarAt(volatile f32, vars, 0x68));
        VarAt(volatile f32, vars, 0x5c) = angle;
        VarAt(volatile f32, vars, 0x6c) = dt * VarAt(volatile f32, vars, 0x64) + VarAt(volatile f32, vars, 0x6c);
        if (VarAt(volatile f32, vars, 0x6c) >= 1.0f) {
            hal_QuatFromAxisAngle((HalQuat*)((u8*)vars + 0x70), (HalVec3*)((u8*)vars + 0x90), VarAt(volatile f32, vars, 0x5c));
            Dev_RotateFrame(vars, (HalQuat*)((u8*)vars + 0x70));
        } else {
            hal_QuatFromAxisAngle((HalQuat*)((u8*)vars + 0x80), (HalVec3*)((u8*)vars + 0x90), VarAt(volatile f32, vars, 0x5c));
            hal_QuatSlerp((HalQuat*)((u8*)vars + 0x70), (HalQuat*)((u8*)vars + 0x80), VarAt(volatile f32, vars, 0x6c), &blended);
            Dev_RotateFrame(vars, &blended);
        }
        return;
    }
    case 3:
    case 4: {
        VarAt(u8, vars, 0xd9) = 1;
        VarAt(volatile f32, vars, 0x60) = dt * VarAt(volatile f32, vars, 0x64) + VarAt(volatile f32, vars, 0x60);
        if (VarAt(volatile f32, vars, 0x60) > 0.5f)
            VarAt(volatile f32, vars, 0x60) = 0.5f;
        volatile f32 angle = (f32)(crt_sin((double)VarAt(volatile f32, vars, 0x60) * 3.1415927410125732) * VarAt(volatile f32, vars, 0x68));
        VarAt(volatile f32, vars, 0x5c) = angle;
        VarAt(volatile f32, vars, 0x6c) = dt * VarAt(volatile f32, vars, 0x64) + VarAt(volatile f32, vars, 0x6c);
        if (VarAt(volatile f32, vars, 0x6c) >= 1.0f) {
            hal_QuatFromAxisAngle((HalQuat*)((u8*)vars + 0x70), (HalVec3*)((u8*)vars + 0x90), VarAt(volatile f32, vars, 0x5c));
            Dev_RotateFrame(vars, (HalQuat*)((u8*)vars + 0x70));
        } else {
            hal_QuatFromAxisAngle((HalQuat*)((u8*)vars + 0x80), (HalVec3*)((u8*)vars + 0x90), VarAt(volatile f32, vars, 0x5c));
            hal_QuatSlerp((HalQuat*)((u8*)vars + 0x70), (HalQuat*)((u8*)vars + 0x80), VarAt(volatile f32, vars, 0x6c), &blended);
            Dev_RotateFrame(vars, &blended);
        }
        Frame_Orthonormalize((ObjFrame*)vars);
        return;
    }
    default:
        return;
    }
}
RE_HOOK(0x004BAE1B, Devastator_UpdateState);

// Child object of the burning hull's smoke emitter (SpawnEffects_C): a tumbling chunk drawn at the particle (data of messages
// 1 and 4: {emitter, particle, age (f32, message 4), view pointer (message 4)}). The vars start with the frame; +0x30 model,
// +0x34 scale at the start, +0x38 scale growth per second, +0x3c tumble axis, +0x48 tumble rate.
// 0x004BC353: handler of the debris chunk. Returns 1.
s32 __cdecl Devastator_DebrisHandler(GameObj* obj, s16 msg, void* data)
{
    void* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* emitter = ((u8**)data)[0];
        u8* particle = ((u8**)data)[1];
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("debris1");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("debris->inst != NULL", kDevFile, 0x5aa);
        VarAt(f32, vars, 0) = *(f32*)(emitter + 4) + *(f32*)(particle + 4);
        VarAt(f32, vars, 4) = *(f32*)(emitter + 8) + *(f32*)(particle + 8);
        VarAt(f32, vars, 8) = *(f32*)(emitter + 0xc) + *(f32*)(particle + 0xc);
        VarAt(u32, vars, 0xc) = 0;
        VarAt(u32, vars, 0x10) = 0;
        VarAt(u32, vars, 0x14) = 0x3f800000;
        VarAt(u32, vars, 0x18) = 0;
        VarAt(u32, vars, 0x1c) = 0x3f800000;
        VarAt(u32, vars, 0x20) = 0;
        VarAt(volatile f32, vars, 0x34) = (f32)(*(u16*)(emitter + 0x70)) / 256.0f * 0.2f;
        volatile f32 growth = (f32)(*(u16*)(emitter + 0x72)) / 256.0f * 0.2f - VarAt(f32, vars, 0x34);
        if (*(f32*)(particle + 0x1c) > 0.0f || *(f32*)(particle + 0x1c) < 0.0f)   // (zero and NaN take the else branch)
            VarAt(f32, vars, 0x38) = growth / *(f32*)(particle + 0x1c);
        else
            VarAt(u32, vars, 0x38) = 0;
        f32 len;
        do {
            VarAt(f32, vars, 0x3c) = Obj_RandSigned(64.0f);
            VarAt(f32, vars, 0x40) = Obj_RandSigned(64.0f);
            VarAt(f32, vars, 0x44) = Obj_RandSigned(64.0f);
            len = hal_VecLength((HalVec3*)((u8*)vars + 0x3c));
        } while (!(len > 0.0f || len < 0.0f));
        hal_VecNormalize((HalVec3*)((u8*)vars + 0x3c));
        VarAt(f32, vars, 0x48) = Obj_RandSigned(0.35555556f);
        break;
    }
    case MSG_DESTROY:
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    case MSG_DRAW: {
        u8* emitter = ((u8**)data)[0];
        u8* particle = ((u8**)data)[1];
        f32 age = ((f32*)data)[2];
        VarAt(f32, vars, 0) = *(f32*)(emitter + 4) + *(f32*)(particle + 4);
        VarAt(f32, vars, 4) = *(f32*)(emitter + 8) + *(f32*)(particle + 8);
        VarAt(f32, vars, 8) = *(f32*)(emitter + 0xc) + *(f32*)(particle + 0xc);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, (HalVec3*)((u8*)vars + 0x3c), VarAt(f32, vars, 0x48) * age);
        hal_QuatRotateVector(&q, (HalVec3*)((u8*)vars + 0xc), (HalVec3*)((u8*)vars + 0xc));
        hal_QuatRotateVector(&q, (HalVec3*)((u8*)vars + 0x18), (HalVec3*)((u8*)vars + 0x18));
        f32 scale = VarAt(f32, vars, 0x38) * age + VarAt(f32, vars, 0x34);
        if (scale > 0.0f || scale < 0.0f) {   // (zero and NaN draw nothing)
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, scale);
            Model_Draw(*((void**)((u8**)data)[3]), VarAt(ModelInst*, vars, 0x30), (ObjFrame*)vars, 1.0f);
        }
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004BC353, Devastator_DebrisHandler);

void __cdecl Model_SetDrawFlags(ModelInst* inst, void* objList, u32 set, u32 clear);   // simulation src/main/object.c
#define g_MissionTime RE_GLOBAL(0x00704268, f32)

// 0x004BF9F8: a whirling vortex of water spray that the burning hull sheds into the sea (SplitDebris creates four of them).
// Vars (0xa0 bytes): +0 frame (copied from the creation data: position, forward, up), +0x24 velocity (the drifting
// owner's), +0x30 model, +0x34 scale, +0x38 scale vector, +0x3c life scale (0..), +0x44 draw radius, +0x48 spin angle in
// degrees, +0x4c owner object (a hull part), +0x4e / +0x50 object list nodes, +0x52 locator number, +0x54 sound emitter,
// +0x98 emitter running, +0x99 dying (message 9 with +0x18 == 0x10), +0x9a water spray object, +0x9c owner model (when g_audioDataStatic).
// The messages: 3 sticks the vortex to the owner's locator "0N" and grows / fades it, 5 is the hit that blows it up.
s32 __cdecl Devastator_VortexHandler(GameObj* obj, s16 msg, void* data)
{
    u8* vars = (u8*)obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        vars = (u8*)gsys_malloc(0xa0, 0);
        obj->mem = vars;
        if (obj->mem == NULL)
            Assert_Fail("obj->data != NULL", kDevFile, 0xb61);
        obj->flags |= 0x100;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("vortex");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("vortex->inst != NULL", kDevFile, 0xb66);
        Model_SetDrawFlags(VarAt(ModelInst*, vars, 0x30), NULL, 0x10000, 0);
        for (s32 i = 0; i < 12; i++)
            ((u32*)vars)[i] = ((u32*)a)[i];
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        volatile f32 modelScale = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(volatile f32, vars, 0x34) = modelScale * *(f32*)(a + 0x30);
        VarAt(volatile f32, vars, 0x38) = modelScale * *(f32*)(a + 0x30);
        VarAt(volatile f32, vars, 0x3c) = modelScale * *(f32*)(a + 0x34);
        VarAt(volatile f32, vars, 0x40) = modelScale * *(f32*)(a + 0x38);
        Frame_ToMatrixScaled((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, (HalVec3*)(vars + 0x38));
        obj->frame = (ObjFrame*)vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x4e) = List_Insert(g_ObjLists[14], obj);
        VarAt(u16, vars, 0x50) = List_Insert(g_ObjLists[6], obj);
        VarAt(volatile f32, vars, 0x44) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * modelScale * *(f32*)(a + 0x34) * 100.0f;
        VarAt(u8, vars, 0x99) = 0;
        VarAt(u16, vars, 0x4c) = *(u16*)(a + 0x3c);
        VarAt(u32, vars, 0x9c) = *(u32*)(a + 0x40);
        VarAt(u16, vars, 0x52) = *(u16*)(a + 0x3e);
        VarAt(u32, vars, 0x48) = 0;
        VarAt(u8, vars, 0x98) = 1;
        sndAddEmitterEx(vars + 0x54, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 10.0f, 0.6f, 0xf, 0x66, 1, 0x78, 0x28);
        f32 dims[3];
        dims[0] = 0.9f * VarAt(volatile f32, vars, 0x34);
        dims[1] = 0.6f * VarAt(volatile f32, vars, 0x34);
        dims[2] = 0.9f * VarAt(volatile f32, vars, 0x34);
        VarAt(u16, vars, 0x9a) = Sfx_AttachWaterSpray(obj->id, dims);
        break;
    }
    case MSG_DESTROY:
        if (VarAt(u8, vars, 0x98) == 1)
            sndRemoveEmitter(vars + 0x54);
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        char name[3];
        name[0] = '0';
        name[1] = (char)(VarAt(s16, vars, 0x52) + 0x31);
        name[2] = 0;
        ModelInst* ownerInst = g_AudioDataStatic ? VarAt(ModelInst*, vars, 0x9c) : (ModelInst*)Obj_Get(VarAt(u16, vars, 0x4c))->inst;
        Model_GetLocator(ownerInst, name, 0, (ObjFrame*)vars, NULL, 0);
        VarAt(volatile f32, vars, 0x18) = -VarAt(volatile f32, vars, 0x18);
        VarAt(volatile f32, vars, 0x1c) = -VarAt(volatile f32, vars, 0x1c);
        VarAt(volatile f32, vars, 0x20) = -VarAt(volatile f32, vars, 0x20);
        if (!g_AudioDataStatic) {
            ObjFrame* ownerFrame = Obj_GetFrame(VarAt(u16, vars, 0x4c));
            VarAt(u32, vars, 0x24) = *(u32*)((u8*)ownerFrame + 0x24);
            VarAt(u32, vars, 0x28) = *(u32*)((u8*)ownerFrame + 0x28);
            VarAt(u32, vars, 0x2c) = *(u32*)((u8*)ownerFrame + 0x2c);
        } else {
            VarAt(u32, vars, 0x24) = 0;
            VarAt(u32, vars, 0x28) = 0;
            VarAt(u32, vars, 0x2c) = 0;
        }
        VarAt(volatile f32, vars, 0x48) = (f32)crt_fmod((double)VarAt(volatile f32, vars, 0x48) + 2.0, 360.0);
        HalQuat q;
        hal_QuatFromUnitAxisAngle(&q, (HalVec3*)(vars + 0x18), VarAt(volatile f32, vars, 0x48));
        hal_QuatRotateVector(&q, (HalVec3*)(vars + 0xc), (HalVec3*)(vars + 0xc));
        if (VarAt(u8, vars, 0x99) == 0) {
            volatile f32 ground = World_GetHeight(VarAt(volatile f32, vars, 0), VarAt(volatile f32, vars, 8), g_HeightCache, NULL);
            VarAt(volatile f32, vars, 0x3c) = (ground - VarAt(volatile f32, vars, 4) + 0.7f) / VarAt(volatile f32, vars, 0x34);
            if (g_AudioDataStatic) {
                double was = (double)VarAt(volatile f32, vars, 0x3c);
                VarAt(volatile f32, vars, 0x3c) = (f32)((crt_sin((double)(g_MissionTime * 3.0f)) * 0.30000001192092896 + 2.5) * was);
            }
            if (!(VarAt(volatile f32, vars, 0x3c) > 0.0f))
                VarAt(volatile f32, vars, 0x3c) = 0.001f;
        } else {
            if (VarAt(u16, vars, 0x9a) != 0xffff) {
                Obj_Delete(VarAt(u16, vars, 0x9a));
                VarAt(u16, vars, 0x9a) = 0xffff;
            }
            VarAt(volatile f32, vars, 0x3c) = VarAt(volatile f32, vars, 0x3c) - 3.0f * dt;
            if (!(VarAt(volatile f32, vars, 0x3c) > 0.0f)) {
                if (!g_AudioDataStatic) {
                    u8 note[0x20];
                    *(u16*)(note + 0) = obj->id;
                    *(u16*)(note + 2) = 2;
                    note[0x18] = 0xf;
                    msg_SendToList(VarAt(u16, vars, 0x4c), 9, note);
                }
                Obj_Delete(obj->id);
                return 1;
            }
        }
        VarAt(volatile f32, vars, 0x44) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(volatile f32, vars, 0x3c);
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        ModelInst* inst = VarAt(ModelInst*, vars, 0x30);
        Frame_ToMatrixScaled((HalMatrix*)((u8*)inst + 0x28), (ObjFrame*)vars, (HalVec3*)(vars + 0x38));
        if (g_AudioDataStatic) {   // (no drawing: the model is only linked into the view's draw list)
            *(u32*)((u8*)inst + 0xc) = *(u32*)args[0];
            if (*(u32*)((u8*)inst + 0xc) != 0)
                *(u32*)(*(u8**)((u8*)inst + 0xc) + 4) = (u32)((u8*)inst + 0xc);
            *(u32*)((u8*)inst + 0x10) = 0;
            *(u32*)args[0] = (u32)((u8*)inst + 0xc);
        } else {
            Model_Draw(args[0], inst, (ObjFrame*)vars, 100.0f);
        }
        if (VarAt(u8, vars, 0x98) != 0)
            snd3d_SetEmitter(vars + 0x54, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 0x78);
        break;
    }
    case 5: {   // MSG_HIT: the vortex is shot down
        u8* hit = (u8*)data;
        if (*(u32*)(hit + 8) != 0)
            Fireball_Spawn(*(HalVec3**)(hit + 8), 0.4f);
        sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 20.0f, 0.4f, 0, 0x2a, 0x78, 0x50);
        if (*(u16*)hit != 0xffff)
            Obj_Delete(*(u16*)hit);
        break;
    }
    case 9:
        if (((u8*)data)[0x18] == 0x10)
            VarAt(u8, vars, 0x99) = 1;
        break;
    }
    return 1;
}
RE_HOOK(0x004BF9F8, Devastator_VortexHandler);

// Shield generator on the hull (WDEV_SHLD_GEN_OBJECT_VARS), created by UpdateGroundTargets. Vars (they live in the object's small
// memory block): +0 frame (copied from the creation data, the world frame follows the hull), +0x24 velocity (the hull's),
// +0x30 model "shldgen", +0x34 AiRec* (OnTurretAiReset, creation data as user), +0x38 draw radius, +0x3c scale, +0x40 matrix of
// the generator relative to the hull frame, +0x70 hull object, +0x78 / +0x7a object list nodes, +0x7c state (0 intact,
// 1 destroyed), +0x80 sound emitter, +0xc4 emitter running.
// 0x004BF142: handler. Returns 1.
s32 __cdecl Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{
    u8* vars = (u8*)obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        if ((obj->flags & 1) != 0)
            Assert_Fail("sizeof(WDEV_SHLD_GEN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kDevFile, 0xa77);
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("shldgen");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("wgen->inst != NULL", kDevFile, 0xa7a);
        for (s32 i = 0; i < 12; i++)
            ((u32*)vars)[i] = ((u32*)a)[i];
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        volatile f32 invScale = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(volatile f32, vars, 0x3c) = invScale * *(f32*)(a + 0x30);
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x3c));
        obj->frame = (ObjFrame*)vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x78) = List_Insert(g_ObjLists[14], obj);
        VarAt(u16, vars, 0x7a) = List_Insert(g_ObjLists[6], obj);
        VarAt(volatile f32, vars, 0x38) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x3c);
        AiSys_Create((AiRec**)(vars + 0x34), 0, obj, (void*)Devastator_OnTurretAiReset, a);
        VarAt(u16, vars, 0x70) = *(u16*)(a + 0x44);
        ObjFrame* hull = Obj_GetFrame(*(u16*)(a + 0x44));
        HalMatrix hullM, inv;
        f32 rel[9];
        Frame_ToMatrix(&hullM, hull, 1.0f);
        ((f32*)&hullM)[11] = 0.0f;
        ((f32*)&hullM)[10] = 0.0f;
        ((f32*)&hullM)[9] = 0.0f;
        hal_MtxInverse(&inv, &hullM);
        HalVec3 d;
        volatile f32 dx = VarAt(f32, vars, 0) - hull->pos.x;
        volatile f32 dy = VarAt(f32, vars, 4) - hull->pos.y;
        volatile f32 dz = VarAt(f32, vars, 8) - hull->pos.z;
        d.x = dx; d.y = dy; d.z = dz;
        hal_MtxTransformPoint(&inv, &d, (HalVec3*)(rel + 0));
        hal_MtxTransformPoint(&inv, (HalVec3*)(vars + 0xc), (HalVec3*)(rel + 3));
        hal_MtxTransformPoint(&inv, (HalVec3*)(vars + 0x18), (HalVec3*)(rel + 6));
        Frame_ToMatrix((HalMatrix*)(vars + 0x40), (ObjFrame*)rel, 1.0f);
        VarAt(u8, vars, 0xc4) = 1;
        sndAddEmitterEx(vars + 0x80, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 18.0f, 0.6f, 7, 0x66, 1, 0x7d, 0x50);
        break;
    }
    case MSG_DESTROY:
        if (VarAt(u8, vars, 0xc4) == 1)
            sndRemoveEmitter(vars + 0x80);
        AiSys_Destroy((AiRec**)(vars + 0x34));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    case MSG_UPDATE: {
        ObjFrame* hull = Obj_GetFrame(VarAt(u16, vars, 0x70));
        HalMatrix hullM, world;
        Frame_ToMatrix(&hullM, hull, 1.0f);
        hal_MtxMul(&hullM, (HalMatrix*)(vars + 0x40), &world);
        Frame_FromMatrix((ObjFrame*)vars, &world);
        VarAt(u32, vars, 0x24) = *(u32*)((u8*)hull + 0x24);
        VarAt(u32, vars, 0x28) = *(u32*)((u8*)hull + 0x28);
        VarAt(u32, vars, 0x2c) = *(u32*)((u8*)hull + 0x2c);
        if ((s16)VarAt(s16, vars, 0x7c) != 1) {   // intact (or any other state): the AI record is deleted if it owns the object
            Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x34));
            break;
        }
        // destroyed: a burst of debris, two flashes and a fireball, then the object is gone
        s32 pieces = crt_rand() % 3 + 7;
        for (s32 i = 0; i < pieces; i++) {
            HalVec3 p, v;
            Sfx_RandomConeDir(&p, &v, VarAt(f32, vars, 0x38) / 3.0f, 0x3c, 0, 0);
            p.x = p.x + VarAt(f32, vars, 0);
            p.y = p.y + VarAt(f32, vars, 4);
            p.z = p.z + VarAt(f32, vars, 8);
            Sfx_RandomRange(&v.x, 1.5f, 3.0f);
            f32 scale = (f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 320.0) + 0.20000000298023224);
            f32 life = (f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 64.0) + 1.5);
            f32 spin = (f32)(crt_fabs(((f32)((crt_rand() & 0x7f) - 64.0f)) / 12.800000190734863) + 12.0);
            Sfx_SpawnDebris(&p, &v, spin, life, scale);
            Sfx_SpawnSmokePuff(&p, 0.1f, 2.0f);
        }
        Sfx_SpawnExplosionFlash(2, (HalVec3*)vars, NULL, NULL, VarAt(f32, vars, 0x3c) * 25.0f, VarAt(f32, vars, 0x3c) * 30.0f, 1.0f, 1.0f);
        Sfx_SpawnExplosionFlash(3, (HalVec3*)vars, NULL, NULL, VarAt(f32, vars, 0x3c) * 22.0f, VarAt(f32, vars, 0x3c) * 34.0f, 1.0f, 0.8f);
        Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x38) * 4.0f);
        sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 24.0f, 0.7f, 0, 0x22, 0x7f, 0x50);
        Obj_Delete(obj->id);
        return 1;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        ModelInst* inst = VarAt(ModelInst*, vars, 0x30);
        Frame_ToMatrix((HalMatrix*)((u8*)inst + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x3c));
        Model_Draw(args[0], inst, (ObjFrame*)vars, VarAt(f32, vars, 0x38));
        if (VarAt(u8, vars, 0xc4) != 0)
            snd3d_SetEmitter(vars + 0x80, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 0x7d);
        break;
    }
    case MSG_HIT: {   // data = the hit record (+0 shot object, +4 type, +6 damage)
        u8* hit = (u8*)data;
        if (!(*(u16*)(hit + 4) == 7 && Ai_GetHealth(VarAt(AiRec*, vars, 0x34)) < 0)) {
            Sfx_SpawnImpactByType(hit);
            sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 20.0f, 0.4f, 0, 0x2a, 0x78, 0x3c);
            if (!(Ai_SubHealth(VarAt(AiRec*, vars, 0x34), *(u16*)(hit + 6)) > 0)) {
                VarAt(u16, vars, 0x7c) = 1;
                Node_Remove(VarAt(u16, vars, 0x78), obj);
                Node_Remove(VarAt(u16, vars, 0x7a), obj);
                List_Insert(g_ObjLists[10], obj);
                Obj_SetFlag10(obj);
                u8 note[0x20];
                *(u16*)(note + 0) = obj->id;
                *(u16*)(note + 2) = 1;
                note[0x18] = 0xf;
                msg_SendToList(VarAt(u16, vars, 0x70), 9, note);
                if (VarAt(u8, vars, 0xc4) == 1)
                    sndRemoveEmitter(vars + 0x80);
                VarAt(u8, vars, 0xc4) = 0;
            }
        }
        if (*(u16*)hit != 0xffff)
            Obj_Delete(*(u16*)hit);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004BF142, Devastator_ShieldGenHandler);

// ---- round 12: SplitDebris, UpdateGroundTargets ---------------------------------------------------------------------------
// Both build creation blocks on the stack for Obj_Create. Parts of those blocks are never written by the original (stack
// garbage that the created handler overwrites or never reads); our C leaves the same parts unset. The differential test
// compares only the written bytes (stub kind 'X', see tools/missions/diff/stub.h).
s32 __cdecl Shield_FxHandler(GameObj* obj, s16 msg, void* data);   // Shield.c (the shield glow that follows a hull part)
s32 __cdecl Devastator_TurretHandler(GameObj* obj, s16 msg, void* data);
RE_FUNC(0x0047244E, u8, __cdecl, Dev_LocatorIterFirst, (ModelInst* inst, void* iter));
RE_FUNC(0x004724C7, u8, __cdecl, Dev_LocatorIterNext, (void* iter));
RE_FUNC(0x0059E470, int, __cdecl, Dev_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0048C8DB, u16, __cdecl, Dev_TexAnim_Add, (const char* name, u8 a, u8 b, f32 speed, s16 c));
// SfxObj_Detach (0x4876B9) returns the new object's id (sfx_obj.c's hook declares void and drops it): bound here with its u16.
RE_FUNC(0x004876B9, u16, __cdecl, Dev_Detach, (void* params, GameObj* obj, const char* node));
// The original SfxObj_Detach returns Obj_Create's id in ax (audio/sfx.h declares it void; the hook in src/main/sfx_obj.c drops it).

// Creation data of the water vortex (VortexHandler message 1, 0x44 bytes). `vel` and, outside the frontend, `ownerInst` are
// never written by SplitDebris.
typedef struct DevVortexInit DevVortexInit;
struct DevVortexInit {
    ObjFrame frame;       // +0x00 locator frame, up vector negated
    HalVec3 vel;          // +0x24 unset (the vortex clears its own velocity)
    f32 scale[3];         // +0x30
    u16 owner;            // +0x3c hull object (0xffff in the frontend)
    s16 locator;          // +0x3e locator number "0N"
    ModelInst* ownerInst; // +0x40 only set in the frontend (g_AudioDataStatic)
};
_Static_assert(sizeof(DevVortexInit) == 0x44, "DevVortexInit");

// Creation data of the shield glow Shield_FxHandler (0x44 bytes): the vortex frame, then the size, the owner and the node name.
typedef struct DevShieldFxInit DevShieldFxInit;
struct DevShieldFxInit {
    ObjFrame frame;       // +0x00 copy of the vortex frame (y raised by 0.08 * size y)
    HalVec3 vel;          // +0x24 copied from the unset velocity of the vortex block
    f32 size[3];          // +0x30 actor +0x28 / +0x2c / +0x30 times 100
    u16 owner;            // +0x3c
    u16 unset3e;          // +0x3e never written
    const char* name;     // +0x40 "wshldN" (a stack buffer of the caller)
};
_Static_assert(sizeof(DevShieldFxInit) == 0x44, "DevShieldFxInit");

// 0x004B8B6C: the hull breaks up. For each of the four vortex locators "01".."04" of the hull model (the frontend model arg2
// when g_AudioDataStatic is set) a water vortex is created (frame of the locator with the up vector turned over) and sent an
// update of 1/30 s. In the frontend that is all. In the game the vortex id is kept at +0xfc[i], an attachment is created that
// follows the hull (+0x114[i]), the locator point is stored in the hull's frame (+0xa8 + 12 * i, through the inverse of the hull
// matrix without translation) and a shield glow "wshld<i+1>" is created at the locator (+0x10c[i]); +0x104[i] and +0x11c[i]
// are cleared to 0xffff. The asserts on the created ids only log; the following code runs with 0xffff anyway.
__attribute__((noinline)) void __cdecl Devastator_SplitDebris(void* vars, void* arg2)
{
    f32 dt = 0.033333335f;   // 0x3d088889: the update message data
    DevVortexInit vortex;
    char name[16];
    if (!g_AudioDataStatic) {
        VarAt(volatile f32, &vortex, 0x30) = VarAt(f32, VarAt(u8*, vars, 0x34), 0x28) * 100.0f;
        VarAt(volatile f32, &vortex, 0x34) = VarAt(f32, VarAt(u8*, vars, 0x34), 0x28) * 100.0f;
        VarAt(volatile f32, &vortex, 0x38) = VarAt(f32, VarAt(u8*, vars, 0x34), 0x28) * 100.0f;
        vortex.owner = VarAt(u16, VarAt(u8*, vars, 0x38), 0x198);
    } else {
        vortex.scale[0] = 5.0f;
        vortex.scale[1] = 5.0f;
        vortex.scale[2] = 5.0f;
        vortex.owner = 0xffff;
        vortex.ownerInst = (ModelInst*)arg2;
    }
    for (s32 i = 0; i < 4; i++) {
        name[0] = '0';
        name[1] = (char)(i + 0x31);
        name[2] = 0;
        ModelInst* inst = g_AudioDataStatic ? (ModelInst*)arg2 : VarAt(ModelInst*, vars, 0x30);
        Model_GetLocator(inst, name, 0, &vortex.frame, NULL, 0);
        vortex.frame.up.x = -vortex.frame.up.x;
        vortex.frame.up.y = -vortex.frame.up.y;
        vortex.frame.up.z = -vortex.frame.up.z;
        vortex.locator = (s16)i;
        if (!g_AudioDataStatic) {
            VarAt(u16, vars, 0xfc + i * 2) = Obj_Create((void*)Devastator_VortexHandler, &vortex, 4,
                                                          Obj_Get(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198))->priority + 1);
            if (VarAt(u16, vars, 0xfc + i * 2) == 0xffff)
                Assert_Fail("wdev->VortexIDs[i] != NODE_NIL", kDevFile, 0x3c5);
            msg_SendToList(VarAt(u16, vars, 0xfc + i * 2), 3, &dt);
            VarAt(u16, vars, 0x104 + i * 2) = 0xffff;
        } else {
            u16 tmp = Obj_Create((void*)Devastator_VortexHandler, &vortex, 4, 0x56);
            if (tmp == 0xffff)
                Assert_Fail("tmp != NODE_NIL", kDevFile, 0x3cd);
            msg_SendToList(tmp, 3, &dt);
        }
        if (!g_AudioDataStatic) {
            VarAt(volatile f32, &vortex, 4) = VarAt(f32, &vortex, 4) - 0.25f * VarAt(volatile f32, &vortex, 0x34);
            VarAt(u16, vars, 0x114 + i * 2) = Attach_CreateRelative(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198), &vortex.frame);
            HalMatrix hullM, inv;
            Frame_ToMatrix(&hullM, (ObjFrame*)vars, 1.0f);
            ((f32*)&hullM)[11] = 0.0f;   // (the translation row is cleared: a pure rotation)
            ((f32*)&hullM)[10] = 0.0f;
            ((f32*)&hullM)[9] = 0.0f;
            hal_MtxInverse(&inv, &hullM);
            HalVec3 d;
            d.x = vortex.frame.pos.x - VarAt(f32, vars, 0);
            d.y = VarAt(volatile f32, &vortex, 4) - VarAt(f32, vars, 4);
            d.z = vortex.frame.pos.z - VarAt(f32, vars, 8);
            hal_MtxTransformPoint(&inv, &d, (HalVec3*)((u8*)vars + 0xa8 + i * 12));
            DevShieldFxInit fx;
            VarAt(volatile f32, &fx, 0x30) = VarAt(f32, VarAt(u8*, vars, 0x34), 0x28) * 100.0f;
            VarAt(volatile f32, &fx, 0x34) = VarAt(f32, VarAt(u8*, vars, 0x34), 0x2c) * 100.0f;
            VarAt(volatile f32, &fx, 0x38) = VarAt(f32, VarAt(u8*, vars, 0x34), 0x30) * 100.0f;
            fx.owner = VarAt(u16, VarAt(u8*, vars, 0x38), 0x198);
            fx.name = name;
            Dev_sprintf(name, "wshld%d", i + 1);
            memcpy(&fx, &vortex, 0x30);   // (12 dwords, the unset velocity included)
            VarAt(f32, &fx, 4) = 0.08f * VarAt(volatile f32, &fx, 0x34) + VarAt(f32, &fx, 4);
            VarAt(u16, vars, 0x10c + i * 2) = Obj_Create((void*)Shield_FxHandler, &fx, 4,
                                                          Obj_Get(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198))->priority + 1);
            msg_SendToList(VarAt(u16, vars, 0x10c + i * 2), 3, &dt);
            VarAt(u16, vars, 0x11c + i * 2) = 0xffff;
        }
    }
}
RE_HOOK(0x004B8B6C, Devastator_SplitDebris);

// Creation data of the turrets (TurretHandler message 1, 0x3c bytes); the velocity +0x28..+0x33 is never written.
typedef struct DevTurretInit DevTurretInit;
struct DevTurretInit {
    void* actor;          // +0x00 actor record of the turret kind (Actor_Find of the names at actor +0xe4..+0xf4)
    ObjFrame frame;       // +0x04 locator frame
    HalVec3 vel;          // +0x28 unset (the turret clears its velocity)
    f32 scale;            // +0x34 actor +0x28
    u16 owner;            // +0x38 hull object
    u16 kind;             // +0x3a 0 "tpt", 1 "btg", 2 "sdh", 3 "spt", 4 "btm"
};
_Static_assert(sizeof(DevTurretInit) == 0x3c, "DevTurretInit");

// Creation data of the shield generator (ShieldGenHandler message 1, 0x48 bytes); +0x24..+0x2f and +0x46 are never written.
typedef struct DevShieldGenInit DevShieldGenInit;
struct DevShieldGenInit {
    ObjFrame frame;       // +0x00 locator "shld"
    f32 unset24[3];       // +0x24 unset (the generator clears its velocity)
    f32 scale;            // +0x30 actor +0x28
    u8 rec[16];           // +0x34 actor +0xbc.. (the health table the AI record reads)
    u16 owner;            // +0x44 hull object
};

// 0x004BA75E: creates the turrets and the shield generator on the hull from its locators. The five actor records named at actor
// +0xe4 / +0xe8 / +0xec / +0xf0 / +0xf4 must all exist (Actor_Find), otherwise nothing is made. Every locator group whose name
// starts "spt", "btm", "sdh", "tpt" or "btg" gets a turret (kind 3, 4, 2, 0, 1) that is sent an update of 1/30 s and
// remembered in +0x1b6[+0x1b4++] (the assert on the count of 0x20 only logs); then the "shld" locator gets the shield
// generator (id at +0x1f6, asserted). Original oddities: the result of Model_GetLocator is ignored, and a failed Obj_Create is
// skipped for the turrets but only asserted for the generator.
__attribute__((noinline)) void __cdecl Devastator_UpdateGroundTargets(void* vars)
{
    f32 dt = 0.033333335f;
    DevTurretInit turret;
    u8* a = VarAt(u8*, vars, 0x34);
    *(u32*)&turret.scale = VarAt(u32, a, 0x28);   // (an integer copy: no x87 quieting of NaNs)
    void* found[5];
    found[0] = Actor_Find((const char*)(a + VarAt(s32, a, 0xe4)));
    found[1] = Actor_Find((const char*)(a + VarAt(s32, a, 0xe8)));
    found[2] = Actor_Find((const char*)(a + VarAt(s32, a, 0xec)));
    found[3] = Actor_Find((const char*)(a + VarAt(s32, a, 0xf0)));
    found[4] = Actor_Find((const char*)(a + VarAt(s32, a, 0xf4)));
    turret.owner = VarAt(u16, VarAt(u8*, vars, 0x38), 0x198);
    for (s32 i = 0; i < 5; i++) {
        if (found[i] == NULL)
            return;
    }
    VarAt(s16, vars, 0x1b4) = 0;
    struct { char name[6]; u16 count; void* next; } iter;
    for (u8 more = Dev_LocatorIterFirst(VarAt(ModelInst*, vars, 0x30), &iter); more; more = Dev_LocatorIterNext(&iter)) {
        Model_GetLocator(VarAt(ModelInst*, vars, 0x30), (char*)&iter, 0, &turret.frame, NULL, 0);
        u16 id;
        s32 slot;
        if (iter.name[0] == 's' && iter.name[1] == 'p' && iter.name[2] == 't') { turret.kind = 3; slot = 4; }
        else if (iter.name[0] == 'b' && iter.name[1] == 't' && iter.name[2] == 'm') { turret.kind = 4; slot = 3; }
        else if (iter.name[0] == 's' && iter.name[1] == 'd' && iter.name[2] == 'h') { turret.kind = 2; slot = 1; }
        else if (iter.name[0] == 't' && iter.name[1] == 'p' && iter.name[2] == 't') { turret.kind = 0; slot = 0; }
        else if (iter.name[0] == 'b' && iter.name[1] == 't' && iter.name[2] == 'g') { turret.kind = 1; slot = 2; }
        else
            continue;
        turret.actor = found[slot];
        id = Obj_Create((void*)Devastator_TurretHandler, &turret, 2, Obj_Get(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198))->priority + 1);
        if (id != 0xffff) {
            msg_SendToList(id, 3, &dt);
            VarAt(u16, vars, 0x1b6 + VarAt(s16, vars, 0x1b4) * 2) = id;
            VarAt(s16, vars, 0x1b4) = VarAt(s16, vars, 0x1b4) + 1;
            if (VarAt(s16, vars, 0x1b4) >= 0x20)
                Assert_Fail("wdev->NumChildren < MAX_CHILD_OBJECTS", kDevFile, 0x371);
        }
    }
    DevShieldGenInit gen;
    memcpy(gen.rec, a + 0xbc, 0x10);
    *(u32*)&gen.scale = VarAt(u32, a, 0x28);
    gen.owner = VarAt(u16, VarAt(u8*, vars, 0x38), 0x198);
    Model_GetLocator(VarAt(ModelInst*, vars, 0x30), "shld", 0, &gen.frame, NULL, 0);
    VarAt(u16, vars, 0x1f6) = Obj_Create((void*)Devastator_ShieldGenHandler, &gen, 2,
                                          Obj_Get(VarAt(u16, VarAt(u8*, vars, 0x38), 0x198))->priority + 1);
    if (VarAt(u16, vars, 0x1f6) == 0xffff)
        Assert_Fail("wdev->GeneratorID != NODE_NIL", kDevFile, 0x37b);
    msg_SendToList(VarAt(u16, vars, 0x1f6), 3, &dt);
}
RE_HOOK(0x004BA75E, Devastator_UpdateGroundTargets);

// ---- round 12: Devastator_Handler -------------------------------------------------------------------------------------
// 0x004B8FA2: message handler of the star destroyer hull (actor type 0x37, model "wrld_dvstr", 0x2f4 bytes of vars).
// Vars (the first six are the shared header): +0 frame, +0x24 velocity, +0x30 model, +0x34 actor record, +0x38 AI, +0x3c draw
// radius, +0x40 / +0x44 scale / dip, +0x4c..+0x52 object list nodes, +0x54 hover phase, +0x70 / +0x80 quaternions,
// +0xe8..+0xf4 four hull section healths (the "f_N" nodes that can be shot off), +0xf8 shield up (1 until the generator dies), +0xf9 / +0xfa mask
// and count of the sections that are gone, +0xfc[4] vortex ids, +0x104[4] vortices that outlived their section, +0x10c[4]
// shield glows, +0x114[4] attachments (the hull sections as objects), +0x11c[4] detached pieces, +0x124 frames out of
// sight, +0x128 / +0x16c sound emitters (running flags +0x1b0 / +0x1b1), +0x1b2 state, +0x1b4 / +0x1b6[0x20] turret ids,
// +0x1f6 shield generator id, +0x1f8 saved frame, +0x2bc glows.
// State +0x1b2: 0 new (becomes 1), 1 flying (path, sections, vortices), 2 wreck falling, 3 landed (tilting), 4 done (explodes
// and deletes itself). The vortex ids are told of the break up with a note (type 9, kind 0x10); the turret, shield generator
// and vortex objects report their death with a note of kind 0xf (word 2: 0 turret, 1 shield generator, 2 vortex).
// The asserts only log. The hit message with an impact record (+8) does nothing without it but still deletes the shot.
s32 __cdecl Devastator_Handler(GameObj* obj, s16 msg, void* data)
{
    u8* vars = (u8*)obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        obj->mem = gsys_malloc(0x2f4, 0);
        vars = (u8*)obj->mem;
        if (obj->mem == NULL)
            Assert_Fail("obj->data", kDevFile, 0x6ae);
        obj->flags |= 0x100;
        VarAt(u8*, vars, 0x34) = a;
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst("wrld_dvstr");
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("wdev->inst != NULL", kDevFile, 0x6b7);
        if (g_DevastatorLevelState == 0) {
            g_DevastatorLevelState = 1;
            Dev_TexAnim_Add("vacuum", 0x80, 0x10, 10.0f, 1);
            Dev_TexAnim_Add("vacuum", 0x90, 0x10, 25.0f, 1);
            Dev_TexAnim_Add("vacuum", 0xa0, 0x10, 25.0f, 1);
            Dev_TexAnim_Add("vacuum", 0xb0, 0x10, 25.0f, 1);
        }
        VarAt(u32, vars, 0) = *(u32*)(a + 0x10);
        VarAt(u32, vars, 4) = *(u32*)(a + 0x14);
        VarAt(u32, vars, 8) = *(u32*)(a + 0x18);
        Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        volatile f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x40) = inv * *(f32*)(a + 0x28);
        HalMatrix* mtx = (HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28);
        hal_MtxSetScale(mtx, inv * *(f32*)(a + 0x28), inv * *(f32*)(a + 0x2c), inv * *(f32*)(a + 0x30));
        hal_MtxRotateX(mtx, *(f32*)(a + 0x1c));
        hal_MtxRotateY(mtx, *(f32*)(a + 0x20));
        hal_MtxRotateZ(mtx, *(f32*)(a + 0x24));
        hal_MtxAddTranslation(mtx, VarAt(f32, vars, 0), VarAt(f32, vars, 4), VarAt(f32, vars, 8));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0x4c) = List_Insert(g_ObjLists[14], obj);
        VarAt(u16, vars, 0x4e) = List_Insert(g_ObjLists[0x19 - (*(s32*)(a + 0xb4) != 1)], obj);
        VarAt(u16, vars, 0x50) = List_Insert(g_ObjLists[5], obj);
        if (*(s32*)(a + 0xb8) != 0)
            VarAt(u16, vars, 0x52) = List_Insert(g_ObjLists[0xd - (*(s32*)(a + 0xb4) != 1)], obj);
        else
            VarAt(u16, vars, 0x52) = 0xffff;
        VarAt(f32, vars, 0x3c) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x40);
        VarAt(u32, vars, 0x124) = 0;
        AiSys_Create((AiRec**)(vars + 0x38), 0, obj, (void*)Devastator_OnAiReset_A, NULL);
        Devastator_UpdateGroundTargets(vars);
        Devastator_SplitDebris(vars, NULL);
        const char* pathName = (const char*)a + *(s32*)(a + 0x8c);
        if (pathName[0] != '-') {
            u8* link = Actor_Find(pathName);
            if (link == NULL)
                Assert_Fail("Spline != NULL", kDevFile, 0x6f0);
            AiMove_StartPathA(VarAt(AiRec*, vars, 0x38), link, *(f32*)(a + 0x90), *(f32*)(a + 0x9c), *(u32*)(a + 0x94),
                              *(u32*)(a + 0x98), 0);
            AiMove_SetVar40(VarAt(AiRec*, vars, 0x38), *(f32*)(a + 0xa0));
            AiMove_SetFlags(VarAt(AiRec*, vars, 0x38), 4, 0);
        }
        VarAt(u8, vars, 0x1b0) = 1;
        sndAddEmitterEx(vars + 0x128, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 34.0f, 0.8f, 7, 0x38, 1, 0x7f, 0x50);
        VarAt(u8, vars, 0x1b1) = 1;
        sndAddEmitterEx(vars + 0x16c, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 14.0f, 0.6f, 7, 0x14, 1, 0x78, 0x28);
        Sfx_AttachCraftGlows(vars + 0x2bc, VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_DESTROY: {
        for (s32 i = 0; i < VarAt(s16, vars, 0x1b4); i++) {
            if (VarAt(u16, vars, 0x1b6 + i * 2) != 0xffff)
                Obj_Delete(VarAt(u16, vars, 0x1b6 + i * 2));
        }
        for (s32 i = 0; i < 4; i++) {
            if (VarAt(u16, vars, 0x10c + i * 2) != 0xffff)
                Obj_Delete(VarAt(u16, vars, 0x10c + i * 2));
            if (VarAt(u16, vars, 0xfc + i * 2) != 0xffff)
                Obj_Delete(VarAt(u16, vars, 0xfc + i * 2));
        }
        if (VarAt(u16, vars, 0x1f6) != 0xffff)
            Obj_Delete(VarAt(u16, vars, 0x1f6));
        if (VarAt(u8, vars, 0x1b0) == 1)
            sndRemoveEmitter(vars + 0x128);
        if (VarAt(u8, vars, 0x1b1) == 1)
            sndRemoveEmitter(vars + 0x16c);
        Ai_OnDestroyed(VarAt(AiRec*, vars, 0x38), Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) <= 0, VarAt(u8*, vars, 0x34), 0,
                       (s32*)(VarAt(u8*, vars, 0x34) + 0x70));
        AiSys_Destroy((AiRec**)(vars + 0x38));
        Sfx_FreeGlows(vars + 0x2bc);
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        u8* a = VarAt(u8*, vars, 0x34);
        switch ((s32)VarAt(s16, vars, 0x1b2)) {
        case 0:
            VarAt(u16, vars, 0x1b2) = 1;
            // fall through
        case 1:
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(a + 0x34));
            AiMove_Update(VarAt(AiRec*, vars, 0x38), dt);
            if (VarAt(u8, VarAt(u8*, vars, 0x38), 0x112) == 0)
                Frame_SetRotation((ObjFrame*)vars, *(f32*)(a + 0x1c), *(f32*)(a + 0x20), *(f32*)(a + 0x24));
            memcpy(vars + 0x1f8, vars, 0x30);
            Devastator_UpdateState(vars, dt);
            Devastator_UpdateSpin(vars, dt);
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x40));
            Devastator_SpawnEffects_C(vars);
            Devastator_UpdateVacuumPull(vars);   // (the original also pushes dt, which the callee ignores)
            if (VarAt(u8, vars, 0xd9) != 0) {
                // the hull breaks apart: the vortices are told, the state goes to 2
                u8 note[0x20];
                note[0x18] = 0x10;
                *(u16*)(note + 0) = obj->id;
                *(u16*)(note + 2) = 0;
                for (s32 i = 0; i < 4; i++) {
                    if (VarAt(u16, vars, 0xfc + i * 2) != 0xffff) {
                        msg_SendToList(VarAt(u16, vars, 0xfc + i * 2), 9, note);
                        VarAt(u16, vars, 0xfc + i * 2) = 0xffff;
                    }
                }
                VarAt(u16, vars, 0x1b2) = 2;
                if (VarAt(u8, vars, 0x1b1) == 1) {
                    VarAt(u8, vars, 0x1b1) = 0;
                    sndRemoveEmitter(vars + 0x16c);
                }
                Actor_ApplyFlags(*(s32*)(a + 0x78), *(s32*)(a + 0x7c), *(s32*)(a + 0x70), *(s32*)(a + 0x74), *(s32*)(a + 0x80),
                                 *(s32*)(a + 0x84));
                Node_Remove(VarAt(u16, vars, 0x4e), obj);
                VarAt(u16, vars, 0x4e) = 0xffff;
                Obj_SetFlag10(obj);
                Ai_CountMode1(obj);
            }
            break;
        case 2:
            L3d_CheckZone((ObjBody*)vars, dt, (u16*)(a + 0x34));
            Devastator_UpdateDebrisFall(vars, dt);
            Devastator_UpdateState(vars, dt);
            Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x40));
            break;
        case 3: {
            Devastator_UpdateTilt(vars, dt);
            f32 scale[3];
            ((u32*)scale)[0] = VarAt(u32, vars, 0x40);
            ((u32*)scale)[2] = ((u32*)scale)[0];
            ((u32*)scale)[1] = VarAt(u32, vars, 0x44);
            Frame_ToMatrixScaled((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, (HalVec3*)scale);
            break;
        }
        case 4:
            Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x3c) * 3.0f);
            Devastator_PlaySfx_23((HalVec3*)vars);
            Obj_Delete(obj->id);
            return 1;
        default:
            break;
        }
        if (*(s32*)(a + 0x88) == 0 || L3d_IsNearViewer((HalVec3*)vars) != 0) {
            VarAt(s32, vars, 0x124) = 0;
        } else {
            VarAt(s32, vars, 0x124) = VarAt(s32, vars, 0x124) + 1;
            if (VarAt(s32, vars, 0x124) > 0x14) {   // out of sight for 21 updates: the hull is removed
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (VarAt(u8, vars, 0x2bc) != 0xff)
            Sfx_AnimateGlows(vars + 0x2bc, VarAt(ModelInst*, vars, 0x30), *(f32*)data);
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        ModelInst* inst = VarAt(ModelInst*, vars, 0x30);
        if (Model_Draw(args[0], inst, (ObjFrame*)vars, VarAt(f32, vars, 0x3c)) != 0 && VarAt(u8, vars, 0x2bc) != 0xff)
            Sfx_DrawGlows(vars + 0x2bc, inst, (u8*)data);
        if (VarAt(u8, vars, 0x1b0) != 0) {
            HalVec3 center;
            Object_GetCenter(inst, &center);
            snd3d_SetEmitter(vars + 0x128, &center, (HalVec3*)(vars + 0x24), 0x7f);
        }
        if (VarAt(u8, vars, 0x1b1) != 0) {
            ObjFrame vent;
            Model_GetLocator(inst, "vacu0", 0, &vent, NULL, 0);
            snd3d_SetEmitter(vars + 0x16c, (HalVec3*)&vent, (HalVec3*)(vars + 0x24), 0x78);
        }
        for (s32 i = 0; i < 4; i++) {
            if (VarAt(u16, vars, 0x11c + i * 2) != 0xffff)
                msg_SendToList(VarAt(u16, vars, 0x11c + i * 2), 0xe, data);
        }
        break;
    }
    case MSG_HIT: {   // data = the hit record: +0 shot object, +6 damage, +8 impact (a node record whose +0x24 names the node)
        u8* hit = (u8*)data;
        if (*(u32*)(hit + 8) != 0) {
            if (VarAt(u8, vars, 0xf8) == 0) {
                Sfx_SpawnImpactByType(hit);
                sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 24.0f, 0.7f, 0, 0x2a, 0x7f, 0x50);
            } else {
                // (the shield generator is gone: the shot fireballs at the point where it entered)
                f32 point[3];
                Sfx_BacktrackPos(*(f32**)(hit + 8), NULL, point, 0.2f);
                Fireball_SpawnEx((HalVec3*)point, 0.2f, 0.8f, NULL);
                sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 24.0f, 0.3f, 0, 0x35, 0x7f, 0x46);
            }
            const char* name;
            if (VarAt(s16, vars, 0x1b2) < 3 && *(u32*)(*(u8**)(hit + 8) + 0x24) != 0 &&
                (name = *(const char**)(*(u8**)(hit + 8) + 0x24), name[0] == 'f') && name[1] == '_' && VarAt(u8, vars, 0xf8) == 0) {
                // a hull section node "f_?N": its health (+0xe8[N-1]) takes the damage and at 0 it breaks off
                s32 which = (s8)name[3] - 0x31;
                if (which < 0 || which > 3)
                    Assert_Fail("which >= 0 && which <= 3", kDevFile, 0x7fb);
                if (VarAt(s32, vars, 0xe8 + which * 4) > 0) {
                    VarAt(s32, vars, 0xe8 + which * 4) = VarAt(s32, vars, 0xe8 + which * 4) - *(u16*)(hit + 6);
                    if (!(VarAt(s32, vars, 0xe8 + which * 4) > 0)) {
                        if (VarAt(u16, vars, 0xfc + which * 2) != 0xffff) {
                            // the section's vortex is told to fade (and is remembered at +0x104 until it reports back)
                            u8 note[0x20];
                            note[0x18] = 0x10;
                            *(u16*)(note + 0) = obj->id;
                            *(u16*)(note + 2) = 0;
                            msg_SendToList(VarAt(u16, vars, 0xfc + which * 2), 9, note);
                            VarAt(u16, vars, 0x104 + which * 2) = VarAt(u16, vars, 0xfc + which * 2);
                            VarAt(u16, vars, 0xfc + which * 2) = 0xffff;
                        }
                        if (VarAt(u16, vars, 0x114 + which * 2) != 0xffff) {
                            // the section's attachment object turns into a flying piece
                            f32 params[12];
                            SfxObj_InitDetachParams(params);
                            ObjFrame* piece = Obj_GetFrame(VarAt(u16, vars, 0x114 + which * 2));
                            HalMatrix world;
                            SfxObj_GetWorldMatrix(Model_FindNode(VarAt(ModelInst*, vars, 0x30), name, NULL), &world);
                            params[8] = piece->pos.x - ((f32*)&world)[9];   // (velocity: the piece's drift from the node)
                            params[9] = piece->pos.y - ((f32*)&world)[10];
                            params[10] = piece->pos.z - ((f32*)&world)[11];
                            params[2] = 0.0f;
                            params[3] = 0.3f;
                            params[4] = 0.0f;
                            params[5] = 1.2f;
                            params[11] = 45.0f;
                            params[6] = -1.0f;
                            VarAt(u16, vars, 0x11c + which * 2) = Dev_Detach(params, obj, name);
                            Obj_Delete(VarAt(u16, vars, 0x114 + which * 2));
                            VarAt(u16, vars, 0x114 + which * 2) = 0xffff;
                            VarAt(u8, vars, 0xf9) = VarAt(u8, vars, 0xf9) | (u8)(1 << which);
                            VarAt(u16, vars, 0xfa) = VarAt(u16, vars, 0xfa) + 1;
                        }
                    }
                }
            }
        }
        if (*(u16*)hit != 0xffff)
            Obj_Delete(*(u16*)hit);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    case 9: {   // notes: kind 1 sets the path wait parameters, kind 0xf reports the death of a child
        u8* d = (u8*)data;
        if (d[0x18] == 1) {
            AiMove_SetPathParams(VarAt(AiRec*, vars, 0x38), *(u32*)d, d[9], d[0xa], d[8], *(u32*)(d + 4));
        } else if (d[0x18] == 0xf) {
            switch (*(s16*)(d + 2)) {
            case 0:   // a turret
                for (s32 i = 0; i < VarAt(s16, vars, 0x1b4); i++) {
                    if (VarAt(u16, vars, 0x1b6 + i * 2) == *(u16*)d)
                        VarAt(u16, vars, 0x1b6 + i * 2) = 0xffff;
                }
                break;
            case 1: {   // the shield generator: its glows go, the hull becomes vulnerable
                VarAt(u16, vars, 0x1f6) = 0xffff;
                VarAt(u8, vars, 0xf8) = 0;
                for (s32 i = 0; i < 4; i++) {
                    if (VarAt(u16, vars, 0x10c + i * 2) != 0xffff) {
                        Obj_Delete(VarAt(u16, vars, 0x10c + i * 2));
                        VarAt(u16, vars, 0x10c + i * 2) = 0xffff;
                    }
                }
                u8* a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0xc8), *(s32*)(a + 0xcc), *(s32*)(a + 0xc0), *(s32*)(a + 0xc4), *(s32*)(a + 0xd0),
                                 *(s32*)(a + 0xd4));
                break;
            }
            case 2:   // a vortex
                for (s32 i = 0; i < 4; i++) {
                    if (VarAt(u16, vars, 0x104 + i * 2) == *(u16*)d)
                        VarAt(u16, vars, 0x104 + i * 2) = 0xffff;
                }
                break;
            }
        }
        break;
    }
    case 0xf: {   // a detached piece has landed (its id is data +0)
        u8* d = (u8*)data;
        for (s32 i = 0; i < 4; i++) {
            if (VarAt(u16, vars, 0x11c + i * 2) != *(u16*)d)
                continue;
            u8 color[4] = {0xff, 0xff, 0xff, 0xff};
            VarAt(u16, vars, 0x11c + i * 2) = 0xffff;
            if (VarAt(u16, vars, 0x104 + i * 2) != 0xffff) {
                Obj_Delete(VarAt(u16, vars, 0x104 + i * 2));
                VarAt(u16, vars, 0x104 + i * 2) = 0xffff;
            }
            HalVec3 p0;
            ((u32*)&p0)[0] = *(u32*)(d + 4);
            ((u32*)&p0)[1] = *(u32*)(d + 8);
            ((u32*)&p0)[2] = *(u32*)(d + 0xc);
            const f32 big = 4.0f, three = 3.0f;
            Explosion_Spawn(&p0, 15.0f);
            Shockwave_Spawn(&p0);
            Devastator_PlaySfx_23((HalVec3*)vars);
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
// The three node names of a gun kind (yaw, pitch, third node) are pointers in front of its table row (the table at 0x6004B4
// starts with the aim offset, the names lie 0xc bytes before it: row k + 0x30 of the previous row, see DevastatorKind).
#define DevNodeName(kind, i) (*(const char**)((u8*)&g_DevKinds[(s32)(kind)] - 0xc + (i) * 4))

// 0x004BC67C: handler of the hull's turrets (kinds 0 "tpt", 1 "btg", 2 "sdh", 3 "spt", 4 "btm"; made by UpdateGroundTargets,
// creation data DevTurretInit). Vars (in the object's small memory block): +0 frame, +0x24 velocity (the hull's), +0x30 model,
// +0x34 actor record of the kind, +0x38 AI, +0x3c / +0x40 / +0x44 yaw / pitch / third node (their records +0x48 / +0x4c /
// +0x50), +0x54 matrix of the turret relative to the hull, +0x84 scale, +0x88 draw radius, +0x8c yaw, +0x90 pitch, +0x9c
// recoil, +0xa4 kind, +0xa6 hull object, +0xa8 / +0xaa object list nodes, +0xac state (0 alive, 1 dying), +0xb0 explosion timer,
// +0xb4 explosions left. Dying: three small explosions at random points of the turret 0..2 frames apart, then a big one and
// the object is deleted. The hull is told of the death with a note (kind 0xf, word 2 = 0).
s32 __cdecl Devastator_TurretHandler(GameObj* obj, s16 msg, void* data)
{
    u8* vars = (u8*)obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        u8* a = (u8*)data;
        const char* modelName = NULL;
        if ((obj->flags & 1) != 0)
            Assert_Fail("sizeof(WDEV_GUN_OBJECT_VARS) <= OBJ_UMEM_SMALL_SIZE", kDevFile, 0x8da);
        VarAt(u32, vars, 0x34) = *(u32*)a;
        switch ((s32)*(s16*)(a + 0x3a)) {
        case 0: modelName = "tpt"; break;
        case 1: modelName = "btg"; break;
        case 2: modelName = "sdh"; break;
        case 3: modelName = "spt"; break;
        case 4: modelName = "btm"; break;
        }
        VarAt(ModelInst*, vars, 0x30) = Model_CreateInst(modelName);
        if (VarAt(ModelInst*, vars, 0x30) == NULL)
            Assert_Fail("wgun->inst != NULL", kDevFile, 0x8e8);
        VarAt(u16, vars, 0xa4) = *(u16*)(a + 0x3a);
        memcpy(vars, a + 4, 0x30);
        VarAt(u32, vars, 0x2c) = 0;
        VarAt(u32, vars, 0x28) = 0;
        VarAt(u32, vars, 0x24) = 0;
        volatile f32 inv = 1.0f / VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x34);
        VarAt(f32, vars, 0x84) = inv * *(f32*)(a + 0x34);
        Frame_ToMatrix((HalMatrix*)((u8*)VarAt(ModelInst*, vars, 0x30) + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x84));
        obj->frame = vars;
        obj->inst = VarAt(ModelInst*, vars, 0x30);
        VarAt(u16, vars, 0xa8) = List_Insert(g_ObjLists[14], obj);
        VarAt(u16, vars, 0xaa) = List_Insert(g_ObjLists[6], obj);
        VarAt(void*, vars, 0x3c) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), DevNodeName(VarAt(s16, vars, 0xa4), 0), (void**)(vars + 0x48));
        VarAt(void*, vars, 0x40) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), DevNodeName(VarAt(s16, vars, 0xa4), 1), (void**)(vars + 0x4c));
        VarAt(void*, vars, 0x44) = Model_FindNode(VarAt(ModelInst*, vars, 0x30), DevNodeName(VarAt(s16, vars, 0xa4), 2), (void**)(vars + 0x50));
        VarAt(u32, vars, 0x8c) = 0;
        VarAt(u32, vars, 0x90) = 0;
        VarAt(f32, vars, 0x88) = VarAt(f32, *(u8**)VarAt(ModelInst*, vars, 0x30), 0x44) * VarAt(f32, vars, 0x84);
        AiSys_Create((AiRec**)(vars + 0x38), 0, obj, (void*)Devastator_OnAiReset_B, NULL);
        VarAt(u16, vars, 0xa6) = *(u16*)(a + 0x38);
        ObjFrame* hull = Obj_GetFrame(*(u16*)(a + 0x38));
        HalMatrix hullM, inv2;
        f32 rel[9];
        Frame_ToMatrix(&hullM, hull, 1.0f);
        ((f32*)&hullM)[11] = 0.0f;   // (the translation row is cleared: a pure rotation)
        ((f32*)&hullM)[10] = 0.0f;
        ((f32*)&hullM)[9] = 0.0f;
        hal_MtxInverse(&inv2, &hullM);
        HalVec3 d;
        volatile f32 dx = VarAt(f32, vars, 0) - hull->pos.x;
        volatile f32 dy = VarAt(f32, vars, 4) - hull->pos.y;
        volatile f32 dz = VarAt(f32, vars, 8) - hull->pos.z;
        d.x = dx; d.y = dy; d.z = dz;
        hal_MtxTransformPoint(&inv2, &d, (HalVec3*)(rel + 0));
        hal_MtxTransformPoint(&inv2, (HalVec3*)(vars + 0xc), (HalVec3*)(rel + 3));
        hal_MtxTransformPoint(&inv2, (HalVec3*)(vars + 0x18), (HalVec3*)(rel + 6));
        Frame_ToMatrix((HalMatrix*)(vars + 0x54), (ObjFrame*)rel, 1.0f);
        break;
    }
    case MSG_DESTROY:
        AiSys_Destroy((AiRec**)(vars + 0x38));
        Model_FreeInst(VarAt(ModelInst*, vars, 0x30));
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        ObjFrame* hull = Obj_GetFrame(VarAt(u16, vars, 0xa6));
        HalMatrix hullM, world;
        Frame_ToMatrix(&hullM, hull, 1.0f);
        hal_MtxMul(&hullM, (HalMatrix*)(vars + 0x54), &world);
        Frame_FromMatrix((ObjFrame*)vars, &world);
        VarAt(u32, vars, 0x24) = *(u32*)((u8*)hull + 0x24);
        VarAt(u32, vars, 0x28) = *(u32*)((u8*)hull + 0x28);
        VarAt(u32, vars, 0x2c) = *(u32*)((u8*)hull + 0x2c);
        u8* a = VarAt(u8*, vars, 0x34);
        switch ((s32)VarAt(s16, vars, 0xac)) {
        case 0:
            Devastator_UpdateTimers(vars, dt * 4.0f);
            Ai_SelectTarget(VarAt(AiRec*, vars, 0x38), *(s32*)(a + 0x7c), *(s32*)(a + 0x80), dt);
            Devastator_UpdateMove(vars, dt);
            if (Devastator_UpdateFollowLeader(vars) == 1)
                Ai_UpdateGun(VarAt(AiRec*, vars, 0x38), dt, 0, 0);
            break;
        case 1:
            Devastator_UpdateTimers(vars, dt * 4.0f);
            VarAt(volatile f32, vars, 0xb0) = VarAt(f32, vars, 0xb0) - dt;
            if (VarAt(f32, vars, 0xb0) > 0.0f)
                break;
            VarAt(s16, vars, 0xb4) = VarAt(s16, vars, 0xb4) - 1;
            if (VarAt(s16, vars, 0xb4) <= 0) {
                Explosion_Spawn((HalVec3*)vars, VarAt(f32, vars, 0x88) * 5.0f);
                sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 24.0f, 0.6f, 0, 0x22, 0x7d, 0x50);
                Obj_Delete(obj->id);
                return 1;
            }
            VarAt(f32, vars, 0xb0) = (f32)(crt_rand() % 3) * 0.033333335f;
            sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 24.0f, 0.4f, 0, 0x2a, 0x7e, 0x3c);
            {
                // a small explosion at a random point within +-radius / 2 of the turret (the y offset is always downward)
                f32 p[3];
                s32 n = crt_rand() & 0x7f;
                p[0] = ((f32)n - 64.0f) / (64.0f / (VarAt(f32, vars, 0x88) / 2.0f)) + VarAt(f32, vars, 0);
                volatile double y0 = VarAt(f32, vars, 4);
                n = crt_rand() & 0x7f;
                p[1] = (f32)(y0 - crt_fabs((double)(((f32)n - 64.0f) / (64.0f / (VarAt(f32, vars, 0x88) / 2.0f)))));
                n = crt_rand() & 0x7f;
                p[2] = ((f32)n - 64.0f) / (64.0f / (VarAt(f32, vars, 0x88) / 2.0f)) + VarAt(f32, vars, 8);
                Explosion_SpawnSmall((HalVec3*)p);
            }
            break;
        }
        Ai_DeleteIfOwned(VarAt(AiRec*, vars, 0x38));
        break;
    }
    case MSG_DRAW: {
        void** args = (void**)data;
        ModelInst* inst = VarAt(ModelInst*, vars, 0x30);
        Frame_ToMatrix((HalMatrix*)((u8*)inst + 0x28), (ObjFrame*)vars, VarAt(f32, vars, 0x84));
        HalMatrix* m;
        u8* info;
        switch ((s32)VarAt(s16, vars, 0xa4)) {
        case 2:   // pitch node: pitch then yaw; third node: recoil
            m = (HalMatrix*)(VarAt(u8*, vars, 0x40) + 0x1c);
            info = VarAt(u8*, vars, 0x4c);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, VarAt(f32, vars, 0x90));
            hal_MtxRotateY(m, VarAt(f32, vars, 0x8c));
            Obj_NodeMatrixEnd(m, info);
            m = (HalMatrix*)(VarAt(u8*, vars, 0x44) + 0x1c);
            info = VarAt(u8*, vars, 0x50);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, VarAt(f32, vars, 0x9c) * DevKind(vars)->unk2c);
            Obj_NodeMatrixEnd(m, info);
            break;
        case 4:   // yaw node, pitch node, third node pitched with the second
            m = (HalMatrix*)(VarAt(u8*, vars, 0x3c) + 0x1c);
            info = VarAt(u8*, vars, 0x48);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, VarAt(f32, vars, 0x8c));
            Obj_NodeMatrixEnd(m, info);
            m = (HalMatrix*)(VarAt(u8*, vars, 0x40) + 0x1c);
            info = VarAt(u8*, vars, 0x4c);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, VarAt(f32, vars, 0x90));
            Obj_NodeMatrixEnd(m, info);
            m = (HalMatrix*)(VarAt(u8*, vars, 0x44) + 0x1c);
            info = VarAt(u8*, vars, 0x50);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, VarAt(f32, vars, 0x90));
            Obj_NodeMatrixEnd(m, info);
            break;
        default:   // yaw node, pitch node, third node: recoil
            m = (HalMatrix*)(VarAt(u8*, vars, 0x3c) + 0x1c);
            info = VarAt(u8*, vars, 0x48);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateY(m, VarAt(f32, vars, 0x8c));
            Obj_NodeMatrixEnd(m, info);
            m = (HalMatrix*)(VarAt(u8*, vars, 0x40) + 0x1c);
            info = VarAt(u8*, vars, 0x4c);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxRotateX(m, VarAt(f32, vars, 0x90));
            Obj_NodeMatrixEnd(m, info);
            m = (HalMatrix*)(VarAt(u8*, vars, 0x44) + 0x1c);
            info = VarAt(u8*, vars, 0x50);
            Obj_NodeMatrixBegin(m, info);
            hal_MtxAddTranslation(m, 0.0f, 0.0f, VarAt(f32, vars, 0x9c) * DevKind(vars)->unk2c);
            Obj_NodeMatrixEnd(m, info);
            break;
        }
        Model_Draw(args[0], inst, (ObjFrame*)vars, VarAt(f32, vars, 0x88));
        break;
    }
    case MSG_HIT: {   // data = the hit record (+0 shot object, +6 damage)
        u8* hit = (u8*)data;
        if (Ai_GetHealth(VarAt(AiRec*, vars, 0x38)) > 0) {
            Sfx_SpawnImpactByType(hit);
            sndAddEmitter(NULL, (HalVec3*)vars, (HalVec3*)(vars + 0x24), 24.0f, 0.4f, 0, 0x2a, 0x7e, 0x3c);
            if (!(Ai_SubHealth(VarAt(AiRec*, vars, 0x38), *(u16*)(hit + 6)) > 0)) {
                VarAt(u16, vars, 0xac) = 1;
                VarAt(u16, vars, 0xb4) = 3;
                VarAt(u32, vars, 0xb0) = 0;
                Node_Remove(VarAt(u16, vars, 0xa8), obj);
                Node_Remove(VarAt(u16, vars, 0xaa), obj);
                List_Insert(g_ObjLists[10], obj);
                u8* a = VarAt(u8*, vars, 0x34);
                Actor_ApplyFlags(*(s32*)(a + 0x6c), *(s32*)(a + 0x70), *(s32*)(a + 0x64), *(s32*)(a + 0x68), *(s32*)(a + 0x74),
                                 *(s32*)(a + 0x78));
                Ai_ClearTarget(VarAt(AiRec*, vars, 0x38));
                Obj_SetFlag10(obj);
                u8 note[0x20];
                note[0x18] = 0xf;
                *(u16*)(note + 0) = obj->id;
                *(u16*)(note + 2) = 0;
                msg_SendToList(VarAt(u16, vars, 0xa6), 9, note);
            }
        }
        if (*(u16*)hit != 0xffff)
            Obj_Delete(*(u16*)hit);
        break;
    }
    case 7:
        Ai_ForwardHit(obj, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004BC67C, Devastator_TurretHandler);
