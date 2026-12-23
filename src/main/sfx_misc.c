// main/sfx_misc.c: texture animation slots (palette cycling of water/lava materials) and the snowspeeder tow-cable
// walker-leg finder. Both sit next to TextResource.c in the EXE but are not text related (funcmap placement is
// provisional).
#include "re/hook.h"
#include "hal/hal.h"
#include "main/extern.h"
#include "main/sim.h"
#include "main/camera.h"

#include "musyx/types.h"

// hal_material, __fastcall
RE_FUNC(0x00569B00, u16, __fastcall, hal_MaterialFind, (const char* name));
RE_FUNC(0x00569DE0, u16, __fastcall, hal_TexGetPalette, (u16 tex));
RE_FUNC(0x00569B50, u8, __fastcall, hal_TexRotatePalette, (u16 tex, u8 first, u32 count, s32 dir));

#define g_texAnims RE_ARRAY(0x0064C1B0, TEXANIM_SLOT)

// 0048c8db: claim one of the 8 slots. The material is looked up by name; a name that is missing in the material
// table (or has no palette) just moves on to the next slot, so the loop can fail for every slot. flags == 0
// leaves the slot free again. Returns the slot index or 0xffff.
u16 __cdecl TexAnim_Add(const char* name, u8 first, u8 count, f32 rate, s16 flags)
{
    for (s32 i = 0; i < 8; i++) {
        TEXANIM_SLOT* s = &g_texAnims[i];
        if (s->flags != 0) continue;
        u16 tex = hal_MaterialFind(name);
        if (tex == 0xffff) continue;
        tex = hal_TexGetPalette(tex);
        if (tex == 0xffff) continue;
        s->tex = tex;
        s->first = first;
        s->count = count;
        s->rate = (u16)(s32)(rate * 256.0f);
        s->accum = 0;
        s->flags = (u16)flags;
        return (u16)i;
    }
    return 0xffff;
}
RE_HOOK(0x0048C8DB, TexAnim_Add);

// 0048c9b0: advance every active slot by rate * dt (8.8 fixed point) and rotate the palette one step per whole unit.
void __cdecl TexAnim_Update(f32 dt)
{
    for (s32 i = 0; i < 8; i++) {
        TEXANIM_SLOT* s = &g_texAnims[i];
        if (s->flags == 0) continue;
        s->accum = (u16)(s32)((f32)s->accum + (f32)s->rate * dt);
        while (s->accum & 0xff00) {
            s->accum -= 0x100;
            hal_TexRotatePalette(s->tex, s->first, s->count, (s->flags & 1) ? 1 : -1);
        }
    }
}
RE_HOOK(0x0048C9B0, TexAnim_Update);

// ---- tow cable ----
RE_FUNC(0x004D9D7D, u16, __cdecl, Player_GetObjId, (s32 player));
RE_VAR(0x005FC6F8, const char*[9], g_towLegNames);  // "llft","llrt","rlrt","rlft","llfb","llrb","rlrb","rlfb", NULL
#define g_objListAll   RE_GLOBAL(0x007071C0, u16)         // list id iterated by the leg search (never written by code)

// 0048ce80: nearest tow-able walker leg to the player's craft within maxDist. Walks every object of the list,
// takes the model locators of its leg nodes (g_towLegNames) and keeps the closest one. On a hit fills *outDist,
// outFrames[0] (the closest leg's locator frame) and *outCorner (its name index), then outFrames[1..3] with the
// other three legs of the same group of four (corner + 1.. wrapped inside the group). Returns the object id or 0xffff.
// The frames are 0x30 bytes apart (an ObjBody: the locator frame, then 0xc bytes the locator leaves alone), as
// TowCable_CheckWrap and TowCable_Update read them.
u16 __cdecl TowCable_FindNearestLeg(f32 maxDist, f32* outDist, ObjBody* outFrames, s32* outCorner)
{
    GameObj* bestObj = NULL;
    ObjFrame* player = Obj_GetFrame(Player_GetObjId(0));
    *outDist = 1000000.0f;
    u16 best = NODE_NIL;
    ObjListIter it;
    for (u16 id = List_First(g_objListAll, &it); id != NODE_NIL; id = List_Next(&it)) {
        ObjFrame* fr = Obj_GetFrame(id);
        HalVec3 d = {player->pos.x - fr->pos.x, player->pos.y - fr->pos.y, player->pos.z - fr->pos.z};
        if (!(hal_VecLength(&d) <= maxDist)) continue;
        GameObj* o = Obj_Get(id);
        for (s32 k = 0; g_towLegNames[k] != NULL; k++) {
            ObjBody loc;   // 0x30 bytes copied whole, as the original's rep movs
            Model_GetLocator(o->inst, (char*)g_towLegNames[k], 0, &loc.frame, NULL, 0);
            HalVec3 e = {player->pos.x - loc.frame.pos.x, player->pos.y - loc.frame.pos.y, player->pos.z - loc.frame.pos.z};
            f32 len = hal_VecLength(&e);
            if (len <= *outDist) {
                best = id;
                *outDist = len;
                outFrames[0] = loc;
                *outCorner = k;
                bestObj = o;
            }
        }
    }
    if (best != NODE_NIL) {
        s32 c = *outCorner;
        s32 base = c >= 4 ? 4 : 0;
        for (s32 i = 1; i < 4; i++) {
            c++;
            if ((c & 3) == 0) c = base;
            Model_GetLocator(bestObj->inst, (char*)g_towLegNames[c], 0, &outFrames[i].frame, NULL, 0);
        }
    }
    return best;
}
RE_HOOK(0x0048CE80, TowCable_FindNearestLeg);

RE_VAR_DATA(0x005FC6F8, 0x24, const char*[9], g_towLegNames,
{
    "llft", "llrt", "rlrt", "rlft", "llfb", "llrb", "rlrb", "rlfb", NULL,
});
