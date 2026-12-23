// shared declarations for the object handlers (src/Objects/*.c).
#pragma once
#include "re/hook.h"
#include "gsys/base.h"
#include "hal/hal.h"
#include "main/object.h"
#include "main/particle_flags.h"
#include "main/sim.h"
#include "main/snd.h"
#include "main/sfx.h"    // Sfx_* (visual effects)
#include "craft/craft_fn.h"   // Math_Acos
#include "ai/ai.h"         // Ai_* / AiGroup_* / AiMove_*
#include "craft/craft_tuning.h"  // Model_FindNode
#include "craft/craft_obj.h"  // Model_CreateInst/FreeInst/Draw
#include "craft/craft_fire.h"  // hal_QuatFromUnitAxisAngle
#include "weapons/weapons.h"     // Object_GetCenter, Explosion_Spawn, Shockwave_Spawn
#include "main/extern.h"   // Assert_Fail, hal_Vec*
#include "world/level_actors.h"
#include <string.h>

// --- bindings to original functions of other areas -----------------------------------------
// (MusyX 3D sound): main/snd.h. AI: ai/ai.h. Math_Acos (0x568110) is in craft/craft_fn.h.
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));   // loads a resource by name
RE_FUNC(0x00568AC0, f32, __fastcall, hal_VecNormalizeTo, (HalVec3* out, HalVec3* in));   // returns the length
RE_FUNC(0x00488456, void, __cdecl, Shadow_CreateObject, (void* frame, f32 halfWidth, f32 halfLength, s32 type));


// Particle emitter creation parameters (types/24_renderfx.h ParticleEmitterParams), 0x80 bytes.
typedef struct ObjEmitterParams ObjEmitterParams;
struct ObjEmitterParams {
    f32 radius; f32 pos[3]; f32 vel[3]; f32 speedVar; f32 dir[3]; f32 side[3]; f32 spawnRadius;
    s16 spreadDir; s16 spreadSide; f32 rate; f32 rateVar; f32 rateDecay; f32 life; f32 lifeVar; f32 drag;
    f32 unk58; f32 unk5c; void* childHandler; u16* frames; u32* colors; u8 numFrames; u8 numColors; u16 pad6e;
    u16 sizeStart; u16 sizeEnd; s16 maxParticles; u16 pad76; u32 meshFlags; u16 flags; u16 pad7e;
};
RE_LAYOUT32(ObjEmitterParams, 0x80);
RE_FUNC(0x00473344, u16, __cdecl, Particle_CreateEmitter, (ObjEmitterParams* params));   // returns the object id
RE_VAR(0x00704CC4, u16 *, g_ParticleSprites);  // sprite material table (default emitter frames)

// --- globals shared by the object sources ---------------------------------------------------------------
#define g_Difficulty    RE_GLOBAL(0x00705508, u32)   // same text as craft/craft_fn.h
#define g_ObjLists      RE_ARRAY(0x007071A0, u16)   // object list ids (OBJLIST_*), see main/game.h
#define g_GameFlags     RE_ARRAY(0x0070547F, u8)    // mission flags [1..0x80], index 0 unused
#define g_GameCounters  RE_ARRAY(0x0070525C, s32)   // mission counters [1..0x80], index 0 unused
// WorldObjects.c: sets game flag `flag` to `state` and adds `delta` / `delta2` to two counters (0 index = skip).
void __cdecl Actor_ApplyFlags(s32 flag, s32 state, s32 counter, s32 delta, s32 counter2, s32 delta2);

// --- shared building blocks of the object code ---------------------------------------------------
// Every placed object keeps its variables in GameObj.mem. All vehicle-like types start with the same header
// (types/41_objects.h ObjVarsHeader): ObjBody at +0, ModelInst* at +0x30, the level actor record at +0x34
// and the AiSys* at +0x38. Per type fields follow.

// One-shot positional sound at an object: the originals pass pos + 0x24 bytes (pos + 3 vectors) as dir.
static inline void Obj_PlaySfx3D(HalVec3* pos, f32 maxDis, f32 comp, u16 fxId, u8 maxVol, u8 minVol)
{
    sndAddEmitter(NULL, pos, pos + 3, maxDis, comp, 0, fxId, maxVol, minVol);
}

// Starts a looping positional sound: emitter `em` follows the object at `vars` (pos = vars, dir = vars + 0x24,
// voice group 1). flags 7 or 0xf depending on the sound.
static inline void Obj_StartLoopSfxAt(void* em, void* vars, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol)
{
    HalVec3* pos = ((HalVec3*)(vars));
    sndAddEmitterEx(em, pos, pos + 3, maxDis, comp, flags, fxId, 1, maxVol, minVol);
}
// Same with the emitter stored inside the vars block at emOfs.

// Removes a looping emitter when its "running" byte is 1 (flagOfs / emitterOfs are offsets in the vars).
static inline void Obj_StopLoopSfxOf(u8* running, void* emitter)
{
    if (*running == 1) {
        *running = 0;
        sndRemoveEmitter(emitter);
    }
}

// Signed angle in degrees between two vectors, positive when the rotation from a to b is counter-clockwise
// seen from +Y. Copied once per object source file by the original compiler (inline helper).
static inline f32 Obj_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    // (the original stores the dot product and the length of a as f32 before the division; plain C keeps them in x87)
    volatile f32 dot = hal_VecDot(a, b);
    volatile f32 lenA = hal_VecLength(a);
    f32 deg = Math_Acos(dot / (hal_VecLength(b) * lenA)) * 57.29578f;
    HalVec3 a2 = {a->x, 0.0f, a->z};
    HalVec3 b2 = {b->x, 0.0f, b->z};
    HalVec3 cross;
    hal_VecCross(&cross, &a2, &b2);
    return !(cross.y >= 0.0f) ? -deg : deg;   // (also negated for NaN: fcomp 0.0 / test ah,1 / jne)
}

// Pitch variant: the sign comes from the second vector's height.
static inline f32 Obj_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    volatile f32 dot = hal_VecDot(a, b);
    volatile f32 lenA = hal_VecLength(a);
    f32 deg = Math_Acos(dot / (hal_VecLength(b) * lenA)) * 57.29578f;
    return 0.0f < b->y ? -deg : deg;
}

// CRT math of the game's static CRT (vendor code).
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));

// A value that is written to memory and read back: the original rounds it to 32 bits there.
#define Rounded(x) (*(volatile f32*)&(x))

static inline void Actor_ApplyEvent(const ActorEvent* e)
{
    Actor_ApplyFlags(e->flag, e->state, e->counter, e->delta, e->counter2, e->delta2);
}

typedef struct ActorPath {
    s32     name;           // offset from the start of the record; "-" = no path, "+" = follow that one
    f32     speed;
    u32     liftDist;       // the bits of two floats for AiMove_StartPathA (AiPath.liftDist, liftRoll)
    u32     liftRoll;
    f32     start;
} ActorPath;
typedef struct ActorFlightPath {
    s32     name;
    f32     speed;
    f32     speedVariance;
    u32     liftDist;       // as in ActorPath
    u32     liftRoll;
    f32     start;
} ActorFlightPath;

// Message 9: a note from the script or from another object; `kind` says what it holds.
typedef enum ActorNoteKind {
    NOTE_USER = 0, NOTE_PATH_WAIT = 1, NOTE_CLIP_SPEED = 2, NOTE_WALK = 3, NOTE_WEAPON = 4, NOTE_SPEED = 5, NOTE_RELAY_HIT = 6, NOTE_FOLLOW = 7, NOTE_SIDE = 8, NOTE_STOMP = 9, NOTE_WRECK = 10,
    NOTE_HALT = 0xc, NOTE_GO_ON = 0xd, NOTE_KILL = 0xe, NOTE_CHILD_GONE = 0xf, NOTE_FADE = 0x10
} ActorNoteKind;
typedef struct ActorNote {
    union {
        struct { u32 waitTime; s32 count; u8 counter, flag, flagValue; } wait;     // AiMove_SetPathParams
        struct { u32 unk_00; f32 speed, minSpeed, blendTime; u8 relative; } speed;  // AiMove_SetSpeed
        s32 side;
        struct { u16 id; s16 what; } child;
        f32 clipSpeed;
        struct { u32 what; f32 param1, param2, param3; u32 param4, param5; } user;     // the last two: the bits of floats
        struct { u16 sourceId; u16 damage; } hit;
        const char *follow;
        u8 weapon;
        struct { u16 id; u32 arg; } kill;       // whom to tell when it is done; the answer has the dead object's id
        u8 raw[0x18];
    };
    u8 kind;        // +0x18
    u8 pad_19[7];
} ActorNote;
RE_CHECK_LAYOUT(sizeof(ActorNote) == 0x20, "ActorNote");

// Hit flash timer shared by all vehicle types: t runs 0..1 after a hit while amp ramps up to 1 (first 0.2) and back
// down to 0; at t > 1 the timer parks at 1 and amp is 0. A timer already at 1 (or more) is idle.
static inline void Obj_StepFlashTimer(f32* t, f32* amp, f32 dt)
{
    if (*t < 1.0f) {
        *t = *t + dt;
        if (*t > 1.0f) {
            *t = 1.0f;
            *amp = 0.0f;
        } else if (*t < 0.2f) {
            *amp = *t * 5.0f;
        } else {
            *amp = 1.0f - (*t - 0.2f) * 1.25f;
        }
    }
}

// Start of every *_UpdateFollowLeader: the object's forward and up vectors are rebuilt from the saved
// copy of the 0x30 byte frame, rotated by pitch (about X) then yaw (about Y), so the group code sees them tilted.
static inline void Obj_TiltFrameForFollow(void* frame, const void* saved, f32 pitch, f32 yaw)
{
    ObjFrame* to = frame;
    const ObjFrame* from = saved;
    HalMatrix m;
    hal_MtxSetRotX(&m, pitch);
    hal_MtxRotateY(&m, yaw);
    hal_MtxTransformPoint(&m, (HalVec3*)&from->fwd, &to->fwd);
    hal_MtxTransformPoint(&m, (HalVec3*)&from->up, &to->up);
}

// Hover bob shared by the vehicle types: the phase (-1..1) advances by rate*dt, wraps by 2, and the object (a frame at
// vars+0) is shifted along the local up axis by sin(pi * phase) * actor amplitude * 0.25. The amplitude is a float in
// the level actor record (vars+0x34) at ampOfs.
static inline void Obj_Hover(HalVec3* pos, f32 dt, f32* phase, const f32* rate, const f32* height)
{
    *phase = dt * *rate + *phase;
    if (*phase > 1.0f)
        *phase = *phase - 2.0f;
    HalMatrix m;
    Frame_ToMatrix(&m, (ObjFrame*)pos, 1.0f);
    m.t.x = m.t.y = m.t.z = 0.0f;   // rotation only: the offset is added to the position below
    HalVec3 v = {0.0f, 0.0f, 0.0f};
    f32 amp = *height;
    v.y = ((f32)(crt_sin(((double)(*phase)) * 3.1415927410125732) * amp * 0.25));
    HalVec3 out;
    hal_MtxTransformPoint(&m, &v, &out);
    pos->x = pos->x + out.x;
    pos->y = pos->y + out.y;
    pos->z = pos->z + out.z;
}

// Animation clock shared by the walker types (AdvanceAnim). The phase (0..1 of the current clip) advances by
// dt / clip length; past 1 it restarts from the wrap value and the event cursor resets. Unless `hold` is set, the sound
// events of the clip fire when the phase reaches the next time of the `times` table (clip event times, 2.0 ends it);
// `actions` says which of the two sounds an event plays (0 = sfx0). IdxT is the type of the cursor.
#define OBJ_DEFINE_ADVANCE_ANIM(IdxT) \
static inline void Obj_AdvanceAnim_##IdxT(HalVec3* pos, f32 dt, u8 hold, f32* phase, const f32* length, const f32* wrap, \
                                          IdxT* event, f32* next, const f32* times, const s8* actions, \
                                          void(__cdecl* sfx0)(HalVec3*), void(__cdecl* sfx1)(HalVec3*)) \
{ \
    *phase = dt / *length + *phase; \
    if (*phase > 1.0f) { \
        *phase = *wrap; \
        *event = 0; \
        *next = times[*event]; \
    } else if (hold == 0 && *phase >= *next) { /* (not !(<): the original skips NaN too, test ah,1) */ \
        s32 act = actions[*event]; \
        *event = *event + 1; \
        if (act == 0) \
            sfx0(pos); \
        else \
            sfx1(pos); \
        *next = times[*event]; \
    } \
}
OBJ_DEFINE_ADVANCE_ANIM(s8)
OBJ_DEFINE_ADVANCE_ANIM(s16)
#define Obj_AdvanceAnim(IdxT, ...) Obj_AdvanceAnim_##IdxT(__VA_ARGS__)

// animation system (annotated there; the argument roles below come from the object code): MSVC __fastcall.
RE_FUNC(0x00583A70, s32, __fastcall, asys_Create, (void* data, void* targets));   // (ECX, EDX); returns the animation object handle
RE_FUNC(0x00583C00, void, __fastcall, asys_Free, (s32 handle));
RE_FUNC(0x00583C80, s32, __fastcall, asys_EnableTrack, (s32 handle, s32 track));     // returns the track handle
RE_FUNC(0x00583CE0, void, __fastcall, asys_DisableTrack, (s32 track));
RE_FUNC(0x00583F20, void, __fastcall, asys_SetLength, (s32 handle, f32 len));
RE_FUNC(0x00583E90, void, __fastcall, asys_SetTime, (s32 handle, f32 t));
RE_FUNC(0x00583F70, void, __fastcall, asys_Apply, (s32 handle));      // applies the animation to the model (src/hal/asys.c)

// --- original functions used by the handlers (signatures taken from the disassembly) -------------------
// Models (src/main/object.c): not decompiled yet, called through the original.
// Level map nodes (world): releases the node of a destroyed actor.
RE_FUNC(0x004CA9D0, s32, __cdecl, Map_AllocNode, (void* actor, ObjFrame* frame));
RE_FUNC(0x004CC03B, s32, __cdecl, L3d_IsNearViewer, (HalVec3* pos));   // nonzero while the viewer is close enough
// AI record lifetime (src/ai/ai_sys.c): the record plus `size` bytes of object vars; init(obj, vars, params).
u8 __cdecl AiSys_Create(AiRec** out, s32 size, GameObj* obj, void* init, void* params);
u8 __cdecl AiSys_Destroy(AiRec** ai);
void __cdecl Ai_DeleteIfOwned(AiRec* ai);
RE_FUNC(0x0048AEEF, void, __cdecl, Speech_Stub, (s32 id));   // empty in the retail build; handlers call it with 0x1f4 on hits
// Named actors and AI choice lists (ai/world)
RE_FUNC(0x004CBA48, void*, __cdecl, Actor_Find, (const char* name));                 // NULL if unknown
RE_FUNC(0x00403C00, u8, __cdecl, Ai_ForwardHit, (GameObj* obj, void* hit));
void __cdecl Atpt_SpawnEffects(const HalVec3* pos);   // ATPT.c
u8 __cdecl Model_IsVisible(void* view, ModelInst* inst, ObjFrame* frame, f32 scale);   // src/main/object.c
// WorldObjects.c
u32 __cdecl Actor_SpawnAlt(void* holder);

// Parameter block of message 10 sent to a freshly fired shell (the shell's handler reads leader, range and flag).
typedef struct ShotInit ShotInit;
struct ShotInit {
    u16 type;       // +0x00
    u16 leader;     // +0x02 group leader's object id
    u8  pad_04[8];
    f32 f0c;        // +0x0c
    f32 f10;        // +0x10
    f32 f14;        // +0x14
    f32 value;      // +0x18
    u8  flag;       // +0x1c
    u8  pad_1d[3];
};
RE_CHECK_LAYOUT(sizeof(ShotInit) == 0x20, "ShotInit");

// Body turning of the walker/droid types (Atst/TankDroid UpdateMove). The body has a yaw (yawOfs) and pitch (pitchOfs)
// in degrees relative to its frame. With a formation (AiGroup accepts) it turns toward the leader (relative to the
// frame, lowered by *drop); otherwise the angles ease back to straight ahead. A turn is at most
// dt * 30 * rate degrees; (null sfx callbacks and drop = unused) above 5 degrees the walking loop starts, under 0.001 it stops (and nothing else happens).
// The formation branch clamps pitch to [pitchLo, pitchHi] and, if yawLimit, yaw to +-yawLimit.
typedef void(__cdecl* ObjVarsFn)(void*);
typedef f32(__cdecl* ObjAngleFn)(HalVec3*, HalVec3*);
static inline void Obj_SteerBody(void* vars, AiRec* ai, f32 dt, f32* yawp, f32* pitchp, const f32* rate, const f32* drop, f32 pitchLo,
                                 f32 pitchHi, bool clampYaw, f32 yawLimit, ObjVarsFn startSfx, ObjVarsFn stopSfx,
                                 ObjAngleFn angleXZ, ObjAngleFn anglePitch)
{
    HalVec3* const kForward = ((HalVec3*)(RE_ADDR(0x005FD258)));   // (0, 0, 1)
    HalMatrix m;
    HalVec3 cur, dir, axis;
    bool follow = false;
    if (AiGroup_Leave(ai) == 1 && AiGroup_UpdateFormation(ai) == 1)
        follow = true;
    if (follow) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(ai, leaderBuf);
        HalMatrix inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(leader)), &local);
        if (drop != NULL)
            local.y = local.y - *drop;
        hal_VecNormalizeTo(&dir, &local);
        hal_MtxSetRotX(&m, (*pitchp));
        hal_MtxRotateY(&m, (*yawp));
        hal_MtxTransformPoint(&m, kForward, &cur);
    } else {
        hal_MtxSetRotX(&m, (*pitchp));
        hal_MtxRotateY(&m, (*yawp));
        hal_MtxTransformPoint(&m, kForward, &cur);
        dir = *kForward;
    }
    f32 angle = Math_Acos(hal_VecDot(&cur, &dir)) * 57.29578f;
    if (!(angle > 0.001f)) {
        if (stopSfx)
            stopSfx(vars);
        return;
    }
    if (startSfx && angle > 5.0f)
        startSfx(vars);
    f32 maxTurn = dt * 30.0f * *rate;
    if (maxTurn < angle)
        angle = maxTurn;
    HalVec3 target;
    hal_VecCross(&axis, &cur, &dir);
    hal_VecNormalize(&axis);
    HalQuat q;
    hal_QuatFromUnitAxisAngle(&q, &axis, angle);
    hal_QuatRotateVector(&q, &cur, &target);
    axis.x = target.x;
    axis.y = 0.0f;
    axis.z = target.z;
    angle = angleXZ(kForward, &axis);
    hal_MtxSetRotY(&m, -angle);
    hal_MtxTransformPoint(&m, &target, &axis);
    axis.x = 0.0f;
    (*yawp) = angle;
    (*pitchp) = anglePitch(kForward, &axis);
    if (follow) {
        if (clampYaw) {
            if ((*yawp) > yawLimit)
                (*yawp) = yawLimit;
            else if ((*yawp) < -yawLimit)
                (*yawp) = -yawLimit;
        }
        if ((*pitchp) > pitchHi)
            (*pitchp) = pitchHi;
        else if ((*pitchp) < pitchLo)
            (*pitchp) = pitchLo;
    }
}

// hal_Mtx* are __thiscall (ecx = matrix, 3 stack args, ret 0xc).
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));

RE_FUNC(0x005685F0, void, __thiscall, hal_MtxPreScale, (HalMatrix* m, f32 x, f32 y, f32 z));

// Smoke trail spawner (0x47EFC0) used by the crippled / dying object effects. The spawners they also use
// (Sfx_SpawnShockwave, Sfx_SpawnFireEmitter, Sfx_RandomDirFromCamera, ...) come from main/sfx.h.
RE_FUNC(0x0047EFC0, u16, __cdecl, Craft_SpawnSmoke, (u16 objId, ObjBody* at, f32 a, f32 b, f32 c));


// A random value in [-1, 1) as (rand & 0x7f) - 64 over `div`.
static inline f32 Obj_RandSigned(f32 div) { return ((f32)((crt_rand() & 0x7f) - 64)) / div; }
// Same for a range: random in [-range, range). The original divides after the rand call; Obj_RandSigned(64.0f / range) would
// make GCC spill the quotient as a rounded f32 across the call.
static inline f32 Obj_RandRange(const f32* range)
{
    s32 r = (crt_rand() & 0x7f) - 64;
    return (f32)r / (64.0f / *range);
}

// Random 1-in-3 smoke / smoke trail / fire emitter that follows a crippled object (the AI's object id sits at ai+0x198).
static inline void Obj_SpawnCrippleTrail(ObjBody* body, u16 id)
{
    switch (crt_rand() % 3) {
    case 0: Sfx_SpawnSmokeEmitter(&body->frame.pos, id, 2.0f, 0.7f, 1.2f, 1.5f); break;
    case 1: Craft_SpawnSmoke(id, body, 0.6f, 20.0f, 3.0f); break;
    case 2: Sfx_SpawnFireEmitter(&body->frame.pos, id, 1.0f, 0.5f, 0.0f, 5.0f); break;
    }
}

// Random unit tumble axis at vars+axisOfs (retried until non-zero) and a spin rate |rand/div| + base at vars+rateOfs.
static inline void Obj_RandomTumble(HalVec3* axis, f32* rate, f32 div, double base)
{
    do {
        axis->x = Obj_RandSigned(64.0f);
        axis->y = Obj_RandSigned(64.0f);
        axis->z = Obj_RandSigned(64.0f);
    } while (hal_VecLength(axis) == 0.0f);
    hal_VecNormalize(axis);
    *rate = ((f32)(crt_fabs(Obj_RandSigned(div)) + base));
}

// Draw-frame helpers shared by the Convoy / AttackCraft / Train / Devastator UpdateDrawFrames: the node's
// matrix is rebuilt from its rest position (ModelNodeInfo). Begin = identity, -pivot, scale, quaternion; the caller adds its rotations;
// End puts the pivot (plus offset) back.
static inline void Obj_NodeMatrixBegin(HalMatrix* m, const void* info)
{
    const ModelNodeInfo* n = info;
    u32 flags = n->flags;
    hal_MtxIdentity(m);
    if (flags & NODE_PIVOT)
        hal_MtxAddTranslation(m, -n->pivot.x, -n->pivot.y, -n->pivot.z);
    if (flags & NODE_SCALE)
        hal_MtxPreScale(m, n->scale.x, n->scale.y, n->scale.z);
    if (flags & NODE_ROT)
        hal_MtxMulQuat(m, (HalQuat*)&n->rot);
}
static inline void Obj_NodeMatrixEnd(HalMatrix* m, const void* info)
{
    const ModelNodeInfo* n = info;
    u32 flags = n->flags;
    if ((flags & NODE_OFFSET) && (flags & NODE_PIVOT))
        hal_MtxAddTranslation(m, n->offset.x + n->pivot.x, n->offset.y + n->pivot.y, n->offset.z + n->pivot.z);
    else if ((flags & NODE_OFFSET) && !(flags & NODE_PIVOT))
        hal_MtxAddTranslation(m, n->offset.x, n->offset.y, n->offset.z);
    else if (flags & NODE_PIVOT)
        hal_MtxAddTranslation(m, n->pivot.x, n->pivot.y, n->pivot.z);
}

// Message 0xb: what an object is, asked by whoever shoots at it
typedef struct ActorQuery {
    u16 unk_00;     // not read by those that answer
    u16 type;
    s32 health;     // +0x04 only things that blow up at once answer it (Destroyable.c)
} ActorQuery;

// Message 10 sent to the heavy shells (Turret type 1/4, Shuttle) right after they are fired.
typedef struct ShellInit ShellInit;
struct ShellInit {
    u16 type;      // 0
    u16 leader;    // group leader's object id
    f32 life;      // +4 seconds the shell may live (turrets: actor value / 30), 0 for the shuttle
    f32 p8;        // +8 (wingman proton torpedo: 10.0)
    f32 pC;        // +0xc (wingman: 6.0)
    f32 minusOne;  // +0x10 -1.0
    u8 mode;       // +0x14: 2 (turret) / 1 (shuttle) / 0 (wingman)
    u8 pad[3];
};
RE_FUNC(0x0040AA5C, u8, __cdecl, Ai_FindTargetNear, (void* ai, f32 dt, s32 range));   // 1 = a target is within range

// particle helpers (0x474B52: fills ObjEmitterParams with defaults, taking position/direction from `frame` when set;
// 0x473404: links emitter `id` to object `objId` with a local offset and velocity inheritance).
RE_FUNC(0x00474B52, void, __cdecl, Particle_InitParams, (ObjEmitterParams* p, void* frame, s32 unused));
RE_FUNC(0x00473404, void, __cdecl, Particle_AttachEmitter, (u16 id, u16 objId, f32* offset, f32 velInherit));
#define g_ParticleColors_as_u32 RE_VIEW(u32 *, g_ParticleColors)
