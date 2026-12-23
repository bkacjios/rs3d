// SongMgr types. Mirrors types/52_game.h.
#pragma once
#include <stdint.h>

typedef struct SongMgrRequest SongMgrRequest;
struct SongMgrRequest {         // 0x24 bytes
    uint32_t sid;               // MusyX sequence id, -1 none; bit 31 = crossfade pending
    int16_t  groupId;
    uint16_t songId;
    uint8_t  volume;
    uint8_t  pad09;
    uint16_t songIndex;         // 0 stop, 1 previous, >=2 song table index + 2
    uint8_t  stopOld;           // do not keep the outgoing song
    uint8_t  muteOld;           // keep outgoing song muted instead of paused
    uint8_t  resumeCached;      // resume a cached paused sequence of the same song
    uint8_t  startMuted;
    uint16_t fadeOut;           // ms
    uint16_t fadeIn;            // ms
    uint8_t  pad14[0x10];
};
RE_CHECK_LAYOUT(sizeof(SongMgrRequest) == 0x24, "SongMgrRequest");

#define SM_STACK_SIZE 8         // songs that SongMgr_PushSong can save

typedef struct SongMgrStackEntry SongMgrStackEntry;
struct SongMgrStackEntry {      // g_smStack[8], 0x1c bytes
    uint32_t seqId;
    int16_t  groupId;
    uint16_t songId;
    uint16_t songIndex;
    uint8_t  volume;
    uint8_t  pad0b[0x11];
};
RE_CHECK_LAYOUT(sizeof(SongMgrStackEntry) == 0x1c, "SongMgrStackEntry");

typedef struct SongTableEntry SongTableEntry;
struct SongTableEntry {         // g_songTable @ 005fb4d0, 49 entries, terminated by groupId -1
    int16_t  groupId;
    uint16_t songId;
    uint8_t  volume;
    uint8_t  priority;
};
RE_CHECK_LAYOUT(sizeof(SongTableEntry) == 6, "SongTableEntry");
