// Ai_ForwardHit (0x00403c00) belongs to src/ai/ai_movement.c. It lives in its own file while
// src/Objects/objects.h still binds it (RE_FUNC); ai_movement.c includes objects.h for
// Actor_Find.
#include "ai/ai.h"
#include "main/sim.h"

// 0x00403c00: passes a contact on as a MSG_HIT of type 7 (no projectile, no position) to the
// objects of the record's list. Only kind 1 records (whose data starts with the damage).
typedef struct HitForward {
    u16 unk_00;
    u16 receivers;              // +0x02 list or object id
    s32 kind;                   // +0x04
    const u16 *damage;      // +0x08 kind 1
} HitForward;
RE_LAYOUT32(HitForward, 0xc);

s32 __cdecl Ai_ForwardHit(GameObj* obj, const HitForward* rec)
{
    (void)obj;
    if (rec->kind != 1)
        return 0;
    ObjHitMsg msg;
    msg.sourceId = -1;
    msg.type = SHOT_NONE;
    msg.damage = *rec->damage;
    msg.pos = NULL;
    msg_SendToList(rec->receivers, MSG_HIT, &msg);
    return 1;
}
RE_HOOK(0x00403C00, Ai_ForwardHit);

