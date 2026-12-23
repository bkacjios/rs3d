// Object generator (original src/Objects/ObjGenerator.c, actor type 0x19): 0x004A0BC0..0x004A10B6.
// Decompiled from ROGUE SQUADRON.EXE v1.0, verified against the disassembly.
//
// An invisible spawner placed in the level. While its gate is open (flag / counter) and fewer than `maxAlive`
// of its objects exist, it picks the next name from its list of template actors, and when the appear point
// is out of sight of every viewport it clones the template through Actor_SpawnAlt every `interval` seconds.
// The spawned object receives a SpawnAltParams block with pointers to the generator's alive/killed counters.
// The generator deletes itself when it has produced `maxTotal` objects, and also when the viewer has been
// far away for 21 updates in a row.
#include "Objects/objects.h"
#include "main/frame_step.h"

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\ObjGenerator.c";

typedef struct ObjGenVars ObjGenVars;
struct ObjGenVars {
    ObjGenActor* l3dParam; // +0x00
    ObjBody body;        // +0x04 only the position is used; the other vectors are cleared
    f32 timer;           // +0x34 seconds until the next spawn
    s32 unseen;          // +0x38 consecutive updates with the viewer out of range
};
RE_LAYOUT32(ObjGenVars, 0x3c);

// Actor categories (second byte of a level record, as in the asserts "nm.AppearObj != NULL").
enum { CAT_POINT = 3, CAT_BOX = 6, CAT_ZONE = 7 };

// 0x004A0BC0: handler for actor type 0x19. Always returns 1.
s32 __cdecl ObjGen_Handler(GameObj* obj, s16 msg, void* data)
{
    ObjGenVars* gen = ((ObjGenVars*)(obj->data));
    switch ((u16)msg) {
    case MSG_CREATE: {
        ObjGenActor* a = ((ObjGenActor*)(data));
        gen->l3dParam = a;
        gen->body.frame.pos.x = a->head.position.x;
        gen->body.frame.pos.y = a->head.position.y;
        gen->body.frame.pos.z = a->head.position.z;
        gen->body.frame.fwd.z = 0.0f;
        gen->body.frame.fwd.y = 0.0f;
        gen->body.frame.fwd.x = 0.0f;
        gen->body.vel.z = 0.0f;
        gen->body.vel.y = 0.0f;
        gen->body.vel.x = 0.0f;
        obj->frame = &gen->body.frame;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        gen->unseen = 0;
        gen->timer = 0.0f;
        break;
    }
    case MSG_DESTROY: {
        ObjGenActor* a = gen->l3dParam;
        a->head.objId = NODE_NIL;
        if (a->killed < a->maxTotal || a->maxTotal <= 0)   // not finished yet: let the map node be reused
            Map_AllocNode(a, (ObjFrame*)&a->head.position);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *((f32*)(data));
        ObjGenActor* a = gen->l3dParam;
        if (a->ValidateFlag != 0) {
            if (a->ValidateFlag < 1 || a->ValidateFlag > MAX_GAME_FLAGS)
                Assert_Fail("gen->l3dParam->ValidateFlag > 0 && gen->l3dParam->ValidateFlag <= MAX_GAME_FLAGS", kFile, 0x87);
            if (g_ScriptFlags[a->ValidateFlag] == 0)
                return 1;
        }
        if (a->ValidateCounter != 0) {
            if (a->ValidateCounter < 1 || a->ValidateCounter > MAX_GAME_COUNTERS)
                Assert_Fail("gen->l3dParam->ValidateCounter > 0 && gen->l3dParam->ValidateCounter <= MAX_GAME_COUNTERS", kFile, 0x8d);
            if (g_GameCounters[a->ValidateCounter] < a->counterMin)
                return 1;
        }
        if (a->killed >= a->maxTotal && a->maxTotal > 0) {   // everything produced has died
            Obj_Delete(obj->id);
            return 1;
        }
        if (a->alive < a->maxAlive && (a->alive + a->killed < a->maxTotal || a->maxTotal <= 0)) {
            if (gen->timer > 0.0f) {
                gen->timer = gen->timer - dt;
            } else {
                char* targets = ((char*)(a)) + a->targetsOfs;
                if (*targets == 0)
                    Assert_Fail("*targets != 0", kFile, 0xa4);
                char name[256];
                if (a->randomChoice != 0)
                    Ai_GetRandomChoice(targets, name);
                else
                    a->choice = Ai_GetChoice(targets, a->choice, name);

                LevelActor* appear = Actor_Find(name);
                HalVec3* appearPos = NULL;
                switch (appear->noHealth) {   // category of the named record (the original reads it before the NULL check)
                case CAT_POINT:
                    if (appear == NULL) Assert_Fail("nm.AppearObj != NULL", kFile, 0xb0);
                    appearPos = &appear->pos;
                    break;
                case CAT_ZONE:
                    if (appear == NULL) Assert_Fail("nm.AppearObj != NULL", kFile, 0xb7);
                    appearPos = &appear->pos;
                    break;
                case CAT_BOX:
                    if (appear == NULL) Assert_Fail("nm.AppearObj != NULL", kFile, 0xbe);
                    appearPos = &appear->pos;
                    break;
                default:
                    appear = NULL;
                    break;
                }
                if (appear != NULL && Ai_IsVisible(appearPos, 2.0f) == 0) {   // only appear out of sight
                    SpawnAltParams nm;
                    nm.name = name;
                    nm.AppearObj = appear;
                    nm.appearPos = appearPos;
                    nm.l3dCloneParam = Actor_Find(((const char*)(a)) + a->cloneOfs);
                    if (nm.l3dCloneParam == NULL)
                        Assert_Fail("nm.l3dCloneParam != NULL", kFile, 0xcb);
                    nm.killed = &a->killed;
                    nm.alive = &a->alive;
                    a->alive = a->alive + 1;
                    Actor_SpawnAlt(&nm);
                    gen->timer = a->interval;
                }
            }
        }
        if (L3d_IsNearViewer(&gen->body.frame.pos) != 0) {
            gen->unseen = 0;
        } else {
            gen->unseen = gen->unseen + g_FrameTicks;
            if (gen->unseen > 0x14) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        break;
    }
    case MSG_FORWARD_HIT:   // hit message sent to a list of objects: pass it on
        Ai_ForwardHit(obj, data);
        break;
    }
    return 1;
}
RE_HOOK(0x004A0BC0, ObjGen_Handler);
