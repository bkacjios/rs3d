// Snowspeeder tow cable (src/craft/towcable.c). Decompiled from ROGUE SQUADRON.EXE v1.0: the
// small state functions. TowCable_Update (rope simulation), TowCable_SegmentMatrix,
// TowCable_Draw and TowCable_CheckWrap are still original.
#include "simulation/towcable.h"
#include "simulation/craft_obj.h"
#include "simulation/weapons.h"

static const char k_towFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\towcable.c";

// 0x0041d560: allocate the segments and give each a "cable" model instance.
void __cdecl TowCable_Create(void)
{
    g_TowSegs = (TowSegment*)gsys_malloc(TOW_SEGMENTS * sizeof(TowSegment), 0);
    if (g_TowSegs == nullptr)
        Assert_Fail("tc_info!=NULL", k_towFile, 0x83);
    Model_LoadPackage("gnrc_stuff/tow_cable", nullptr, 0, 0);
    ModelDef* def = Model_FindPooledDef((char*)"cable");
    if (def == nullptr)
        Assert_Fail("op!=NULL", k_towFile, 0x87);
    for (u32 i = 0; i < TOW_SEGMENTS; i++)
        Model_CreateSingleInst(def, g_TowSegs[i].inst);
    g_TowCable.serial = 0;
}
RE_HOOK(0x0041D560, TowCable_Create);

// 0x0041d61f
void __cdecl TowCable_Reset(void)
{
    g_TowCable.state = TOWST_IDLE;
}
RE_HOOK(0x0041D61F, TowCable_Reset);

// 0x0041d634: hook the cable at `frame` (frame + velocity, 0x30 bytes copied), optionally with
// an anchor point. Clears the caller's two wrap flags.
void __cdecl TowCable_Attach(ObjFrame* frame, f32* anchor, u8* flags)
{
    TowCable* tc = &g_TowCable;
    if (anchor != nullptr) {
        tc->anchor.x = anchor[0];
        tc->anchor.y = anchor[1];
        tc->anchor.z = anchor[2];
        tc->hasAnchor = 1;
    } else {
        tc->hasAnchor = 0;
    }
    tc->state = TOWST_ATTACH;
    const f32* src = (const f32*)frame;
    for (int i = 0; i < 12; i++)
        tc->hook[i] = src[i];
    tc->head = 0;
    tc->count = 0;
    flags[0] = 0;
    flags[1] = 0;
    tc->serial = tc->serial + 1;
}
RE_HOOK(0x0041D634, TowCable_Attach);

// 0x0041d6b6
u32 __cdecl TowCable_GetSerial(void)
{
    return g_TowCable.serial;
}
RE_HOOK(0x0041D6B6, TowCable_GetSerial);

// 0x0041e03b: tc->end = tip of the head segment (pos + forward column), or 0 if not placed.
void __cdecl TowCable_UpdateEnd(TowCable* tc)
{
    TowSegment* s = &g_TowSegs[tc->head];
    if (s->active == 0) {
        tc->end.z = 0.0f;
        tc->end.y = 0.0f;
        tc->end.x = 0.0f;
    } else {
        tc->end.x = s->pos.x + s->mtx.m[2];
        tc->end.y = s->pos.y + s->mtx.m[5];
        tc->end.z = s->pos.z + s->mtx.m[8];
    }
}
RE_HOOK(0x0041E03B, TowCable_UpdateEnd);

// 0x0041e127: empty; TowCable_Update stores its result (0) in hasAnchor.
u8 __cdecl TowCable_Nop(void)
{
    return 0;
}
RE_HOOK(0x0041E127, TowCable_Nop);

// 0x0041e2c3
void __cdecl TowCable_Release(void)
{
    TowCable* tc = &g_TowCable;
    tc->state = TOWST_RELEASED;
    TowCable_UpdateEnd(tc);
    tc->unk_4c = 0.0f;
}
RE_HOOK(0x0041E2C3, TowCable_Release);

// 0x0041e2ee
void __cdecl TowCable_Wrap(void)
{
    TowCable* tc = &g_TowCable;
    tc->state = TOWST_WRAPPED;
    TowCable_UpdateEnd(tc);
    tc->unk_4c = 0.0f;
}
RE_HOOK(0x0041E2EE, TowCable_Wrap);

// 0x0041e319: a wrapped cable whose attach serial matches is released (the walker died).
u32 __cdecl TowCable_CheckTarget(u32 serial)
{
    u32 state = g_TowCable.state;
    if (state == TOWST_WRAPPED && g_TowCable.serial == serial)
        g_TowCable.state = TOWST_RELEASED;
    return state;
}
RE_HOOK(0x0041E319, TowCable_CheckTarget);

// 0x0041e33c
u8 __cdecl TowCable_IsIdle(void)
{
    return (g_TowCable.state == TOWST_IDLE || g_TowCable.state == TOWST_RELEASED) ? 1 : 0;
}
RE_HOOK(0x0041E33C, TowCable_IsIdle);

// 0x0041e5f0
void __cdecl TowCable_Free(void)
{
    for (u32 i = 0; i < TOW_SEGMENTS; i++)
        Model_FreeInst((ModelInst*)g_TowSegs[i].inst);
    gsys_free(g_TowSegs);
}
RE_HOOK(0x0041E5F0, TowCable_Free);
