// Fett/source/dbs.c (file name guessed): "dbs_*" script natives over text databases (comma separated
// records, '"' quoting). A database handle `rec` keeps its FILE handle at +0x10c, the position of the
// current record's line at +0x110 and a cached record count at +0x114 (-1 = unknown).
// FILE service (0x708644): slot 2 read(file, buf, n), 4 tell(file), 5 seek(file, pos, whence), 11 getc(file).
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include <string.h>

#include "re/hook.h"
#include "Fett/source/fett.h"

s32 __cdecl dbs_RecordSeek(void *rec, s32 index, s32 mode);   // below
s32 __cdecl dbs_RecordSize(s32 rec);   // fett_misc.c

typedef s32(__cdecl * SvcFn)(...);   // any cdecl service slot
#define FILE_SVC RE_GLOBAL(0x00708644, void **)
#define F_READ(file, buf, n) ((SvcFn)FILE_SVC[2])(file, buf, n)
#define F_TELL(file)         ((SvcFn)FILE_SVC[4])(file)
#define F_SEEK(file, pos)    ((SvcFn)FILE_SVC[5])(file, pos, 0)
#define F_GETC(file)         ((SvcFn)FILE_SVC[11])(file)

#define REC_FILE(r)   (*(s32 *)((u8 *)(r) + 0x10c))
#define REC_CURSOR(r) (*(s32 *)((u8 *)(r) + 0x110))
#define REC_COUNT(r)  (*(s32 *)((u8 *)(r) + 0x114))   // -1 = not counted yet
#define REC_CAP(r)    (*(s32 *)((u8 *)(r) + 0x118))   // capacity of the line position table
#define REC_KNOWN(r)  (*(s32 *)((u8 *)(r) + 0x11c))   // entries of the table that are valid
#define REC_IDX(r)    (*(s32 **)((u8 *)(r) + 0x120))  // file position of each known record line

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

// ---- the three open database slots (0x6a6ac8) -------------------------------------------------------
#define g_dbSlots  RE_ARRAY(0x006A6AC8, u8 *)
#define g_dbState  RE_GLOBAL(0x006A6AD4, s32)
#define g_dbState2 RE_GLOBAL(0x006A6AD8, s32)
#define MEM_SVC    RE_GLOBAL(0x00708658, void **)

typedef void(__cdecl * MemFreeFn)(void *p, const char *file, s32 line);

// 00503f00
void __cdecl FettDb_Startup(void)
{
    for (s32 i = 0; i < 3; i++)
        g_dbSlots[i] = 0;
    g_dbState = 1;
    g_dbState2 = 0;
}
RE_HOOK(0x00503F00, FettDb_Startup);

// Closes the file, frees the line buffer (+0x120) and the record of every open slot. The two callers
// differ only in the source lines passed to Free and in the state word they set afterwards.
static void FreeDbSlots(const char *bufFile, s32 bufLine, const char *recFile, s32 recLine)
{
    for (s32 i = 0; i < 3; i++) {
        if (g_dbSlots[i] != 0) {
            u8 *r = g_dbSlots[i];
            if (*(s32 *)(r + 0x10c) != 0)
                ((SvcFn)FILE_SVC[1])(*(s32 *)(r + 0x10c));
            if (*(s32 *)(g_dbSlots[i] + 0x120) != 0) {
                if (*(s32 *)(g_dbSlots[i] + 0x120) != 0)
                    ((MemFreeFn)MEM_SVC[1])(*(void **)(g_dbSlots[i] + 0x120), bufFile, bufLine);
                *(s32 *)(g_dbSlots[i] + 0x120) = 0;
            }
            if (g_dbSlots[i] != 0)
                ((MemFreeFn)MEM_SVC[1])(g_dbSlots[i], recFile, recLine);
            g_dbSlots[i] = 0;
        }
    }
}

// 00503f46: Fett_Shutdown path.
void __cdecl FettDb_Shutdown(void)
{
    FreeDbSlots(RE_ARRAY(0x00619930, char), 0x3a, RE_ARRAY(0x0061995C, char), 0x3b);
    g_dbState = 0;
}
RE_HOOK(0x00503F46, FettDb_Shutdown);

// 0050404f: same, used when the databases are reset (state word 5).
void __cdecl FettDb_Reset(void)
{
    FreeDbSlots(RE_ARRAY(0x00619988, char), 0x4d, RE_ARRAY(0x006199B4, char), 0x4e);
    g_dbState2 = 5;
}
RE_HOOK(0x0050404F, FettDb_Reset);

// ---- Database.c: open, close, seek, index file ---------------------------------------------------------------
// A database handle is 0x124 bytes: the file name (0x10c bytes), the FILE at +0x10c, the current record at +0x110, the
// record count at +0x114, and the table of line start positions (+0x120, capacity +0x118, valid entries +0x11c). The
// table comes from the ".csi" file next to the database when it matches the database's size, else it starts with the
// single entry 0 and grows while the file is scanned. FILE service: 0 open, 1 close, 4 tell, 5 seek(file, pos,
// whence), 7 size, 8 gets, 10 printf, 11 getc. MEMORY service: 0 alloc, 1 free, 2 realloc.
#define DB_FILE_NAME ((const char *)"D:\\Scoundrel\\Code\\Fett\\source\\Database.c")
typedef void *(__cdecl * MemAllocFn)(u32 size, const char *file, s32 line);
typedef void *(__cdecl * MemReallocFn)(void *p, u32 size, const char *file, s32 line);
RE_FUNC(0x0059E470, s32, __cdecl, dbs_sprintf, (char *dst, const char *fmt, ...));
RE_FUNC(0x005A24A0, s32, __cdecl, dbs_sscanf, (const char *buf, const char *fmt, ...));
RE_FUNC(0x00550950, void, __cdecl, dbs_ErrorPrintf, (const char *fmt, ...));
s32 __cdecl dbs_FieldCount(s32 rec);
void __cdecl dbs_DatabaseClose(void *db);
#define DB_ORIG_STR(a) ((const char *)(a))

// 00504158: opens the database "<dir><name>" (the two strings are joined). A handle from the cache of closed ones
// (g_dbSlots) with the same name is taken out of it, rewound and returned. Otherwise a new handle is built: file
// opened, then the index "<path minus its last four characters>.csi" (four numbers "a size count capacity" and one line
// per record position) is used when its size field is the database's size and the table can be allocated; else the table
// has capacity 100 with the single entry 0 (and the count stays unknown, -1). Returns 0 when memory or the file is missing.
void *__cdecl dbs_DatabaseOpen(const char *dir, const char *name)
{
    char path[0x100];
    char line[0x50];
    u8 *db;
    dbs_sprintf(path, "%s%s", dir, name);
    for (s32 i = 0; i < 3; i++) {
        if (g_dbSlots[i] != 0 && strcmp((char *)g_dbSlots[i], path) == 0) {
            db = g_dbSlots[i];
            g_dbSlots[i] = 0;
            REC_CURSOR(db) = 0;
            ((SvcFn)FILE_SVC[5])(REC_FILE(db), 0, 0);
            return db;
        }
    }
    db = ((MemAllocFn)MEM_SVC[0])(0x124, DB_ORIG_STR(RE_ADDR(0x006199E8)), 0x72);
    if (db != 0) {
        strcpy((char *)db, path);
        REC_FILE(db) = ((SvcFn)FILE_SVC[0])(db, "rb");
        if (REC_FILE(db) != 0) {
            REC_CURSOR(db) = 0;
            REC_COUNT(db) = -1;
            *(s32 *)(db + 0x120) = 0;
            if (strlen(path) > 4) {
                s32 values[4];
                path[strlen(path) - 4] = 0;
                strcat(path, ".csi");
                s32 csi = ((SvcFn)FILE_SVC[0])(path, "rb");
                if (csi != 0) {
                    ((SvcFn)FILE_SVC[8])(csi, line, 0x50);
                    dbs_sscanf(line, "%ld %ld %ld %ld", &values[0], &values[1], &values[2], &values[3]);
                    if (values[1] == ((SvcFn)FILE_SVC[7])(REC_FILE(db))) {
                        REC_IDX(db) = ((MemAllocFn)MEM_SVC[0])(values[2] * 4, DB_ORIG_STR(RE_ADDR(0x00619A34)), 0x96);
                        if (REC_IDX(db) != 0) {
                            REC_COUNT(db) = values[2];
                            REC_CAP(db) = values[2];
                            REC_KNOWN(db) = values[2];
                            for (s32 i = 0; i < values[2]; i++) {
                                ((SvcFn)FILE_SVC[8])(csi, line, 0x50);
                                dbs_sscanf(line, "%ld", &REC_IDX(db)[i]);
                            }
                            ((SvcFn)FILE_SVC[1])(csi);
                            return db;
                        }
                    }
                    ((SvcFn)FILE_SVC[1])(csi);
                }
            }
            REC_IDX(db) = ((MemAllocFn)MEM_SVC[0])(0x190, DB_ORIG_STR(RE_ADDR(0x00619A64)), 0xae);
            if (REC_IDX(db) != 0) {
                REC_CAP(db) = 100;
                REC_IDX(db)[0] = 0;
                REC_KNOWN(db) = 1;
                return db;
            }
            ((SvcFn)FILE_SVC[1])(REC_FILE(db));
        }
        if (db != 0)
            ((MemFreeFn)MEM_SVC[1])(db, DB_ORIG_STR(RE_ADDR(0x00619A90)), 0xba);
        db = 0;
    }
    return 0;
}
RE_HOOK(0x00504158, dbs_DatabaseOpen);

// 00504529: closes a handle. While the databases are in use (state words) the handle goes into the cache g_dbSlots
// (the oldest cached one is closed and freed, the others move down) so reopening it is cheap; otherwise it is freed
// at once. Every close also lowers the second state word by one (not below 0).
void __cdecl dbs_DatabaseClose(void *dbp)
{
    u8 *db = dbp;
    if (g_dbState != 0 && g_dbState2 == 0) {
        if (g_dbSlots[0] != 0) {
            if (REC_FILE(g_dbSlots[0]) != 0)
                ((SvcFn)FILE_SVC[1])(REC_FILE(g_dbSlots[0]));
            if (REC_IDX(g_dbSlots[0]) != 0) {
                if (REC_IDX(g_dbSlots[0]) != 0)
                    ((MemFreeFn)MEM_SVC[1])(REC_IDX(g_dbSlots[0]), DB_ORIG_STR(RE_ADDR(0x00619ABC)), 0xcc);
                REC_IDX(g_dbSlots[0]) = 0;
            }
            if (g_dbSlots[0] != 0)
                ((MemFreeFn)MEM_SVC[1])(g_dbSlots[0], DB_ORIG_STR(RE_ADDR(0x00619AE8)), 0xcd);
            g_dbSlots[0] = 0;
        }
        for (s32 i = 0; i < 2; i++)
            g_dbSlots[i] = g_dbSlots[i + 1];
        g_dbSlots[2] = db;
    } else if (db != 0) {
        if (REC_FILE(db) != 0)
            ((SvcFn)FILE_SVC[1])(REC_FILE(db));
        if (REC_IDX(db) != 0) {
            if (REC_IDX(db) != 0)
                ((MemFreeFn)MEM_SVC[1])(REC_IDX(db), DB_ORIG_STR(RE_ADDR(0x00619B14)), 0xd5);
            REC_IDX(db) = 0;
        }
        if (db != 0)
            ((MemFreeFn)MEM_SVC[1])(db, DB_ORIG_STR(RE_ADDR(0x00619B40)), 0xd6);
        db = 0;
    }
    if (g_dbState2 != 0)
        g_dbState2--;
}
RE_HOOK(0x00504529, dbs_DatabaseClose);

// 00504700: moves to a record. mode 0: `index` is the record number; 1: `index` records forward (negative = back);
// 2: `index` counted from the end (needs the record count). Known positions are looked up in the table; beyond them the
// file is scanned from the last known line (a line start is the character after a line end outside quotes), growing the
// table (capacity + 100 when full) as it goes; hitting the end of the file fixes the record count. Backward moves that
// the table does not cover are scanned in reverse (reported as "Unexpected reverse seek"). Returns the new record number
// (the file is left at the start of that record's line).
s32 __cdecl dbs_RecordSeek(void *dbp, s32 index, s32 mode)
{
    u8 *db = dbp;
    s32 quote = 0, cur = 0, prev = 0, pos;
    if (mode == 0)
        index = index - REC_CURSOR(db);
    else if (mode == 2)
        index = dbs_RecordCount((s32)db) + index - REC_CURSOR(db);
    if (REC_CURSOR(db) + index < REC_KNOWN(db)) {
        REC_CURSOR(db) = REC_CURSOR(db) + index;
        ((SvcFn)FILE_SVC[5])(REC_FILE(db), REC_IDX(db)[REC_CURSOR(db)], 0);
        return REC_CURSOR(db);
    }
    ((SvcFn)FILE_SVC[5])(REC_FILE(db), REC_IDX(db)[REC_KNOWN(db) - 1], 0);
    index = index - (REC_KNOWN(db) - 1 - REC_CURSOR(db));
    REC_CURSOR(db) = REC_KNOWN(db) - 1;
    if (index > 0) {
        while (index > 0 && cur != -1) {
            prev = cur;
            cur = F_GETC(REC_FILE(db));
            if ((prev == '\n' || prev == '\r') && cur != '\n' && cur != '\r' && quote == 0) {
                index--;
                REC_CURSOR(db)++;
                if (REC_CURSOR(db) >= REC_CAP(db)) {
                    REC_IDX(db) = ((MemReallocFn)MEM_SVC[2])(REC_IDX(db), REC_CURSOR(db) * 4 + 0x190, DB_ORIG_STR(RE_ADDR(0x00619B6C)), 0x11f);
                    if (REC_IDX(db) != 0)
                        REC_CAP(db) = REC_CURSOR(db) + 100;
                }
                if (REC_CURSOR(db) < REC_CAP(db)) {
                    if (REC_KNOWN(db) != REC_CURSOR(db))
                        dbs_ErrorPrintf("%s line %d: Unexpected quickseek location.", DB_ORIG_STR(RE_ADDR(0x00619B98)), 0x12c);
                    REC_IDX(db)[REC_CURSOR(db)] = F_TELL(REC_FILE(db)) - 1;
                    REC_KNOWN(db) = REC_CURSOR(db) + 1;
                }
            }
            if (cur == '"')
                quote = quote == 0;
            if (cur == -1 && REC_COUNT(db) < 0)
                REC_COUNT(db) = REC_CURSOR(db);
            if (index == 0) {
                REC_CURSOR(db)--;
                ((SvcFn)FILE_SVC[5])(REC_FILE(db), -1, 1);
            }
        }
    } else if (index < 0) {
        dbs_ErrorPrintf("%s line %d: Unexpected reverse seek.", DB_ORIG_STR(RE_ADDR(0x00619BF0)), 0x147);
        pos = F_TELL(REC_FILE(db));
        while (index <= 0 && pos > 0) {
            prev = cur;
            ((SvcFn)FILE_SVC[5])(REC_FILE(db), -1, 1);
            cur = F_GETC(REC_FILE(db));
            ((SvcFn)FILE_SVC[5])(REC_FILE(db), -1, 1);
            pos--;
            if (pos == 0 || (prev != '\n' && prev != '\r' && (cur == '\n' || cur == '\r') && quote == 0)) {
                index++;
                REC_CURSOR(db)--;
            }
            if (cur == '"')
                quote = quote == 0;
        }
        if (pos > 0)
            F_GETC(REC_FILE(db));
    }
    return REC_CURSOR(db);
}
RE_HOOK(0x00504700, dbs_RecordSeek);

// ---- dbs_IndexCreate ------------------------------------------------------------------------------------
RE_FUNC(0x005085A3, s32, __cdecl, dbs_UseDatabaseDialog, (char *dir, char *name, s32 *record, s32 *field));
#define g_dbsDefaultDir  ((char *)RE_ADDR(0x006A6AE0))   // directory / file name chosen with the database dialog
#define g_dbsDefaultName ((char *)RE_ADDR(0x006A6BA8))
#define g_dbsSvc         RE_GLOBAL(0x00708604, void **)   // slot 7 (+0x1c) is called with the index path before it is rewritten

// 00504fa7: script native dbs_IndexCreate(dir, name): writes the index file ".csi" of a database (see dbs_DatabaseOpen):
// "100 <file size> <records> <fields>" and one line start position per record, with a progress dialog ("Processing
// Records", "Cancel", 99 steps). Without a directory or a name the database dialog picks one (it returns nonzero when
// cancelled). The service 0x708604 slot 7 is called with the index path first (it presumably deletes the old index so
// that the database is opened by scanning). The handle is closed at the end.
void __cdecl dbs_IndexCreate(const char *dir, const char *name)
{
    typedef void *(__cdecl * ProgressOpenFn)(s32, const char *, const char *, s32);
    typedef void(__cdecl * ProgressUpdateFn)(void *, s32, s32, const char *, ...);
    typedef void(__cdecl * ProgressCloseFn)(void *);
    char path[0xe0];
    if (dir == 0 || name == 0) {
        if (dbs_UseDatabaseDialog(g_dbsDefaultDir, g_dbsDefaultName, 0, 0) != 0)
            return;
    }
    if (dir == 0 || name == 0) {
        dir = g_dbsDefaultDir;
        name = g_dbsDefaultName;
    }
    dbs_sprintf(path, "%s%s", dir, name);
    s32 file = ((SvcFn)FILE_SVC[0])(path, "rb");
    if (file == 0)
        return;
    s32 size = ((SvcFn)FILE_SVC[7])(file);
    ((SvcFn)FILE_SVC[1])(file);
    if (strlen(path) <= 4)
        return;
    path[strlen(path) - 4] = 0;
    strcat(path, ".csi");
    ((SvcFn)g_dbsSvc[7])(path);
    u8 *db = dbs_DatabaseOpen(dir, name);
    if (db == 0)
        return;
    s32 records = dbs_RecordCount((s32)db);
    s32 fields = dbs_FieldCount((s32)db);
    file = ((SvcFn)FILE_SVC[0])(path, "wt");
    if (file != 0) {
        ((SvcFn)FILE_SVC[10])(file, "%d %ld %d %d\n", 100, size, records, fields);
        void *dlg = ((ProgressOpenFn)g_fettGui->DlgProgressOpen)(0, "Processing Records", "Cancel", 99);
        for (s32 i = 0; i < records; i++) {
            if (dlg != 0)
                ((ProgressUpdateFn)g_fettGui->DlgProgressUpdate)(dlg, i, records, "Record %d/%d", i, records);
            dbs_RecordSeek(db, i, 0);
            ((SvcFn)FILE_SVC[10])(file, "%ld\n", REC_IDX(db)[i]);
        }
        if (dlg != 0)
            ((ProgressCloseFn)g_fettGui->DlgProgressClose)(dlg);
        ((SvcFn)FILE_SVC[1])(file);
    }
    dbs_DatabaseClose(db);
}
RE_HOOK(0x00504FA7, dbs_IndexCreate);

// ---- prc_SortDatabase / prc_FilterDatabase --------------------------------------------------------------------------
RE_FUNC(0x00505849, s32, __cdecl, dbs_strcmpi, (const char *a, const char *b));      // "strcmpi" native (fett_small3.c)
RE_FUNC(0x005055C0, void, __cdecl, dbs_WriteRecord, (void *file, void *db, s32 record, s32 fields));   // CSV row writer
RE_FUNC(0x005A2B90, s32, __cdecl, dbs_Toupper, (s32 c));
#define g_prcInDir    ((char *)RE_ADDR(0x006AE118))   // input / output file chosen with the dialogs (dir + name)
#define g_prcInName   ((char *)RE_ADDR(0x006AE1E0))
#define g_prcOutDir   ((char *)RE_ADDR(0x006AE220))
#define g_prcOutName  ((char *)RE_ADDR(0x006AE2E8))
#define g_prcOutPath  ((char *)RE_ADDR(0x006AE328))
#define g_prcPattern  ((char *)RE_ADDR(0x006AE430))   // text of the "Check Against..." dialog (the filter value lives at 0x6a92f8)
#define g_prcLast     ((char *)RE_ADDR(0x006A92F8))   // sort: last written value; filter: the value to compare with
#define g_prcBest     ((char *)RE_ADDR(0x006A6BE8))   // sort: the smallest value that is larger than the last written
#define g_prcField    ((char *)RE_ADDR(0x006ABA08))   // field text buffer (also used by dbs_WriteRecord)
#define PRC_MASKS     ((void *)RE_ADDR(0x0062CA70))   // file mask table of the file dialog

// The shared start of both natives: asks for the input database and the output file when an argument is missing and
// replaces missing arguments by the dialog results. Returns the dialog's nonzero result when one is cancelled
// (that is the native's result in this case), 0 otherwise. `field` is the field number: the "Use Database" dialog
// writes the chosen field into it (it is the original's parameter slot).
static s32 prc_AskFiles(const char **dir, const char **name, const char **outDir, const char **outName, s32 *field)
{
    typedef s32(__cdecl * FileDlgFn)(void *parent, const char *title, char *dir, char *name, void *masks, char *dir2, char *name2);
    s32 r;
    if (*dir == 0 || *name == 0) {
        r = dbs_UseDatabaseDialog(g_prcInDir, g_prcInName, 0, field);
        if (r != 0)
            return r;
    }
    if (*outDir == 0 || *outName == 0) {
        r = ((FileDlgFn)((void **)g_fettGui)[0x74 / 4])(0, "^f02Create Database...", g_prcOutDir, g_prcOutName, PRC_MASKS, g_prcOutDir, g_prcOutName);
        if (r != 0)
            return r;
    }
    if (*dir == 0)
        *dir = g_prcInDir;
    if (*name == 0)
        *name = g_prcInName;
    if (*outDir == 0)
        *outDir = g_prcOutDir;
    if (*outName == 0)
        *outName = g_prcOutName;
    return 0;
}

// 005059bb: script native prc_SortDatabase(dir, name, outDir, outName, field): writes the records of a database sorted by
// the text of one field (FettApi_strcmpi order) into a new file: a selection sort that picks, for every output
// record, the smallest value above the last written one (equal values are taken in record order). Progress dialog
// "Processing Records" / "Record %d/%d". Shows the dialogs for missing arguments (see prc_AskFiles).
// The result of the original is the eax of its last call (dbs_DatabaseClose, nothing defined); only the cancelled
// dialog results (nonzero) and 0 for an unopenable database are real: 0 is returned otherwise.
// A value that is smaller than everything written so far leaves `best` at -1 (a record seek to -1): kept.
s32 __cdecl prc_SortDatabase(const char *dir, const char *name, const char *outDir, const char *outName, s32 field)
{
    typedef void *(__cdecl * ProgressOpenFn)(s32, const char *, const char *, s32);
    typedef void(__cdecl * ProgressUpdateFn)(void *, s32, s32, const char *, ...);
    typedef void(__cdecl * ProgressCloseFn)(void *);
    s32 r = prc_AskFiles(&dir, &name, &outDir, &outName, &field);
    if (r != 0)
        return r;
    void *db = dbs_DatabaseOpen(dir, name);
    if (db == 0)
        return 0;
    s32 records = dbs_RecordCount((s32)db);
    s32 fields = dbs_FieldCount((s32)db);
    dbs_sprintf(g_prcOutPath, "%s%s", outDir, outName);
    s32 out = ((SvcFn)FILE_SVC[0])(g_prcOutPath, "wb");
    if (out != 0) {
        void *dlg = ((ProgressOpenFn)g_fettGui->DlgProgressOpen)(0, "Processing Records", "Cancel", 0x63);
        g_prcLast[0] = 0;
        s32 prev = -1;
        for (s32 i = 0; i < records; i++) {
            if (dlg != 0)
                ((ProgressUpdateFn)g_fettGui->DlgProgressUpdate)(dlg, i, records, "Record %d/%d", i, records);
            g_prcBest[0] = 0;
            s32 best = -1;
            for (s32 j = 0; j < records; j++) {
                dbs_RecordSeek(db, j, 0);
                dbs_FieldGet((s32)db, (s32)g_prcField, 0x270F, field);
                s32 c = dbs_strcmpi(g_prcField, g_prcLast);
                if (c > 0 || (c == 0 && j > prev)) {
                    s32 c2 = dbs_strcmpi(g_prcField, g_prcBest);
                    if (c2 < 0 || best < 0) {
                        strcpy(g_prcBest, g_prcField);
                        best = j;
                    }
                }
            }
            dbs_WriteRecord((void *)out, db, best, fields);
            strcpy(g_prcLast, g_prcBest);
            prev = best;
        }
        if (dlg != 0)
            ((ProgressCloseFn)g_fettGui->DlgProgressClose)(dlg);
        ((SvcFn)FILE_SVC[1])(out);
    }
    dbs_DatabaseClose(db);
    return 0;
}
RE_HOOK(0x005059BB, prc_SortDatabase);

// 00505c7e: script native prc_FilterDatabase(dir, name, outDir, outName, field, pattern, mode): copies the records whose
// field compares to `pattern` (asked with "Check Against..." when 0) as mode says into a new file: 0 equal, 1 not
// equal, 2 less, 3 greater (FettApi_strcmpi), 4 same first letter (case folded); any other mode writes the records
// with a nonzero compare result. Progress "Record %d/%d, %d written". Result as in prc_SortDatabase.
s32 __cdecl prc_FilterDatabase(const char *dir, const char *name, const char *outDir, const char *outName, s32 field,
                               const char *pattern, u32 mode)
{
    typedef void *(__cdecl * ProgressOpenFn)(s32, const char *, const char *, s32);
    typedef void(__cdecl * ProgressUpdateFn)(void *, s32, s32, const char *, ...);
    typedef void(__cdecl * ProgressCloseFn)(void *);
    typedef s32(__cdecl * StringDlgFn)(void *parent, const char *title, s32 maxLen, char *buf, char *buf2);
    s32 r = prc_AskFiles(&dir, &name, &outDir, &outName, &field);
    if (r != 0)
        return r;
    if (pattern == 0) {
        r = ((StringDlgFn)((void **)g_fettGui)[0x84 / 4])(0, "^f02Check Against...", 0x7CF, g_prcLast, g_prcPattern);
        if (r != 0)
            return r;
    }
    if (pattern != 0)
        strcpy(g_prcLast, pattern);
    void *db = dbs_DatabaseOpen(dir, name);
    if (db == 0)
        return 0;
    s32 records = dbs_RecordCount((s32)db);
    s32 fields = dbs_FieldCount((s32)db);
    dbs_sprintf(g_prcOutPath, "%s%s", outDir, outName);
    s32 out = ((SvcFn)FILE_SVC[0])(g_prcOutPath, "wb");
    if (out != 0) {
        void *dlg = ((ProgressOpenFn)g_fettGui->DlgProgressOpen)(0, "Processing Records", "Cancel", 0x63);
        s32 written = 0;
        for (s32 i = 0; i < records; i++) {
            if (dlg != 0)
                ((ProgressUpdateFn)g_fettGui->DlgProgressUpdate)(dlg, i, records, "Record %d/%d, %d written", i, records, written);
            dbs_RecordSeek(db, i, 0);
            dbs_FieldGet((s32)db, (s32)g_prcField, 0x270F, field);
            s32 hit = dbs_strcmpi(g_prcField, g_prcLast);
            switch (mode) {
            case 0: hit = hit == 0; break;
            case 1: hit = hit != 0; break;
            case 2: hit = hit < 0; break;
            case 3: hit = hit > 0; break;
            case 4: hit = dbs_Toupper(g_prcField[0]) == dbs_Toupper(g_prcLast[0]); break;
            }
            if (hit != 0) {
                written++;
                dbs_WriteRecord((void *)out, db, i, fields);
            }
        }
        if (dlg != 0)
            ((ProgressCloseFn)g_fettGui->DlgProgressClose)(dlg);
        ((SvcFn)FILE_SVC[1])(out);
    }
    dbs_DatabaseClose(db);
    return 0;
}
RE_HOOK(0x00505C7E, prc_FilterDatabase);
