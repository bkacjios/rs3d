// audio: MusyX library structures and original-function bindings shared by src/musyx/*.cpp.
// Layouts mirror types/50_audio_musyx.h (Ghidra side). All library state lives in EXE globals.
#pragma once
#include "re/hook.h"
#include <stdint.h>

// Lock around every library state change (recursive; waits on the mixer semaphore).
RE_FUNC(0x00598530, void, __cdecl, hwDisableIrq, (void));
RE_FUNC(0x0059855B, void, __cdecl, hwEnableIrq, (void));

namespace musyx {

// Sorted lookup entry used by the macro, keymap, curve and layer tables (8 bytes).
typedef struct DataIdPtr DataIdPtr;
struct DataIdPtr {
    void*    ptr;
    uint16_t id;
    uint16_t count;     // layer table only: number of LayerEntry records
};
_Static_assert(sizeof(DataIdPtr) == 8, "DataIdPtr");

typedef struct DataSDirRef DataSDirRef;
struct DataSDirRef {    // 12 bytes
    uint32_t* sdirInfo; // -> sdir record + 8 (rateKey, lenFormat, loopStart, loopLength)
    void*     sampleData;
    uint16_t  id;
    uint16_t  pad0a;
};
_Static_assert(sizeof(DataSDirRef) == 12, "DataSDirRef");

typedef struct FxTab FxTab;
struct FxTab {          // 12 bytes
    uint16_t id;
    uint16_t macro;     // macro / keymap / layer id (top bits select the kind)
    uint8_t  maxVoices;
    uint8_t  priority;
    uint8_t  volume;
    uint8_t  panning;
    uint8_t  key;
    uint8_t  vGroup;    // always 0x1f here
    uint16_t pad0a;
};
_Static_assert(sizeof(FxTab) == 12, "FxTab");

typedef struct MacroHash MacroHash;
struct MacroHash {      // 512 buckets, bucket = id >> 6
    uint16_t count;
    uint16_t start;     // first index in the macro table
};

typedef struct SampleInfo SampleInfo;
struct SampleInfo {     // filled by dataGetSample
    uint32_t info;      // rate (24 bit) | base key << 24
    void*    addr;
    void*    extraData; // always 0
    uint32_t length;
    uint32_t loop;
    uint32_t loopLength;
    uint8_t  compType;
    uint8_t  pad19[3];
};
_Static_assert(sizeof(SampleInfo) == 0x1c, "SampleInfo");

} // namespace musyx
