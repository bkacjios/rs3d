// simulation: snowspeeder tow cable (src/craft/towcable.c, 0x0041d560..0x0041e63a). One cable for the
// whole game: the state at 0x708100 and 60 rope segments in a gsys_malloc'ed block (0x7080f8).
// See docs/sim.md "Snowspeeder tow cable".
#pragma once
#include "simulation/craft_fn.h"

enum TowCableState {
    TOWST_IDLE     = 0,
    TOWST_ATTACH   = 1,   // just hooked: first segment placed on the next update
    TOWST_PAYOUT   = 2,   // following the speeder, a new segment every 0.5 units [I]
    TOWST_WRAPPED  = 3,   // TowCable_Wrap: tied off around the walker
    TOWST_RELEASED = 4,   // TowCable_Release, or wrapped and the target died
};

// One rope segment (0xe0 bytes).
struct TowSegment {
    HalVec3 pos;          // +0x00
    f32 unk_0c;           // +0x0c 0 when placed
    HalMatrix mtx;        // +0x10 TowCable_SegmentMatrix; forward column = segment vector
    u8 inst[0x9c];        // +0x40 ModelInst of "cable" (Model_CreateSingleInst)
    u8 active;            // +0xdc placed (drawn, pulled)
    u8 settled;           // +0xdd
    u8 pad_de[2];
};
static_assert(sizeof(TowSegment) == 0xe0, "TowSegment size");

#define TOW_SEGMENTS 60

struct TowCable {
    u8 state;             // +0x00 TowCableState
    u8 head;              // +0x01 newest segment (ring of TOW_SEGMENTS)
    u8 count;             // +0x02 segments in use
    u8 hasAnchor;         // +0x03 anchor valid
    f32 hook[12];         // +0x04 hook frame + velocity at attach time (0x30 bytes)
    HalVec3 anchor;       // +0x34 TowCable_Attach
    HalVec3 end;          // +0x40 TowCable_UpdateEnd: tip of the head segment
    f32 unk_4c;           // +0x4c cleared by Release / Wrap
    u32 serial;           // +0x50 attach counter (TowCable_GetSerial, TowCable_CheckTarget)
};
static_assert(sizeof(TowCable) == 0x54, "TowCable size");

#define g_TowCable  RE_GLOBAL(0x00708100, TowCable)
#define g_TowSegs   RE_GLOBAL(0x007080F8, TowSegment*)   // "tc_info"

RE_FUNC(0x0046FA6C, void*, __cdecl, Model_LoadPackage, (const char* path, void* mask, u32 flags, u32 size));

// ---- decompiled (src/craft/towcable.cpp) -----------------------------------------------------
void __cdecl TowCable_Create(void);
void __cdecl TowCable_Reset(void);
void __cdecl TowCable_Attach(ObjFrame* frame, f32* anchor, u8* flags);
u32 __cdecl TowCable_GetSerial(void);
void __cdecl TowCable_UpdateEnd(TowCable* tc);
u8 __cdecl TowCable_Nop(void);                 // returns 0
void __cdecl TowCable_Release(void);
void __cdecl TowCable_Wrap(void);
u32 __cdecl TowCable_CheckTarget(u32 serial);  // returns the state before the call
u8 __cdecl TowCable_IsIdle(void);
void __cdecl TowCable_Free(void);
void __cdecl TowCable_Draw(void* drawArgs);
// Laps of the cable around the walker's legs: 1 while the tow holds (verified).
u8 __cdecl TowCable_CheckWrap(ObjBody* body, u8* flags, HalVec3* legs, f32 radius, u8* laps);
void __cdecl TowCable_SegmentMatrix(TowCable* tc, TowSegment* seg, HalVec3* dir, f32 length, HalVec3* pos);

// ---- still original --------------------------------------------------------------------------
// Rope simulation; state = the walker's four leg frames (stride 0x30), or NULL.
RE_FUNC(0x0041D6C0, void, __cdecl, TowCable_Update, (ObjFrame* hook, void* state, f32 dt));
