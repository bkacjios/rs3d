// RE_EDITOR: the level's actor file "level/lv_N/dat" as the editor holds it, and written back.
//
// The file (see src/world/l3d.c L3d_Load): a header of 9 {u32 count, u32 offset} pairs, one per kind (0 actors, 2 points,
// 3 paths, 6 areas, 7 zones; 1, 4, 5 unused; 8: byte size and offset of the name table). For each kind with records an
// offset table (u32 per record, relative to the table) followed by the records. Every record starts with the ActorRec
// header: u16 type, u16 id (= its index), u16 objId, u32 size (+8, the record's bytes, padded to 4), u32 name (+0x0c), pos.
// Strings and arrays of a record sit after its fixed part and are reached through u32 fields that hold offsets from the
// record's start (0: none); which fields those are depends on kind and type (LevelDat_PointerFields, found from the
// shipped levels). The name table: 256 u32 bucket offsets (from the table), each bucket {s32 kind, u32 index} pairs ended
// by {-1, -1}; the bucket of a name is (h = 0xffff, h = h * 33 + signed char) & 0xff.
//
// Parsing and writing again gives the same bytes for all 20 shipped levels (tests/editor/t_level_dat.c).
#ifndef EDITOR_LEVEL_DAT_H
#define EDITOR_LEVEL_DAT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { LDAT_KINDS = 8, LDAT_MAX_PTRS = 12 };

// Bytes that a pointer field reaches: from its offset to the next such offset (or the record's end).
typedef struct LevelDatPiece {
    uint8_t* data;
    uint32_t size;
} LevelDatPiece;

typedef struct LevelDatRec {
    uint8_t  kind;
    uint8_t* fixed;                 // the bytes before the first piece; header fields are read and written here
    uint32_t fixedSize;
    int      numPieces;
    LevelDatPiece pieces[LDAT_MAX_PTRS];
    int      numFields;
    uint32_t field[LDAT_MAX_PTRS];  // pointer fields in use (non-zero) ...
    int      fieldPiece[LDAT_MAX_PTRS];   // ... and the piece each one reaches
} LevelDatRec;

typedef struct LevelDat {
    LevelDatRec* recs[LDAT_KINDS];
    int count[LDAT_KINDS];
    int cap[LDAT_KINDS];
} LevelDat;

int  LevelDat_Parse(LevelDat* out, const uint8_t* file, uint32_t size);   // 1 ok, 0 malformed (out then empty)
uint8_t* LevelDat_Write(const LevelDat* dat, uint32_t* size);              // malloc'd file; ids, sizes and names redone
void LevelDat_Free(LevelDat* dat);

// The u32 fields of a record of this kind and type that may hold record-relative offsets.
int  LevelDat_PointerFields(int kind, uint16_t type, uint32_t flags4c, uint32_t* out);

uint16_t LevelDat_Type(const LevelDatRec* r);
const char* LevelDat_String(const LevelDatRec* r, uint32_t field);         // NULL if the field is not in use
static inline const char* LevelDat_Name(const LevelDatRec* r) { return LevelDat_String(r, 0x0c); }
void LevelDat_SetString(LevelDatRec* r, uint32_t field, const char* text); // NULL or "" clears the field
uint32_t LevelDat_U32(const LevelDatRec* r, uint32_t ofs);                 // 0 past the fixed part
void LevelDat_SetU32(LevelDatRec* r, uint32_t ofs, uint32_t v);
float LevelDat_F32(const LevelDatRec* r, uint32_t ofs);
void LevelDat_SetF32(LevelDatRec* r, uint32_t ofs, float v);

LevelDatRec* LevelDat_Insert(LevelDat* dat, int kind, int index, const LevelDatRec* copyOf);  // copy (or empty) at index
void LevelDat_Remove(LevelDat* dat, int kind, int index);
void LevelDat_CopyRec(LevelDatRec* dst, const LevelDatRec* src);  // deep copy; dst is overwritten (not freed)
void LevelDat_FreeRec(LevelDatRec* r);

#ifdef __cplusplus
}
#endif
#endif
