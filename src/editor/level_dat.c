// RE_EDITOR: reading and writing "level/lv_N/dat" (see level_dat.h).
#include <stdlib.h>
#include <string.h>
#include "level_dat.h"

static uint32_t Rd32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void Wr32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

// From the shipped levels: every u32 field that holds 0 or the start of data behind the fixed part in all records of the
// type. +0x0c is the name in every kind; +0x5c the model of a plain actor (unless flags +0x4c & 2).
int LevelDat_PointerFields(int kind, uint16_t type, uint32_t flags4c, uint32_t* out)
{
    int n = 0;
    out[n++] = 0x0c;
    switch (kind) {
    case 0:
        if ((flags4c & 2) == 0)
            out[n++] = 0x5c;
        switch (type) {
        case 0x01: case 0x46:
            out[n++] = 0x90;
            break;
        case 0x0c: case 0x0e: case 0x0f: case 0x12: case 0x13: case 0x1f: case 0x21: case 0x24: case 0x25: case 0x29:
        case 0x2b: case 0x2c: case 0x2d: case 0x2e: case 0x2f: case 0x30: case 0x31: case 0x34: case 0x35: case 0x3b:
        case 0x3c: case 0x3d: case 0x3e: case 0x40: case 0x43: case 0x47: case 0x48: case 0x4d:
            out[n++] = 0x8c;
            break;
        case 0x26:
            out[n++] = 0x64;
            out[n++] = 0x68;
            break;
        case 0x27:
            out[n++] = 0x94;
            break;
        case 0x37:
            out[n++] = 0x8c;
            for (uint32_t f = 0xe4; f <= 0xf4; f += 4)
                out[n++] = f;
            break;
        }
        break;
    case 3:     // paths: points at +0x20, +0x28 count of the array at +0x2c, eight names from +0x60
        out[n++] = 0x20;
        out[n++] = 0x2c;
        for (uint32_t f = 0x60; f <= 0xd0; f += 0x10)
            out[n++] = f;
        break;
    case 7:
        if (type == 0x18)
            out[n++] = 0x58;
        if (type == 0x19) {
            out[n++] = 0x68;
            out[n++] = 0x78;
            out[n++] = 0x80;
        }
        break;
    }
    return n;
}

uint16_t LevelDat_Type(const LevelDatRec* r) { return (uint16_t)(r->fixed[0] | r->fixed[1] << 8); }

uint32_t LevelDat_U32(const LevelDatRec* r, uint32_t ofs) { return ofs + 4 <= r->fixedSize ? Rd32(r->fixed + ofs) : 0; }

void LevelDat_SetU32(LevelDatRec* r, uint32_t ofs, uint32_t v)
{
    if (ofs + 4 <= r->fixedSize)
        Wr32(r->fixed + ofs, v);
}

float LevelDat_F32(const LevelDatRec* r, uint32_t ofs)
{
    uint32_t v = LevelDat_U32(r, ofs);
    float f;
    memcpy(&f, &v, 4);
    return f;
}

void LevelDat_SetF32(LevelDatRec* r, uint32_t ofs, float v)
{
    uint32_t u;
    memcpy(&u, &v, 4);
    LevelDat_SetU32(r, ofs, u);
}

static int FieldIndex(const LevelDatRec* r, uint32_t field)
{
    for (int i = 0; i < r->numFields; i++)
        if (r->field[i] == field)
            return i;
    return -1;
}

const char* LevelDat_String(const LevelDatRec* r, uint32_t field)
{
    int i = FieldIndex(r, field);
    if (i < 0)
        return NULL;
    const LevelDatPiece* p = &r->pieces[r->fieldPiece[i]];
    if (p->size == 0 || memchr(p->data, 0, p->size) == NULL)
        return NULL;
    return (const char*)p->data;
}

static void DropPiece(LevelDatRec* r, int piece)
{
    free(r->pieces[piece].data);
    for (int k = piece; k + 1 < r->numPieces; k++)
        r->pieces[k] = r->pieces[k + 1];
    r->numPieces--;
    for (int i = 0; i < r->numFields; i++)
        if (r->fieldPiece[i] > piece)
            r->fieldPiece[i]--;
}

void LevelDat_SetString(LevelDatRec* r, uint32_t field, const char* text)
{
    if (field + 4 > r->fixedSize)
        return;
    int i = FieldIndex(r, field);
    if (text == NULL || text[0] == 0) {
        if (i < 0)
            return;
        int piece = r->fieldPiece[i];
        for (int k = i; k + 1 < r->numFields; k++) {
            r->field[k] = r->field[k + 1];
            r->fieldPiece[k] = r->fieldPiece[k + 1];
        }
        r->numFields--;
        Wr32(r->fixed + field, 0);
        int shared = 0;
        for (int k = 0; k < r->numFields; k++)
            shared |= r->fieldPiece[k] == piece;
        if (!shared)
            DropPiece(r, piece);
        return;
    }
    const uint32_t n = (uint32_t)strlen(text) + 1;
    uint8_t* copy = malloc(n);
    memcpy(copy, text, n);
    if (i >= 0) {
        int piece = r->fieldPiece[i];
        int shared = 0;
        for (int k = 0; k < r->numFields; k++)
            shared |= k != i && r->fieldPiece[k] == piece;
        if (!shared) {
            free(r->pieces[piece].data);
            r->pieces[piece].data = copy;
            r->pieces[piece].size = n;
            return;
        }
    }
    if (r->numPieces >= LDAT_MAX_PTRS) {
        free(copy);
        return;
    }
    r->pieces[r->numPieces].data = copy;
    r->pieces[r->numPieces].size = n;
    if (i < 0) {
        if (r->numFields >= LDAT_MAX_PTRS)
            return;
        i = r->numFields++;
        r->field[i] = field;
    }
    r->fieldPiece[i] = r->numPieces++;
}

void LevelDat_FreeRec(LevelDatRec* r)
{
    free(r->fixed);
    for (int i = 0; i < r->numPieces; i++)
        free(r->pieces[i].data);
    memset(r, 0, sizeof *r);
}

void LevelDat_CopyRec(LevelDatRec* dst, const LevelDatRec* src)
{
    *dst = *src;
    dst->fixed = malloc(src->fixedSize);
    memcpy(dst->fixed, src->fixed, src->fixedSize);
    for (int i = 0; i < src->numPieces; i++) {
        dst->pieces[i].data = malloc(src->pieces[i].size ? src->pieces[i].size : 1);
        memcpy(dst->pieces[i].data, src->pieces[i].data, src->pieces[i].size);
    }
}

void LevelDat_Free(LevelDat* dat)
{
    for (int k = 0; k < LDAT_KINDS; k++) {
        for (int i = 0; i < dat->count[k]; i++)
            LevelDat_FreeRec(&dat->recs[k][i]);
        free(dat->recs[k]);
    }
    memset(dat, 0, sizeof *dat);
}

static LevelDatRec* Grow(LevelDat* dat, int kind)
{
    if (dat->count[kind] == dat->cap[kind]) {
        dat->cap[kind] = dat->cap[kind] ? dat->cap[kind] * 2 : 16;
        dat->recs[kind] = realloc(dat->recs[kind], (size_t)dat->cap[kind] * sizeof(LevelDatRec));
    }
    return &dat->recs[kind][dat->count[kind]++];
}

// One record of size bytes: its pieces are cut at the offsets its pointer fields hold.
static int ParseRec(LevelDatRec* r, int kind, const uint8_t* p, uint32_t size)
{
    memset(r, 0, sizeof *r);
    r->kind = (uint8_t)kind;
    if (size < 0x1c)
        return 0;
    const uint16_t type = (uint16_t)(p[0] | p[1] << 8);
    uint32_t fields[LDAT_MAX_PTRS];
    const int nf = LevelDat_PointerFields(kind, type, size >= 0x50 ? Rd32(p + 0x4c) : 0, fields);
    uint32_t starts[LDAT_MAX_PTRS];
    int ns = 0;
    for (int i = 0; i < nf; i++) {
        if (fields[i] + 4 > size)
            continue;
        const uint32_t v = Rd32(p + fields[i]);
        if (v == 0)
            continue;
        if (v < fields[i] + 4 || v > size)
            return 0;
        int j = 0;
        while (j < ns && starts[j] != v)
            j++;
        if (j == ns) {
            int k = ns++;
            while (k > 0 && starts[k - 1] > v) {   // sorted
                starts[k] = starts[k - 1];
                k--;
            }
            starts[k] = v;
        }
        r->field[r->numFields++] = fields[i];
    }
    r->fixedSize = ns ? starts[0] : size;
    for (int i = 0; i < r->numFields; i++)
        if (r->field[i] + 4 > r->fixedSize)
            return 0;   // a field inside another one's data: not understood
    r->fixed = malloc(r->fixedSize);
    memcpy(r->fixed, p, r->fixedSize);
    for (int j = 0; j < ns; j++) {
        const uint32_t end = j + 1 < ns ? starts[j + 1] : size;
        r->pieces[j].size = end - starts[j];
        r->pieces[j].data = malloc(r->pieces[j].size ? r->pieces[j].size : 1);
        memcpy(r->pieces[j].data, p + starts[j], r->pieces[j].size);
    }
    r->numPieces = ns;
    for (int i = 0; i < r->numFields; i++) {
        const uint32_t v = Rd32(p + r->field[i]);
        for (int j = 0; j < ns; j++)
            if (starts[j] == v)
                r->fieldPiece[i] = j;
    }
    return 1;
}

int LevelDat_Parse(LevelDat* out, const uint8_t* file, uint32_t size)
{
    memset(out, 0, sizeof *out);
    if (size < 0x48)
        return 0;
    uint32_t count[9], ofs[9];
    for (int k = 0; k < 9; k++) {
        count[k] = Rd32(file + k * 8);
        ofs[k] = Rd32(file + k * 8 + 4);
    }
    for (int k = 0; k < LDAT_KINDS; k++) {
        if (count[k] == 0)
            continue;
        if (ofs[k] + 4 * count[k] > size)
            goto bad;
        uint32_t end = size;     // the next table, or the names
        for (int j = 0; j < 9; j++)
            if ((j == 8 || count[j]) && ofs[j] > ofs[k] && ofs[j] < end)
                end = ofs[j];
        for (uint32_t i = 0; i < count[k]; i++) {
            const uint32_t a = ofs[k] + Rd32(file + ofs[k] + 4 * i);
            const uint32_t b = i + 1 < count[k] ? ofs[k] + Rd32(file + ofs[k] + 4 * (i + 1)) : end;
            if (a >= b || b > size)
                goto bad;
            if (!ParseRec(Grow(out, k), k, file + a, b - a))
                goto bad;
        }
    }
    return 1;
bad:
    LevelDat_Free(out);
    return 0;
}

typedef struct Buf {
    uint8_t* p;
    uint32_t n, cap;
} Buf;

static uint32_t Put(Buf* b, const void* data, uint32_t n)
{
    if (b->n + n > b->cap) {
        while (b->n + n > b->cap)
            b->cap = b->cap ? b->cap * 2 : 0x10000;
        b->p = realloc(b->p, b->cap);
    }
    const uint32_t at = b->n;
    if (data)
        memcpy(b->p + at, data, n);
    else
        memset(b->p + at, 0, n);
    b->n += n;
    return at;
}

static uint8_t NameBucket(const char* name)
{
    uint16_t h = 0xffff;
    for (const char* c = name; *c; c++)
        h = (uint16_t)(h * 33 + (signed char)*c);
    return (uint8_t)h;
}

uint8_t* LevelDat_Write(const LevelDat* dat, uint32_t* size)
{
    Buf b = {0};
    Put(&b, NULL, 0x48);
    uint32_t hdr[9][2] = {{0}};
    for (int k = 0; k < LDAT_KINDS; k++) {
        const int n = dat->count[k];
        if (n == 0) {
            hdr[k][1] = (k == 1 || k == 4 || k == 5) ? 0 : b.n;   // as in the shipped files
            continue;
        }
        const uint32_t table = Put(&b, NULL, 4 * (uint32_t)n);
        hdr[k][0] = (uint32_t)n;
        hdr[k][1] = table;
        for (int i = 0; i < n; i++) {
            const LevelDatRec* r = &dat->recs[k][i];
            const uint32_t start = Put(&b, r->fixed, r->fixedSize);
            Wr32(b.p + table + 4 * i, start - table);
            uint32_t at[LDAT_MAX_PTRS];
            for (int j = 0; j < r->numPieces; j++)
                at[j] = Put(&b, r->pieces[j].data, r->pieces[j].size) - start;
            while ((b.n - start) & 3)
                Put(&b, NULL, 1);
            uint8_t* rec = b.p + start;
            for (int f = 0; f < r->numFields; f++)
                Wr32(rec + r->field[f], at[r->fieldPiece[f]]);
            rec[4] = (uint8_t)i;               // id: the index in its table
            rec[5] = (uint8_t)(i >> 8);
            Wr32(rec + 8, b.n - start);         // the record's size
        }
    }

    // names: 256 buckets, each in table order of kind then index
    const uint32_t names = b.n;
    Put(&b, NULL, 0x400);
    for (int bucket = 0; bucket < 256; bucket++) {
        int any = 0;
        for (int k = 0; k < LDAT_KINDS; k++) {
            for (int i = 0; i < dat->count[k]; i++) {
                const char* name = LevelDat_Name(&dat->recs[k][i]);
                if (name == NULL || NameBucket(name) != bucket)
                    continue;
                if (!any) {
                    Wr32(b.p + names + 4 * bucket, b.n - names);
                    any = 1;
                }
                uint8_t e[8];
                Wr32(e, (uint32_t)k);
                Wr32(e + 4, (uint32_t)i);
                Put(&b, e, 8);
            }
        }
        if (any) {
            static const uint8_t end[8] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
            Put(&b, end, 8);
        }
    }
    hdr[8][0] = b.n - names;
    hdr[8][1] = names;
    for (int k = 0; k < 9; k++) {
        Wr32(b.p + k * 8, hdr[k][0]);
        Wr32(b.p + k * 8 + 4, hdr[k][1]);
    }
    *size = b.n;
    return b.p;
}

LevelDatRec* LevelDat_Insert(LevelDat* dat, int kind, int index, const LevelDatRec* copyOf)
{
    Grow(dat, kind);
    const int n = dat->count[kind];
    if (index < 0 || index >= n)
        index = n - 1;
    memmove(&dat->recs[kind][index + 1], &dat->recs[kind][index], (size_t)(n - 1 - index) * sizeof(LevelDatRec));
    LevelDatRec* r = &dat->recs[kind][index];
    if (copyOf) {
        LevelDat_CopyRec(r, copyOf);
    } else {
        memset(r, 0, sizeof *r);
        r->kind = (uint8_t)kind;
        r->fixedSize = 0x1c;
        r->fixed = calloc(1, r->fixedSize);
    }
    return r;
}

void LevelDat_Remove(LevelDat* dat, int kind, int index)
{
    if (index < 0 || index >= dat->count[kind])
        return;
    LevelDat_FreeRec(&dat->recs[kind][index]);
    memmove(&dat->recs[kind][index], &dat->recs[kind][index + 1],
            (size_t)(dat->count[kind] - index - 1) * sizeof(LevelDatRec));
    dat->count[kind]--;
}
