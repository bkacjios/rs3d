// Technology item pickup (original src/Objects/TechnologyItem.c, actor type 0x4c): 0x004ADF40..0x004AE811.
// Decompiled from ROGUE SQUADRON.EXE v1.0, verified against the disassembly.
//
// A model "r_pow" that rises out of the ground, hovers with a slow bob, spins about Y and is picked up when
// the player's craft comes within the cull radius. The pickup sets an upgrade bit in the player control flags
// (one of eight kinds), then the model shrinks away and the object deletes itself.
#include "Objects/objects.h"
#include "main/viewport.h"
#include "main/frame_step.h"

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\TechnologyItem.c";

RE_FUNC(0x004D9D30, ObjFrame*, __cdecl, Player_GetFrame, (s32 player));

#define g_TechPickups   RE_GLOBAL(0x007041DF, u8)    // number of items collected (HUD / statistics)
#define g_UpgradeFlags  RE_GLOBAL(0x0070423C, u32)   // player upgrade bits

// Level actor record of type 0x4c.
typedef struct TechItemActor TechItemActor;
struct TechItemActor {
    u16 type;            // +0x00 = 0x4c
    u16 field_02;
    u16 field_04;
    u16 objId;           // +0x06
    u8  pad_08[8];
    f32 pos[3];          // +0x10
    f32 rot[3];          // +0x1c
    f32 scale[3];        // +0x28
    u8  pad_34[0x38];
    s32 kind;            // +0x6c upgrade kind 0..7 (see kUpgradeBits)
    f32 riseHeight;      // +0x70 how far the item starts below its resting height
    f32 riseSpeed;       // +0x74 rise progress per second (0..1)
    f32 bobAmplitude;    // +0x78 amplitude of the hover bob (scaled by 0.25)
    f32 bobRate;         // +0x7c bob phase speed once the item has risen
    s32 collectCounter;  // +0x80 outcome when collected (Actor_ApplyFlags arguments)
    s32 collectDelta;    // +0x84
    s32 collectFlag;     // +0x88
    s32 collectState;    // +0x8c
};
_Static_assert(__builtin_offsetof(TechItemActor, kind) == 0x6c, "TechItemActor");
_Static_assert(__builtin_offsetof(TechItemActor, collectState) == 0x8c, "TechItemActor");

typedef struct TechItemVars TechItemVars;
struct TechItemVars {
    ModelInst* inst;     // +0x00
    TechItemActor* actor;// +0x04
    ObjBody body;        // +0x08 frame + velocity (velocity is only used as the sound direction)
    ModelNode* node;     // +0x38 model node "rot_a" (the spinning part)
    ModelNodeInfo* nodeInfo; // +0x3c its transform info
    f32 cullRadius;      // +0x40 pickup and draw radius
    f32 scale;           // +0x44 model scale, shrinks to 0 after pickup
    f32 amplitude;       // +0x48 rise height (actor +0x70 * 0.25)
    f32 riseT;           // +0x4c rise progress 0..1
    f32 riseRate;        // +0x50
    f32 riseOffset;      // +0x54 current rise offset
    f32 bobPhase;        // +0x58 -1..1, passed through sin(pi * x)
    f32 bobRate;         // +0x5c 0 until the item has risen
    f32 spin;            // +0x60 degrees about Y
    f32 hoverT;          // +0x64 0..1 draw-time hover phase
    f32 shrinkRate;      // +0x68 scale lost per update after pickup
    s8  unseen;          // +0x6c
    u8  collected;       // +0x6d
};
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(TechItemVars, node) == 0x38), "TechItemVars");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(TechItemVars, collected) == 0x6d), "TechItemVars");

static const u32 kUpgradeBits[8] = {
    CTRLF_ADV_BLASTERS, CTRLF_SEEKER_MISSILES, CTRLF_SEEKER_TORPEDOES, CTRLF_SEEKER_CLUSTER,
    CTRLF_ADV_SHIELD, CTRLF_ADV_MISSILES, CTRLF_ADV_TORPEDOES, CTRLF_ADV_BOMBS,
};

static const double kPi = 3.1415927410125732;   // the EXE's float pi, widened

// 0x004ADF40: handler for actor type 0x4c. Always returns 1.
s32 __cdecl TechItem_Handler(GameObj* obj, s16 msg, void* data)
{
    TechItemVars* v = ((TechItemVars*)(obj->mem));
    switch ((u16)msg) {
    case MSG_CREATE: {
        TechItemActor* a = ((TechItemActor*)(data));
        obj->flags |= OBJF_AI_IGNORE | OBJF_NO_TARGET;
        obj->frame = &v->body.frame;
        Frame_SetRotation(&v->body.frame, a->rot[0], a->rot[1], a->rot[2]);
        v->body.frame.pos.x = a->pos[0];
        v->body.frame.pos.y = a->pos[1];
        v->body.frame.pos.z = a->pos[2];
        v->body.vel.z = 0.0f;
        v->body.vel.y = 0.0f;
        v->body.vel.x = 0.0f;
        v->unseen = 0;
        v->actor = a;
        v->inst = Model_CreateInst("r_pow");
        if (v->inst == NULL)
            Assert_Fail("item->inst != NULL", kFile, 0x72);
        v->scale = 1.0f * a->scale[0];
        v->amplitude = a->riseHeight * 0.25f;
        v->riseT = 0.0f;
        v->riseRate = a->riseSpeed;
        v->riseOffset = 0.0f;
        v->bobPhase = 0.0f;
        v->bobRate = 0.0f;
        v->spin = 0.0f;
        v->hoverT = 0.0f;
        v->collected = 0;
        Frame_ToMatrix(ModelInst_Matrix(v->inst), &v->body.frame, v->scale);
        obj->inst = v->inst;

        f32 largest;
        if (a->scale[0] < a->scale[1]) {
            if (a->scale[2] < a->scale[1]) {
                v->inst->flags |= INSTF_SCALE_Y;
                largest = a->scale[1];
            } else {
                v->inst->flags |= INSTF_SCALE_Z;
                largest = a->scale[2];
            }
        } else if (a->scale[0] < a->scale[2]) {
            v->inst->flags |= INSTF_SCALE_Z;
            largest = a->scale[2];
        } else {
            largest = a->scale[0];
        }
        v->cullRadius = ((ModelDef*)(v->inst->def))->sphereScale * largest;
        List_Insert(g_ObjLists[10], obj);
        v->node = Model_FindNode(v->inst, "rot_a", ((void**)(&v->nodeInfo)));
        if (v->node == NULL)
            Assert_Fail("item->tnode_Krypton != NULL", kFile, 0x8b);
        break;
    }
    case MSG_DESTROY:
        v->actor->objId = 0xffff;
        if (v->collected == 0)
            Map_AllocNode(v->actor, (ObjFrame*)&((LevelActor*)v->actor)->pos);
        Model_FreeInst(v->inst);
        break;
    case MSG_UPDATE: {
        f32 dt = *((f32*)(data));
        if (v->collected == 0) {
            f32 lift = 0.0f;
            if (v->amplitude != 0.0f) {
                v->riseT = dt * v->riseRate + v->riseT;
                if (v->riseT > 1.0f) {
                    v->riseT = 1.0f;
                    v->bobRate = v->actor->bobRate;
                }
                v->riseOffset = ((f32)((1.0 - crt_cos(v->riseT * kPi / 2.0)) * v->amplitude));
                lift = v->riseOffset + 0.0f;
            }
            v->bobPhase = dt * v->bobRate + v->bobPhase;
            if (v->bobPhase > 1.0f)
                v->bobPhase = v->bobPhase - 2.0f;
            double bob = crt_sin(v->bobPhase * kPi);
            v->body.frame.pos.y = ((f32)(v->actor->pos[1] - (v->actor->bobAmplitude * 0.25 * bob + lift)));

            ObjFrame* pf = Player_GetFrame(0);
            f32 dx = pf->pos.x - v->body.frame.pos.x;
            f32 dy = pf->pos.y - v->body.frame.pos.y;
            f32 dz = pf->pos.z - v->body.frame.pos.z;
            if (dz * dz + dy * dy + dx * dx <= v->cullRadius * v->cullRadius) {
                g_TechPickups = g_TechPickups + 1;
                sndAddEmitter(NULL, &v->body.frame.pos, &v->body.vel, 18.0f, 0.5f, 0, 0x18, 0x50, 0x14);
                if (((u32)(v->actor->kind)) < 8)
                    g_UpgradeFlags |= kUpgradeBits[v->actor->kind];
                v->collected = 1;
                v->shrinkRate = v->scale / 2.0f;
                Actor_ApplyFlags(v->actor->collectFlag, v->actor->collectState, v->actor->collectCounter,
                                 v->actor->collectDelta, 0, 0);
            }
        } else {
            v->scale = v->scale - v->shrinkRate;
            if (v->scale <= 0.0f) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        v->spin = ((f32)(crt_fmod(90.0f * dt + v->spin, 360.0)));
        v->hoverT = v->hoverT + dt;
        if (v->hoverT >= 1.0f)
            v->hoverT = 0.0f;
        if (L3d_IsNearViewer(&v->body.frame.pos) != 0) {
            v->unseen = 0;
        } else {
            v->unseen = v->unseen + g_FrameTicks;
            if (v->unseen > 0x14)
                Obj_Delete(obj->id);
        }
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        HalMatrix* m = &v->node->local;
        ModelNodeInfo* info = v->nodeInfo;
        u32 nodeFlags = info->flags;
        hal_MtxIdentity(m);
        if (nodeFlags & NODE_PIVOT)
            hal_MtxAddTranslation(m, -info->pivot.x, -info->pivot.y, -info->pivot.z);
        if (nodeFlags & NODE_SCALE)
            hal_MtxPreScale(m, info->scale.x, info->scale.y, info->scale.z);
        if (nodeFlags & NODE_ROT)
            hal_MtxMulQuat(m, &info->rot);
        hal_MtxRotateY(m, v->spin);
        f32 hover = ((f32)(crt_sin(v->hoverT * 2.0f * kPi) * 0.5));
        hal_MtxAddTranslation(m, 0.0f, hover, 0.0f);
        if ((nodeFlags & NODE_OFFSET) && (nodeFlags & NODE_PIVOT))
            hal_MtxAddTranslation(m, info->offset.x + info->pivot.x, info->offset.y + info->pivot.y, info->offset.z + info->pivot.z);
        else if ((nodeFlags & NODE_OFFSET) && !(nodeFlags & NODE_PIVOT))
            hal_MtxAddTranslation(m, info->offset.x, info->offset.y, info->offset.z);
        else if (nodeFlags & NODE_PIVOT)
            hal_MtxAddTranslation(m, info->pivot.x, info->pivot.y, info->pivot.z);
        Frame_ToMatrix(ModelInst_Matrix(v->inst), &v->body.frame, v->scale);
        Model_Draw(args->view, v->inst, &v->body.frame, v->cullRadius);
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004ADF40, TechItem_Handler);
