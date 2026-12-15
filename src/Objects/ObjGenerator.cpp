// Object generator (original src/Objects/ObjGenerator.c, actor type 0x19): 0x004A0BC0..0x004A10B6.
// Decompiled from ROGUE SQUADRON.EXE v1.0, verified against the disassembly.
//
// An invisible spawner placed in the level. While its gate is open (flag / counter) and fewer than `maxAlive`
// of its objects exist, it picks the next name from its list of template actors, and when the appear point
// is out of sight of every viewport it clones the template through Actor_SpawnAlt every `interval` seconds.
// The spawned object receives a SpawnAltParams block with pointers to the generator's alive/killed counters.
// The generator deletes itself when it has produced `maxTotal` objects, and also when the viewer has been
// far away for 21 updates in a row.
#include "missions/objects.h"

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";

// Level actor record of type 0x19. Fields marked "runtime" are written by the generator and its children.
struct ObjGenActor {
    u16 type;            // +0x00 = 0x19
    u16 field_02;
    u16 field_04;
    u16 objId;           // +0x06
    u8  pad_08[8];
    f32 pos[3];          // +0x10
    u8  pad_1c[0xc];
    s32 choice;          // +0x28 runtime: index of the next template in the list
    s32 alive;           // +0x2c runtime: objects spawned and still alive
    s32 killed;          // +0x30 runtime: spawned objects that died
    s32 flag;            // +0x34 gate: game flag that must be set (0 = none)
    s32 counter;         // +0x38 gate: counter index (0 = none)
    s32 counterMin;      // +0x3c
    s32 stageFlag;       // +0x40 (Actor_GetStageCount)
    u8  pad_44[4];
    u8  outcomes[0x20];  // +0x48 outcome blocks (Actor_ApplyEventResult)
    u8  pad_68[4];
    s32 maxTotal;        // +0x6c stop after this many spawned objects (<= 0: unlimited)
    s32 maxAlive;        // +0x70 spawn only while fewer than this many are alive
    f32 interval;        // +0x74 seconds between spawns
    s32 targetsOfs;      // +0x78 offset (from the record) of the '|' separated template list
    s32 randomChoice;    // +0x7c nonzero: random template instead of round robin
    s32 cloneOfs;        // +0x80 offset of the name of the actor whose data the spawn is cloned from
};
static_assert(__builtin_offsetof(ObjGenActor, maxTotal) == 0x6c, "ObjGenActor");
static_assert(__builtin_offsetof(ObjGenActor, cloneOfs) == 0x80, "ObjGenActor");

struct ObjGenVars {
    ObjGenActor* actor;  // +0x00
    ObjBody body;        // +0x04 only the position is used; the other vectors are cleared
    f32 timer;           // +0x34 seconds until the next spawn
    s32 unseen;          // +0x38 consecutive updates with the viewer out of range
};
static_assert(sizeof(ObjGenVars) == 0x3c, "ObjGenVars");

// Actor categories (second byte of a level record, as in the asserts "nm.AppearObj != NULL").
enum { CAT_POINT = 3, CAT_BOX = 6, CAT_ZONE = 7 };

// 0x004A0BC0: handler for actor type 0x19. Always returns 1.
s32 __cdecl ObjGen_Handler(GameObj* obj, s16 msg, void* data)
{
    ObjGenVars* v = static_cast<ObjGenVars*>(obj->mem);
    switch ((u16)msg) {
    case MSG_CREATE: {
        ObjGenActor* a = static_cast<ObjGenActor*>(data);
        v->actor = a;
        v->body.frame.pos.x = a->pos[0];
        v->body.frame.pos.y = a->pos[1];
        v->body.frame.pos.z = a->pos[2];
        v->body.frame.fwd.z = 0.0f;
        v->body.frame.fwd.y = 0.0f;
        v->body.frame.fwd.x = 0.0f;
        v->body.vel.z = 0.0f;
        v->body.vel.y = 0.0f;
        v->body.vel.x = 0.0f;
        obj->frame = &v->body.frame;
        List_Insert(g_ObjLists[10], obj);
        v->unseen = 0;
        v->timer = 0.0f;
        break;
    }
    case MSG_DESTROY: {
        ObjGenActor* a = v->actor;
        a->objId = 0xffff;
        if (a->killed < a->maxTotal || a->maxTotal <= 0)   // not finished yet: let the map node be reused
            Map_AllocNode(a, reinterpret_cast<ObjFrame*>(a->pos));
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *static_cast<f32*>(data);
        ObjGenActor* a = v->actor;
        if (a->flag != 0) {
            if (a->flag < 1 || a->flag > 0x80)
                Assert_Fail("gen->l3dParam->ValidateFlag > 0 && gen->l3dParam->ValidateFlag <= MAX_GAME_FLAGS", kFile, 0x87);
            if (g_GameFlags[a->flag] == 0)
                return 1;
        }
        if (a->counter != 0) {
            if (a->counter < 1 || a->counter > 0x80)
                Assert_Fail("gen->l3dParam->ValidateCounter > 0 && gen->l3dParam->ValidateCounter <= MAX_GAME_COUNTERS", kFile, 0x8d);
            if (g_GameCounters[a->counter] < a->counterMin)
                return 1;
        }
        if (a->killed >= a->maxTotal && a->maxTotal > 0) {   // everything produced has died
            Obj_Delete(obj->id);
            return 1;
        }
        if (a->alive < a->maxAlive && (a->alive + a->killed < a->maxTotal || a->maxTotal <= 0)) {
            if (v->timer > 0.0f) {
                v->timer = v->timer - dt;
            } else {
                const char* targets = reinterpret_cast<const char*>(a) + a->targetsOfs;
                if (*targets == 0)
                    Assert_Fail("*targets != 0", kFile, 0xa4);
                char name[256];
                if (a->randomChoice != 0)
                    Ai_GetRandomChoice(targets, name);
                else
                    a->choice = Ai_GetChoice(targets, a->choice, name);

                u8* appear = static_cast<u8*>(Actor_Find(name));
                HalVec3* appearPos = nullptr;
                switch (appear[2]) {   // category of the named record (the original reads it before the NULL check)
                case CAT_POINT:
                    if (appear == nullptr) Assert_Fail("nm.AppearObj != NULL", kFile, 0xb0);
                    appearPos = reinterpret_cast<HalVec3*>(appear + 0x10);
                    break;
                case CAT_ZONE:
                    if (appear == nullptr) Assert_Fail("nm.AppearObj != NULL", kFile, 0xb7);
                    appearPos = reinterpret_cast<HalVec3*>(appear + 0x10);
                    break;
                case CAT_BOX:
                    if (appear == nullptr) Assert_Fail("nm.AppearObj != NULL", kFile, 0xbe);
                    appearPos = reinterpret_cast<HalVec3*>(appear + 0x10);
                    break;
                default:
                    appear = nullptr;
                    break;
                }
                if (appear != nullptr && Ai_IsVisible(appearPos, 2.0f) == 0) {   // only appear out of sight
                    SpawnAltParams p;
                    p.name = name;
                    p.appearObj = appear;
                    p.appearPos = appearPos;
                    p.clone = Actor_Find(reinterpret_cast<const char*>(a) + a->cloneOfs);
                    if (p.clone == nullptr)
                        Assert_Fail("nm.l3dCloneParam != NULL", kFile, 0xcb);
                    p.killed = &a->killed;
                    p.alive = &a->alive;
                    a->alive = a->alive + 1;
                    Actor_SpawnAlt(&p);
                    v->timer = a->interval;
                }
            }
        }
        if (L3d_IsNearViewer(&v->body.frame.pos) != 0) {
            v->unseen = 0;
        } else {
            v->unseen = v->unseen + 1;
            if (v->unseen > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        break;
    }
    case 7:   // hit message sent to a list of objects: pass it on
        Ai_ForwardHit(obj, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004A0BC0, ObjGen_Handler);
