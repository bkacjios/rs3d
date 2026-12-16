// simulation: functions implemented in the simulation sources (src/main/message.cpp, object.cpp, ...).
// Same names and conventions as annotations/simulation/functions.tsv. Other areas may include this
// to call them directly (the calls then also work with the hooks disabled, via the original).
#pragma once
#include "re/hook.h"
#include "simulation/object.h"

// message.cpp
void __cdecl Node_InitPool();
void __cdecl Node_ShutdownPool();
u16 __cdecl List_Create(GameObj* owner);
u16 __cdecl List_Insert(u16 list, GameObj* obj);
void __cdecl Node_Remove(u16 node, GameObj* obj);
s32 __cdecl msg_SendToList(u16 list, s16 msg, void* data);
void __cdecl Obj_InitPool();
void __cdecl Obj_ShutdownPool();
void __cdecl Obj_DeleteLowestPriority();
u16 __cdecl Obj_Create(void* handler, void* params, u16 flags, s8 priority);
u16 __cdecl Obj_CreateAlt(void* handler, void* params, u16 flags, s8 priority);
void __cdecl Obj_AllocMem(GameObj* obj);
void __cdecl Obj_Delete(u16 id);
void __cdecl Obj_FreeMem(GameObj* obj);
GameObj* __cdecl Obj_Get(u16 id);
ObjFrame* __cdecl Obj_GetFrame(u16 id);
u16 __cdecl List_First(u16 list, ObjListIter* it);
u16 __cdecl List_Next(ObjListIter* it);
ObjFrame* __cdecl List_FirstFrame(u16 list, ObjListIter* it);
ObjFrame* __cdecl List_NextFrame(ObjListIter* it);
u16 __cdecl Obj_MakeRef(u16 ownerId, u16 targetId);
void __cdecl List_Free(u16 list);
u16 __cdecl Ref_GetId(u16 list);
u16 __cdecl Node_Next(u16 node);
u16 __cdecl Attach_CreateOffset(u16 parentId, HalVec3* offset);
u16 __cdecl Attach_CreateRelative(u16 parentId, ObjFrame* frame);
u16 __cdecl Attach_CreateAtLocator(u16 parentId, char* name, HalVec3* offset);
s32 __cdecl Attach_Handler(GameObj* obj, s16 msg, void* data);

// object.cpp
void __cdecl Frame_ToMatrix(HalMatrix* out, ObjFrame* f, f32 scale);
void __cdecl Frame_ToMatrixScaled(HalMatrix* out, ObjFrame* f, HalVec3* scale);
void __cdecl Frame_FromMatrix(ObjFrame* out, HalMatrix* m);
void __cdecl Frame_Orthonormalize(ObjFrame* f);
void __cdecl Frame_OrthonormalizeSnap(ObjFrame* f);
void __cdecl Frame_SetRotation(ObjFrame* f, f32 rx, f32 ry, f32 rz);
void __cdecl Frame_GetEuler(ObjFrame* f, f32* out);
s32 __cdecl Box_ContainsPoint(HalVec3* p, void* box, s32 ignoreY);
void __cdecl Model_UncacheDef(ModelDef* def);
s32 __cdecl Model_GetLocator(ModelInst* inst, char* name, s32 sub, ObjFrame* out, HalMatrix* mtx,
                             s32 useMtx);
s32 __cdecl Model_GetLocatorEx(ModelInst* inst, char* name, s32 sub, s32* index, ObjFrame* out,
                               HalMatrix* mtx, s32 useMtx);

// rsmath.cpp. Euler angles are (yaw, pitch, roll) in degrees, see Mtx_SetEulerRot.
void __cdecl Vec_SafeNormalize(HalVec3* v);
void __cdecl Vec_Scale(HalVec3* out, f32 s, HalVec3* v);
void __cdecl Vec_AddScaled(HalVec3* out, HalVec3* a, f32 s, HalVec3* b);
void __cdecl Math_SinCosDeg(f32 deg, f32* s, f32* c);
void __cdecl Mtx_SetEulerRot(HalMatrix* m, f32 yaw, f32 pitch, f32 roll);
void __cdecl Mtx_FromEuler(HalMatrix* m, f32 yaw, f32 pitch, f32 roll);
void __cdecl Mtx_FromPosEuler(HalMatrix* m, HalVec3* pos, f32* euler);
void __cdecl Euler_Lerp(f32* a, f32* b, f32 t, f32* out);   // per-angle Angle_Lerp
ModelDef* __cdecl Model_FindPooledDef(char* name);   // src/main/object.cpp
// rsmath.c, still original: matrix -> position and Euler angles (yaw, pitch, roll).
RE_FUNC(0x00477ADC, void, __cdecl, Mtx_ToEuler, (HalMatrix* m, HalVec3* pos, f32* euler));

// camera_util.c (camera.c in the original): does the ray origin..origin+delta hit the model
// instance (bounding sphere, then the model's collision shapes)? Fills out when not NULL;
// nonzero = hit.
struct WorldHit;
s32 __cdecl Model_RayTest(void* inst, HalVec3* origin, HalVec3* delta, struct WorldHit* out);
s32 __cdecl Model_RayTestShapes(void* inst, HalVec3* origin, HalVec3* delta, struct WorldHit* out);
