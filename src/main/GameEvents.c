// Deferred mission-script calls (src/main/GameEvents.c, 0x00469c20..0x00469f14).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
//
// A slot fires its function once, either when a game flag / counter condition holds (kind 0)
// or when its delay has run out (kind 1). Slots of kind 1 are added by GameLoop_AddDeferredCall
//
#include "main/object.h"
#include "main/extern.h"

RE_VAR(0x0064AF20, DeferredCall[48], g_DeferredCalls);  // [48]
RE_VAR_DEF(0x0064AF20, 0x300, DeferredCall[48], g_DeferredCalls);
#define g_GameFlags      RE_ARRAY(0x0070547F, u8)            // [MAX_GAME_FLAGS + 1], index 0 unused
#define g_GameCounters   RE_ARRAY(0x0070525C, s32)           // [MAX_GAME_COUNTERS + 1], index 0 unused
#define k_zero           RE_GLOBAL(0x005C037C, f32)

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\GameEvents.c";
static const s32 kNumDeferred = 48;
static const u32 kMaxGameFlags = 0x80;
static const u32 kMaxGameCounters = 0x80;

typedef void (__cdecl *DeferredFn)(void);

s32 __cdecl GameEvents_Reset(void)
{
    for (s32 i = 0; i < kNumDeferred; i++)
        g_DeferredCalls[i].active = 0;
    return 1;
}
RE_HOOK(0x00469C20, GameEvents_Reset);

static bool Deferred_ConditionHolds(const DeferredCall* d)
{
    if (d->u.cond.flag != 0 && g_GameFlags[d->u.cond.flag] != d->u.cond.flagState)
        return false;
    if (d->u.cond.counter != 0) {
        s32 count = g_GameCounters[d->u.cond.counter];
        if (d->u.cond.counterLT == 0 && count < d->counterValue)
            return false;
        if (d->u.cond.counterLT == 1 && count >= d->counterValue)
            return false;
    }
    return true;
}

s32 __cdecl GameEvents_Update(f32 dt)
{
    for (s32 i = 0; i < kNumDeferred; i++) {
        DeferredCall* d = &g_DeferredCalls[i];
        if (d->active != 1)
            continue;
        bool fire = false;
        if (d->kind == 0) {
            fire = Deferred_ConditionHolds(d);
        } else if (d->kind == 1) {
            d->u.delay = d->u.delay - dt;
            fire = d->u.delay <= k_zero;
        }
        if (fire) {
            d->active = 0;
            if (d->cancelled == 0)
                ((DeferredFn)d->fn)();
        }
    }
    return 1;
}
RE_HOOK(0x00469C51, GameEvents_Update);

// Returns 0 when all 48 slots are in use.
s32 __cdecl GameEvents_Add(void* fn, u8 flag, u8 flagState, u8 counter, s32 value, u8 counterLT)
{
    s32 i = 0;
    while (i < kNumDeferred && g_DeferredCalls[i].active != 0)
        i++;
    if (i == kNumDeferred)
        return 0;

    DeferredCall* d = &g_DeferredCalls[i];
    d->active = 1;
    d->cancelled = 0;
    d->kind = 0;
    d->fn = fn;
    if (flag > kMaxGameFlags)
        Assert_Fail("Flag <= MAX_GAME_FLAGS", kFile, 0x105);
    d->u.cond.flag = flag;
    if (flagState != 0 && flagState != 1)
        Assert_Fail("State == 0 || State == 1", kFile, 0x107);
    d->u.cond.flagState = flagState;
    if (counter > kMaxGameCounters)
        Assert_Fail("Counter <= MAX_GAME_COUNTERS", kFile, 0x109);
    d->u.cond.counter = counter;
    d->counterValue = value;
    if (counterLT != 0 && counterLT != 1)
        Assert_Fail("CounterLT == 0 || CounterLT == 1", kFile, 0x10c);
    d->u.cond.counterLT = counterLT;
    return 1;
}
RE_HOOK(0x00469D9D, GameEvents_Add);
