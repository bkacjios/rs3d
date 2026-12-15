// missions: shared declarations for the object handlers (src/Objects/*.cpp).
#pragma once
#include "re/hook.h"
#include "platform/base.h"
#include "renderer/hal.h"
#include "simulation/object.h"
#include "simulation/sim.h"
#include "audio/snd.h"
#include "simulation/craft_fn.h"   // Math_Acos
#include "simulation/ai.h"         // Ai_* / AiGroup_* / AiMove_* (simulation)
#include "simulation/craft_tuning.h"  // Model_FindNode
#include "simulation/craft_obj.h"  // Model_CreateInst/FreeInst/Draw
#include "simulation/craft_fire.h"  // hal_QuatFromUnitAxisAngle
#include "simulation/weapons.h"     // Object_GetCenter, Explosion_Spawn, Shockwave_Spawn
#include "simulation/extern.h"   // Assert_Fail, hal_Vec*
#include <string.h>

// --- bindings to original functions of other areas -----------------------------------------
// audio (MusyX 3D sound): audio/snd.h. simulation AI: simulation/ai.h. Math_Acos (0x568110) is in simulation/craft_fn.h.
RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));   // loads a resource by name
RE_FUNC(0x00568AC0, f32, __fastcall, hal_VecNormalizeTo, (HalVec3* out, HalVec3* in));   // returns the length
// Effects (audio, src/main/sfx_*.c)
RE_FUNC(0x0047FE00, void, __cdecl, Sfx_SpawnExplosionFlash,
        (s32 type, HalVec3* pos, HalVec3* dir, const u8* color, f32 startScale, f32 endScale, f32 lightScale, f32 life));
RE_FUNC(0x00483197, u16, __cdecl, Sfx_SpawnSmokeEmitter, (HalVec3* pos, s32 parentObj, f32 a, f32 b, f32 c, f32 d));
RE_FUNC(0x0047F7D4, void, __cdecl, Sfx_RandomConeDir,
        (HalVec3* out, HalVec3* vel, f32 len, s32 spreadDeg, s32 yawRange, s32 yawBase));
RE_FUNC(0x00485508, void, __cdecl, Sfx_SpawnSpriteDefault, (HalVec3* pos, s32 objId, f32 a, f32 b, f32 life));
RE_FUNC(0x004858E7, void, __cdecl, Sfx_GetObjectFace, (u16 objId, f32* origin, f32* edgeU, f32* edgeV, f32 scale));
RE_FUNC(0x0047F95D, void, __cdecl, Sfx_RandomRange, (f32* out, f32 lo, f32 hi));
RE_FUNC(0x0047F124, void, __cdecl, Sfx_SpawnDebris, (HalVec3* pos, HalVec3* vel, f32 spin, f32 life, f32 scale));
RE_FUNC(0x00488456, void, __cdecl, Shadow_CreateObject, (void* frame, f32 halfWidth, f32 halfLength, s32 type));


// Particle emitter creation parameters (renderer, types/24_renderer_renderfx.h ParticleEmitterParams), 0x80 bytes.
typedef struct ObjEmitterParams ObjEmitterParams;
struct ObjEmitterParams {
    f32 radius; f32 pos[3]; f32 vel[3]; f32 speedVar; f32 dir[3]; f32 side[3]; f32 spawnRadius;
    s16 spreadDir; s16 spreadSide; f32 rate; f32 rateVar; f32 rateDecay; f32 life; f32 lifeVar; f32 drag;
    f32 unk58; f32 unk5c; void* childHandler; u16* frames; u32* colors; u8 numFrames; u8 numColors; u16 pad6e;
    u16 sizeStart; u16 sizeEnd; s16 maxParticles; u16 pad76; u32 meshFlags; u16 flags; u16 pad7e;
};
_Static_assert(sizeof(ObjEmitterParams) == 0x80, "ObjEmitterParams");
RE_FUNC(0x00473344, u16, __cdecl, Particle_CreateEmitter, (ObjEmitterParams* params));   // returns the object id
#define g_ParticleSprites RE_GLOBAL(0x00704CC4, u16*)   // sprite material table (default emitter frames)

// --- globals shared by the object sources ---------------------------------------------------------------
#define g_Difficulty    RE_GLOBAL(0x00705508, u32)   // same text as simulation/craft_fn.h
#define g_ObjLists      RE_ARRAY(0x007071A0, u16)   // object list ids (OBJLIST_*), see platform/game.h
#define g_GameFlags     RE_ARRAY(0x0070547F, u8)    // mission flags [1..0x80], index 0 unused
#define g_GameCounters  RE_ARRAY(0x0070525C, s32)   // mission counters [1..0x80], index 0 unused
// Level actor table (Actor_LoadModels): +0x34 points to the array of actor records, indexed by actor number.
typedef struct LevelActorTable LevelActorTable;
struct LevelActorTable { u8 pad_00[0x34]; void** actors; };
#define g_LevelActors   RE_GLOBAL(0x00704040, LevelActorTable*)

// Parameter block of Obj_CreateAlt / MSG_CREATE_ALT (Actor_SpawnAlt reads the clone actor at +0xc): an object
// generator hands it to the object it spawns so the new object can report its death back.
typedef struct SpawnAltParams SpawnAltParams;
struct SpawnAltParams {
    const char* name;    // +0x00 name of the template actor that was chosen (a local buffer of the generator)
    void* appearObj;     // +0x04 actor record of the appear point (box, point or zone) or NULL
    HalVec3* appearPos;  // +0x08 its position (+0x10 in the record)
    void* clone;         // +0x0c actor record to clone (the level actor named by the generator)
    s32* killed;         // +0x10 generator's kill counter
    s32* alive;          // +0x14 generator's live counter
};
_Static_assert(sizeof(SpawnAltParams) == 0x18, "SpawnAltParams");

// WorldObjects.cpp: sets game flag `flag` to `state` and adds `delta` / `delta2` to two counters (0 index = skip).
void __cdecl Actor_ApplyFlags(s32 flag, s32 state, s32 counter, s32 delta, s32 counter2, s32 delta2);

// --- shared building blocks of the object code ---------------------------------------------------
// Every placed object keeps its variables in GameObj.mem. All vehicle-like types start with the same header
// (types/41_missions_objects.h ObjVarsHeader): ObjBody at +0, ModelInst* at +0x30, the level actor record at +0x34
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
static inline void Obj_StartLoopSfx(void* vars, u32 emOfs, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol)
{
    Obj_StartLoopSfxAt(((u8*)(vars)) + emOfs, vars, maxDis, comp, flags, fxId, maxVol, minVol);
}

// Removes a looping emitter when its "running" byte is 1 (flagOfs / emitterOfs are offsets in the vars).
static inline void Obj_StopLoopSfx(void* vars, u32 flagOfs, u32 emitterOfs)
{
    u8* v = ((u8*)(vars));
    if (v[flagOfs] == 1) {
        v[flagOfs] = 0;
        sndRemoveEmitter(v + emitterOfs);
    }
}

// Signed angle in degrees between two vectors, positive when the rotation from a to b is counter-clockwise
// seen from +Y. Copied once per object source file by the original compiler (inline helper).
static inline f32 Obj_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    f32 deg = Math_Acos(hal_VecDot(a, b) / (hal_VecLength(b) * hal_VecLength(a))) * 57.29578f;
    HalVec3 a2 = {a->x, 0.0f, a->z};
    HalVec3 b2 = {b->x, 0.0f, b->z};
    HalVec3 cross;
    hal_VecCross(&cross, &a2, &b2);
    return cross.y < 0.0f ? -deg : deg;
}

// Pitch variant: the sign comes from the second vector's height.
static inline f32 Obj_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    f32 deg = Math_Acos(hal_VecDot(a, b) / (hal_VecLength(b) * hal_VecLength(a))) * 57.29578f;
    return 0.0f < b->y ? -deg : deg;
}

// CRT math of the game's static CRT (platform vendor code).
RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));

// Raw access to a field of an object's variables block at a byte offset (for blocks whose struct is not mapped yet).
// Lvalue of type T at byte offset ofs of the object variable block vars.
#define VarAt(T, vars, ofs) (*(T*)((u8*)(vars) + (ofs)))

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

// Start of every *_UpdateFollowLeader: the object's forward and up vectors (vars+0xc, +0x18) are rebuilt from the saved
// copy of the 0x30 byte frame, rotated by pitch (about X) then yaw (about Y), so the group code sees them tilted.
static inline void Obj_TiltFrameForFollow(void* vars, const u8* saved, f32 pitch, f32 yaw)
{
    HalMatrix m;
    hal_MtxSetRotX(&m, pitch);
    hal_MtxRotateY(&m, yaw);
    hal_MtxTransformPoint(&m, (HalVec3*)(saved + 0xc), (HalVec3*)((u8*)vars + 0xc));
    hal_MtxTransformPoint(&m, (HalVec3*)(saved + 0x18), (HalVec3*)((u8*)vars + 0x18));
}

// Hover bob shared by the vehicle types: the phase (-1..1) advances by rate*dt, wraps by 2, and the object (a frame at
// vars+0) is shifted along the local up axis by sin(pi * phase) * actor amplitude * 0.25. The amplitude is a float in
// the level actor record (vars+0x34) at ampOfs.
static inline void Obj_UpdateHoverSpin(void* vars, f32 dt, u32 phaseOfs, u32 rateOfs, u32 ampOfs)
{
    f32* phase = &VarAt(f32, vars, phaseOfs);
    *phase = dt * VarAt(f32, vars, rateOfs) + *phase;
    if (*phase > 1.0f)
        *phase = *phase - 2.0f;
    HalMatrix m;
    Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
    HalVec3 v = {0.0f, 0.0f, 0.0f};
    f32 amp = *((f32*)(VarAt(u8*, vars, 0x34) + ampOfs));
    v.y = ((f32)(crt_sin(((double)(*phase)) * 3.1415927410125732) * amp * 0.25));
    HalVec3 out;
    hal_MtxTransformPoint(&m, &v, &out);
    HalVec3* pos = ((HalVec3*)(vars));
    pos->x = pos->x + out.x;
    pos->y = pos->y + out.y;
    pos->z = pos->z + out.z;
}

// Animation clock shared by the walker types (AdvanceAnim). The phase (0..1 of the current clip) advances by
// dt / clip length; past 1 it restarts from the wrap value and the event cursor resets. Unless `hold` is set, the sound
// events of the clip fire when the phase reaches the next time of the `times` table (clip event times, 2.0 ends it);
// `actions` says which of the two sounds an event plays (0 = sfx0). IdxT is the width of the cursor in the vars.
#define OBJ_DEFINE_ADVANCE_ANIM(IdxT) \
static inline void Obj_AdvanceAnim_##IdxT(void* vars, f32 dt, u8 hold, u32 phaseOfs, u32 lengthOfs, u32 wrapOfs, \
                                          u32 idxOfs, u32 nextOfs, const f32* times, const s8* actions, \
                                          void(__cdecl* sfx0)(HalVec3*), void(__cdecl* sfx1)(HalVec3*)) \
{ \
    f32* phase = &VarAt(f32, vars, phaseOfs); \
    *phase = dt / VarAt(f32, vars, lengthOfs) + *phase; \
    if (*phase > 1.0f) { \
        VarAt(u32, vars, phaseOfs) = VarAt(u32, vars, wrapOfs); \
        VarAt(IdxT, vars, idxOfs) = 0; \
        VarAt(f32, vars, nextOfs) = times[VarAt(IdxT, vars, idxOfs)]; \
    } else if (hold == 0 && !(*phase < VarAt(f32, vars, nextOfs))) { \
        s32 act = actions[VarAt(IdxT, vars, idxOfs)]; \
        VarAt(IdxT, vars, idxOfs) = VarAt(IdxT, vars, idxOfs) + 1; \
        if (act == 0) \
            sfx0(((HalVec3*)(vars))); \
        else \
            sfx1(((HalVec3*)(vars))); \
        VarAt(f32, vars, nextOfs) = times[VarAt(IdxT, vars, idxOfs)]; \
    } \
}
OBJ_DEFINE_ADVANCE_ANIM(s8)
OBJ_DEFINE_ADVANCE_ANIM(s16)
#define Obj_AdvanceAnim(IdxT, ...) Obj_AdvanceAnim_##IdxT(__VA_ARGS__)

// renderer animation system (annotated there; the argument roles below come from the object code): MSVC __fastcall.
RE_FUNC(0x00583A70, s32, __fastcall, asys_Create, (void* data, void* targets));   // (ECX, EDX); returns the animation object handle
RE_FUNC(0x00583C00, void, __fastcall, asys_Free, (s32 handle));
RE_FUNC(0x00583C80, s32, __fastcall, asys_EnableTrack, (s32 handle, s32 track));     // returns the track handle
RE_FUNC(0x00583CE0, void, __fastcall, asys_DisableTrack, (s32 track));
RE_FUNC(0x00583F20, void, __fastcall, asys_SetLength, (s32 handle, f32 len));

// --- original functions used by the handlers (signatures taken from the disassembly) -------------------
// Models (simulation, src/main/object.c): not decompiled yet, called through the original.
// audio effects
RE_FUNC(0x004815A1, u32, __cdecl, Sfx_AttachCraftGlows, (u8* glows, ModelInst* inst));
RE_FUNC(0x00481B7B, void, __cdecl, Sfx_FreeGlows, (u8* glows));
RE_FUNC(0x00481C4E, void, __cdecl, Sfx_AnimateGlows, (u8* glows, ModelInst* inst, f32 dt));
RE_FUNC(0x00481D18, void, __cdecl, Sfx_DrawGlows, (u8* glows, ModelInst* inst, void* drawArgs));
RE_FUNC(0x00485A4A, void, __cdecl, Sfx_SpawnImpactByType, (ObjHitMsg* hit));
// Level map nodes (simulation world): releases the node of a destroyed actor.
RE_FUNC(0x004CA9D0, s32, __cdecl, Map_AllocNode, (void* actor, ObjFrame* frame));
RE_FUNC(0x004CC03B, s32, __cdecl, L3d_IsNearViewer, (HalVec3* pos));   // nonzero while the viewer is close enough
// Named actors and AI choice lists (simulation ai/world)
RE_FUNC(0x004CBA48, void*, __cdecl, Actor_Find, (const char* name));                 // NULL if unknown
RE_FUNC(0x00403C00, u8, __cdecl, Ai_ForwardHit, (GameObj* obj, void* hit));
void __cdecl Atpt_SpawnEffects(void* vars);   // ATPT.cpp
// WorldObjects.cpp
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
_Static_assert(sizeof(ShotInit) == 0x20, "ShotInit");

// Body turning of the walker/droid types (Atst/TankDroid UpdateMove). The body has a yaw (yawOfs) and pitch (pitchOfs)
// in degrees relative to its frame. With a formation (AiGroup accepts) it turns toward the leader (relative to the
// frame, lowered by the float at dropOfs); otherwise the angles ease back to straight ahead. A turn is at most
// dt * 30 * rate degrees; (null sfx callbacks and dropOfs ~0 = unused) above 5 degrees the walking loop starts, under 0.001 it stops (and nothing else happens).
// The formation branch clamps pitch to [pitchLo, pitchHi] and, if yawLimit, yaw to +-yawLimit.
typedef void(__cdecl* ObjVarsFn)(void*);
typedef f32(__cdecl* ObjAngleFn)(HalVec3*, HalVec3*);
static inline void Obj_SteerBody(void* vars, f32 dt, u32 yawOfs, u32 pitchOfs, u32 rateOfs, u32 dropOfs, f32 pitchLo,
                                 f32 pitchHi, bool clampYaw, f32 yawLimit, ObjVarsFn startSfx, ObjVarsFn stopSfx,
                                 ObjAngleFn angleXZ, ObjAngleFn anglePitch)
{
    HalVec3* const kForward = ((HalVec3*)(0x005FD258));   // (0, 0, 1)
    f32* yawp = &VarAt(f32, vars, yawOfs);
    f32* pitchp = &VarAt(f32, vars, pitchOfs);
    HalMatrix m;
    HalVec3 cur, dir, axis;
    bool follow = false;
    if (AiGroup_Leave(VarAt(void*, vars, 0x38)) == 1 && AiGroup_UpdateFormation(VarAt(void*, vars, 0x38)) == 1)
        follow = true;
    if (follow) {
        f32 leaderBuf[12];
        f32* leader = AiGroup_GetLeaderPos(VarAt(void*, vars, 0x38), leaderBuf);
        HalMatrix inv;
        Frame_ToMatrix(&m, ((ObjFrame*)(vars)), 1.0f);
        hal_MtxInverse(&inv, &m);
        HalVec3 local;
        hal_MtxTransformPoint(&inv, ((HalVec3*)(leader)), &local);
        if (dropOfs != ~0u)
            local.y = local.y - VarAt(f32, vars, dropOfs);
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
    if (startSfx && !(angle <= 5.0f))
        startSfx(vars);
    f32 maxTurn = dt * 30.0f * VarAt(f32, vars, rateOfs);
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
            if (!((*yawp) <= yawLimit))
                (*yawp) = yawLimit;
            else if ((*yawp) < -yawLimit)
                (*yawp) = -yawLimit;
        }
        if (!((*pitchp) <= pitchHi))
            (*pitchp) = pitchHi;
        else if ((*pitchp) < pitchLo)
            (*pitchp) = pitchLo;
    }
}

// hal_MtxAddTranslation (renderer hooks it as __fastcall(m, x, y, z); the original is __thiscall with 3 stack args and
// `ret 0xc`; this binding follows the hook until renderer fixes both).
RE_FUNC(0x00568580, void, __fastcall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));

RE_FUNC(0x005685F0, void, __fastcall, hal_MtxPreScale, (HalMatrix* m, f32 x, f32 y, f32 z));   // same caveat

// More audio effect spawners used by the crippled / dying object effects (0x47F9B6: ring shockwave of `frame`, 0x48351C: fire
// emitter attached to object `parentObj`, 0x484BE7: random direction relative to the camera, 0x47EFC0: smoke trail).
RE_FUNC(0x0047F9B6, void, __cdecl, Sfx_SpawnShockwave, (s32 type, void* frame, void* dir, f32 a, f32 b, f32 c));
RE_FUNC(0x0048351C, u16, __cdecl, Sfx_SpawnFireEmitter, (HalVec3* pos, s32 parentObj, f32 a, f32 b, f32 c, f32 d));
RE_FUNC(0x00484BE7, void, __cdecl, Sfx_RandomDirFromCamera, (void* a, HalVec3* out, f32 b, s32 c, s32 d, s32 e));
RE_FUNC(0x0047EFC0, u16, __cdecl, Craft_SpawnSmoke, (u16 objId, ObjBody* at, f32 a, f32 b, f32 c));

RE_FUNC(0x004842B8, void, __cdecl, Sfx_GetObjectExtents, (u16 objId, f32* out, f32* out2));   // model half extents

// A random value in [-1, 1) as (rand & 0x7f) - 64 over `div`.
static inline f32 Obj_RandSigned(f32 div) { return ((f32)((crt_rand() & 0x7f) - 64)) / div; }

// Random 1-in-3 smoke / smoke trail / fire emitter that follows a crippled object (the AI's object id sits at ai+0x198).
static inline void Obj_SpawnCrippleTrail(void* vars)
{
    u16 id = VarAt(u16, VarAt(u8*, vars, 0x38), 0x198);
    switch (crt_rand() % 3) {
    case 0: Sfx_SpawnSmokeEmitter(((HalVec3*)(vars)), id, 2.0f, 0.7f, 1.2f, 1.5f); break;
    case 1: Craft_SpawnSmoke(id, ((ObjBody*)(vars)), 0.6f, 20.0f, 3.0f); break;
    case 2: Sfx_SpawnFireEmitter(((HalVec3*)(vars)), id, 1.0f, 0.5f, 0.0f, 5.0f); break;
    }
}

// Random unit tumble axis at vars+axisOfs (retried until non-zero) and a spin rate |rand/div| + base at vars+rateOfs.
static inline void Obj_RandomTumble(void* vars, s32 axisOfs, s32 rateOfs, f32 div, double base)
{
    HalVec3* axis = ((HalVec3*)(((u8*)(vars)) + axisOfs));
    do {
        axis->x = Obj_RandSigned(64.0f);
        axis->y = Obj_RandSigned(64.0f);
        axis->z = Obj_RandSigned(64.0f);
    } while (hal_VecLength(axis) == 0.0f);
    hal_VecNormalize(axis);
    VarAt(f32, vars, rateOfs) = ((f32)(crt_fabs(Obj_RandSigned(div)) + base));
}

// Draw-frame helpers shared by the Convoy / AttackCraft / Train / Devastator UpdateDrawFrames: the node matrix at
// node+0x1c is rebuilt from the node's info record `info` (flags +0x4c: 1 pivot at +0x50, 2 scale at +0x5c,
// 4 quaternion at +0x68, 8 offset at +0x78). Begin = identity, -pivot, scale, quaternion; the caller adds its rotations;
// End puts the pivot (plus offset) back.
static inline void Obj_NodeMatrixBegin(HalMatrix* m, u8* info)
{
    u32 flags = *((u32*)(info + 0x4c));
    f32* f = ((f32*)(info));
    hal_MtxIdentity(m);
    if (flags & 1)
        hal_MtxAddTranslation(m, -f[0x50 / 4], -f[0x54 / 4], -f[0x58 / 4]);
    if (flags & 2)
        hal_MtxPreScale(m, f[0x5c / 4], f[0x60 / 4], f[0x64 / 4]);
    if (flags & 4)
        hal_MtxMulQuat(m, ((HalQuat*)(info + 0x68)));
}
static inline void Obj_NodeMatrixEnd(HalMatrix* m, u8* info)
{
    u32 flags = *((u32*)(info + 0x4c));
    f32* f = ((f32*)(info));
    if ((flags & 8) && (flags & 1))
        hal_MtxAddTranslation(m, f[0x78 / 4] + f[0x50 / 4], f[0x7c / 4] + f[0x54 / 4], f[0x80 / 4] + f[0x58 / 4]);
    else if ((flags & 8) && !(flags & 1))
        hal_MtxAddTranslation(m, f[0x78 / 4], f[0x7c / 4], f[0x80 / 4]);
    else if (flags & 1)
        hal_MtxAddTranslation(m, f[0x50 / 4], f[0x54 / 4], f[0x58 / 4]);
}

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

// renderer particle helpers (0x474B52: fills ObjEmitterParams with defaults, taking position/direction from `frame` when set;
// 0x473404: links emitter `id` to object `objId` with a local offset and velocity inheritance).
RE_FUNC(0x00474B52, void, __cdecl, Particle_InitParams, (ObjEmitterParams* p, void* frame, s32 unused));
RE_FUNC(0x00473404, void, __cdecl, Particle_AttachEmitter, (u16 id, u16 objId, f32* offset, f32 velInherit));
#define g_ParticleColors RE_GLOBAL(0x00704CC8, u32*)
