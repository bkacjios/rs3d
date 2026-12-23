// INSANE "clami" script language, part 2: Libs/insane/source/clami/Symbol.c
// (original path F:\btm\insane\source\clami\Symbol.c)
//
// Two things live in this file:
//  1. The symbol table service "SYMTABLE=insane_clami": a fixed array of tables, each a list of
//     named, typed variables (scalars or arrays). Tables chain to a parent; lookups can recurse.
//     A variable is handed out as a pointer to its data; its header sits 0x3c bytes before.
//  2. The interpreter core (Clami_*): a push-down state machine that executes script text
//     directly, statement by statement. The same machine, run with every statement "skipped",
//     is the compiler: it emits a pre-tokenised copy of the text (see Script_Compile in Code.c
//     and decomp/docs/insane_script.md). The tokenizer half (0x0051927d..0x0051c12c) was put
//     under FILE/stdfile.c by the function map; it is clami code, called here through RE_FUNC.
//
// Types: decomp/src/Libs/insane/source/clami/script.h (mirror of types/73_script.h).

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/clami/script.h"

static const char kSrcFile[] = "F:\\btm\\insane\\source\\clami\\Symbol.c";

// ---- original globals ------------------------------------------------------------------------
RE_VAR(0x006B4940, LecShareHost *, g_symHost);
RE_VAR_DEF(0x006B4940, 0x4, LecShareHost *, g_symHost);
RE_VAR(0x006B4948, void *, g_symHostParam);
RE_VAR_DEF(0x006B4948, 0x4, void *, g_symHostParam);
#define g_symMaxTablesConfig RE_GLOBAL(0x006B493C, s32)      // Symtab_Config tag 1, default 256
#define g_symMaxTables       RE_GLOBAL(0x0063364C, s32)
RE_VAR(0x006B4950, ClamiSymTable *, g_symTables);
RE_VAR_DEF(0x006B4950, 0x4, ClamiSymTable *, g_symTables);
#define g_symTableCount      RE_GLOBAL(0x006B494C, s32)
RE_VAR(0x006B4934, MemoryVtbl *, g_symMemory);
RE_VAR_DEF(0x006B4934, 0x4, MemoryVtbl *, g_symMemory);
RE_VAR(0x006B4938, ClamiFileVtbl *, g_symFile);
RE_VAR_DEF(0x006B4938, 0x4, ClamiFileVtbl *, g_symFile);
RE_VAR(0x006B4944, ClamiDebugOut *, g_symDebugOut);
RE_VAR_DEF(0x006B4944, 0x4, ClamiDebugOut *, g_symDebugOut);
#define g_symTypeSize        RE_ARRAY(0x00633650, u8)        // [16] element size per ClamiVarType
RE_VAR(0x00633600, void *[4], g_symLecModule);  // LECMODULE=insane_clami_symtable
RE_VAR(0x00633610, void *[15], g_symInterface);  // SYMTABLE=insane_clami

// Interface names: LecShare Publish edits the name in place, so use the EXE's strings.
#define kStrSymModule   RE_ARRAY(0x0063371C, char)   // "LECMODULE=insane_clami_symtable"
#define kStrSymTable    RE_ARRAY(0x0063373C, char)   // "SYMTABLE=insane_clami"
#define kStrSymTable2   RE_ARRAY(0x00633754, char)   // copies used by Symtab_Unregister
#define kStrSymModule2  RE_ARRAY(0x0063376C, char)
#define kStrMemory      RE_ARRAY(0x0063378C, char)   // "MEMORY.workspace"
#define kStrFile        RE_ARRAY(0x006337A0, char)   // "FILE.io"
#define kStrVirtherc    RE_ARRAY(0x006337A8, char)   // "VIRTHERC.debug"

// Interpreter globals (set by Clami_Init / Clami_Compile).
RE_VAR(0x006B4958, ClamiFunction *, g_clamiFunctions);
RE_VAR_DEF(0x006B4958, 0x4, ClamiFunction *, g_clamiFunctions);
RE_VAR(0x006B495C, ClamiConstant *, g_clamiConstants);
RE_VAR(0x006B4970, ClamiSymtabVtbl *, g_clamiSymtab);
RE_VAR_DEF(0x006B4970, 0x4, ClamiSymtabVtbl *, g_clamiSymtab);
RE_VAR(0x006B4960, char *, g_clamiCompileOut);
RE_VAR(0x006B4964, s32 *, g_clamiCompilePos);
#define g_clamiStmtState      RE_GLOBAL(0x006B496C, s32)
#define g_clamiError          RE_GLOBAL(0x006B4980, s32)
#define g_clamiOpRightAssoc   RE_ARRAY(0x00633A90, s8)        // [64]
#define g_clamiOpPrecedence   RE_ARRAY(0x00633AD0, s8)        // [64]

// ---- callees ---------------------------------------------------------------------------------
RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (LecList *list));
RE_FUNC(0x00550ABD, void, __cdecl, LecList_Insert, (void *node, void *ref, s32 before));
RE_FUNC(0x00550B29, void, __cdecl, LecList_Remove, (void *node));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, u32 n));
// Code.c
RE_FUNC(0x00510839, void, __cdecl, Script_FreeProcVar, (s32 *procVar));
RE_FUNC(0x0051027D, s32 *, __cdecl, Script_CreateProcCode,
        (s32 symtab, s32 statics, s32 thread, const char *name, s32 nameLen, const char *start, const char *end));
RE_FUNC(0x00510367, s32, __cdecl, Script_CallFunction, (s32 statics, s32 thread, const char *name, s32 nameLen));
// clami tokenizer / evaluator (0x0051927d..0x0051c12c, see FILE/file.h)
RE_FUNC(0x0051927D, s32, __cdecl, Clami_EvalOperator, (ClamiExec *x, s32 lhs, s32 rhs, s32 opIndex, s32 *out));
RE_FUNC(0x00519AEA, s32, __cdecl, Clami_ReportError, (s32 err));
RE_FUNC(0x00519DC8, s32, __cdecl, Clami_EmitJumpPlaceholder, (ClamiExec *x));
RE_FUNC(0x00519EF7, s32, __cdecl, Clami_PatchJump, (ClamiExec *x));
RE_FUNC(0x0051A05B, s32, __cdecl, Clami_SkipFunctionBody, (ClamiExec *x, s32 *bodyStart, s32 *bodyLen));
RE_FUNC(0x0051A398, s32, __cdecl, Clami_ReadKeyword, (ClamiExec *x, s32 peek));
RE_FUNC(0x0051A841, s32, __cdecl, Clami_ReadIdentifier, (ClamiExec *x, s32 *nameOff, s32 *nameLen));
RE_FUNC(0x0051ABFE, s32, __cdecl, Clami_ReadDeclEnd, (ClamiExec *x));
RE_FUNC(0x0051ADF5, s32, __cdecl, Clami_ReadOperand, (ClamiExec *x, s32 *value, s32 *len));
RE_FUNC(0x0051BC84, s32, __cdecl, Clami_ReadOperator, (ClamiExec *x, s32 unary));
RE_FUNC(0x0051C12C, s32, __cdecl, Clami_ReadTerminator, (ClamiExec *x, s32 inCall));

enum { kVarHeader = offsetof(ClamiVariable, data) };   // 0x3c with 4-byte pointers

static inline ClamiVariable *VarHeader(void *var) { return (ClamiVariable *)((u8 *)var - kVarHeader); }
static inline void *VarEndOfList(ClamiSymTable *t) { return &t->vars.last; } // tail sentinel

// Copies at most 40 characters of a counted name for messages.
static void CopyName40(char *dst, const char *name, s32 len)
{
    s32 n = len < 41 ? len : 40;
    strncpy(dst, name, n);
    dst[n] = 0;
}

// ============================================================================================
// Symbol table module
// ============================================================================================

// @ 0x00511800  Symtab_Register
s32 __cdecl Symtab_Register(LecShareHost *host, void *param)
{
    g_symHost = host;
    g_symHostParam = param;
    host->Publish(kStrSymModule, g_symLecModule);
    g_symHost->Publish(kStrSymTable, g_symInterface);
    g_symMaxTablesConfig = 0x100;
    return 0;
}

// @ 0x0051184b  Symtab_Config
// Tag list: (1, maxTables) ... 0. Returns -1 on an unknown tag.
s32 __cdecl Symtab_Config(s32 tag, ...)
{
    va_list ap;
    va_start(ap, tag);
    while (tag != 0) {
        if (tag != 1) {
            va_end(ap);
            return -1;
        }
        g_symMaxTablesConfig = va_arg(ap, s32);
        tag = va_arg(ap, s32);
    }
    va_end(ap);
    return 0;
}

// @ 0x005118a8  Symtab_Unregister
void __cdecl Symtab_Unregister(void)
{
    g_symHost->Unpublish(kStrSymTable2);
    g_symHost->Unpublish(kStrSymModule2);
}

s32 __cdecl Symtab_Init(s32 maxTables);
void __cdecl Symtab_Term(void);

// @ 0x005118ce  Symtab_Startup
s32 __cdecl Symtab_Startup(void)
{
    g_symMemory = (MemoryVtbl *)g_symHost->Acquire(kStrMemory, (const char *)g_symHostParam);
    g_symFile = (ClamiFileVtbl *)g_symHost->Acquire(kStrFile, (const char *)g_symHostParam);
    g_symDebugOut = (ClamiDebugOut *)g_symHost->Acquire(kStrVirtherc, (const char *)g_symHostParam);
    if (g_symMemory == 0) {
        g_symHost->Error("SymTable Module: Cannot allocate memory services.");
        return -1;
    }
    if (g_symFile == 0) {
        g_symHost->Error("SymTable Module: Cannot allocate file services.");
        return -1;
    }
    return Symtab_Init(g_symMaxTablesConfig);
}

// @ 0x00511974  Symtab_Shutdown
void __cdecl Symtab_Shutdown(void)
{
    g_symHost->Release(g_symMemory);
    g_symHost->Release(g_symFile);
    if (g_symDebugOut != 0)
        g_symHost->Release(g_symDebugOut);
    Symtab_Term();
}

s32 __cdecl Symtab_CreateTable(s32 parent);
void __cdecl Symtab_DestroyTable(s32 table);

// @ 0x005119be  Symtab_Init
// Note: g_symMaxTables (the live count, default 100) is set from the argument, which is the
// configured 256 unless Symtab_Config changed it. Table 0 is created as the global table.
s32 __cdecl Symtab_Init(s32 maxTables)
{
    g_symMaxTables = maxTables;
    g_symTables = (ClamiSymTable *)g_symMemory->Alloc(maxTables * sizeof(ClamiSymTable), kSrcFile, 0x104);
    if (g_symTables == 0)
        return -1;
    for (s32 i = 0; i < g_symMaxTables; i++)
        g_symTables[i].inUse = 0;
    g_symTableCount = 0;
    Symtab_CreateTable(0);
    return 0;
}

// @ 0x00511a56  Symtab_Term
void __cdecl Symtab_Term(void)
{
    for (s32 i = 0; i < g_symMaxTables; i++)
        Symtab_DestroyTable(i);
    if (g_symTables != 0)
        g_symMemory->Free(g_symTables, kSrcFile, 0x120);
    g_symTables = 0;
}

// @ 0x00511ab8  Symtab_Reset   (SYMTABLE+0x00)
void __cdecl Symtab_Reset(void)
{
    Symtab_Term();
    Symtab_Init(g_symMaxTables);
}

// Big-endian helpers over the FILE.io service.
static void PutBE(void *f, u32 v, int bytes)
{
    for (int s = (bytes - 1) * 8; s >= 0; s -= 8)
        g_symFile->Putc(f, (v >> s) & 0xff);
}
static u32 GetBE32(void *f)
{
    u32 a = g_symFile->Getc(f), b = g_symFile->Getc(f), c = g_symFile->Getc(f), d = g_symFile->Getc(f);
    return a << 24 | b << 16 | c << 8 | d;
}

// The file holds the records as they are in memory with 4-byte pointers; the list pointers in them mean nothing there and
// are written as 0 where pointers have 8 bytes.
enum { kFileVarHeader = 0x3c, kFileNode = 8, kFileList = 0x10 };

static inline void WriteTable(void *f, ClamiSymTable *t)
{
    if (sizeof(void *) == 4) {
        g_symFile->Write(f, t, sizeof(ClamiSymTable));
        return;
    }
    static const u8 list[kFileList];
    g_symFile->Write(f, t, offsetof(ClamiSymTable, vars));
    g_symFile->Write(f, list, sizeof list);
}

static inline void ReadTable(void *f, ClamiSymTable *t)
{
    if (sizeof(void *) == 4) {
        g_symFile->Read(f, t, sizeof(ClamiSymTable));
        return;
    }
    u8 list[kFileList];
    g_symFile->Read(f, t, offsetof(ClamiSymTable, vars));
    g_symFile->Read(f, list, sizeof list);
}

static inline void WriteVariable(void *f, ClamiVariable *v, u32 size)
{
    if (sizeof(void *) == 4) {
        g_symFile->Write(f, v, size);
        return;
    }
    static const u8 node[kFileNode];
    g_symFile->Write(f, node, sizeof node);
    g_symFile->Write(f, v->name, size - kFileNode);
}

static inline void ReadVariable(void *f, ClamiVariable *v, u32 size)
{
    if (sizeof(void *) == 4) {
        g_symFile->Read(f, v, size);
        return;
    }
    u8 node[kFileNode];
    g_symFile->Read(f, node, sizeof node);
    g_symFile->Read(f, v->name, size - kFileNode);
}

// @ 0x00511ad0  Symtab_Save   (SYMTABLE+0x0c)
// "SYMS" chunk {"SYHD" len 8: u32 version 0x1001, u32 table count}, then per used table an
// "SLST" chunk {"SLHD" len 0x20: u32 index, raw ClamiSymTable (24 bytes), u32 variable count},
// then per variable a 4-byte tag (string at 0x633884), u32 size, raw ClamiVariable record
// (header + data). All integers big-endian; chunk lengths patched after writing.
// Quirk: raw records include the list node pointers; Symtab_Load relinks them.
s32 __cdecl Symtab_Save(void *f)
{
    s32 start = g_symFile->Tell(f);
    if (g_symFile->Write(f, "SYMSxxxxSYHD", 0xc) == 0)
        return -0x6c;
    PutBE(f, 8, 4);
    s32 used = 0;
    for (s32 i = 0; i < g_symMaxTables; i++)
        if (g_symTables[i].inUse != 0)
            used++;
    PutBE(f, 0x1001, 4);
    PutBE(f, used, 4);
    for (s32 i = 0; i < g_symMaxTables; i++) {
        ClamiSymTable *t = &g_symTables[i];
        if (t->inUse == 0)
            continue;
        s32 nvars = 0;
        for (LecNode *n = t->vars.first; n != VarEndOfList(t); n = n->succ)
            nvars++;
        s32 chunk = g_symFile->Tell(f);
        g_symFile->Write(f, "SLSTxxxxSLHD", 0xc);
        PutBE(f, 0x20, 4);
        PutBE(f, i, 4);
        WriteTable(f, t);
        PutBE(f, nvars, 4);
        if (nvars != 0) {
            for (LecNode *n = t->vars.first; n != VarEndOfList(t); n = n->succ) {
                ClamiVariable *v = (ClamiVariable *)n;
                u32 size = v->count * g_symTypeSize[v->type] + kFileVarHeader;
                g_symFile->Write(f, (const void *)RE_ADDR(0x00633884), 4);   // record tag string in the EXE
                PutBE(f, size, 4);
                WriteVariable(f, v, size);
            }
        }
        s32 here = g_symFile->Tell(f);
        g_symFile->Seek(f, chunk + 4, 0);
        PutBE(f, here - chunk - 8, 4);
        g_symFile->Seek(f, here, 0);
    }
    s32 here = g_symFile->Tell(f);
    g_symFile->Seek(f, start + 4, 0);
    PutBE(f, here - start - 8, 4);
    g_symFile->Seek(f, here, 0);
    return 0;
}

// @ 0x00512120  Symtab_Load   (SYMTABLE+0x10)
s32 __cdecl Symtab_Load(void *f)
{
    u8 tag[16];
    for (s32 i = 0; i < g_symMaxTables; i++)
        Symtab_DestroyTable(i);
    if (g_symFile->Read(f, tag, 0x10) == 0)
        return -0x6b;
    u32 version = GetBE32(f);
    s32 tables = GetBE32(f);
    if (((u32)tag[0] << 24 | tag[1] << 16 | tag[2] << 8 | tag[3]) != 0x53594d53 /* "SYMS" */ || version != 0x1001)
        return -0x66;
    g_symTableCount = 0;
    for (s32 t = 0; t < tables; t++) {
        g_symFile->Read(f, tag, 0x10);
        s32 index = GetBE32(f);
        ReadTable(f, &g_symTables[index]);
        s32 nvars = GetBE32(f);
        LecList_Init(&g_symTables[index].vars);
        for (s32 v = 0; v < nvars; v++) {
            g_symFile->Read(f, tag, 4);
            u32 size = GetBE32(f);
            void *rec = g_symMemory->Alloc(size - kFileVarHeader + kVarHeader, kSrcFile, 0x1e9);
            if (rec == 0)
                return -1;
            g_symTableCount++;   // quirk: counts variables, not tables
            ReadVariable(f, rec, size);
            LecList_Insert(rec, &g_symTables[index].vars.last, 1);
        }
    }
    return 0;
}

// @ 0x00512494  Symtab_CreateTable   (SYMTABLE+0x04)
s32 __cdecl Symtab_CreateTable(s32 parent)
{
    s32 i;
    for (i = 0; i < g_symMaxTables && g_symTables[i].inUse != 0; i++) {
    }
    if (i < g_symMaxTables) {
        g_symTables[i].inUse = 1;
        g_symTableCount++;
        LecList_Init(&g_symTables[i].vars);
        g_symTables[i].parent = parent;
    } else {
        g_symHost->Error("Cannot allocate symbol table.");
        i = 0;
    }
    return i;
}

void __cdecl Symtab_Free(void *var);

// @ 0x0051253f  Symtab_DestroyTable   (SYMTABLE+0x08)
void __cdecl Symtab_DestroyTable(s32 table)
{
    ClamiSymTable *t = &g_symTables[table];
    if (t->inUse == 0)
        return;
    while (t->vars.first != VarEndOfList(t))
        Symtab_Free(((ClamiVariable *)t->vars.first)->data);
    t->inUse = 0;
    g_symTableCount--;
}

void *__cdecl variable_alloc(s32 table, const char *name, s32 type, s32 count, s32 nameLen);
void *__cdecl variable_fetch(s32 table, const char *name, s32 *type, s32 *count, s32 nameLen, s32 recurse);

// @ 0x005125c1  Symtab_Alloc   (SYMTABLE+0x14)
void *__cdecl Symtab_Alloc(s32 table, const char *name, s32 type, s32 count)
{
    return variable_alloc(table, name, type, count, (s32)strlen(name));
}

// @ 0x005125eb  variable_alloc   (SYMTABLE+0x18)
// Only the given table is searched. An existing variable of the same type and count is
// returned as is (declarations re-run every time a script passes them).
void *__cdecl variable_alloc(s32 table, const char *name, s32 type, s32 count, s32 nameLen)
{
    char msg[44];
    ClamiSymTable *t = &g_symTables[table];
    void *var = variable_fetch(table, name, 0, 0, nameLen, 0);
    if (var != 0) {
        CopyName40(msg, name, nameLen);
        ClamiVariable *v = VarHeader(var);
        if (v->type != type || v->count != count) {
            g_symHost->Error("variable_alloc() - %s already exists", msg);
            var = 0;
        }
        return var;
    }
    if (type < 0 || type > 15) {
        CopyName40(msg, name, nameLen);
        g_symHost->Error("variable_alloc() - Illegal type %d for %s", type, msg);
        return 0;
    }
    s32 size = count * g_symTypeSize[type];
    ClamiVariable *v = (ClamiVariable *)g_symMemory->Alloc(size + kVarHeader + 4, kSrcFile, 0x263);
    if (v == 0) {
        CopyName40(msg, name, nameLen);
        g_symHost->Error("variable_alloc() - Cannot allocate memory for %s", msg);
        return 0;
    }
    memset(v, 0, size + kVarHeader);
    LecList_Insert(v, &t->vars, 0);            // insert at the head
    s32 n = nameLen < 41 ? nameLen : 40;
    strncpy(v->name, name, n);
    v->name[n] = 0;                          // quirk: a 40-char name writes its NUL into type...
    v->type = type;                          // ...which is then overwritten here
    v->byteSize = size;
    v->count = count;
    *(u32 *)(v->data + size) = CLAMI_VAR_GUARD;
    return v->data;
}

// @ 0x005128c2  Symtab_Free   (SYMTABLE+0x1c)
void __cdecl Symtab_Free(void *var)
{
    ClamiVariable *v = VarHeader(var);
    if (var == 0)
        return;
    if (v->type == CLAMI_PROC)
        Script_FreeProcVar((s32 *)var);
    LecList_Remove(v);
    if (v != 0)
        g_symMemory->Free(v, kSrcFile, 0x296);
}

// @ 0x00512923  Symtab_Find   (SYMTABLE+0x20)
void *__cdecl Symtab_Find(s32 table, const char *name, s32 *type, s32 *count)
{
    return variable_fetch(table, name, type, count, (s32)strlen(name), 1);
}

// @ 0x0051294d  Symtab_FindN   (SYMTABLE+0x24)
void *__cdecl Symtab_FindN(s32 table, const char *name, s32 *type, s32 *count, s32 nameLen)
{
    return variable_fetch(table, name, type, count, nameLen, 1);
}

// @ 0x00512970  variable_fetch
// Linear search; a hit is moved to the head of its list (most recently used first). With
// recurse, misses continue in the parent table (table 0 has no parent).
void *__cdecl variable_fetch(s32 table, const char *name, s32 *type, s32 *count, s32 nameLen, s32 recurse)
{
    ClamiSymTable *t = &g_symTables[table];
    LecNode *n;
    for (n = t->vars.first;; n = n->succ) {
        if (n == VarEndOfList(t)) {
            if (table == 0 || recurse == 0)
                return 0;
            return variable_fetch(t->parent, name, type, count, nameLen, recurse);
        }
        ClamiVariable *v = (ClamiVariable *)n;
        if (strncmp(name, v->name, nameLen) == 0 && v->name[nameLen] == 0)
            break;
    }
    ClamiVariable *v = (ClamiVariable *)n;
    LecList_Remove(v);
    LecList_Insert(v, &t->vars, 0);
    if (type != 0)
        *type = v->type;
    if (count != 0)
        *count = v->count;
    if (*(u32 *)(v->data + v->byteSize) != CLAMI_VAR_GUARD)
        g_symHost->Error("variable_fetch() - Variable %s has been overwritten", v->name);
    return v->data;
}

// @ 0x00512a8a  variable_getval   (SYMTABLE+0x28)
s32 __cdecl variable_getval(void *var, s32 index)
{
    ClamiVariable *v = VarHeader(var);
    s32 value;
    if (index < 0 || index >= v->count) {
        g_symHost->Error("variable_getval() - Variable bounds %d exceeded for %s", index, v->name);
        return 0;
    }
    switch (v->type) {
    case CLAMI_CHAR:   value = ((s8 *)var)[index]; break;
    case CLAMI_UCHAR:  value = ((u8 *)var)[index]; break;
    case CLAMI_SHORT:  value = ((s16 *)var)[index]; break;
    case CLAMI_USHORT: value = ((u16 *)var)[index]; break;
    case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 13:
        value = ((s32 *)var)[index];
        break;
    default:
#ifdef RE_FIXES
        value = 0;   // the original returns an uninitialised register for <proc>/<data>/bad types
#endif
        break;
    }
    return value;
}

// @ 0x00512bbf  variable_setval   (SYMTABLE+0x2c)
// Quirk: the bounds message prints the count instead of the index.
s32 __cdecl variable_setval(void *var, s32 index, s32 value)
{
    ClamiVariable *v = VarHeader(var);
    if (index < 0 || index >= v->count) {
        g_symHost->Error("variable_setval() - Variable bounds %d exceeded for %s", v->count, v->name);
        return -1;
    }
    switch (v->type) {
    case CLAMI_CHAR: case CLAMI_UCHAR:   ((u8 *)var)[index] = (u8)value; break;
    case CLAMI_SHORT: case CLAMI_USHORT: ((u16 *)var)[index] = (u16)value; break;
    case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 13:
        ((s32 *)var)[index] = value;
        break;
    default:
        break;   // <proc>, <data>: not writable through setval
    }
    return 0;
}

// @ 0x00512cf2  variable_rename   (SYMTABLE+0x30)
s32 __cdecl variable_rename(s32 table, const char *name, void *var)
{
    s32 len = (s32)strlen(name);
    if (Symtab_Find(table, name, 0, 0) != 0) {
        g_symHost->Error("variable_rename() - %s already exists", name);
        return -1;
    }
    ClamiVariable *v = VarHeader(var);
    strncpy(v->name, name, len < 41 ? len : 40);
    if (len > 40)
        len = 40;
    v->name[len] = 0;
    return 0;
}

// @ 0x00512d93  Symtab_Resize   (SYMTABLE+0x34)
// Allocates "$TMP_RESIZE" with the new count, copies min(old, new) bytes, frees the old
// variable and renames the new one. *var is updated.
s32 __cdecl Symtab_Resize(s32 table, s32 count, void **var)
{
    char name[40];
    ClamiVariable *old = VarHeader(*var);
    void *nv = Symtab_Alloc(table, "$TMP_RESIZE", old->type, count);
    if (nv == 0)
        return -0x65;
    ClamiVariable *n = VarHeader(nv);
    Mem_Copy(nv, *var, old->byteSize < n->byteSize ? old->byteSize : n->byteSize);
    strcpy(name, old->name);
    Symtab_Free(*var);
    variable_rename(table, name, nv);
    *var = nv;
    return 0;
}

// @ 0x00512e58  Symtab_Dump   (SYMTABLE+0x38)
// Prints "<title> (<table>/<used> Max <max>)" once if the table has variables; the variable
// listing itself is compiled out in the shipping build.
void __cdecl Symtab_Dump(const char *title, s32 table)
{
    ClamiSymTable *t = &g_symTables[table];
    bool first = true;
    if (g_symDebugOut == 0 || t->inUse == 0)
        return;
    for (LecNode *n = t->vars.first; n != VarEndOfList(t); n = n->succ) {
        if (first) {
            first = false;
            g_symDebugOut->Print("%s (%d/%d Max %d)", title, table, g_symTableCount, g_symMaxTables);
            g_symDebugOut->Print((const char *)RE_ADDR(0x00633A8C));   // "\n"
        }
    }
}

RE_HOOK(0x00511800, Symtab_Register);
RE_HOOK(0x005118A8, Symtab_Unregister);
RE_HOOK(0x005118CE, Symtab_Startup);
RE_HOOK(0x00511974, Symtab_Shutdown);
RE_HOOK(0x005119BE, Symtab_Init);
RE_HOOK(0x00511A56, Symtab_Term);
RE_HOOK(0x00511AB8, Symtab_Reset);
RE_HOOK(0x00512494, Symtab_CreateTable);
RE_HOOK(0x0051253F, Symtab_DestroyTable);
RE_HOOK(0x005125C1, Symtab_Alloc);
RE_HOOK(0x005125EB, variable_alloc);
RE_HOOK(0x005128C2, Symtab_Free);
RE_HOOK(0x00512923, Symtab_Find);
RE_HOOK(0x0051294D, Symtab_FindN);
RE_HOOK(0x00512970, variable_fetch);
RE_HOOK(0x00512A8A, variable_getval);
RE_HOOK(0x00512BBF, variable_setval);
RE_HOOK(0x00512CF2, variable_rename);
RE_HOOK(0x00512D93, Symtab_Resize);
RE_HOOK(0x0051184B, Symtab_Config);
RE_HOOK(0x00511AD0, Symtab_Save);
RE_HOOK(0x00512120, Symtab_Load);
RE_HOOK(0x00512E58, Symtab_Dump);

// ============================================================================================
// Interpreter core
// ============================================================================================
//
// A thread's ClamiExec holds a stack of ClamiNest entries (the "nesting stack", 50 deep). The
// top entry's state says what the thread is doing; Clami_Execute dispatches on it. Reading a
// token is itself a state (9..15): it stores the token in exec->token and pops, and the state
// below consumes it on the next turn. Each nesting level also owns a ClamiExprFrame for the
// operator-precedence expression evaluator. nest.skip != 0 means "parse but do not execute";
// it is how false branches, loop exits and the whole compile pass are run.

static inline ClamiNest *Top(ClamiExec *x) { return &x->nest[x->depth]; }
static inline ClamiExprFrame *Frame(ClamiExec *x) { return &x->frame[x->depth]; }

// Push a state; the new entry inherits "skipping" from the current top. Like the original,
// depth is incremented before the overflow check.
static s32 Push(ClamiExec *x, s32 state)
{
    s32 skip = Top(x)->skip;
    x->depth++;
    if (x->depth > 49)
        return CLAMI_ERR_NESTING;
    Top(x)->state = state;
    Top(x)->skip = skip != 0;
    return 0;
}
static inline void Pop(ClamiExec *x) { x->depth--; }
static inline s32 PcOffset(ClamiExec *x) { return (s32)(x->pc - x->base); }

// @ 0x00512f00  Clami_NativeSleep
// Built-in "sleep()": the thread stops for this Script_RunThreads call.
s32 __cdecl Clami_NativeSleep(ClamiNativeCtx *ctx)
{
    ctx->yield = 1;
    return 0;
}

// @ 0x00512f20  Clami_Init
s32 __cdecl Clami_Init(ClamiFunction *functions, s32 functionCount, ClamiConstant *constants,
                       s32 constantCount, ClamiSymtabVtbl *symtab)
{
    g_clamiSymtab = symtab;
    g_clamiFunctions = functions;
    g_clamiFunctionCount = functionCount;
    g_clamiConstants = constants;
    g_clamiConstantCount = constantCount;
    return 0;
}

// @ 0x00512f52  Clami_Term
void __cdecl Clami_Term(void)
{
}

s32 __cdecl Clami_Execute(ClamiExec *x, s32 step);

// @ 0x00512f57  Clami_Compile
// Runs the interpreter with the top entry marked "skip" and the token writers enabled: every
// token read is appended to out as a compact escape sequence (see insane_script.md).
s32 __cdecl Clami_Compile(ClamiExec *x, s32 step, char *out, s32 *outPos, s32 outMax)
{
    g_clamiCompileOut = out;
    g_clamiCompilePos = outPos;
    g_clamiCompileMax = outMax;
    g_clamiCompiling = 1;
    Top(x)->skip = (Top(x)->skip & 1) | 2;
    s32 r = Clami_Execute(x, step);
    g_clamiCompiling = 0;
    return r;
}

s32 __cdecl Clami_BeginStatement(ClamiExec *x, s32 token);
s32 __cdecl Clami_StepControl(ClamiExec *x, s32 token, const char *name, s32 nameLen);
s32 __cdecl Clami_BeginDeclaration(ClamiExec *x, s32 token);
s32 __cdecl Clami_StepDeclaration(ClamiExec *x, s32 token, const char *text, s32 len);
s32 __cdecl Clami_StepParameters(ClamiExec *x, s32 token, const char *name, s32 nameLen);
s32 __cdecl Clami_StepExpression(ClamiExec *x);

static inline bool InControlRange(s32 st) { return (st > 0x10 && st < 0x29) || (st > 0x90 && st < 0xa9); }

// @ 0x00512fd0  Clami_Execute
// Returns 0 when a step finished (expression evaluated, or step mode) or the thread yielded,
// -1 when the thread is done, or an error code (already reported by Clami_ReportError).
s32 __cdecl Clami_Execute(ClamiExec *x, s32 step)
{
    for (;;) {
        ClamiNest *top = Top(x);
        switch (top->state) {
        case CLAMI_ST_TOP:
            if (x->pc >= x->end)
                return CLAMI_DONE;
            {
                s32 r = Push(x, CLAMI_ST_STATEMENT);
                if (r != 0)
                    return r;
            }
            break;

        default:
            while (InControlRange(Top(x)->state)) {
                g_clamiError = Clami_StepControl(x, x->token, x->base + x->tokValue, x->tokLen);
                if (g_clamiError != 0)
                    return Clami_ReportError(g_clamiError);
            }
            while (Top(x)->state > 0x31 && Top(x)->state < 0x42) {
                g_clamiError = Clami_StepDeclaration(x, x->token, x->base + x->tokValue, x->tokLen);
                if (g_clamiError != 0)
                    return Clami_ReportError(g_clamiError);
            }
            while (Top(x)->state > 0 && Top(x)->state < 5) {
                g_clamiError = Clami_StepParameters(x, x->token, x->base + x->tokValue, x->tokLen);
                if (g_clamiError != 0)
                    return Clami_ReportError(g_clamiError);
            }
            break;

        case CLAMI_ST_STATEMENT:
        case CLAMI_ST_CONSUME:
            g_clamiStmtState = top->state;
            Pop(x);
            x->token = (s16)Clami_ReadKeyword(x, 0);
            if (x->token < 0) {
                if (Top(x)->state == CLAMI_ST_TOP)
                    return CLAMI_DONE;          // end of text at statement level
                return Clami_ReportError(x->token);
            }
            if (g_clamiStmtState != CLAMI_ST_CONSUME && x->token != 0x22 /* skipped $j block */) {
                if (x->token == 0x1f) {         // not a keyword: expression statement
                    s32 r = Push(x, CLAMI_ST_EXPR);
                    if (r != 0)
                        return r;
                } else {
                    g_clamiError = Clami_BeginStatement(x, x->token);
                    if (g_clamiError != 0)
                        return Clami_ReportError(g_clamiError);
                    g_clamiError = Clami_BeginDeclaration(x, x->token);
                    if (g_clamiError != 0)
                        return Clami_ReportError(g_clamiError);
                }
            }
            break;

        case CLAMI_ST_PEEK:
            x->token = (s16)Clami_ReadKeyword(x, 1);
            Pop(x);
            if (x->token < 0) {
                if (x->token == CLAMI_ERR_EOF) {
                    // end of text after an if: drop the pending else-peeks
                    while (Top(x)->state == CLAMI_ST_IF_PEEK || Top(x)->state == (CLAMI_ST_IF_PEEK | CLAMI_ST_SKIPPED))
                        Pop(x);
                    if (Top(x)->state == CLAMI_ST_TOP)
                        return CLAMI_DONE;
                }
                return Clami_ReportError(x->token);
            }
            break;

        case CLAMI_ST_EXPR:
        case 0x46: case 0x47: case 0x48: case 0x49: case 0x4a:
        case 0x4b: case 0x4c: case 0x4d: case 0x4e:
            x->token = (s16)Clami_StepExpression(x);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            return 0;                           // one expression step per call

        case CLAMI_ST_READ_OPERAND:
            x->token = (s16)Clami_ReadOperand(x, &x->tokValue, &x->tokLen);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            Pop(x);
            break;
        case CLAMI_ST_READ_OPERATOR:
            x->token = (s16)Clami_ReadOperator(x, 0);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            Pop(x);
            break;
        case CLAMI_ST_READ_UNARY_OP:
            x->token = (s16)Clami_ReadOperator(x, 1);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            Pop(x);
            break;
        case CLAMI_ST_READ_IDENT:
            x->token = (s16)Clami_ReadIdentifier(x, &x->tokValue, &x->tokLen);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            Pop(x);
            break;
        case CLAMI_ST_READ_DECLEND:
            x->token = (s16)Clami_ReadDeclEnd(x);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            Pop(x);
            break;
        case CLAMI_ST_READ_TERM:
            x->token = (s16)Clami_ReadTerminator(x, top->jumpPatch);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            Pop(x);
            break;
        case CLAMI_ST_SKIP_BODY:
            x->token = (s16)Clami_SkipFunctionBody(x, &x->tokValue, &x->tokLen);
            if (x->token < 0)
                return Clami_ReportError(x->token);
            Pop(x);
            break;
        }
        if (step != 0)
            return 0;
    }
}

// Push `first` then `second` (both inheriting skip); used by every compound statement.
static s32 Push2(ClamiExec *x, s32 first, s32 second)
{
    s32 r = Push(x, first);
    if (r != 0)
        return r;
    return Push(x, second);
}

// @ 0x0051380b  Clami_BeginStatement
// Keyword tokens: 0 for, 1 if, 2 while, 3 break, 4 continue, 5 do, 6 else, 7 goto, 8 return,
// 0x1c '{', 0x1d '}'. for/if/while already consumed their '(' (Clami_ReadKeyword).
s32 __cdecl Clami_BeginStatement(ClamiExec *x, s32 token)
{
    switch (token) {
    case 0:  // for ( init ; cond ; incr ) body
        return Push2(x, CLAMI_ST_FOR_INIT, CLAMI_ST_EXPR);
    case 1:  // if ( cond ) then [else ...]
        return Push2(x, CLAMI_ST_IF, CLAMI_ST_EXPR);
    case 2: {  // while ( cond ) body
        s32 r = Push(x, CLAMI_ST_WHILE);
        if (r != 0)
            return r;
        Top(x)->pos1 = PcOffset(x);                 // re-evaluate the condition from here
        return Push(x, CLAMI_ST_EXPR);
    }
    case 3: case 4: case 7: case 0x1e:  // break, continue, goto
        Insane_ErrorPrintf("Sorry, not implemented yet");
        return CLAMI_ERR_SYNTAX;
    case 5: {  // do body while ( cond );
        s32 r = Push(x, CLAMI_ST_DO);
        if (r != 0)
            return r;
        Top(x)->pos1 = PcOffset(x);
        return Push(x, CLAMI_ST_STATEMENT);
    }
    case 6:
        return CLAMI_ERR_UNEXPECTED_ELSE;
    case 8:  // return expr ;
        return Push2(x, CLAMI_ST_RETURN, CLAMI_ST_EXPR);
    case 0x1c:  // {
        return Push2(x, CLAMI_ST_BLOCK, CLAMI_ST_STATEMENT);
    case 0x1d:  // }
        if (Top(x)->state != CLAMI_ST_BLOCK)
            return CLAMI_ERR_UNEXPECTED_RBRACE;
        Pop(x);
        return 0;
    default:
        return 0;
    }
}

// skip flag helpers: bit1 = disabled at this level, bit0 = inherited
static inline void Disable(ClamiNest *n) { n->skip = (n->skip & 1) | 2; }
static inline void Enable(ClamiNest *n) { n->skip &= 1; }

// @ 0x00513f69  Clami_StepControl
// token is exec->token: the terminator returned by the expression just evaluated (1 ')',
// 2 ',', 3 ';'), or the keyword peeked/consumed. The condition value is exec->result.
// Every skippable body is bracketed by a $j placeholder (EmitJumpPlaceholder) and its patch
// (PatchJump) so that compiled code can jump over it instead of parsing it.
s32 __cdecl Clami_StepControl(ClamiExec *x, s32 token, const char *name, s32 nameLen)
{
    (void)name; (void)nameLen;
    ClamiNest *n = Top(x);
    switch (n->state) {
    case CLAMI_ST_IF:
        if (token != 1)
            return CLAMI_ERR_RPAREN_EXPECTED;
        if (x->result == 0) {
            n->state = CLAMI_ST_IF_THEN | CLAMI_ST_SKIPPED;
            Disable(n);
        } else {
            n->state = CLAMI_ST_IF_THEN;
            Enable(n);
        }
        Clami_EmitJumpPlaceholder(x);
        return Push(x, CLAMI_ST_STATEMENT);
    case CLAMI_ST_IF_THEN:
    case CLAMI_ST_IF_THEN | CLAMI_ST_SKIPPED:
        Clami_PatchJump(x);
        n->state++;
        return Push(x, CLAMI_ST_PEEK);
    case CLAMI_ST_IF_PEEK:
    case CLAMI_ST_IF_PEEK | CLAMI_ST_SKIPPED:
        if (token == 6) {               // else
            n->state++;
            return Push(x, CLAMI_ST_CONSUME);
        }
        Pop(x);
        return 0;
    case CLAMI_ST_IF_ELSE:
    case CLAMI_ST_IF_ELSE | CLAMI_ST_SKIPPED:
        if (n->state == CLAMI_ST_IF_ELSE)
            Disable(n);                 // then-branch ran: skip the else branch
        else
            Enable(n);
        n->state++;
        Clami_EmitJumpPlaceholder(x);
        return Push(x, CLAMI_ST_STATEMENT);
    case CLAMI_ST_IF_END:
    case CLAMI_ST_IF_END | CLAMI_ST_SKIPPED:
        Clami_PatchJump(x);
        Pop(x);
        return 0;

    case CLAMI_ST_WHILE:
        if (token != 1)
            return CLAMI_ERR_RPAREN_EXPECTED;
        if (x->result == 0) {
            n->state = CLAMI_ST_WHILE_BODY | CLAMI_ST_SKIPPED;
            Disable(n);
        } else {
            n->state = CLAMI_ST_WHILE_BODY;
            Enable(n);
        }
        Clami_EmitJumpPlaceholder(x);
        return Push(x, CLAMI_ST_STATEMENT);
    case CLAMI_ST_WHILE_BODY:
        Clami_PatchJump(x);
        if (n->skip != 0) {
            Pop(x);
            return 0;
        }
        x->pc = x->base + n->pos1;     // back to the condition
        n->state = CLAMI_ST_WHILE;
        return Push(x, CLAMI_ST_EXPR);

    case CLAMI_ST_FOR_INIT:
        if (token != 2) {               // ',' evaluates another init expression
            if (token != 3)
                return CLAMI_ERR_SEMICOLON_EXPECTED;
            n->state++;
            n->pos1 = PcOffset(x);      // condition start
        }
        return Push(x, CLAMI_ST_EXPR);
    case CLAMI_ST_FOR_COND:
        if (token != 2) {
            if (token != 3)
                return CLAMI_ERR_SEMICOLON_EXPECTED;
            n->state = x->result == 0 ? (CLAMI_ST_FOR_INCR | CLAMI_ST_SKIPPED) : CLAMI_ST_FOR_INCR;
            n->pos2 = PcOffset(x);      // increment start
            Disable(n);                 // the increment is only parsed here
        }
        Clami_EmitJumpPlaceholder(x);
        return Push(x, CLAMI_ST_EXPR);
    case CLAMI_ST_FOR_INCR:
        Enable(n);
        // fall through
    case CLAMI_ST_FOR_INCR | CLAMI_ST_SKIPPED:
        Clami_PatchJump(x);
        if (token != 2) {
            if (token != 1)
                return CLAMI_ERR_RPAREN_EXPECTED;
            n->state++;
        }
        Clami_EmitJumpPlaceholder(x);
        return Push(x, CLAMI_ST_STATEMENT);
    case CLAMI_ST_FOR_BODY:
        Clami_PatchJump(x);
        if (n->skip != 0) {
            Pop(x);
            return 0;
        }
        n->state++;
        x->pc = x->base + n->pos2;     // run the increment
        return Push(x, CLAMI_ST_EXPR);
    case CLAMI_ST_FOR_NEXT:
        n->state = CLAMI_ST_FOR_COND;
        x->pc = x->base + n->pos1;     // then the condition again
        return Push(x, CLAMI_ST_EXPR);

    case CLAMI_ST_DO:
        n->state++;
        return Push(x, CLAMI_ST_CONSUME);
    case CLAMI_ST_DO_WHILE:
        if (token != 2)
            return CLAMI_ERR_MISSING_WHILE;
        n->state++;
        return Push(x, CLAMI_ST_EXPR);
    case CLAMI_ST_DO_COND:
        if (token != 1)
            return CLAMI_ERR_RPAREN_EXPECTED;
        if (x->result == 0 || n->skip != 0) {
            n->state++;
            s32 r = Push(x, CLAMI_ST_READ_TERM);
            if (r != 0)
                return r;
            Top(x)->jumpPatch = 0;
            return 0;
        }
        n->state = CLAMI_ST_DO;
        x->pc = x->base + n->pos1;
        return Push(x, CLAMI_ST_STATEMENT);
    case CLAMI_ST_DO_END:
        if (token != 3)
            return CLAMI_ERR_SEMICOLON_EXPECTED;
        Pop(x);
        return 0;

    case CLAMI_ST_RETURN:
        Pop(x);
        if (Top(x)->skip == 0)
            return CLAMI_DONE;          // value is in exec->result
        return 0;
    case CLAMI_ST_BLOCK:
        return Push(x, CLAMI_ST_STATEMENT);

    case CLAMI_ST_WHILE_BODY | CLAMI_ST_SKIPPED:
    case CLAMI_ST_FOR_BODY | CLAMI_ST_SKIPPED:
        Clami_PatchJump(x);
        Pop(x);
        return 0;
    }
    return 0;
}

// @ 0x0051507e  Clami_BeginDeclaration
// static (9) / public (10) set the storage and consume the following type keyword; a type
// keyword (13..26: char uchar short ushort long ulong int uint #define string pchar pshort
// plong pint) starts a local declaration.
s32 __cdecl Clami_BeginDeclaration(ClamiExec *x, s32 token)
{
    s32 r;
    switch (token) {
    case 9:
    case 10:
        if ((r = Push(x, CLAMI_ST_DECL)) != 0)
            return r;
        Top(x)->mode = token == 9 ? 1 : 2;
        return Push(x, CLAMI_ST_CONSUME);
    case 11:
    case 12:  // unsigned, signed
        Insane_ErrorPrintf("Sorry, Keyword not yet implemented");
        return CLAMI_ERR_SYNTAX;
    default:
        if (token > 12 && token < 27) {
            if ((r = Push(x, CLAMI_ST_DECL)) != 0)
                return r;
            Top(x)->mode = 0;
        }
        return 0;
    }
}

// Table a declaration goes to: public -> 0 (global), static -> code statics, else the
// thread's locals, except top-level declarations of a root thread, which go to the table
// the code block was created with.
static s32 DeclTable(ClamiExec *x, bool topLevelToGlobals)
{
    ClamiNest *n = Top(x);
    if (n->mode & 2)
        return 0;
    if (n->mode & 1)
        return x->native.statics;
    if (topLevelToGlobals && x->native.isRoot != 0 && x->depth == 1)
        return x->native.globals;
    return x->native.locals;
}

// @ 0x005153c3  Clami_StepDeclaration
// type name [= expr] {, name ...} ;     type name[size] [= { e, ... } | = "text"] ;
// type name ( params ) { body }         (function definition)
// Variables already present in a non-local table keep their value (flag 4: static
// initialisers run once). token comes from Clami_ReadIdentifier: 1 ';' 2 '=' 3 '[' 4 '('
// 5 ','; from Clami_ReadDeclEnd: 1 ';' 2 ',' 3 '={' 4 '="'; from Clami_ReadTerminator:
// 2 ',' 3 ';' 6 '};' 7 '},'; or from an expression.
s32 __cdecl Clami_StepDeclaration(ClamiExec *x, s32 token, const char *text, s32 len)
{
    ClamiNest *n = Top(x);
    s32 r;
    switch (n->state) {
    case CLAMI_ST_DECL:
        if (token < 13 || token > 26)
            return CLAMI_ERR_TYPE_EXPECTED;
        n->kind = (s16)token;
        n->state = CLAMI_ST_DECL_NAME;
        return Push(x, CLAMI_ST_READ_IDENT);

    case CLAMI_ST_DECL_NAME:
        switch (token) {
        case 1: case 2: case 5:
            if (n->skip == 0) {
                s32 table = DeclTable(x, true);
                void *old = g_clamiSymtab->FindN(table, text, 0, 0, len);
                void *var = g_clamiSymtab->AllocN(table, text, n->kind - 13, 1, len);
                if (var == 0)
                    return CLAMI_ERR_OUT_OF_MEMORY;
                if (var == old && table != x->native.locals)
                    n->mode |= 4;
            }
            if (token == 1) {
                Pop(x);
            } else if (token == 2) {
                n->state = CLAMI_ST_DECL_INIT;
                n->pos1 = (s32)(text - x->base);
                n->pos2 = len;
                return Push(x, CLAMI_ST_EXPR);
            } else {
                return Push(x, CLAMI_ST_READ_IDENT);
            }
            return 0;
        case 3:
            n->state = CLAMI_ST_DECL_ARRAY;
            n->pos1 = (s32)(text - x->base);
            n->pos2 = len;
            return Push(x, CLAMI_ST_EXPR);
        case 4:
            n->state = CLAMI_ST_DECL_PROC;
            n->pos1 = (s32)(text - x->base);
            n->pos2 = len;
            return Push(x, CLAMI_ST_SKIP_BODY);
        default:
            return CLAMI_ERR_SEMICOLON_EXPECTED;
        }

    case CLAMI_ST_DECL_PROC:
        if (token == 0) {
            s32 table = (n->mode & 2) ? 0 : (n->mode & 1) ? x->native.statics : x->native.globals;
            if (Script_CreateProcCode(table, x->native.statics, x->native.self, x->base + n->pos1,
                                      n->pos2, text, text + len) == 0)
                return CLAMI_ERR_OUT_OF_MEMORY;
        }
        Pop(x);
        return 0;

    case CLAMI_ST_DECL_ARRAY:
        if (token != 4)
            return CLAMI_ERR_RBRACKET_EXPECTED;
        if (n->skip == 0) {
            s32 table = DeclTable(x, true);
            void *old = g_clamiSymtab->FindN(table, x->base + n->pos1, 0, 0, n->pos2);
            // quirk: arrays always get at least 2 elements (count 1 would read as a scalar)
            s32 count = x->result < 2 ? 2 : x->result;
            void *var = g_clamiSymtab->AllocN(table, x->base + n->pos1, n->kind - 13, count, n->pos2);
            if (var == 0)
                return CLAMI_ERR_OUT_OF_MEMORY;
            if (var == old && table != x->native.locals)
                n->mode |= 4;
        }
        n->state = CLAMI_ST_DECL_ARRAY_END;
        return Push(x, CLAMI_ST_READ_DECLEND);

    case CLAMI_ST_DECL_ARRAY_END:
        switch (token) {
        case 1:
            Pop(x);
            return 0;
        case 2:
            n->state = CLAMI_ST_DECL_NAME;
            return Push(x, CLAMI_ST_READ_IDENT);
        case 3:
            n->state = CLAMI_ST_DECL_LIST;
            n->jumpPatch = 0;           // element index
            return Push(x, CLAMI_ST_EXPR);
        case 4:
            n->state = CLAMI_ST_DECL_STRING;
            n->jumpPatch = 0;
            return Push(x, CLAMI_ST_EXPR);
        default:
            return CLAMI_ERR_SEMICOLON_EXPECTED;
        }

    case CLAMI_ST_DECL_INIT:
        if (n->skip == 0 && (n->mode & 4) == 0) {
            void *var = g_clamiSymtab->FindN(x->native.locals, x->base + n->pos1, 0, 0, n->pos2);
            if (var == 0)
                return CLAMI_ERR_VAR_UNKNOWN;
            if (g_clamiSymtab->SetValue(var, 0, x->result) != 0)
                return -2;
        }
        if (token == 2) {
            n->state = CLAMI_ST_DECL_NAME;
            return Push(x, CLAMI_ST_READ_IDENT);
        }
        if (token != 3 && token != 8)
            return CLAMI_ERR_SEMICOLON_EXPECTED;
        Pop(x);
        return 0;

    case CLAMI_ST_DECL_LIST:
        if (n->skip == 0 && (n->mode & 4) == 0) {
            void *var = g_clamiSymtab->FindN(x->native.locals, x->base + n->pos1, 0, 0, n->pos2);
            if (var == 0)
                return CLAMI_ERR_VAR_UNKNOWN;
            s32 value = x->result;
            s16 i = n->jumpPatch++;
            if (g_clamiSymtab->SetValue(var, i, value) != 0)
                return -2;
        }
        if (token == 2)
            return Push(x, CLAMI_ST_EXPR);
        if (token == 6) {               // };
            Pop(x);
            return 0;
        }
        if (token != 7)                 // },
            return CLAMI_ERR_RBRACE_EXPECTED;
        n->state = CLAMI_ST_DECL_NAME;
        return Push(x, CLAMI_ST_READ_IDENT);

    case CLAMI_ST_DECL_STRING:
        if (n->skip == 0 && (n->mode & 4) == 0) {
            s32 count;
            void *var = g_clamiSymtab->FindN(x->native.locals, x->base + n->pos1, 0, &count, n->pos2);
            if (var == 0)
                return CLAMI_ERR_VAR_UNKNOWN;
            if ((u32)count < strlen((const char *)Clami_PointerOfValue(x->result)) + 1)
                return CLAMI_ERR_INDEX;
            strcpy((char *)var, (const char *)Clami_PointerOfValue(x->result));
        }
        if (token == 2) {
            n->state = CLAMI_ST_DECL_NAME;
            return Push(x, CLAMI_ST_READ_IDENT);
        }
        if (token != 3)
            return CLAMI_ERR_SEMICOLON_EXPECTED;
        Pop(x);
        return 0;
    }
    (void)r;
    return 0;
}

// @ 0x0051663c  Clami_StepParameters
// A called function's code is "(type name, ...) { body }"; its thread starts in state 1.
// The caller's arguments are in frame[depth].args (copied by Script_CallFunction).
s32 __cdecl Clami_StepParameters(ClamiExec *x, s32 token, const char *name, s32 nameLen)
{
    ClamiNest *n = Top(x);
    ClamiExprFrame *f = Frame(x);
    s32 r;
    switch (n->state) {
    case CLAMI_ST_PROLOGUE:
        n->state = CLAMI_ST_PROLOGUE2;
        if ((r = Push(x, CLAMI_ST_READ_TERM)) != 0)
            return r;
        Top(x)->jumpPatch = 0;
        return 0;
    case CLAMI_ST_PROLOGUE2:
        if (token == 1) {               // "()"
            if (n->skip == 0 && f->argc != 0)
                return CLAMI_ERR_WRONG_ARGS;
            n->state = CLAMI_ST_TOP;
            return 0;
        }
        n->state = CLAMI_ST_PARAM_TYPE;
        return Push(x, CLAMI_ST_CONSUME);
    case CLAMI_ST_PARAM_TYPE:
        if (token < 13 || token > 26)
            return CLAMI_ERR_TYPE_EXPECTED;
        n->kind = (s16)token;
        n->state = CLAMI_ST_PARAM_NAME;
        return Push(x, CLAMI_ST_READ_IDENT);
    case CLAMI_ST_PARAM_NAME:
        if (token < 5 || token > 6)
            return CLAMI_ERR_RPAREN_EXPECTED;
        if (n->skip == 0) {
            if (f->argc <= f->argBound)
                return CLAMI_ERR_WRONG_ARGS;
            void *var = g_clamiSymtab->AllocN(x->native.locals, name, n->kind - 13, 1, nameLen);
            if (var == 0)
                return CLAMI_ERR_OUT_OF_MEMORY;
            if (g_clamiSymtab->SetValue(var, 0, f->args[f->argBound]) != 0)
                return -2;
        }
        f->argBound++;
        if (token == 6) {               // ')'
            if (n->skip == 0 && f->argBound != f->argc)
                return CLAMI_ERR_WRONG_ARGS;
            n->state = CLAMI_ST_TOP;
            return 0;
        }
        n->state = CLAMI_ST_PARAM_TYPE;
        return Push(x, CLAMI_ST_CONSUME);
    }
    return 0;
}

s32 __cdecl Clami_InternString(ClamiExec *x, const char *s, s32 len, s32 *out);
s32 __cdecl Clami_CallFunction(ClamiExec *x, s32 fn, s32 len, s32 *out);
s32 __cdecl Clami_FetchOperand(ClamiExec *x, const char *name, s32 len, s32 index, s32 indexed, s32 *out);
s32 __cdecl Clami_ReduceOperators(ClamiExec *x, s32 op);

// Push a READ_TERM state that knows the current paren level.
static s32 PushTerm(ClamiExec *x, s16 level)
{
    s32 r = Push(x, CLAMI_ST_READ_TERM);
    if (r != 0)
        return r;
    Top(x)->jumpPatch = level;
    return 0;
}

// @ 0x00516b91  Clami_StepExpression
// Operator-precedence evaluation over the operand/operator stacks of frame[depth]. Operand
// kinds from Clami_ReadOperand: 1 '(' 2 script call name( 3 native call 4 constant
// 5 variable 6 name[ 7 "string" 8 compiled string 9 '!' 10 '~' 11 '-' 12 '&' 13 '--' 14 '++'.
// Returns the terminator kind (1 ')' 2 ',' 3 ';' 4 ']' 6 '};' 7 '},') with the value in
// exec->result, 0 to continue, or an error.
s32 __cdecl Clami_StepExpression(ClamiExec *x)
{
    ClamiNest *n = Top(x);
    ClamiExprFrame *f = Frame(x);
    s32 value;
    s32 r;
    switch (n->state) {
    case CLAMI_ST_EXPR_START:
        if (x->token != 0) {            // empty expression: value 1 (e.g. "for(;;)")
            x->result = 1;
            Pop(x);
            return x->token;
        }
        n->state = CLAMI_ST_EXPR_OPERAND;
        return Push(x, CLAMI_ST_READ_OPERAND);

    case CLAMI_ST_EXPR_OPERAND:
        switch (x->token) {
        case 1: case 13: case 14:
            if (x->token == 14)
                n->mode |= 8;           // prefix ++ (quirk: applies to every later operand too)
            else if (x->token == 13)
                n->mode |= 0x10;        // prefix --
            else if (x->token == 1)
                f->level++;
            return Push(x, CLAMI_ST_READ_OPERAND);
        case 2: case 3:
            n->kind = x->token;
            n->pos1 = x->tokValue;
            n->pos2 = x->tokLen;
            n->state = CLAMI_ST_EXPR_CALL;
            if ((r = Push(x, CLAMI_ST_READ_TERM)) != 0)
                return r;
            Top(x)->jumpPatch = 0;
            return 0;
        case 4:
            value = x->tokValue;
            break;
        case 5:
            f->operands[f->operandCount].nameOff = x->tokValue;
            f->operands[f->operandCount].nameLen = x->tokLen;
            f->operands[f->operandCount].index = -1;
            if ((r = Clami_FetchOperand(x, x->base + x->tokValue, x->tokLen, 0, 0, &value)) != 0)
                return r;
            break;
        case 6:
            n->pos1 = x->tokValue;
            n->pos2 = x->tokLen;
            n->state = CLAMI_ST_EXPR_INDEX;
            return Push(x, CLAMI_ST_EXPR);
        case 7:
            if (n->skip == 0 && (r = Clami_InternString(x, x->base + x->tokValue, x->tokLen, &value)) != 0)
                return r;
            break;
        case 8:
            value = Clami_ValueOfPointer(x->base + x->tokValue);
            break;
        case 11: case 12:
            n->mode |= 1;               // next operator is read as unary
            // fall through
        case 9: case 10:
            value = 0;                  // unary operators work on a dummy 0 left operand
            break;
        default:
            return CLAMI_ERR_BAD_OPERAND;
        }
        break;

    case CLAMI_ST_EXPR_INDEX:
        if (x->token != 4)
            return CLAMI_ERR_RBRACKET_EXPECTED;
        f->operands[f->operandCount].nameOff = n->pos1;
        f->operands[f->operandCount].nameLen = n->pos2;
        f->operands[f->operandCount].index = x->result;
        if (f->operands[f->operandCount].index < 0)
            return CLAMI_ERR_INDEX;
        if ((r = Clami_FetchOperand(x, x->base + n->pos1, n->pos2, x->result, 1, &value)) != 0)
            return r;
        break;

    case CLAMI_ST_EXPR_CALL:
        f->argc = 0;
        n->pos1 = x->tokValue;
        n->pos2 = x->tokLen;
        if (x->token == 0) {            // arguments follow
            n->state = CLAMI_ST_EXPR_ARG;
            return Push(x, CLAMI_ST_EXPR);
        }
        goto invoke;

    case CLAMI_ST_EXPR_ARG:
        if (x->token != 2 && x->token != 1)
            return CLAMI_ERR_RPAREN_EXPECTED;
        if (f->argc > 15)
            return CLAMI_ERR_WRONG_ARGS;
        f->args[f->argc] = x->result;
        f->argc++;
        if (x->token == 2)
            return Push(x, CLAMI_ST_EXPR);
        if (x->token != 1)
            return CLAMI_ERR_RPAREN_EXPECTED;
        // fall through
    case CLAMI_ST_EXPR_INVOKE:
    invoke:
        x->native.repeat = 0;
        if ((r = Clami_CallFunction(x, n->pos1, n->pos2, &value)) != 0)
            return r;
        // a native that set repeat is called again on the next step (polling natives)
        n->state = x->native.repeat != 0 ? CLAMI_ST_EXPR_INVOKE : CLAMI_ST_EXPR_CALLED;
        return 0;

    case CLAMI_ST_EXPR_CALLED:
        value = x->result;              // native result, or a called script thread's return
        break;

    case CLAMI_ST_EXPR_TERM:
        if (x->token == 0) {            // no terminator: an operator follows
            n->state = CLAMI_ST_EXPR_OPERATOR;
            u16 unary = n->mode & 1;
            if ((r = Push(x, unary ? CLAMI_ST_READ_UNARY_OP : CLAMI_ST_READ_OPERATOR)) != 0)
                return r;
            return 0;
        }
        if ((r = Clami_ReduceOperators(x, 0x1d)) != 0)
            return r;
        x->result = n->skip == 0 ? f->operands[f->operandCount - 1].value : 0;
        Pop(x);
        return x->token;

    case CLAMI_ST_EXPR_OPERATOR: {
        s32 op = x->token;
        if (op == 0x1c || op == 0x1b) {         // postfix -- / ++
            if (n->skip == 0) {
                ClamiOperand *o = &f->operands[f->operandCount - 1];
                if (o->nameOff < 0)
                    return CLAMI_ERR_ASSIGN_TO_EXPR;
                s32 type, count;
                s32 *var = (s32 *)g_clamiSymtab->FindN(x->native.locals, x->base + o->nameOff, &type,
                                                        &count, o->nameLen);
                if (var != 0) {
                    bool noIndex = o->index < 0;
                    bool isArray = count > 1;
                    s32 index = noIndex ? 0 : o->index;
                    s32 delta = op == 0x1c ? -1 : 1;
                    if (isArray && noIndex)
                        return CLAMI_ERR_POINTER_EXPECTED;
                    if (isArray || noIndex) {
                        s32 v = g_clamiSymtab->GetValue(var, index);
                        g_clamiSymtab->SetValue(var, index, v + delta);
                    } else {                    // p[i]++ through a pointer variable
                        switch (type) {
                        case CLAMI_PCHAR:  ((s8 *)Clami_PointerOfValue(*var))[index] += (s8)delta; break;
                        case CLAMI_PSHORT: ((s16 *)Clami_PointerOfValue(*var))[index] += (s16)delta; break;
                        case CLAMI_PLONG:
                        case CLAMI_PINT:   ((s32 *)Clami_PointerOfValue(*var))[index] += delta; break;
                        default:           return CLAMI_ERR_POINTER_EXPECTED;
                        }
                    }
                }
            }
        } else if (op == 0x1a) {                // ')'
            if (f->level-- == 0)
                return CLAMI_ERR_UNEXPECTED_RPAREN;
        }
        if (op != 0x1c && op != 0x1b && (r = Clami_ReduceOperators(x, op)) != 0)
            return r;
        if (op == 0x1a || op == 0x1c || op == 0x1b) {
            s16 level = f->level;
            n->state = CLAMI_ST_EXPR_TERM;
            return PushTerm(x, level);
        }
        f->ops[f->opCount] = (s16)op;
        f->opCount++;
        if (f->opCount > 14)
            return CLAMI_ERR_OPERATOR_OVERFLOW;
        n->state = CLAMI_ST_EXPR_OPERAND;
        return Push(x, CLAMI_ST_READ_OPERAND);
    }

    default:  // CLAMI_ST_EXPR: start a new expression
        f->operandCount = 0;
        f->opCount = 0;
        f->level = 0;
        f->operands[0].nameOff = -1;
        n->mode = 0;
        n->state = CLAMI_ST_EXPR_START;
        if ((r = Push(x, CLAMI_ST_READ_TERM)) != 0)
            return r;
        Top(x)->jumpPatch = 0;
        return 0;
    }

    // push the operand value, then look for a terminator at the current paren level
    f->operands[f->operandCount].level = f->level;
    f->operands[f->operandCount].value = value;
    f->operandCount++;
    if (f->operandCount >= 15)
        return CLAMI_ERR_OPERAND_OVERFLOW;
    f->operands[f->operandCount].nameOff = -1;
    s16 level = f->level;
    n->state = CLAMI_ST_EXPR_TERM;
    return PushTerm(x, level);
}

// Hash used to share identical string literals.
static s32 StringHash(const u8 *s, s32 len)
{
    if (len < 8) {
        s32 h = len << 12;
        for (s32 i = 0; i < len; i++)
            h += s[i];
        return h;
    }
    return len * 0x1000 + *(const s32 *)s + *(const s32 *)(s + len - 4);
}

// Decodes one escape at s[i] ('\\' already seen); returns the byte and advances i.
// Octal: \ooo with first digit 0..2 (the original computes it with byte arithmetic that
// equals d0*64 + d1*8 + d2 mod 256).
static u8 DecodeEscape(const u8 *s, s32 *i, s32 len)
{
    u8 c = '\\';
    switch (s[*i + 1]) {
    case '0': case '1': case '2':
        if (*i < len - 3) {
            c = (u8)(s[*i + 1] * 0x40 | (s[*i + 2] * 8 + 0x80) | (s[*i + 3] - '0'));
            *i += 3;
        }
        break;
    case '\\': *i += 1; break;
    case 'n': *i += 1; c = '\n'; break;
    case 'r': *i += 1; c = '\r'; break;
    case 't': *i += 1; c = '\t'; break;
    }
    return c;
}

// @ 0x00518207  Clami_InternString
// String literals become <data> variables "$STRING_%08X" in the global table: {s32 hash,
// s32 rawLen, chars..., 0}. A literal equal to an existing one (same hash, raw length and
// decoded text) reuses it; other names with the hash are skipped by probing hash+1, ...
// Quirk: a record with the same hash and length but different text is not skipped: Alloc
// returns that same record (same type and size) and it is overwritten with the new text.
s32 __cdecl Clami_InternString(ClamiExec *x, const char *str, s32 len, s32 *out)
{
    (void)x;
    const u8 *s = (const u8 *)str;
    char name[40];
    s32 dummy;
    s32 hash = StringHash(s, len);
    for (s32 probe = 0;; probe++) {
        sprintf(name, "$STRING_%08X", hash + probe);
        s32 *rec = (s32 *)g_clamiSymtab->Find(0, name, 0, &dummy);
        if (rec == 0)
            break;
        if (hash != rec[0] || len != rec[1])
            continue;
        s32 i = 0, j = 0;
        while (i < len) {
            s32 c = (s8)s[i];
            if (c == '\\' && i < len - 1) {
                switch (s[i + 1]) {
                case '0': case '1': case '2':
                    if (i < len - 3) {
                        c = ((s8)s[i + 1] - '0') * 0x40 | ((s8)s[i + 2] * 8 - 0x180) | ((s8)s[i + 3] - '0');
                        i += 3;
                    }
                    break;
                case '\\': i++; break;
                case 'n': i++; c = '\n'; break;
                case 'r': i++; c = '\r'; break;
                case 't': i++; c = '\t'; break;
                }
            }
            if (((s8 *)rec)[8 + j] != c)
                break;
            i++;
            j++;
        }
        if (i >= len) {
            *out = Clami_ValueOfPointer(rec + 2);
            return 0;
        }
        break;   // same hash and length, other text: falls into Alloc with this name
    }
    s32 *rec = (s32 *)g_clamiSymtab->Alloc(0, name, CLAMI_DATA, len + 9);
    if (rec == 0)
        return CLAMI_ERR_OUT_OF_MEMORY;
    rec[0] = hash;
    rec[1] = len;
    s32 k = 0;
    for (s32 m = 0; m < len; m++) {
        u8 c = s[m];
        if (c == '\\' && m < len - 1)
            c = DecodeEscape(s, &m, len);
        ((u8 *)rec)[8 + k++] = c;
    }
    ((u8 *)rec)[8 + k] = 0;
    *out = Clami_ValueOfPointer(rec + 2);
    return 0;
}

typedef uintptr_t NativeArg;   // a number or an address: full width, so that nothing is left above an address
typedef uintptr_t(__cdecl *NativeFn)(NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg,
                               NativeArg, NativeArg);
typedef uintptr_t(__cdecl *NativeCtxFn)(ClamiNativeCtx *, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg,
                                  NativeArg, NativeArg, NativeArg, NativeArg, NativeArg, NativeArg);

#if defined(__APPLE__) && defined(__aarch64__)
// Apple's ARM convention puts the arguments behind the "..." of a printf on the stack, and the first eight of other functions
// in registers. `fixed`: how many the function has in front of the "...".
static uintptr_t CallVariadic(void *fn, s32 fixed, const NativeArg *a)
{
#define REST a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15]
    if (fixed == 1)
        return ((uintptr_t(*)(NativeArg, ...))fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], REST);
    return ((uintptr_t(*)(NativeArg, NativeArg, ...))fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], REST);
#undef REST
}
#endif

enum { RESULT_IS_POINTER = 1 << 16 };   // ClamiFunction.pointerArgs

#if UINTPTR_MAX > 0xffffffffu
// Makes addresses of the arguments that `format` prints with %s; `a` are the arguments behind it, `n` of them.
static void ConvertFormatArgs(const char *f, NativeArg *a, s32 n)
{
    s32 i = 0;
    for (; f != 0 && *f != 0 && i < n; f++) {
        if (*f != '%')
            continue;
        for (f++; *f != 0 && strchr("-+ #0123456789.*lhL", *f) != 0; f++)
            if (*f == '*')
                i++;
        if (*f == 0)
            break;
        if (*f == '%')
            continue;
        if (*f == 's' && i < n)
            a[i] = (NativeArg)Clami_PointerOfValue((s32)a[i]);
        i++;
    }
}
#endif

// @ 0x00518651  Clami_CallFunction
// kind 3: native g_clamiFunctions[fn], always called with all 16 argument slots (unused
// ones hold stale values). Otherwise fn/len name a script function, run as a child thread.
s32 __cdecl Clami_CallFunction(ClamiExec *x, s32 fn, s32 len, s32 *out)
{
    ClamiNest *n = Top(x);
    ClamiExprFrame *f = Frame(x);
    if (n->kind == 3) {
        ClamiFunction *nf = &g_clamiFunctions[fn];
        if (f->argc < -nf->argc || (nf->argc >= 0 && nf->argc != f->argc))
            return CLAMI_ERR_WRONG_ARGS;
        if (n->skip == 0) {
#if UINTPTR_MAX > 0xffffffffu
            NativeArg a[16];
            for (s32 i = 0; i < 16; i++)
                a[i] = nf->pointerArgs & 1u << i ? (NativeArg)Clami_PointerOfValue(((const s32 *)f->args)[i])
                                                 : ((const u32 *)f->args)[i];
            if (nf->formatArg != 0)
                ConvertFormatArgs((const char *)a[nf->formatArg - 1], a + nf->formatArg, 16 - nf->formatArg);
#else
            const u32 *a = (const u32 *)f->args;
#endif
            uintptr_t result;
#if defined(__APPLE__) && defined(__aarch64__)
            if (nf->flags & CLAMI_FN_VARIADIC)
                result = CallVariadic(nf->fn, nf->argc == -1 ? 1 : 2, a);
            else
#endif
            if ((nf->flags & CLAMI_FN_PASSCTX) == 0)
                result = ((NativeFn)nf->fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9],
                                          a[10], a[11], a[12], a[13], a[14], a[15]);
            else
                result = ((NativeCtxFn)nf->fn)(&x->native, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7],
                                             a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15]);
            *out = nf->pointerArgs & RESULT_IS_POINTER ? Clami_ValueOfPointer((const void *)result) : (s32)result;
        }
        if (nf->flags & CLAMI_FN_RETSHORT)
            *out = (s16)*out;
        if (nf->flags & CLAMI_FN_RETCHAR)
            *out = (s8)*out;
        x->result = *out;
    } else if (n->skip == 0 &&
               Script_CallFunction(x->native.statics, x->native.self, x->base + fn, len) == 0) {
        char name[80];
        s32 m = len < 0x50 ? len : 0x4f;
        strncpy(name, x->base + fn, m);
        name[m] = 0;
        Insane_ErrorPrintf("Error calling function '%s'", name);
        return CLAMI_ERR_FUNC_UNKNOWN;
    }
    return 0;
}

// @ 0x00518bcb  Clami_FetchOperand
// Reads a variable (or element `index` when indexed) from the locals chain. Prefix ++/--
// (nest.mode 8/0x10) are applied here: the variable is updated and the new value returned.
// An array used without index yields its address.
s32 __cdecl Clami_FetchOperand(ClamiExec *x, const char *name, s32 len, s32 index, s32 indexed, s32 *out)
{
    ClamiNest *n = Top(x);
    s32 delta = (n->mode & 8) != 0;
    if (n->mode & 0x10)
        delta = -1;
    if (n->skip != 0)
        return 0;
    s32 type, count;
    s32 *var = (s32 *)g_clamiSymtab->FindN(x->native.locals, name, &type, &count, len);
    if (var == 0) {
        char msg[80];
        s32 m = len < 0x50 ? len : 0x4f;
        strncpy(msg, name, m);
        msg[m] = 0;
        Insane_ErrorPrintf("Unknown operand '%s'", msg);
        return CLAMI_ERR_VAR_UNKNOWN;
    }
    bool isArray = count > 1;
    if (isArray && indexed == 0) {
        if (n->mode & 0x18)
            return CLAMI_ERR_POINTER_EXPECTED;
        *out = Clami_ValueOfPointer(var);
        return 0;
    }
    if (!isArray && indexed != 0) {         // p[i] through a pointer variable
        switch (type) {
        case CLAMI_PCHAR:
            *out = ((s8 *)Clami_PointerOfValue(*var))[index] + delta;
            if (delta != 0)
                ((s8 *)Clami_PointerOfValue(*var))[index] = (s8)*out;
            break;
        case CLAMI_PSHORT:
            *out = ((s16 *)Clami_PointerOfValue(*var))[index] + delta;
            if (delta != 0)
                ((s16 *)Clami_PointerOfValue(*var))[index] = (s16)*out;
            break;
        case CLAMI_PLONG:
        case CLAMI_PINT:
            *out = ((s32 *)Clami_PointerOfValue(*var))[index] + delta;
            if (delta != 0)
                ((s32 *)Clami_PointerOfValue(*var))[index] = *out;
            break;
        default:
            return CLAMI_ERR_POINTER_EXPECTED;
        }
        return 0;
    }
    *out = g_clamiSymtab->GetValue(var, index) + delta;
    if (delta != 0)
        g_clamiSymtab->SetValue(var, index, *out);
    return 0;
}

// @ 0x00518e5d  Clami_ReduceOperators
// Applies stacked operators of the same paren level while the incoming operator `op` binds
// less tightly (or equally, for left-associative ones). op 0x1d (end of expression) reduces
// everything; op 0x1a ')' reduces at least one.
s32 __cdecl Clami_ReduceOperators(ClamiExec *x, s32 op)
{
    ClamiExprFrame *f = Frame(x);
    bool first = true;
    while (f->operandCount > 1 &&
           f->operands[f->operandCount - 1].level == f->operands[f->operandCount - 2].level) {
        s32 top = f->ops[f->opCount - 1];
        bool reduce = (op == 0x1a && first) || op == 0x1d ||
                      g_clamiOpPrecedence[op] < g_clamiOpPrecedence[top] ||
                      (g_clamiOpPrecedence[op] == g_clamiOpPrecedence[top] && g_clamiOpRightAssoc[top] == 0);
        if (!reduce)
            break;
        if (Top(x)->skip == 0) {
            s32 r = Clami_EvalOperator(x, f->operandCount - 2, f->operandCount - 1, f->opCount - 1,
                                       &f->operands[f->operandCount - 2].value);
            if (r != 0)
                return r;
        }
        f->operands[f->operandCount - 2].level = f->level;
        f->operands[f->operandCount - 2].nameOff = -1;
        f->opCount--;
        f->operandCount--;
        first = false;
    }
    f->operands[f->operandCount - 1].level = f->level;
    return 0;
}

RE_HOOK(0x00512F00, Clami_NativeSleep);
RE_HOOK(0x00512F20, Clami_Init);
RE_HOOK(0x00512F52, Clami_Term);
RE_HOOK(0x00512F57, Clami_Compile);
RE_HOOK(0x00512FD0, Clami_Execute);
RE_HOOK(0x0051380B, Clami_BeginStatement);
RE_HOOK(0x00513F69, Clami_StepControl);
RE_HOOK(0x0051507E, Clami_BeginDeclaration);
RE_HOOK(0x005153C3, Clami_StepDeclaration);
RE_HOOK(0x0051663C, Clami_StepParameters);
RE_HOOK(0x00516B91, Clami_StepExpression);
RE_HOOK(0x00518207, Clami_InternString);
RE_HOOK(0x00518651, Clami_CallFunction);
RE_HOOK(0x00518BCB, Clami_FetchOperand);
RE_HOOK(0x00518E5D, Clami_ReduceOperators);

RE_VAR_DATA(0x00633600, 0x10, void *[4], g_symLecModule,
{
    (void*)Symtab_Register, (void*)Symtab_Unregister, (void*)Symtab_Startup, (void*)Symtab_Shutdown,
});

RE_VAR_DATA(0x00633610, 0x3c, void *[15], g_symInterface,
{
    (void*)Symtab_Reset, (void*)Symtab_CreateTable, (void*)Symtab_DestroyTable, (void*)Symtab_Save,
    (void*)Symtab_Load, (void*)Symtab_Alloc, (void*)variable_alloc, (void*)Symtab_Free, (void*)Symtab_Find,
    (void*)Symtab_FindN, (void*)variable_getval, (void*)variable_setval, (void*)variable_rename, (void*)Symtab_Resize,
    (void*)Symtab_Dump,
});
