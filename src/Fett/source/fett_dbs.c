// Fett/source/dbs.c (file name guessed): "dbs_*" script natives over text databases (comma separated
// records, '"' quoting). A database handle `rec` keeps its FILE handle at +0x10c, the position of the
// current record's line at +0x110 and a cached record count at +0x114 (-1 = unknown).
// FILE service (0x708644): slot 2 read(file, buf, n), 4 tell(file), 5 seek(file, pos, whence), 11 getc(file).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "re/hook.h"
#include "fett/fett.h"

RE_FUNC(0x00504700, s32, __cdecl, dbs_RecordSeek, (void *rec, s32 index, s32 mode));
s32 __cdecl dbs_RecordSize(s32 rec);   // fett_misc.c

typedef s32(__cdecl * SvcFn)(...);   // any cdecl service slot
#define FILE_SVC RE_GLOBAL(0x00708644, void **)
#define F_READ(file, buf, n) ((SvcFn)FILE_SVC[2])(file, buf, n)
#define F_TELL(file)         ((SvcFn)FILE_SVC[4])(file)
#define F_SEEK(file, pos)    ((SvcFn)FILE_SVC[5])(file, pos, 0)
#define F_GETC(file)         ((SvcFn)FILE_SVC[11])(file)

#define REC_FILE(r)   (*(s32 *)((u8 *)(r) + 0x10c))
#define REC_CURSOR(r) (*(s32 *)((u8 *)(r) + 0x110))
#define REC_COUNT(r)  (*(s32 *)((u8 *)(r) + 0x114))

// 00504b3f: number of records, counted once by seeking far past the end.
s32 __cdecl dbs_RecordCount(s32 rec)
{
    u8 *r = (u8 *)rec;
    if (REC_COUNT(r) < 0) {
        s32 pos = F_TELL(REC_FILE(r));
        s32 cursor = REC_CURSOR(r);
        REC_COUNT(r) = dbs_RecordSeek(r, 10000, 1);
        F_SEEK(REC_FILE(r), pos);
        REC_CURSOR(r) = cursor;
    }
    return REC_COUNT(r);
}
RE_HOOK(0x00504B3F, dbs_RecordCount);

// 00504c56: copies the current record's text into buf (at most max-1 bytes; the terminator goes to
// buf[max], one past, as in the original) and restores the file position.
s32 __cdecl dbs_RecordGet(s32 rec, s32 buf, s32 max)
{
    u8 *r = (u8 *)rec;
    s32 size = dbs_RecordSize(rec) + 1;
    if (size < max)
        max = size;
    s32 pos = F_TELL(REC_FILE(r));
    F_READ(REC_FILE(r), buf, max - 1);
    *(char *)(buf + max) = 0;
    F_SEEK(REC_FILE(r), pos);
    return 0;
}
RE_HOOK(0x00504C56, dbs_RecordGet);

// 00504ce6: number of fields (commas outside quotes, plus one) of the current line.
s32 __cdecl dbs_FieldCount(s32 rec)
{
    u8 *r = (u8 *)rec;
    s32 n = 1;
    bool quoted = false;
    s32 pos = F_TELL(REC_FILE(r));
    s32 c;
    do {
        c = F_GETC(REC_FILE(r));
        if (c == '"')
            quoted = !quoted;
        if (c == ',' && !quoted)
            n++;
    } while (c != -1 && (quoted || (c != '\n' && c != '\r')));
    F_SEEK(REC_FILE(r), pos);
    return n;
}
RE_HOOK(0x00504CE6, dbs_FieldCount);

// 00504d91: copies field number `field` of the current line into dst (at most max-1 characters,
// quotes removed, "" kept as one quote).
s32 __cdecl dbs_FieldGet(s32 rec, s32 dst, s32 max, s32 field)
{
    u8 *r = (u8 *)rec;
    char *d = (char *)dst;
    s32 c = 0, prev;
    bool quoted = false;
    s32 pos = F_TELL(REC_FILE(r));
    for (;;) {
        prev = c;
        c = F_GETC(REC_FILE(r));
        if ((c == '\n' || c == '\r') && !quoted)
            break;
        if (c == ',' && !quoted)
            field--;
        else if (c == '"')
            quoted = !quoted;
        if (field == 0 && (quoted || c != ',') && (c != '"' || (quoted && prev == '"'))) {
            if (max <= 1)
                break;
            *d++ = (char)c;
            max--;
        }
        if (c == -1 || field < 0)
            break;
    }
    *d = 0;
    F_SEEK(REC_FILE(r), pos);
    return 0;
}
RE_HOOK(0x00504D91, dbs_FieldGet);

// 00504eaf: length of field number `field` (same scan as FieldGet) plus one.
s32 __cdecl dbs_FieldSize(s32 rec, s32 field)
{
    u8 *r = (u8 *)rec;
    s32 c = 0, prev, len = 0;
    bool quoted = false;
    s32 pos = F_TELL(REC_FILE(r));
    for (;;) {
        prev = c;
        c = F_GETC(REC_FILE(r));
        if ((c == '\n' || c == '\r') && !quoted)
            break;
        if (c == ',' && !quoted)
            field--;
        else if (c == '"')
            quoted = !quoted;
        if (field == 0 && (quoted || c != ',') && (c != '"' || prev == '"'))
            len++;
        if (c == -1 || field < 0)
            break;
    }
    F_SEEK(REC_FILE(r), pos);
    return len + 1;
}
RE_HOOK(0x00504EAF, dbs_FieldSize);
