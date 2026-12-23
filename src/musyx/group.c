// lib/musyx/group: sndPushGroup / sndPopGroup (00596a46-005970c5).
// A "group" is one record of proj_SND: {u32 size, u16 groupId, u16 type, u32 offsets...}. Pushing a
// group registers its macros, samples, curve tables, keymaps and layers (and, for type 1, the
// sound-effect table) in the data module; popping removes them again. Up to 16 groups stack.
// Each offset in the record is relative to the record start + 8 and points at a 0xffff-terminated
// u16 id list (for the FX table: at a count-prefixed MUSYX_SFX_TABLE).
#include "musyx/musyx.h"

#include <stdint.h>

// data module (src/musyx/data.c, all __fastcall)
RE_FUNC(0x0058C705, uint32_t, __fastcall, dataInsertKeymap, (uint16_t id, void* keymap));
RE_FUNC(0x0058C83A, uint32_t, __fastcall, dataRemoveKeymap, (uint16_t id));
RE_FUNC(0x0058C8F2, uint32_t, __fastcall, dataInsertLayer, (uint16_t id, void* layer, uint16_t count));
RE_FUNC(0x0058CA38, uint32_t, __fastcall, dataRemoveLayer, (uint16_t id));
RE_FUNC(0x0058CAF0, uint32_t, __fastcall, dataInsertCurve, (uint16_t id, void* table));
RE_FUNC(0x0058CC25, uint32_t, __fastcall, dataRemoveCurve, (uint16_t id));
RE_FUNC(0x0058CCDD, uint32_t, __fastcall, dataInsertSDir, (uint16_t id, uint32_t* info, void* data));
RE_FUNC(0x0058CE33, uint32_t, __fastcall, dataRemoveSDir, (uint16_t id));
RE_FUNC(0x0058CEF5, uint32_t, __fastcall, dataInsertFX,
        (uint16_t id, uint16_t macro, uint8_t pan, uint8_t vol, uint8_t prio, uint8_t maxVoices, uint8_t key));
RE_FUNC(0x0058D092, uint32_t, __fastcall, dataRemoveFX, (uint16_t id));
RE_FUNC(0x0058D154, uint32_t, __fastcall, dataInsertMacro, (uint16_t id, void* macro));
RE_FUNC(0x0058D33F, uint32_t, __fastcall, dataRemoveMacro, (uint16_t id));
RE_FUNC(0x0059877E, void*, __fastcall, hwTransAddr, (void* addr));

#define g_sndActive       RE_GLOBAL(0x006E1940, uint8_t)
#define g_seqNextId       RE_GLOBAL(0x006E1944, uint32_t)
RE_VAR(0x007C3B80, uint8_t*[16], g_groupStack);
RE_VAR_DEF(0x007C3B80, 0x40, uint8_t*[16], g_groupStack);
#define g_groupStackDepth RE_GLOBAL(0x007C3BC0, int16_t)

typedef struct SdirEntry SdirEntry;
struct SdirEntry {          // 24 bytes in sdir_SND
    uint16_t sampleId;      // 0xffff ends the list
    uint16_t pad02;
    uint32_t offset;        // byte offset in samp_SND
    uint32_t rateKey;       // the "sdirInfo" handed to dataInsertSDir starts here
    uint32_t lenFormat;
    uint32_t loopStart;
    uint32_t loopLength;
};
_Static_assert(sizeof(SdirEntry) == 0x18, "SdirEntry");

typedef struct SfxEntry SfxEntry;
struct SfxEntry {           // 12 bytes
    uint16_t fxId;
    uint16_t macroId;
    uint8_t  maxVoices, priority, volume, panning, key;
    uint8_t  pad[3];
};
typedef struct SfxTable SfxTable;
struct SfxTable {
    uint16_t count;
    uint16_t pad02;
    SfxEntry entries[1];
};

typedef struct Group Group;
struct Group {              // proj_SND group record
    int32_t  size;          // -1 ends the list; next record at +size
    uint16_t groupId;
    uint16_t type;          // 1 = sound-effect group (has an FX table)
    int32_t  macroList, sdirList, tableList, keymapList, layerList, fxTable;   // offsets from +8
};

static inline uint16_t* IdList(const Group* g, int32_t off) { return (uint16_t*)((uint8_t*)g + off + 8); }

// Pool objects are chained; size -1 ends the chain. The payload the data
// module wants starts at +8 (layers: entries at +0xc, count at +8).
typedef struct PoolObject {
    int32_t  size;          // next object at +size
    uint16_t id;
} PoolObject;

static void* PoolFindObject(uint16_t id, void* chain)
{
    PoolObject* p = (PoolObject*)chain;
    for (;;) {
        if (p->size == -1) return NULL;
        if (p->id == id) return p;
        p = (PoolObject*)((uint8_t*)p + p->size);
    }
}
static void* PoolFindSection(uint16_t id, void* pool, int section)
{
    return PoolFindObject(id, (uint8_t*)pool + ((int32_t*)pool)[section]);
}

// 00596a46
void __cdecl seqResetIdCounter() { g_seqNextId = 0; }
RE_HOOK(0x00596A46, seqResetIdCounter);

// 00596a60
void __cdecl sndResetGroupStack() { g_groupStackDepth = 0; }
RE_HOOK(0x00596A60, sndResetGroupStack);

// pool sections: 0 macros, 1 curve tables, 2 keymaps, 3 layers (offsets in the pool header)
void* __fastcall pool_FindMacro(uint16_t id, void* pool)  { return PoolFindSection(id, pool, 0); }
RE_HOOK(0x00596F18, pool_FindMacro);
void* __fastcall pool_FindTable(uint16_t id, void* pool)  { return PoolFindSection(id, pool, 1); }
RE_HOOK(0x00596AC1, pool_FindTable);
void* __fastcall pool_FindKeymap(uint16_t id, void* pool) { return PoolFindSection(id, pool, 2); }
RE_HOOK(0x00596B76, pool_FindKeymap);
void* __fastcall pool_FindLayer(uint16_t id, void* pool)  { return PoolFindSection(id, pool, 3); }
RE_HOOK(0x00596BF2, pool_FindLayer);
void* __fastcall pool_FindObject(uint16_t id, void* chain) { return PoolFindObject(id, chain); }
RE_HOOK(0x00596AE2, pool_FindObject);

// 00596c7c: linear search of the sdir; *outAddr = sample data address. Returns &rec->rateKey.
void* __fastcall sdir_Find(uint16_t id, void* sampBase, SdirEntry* sdir, void** outAddr)
{
    for (SdirEntry* e = sdir;; ++e) {
        if (e->sampleId == 0xFFFF) return NULL;
        if (e->sampleId == id) {
            *outAddr = (uint8_t*)sampBase + e->offset;
            return &e->rateKey;
        }
    }
}
RE_HOOK(0x00596C7C, sdir_Find);

// ---- insert helpers (ECX = id list, EDX = pool) ----
void __fastcall sndPushGroup_InsertMacros(uint16_t* ids, void* pool)
{
    for (; *ids != 0xFFFF; ++ids)
        { void* o = pool_FindMacro(*ids, pool); if (o) dataInsertMacro(*ids, (uint8_t*)o + 8); }
}
RE_HOOK(0x00596EC5, sndPushGroup_InsertMacros);

void __fastcall sndPushGroup_InsertTables(uint16_t* ids, void* pool)
{
    for (; *ids != 0xFFFF; ++ids)
        { void* o = pool_FindTable(*ids, pool); if (o) dataInsertCurve(*ids, (uint8_t*)o + 8); }
}
RE_HOOK(0x00596A6E, sndPushGroup_InsertTables);

void __fastcall sndPushGroup_InsertKeymaps(uint16_t* ids, void* pool)
{
    for (; *ids != 0xFFFF; ++ids)
        { void* o = pool_FindKeymap(*ids, pool); if (o) dataInsertKeymap(*ids, (uint8_t*)o + 8); }
}
RE_HOOK(0x00596B23, sndPushGroup_InsertKeymaps);

void __fastcall sndPushGroup_InsertLayers(uint16_t* ids, void* pool)
{
    for (; *ids != 0xFFFF; ++ids)
    {
        void* o = pool_FindLayer(*ids, pool);
        if (o) dataInsertLayer(*ids, (uint8_t*)o + 0xC, *(uint16_t*)((uint8_t*)o + 8));
    }
}
RE_HOOK(0x00596B97, sndPushGroup_InsertLayers);

// ECX = id list, EDX = samp_SND base, stack = sdir
void __fastcall sndPushGroup_InsertSDir(uint16_t* ids, void* samp, SdirEntry* sdir)
{
    void* sampBase = hwTransAddr(samp);    // identity on PC (no ARAM)
    for (; *ids != 0xFFFF; ++ids) {
        void* data;
        uint32_t* info = (uint32_t*)sdir_Find(*ids, sampBase, sdir, &data);
        if (info) dataInsertSDir(*ids, info, data);
    }
}
RE_HOOK(0x00596C13, sndPushGroup_InsertSDir);

void __fastcall sndPushGroup_InsertFx(SfxTable* tab)
{
    for (int i = 0; i < tab->count; ++i) {
        const SfxEntry* e = &tab->entries[i];
        dataInsertFX(e->fxId, e->macroId, e->panning, e->volume, e->priority, e->maxVoices, e->key);
    }
}
RE_HOOK(0x00596CDC, sndPushGroup_InsertFx);

void __fastcall sndPopGroup_RemoveFx(SfxTable* tab)
{
    for (int i = 0; i < tab->count; ++i) dataRemoveFX(tab->entries[i].fxId);
}
RE_HOOK(0x00596D71, sndPopGroup_RemoveFx);

void __fastcall sndPopGroup_RemoveMacros(uint16_t* ids)  { for (; *ids != 0xFFFF; ++ids) dataRemoveMacro(*ids); }
RE_HOOK(0x00597001, sndPopGroup_RemoveMacros);
void __fastcall sndPopGroup_RemoveTables(uint16_t* ids)  { for (; *ids != 0xFFFF; ++ids) dataRemoveCurve(*ids); }
RE_HOOK(0x00597032, sndPopGroup_RemoveTables);
void __fastcall sndPopGroup_RemoveKeymaps(uint16_t* ids) { for (; *ids != 0xFFFF; ++ids) dataRemoveKeymap(*ids); }
RE_HOOK(0x00597063, sndPopGroup_RemoveKeymaps);
void __fastcall sndPopGroup_RemoveLayers(uint16_t* ids)  { for (; *ids != 0xFFFF; ++ids) dataRemoveLayer(*ids); }
RE_HOOK(0x00597094, sndPopGroup_RemoveLayers);
void __fastcall sndPopGroup_RemoveSDir(uint16_t* ids)    { for (; *ids != 0xFFFF; ++ids) dataRemoveSDir(*ids); }
RE_HOOK(0x005970C5, sndPopGroup_RemoveSDir);

// 00596db2: ECX = proj, EDX = group id, stack = samp, sdir, pool (ret 0xc).
// Returns 1 when the group was found and pushed, 0 if sound is off or the id is unknown.
// (No overflow check on the 16-deep stack: original behavior.)
uint8_t __fastcall sndPushGroup(void* proj, uint16_t groupId, void* samp, void* sdir, void* pool)
{
    if (!g_sndActive) return 0;
    for (Group* g = (Group*)proj; g->size != -1; g = (Group*)((uint8_t*)g + g->size)) {
        if (g->groupId != groupId) continue;
        g_groupStack[g_groupStackDepth] = (uint8_t*)g;
        sndPushGroup_InsertMacros(IdList(g, g->macroList), pool);
        sndPushGroup_InsertSDir(IdList(g, g->sdirList), samp, (SdirEntry*)sdir);
        sndPushGroup_InsertTables(IdList(g, g->tableList), pool);
        sndPushGroup_InsertKeymaps(IdList(g, g->keymapList), pool);
        sndPushGroup_InsertLayers(IdList(g, g->layerList), pool);
        if (g->type == 1) sndPushGroup_InsertFx((SfxTable*)IdList(g, g->fxTable));
        ++g_groupStackDepth;
        return 1;
    }
    return 0;
}
RE_HOOK(0x00596DB2, sndPushGroup);

// 00596f38: undo the most recent push.
uint8_t __cdecl sndPopGroup()
{
    if (!g_sndActive || g_groupStackDepth == 0) return 0;
    const Group* g = (const Group*)g_groupStack[--g_groupStackDepth];
    sndPopGroup_RemoveMacros(IdList(g, g->macroList));
    sndPopGroup_RemoveSDir(IdList(g, g->sdirList));
    sndPopGroup_RemoveTables(IdList(g, g->tableList));
    sndPopGroup_RemoveKeymaps(IdList(g, g->keymapList));
    sndPopGroup_RemoveLayers(IdList(g, g->layerList));
    if (g->type == 1) sndPopGroup_RemoveFx((SfxTable*)IdList(g, g->fxTable));
    return 1;
}
RE_HOOK(0x00596F38, sndPopGroup);
