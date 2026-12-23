// animated model nodes of the craft (flaps, guns, turrets). Every *_AnimFlap / *_AnimGun /
// *_AnimTurret rebuilds a node's local matrix from its rest transform plus one or two rotations;
// the functions differ only in where the rotation goes relative to the rest rotation.
#pragma once
#include "craft/craft.h"
#include "craft/craft_fn.h"

// Rest transform of a model node (the `info` argument; the node definition record [I]).
typedef ModelNodeInfo NodeAnimInfo;

// Also bound elsewhere (Objects/objects.h binds them too: a TU must not include both).
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005685F0, void, __thiscall, hal_MtxPreScale, (HalMatrix* m, f32 x, f32 y, f32 z));

// The node's local matrix.
static inline HalMatrix* NodeAnim_Matrix(void* node)
{
    return &((ModelNode*)node)->local;
}

// Identity, then move the pivot to the origin and scale.
static inline void NodeAnim_Begin(HalMatrix* m, NodeAnimInfo* info)
{
    hal_MtxIdentity(m);
    if (info->flags & NODE_PIVOT)
        hal_MtxAddTranslation(m, -info->pivot.x, -info->pivot.y, -info->pivot.z);
    if (info->flags & NODE_SCALE)
        hal_MtxPreScale(m, info->scale.x, info->scale.y, info->scale.z);
}

static inline void NodeAnim_Rest(HalMatrix* m, NodeAnimInfo* info)
{
    if (info->flags & NODE_ROT)
        hal_MtxMulQuat(m, &info->rot);
}

// Back from the pivot, plus the offset.
static inline void NodeAnim_End(HalMatrix* m, NodeAnimInfo* info)
{
    if ((info->flags & NODE_OFFSET) && (info->flags & NODE_PIVOT))
        hal_MtxAddTranslation(m, info->offset.x + info->pivot.x, info->offset.y + info->pivot.y,
                              info->offset.z + info->pivot.z);
    else if ((info->flags & NODE_OFFSET) && !(info->flags & NODE_PIVOT))
        hal_MtxAddTranslation(m, info->offset.x, info->offset.y, info->offset.z);
    else if (info->flags & NODE_PIVOT)
        hal_MtxAddTranslation(m, info->pivot.x, info->pivot.y, info->pivot.z);
}

void __cdecl Awing_AnimFlap(void* node, NodeAnimInfo* info, f32 yawDeg);
void __cdecl Awing_AnimGun(void* node, NodeAnimInfo* info, f32 pitchDeg);
void __cdecl Naboo_AnimFlap(void* node, NodeAnimInfo* info, f32 pitchDeg);
void __cdecl Speeder_AnimFlap(HalMatrix* m, NodeAnimInfo* info, f32 pitchDeg);
void __cdecl Vwing_AnimFlap(void* node, NodeAnimInfo* info, f32 pitchDeg);
void __cdecl Falcon_AnimTurret(void* node, NodeAnimInfo* info, f32 deg, u8 axis);
void __cdecl Ywing_AnimTurret(void* node, NodeAnimInfo* info, f32 yawDeg, f32 pitchDeg);
