// lib/musyx/data: MusyX object database. Five sorted tables (macros, keymaps, curves, layers,
// sample directory) plus the FX table; they are filled by sndPushGroup and emptied by
// sndPopGroup, and read by the macro interpreter and the voice allocator.
// Addresses 0058c705-0058d7f9. All state is in EXE globals (the original code still reads it).
//
// Calling convention: MusyX is __fastcall (ECX, EDX, rest on the stack). Insert/Remove return
// 1 on success and 0 on failure (full table, duplicate id, unknown id); callers read AL.
#include "musyx/musyx.h"


#define g_dataNumFX       RE_GLOBAL(0x007CCBC4, int32_t)
#define g_dataFXTab       RE_ARRAY(0x007CCBE0, FxTab)
#define g_dataNumSDirs    RE_GLOBAL(0x007CD7E0, int32_t)
#define g_dataNumLayers   RE_GLOBAL(0x007CD7E4, int32_t)
RE_VAR(0x007CD800, DataIdPtr[256], g_dataLayerTab);
RE_VAR_DEF(0x007CD800, 0x800, DataIdPtr[256], g_dataLayerTab);
RE_VAR(0x007CE000, DataSDirRef[256], g_dataSDirTab);
RE_VAR_DEF(0x007CE000, 0xc00, DataSDirRef[256], g_dataSDirTab);
#define g_dataNumCurves   RE_GLOBAL(0x007D0E40, int32_t)
RE_VAR(0x007D0E60, DataIdPtr[256], g_dataCurveTab);
RE_VAR_DEF(0x007D0E60, 0x800, DataIdPtr[256], g_dataCurveTab);
#define g_dataNumKeymaps  RE_GLOBAL(0x007D1740, int32_t)
RE_VAR(0x007D1760, DataIdPtr[256], g_dataKeymapTab);
RE_VAR_DEF(0x007D1760, 0x800, DataIdPtr[256], g_dataKeymapTab);
#define g_dataNumMacros   RE_GLOBAL(0x007D8380, int32_t)
RE_VAR(0x007D83A0, DataIdPtr[1024], g_dataMacroTab);
RE_VAR_DEF(0x007D83A0, 0x2000, DataIdPtr[1024], g_dataMacroTab);
#define g_dataMacroHash   RE_ARRAY(0x007DE920, MacroHash)

static const int kMaxEntries = 256;     // keymaps, layers, curves, sdirs, fx
static const int kMaxMacros  = 0x400;

// ---- generic sorted-table helpers (the original repeats this code per table) ----

// Insert (id, ptr, count) keeping the table sorted. 0 if the id exists or the table is full.
static uint32_t InsertSorted(DataIdPtr* tab, int32_t* pnum, uint16_t id, void* ptr, uint16_t count,
                              bool keepCount)
{
    int32_t num = *pnum;
    hwDisableIrq();
    int pos = 0;
    while (pos < num && tab[pos].id < id) ++pos;
    if ((pos < num && tab[pos].id == id) || num >= kMaxEntries) {
        hwEnableIrq();
        return 0;
    }
    for (int i = num; i > pos; --i) tab[i] = tab[i - 1];
    ++num;
    *pnum = num;
    tab[pos].id = id;
    tab[pos].ptr = ptr;
    if (keepCount) tab[pos].count = count;      // only the layer table keeps a count
    hwEnableIrq();
    return 1;
}

static uint32_t RemoveSorted(DataIdPtr* tab, int32_t* pnum, uint16_t id)
{
    int32_t num = *pnum;
    hwDisableIrq();
    int pos = 0;
    while (pos < num && tab[pos].id != id) ++pos;
    if (pos == num) {
        hwEnableIrq();
        return 0;
    }
    for (int i = pos + 1; i < num; ++i) tab[i - 1] = tab[i];
    --num;
    *pnum = num;
    hwEnableIrq();
    return 1;
}

// ---- keymaps (0058c705, 0058c83a) ----
uint32_t __fastcall dataInsertKeymap(uint16_t id, void* keymap)
{
    return InsertSorted(g_dataKeymapTab, &g_dataNumKeymaps, id, keymap, 0, false);
}
RE_HOOK(0x0058C705, dataInsertKeymap);

uint32_t __fastcall dataRemoveKeymap(uint16_t id)
{
    return RemoveSorted(g_dataKeymapTab, &g_dataNumKeymaps, id);
}
RE_HOOK(0x0058C83A, dataRemoveKeymap);

// ---- layers (0058c8f2, 0058ca38) ----
uint32_t __fastcall dataInsertLayer(uint16_t id, void* layer, uint16_t count)
{
    return InsertSorted(g_dataLayerTab, &g_dataNumLayers, id, layer, count, true);
}
RE_HOOK(0x0058C8F2, dataInsertLayer);

uint32_t __fastcall dataRemoveLayer(uint16_t id)
{
    return RemoveSorted(g_dataLayerTab, &g_dataNumLayers, id);
}
RE_HOOK(0x0058CA38, dataRemoveLayer);

// ---- curves: ADSR / envelope tables from the pool (0058caf0, 0058cc25) ----
uint32_t __fastcall dataInsertCurve(uint16_t id, void* table)
{
    return InsertSorted(g_dataCurveTab, &g_dataNumCurves, id, table, 0, false);
}
RE_HOOK(0x0058CAF0, dataInsertCurve);

uint32_t __fastcall dataRemoveCurve(uint16_t id)
{
    return RemoveSorted(g_dataCurveTab, &g_dataNumCurves, id);
}
RE_HOOK(0x0058CC25, dataRemoveCurve);

// ---- sample directory (0058ccdd, 0058ce33) ----
// sdirInfo points at sdir record + 8; sampleData is samp base + record offset.
uint32_t __fastcall dataInsertSDir(uint16_t id, uint32_t* sdirInfo, void* sampleData)
{
    hwDisableIrq();
    int pos = 0;
    while (pos < g_dataNumSDirs && g_dataSDirTab[pos].id < id) ++pos;
    if ((pos < g_dataNumSDirs && g_dataSDirTab[pos].id == id) || g_dataNumSDirs >= kMaxEntries) {
        hwEnableIrq();
        return 0;
    }
    for (int i = g_dataNumSDirs; i > pos; --i) g_dataSDirTab[i] = g_dataSDirTab[i - 1];
    ++g_dataNumSDirs;
    g_dataSDirTab[pos].id = id;
    g_dataSDirTab[pos].sdirInfo = sdirInfo;
    g_dataSDirTab[pos].sampleData = sampleData;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058CCDD, dataInsertSDir);

uint32_t __fastcall dataRemoveSDir(uint16_t id)
{
    hwDisableIrq();
    int pos = 0;
    while (pos < g_dataNumSDirs && g_dataSDirTab[pos].id != id) ++pos;
    if (pos == g_dataNumSDirs) {
        hwEnableIrq();
        return 0;
    }
    for (int i = pos + 1; i < g_dataNumSDirs; ++i) g_dataSDirTab[i - 1] = g_dataSDirTab[i];
    --g_dataNumSDirs;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058CE33, dataRemoveSDir);

// ---- FX table (0058cef5, 0058d092): sound-effect id -> macro/keymap/layer + defaults ----
// Re-inserting an existing id overwrites it (and succeeds even when the table is full).
uint32_t __fastcall dataInsertFX(uint16_t id, uint16_t macro, uint8_t pan, uint8_t vol,
                                 uint8_t prio, uint8_t maxVoices, uint8_t key)
{
    hwDisableIrq();
    int pos = 0;
    while (pos < g_dataNumFX && g_dataFXTab[pos].id < id) ++pos;
    if (pos >= g_dataNumFX || g_dataFXTab[pos].id != id) {
        if (g_dataNumFX >= kMaxEntries) {
            hwEnableIrq();
            return 0;
        }
        for (int i = g_dataNumFX; i > pos; --i) g_dataFXTab[i] = g_dataFXTab[i - 1];
        ++g_dataNumFX;
    }
    FxTab* fx = &g_dataFXTab[pos];
    fx->id = id;
    fx->macro = macro;
    fx->panning = pan;
    fx->volume = vol;
    fx->priority = prio;
    fx->maxVoices = maxVoices;
    fx->key = key;
    fx->vGroup = 0x1F;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058CEF5, dataInsertFX);

uint32_t __fastcall dataRemoveFX(uint16_t id)
{
    hwDisableIrq();
    int pos = 0;
    while (pos < g_dataNumFX && g_dataFXTab[pos].id != id) ++pos;
    if (pos == g_dataNumFX) {
        hwEnableIrq();
        return 0;
    }
    for (int i = pos + 1; i < g_dataNumFX; ++i) g_dataFXTab[i - 1] = g_dataFXTab[i];
    --g_dataNumFX;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058D092, dataRemoveFX);

// ---- macros (0058d154, 0058d33f) ----
// One sorted table of up to 0x400 macros. g_dataMacroHash[id >> 6] gives the run of entries
// whose ids fall in that 64-id bucket: {count, start}. Inserting or removing shifts the
// table, so every bucket that starts after the change point is adjusted.
// Quirk kept: dataRemoveMacro always returns 0 (AL cleared), even when it removed the macro.
uint32_t __fastcall dataInsertMacro(uint16_t id, void* macro)
{
    hwDisableIrq();
    MacroHash* bucket = &g_dataMacroHash[id >> 6];
    uint32_t base;      // start of this bucket's run
    uint32_t pos;       // insertion point
    if (bucket->count == 0) {
        bucket->start = (uint16_t)g_dataNumMacros;
        base = pos = (uint16_t)g_dataNumMacros;
    } else {
        base = bucket->start;
        int i = 0;
        while (i < bucket->count && g_dataMacroTab[base + i].id < id) ++i;
        pos = base + i;
        if (i < bucket->count && g_dataMacroTab[pos].id == id) {
            hwEnableIrq();
            return 0;
        }
    }
    if (g_dataNumMacros >= kMaxMacros) {
        hwEnableIrq();
        return 0;
    }
    for (int b = 0; b < 0x200; ++b)
        if (base < g_dataMacroHash[b].start) ++g_dataMacroHash[b].start;
    for (int i = g_dataNumMacros; i > (int)pos; --i) g_dataMacroTab[i] = g_dataMacroTab[i - 1];
    g_dataMacroTab[pos].id = id;
    g_dataMacroTab[pos].ptr = macro;
    ++bucket->count;
    ++g_dataNumMacros;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058D154, dataInsertMacro);

uint32_t __fastcall dataRemoveMacro(uint16_t id)
{
    hwDisableIrq();
    MacroHash* bucket = &g_dataMacroHash[id >> 6];
    if (bucket->count != 0) {
        uint32_t base = bucket->start;
        int i = 0;
        while (i < bucket->count && g_dataMacroTab[base + i].id != id) ++i;
        if (i < bucket->count) {
            for (int j = (int)(base + i + 1); j < g_dataNumMacros; ++j)
                g_dataMacroTab[j - 1] = g_dataMacroTab[j];
            for (int b = 0; b < 0x200; ++b)
                if (base < g_dataMacroHash[b].start) --g_dataMacroHash[b].start;
            --bucket->count;
            --g_dataNumMacros;
        }
    }
    hwEnableIrq();
    return 0;
}
RE_HOOK(0x0058D33F, dataRemoveMacro);

// ---- lookups ----

typedef int (__cdecl* DataCmp)(const void*, const void*);

// 0058d49d: classic binary search over `num` elements of `size` bytes; returns the element or 0.
void* __fastcall sndBSearch(const void* key, const void* base, uint32_t num, uint32_t size,
                            DataCmp cmp)
{
    if (num != 0) {
        int lo = 1;
        int hi = (int)num;
        do {
            int mid = (lo + hi) >> 1;
            const void* elem = (const uint8_t*)base + size * (mid - 1);
            int r = cmp(key, elem);
            if (r == 0) return (void*)elem;
            if (r < 0) hi = mid - 1;
            else lo = mid + 1;
        } while (lo <= hi);
    }
    return NULL;
}
RE_HOOK(0x0058D49D, sndBSearch);

// Comparators: subtract the 16-bit ids (id at +4 for DataIdPtr, +8 for sdir refs, +0 for FX).
int __cdecl dataMacroCmp(const DataIdPtr* a, const DataIdPtr* b) { return (int)a->id - (int)b->id; }
RE_HOOK(0x0058D521, dataMacroCmp);
int __cdecl dataSDirCmp(const DataSDirRef* a, const DataSDirRef* b) { return (int)a->id - (int)b->id; }
RE_HOOK(0x0058D5D2, dataSDirCmp);
int __cdecl dataCurveCmp(const DataIdPtr* a, const DataIdPtr* b) { return (int)a->id - (int)b->id; }
RE_HOOK(0x0058D6AF, dataCurveCmp);
int __cdecl dataLayerCmp(const DataIdPtr* a, const DataIdPtr* b) { return (int)a->id - (int)b->id; }
RE_HOOK(0x0058D764, dataLayerCmp);
int __cdecl dataFXCmp(const FxTab* a, const FxTab* b) { return (int)a->id - (int)b->id; }
RE_HOOK(0x0058D7E0, dataFXCmp);

// Find an id in a DataIdPtr table (the original keeps the key in a global; a local is equivalent).
static const DataIdPtr* FindId(const DataIdPtr* tab, int32_t num, uint16_t id)
{
    DataIdPtr key = {NULL, id, 0};
    return (const DataIdPtr*)sndBSearch(&key, tab, (uint32_t)num, sizeof(DataIdPtr), (DataCmp)dataCurveCmp);
}

// 0058d53c
void* __fastcall dataGetMacro(uint16_t id)
{
    const MacroHash* bucket = &g_dataMacroHash[id >> 6];
    if (bucket->count == 0) return NULL;
    DataIdPtr key = {NULL, id, 0};
    const DataIdPtr* e = (const DataIdPtr*)sndBSearch(&key, g_dataMacroTab + bucket->start,
                                                      bucket->count, sizeof(DataIdPtr), (DataCmp)dataMacroCmp);
    return e ? e->ptr : NULL;
}
RE_HOOK(0x0058D53C, dataGetMacro);

// 0058d5ed: 0 ok, -1 unknown. Length byte 3 is the compression type (0 = PCM16 in this game).
int32_t __fastcall dataGetSample(uint16_t id, SampleInfo* out)
{
    DataSDirRef key = {NULL, NULL, id, 0};
    const DataSDirRef* e = (const DataSDirRef*)sndBSearch(&key, g_dataSDirTab, (uint32_t)g_dataNumSDirs,
                                                          sizeof(DataSDirRef), (DataCmp)dataSDirCmp);
    if (!e) return -1;
    const uint32_t* rec = e->sdirInfo;      // rateKey, lenFormat, loopStart, loopLength
    out->info = rec[0];
    out->addr = e->sampleData;
    out->start = 0;
    out->loop = rec[2];
    out->length = rec[1] & 0xFFFFFF;
    out->loopLength = rec[3];
    out->compType = (uint8_t)(rec[1] >> 24);
    return 0;
}
RE_HOOK(0x0058D5ED, dataGetSample);

// 0058d6ca
void* __fastcall dataGetCurve(uint16_t id)
{
    const DataIdPtr* e = FindId(g_dataCurveTab, g_dataNumCurves, id);
    return e ? e->ptr : NULL;
}
RE_HOOK(0x0058D6CA, dataGetCurve);

// 0058d717
void* __fastcall dataGetKeymap(uint16_t id)
{
    const DataIdPtr* e = FindId(g_dataKeymapTab, g_dataNumKeymaps, id);
    return e ? e->ptr : NULL;
}
RE_HOOK(0x0058D717, dataGetKeymap);

// 0058d77f: *count receives the number of layer entries.
void* __fastcall dataGetLayer(uint16_t id, uint16_t* count)
{
    const DataIdPtr* e = FindId(g_dataLayerTab, g_dataNumLayers, id);
    if (!e) return NULL;
    *count = e->count;
    return e->ptr;
}
RE_HOOK(0x0058D77F, dataGetLayer);

// 0058d7f9
FxTab* __fastcall dataGetFX(uint16_t id)
{
    FxTab key = {};
    key.id = id;
    return (FxTab*)sndBSearch(&key, g_dataFXTab, (uint32_t)g_dataNumFX, sizeof(FxTab), (DataCmp)dataFXCmp);
}
RE_HOOK(0x0058D7F9, dataGetFX);
