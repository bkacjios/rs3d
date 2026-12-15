// Ai_ForwardHit (0x00403c00) belongs to src/ai/ai_movement.c. It lives in its own file while
// include/missions/objects.h still binds it (RE_FUNC); ai_movement.c includes objects.h for
// Actor_Find. Move it back once missions drops that binding.
#include "simulation/ai.h"
#include "simulation/sim.h"

// 0x00403c00: passes a contact on as a MSG_HIT of type 7 (no projectile, no position) to the
// objects of the record's list. Only kind 1 records (whose data starts with the damage).
// The record is not typed yet.
s32 __cdecl Ai_ForwardHit(GameObj* obj, u8* rec)
{
    (void)obj;
    if (*(s32*)(rec + 4) != 1)
        return 0;
    ObjHitMsg msg;
    msg.sourceId = -1;
    msg.type = 7;
    msg.damage = **(u16**)(rec + 8);
    msg.pos = NULL;
    msg_SendToList(*(u16*)(rec + 2), MSG_HIT, &msg);
    return 1;
}
RE_HOOK(0x00403C00, Ai_ForwardHit);

