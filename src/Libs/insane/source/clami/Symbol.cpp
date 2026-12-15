// INSANE "clami" script language, part 2: Libs/insane/source/clami/Symbol.c
// (original path F:\btm\insane\source\clami\Symbol.c)
//
// Two things live in this file:
//  1. The symbol table service "SYMTABLE=insane_clami": a fixed array of tables, each a list of
//     named, typed variables (scalars or arrays). Tables chain to a parent; lookups can recurse.
//     A variable is handed out as a pointer to its data; its header sits 0x3c bytes before.
//  2. The interpreter core (Clami_*): a push-down state machine that executes script text
//     directly, statement by statement. The same machine, run with every statement "skipped",
//     is the compiler: it emits a pre-tokenised copy of the text (see Script_Compile in Code.cpp
//     and decomp/docs/insane_script.md). The tokenizer half (0x0051927d..0x0051c12c) was put
//     under FILE/stdfile.c by the function map; it is clami code, called here through RE_FUNC.
//
// Types: decomp/include/insane/script.h (mirror of types/73_insane_script.h).

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "re/hook.h"
#include "insane/script.h"

static const char kSrcFile[] = "F:\\btm\\insane\\source\\clami\\Symbol.c";

// ---- original globals ------------------------------------------------------------------------
#define g_symHost            RE_GLOBAL(0x006B4940, LecShareHost *)
#define g_symHostParam       RE_GLOBAL(0x006B4948, void *)
#define g_symMaxTablesConfig RE_GLOBAL(0x006B493C, s32)      // Symtab_Config tag 1, default 256
#define g_symMaxTables       RE_GLOBAL(0x0063364C, s32)
#define g_symTables          RE_GLOBAL(0x006B4950, ClamiSymTable *)
#define g_symTableCount      RE_GLOBAL(0x006B494C, s32)
#define g_symMemory          RE_GLOBAL(0x006B4934, MemoryVtbl *)
#define g_symFile            RE_GLOBAL(0x006B4938, ClamiFileVtbl *)
#define g_symDebugOut        RE_GLOBAL(0x006B4944, ClamiDebugOut *)
#define g_symTypeSize        RE_ARRAY(0x00633650, u8)        // [16] element size per ClamiVarType
#define g_symLecModule       RE_ARRAY(0x00633600, void *)    // LECMODULE=insane_clami_symtable
#define g_symInterface       RE_ARRAY(0x00633610, void *)    // SYMTABLE=insane_clami

// Interface names: LecShare Publish edits the name in place, so use the EXE's strings.
#define kStrSymModule   RE_ARRAY(0x0063371C, char)   // "LECMODULE=insane_clami_symtable"
#define kStrSymTable    RE_ARRAY(0x0063373C, char)   // "SYMTABLE=insane_clami"
#define kStrSymTable2   RE_ARRAY(0x00633754, char)   // copies used by Symtab_Unregister
#define kStrSymModule2  RE_ARRAY(0x0063376C, char)
#define kStrMemory      RE_ARRAY(0x0063378C, char)   // "MEMORY.workspace"
#define kStrFile        RE_ARRAY(0x006337A0, char)   // "FILE.io"
#define kStrVirtherc    RE_ARRAY(0x006337A8, char)   // "VIRTHERC.debug"

// Interpreter globals (set by Clami_Init / Clami_Compile).
#define g_clamiFunctions      RE_GLOBAL(0x006B4958, ClamiFunction *)
#define g_clamiFunctionCount  RE_GLOBAL(0x006B4978, s32)
#define g_clamiConstants      RE_GLOBAL(0x006B495C, ClamiConstant *)
#define g_clamiConstantCount  RE_GLOBAL(0x006B497C, s32)
#define g_clamiSymtab         RE_GLOBAL(0x006B4970, ClamiSymtabVtbl *)
#define g_clamiCompileOut     RE_GLOBAL(0x006B4960, char *)
#define g_clamiCompilePos     RE_GLOBAL(0x006B4964, s32 *)
#define g_clamiCompileMax     RE_GLOBAL(0x006B4968, s32)
#define g_clamiCompiling      RE_GLOBAL(0x006B4974, s32)
#define g_clamiStmtState      RE_GLOBAL(0x006B496C, s32)
#define g_clamiError          RE_GLOBAL(0x006B4980, s32)
#define g_clamiOpRightAssoc   RE_ARRAY(0x00633A90, s8)        // [64]
#define g_clamiOpPrecedence   RE_ARRAY(0x00633AD0, s8)        // [64]
#define g_clamiTypeSize       RE_ARRAY(0x00633B10, u8)        // [16]

// ---- callees ---------------------------------------------------------------------------------
RE_FUNC(0x00550A90, void, __cdecl, List_Init, (LecList *list));
RE_FUNC(0x00550ABD, void, __cdecl, List_Insert, (void *node, void *ref, s32 before));
RE_FUNC(0x00550B29, void, __cdecl, List_Remove, (void *node));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x005506D0, void, __cdecl, Mem_Copy, (void *dst, const void *src, u32 n));
// Code.c
RE_FUNC(0x00510839, void, __cdecl, Script_FreeProcVar, (s32 *procVar));
RE_FUNC(0x0051027D, s32 *, __cdecl, Script_CreateProcCode,
        (s32 symtab, s32 statics, s32 thread, const char *name, s32 nameLen, const char *start, const char *end));
RE_FUNC(0x00510367, s32, __cdecl, Script_CallFunction, (s32 statics, s32 thread, const char *name, s32 nameLen));
// clami tokenizer / evaluator (0x0051927d..0x0051c12c, annotated by the insane file part)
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

static inline ClamiVariable *VarHeader(void *var) { return (ClamiVariable *)((u8 *)var - 0x3c); }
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
        g_symFile->Write(f, t, sizeof(ClamiSymTable));
        PutBE(f, nvars, 4);
        if (nvars != 0) {
            for (LecNode *n = t->vars.first; n != VarEndOfList(t); n = n->succ) {
                ClamiVariable *v = (ClamiVariable *)n;
                u32 size = v->count * g_symTypeSize[v->type] + 0x3c;
                g_symFile->Write(f, (const void *)0x00633884, 4);   // record tag string in the EXE
                PutBE(f, size, 4);
                g_symFile->Write(f, v, size);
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
        g_symFile->Read(f, &g_symTables[index], sizeof(ClamiSymTable));
        s32 nvars = GetBE32(f);
        List_Init(&g_symTables[index].vars);
        for (s32 v = 0; v < nvars; v++) {
            g_symFile->Read(f, tag, 4);
            u32 size = GetBE32(f);
            void *rec = g_symMemory->Alloc(size, kSrcFile, 0x1e9);
            if (rec == 0)
                return -1;
            g_symTableCount++;   // quirk: counts variables, not tables
            g_symFile->Read(f, rec, size);
            List_Insert(rec, &g_symTables[index].vars.last, 1);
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
        List_Init(&g_symTables[i].vars);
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

void *__cdecl Symtab_AllocN(s32 table, const char *name, s32 type, s32 count, s32 nameLen);
void *__cdecl Symtab_Fetch(s32 table, const char *name, s32 *type, s32 *count, s32 nameLen, s32 recurse);

// @ 0x005125c1  Symtab_Alloc   (SYMTABLE+0x14)
void *__cdecl Symtab_Alloc(s32 table, const char *name, s32 type, s32 count)
{
    return Symtab_AllocN(table, name, type, count, (s32)strlen(name));
}

// @ 0x005125eb  Symtab_AllocN   (SYMTABLE+0x18, variable_alloc)
// Only the given table is searched. An existing variable of the same type and count is
// returned as is (declarations re-run every time a script passes them).
void *__cdecl Symtab_AllocN(s32 table, const char *name, s32 type, s32 count, s32 nameLen)
{
    char msg[44];
    ClamiSymTable *t = &g_symTables[table];
    void *var = Symtab_Fetch(table, name, 0, 0, nameLen, 0);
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
    ClamiVariable *v = (ClamiVariable *)g_symMemory->Alloc(size + 0x40, kSrcFile, 0x263);
    if (v == 0) {
        CopyName40(msg, name, nameLen);
        g_symHost->Error("variable_alloc() - Cannot allocate memory for %s", msg);
        return 0;
    }
    memset(v, 0, size + 0x3c);
    List_Insert(v, &t->vars, 0);            // insert at the head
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
    List_Remove(v);
    if (v != 0)
        g_symMemory->Free(v, kSrcFile, 0x296);
}

// @ 0x00512923  Symtab_Find   (SYMTABLE+0x20)
void *__cdecl Symtab_Find(s32 table, const char *name, s32 *type, s32 *count)
{
    return Symtab_Fetch(table, name, type, count, (s32)strlen(name), 1);
}

// @ 0x0051294d  Symtab_FindN   (SYMTABLE+0x24)
void *__cdecl Symtab_FindN(s32 table, const char *name, s32 *type, s32 *count, s32 nameLen)
{
    return Symtab_Fetch(table, name, type, count, nameLen, 1);
}

// @ 0x00512970  Symtab_Fetch   (variable_fetch)
// Linear search; a hit is moved to the head of its list (most recently used first). With
// recurse, misses continue in the parent table (table 0 has no parent).
void *__cdecl Symtab_Fetch(s32 table, const char *name, s32 *type, s32 *count, s32 nameLen, s32 recurse)
{
    ClamiSymTable *t = &g_symTables[table];
    LecNode *n;
    for (n = t->vars.first;; n = n->succ) {
        if (n == VarEndOfList(t)) {
            if (table == 0 || recurse == 0)
                return 0;
            return Symtab_Fetch(t->parent, name, type, count, nameLen, recurse);
        }
        ClamiVariable *v = (ClamiVariable *)n;
        if (strncmp(name, v->name, nameLen) == 0 && v->name[nameLen] == 0)
            break;
    }
    ClamiVariable *v = (ClamiVariable *)n;
    List_Remove(v);
    List_Insert(v, &t->vars, 0);
    if (type != 0)
        *type = v->type;
    if (count != 0)
        *count = v->count;
    if (*(u32 *)(v->data + v->byteSize) != CLAMI_VAR_GUARD)
        g_symHost->Error("variable_fetch() - Variable %s has been overwritten", v->name);
    return v->data;
}

// @ 0x00512a8a  Symtab_GetValue   (SYMTABLE+0x28, variable_getval)
s32 __cdecl Symtab_GetValue(void *var, s32 index)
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
        value = 0;   // original: <proc>/<data>/bad types return an uninitialised register
        break;
    }
    return value;
}

// @ 0x00512bbf  Symtab_SetValue   (SYMTABLE+0x2c, variable_setval)
// Quirk: the bounds message prints the count instead of the index.
s32 __cdecl Symtab_SetValue(void *var, s32 index, s32 value)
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

// @ 0x00512cf2  Symtab_Rename   (SYMTABLE+0x30, variable_rename)
s32 __cdecl Symtab_Rename(s32 table, const char *name, void *var)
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
    Symtab_Rename(table, name, nv);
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
            g_symDebugOut->Print((const char *)0x00633A8C);   // "\n"
        }
    }
}

RE_HOOK(0x00511800, Symtab_Register);
RE_HOOK(0x005118a8, Symtab_Unregister);
RE_HOOK(0x005118ce, Symtab_Startup);
RE_HOOK(0x00511974, Symtab_Shutdown);
RE_HOOK(0x005119be, Symtab_Init);
RE_HOOK(0x00511a56, Symtab_Term);
RE_HOOK(0x00511ab8, Symtab_Reset);
RE_HOOK(0x00512494, Symtab_CreateTable);
RE_HOOK(0x0051253f, Symtab_DestroyTable);
RE_HOOK(0x005125c1, Symtab_Alloc);
RE_HOOK(0x005125eb, Symtab_AllocN);
RE_HOOK(0x005128c2, Symtab_Free);
RE_HOOK(0x00512923, Symtab_Find);
RE_HOOK(0x0051294d, Symtab_FindN);
RE_HOOK(0x00512970, Symtab_Fetch);
RE_HOOK(0x00512a8a, Symtab_GetValue);
RE_HOOK(0x00512bbf, Symtab_SetValue);
RE_HOOK(0x00512cf2, Symtab_Rename);
RE_HOOK(0x00512d93, Symtab_Resize);
// Not hooked (only reached through save/load and the debug view; kept for reference):
// Symtab_Config (variadic), Symtab_Save, Symtab_Load, Symtab_Dump.

//@@INTERP@@
