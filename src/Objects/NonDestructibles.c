// Non-destructible scenery (original src/Objects/NonDestructibles.c, actor types 0x33 0x36 0x44 0x4b 0x4f):
// 0x004A0630..0x004A0BB2. Decompiled from ROGUE SQUADRON.EXE v1.0, verified against the disassembly.
//
// A placed model that shots only bounce off ("obstacle"). Type 0x4f is the variant that sits in the collision
// lists of objects (list 6/0x13) instead of the target lists (10/0x15) and applies its actor's counter/flag
// outcome when the player rams it (hit type 0xd). The object deletes itself after it has been out of view of
// the camera for 21 updates in a row.
#include "Objects/objects.h"
#include "main/viewport.h"
#include "main/frame_step.h"
#include "main/renderfx.h"

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\NonDestructibles.c";

// Level actor record (shared prefix: type, id, position, euler angles and scale in degrees/units).
typedef struct NonDestructibleActor NonDestructibleActor;
struct NonDestructibleActor {
    u16 type;            // +0x00 0x33 0x36 0x44 0x4b or 0x4f
    u16 field_02;
    u16 field_04;
    u16 objId;           // +0x06 written by Actor_Spawn, reset to 0xffff on destroy
    u8  pad_08[8];
    f32 pos[3];          // +0x10
    f32 rot[3];          // +0x1c yaw/pitch/roll for Frame_SetRotation
    f32 scale[3];        // +0x28
    u8  pad_34[0x28];
    RecordRef model;        // +0x5c model name
    s32 flag;            // +0x60 spawn gate (Actor_CheckSpawnCondition)
    s32 counter;         // +0x64
    s32 counterMin;      // +0x68
    s32 stageFlag;       // +0x6c nonzero: only one outcome block (Actor_GetStageCount)
    s32 skipTargetList;  // +0x70 nonzero: do not register in the target list
    s32 hitCounter;      // +0x74 outcome of ramming a type 0x4f object (Actor_ApplyFlags arguments)
    s32 hitDelta;        // +0x78
    s32 hitFlag;         // +0x7c
    s32 hitFlagState;    // +0x80
    s32 hitCounter2;     // +0x84
    s32 hitDelta2;       // +0x88
};
_Static_assert(__builtin_offsetof(NonDestructibleActor, model) == 0x5c, "NonDestructibleActor");
_Static_assert(__builtin_offsetof(NonDestructibleActor, hitDelta2) == 0x88, "NonDestructibleActor");

// Object variables (GameObj.mem). Unlike the vehicles the body does not start at +0.
typedef struct NonDestructibleVars NonDestructibleVars;
struct NonDestructibleVars {
    ModelInst* inst;     // +0x00
    ObjBody body;        // +0x04 frame + velocity (0x30)
    NonDestructibleActor* actor;  // +0x34
    f32 cullRadius;      // +0x38 model sphere scale * largest actor scale, passed to Model_Draw
    u8  unseen;          // +0x3c consecutive updates out of the viewer's range
    u8  spoke;           // +0x3d the "ramming" speech was queued
    u8  isRammable;      // +0x3e type 0x4f
    u8  visible;         // +0x3f the last Model_Draw drew the model
    SfxGlow glows;       // +0x40 (Sfx_AttachCraftGlows)
};
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(NonDestructibleVars, actor) == 0x34), "NonDestructibleVars");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(NonDestructibleVars, glows) == 0x40), "NonDestructibleVars");

// Hit types (ObjHitMsg.type) this object cares about.
enum { HIT_TYPE_SPECIAL = 7, HIT_TYPE_RAM = 0xd };

// 0x004A0B21: positional 3D sound at the object, velocity as direction.
void __cdecl NonDestructible_PlaySfx(NonDestructibleVars* v, u16 fxId)
{
    sndAddEmitter(NULL, &v->body.frame.pos, &v->body.vel, 24.0f, 0.8f, 0, fxId, 0x7f, 0x50);
}
RE_HOOK(0x004A0B21, NonDestructible_PlaySfx);

// 0x004A0B4F: when the player's own shot/ram hits a type 0x33 object for the first time, queue a comment.
void __cdecl NonDestructible_OnPlayerHit(NonDestructibleVars* v, ObjHitMsg* hit)
{
    if (v->actor->type == 0x33 && hit->shooterId == Player_GetObjId(0) && v->spoke == 0) {
        v->spoke = 1;
        Speech_Queue(0x15b, 0x73, 0.0f, 8);
    }
}
RE_HOOK(0x004A0B4F, NonDestructible_OnPlayerHit);

// 0x004A0630: handler for the five scenery actor types. Always returns 1.
s32 __cdecl NonDestructible_Handler(GameObj* obj, s16 msg, void* data)
{
    NonDestructibleVars* v = ((NonDestructibleVars*)(obj->mem));
    switch ((u16)msg) {
    case MSG_CREATE: {
        NonDestructibleActor* a = ((NonDestructibleActor*)(data));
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
        v->inst = Model_CreateInst(Record_At(a, a->model));
        if (v->inst == NULL)
            Assert_Fail("obstacle->inst != NULL", kFile, 0x96);
        v->inst->flags |= INSTF_KEEP_SPHERE;   // keep the sphere cache slot
        Frame_ToMatrixScaled(ModelInst_Matrix(v->inst),
                             &v->body.frame, ((HalVec3*)(a->scale)));
        obj->inst = v->inst;

        // The model's draw flags remember which axis is the longest one (0x400 y, 0x800 z); the cull radius
        // scales with the longest axis.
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

        List_Insert(g_ObjLists[0xe], obj);
        if (a->type == 0x4f) {
            v->isRammable = 1;
            if (a->skipTargetList == 0)
                List_Insert(g_ObjLists[0x13], obj);
            List_Insert(g_ObjLists[6], obj);
        } else {
            obj->flags |= OBJF_NO_TARGET;
            v->isRammable = 0;
            if (a->skipTargetList == 0)
                List_Insert(g_ObjLists[0x15], obj);
            List_Insert(g_ObjLists[10], obj);
        }
        Sfx_AttachCraftGlows(&v->glows, v->inst);
        v->visible = 1;
        v->spoke = 0;
        break;
    }
    case MSG_DESTROY:
        v->actor->objId = 0xffff;
        Map_AllocNode(v->actor, &v->body.frame);
        Sfx_FreeGlows(&v->glows);
        Model_FreeInst(v->inst);
        break;
    case MSG_UPDATE:
        if (L3d_IsNearViewer(&v->body.frame.pos) == 0) {
            v->unseen = v->unseen + g_FrameTicks;
            if (v->unseen > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        } else {
            v->unseen = 0;
        }
        if (v->visible != 0 && v->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&v->glows, v->inst, *((f32*)(data)));
        break;
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        v->visible = Model_Draw(args->view, v->inst, &v->body.frame, v->cullRadius);
        if (v->visible != 0 && v->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&v->glows, v->inst, data);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = ((ObjHitMsg*)(data));
        if (hit->type != HIT_TYPE_SPECIAL) {
            NonDestructibleActor* a = v->actor;
            if (hit->type == HIT_TYPE_RAM && v->isRammable == 1) {
                Actor_ApplyFlags(a->hitFlag, a->hitFlagState, a->hitCounter, a->hitDelta, a->hitCounter2, a->hitDelta2);
            } else {
                Sfx_SpawnImpactByType((u8*)hit);
                NonDestructible_PlaySfx(v, 0xc);
                NonDestructible_OnPlayerHit(v, hit);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004A0630, NonDestructible_Handler);
