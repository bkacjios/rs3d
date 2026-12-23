// INSANE clami script module "SCRIPT=insane_clami": code blocks, threads, source access
// (Libs/insane/source/clami/Code.c, original path F:\btm\insane\source\clami\Code.c).
//
// A code block (ClamiCode) holds the script text; ids are 1-based indexes into g_scriptCode.
// Threads (ClamiThread, 0x54c4 bytes) run blocks through the interpreter in Symbol.c / Exec.c.
// See decomp/docs/insane_script.md.

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/clami/script.h"
#ifdef RE_ENHANCEMENTS
#include "pc/option_pages.h"
#endif

static const char kSrcFile[] = "F:\\btm\\insane\\source\\clami\\Code.c";

// ---- original globals -------------------------------------------------------------------------
RE_VAR(0x00632C90, ClamiFunction[2], g_scriptDefaultFunctions);
RE_VAR(0x00632CC0, ClamiConstant[3], g_scriptDefaultConstants);
RE_VAR(0x00632CD8, ClamiFunction *, g_scriptFunctionTable);
RE_VAR(0x00632CDC, ClamiConstant *, g_scriptConstantTable);
RE_VAR(0x00632CE0, void *[4], g_scriptLecModule);
RE_VAR(0x00632CF0, void *[17], g_scriptInterface);
RE_VAR(0x00632D38, void *[3], g_scriptDebugInterface);
#define g_scriptMaxCode          RE_GLOBAL(0x00632D44, s32)
#define g_scriptMaxThreads       RE_GLOBAL(0x00632D48, s32)
#define g_scriptPrecompile       RE_GLOBAL(0x00632D4C, s32)
RE_VAR(0x006B4820, MemoryVtbl *, g_scriptMemory);
RE_VAR_DEF(0x006B4820, 0x4, MemoryVtbl *, g_scriptMemory);
#define g_scriptMaxThreadsConfig RE_GLOBAL(0x006B4824, s32)
RE_VAR(0x006B4828, ClamiFileVtbl *, g_scriptFile);
RE_VAR_DEF(0x006B4828, 0x4, ClamiFileVtbl *, g_scriptFile);
RE_VAR(0x006B482C, ClamiConstant *, g_scriptConstants);
RE_VAR_DEF(0x006B482C, 0x4, ClamiConstant *, g_scriptConstants);
RE_VAR(0x006B4830, LecShareHost *, g_scriptHost);
RE_VAR_DEF(0x006B4830, 0x4, LecShareHost *, g_scriptHost);
RE_VAR(0x006B4834, ClamiFunction *, g_scriptFunctions);
RE_VAR_DEF(0x006B4834, 0x4, ClamiFunction *, g_scriptFunctions);
#define g_scriptLineBuf          RE_ARRAY(0x006B4838, char)          // [200]
#define g_scriptFunctionCount    RE_GLOBAL(0x006B4904, s32)
RE_VAR(0x006B4908, ClamiDebugOut *, g_scriptDebugOut);
RE_VAR_DEF(0x006B4908, 0x4, ClamiDebugOut *, g_scriptDebugOut);
#define g_scriptMaxCodeConfig    RE_GLOBAL(0x006B490C, s32)
RE_VAR(0x006B4910, void *, g_scriptHostParam);
RE_VAR_DEF(0x006B4910, 0x4, void *, g_scriptHostParam);
#define g_scriptConstantCount    RE_GLOBAL(0x006B4914, s32)
RE_VAR(0x006B4918, ClamiSymtabVtbl *, g_scriptSymtab);
RE_VAR_DEF(0x006B4918, 0x4, ClamiSymtabVtbl *, g_scriptSymtab);
RE_VAR(0x006B491C, ClamiCode**, g_scriptCode);
RE_VAR_DEF(0x006B491C, 0x4, ClamiCode**, g_scriptCode);
RE_VAR(0x006B4920, ClamiThread *, g_scriptThreads);
RE_VAR_DEF(0x006B4920, 0x4, ClamiThread *, g_scriptThreads);
#define g_scriptDebugFlags       RE_GLOBAL(0x006B4924, u32)
#define g_scriptStepMode         RE_GLOBAL(0x006B4928, s32)
#define g_scriptEmptyString      ((const char *)RE_ADDR(0x006B4930))
#define g_scriptEmptyString2     ((const char *)RE_ADDR(0x006B492C))   // "" (the "compiled" tag of the debug view)

enum { kThreadSize = sizeof(ClamiThread), kFileThreadSize = 0x54C4 };

// Not yet decompiled / defined in other files.
s32 __cdecl Clami_Init(ClamiFunction *functions, s32 functionCount, ClamiConstant *constants,
                       s32 constantCount, ClamiSymtabVtbl *symtab);
void __cdecl Clami_Term(void);
s32 __cdecl Script_Preprocess(s32 code);
s32 __cdecl Script_Unpreprocess(s32 code);
s32 __cdecl Script_CreateThread(s32 code, s32 parent, s32 start, s32 end, s32 owner);
s32 __cdecl Script_GetLineCol(s32 code, s32 *col, s32 *line, const char *pos);
void __cdecl Script_ReportError(ClamiThread *t, const char *pos);
void __cdecl Script_KillThread(ClamiThread *t);
s32 __cdecl Script_Compile(s32 code, s32 mode);
void __cdecl Script_FreeCode(s32 code);
s32 __cdecl Script_CreateCode(const char *text, s32 symtab, const char *name, s32 size, u32 flags);
void __cdecl Script_Reset(void);
void __cdecl Script_StopCodeThreads(s32 code);

static inline ClamiThread *ThreadAt(s32 i) { return (ClamiThread *)((u8 *)g_scriptThreads + i * kThreadSize); }

// ============================================================================================
// Module plumbing
// ============================================================================================

// @ 0x0050db50  Script_Register
// Defaults: 40 code blocks, 40 threads, the built-in natives (sleep) and constants (TRUE, FALSE).
s32 __cdecl Script_Register(LecShareHost *host, void *param)
{
    g_scriptHost = host;
    g_scriptHostParam = param;
    host->Publish("LECMODULE=insane_clami_script", g_scriptLecModule);
    g_scriptHost->Publish("SCRIPT=insane_clami", g_scriptInterface);
    g_scriptHost->Publish("DEBUG=insane_clami_debug", g_scriptDebugInterface);
    g_scriptMaxCodeConfig = 0x28;
    g_scriptMaxThreadsConfig = 0x28;
    g_scriptFunctionTable = g_scriptDefaultFunctions;
    g_scriptConstantTable = g_scriptDefaultConstants;
    return 0;
}
RE_HOOK(0x0050DB50, Script_Register);

// @ 0x0050dbce  Script_Config
// Tag list (tag, value)... 0: 1 max code blocks, 2 max threads, 3 ClamiFunction table, 4 ClamiConstant
// table. Returns -1 on an unknown tag (earlier tags stay applied).
s32 __cdecl Script_Config(s32 tag, ...)
{
    va_list ap;
    va_start(ap, tag);
    while (tag != 0) {
        switch (tag) {
        case 1: g_scriptMaxCodeConfig = va_arg(ap, s32); break;
        case 2: g_scriptMaxThreadsConfig = va_arg(ap, s32); break;
        case 3: g_scriptFunctionTable = va_arg(ap, ClamiFunction *); break;
        case 4: g_scriptConstantTable = va_arg(ap, ClamiConstant *); break;
        default:
            va_end(ap);
            return -1;
        }
        tag = va_arg(ap, s32);
    }
    va_end(ap);
    return 0;
}
RE_HOOK(0x0050DBCE, Script_Config);

// @ 0x0050dc94  Script_Unregister
void __cdecl Script_Unregister(void)
{
    g_scriptHost->Unpublish("DEBUG=insane_clami_debug");
    g_scriptHost->Unpublish("SCRIPT=insane_clami");
    g_scriptHost->Unpublish("LECMODULE=insane_clami_script");
}
RE_HOOK(0x0050DC94, Script_Unregister);

s32 __cdecl Script_Init(s32 maxCode, s32 maxThreads, ClamiFunction *functions, ClamiConstant *constants);
void __cdecl Script_Term(void);

// @ 0x0050dccb  Script_Startup
// VIRTHERC.debug is optional.
s32 __cdecl Script_Startup(void)
{
    g_scriptMemory = (MemoryVtbl *)g_scriptHost->Acquire("MEMORY.workspace", (const char *)g_scriptHostParam);
    g_scriptFile = (ClamiFileVtbl *)g_scriptHost->Acquire("FILE.io", (const char *)g_scriptHostParam);
    g_scriptSymtab = (ClamiSymtabVtbl *)g_scriptHost->Acquire("SYMTABLE.variables", (const char *)g_scriptHostParam);
    g_scriptDebugOut = (ClamiDebugOut *)g_scriptHost->Acquire("VIRTHERC.debug", (const char *)g_scriptHostParam);
    if (!g_scriptMemory) {
        g_scriptHost->Error("Script Module: Cannot allocate memory services.");
        return -1;
    }
    if (!g_scriptFile) {
        g_scriptHost->Error("Script Module: Cannot allocate file services.");
        return -1;
    }
    if (!g_scriptSymtab) {
        g_scriptHost->Error("Script Module: Cannot allocate symtable services.");
        return -1;
    }
    return Script_Init(g_scriptMaxCodeConfig, g_scriptMaxThreadsConfig, g_scriptFunctionTable,
                       g_scriptConstantTable);
}
RE_HOOK(0x0050DCCB, Script_Startup);

// @ 0x0050ddc0  Script_Shutdown
void __cdecl Script_Shutdown(void)
{
    g_scriptHost->Release(g_scriptMemory);
    g_scriptHost->Release(g_scriptFile);
    g_scriptHost->Release(g_scriptSymtab);
    if (g_scriptDebugOut)
        g_scriptHost->Release(g_scriptDebugOut);
    Script_Term();
}
RE_HOOK(0x0050DDC0, Script_Shutdown);

// @ 0x0050de1c  Script_Init
// Counts the 0-terminated tables and allocates the code pointer array and the thread array.
s32 __cdecl Script_Init(s32 maxCode, s32 maxThreads, ClamiFunction *functions, ClamiConstant *constants)
{
    for (g_scriptFunctionCount = 0; functions[g_scriptFunctionCount].name; g_scriptFunctionCount++)
        ;
    for (g_scriptConstantCount = 0; constants[g_scriptConstantCount].name; g_scriptConstantCount++)
        ;
    g_scriptFunctions = functions;
    g_scriptConstants = constants;
    g_scriptMaxCode = maxCode;
    g_scriptMaxThreads = maxThreads;

    g_scriptCode = g_scriptMemory->Alloc(g_scriptMaxCode * sizeof *g_scriptCode, kSrcFile, 0x175);
    if (!g_scriptCode)
        return -1;
    memset(g_scriptCode, 0, g_scriptMaxCode * sizeof *g_scriptCode);
    g_scriptThreads = g_scriptMemory->Alloc(g_scriptMaxThreads * kThreadSize, kSrcFile, 0x178);
    if (!g_scriptThreads)
        return -1;
    memset(g_scriptThreads, 0, g_scriptMaxThreads * kThreadSize);
    return Clami_Init(functions, g_scriptFunctionCount, constants, g_scriptConstantCount, g_scriptSymtab);
}
RE_HOOK(0x0050DE1C, Script_Init);

// @ 0x0050df82  Script_Term
void __cdecl Script_Term(void)
{
    Script_Reset();
    if (g_scriptCode)
        g_scriptMemory->Free(g_scriptCode, kSrcFile, 0x18d);
    g_scriptCode = NULL;
    if (g_scriptThreads)
        g_scriptMemory->Free(g_scriptThreads, kSrcFile, 0x18e);
    g_scriptThreads = NULL;
    Clami_Term();
}
RE_HOOK(0x0050DF82, Script_Term);

// @ 0x0050dfef  Script_Reset   (SCRIPT slot 0)
// Frees every code block (without destroying their symbol tables) and stops the remaining threads.
void __cdecl Script_Reset(void)
{
    for (s32 i = 0; i < g_scriptMaxCode; i++) {
        if (g_scriptCode[i]) {
            g_scriptMemory->Free(g_scriptCode[i], kSrcFile, 0x19e);
            g_scriptCode[i] = NULL;
        }
    }
    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        if (ThreadAt(i)->codeIndex != 0)
            Script_StopCodeThreads(ThreadAt(i)->codeIndex);
    }
}
RE_HOOK(0x0050DFEF, Script_Reset);

// ============================================================================================
// Code blocks
// ============================================================================================

// @ 0x0050f4c9  Script_AllocCodeN
// Zeroed block of size + 0x10c bytes in the first free slot; creates its statics symbol table with
// parent symtab. Returns the 1-based id or 0. Quirk kept: the name is copied with strncpy and
// terminated at name[nameLen] even for names longer than 40 characters.
s32 __cdecl Script_AllocCodeN(s32 size, s32 symtab, const char *name, s32 nameLen)
{
    s32 slot = 0;
    while (slot < g_scriptMaxCode && g_scriptCode[slot])
        slot++;
    if (slot >= g_scriptMaxCode) {
        g_scriptHost->Error("Maximum code count exceeded");
        return 0;
    }
    ClamiCode *code = g_scriptMemory->Alloc(size + 0x10c, kSrcFile, 0x383);
    if (!code)
        return 0;
    memset(code, 0, size + 0x10c);
    g_scriptCode[slot] = code;
    strncpy(code->name, name, nameLen);
    code->name[nameLen] = '\0';
    code->xcodeFile[0] = '\0';
    code->textSize = size;
    code->symtab = g_scriptSymtab->CreateTable(symtab);
    code->parentSymtab = symtab;
    return slot + 1;
}
RE_HOOK(0x0050F4C9, Script_AllocCodeN);

// @ 0x0050f4a3  Script_AllocCode
s32 __cdecl Script_AllocCode(s32 size, s32 symtab, const char *name)
{
    return Script_AllocCodeN(size, symtab, name, (s32)strlen(name));
}
RE_HOOK(0x0050F4A3, Script_AllocCode);

// @ 0x0050f421  Script_CreateCode   (SCRIPT slot 1)
// New code block from text (copied), then preprocessed. Returns the code id or 0.
s32 __cdecl Script_CreateCode(const char *text, s32 symtab, const char *name, s32 size, u32 flags)
{
    s32 id = Script_AllocCode(size, symtab, name);
    if (id == 0) {
        g_scriptHost->Error("Error allocating code block");
    } else {
        ClamiCode *code = g_scriptCode[id - 1];
        memcpy(code->text, text, size);
        code->flags = flags;
        Script_Preprocess(id);
    }
    return id;
}
RE_HOOK(0x0050F421, Script_CreateCode);


// @ 0x0050fe7e  Script_FreeCode   (SCRIPT slot 2)
// Stops the block's threads, destroys its statics table and frees it.
void __cdecl Script_FreeCode(s32 code)
{
    if (code == 0 || !g_scriptCode[code - 1])
        return;
    Script_StopCodeThreads(code);
    g_scriptSymtab->DestroyTable(g_scriptCode[code - 1]->symtab);
    if (g_scriptCode[code - 1])
        g_scriptMemory->Free(g_scriptCode[code - 1], kSrcFile, 0x48c);
    g_scriptCode[code - 1] = NULL;
}
RE_HOOK(0x0050FE7E, Script_FreeCode);

// @ 0x00510839  Script_FreeProcVar
// Called by Symtab_Free for <proc> variables: frees the function's code block.
void __cdecl Script_FreeProcVar(s32 *procVar)
{
    if (g_scriptCode && *procVar != 0 && g_scriptCode[*procVar - 1]) {
        Script_FreeCode(*procVar);
        *procVar = 0;
    }
}
RE_HOOK(0x00510839, Script_FreeProcVar);

// @ 0x0051002c  Script_GetSource   (SCRIPT slot 7)
// Allocated copy of the original (unpreprocessed) source; the caller frees it.
char *__cdecl Script_GetSource(s32 code)
{
    if (code == 0)
        return NULL;
    Script_Unpreprocess(code);
    char *copy = g_scriptMemory->Alloc(g_scriptCode[code - 1]->textSize, kSrcFile, 0x4c8);
    if (copy)
        memcpy(copy, g_scriptCode[code - 1]->text, g_scriptCode[code - 1]->textSize);
    Script_Preprocess(code);
    return copy;
}
RE_HOOK(0x0051002C, Script_GetSource);

// @ 0x005100ca  Script_GetLine
// Source line `line` (0-based) of a code block in a static 200-byte buffer, at most 199 characters,
// with one trailing control character (the line feed) removed. Empty for line < 0.
char *__cdecl Script_GetLine(s32 code, s32 line)
{
    char cur = '\n';
    s32 count = 0;
    const char *p = g_scriptCode[code - 1]->text;
    const char *end = p + g_scriptCode[code - 1]->textSize;
    g_scriptLineBuf[0] = '\0';
    if (line < 0)
        return g_scriptLineBuf;

    // After the loop p is one past the first character of the following line (or at the end);
    // count is the length of the wanted line including its line feed.
    while (p < end && line > -2) {
        char prev = cur;
        cur = *p++;
        if (line < 0)
            count++;
        if (prev == '\n')
            line--;
    }
    if (count != 0) {
        s32 n = count > 199 ? 199 : count;
        strncpy(g_scriptLineBuf, p - count - 1, n);
        g_scriptLineBuf[n] = '\0';
        if (g_scriptLineBuf[0] != '\0') {
            size_t len = strlen(g_scriptLineBuf);
            if (g_scriptLineBuf[len - 1] < ' ')
                g_scriptLineBuf[len - 1] = '\0';
        }
    }
    return g_scriptLineBuf;
}
RE_HOOK(0x005100CA, Script_GetLine);

// @ 0x00510206  Script_CountLines
// Number of line feeds in the text, not counting one in the very last position.
s32 __cdecl Script_CountLines(s32 code)
{
    char cur = '\r';
    s32 lines = 0;
    const char *p = g_scriptCode[code - 1]->text;
    const char *end = p + g_scriptCode[code - 1]->textSize;
    while (p < end) {
        char prev = cur;
        cur = *p++;
        if (prev == '\n')
            lines++;
    }
    return lines;
}
RE_HOOK(0x00510206, Script_CountLines);

// @ 0x005116cc  Script_CopyTrimmed
// strcpy without leading blanks/tabs; then strips up to two trailing CR/LF characters.
void __cdecl Script_CopyTrimmed(char *dst, const char *src)
{
    while (*src && (*src == ' ' || *src == '\t'))
        src++;
    strcpy(dst, src);
    // The original indexes dst[strlen - 1] without checking for an empty string.
    for (int i = 0; i < 2; i++) {
        size_t len = strlen(dst);
        if (len != 0 && (dst[len - 1] == '\n' || dst[len - 1] == '\r'))
            dst[len - 1] = '\0';
    }
}
RE_HOOK(0x005116CC, Script_CopyTrimmed);

// @ 0x00511798  Script_SkipWords
// Skips n blank-separated words (and the blanks before each).
char *__cdecl Script_SkipWords(char *s, s32 n)
{
    while (n-- != 0) {
        while (*s == ' ' || *s == '\t')
            s++;
        while (*s != '\0' && *s != ' ' && *s != '\t')
            s++;
    }
    return s;
}
RE_HOOK(0x00511798, Script_SkipWords);

// ============================================================================================
// Threads
// ============================================================================================

// @ 0x00510c44  Script_KillThread
// Frees the slot, detaches it from its caller and destroys its locals table.
void __cdecl Script_KillThread(ClamiThread *t)
{
    t->codeIndex = 0;
    if (t->parent != 0)
        ThreadAt(t->parent - 1)->child = 0;
    g_scriptSymtab->DestroyTable(t->exec.native.locals);
}
RE_HOOK(0x00510C44, Script_KillThread);

// @ 0x0050ff08  Script_StopCodeThreads
// Kills every thread running the block plus its whole caller and callee chains.
void __cdecl Script_StopCodeThreads(s32 code)
{
    if (code == 0 || !g_scriptCode[code - 1])
        return;
    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        if (ThreadAt(i)->codeIndex != code)
            continue;
        Script_KillThread(ThreadAt(i));
        s32 n = i;
        while (ThreadAt(n)->parent != 0) {
            n = ThreadAt(n)->parent - 1;
            Script_KillThread(ThreadAt(n));
        }
        n = i;
        while (ThreadAt(n)->child != 0) {
            n = ThreadAt(n)->child - 1;
            Script_KillThread(ThreadAt(n));
        }
    }
}
RE_HOOK(0x0050FF08, Script_StopCodeThreads);

// @ 0x00510881  Script_StartThread   (SCRIPT slot 9)
// Compiles first when g_scriptPrecompile is set, then runs the compiled stream (or the whole
// source text). owner is a tag for Script_StopThreads / Script_IsOwnerRunning.
void __cdecl Script_StartThread(s32 code, s32 owner)
{
    ClamiCode *c;
    if (g_scriptPrecompile && g_scriptCode[code - 1]->compiledStart == 0)
        Script_Compile(code, 0);
    c = g_scriptCode[code - 1];
    s32 end = c->compiledStart ? c->compiledEnd : c->textSize;
    Script_CreateThread(code, 0, g_scriptCode[code - 1]->compiledStart, end, owner);
}
RE_HOOK(0x00510881, Script_StartThread);

// @ 0x00510913  Script_StopThreads   (SCRIPT slot 10)
// Stops the threads of every running block whose owner tag matches (-1 = all). For a specific
// owner it also stops the blocks of the matching thread's caller and callee chains.
void __cdecl Script_StopThreads(s32 owner)
{
    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        if (ThreadAt(i)->codeIndex == 0)
            continue;
        if (owner != ThreadAt(i)->exec.native.owner && owner != -1)
            continue;
        Script_StopCodeThreads(ThreadAt(i)->codeIndex);
        if (owner == -1)
            continue;
        s32 n = i;
        while (ThreadAt(n)->parent != 0) {
            n = ThreadAt(n)->parent - 1;
            Script_StopCodeThreads(ThreadAt(n)->codeIndex);
        }
        n = i;
        while (ThreadAt(n)->child != 0) {
            n = ThreadAt(n)->child - 1;
            Script_StopCodeThreads(ThreadAt(n)->codeIndex);
        }
    }
}
RE_HOOK(0x00510913, Script_StopThreads);

// @ 0x00510f79  Script_IsCodeRunning   (SCRIPT slot 8)
// code == -1: any thread. Quirk kept: code == 0 matches a free slot.
s32 __cdecl Script_IsCodeRunning(s32 code)
{
    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        if (ThreadAt(i)->codeIndex == code || (ThreadAt(i)->codeIndex != 0 && code == -1))
            return 1;
    }
    return 0;
}
RE_HOOK(0x00510F79, Script_IsCodeRunning);

// @ 0x00510fdb  Script_IsOwnerRunning   (SCRIPT slot 11)
s32 __cdecl Script_IsOwnerRunning(s32 owner)
{
    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        if (ThreadAt(i)->codeIndex != 0 && (owner == -1 || ThreadAt(i)->exec.native.owner == owner))
            return 1;
    }
    return 0;
}
RE_HOOK(0x00510FDB, Script_IsOwnerRunning);

// ============================================================================================
// Tables and debug interface
// ============================================================================================

// @ 0x00511041  Script_GetFunctionCount
s32 __cdecl Script_GetFunctionCount(void) { return g_scriptFunctionCount; }
RE_HOOK(0x00511041, Script_GetFunctionCount);

// @ 0x0051104b  Script_GetConstantCount
s32 __cdecl Script_GetConstantCount(void) { return g_scriptConstantCount; }
RE_HOOK(0x0051104B, Script_GetConstantCount);

// @ 0x00511055  Script_GetFunction
ClamiFunction *__cdecl Script_GetFunction(s32 i) { return &g_scriptFunctions[i]; }
RE_HOOK(0x00511055, Script_GetFunction);

// @ 0x00511068  Script_GetConstant
ClamiConstant *__cdecl Script_GetConstant(s32 i) { return &g_scriptConstants[i]; }
RE_HOOK(0x00511068, Script_GetConstant);

// @ 0x00511679  Script_DebugDescribe   (DEBUG=insane_clami_debug slot 0)
const char *__cdecl Script_DebugDescribe(s32 what)
{
    switch (what) {
    case 0: return "Clami";
    case 1: return "Clami Script Debug.";
    case 2: return "This is the debugging interface for the Clami Scripting module.";
    default: return g_scriptEmptyString;
    }
}
RE_HOOK(0x00511679, Script_DebugDescribe);

// @ 0x005116b5  Script_DebugSetFlags
void __cdecl Script_DebugSetFlags(u32 flags) { g_scriptDebugFlags = flags; }
RE_HOOK(0x005116B5, Script_DebugSetFlags);

// @ 0x005116c2  Script_DebugGetFlags
u32 __cdecl Script_DebugGetFlags(void) { return g_scriptDebugFlags; }
RE_HOOK(0x005116C2, Script_DebugGetFlags);

// ============================================================================================
// Thread creation, calls, error reports
// ============================================================================================

// @ 0x00510a49  Script_CreateThread
// Starts a thread on code block `code` running text[start .. end). parent != 0: called from that
// thread (it becomes the parent's child). Returns the 1-based thread id, 0 when no slot is free.
// The "no lines" test is the original's: it compares the block pointer plus 0x10a with 0.
s32 __cdecl Script_CreateThread(s32 code, s32 parent, s32 start, s32 end, s32 owner)
{
    if ((u8 *)g_scriptCode[code - 1] + offsetof(ClamiCode, text) == NULL) {
        g_scriptHost->Error("Code has no lines");
        return 0;
    }
    s32 slot = 0;
    while (slot < g_scriptMaxThreads && ThreadAt(slot)->codeIndex != 0)
        slot++;
    if (slot >= g_scriptMaxThreads) {
        g_scriptHost->Error("Maximum thread count exceeded");
        return 0;
    }

    ClamiThread *t = ThreadAt(slot);
    if (parent != 0) {
        t->parent = parent;
        ThreadAt(parent - 1)->child = slot + 1;
    } else {
        t->child = 0;
        t->parent = 0;
    }
    ClamiCode *c = g_scriptCode[code - 1];
    t->exec.native.owner = owner;
    t->codeIndex = code;
    t->exec.pc = c->text + start;
    t->exec.base = g_scriptCode[code - 1]->text + start;
    t->exec.end = g_scriptCode[code - 1]->text + end;
    t->exec.native.self = slot + 1;
    t->exec.depth = 0;
    t->exec.nest[0].state = CLAMI_ST_TOP;
    t->exec.nest[0].skip = 0;
    t->exec.native.isRoot = (parent == 0);
    t->exec.native.statics = g_scriptCode[code - 1]->symtab;
    t->exec.native.globals = g_scriptCode[code - 1]->parentSymtab;
    t->exec.native.locals = g_scriptSymtab->CreateTable(t->exec.native.statics);
    t->exec.native.group = 0;
    t->exec.native.delayStart = 0;
    return slot + 1;
}
RE_HOOK(0x00510A49, Script_CreateThread);

// @ 0x00510367  Script_CallFunction
// Calls the script function `name` (a CLAMI_PROC variable in table `statics`) from thread `thread`:
// starts a child thread on the function's block, copies the pending call arguments from the
// caller's expression frame and puts the child in the parameter-prologue state. Returns the child
// thread id, or 0 when the function is unknown. (The original indexes thread -1 when CreateThread
// fails; RE_FIXES returns 0 there.)
s32 __cdecl Script_CallFunction(s32 statics, s32 thread, const char *name, s32 nameLen)
{
    s32 type;
    s32 *proc = g_scriptSymtab->FindN(statics, name, &type, NULL, nameLen);
    if (!proc || type != CLAMI_PROC || !g_scriptCode[*proc - 1])
        return 0;

    if (g_scriptPrecompile && g_scriptCode[*proc - 1]->compiledStart == 0)
        Script_Compile(*proc, 1);

    ClamiThread *caller = ThreadAt(thread - 1);
    s32 end = g_scriptCode[*proc - 1]->compiledStart ? g_scriptCode[*proc - 1]->compiledEnd
                                                      : g_scriptCode[*proc - 1]->textSize;
    s32 id = Script_CreateThread(*proc, thread, g_scriptCode[*proc - 1]->compiledStart, end,
                                 caller->exec.native.owner);
#ifdef RE_FIXES
    if (id == 0)
        return 0;
#endif

    ClamiThread *child = ThreadAt(id - 1);
    ClamiExprFrame *cf = &caller->exec.frame[caller->exec.depth];
    for (s32 i = 0; i < cf->argc; i++)
        child->exec.frame[0].args[i] = cf->args[i];
    child->exec.frame[0].argc = cf->argc;
    child->exec.frame[0].argBound = 0;
    child->exec.nest[0].state = CLAMI_ST_PROLOGUE;
    return id;
}
RE_HOOK(0x00510367, Script_CallFunction);

// @ 0x0051027d  Script_CreateProcCode
// Defines script function `name` in table symtab (a CLAMI_PROC variable of 4 longs): replaces an
// existing definition, and wraps source text [start, end) in a new code block called "SUB_<name>"
// (the original builds that name in a buffer next to the prefix, and passes only "SUB_"). Returns
// the variable data or NULL.
s32 *__cdecl Script_CreateProcCode(s32 symtab, s32 statics, s32 thread, const char *name, s32 nameLen,
                                   const char *start, const char *end)
{
    (void)thread;
    s32 *old = g_scriptSymtab->FindN(symtab, name, NULL, NULL, nameLen);
    s32 *var = g_scriptSymtab->AllocN(symtab, name, CLAMI_PROC, 4, nameLen);
    if (var == old && var)
        Script_FreeCode(*var);
    if (!var)
        return NULL;

    // Layout of the original's locals: char prefix[4] = "SUB_" directly followed by the copy of the
    // name, so the code block's name argument is the prefix, i.e. "SUB_" + name.
    char buf[0xC8];
    strcpy(buf, "SUB_");
    strncpy(buf + 4, name, nameLen);
    buf[4 + nameLen] = '\0';
    *var = Script_CreateCode(start, statics, buf, (s32)(end - start), 0);
    if (*var == 0) {
        g_scriptSymtab->Free(var);
        return NULL;
    }
    return var;
}
RE_HOOK(0x0051027D, Script_CreateProcCode);

// @ 0x005113ce  Script_GetLineCol
// Zero-based line and column of position pos in the block's text (columns count from the first
// character after a line feed, and the character at pos itself is included). Returns the line.
s32 __cdecl Script_GetLineCol(s32 code, s32 *col, s32 *line, const char *pos)
{
    char cur = '\r';
    s32 l = 0, c = 0;
    const char *p = g_scriptCode[code - 1]->text;
    const char *end = p + g_scriptCode[code - 1]->textSize;
    if (pos < end)
        end = pos;
    while (p <= end) {
        char prev = cur;
        cur = *p++;
        c++;
        if (prev == '\n') {
            l++;
            c = 0;
        }
    }
    if (line)
        *line = l;
    if (col)
        *col = c;
    return l;
}
RE_HOOK(0x005113CE, Script_GetLineCol);

// Prints one numbered source line, padded/truncated to width.
static void ReportSourceLine(s32 code, s32 line, s32 number, s32 width, char *buf)
{
    memset(buf, ' ', width);
    buf[width] = '\0';
    const char *text = Script_GetLine(code, line);
    size_t len = strlen(text);
    strncpy(buf, text, (size_t)width < len ? (size_t)width : len);
    g_scriptHost->Error("%03hd   %s", number, buf);
}

// @ 0x00511079  Script_ReportError
// Writes "Thread 'x' stopped on line L, col C" and, for uncompiled code, the failing line with its
// neighbours and a caret under the column, through the host's Error function.
// Quirk kept: the original's 0x58-byte line buffer is followed in its stack frame by the width, a spare
// pointer, the line and the column, and the caret is stored at buf[col] without a bound. A column of
// 0x58..0x67 therefore overwrites those variables (the width low byte, the line number's bytes); the
// frame is reproduced here with one struct so the printed numbers match. A column >= 0x68 would
// overwrite the saved ebp and return address in the original; it is skipped here (a difference).
void __cdecl Script_ReportError(ClamiThread *t, const char *pos)
{
    volatile struct { char buf[0x58]; u32 width, spare; s32 line; s32 col; } f;
    Script_GetLineCol(t->codeIndex, (s32 *)&f.col, (s32 *)&f.line, pos);
    g_scriptHost->Error("Thread '%s' stopped on line %hd, col %hd",
                        g_scriptCode[t->codeIndex - 1]->name, f.line + 1, f.col + 1);
    if (g_scriptCode[t->codeIndex - 1]->compiledStart != 0)
        return;

    // Width: the longest of the three lines plus one, as the original accumulates it.
    f.width = 1;
    for (s32 d = -1; d <= 1; d++) {
        size_t len = strlen(Script_GetLine(t->codeIndex, f.line + d));
        f.width = (f.width > len ? f.width : (u32)len) + 1;
    }
    if ((s32)f.width > 0x50)
        f.width = 0x50;

    char *buf = (char *)f.buf;
    ReportSourceLine(t->codeIndex, f.line - 1, f.line, f.width, buf);
    ReportSourceLine(t->codeIndex, f.line, f.line + 1, f.width, buf);
    memset(buf, ' ', f.width);
    buf[f.width] = '\0';
    if ((u32)f.col < sizeof f)
        ((volatile char *)&f)[f.col] = '^';
    g_scriptHost->Error("      %s", buf);
    ReportSourceLine(t->codeIndex, f.line + 1, f.line + 2, f.width, buf);
}
RE_HOOK(0x00511079, Script_ReportError);

// ============================================================================================
// Compile, run, debug view
// ============================================================================================

s32 __cdecl Clami_Execute(ClamiExec *x, s32 step);
s32 __cdecl Clami_Compile(ClamiExec *x, s32 step, char *out, s32 *outPos, s32 outMax);

// @ 0x00510534  Script_Compile
// Runs the block through the interpreter in "compile" mode (Clami_Compile) and appends the token
// stream after the text: the block is reallocated as text + stream, compiledStart/compiledEnd are
// the stream's offsets in text. mode 0 compiles top-level code, 1 a function body (prologue state).
// Returns 0, -1 when allocation failed, or the interpreter error. Quirk kept: when no thread slot
// is free the original tests an uninitialised result (RE_FIXES: 0).
s32 __cdecl Script_Compile(s32 code, s32 mode)
{
    s32 outLen = 0;
    s32 status;
#ifdef RE_FIXES
    s32 result = 0;
#else
    s32 result;
#endif

    Script_StopCodeThreads(code);
    s32 textSize = g_scriptCode[code - 1]->textSize;
    char *out = g_scriptMemory->Alloc(textSize * 3 + 0x800, kSrcFile, 0x54e);
    if (!out) {
        g_scriptHost->Error("Not enuf memory to compile");
        return -1;
    }
    status = 0;
    memset(out, 0, textSize * 3 + 0x800);

    s32 id = Script_CreateThread(code, 0, 0, textSize, 0x18a92);
    if (id != 0) {
        ClamiThread *root = ThreadAt(id - 1);
        root->exec.nest[0].state = mode;
        ClamiThread *t;
        do {
            t = root;
            while (t->child && ThreadAt(t->child - 1)->codeIndex)
                t = ThreadAt(t->child - 1);
            result = Clami_Compile(&t->exec, g_scriptStepMode, out, &outLen, textSize * 3 + 2000);
            if (result != 0) {
                if (result != -1) {
                    Script_ReportError(t, t->exec.pc);
                    status = result;
                }
                Script_KillThread(t);
            }
        } while (result == 0 || t != root);
    }

    if (result == -1) {
        out[outLen++] = '\0';
        ClamiCode *grown = g_scriptMemory->Alloc(textSize + 0x10d + outLen, kSrcFile, 0x576);
        if (!grown) {
            status = -1;
            g_scriptHost->Error("Not enough memory to compile script");
        } else {
            status = 0;
            memset(grown, 0, textSize + 0x10d + outLen);
            ClamiCode *old = g_scriptCode[code - 1];
            g_scriptCode[code - 1] = grown;
            memcpy(grown, old, textSize + 0x10c);
            memcpy(grown->text + textSize, out, outLen);
            grown->compiledStart = textSize;
            grown->compiledEnd = textSize + outLen;
            if (old)
                g_scriptMemory->Free(old, kSrcFile, 0x581);
        }
    }
    g_scriptMemory->Free(out, kSrcFile, 0x587);
    return status;
}
RE_HOOK(0x00510534, Script_Compile);

void __cdecl Script_DebugDraw(void);

// @ 0x00510c8e  Script_RunThreads   (SCRIPT slot 12)
// One scheduler pass for threads of `group`: each root thread (and the chain of calls it is
// waiting on) runs until it yields, finishes, fails or has used 50000 interpreter steps ("Thread
// stuck in loop"). Then blocks with flag bit 0 that no thread uses any more are freed.
void __cdecl Script_RunThreads(void *user, s32 group)
{
    for (s32 i = 0; i < g_scriptMaxCode; i++) {
        if (g_scriptCode[i])
            g_scriptCode[i]->threadRefs = 0;
    }

    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        ClamiThread *t = ThreadAt(i);
        if (t->codeIndex != 0)
            g_scriptCode[t->codeIndex - 1]->threadRefs++;
        if (!(t->codeIndex != 0 && t->parent == 0 && t->exec.native.group == group))
            continue;

        s32 budget = 50000;
        for (;;) {
            // Run the innermost call of the chain.
            while (t->child != 0 && ThreadAt(t->child - 1)->codeIndex != 0)
                t = ThreadAt(t->child - 1);
            t->exec.native.yield = 0;
            t->exec.native.user = user;
            s32 r = Clami_Execute(&t->exec, g_scriptStepMode);
            if (r != 0) {
                if (r == -1) {
                    if (t->parent == 0) { // the root finished
                        Script_KillThread(t);
                        break;
                    }
                    // A called function finished: pass its result to the caller.
                    s32 value = t->exec.result;
                    t = ThreadAt(t->parent - 1);
                    Script_KillThread(ThreadAt(t->child - 1));
                    t->exec.result = value;
                } else { // error: report, then unwind the whole call chain
                    Script_ReportError(t, t->exec.pc);
                    while (t->parent != 0) {
                        t = ThreadAt(t->parent - 1);
                        Script_KillThread(ThreadAt(t->child - 1));
                    }
                    Script_KillThread(t);
                    break;
                }
            }
            if (t->exec.native.yield != 0 || g_scriptStepMode != 0)
                break;
            if (--budget == 0)
                break;
        }
        if (budget == 0) {
            g_scriptHost->Error("Thread stuck in loop");
            Script_KillThread(t);
        }
    }

    for (s32 i = 0; i < g_scriptMaxCode; i++) {
        if (g_scriptCode[i] && (g_scriptCode[i]->flags & 1) && g_scriptCode[i]->threadRefs == 0)
            Script_FreeCode(i + 1);
    }
    Script_DebugDraw();
}
RE_HOOK(0x00510C8E, Script_RunThreads);

// @ 0x00511486  Script_DebugDraw
// Debug overlay (flags 0x40000000 / 0x80000000): global symbols, number of code blocks and the
// running threads (R = running, W = waiting for a called function). Quirk kept: the thread
// numbering continues from the number of code blocks.
void __cdecl Script_DebugDraw(void)
{
    if (!g_scriptDebugOut || (g_scriptDebugFlags & 0xc0000000) == 0)
        return;

    g_scriptDebugOut->SetColor(0, 0, g_scriptDebugOut->MapColor(g_scriptDebugOut->GetColor(0x20)));
    g_scriptDebugOut->Locate(0, 0);

    s32 n = 0;
    for (s32 i = 0; i < g_scriptMaxCode; i++) {
        if (g_scriptCode[i])
            n++;
    }
    g_scriptSymtab->Dump("GLOBAL SYMBOLS", 0);
    g_scriptDebugOut->Printf("CODE BLOCKS: %d\n", n);
    g_scriptDebugOut->Printf("THREADS:\n\n");

    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        ClamiThread *t = ThreadAt(i);
        if (t->codeIndex == 0)
            continue;
        ClamiCode *c = g_scriptCode[t->codeIndex - 1];
        s32 col, line;
        Script_GetLineCol(t->codeIndex, &col, &line, t->exec.pc);
        g_scriptDebugOut->Print(" %02d. %c(%d,%d): %s [%s]\n", n, t->child != 0 ? 'W' : 'R', line, col,
                                c->name, c->compiledStart != 0 ? g_scriptEmptyString2 : "(script)");
        if (g_scriptDebugFlags & 0x80000000) {
            g_scriptSymtab->Dump(" Locals", t->exec.native.locals);
            g_scriptSymtab->Dump(" Statics", t->exec.native.statics);
        }
        n++;
    }
}
RE_HOOK(0x00511486, Script_DebugDraw);


#ifdef RE_ENHANCEMENTS
// The menus' button navigation, rogue\\scripts\\kev_butn.s, changed as it is included:
//  - The joystick may move again only 350 ms after a move, even when it was let go in between: quick taps of the stick
//    or D-pad were lost. Letting go now ends the wait (holding still repeats every 350 ms).
//  - A settings page starts with the cursor on its own tab, which is not in its list of buttons. Its first move is
//    meant to come from the page's start graph (from the AUDIO tab, right goes to KEYBOARD), but the original uses
//    that only while nothing at all is hilited, and the tab is: the first move went from the list's first button, to
//    another tab. Until a button of the list has been hilited, a page's start graph now gives the move.
static const PageEdit s_navEdits[] = {
    {"long button_buttonObjects[50];\n",
     "long button_buttonObjects[50];\n"
     "long button_known = 0;   // a move or the cursor has put button_currentButton on a button of this list\n"},
    {"   button_currentButton=whichButton;\n"
     "}\n",
     "   button_currentButton=whichButton;\n"
     "   button_known=1;\n"
     "}\n"},
    {"   button_joystickSleeping=0;\n"
     "   button_justStarted=0;\n"
     "}\n",
     "   button_joystickSleeping=0;\n"
     "   button_justStarted=0;\n"
     "   button_known=0;\n"
     "}\n"},
    {"long button_moveButton(int direction) {\n"
     "   pint buttonWays;   \n"
     "   int newButton;\n"
     "   long disabled;\n"
     "   long previous_button = button_currentButton;\n"
     "   \n",
     "long button_moveButton(int direction) {\n"
     "   pint buttonWays;   \n"
     "   int newButton;\n"
     "   long disabled;\n"
     "   long previous_button = button_currentButton;\n"
     "   \n"
     "   if ((!button_known) && button_buttonStartGraph)\n"
     "      button_justStarted=1;\n"},
    {"         if(newCurrent!=-1)\n"
     "            button_currentButton=newCurrent;\n",
     "         if(newCurrent!=-1)\n"
     "         {\n"
     "            button_currentButton=newCurrent;\n"
     "            button_known=1;\n"
     "         }\n"},
    {"      if(time<button_joystickSleepTime) {",
     "      if(!joy||time<button_joystickSleepTime) {"},
};

#ifdef RE_S30
// The text fields (pilot names, the passcode), rogue\\scripts\\field.s: as a field starts, the S30's own on-screen
// keyboard asks for the text and the field ends at once with it, or cancelled (GetGameData 100, OPTION_KEYBOARD: 1, 2).
// 0, no such keyboard: the field goes on as it is.
static const PageEdit s_fieldEdits[] = {
    {"long field_noReadTimer;\n", "long field_noReadTimer;\nlong field_typed;\n"},
    {"      field_stringLength=strlen(field_postCursor);\n",
     "      SetGameData(100,17,field_maxAllowed,field_caps & FIELD_ENABLE_passcode,field_postCursor);\n"
     "      GetGameData(100,17,0,0,&field_typed);\n"
     "      if (field_typed)\n"
     "      {\n"
     "         field_exitStatus=(field_typed==1);\n"
     "         field_doStuffEnding=1;\n"
     "      }\n"
     "      field_stringLength=strlen(field_postCursor);\n"},
};
#endif

static bool SameName(const char *a, const char *lower)
{
    for (; *a && *lower; a++, lower++)
        if ((*a | 0x20) != (*lower | 0x20))   // the letters, '.' and '_' compare without case
            return false;
    return *a == *lower;
}

// The text to include in place of file f (path): edited, malloc'ed, without \r; NULL: the file as it is.
static char *Script_EditInclude(const char *path, void *f)
{
    const char *name = strrchr(path, '\\');
    name = name ? name + 1 : path;
    const PageEdit *edits = s_navEdits;
    u32 count = sizeof s_navEdits / sizeof *s_navEdits;
    const char *what = "menu navigation";
#ifdef RE_S30
    if (SameName(name, "field.s")) {
        edits = s_fieldEdits;
        count = sizeof s_fieldEdits / sizeof *s_fieldEdits;
        what = "text field";
    } else
#endif
    if (!SameName(name, "kev_butn.s"))
        return NULL;
    const s32 len = g_scriptFile->Length(f);
    char *raw = malloc((size_t)len + 1);
    if (raw == NULL)
        return NULL;
    g_scriptFile->Read(f, raw, len);
    for (s32 j = 0; j < len; j++)
        if (raw[j] == '\0')
            raw[j] = ' ';
    char *text = option_PageText(raw, (u32)len);
    free(raw);
    if (text == NULL)
        return NULL;
    char *copy = malloc(strlen(text) + 1);
    if (copy == NULL)
        return text;
    strcpy(copy, text);
    char *edited = option_EditText(copy, edits, count, what);
    if (edited == NULL)
        return text;   // another version: as it is
    free(text);
    return edited;
}
#endif

// @ 0x0050f5d2  Script_Preprocess
// Rewrites the source text of a code block in place so the parser needs no special cases:
//  - "#define NAME value<newline>" becomes "#define NAME=value;" (the newline turns into ';').
//  - "#include "file"" (or <file>) is replaced by the file's text, bracketed by the markers
//    "//$$INCLUDE:#include "file"\r\n" and "//$$ENDINC\r\n"; NUL bytes of the file become spaces.
//    The block is reallocated, and "\\" in the name collapses to "\" before the file is opened.
// Returns 0, -1 (include without a quoted or <> name) or -2 (empty name); other errors are only reported
// through the host and skipped.
// Quirks kept: the name buffer is 200 bytes with no bound check; a text that ends inside a #define is
// scanned on past its NUL; when Realloc fails the block pointer is already overwritten with NULL and the
// scan carries on in the old memory.
s32 __cdecl Script_Preprocess(s32 code)
{
    s32 idx = code - 1;
    char *text = g_scriptCode[idx]->text;
    char *p = text;
    for (;; p++) {
        if (*p == '\0')
            return 0;
        if (*p == '#' && strncmp(p, "#define", 7) == 0) {
            p += 7;
            while (*p != '\0' && (*p == ' ' || *p == '\t'))
                p++;
            while (*p != '\0' && *p != ' ' && *p != '\t')
                p++;
            if (*p != '\0') {
                *p = '=';
                p++;
            }
            while (*p != '\0' && *p != '\n')
                p++;
            if (*p != '\0')
                *p = ';';
        }
        if (*p == '#' && strncmp(p, "#include", 8) == 0) {
            s32 start = (s32)(p - text);
            p += 8;
            while ((s8)*p > 0 && (s8)*p <= 0x20)
                p++;
            s32 nameStart, nameEnd;
            if (*p == '"') {
                p++;
                nameStart = (s32)(p - text);
                while (*p != '\0' && *p != '"')
                    p++;
            } else if (*p == '<') {
                p++;
                nameStart = (s32)(p - text);
                while (*p != '\0' && *p != '>')
                    p++;
            } else {
                g_scriptHost->Error("code_include() - mangled #include found");
                return -1;
            }
            nameEnd = (s32)(p - text);
            if (nameEnd <= nameStart) {
                g_scriptHost->Error("code_include() - mangled #include found");
                return -2;
            }
            char saved = text[nameEnd];
            text[nameEnd] = '\0';
            char path[200];
            s32 n = 0;
            for (s32 j = 0; j <= nameEnd - nameStart; j++) {
                if (text[nameStart + j] == '\\' && text[nameStart + j + 1] == '\\')
                    continue;
                path[n++] = text[nameStart + j];
            }
            void *f = g_scriptFile->Open(path, "rb");
            if (f == NULL) {
                g_scriptHost->Error("code_include(): Cannot open include file %s.", text + nameStart);
                text[nameEnd] = saved;
                continue;
            }
            text[nameEnd] = saved;
#ifdef RE_ENHANCEMENTS
            char *edited = Script_EditInclude(path, f);
            s32 len = edited ? (s32)strlen(edited) : g_scriptFile->Length(f);
#else
            s32 len = g_scriptFile->Length(f);
#endif
            s32 add = len + 0x1a;
            g_scriptCode[idx] = g_scriptMemory->Realloc(g_scriptCode[idx],
                                                        g_scriptCode[idx]->textSize + add + 0x10c, kSrcFile, 0x405);
            if (g_scriptCode[idx] != NULL) {
                text = g_scriptCode[idx]->text;
                memmove(text + nameEnd + add + 1, text + nameEnd + 1, g_scriptCode[idx]->textSize - (nameEnd + 1));
                memcpy(text + nameEnd + add - 0xb, "//$$ENDINC\r\n", 0xc);
                memmove(text + start + 0xc, text + start, nameEnd - start + 1);
                memcpy(text + nameEnd + 0xd, "\r\n", 2);
                memcpy(text + start, "//$$INCLUDE:", 0xc);
                g_scriptCode[idx]->textSize += add;
#ifdef RE_ENHANCEMENTS
                if (edited)
                    memcpy(text + nameEnd + 0xf, edited, (size_t)len);
                else
#endif
                g_scriptFile->Read(f, text + nameEnd + 0xf, len);
                for (s32 j = 0; j < len; j++) {
                    if (text[nameEnd + 0xf + j] == '\0')
                        text[nameEnd + 0xf + j] = ' ';
                }
                p = text + nameEnd + 0xe;
            } else {
                g_scriptHost->Error("code_include(): Not enough memory to include file %s.", text + nameStart);
            }
#ifdef RE_ENHANCEMENTS
            free(edited);
#endif
            g_scriptFile->Close(f);
        }
    }
}
RE_HOOK(0x0050F5D2, Script_Preprocess);

// @ 0x0050fbaa  Script_Unpreprocess
// Inverse of Script_Preprocess: "#define NAME=value;" back to "#define NAME value<newline>", and each
// "//$$INCLUDE:" ... matching "//$$ENDINC\r\n" span (nested spans are counted) back to the bare
// "#include "file"" line, shrinking the block with Realloc. Returns 0.
// Quirks kept: a failed Realloc leaves a NULL block pointer that the next line dereferences; an
// unterminated include span is left in place.
s32 __cdecl Script_Unpreprocess(s32 code)
{
    s32 idx = code - 1;
    char *text = g_scriptCode[idx]->text;
    char *p = text;
    for (;; p++) {
        if (*p == '\0')
            return 0;
        if (*p == '#' && strncmp(p, "#define", 7) == 0) {
            p += 7;
            while (*p != '\0' && *p != '=')
                p++;
            if (*p != '\0') {
                *p = ' ';
                p++;
            }
            while (*p != '\0' && *p != ';')
                p++;
            if (*p != '\0')
                *p = '\n';
        }
        if (*p == '/' && strncmp(p, "//$$INCLUDE:", 0xc) == 0) {
            s32 start = (s32)(p - text);
            p += 0xc;
            while (*p != '\0' && *p != '\r')
                p++;
            s32 nameEnd = (s32)(p - text);
            s32 depth = 1;
            for (; depth != 0 && *p != '\0'; p++) {
                if (*p == '/') {
                    if (strncmp(p, "//$$INCLUDE:", 0xc) == 0)
                        depth++;
                    else if (strncmp(p, "//$$ENDINC", 0xa) == 0)
                        depth--;
                }
            }
            if (depth == 0) {
                s32 after = (s32)((p + 0xc) - text) - 1;
                memmove(text + start, text + start + 0xc, nameEnd - start - 0xc);
                memmove(text + nameEnd - 0xc, text + after, g_scriptCode[idx]->textSize - after);
                s32 removed = after - nameEnd + 0xc;
                g_scriptCode[idx] = g_scriptMemory->Realloc(g_scriptCode[idx],
                                                            g_scriptCode[idx]->textSize + 0x10c - removed,
                                                            kSrcFile, 0x472);
                if (g_scriptCode[idx] != NULL)
                    g_scriptCode[idx]->textSize -= removed;
            }
            text = g_scriptCode[idx]->text;
            p = text + start;
        }
    }
}
RE_HOOK(0x0050FBAA, Script_Unpreprocess);


// ============================================================================================
// Persistence and text form of code blocks (SCRIPT slots 3, 4, 5, 6)
// ============================================================================================

static void PutBE32(void *f, u32 v)
{
    g_scriptFile->Putc(f, (v >> 24) & 0xff);
    g_scriptFile->Putc(f, (v >> 16) & 0xff);
    g_scriptFile->Putc(f, (v >> 8) & 0xff);
    g_scriptFile->Putc(f, v & 0xff);
}

static u32 GetBE32(void *f)
{
    u32 a = g_scriptFile->Getc(f);
    u32 b = g_scriptFile->Getc(f);
    u32 c = g_scriptFile->Getc(f);
    u32 d = g_scriptFile->Getc(f);
    return a << 24 | b << 16 | c << 8 | d;
}

// @ 0x0050e0b5  Script_ReadCode   (SCRIPT slot 5, "code_load")
// Reads one code block in text form from the line-oriented file f:
//   CODE n name        followed by n lines of source
//   FCODE name         then "FCSTART" ... source lines ... "FCEND" (the .SLB form)
//   XCODE name file    source is the content of another file
// and creates the block (preprocessed) in `symtab`. Returns the code id, or 0 (nothing read, errors reported
// through the host). The first line's read result is not checked.
// Difference: RE_FIXES starts the word buffer empty (the original's is stack garbage when the first line is blank).
// Quirks kept: the file name and line buffers are 200 bytes with no bound check; in the XCODE case the
// parameter f is overwritten by the opened file.
s32 __cdecl Script_ReadCode(void *f, s32 symtab)
{
    char line[200 + 8];
#ifdef RE_FIXES
    char word[208] = "";
#else
    char word[208];
#endif
    char fname[204];
    s32 id = 0;
    s32 count;

    g_scriptFile->Gets(f, line, 200);
    sscanf(line, "%s", word);
    if (strcmp(word, "XCODE") == 0) {
        sscanf(line, "%s %s", word, fname);
        f = g_scriptFile->Open(fname, "rb");
        if (f == NULL) {
            g_scriptHost->Error("code_load(): Cannot open XCODE file %s.", fname);
        } else {
            g_scriptFile->Seek(f, 0, 2);
            s32 size = g_scriptFile->Tell(f);
            g_scriptFile->Seek(f, 0, 0);
            Script_CopyTrimmed(word, Script_SkipWords(line, 2));
            id = Script_AllocCode(size, symtab, word);
            if (id != 0) {
                ClamiCode *code = g_scriptCode[id - 1];
                strcpy(code->xcodeFile, fname);
                g_scriptFile->Read(f, code->text, size);
            } else {
                g_scriptHost->Error("Error allocating code block");
            }
            g_scriptFile->Close(f);
        }
    } else if (strcmp(word, "CODE") == 0) {
        sscanf(line, "%s %d", word, &count);
        Script_CopyTrimmed(word, Script_SkipWords(line, 2));
        if (count != 0) {
            id = Script_AllocCode(count * 200, symtab, word);
            if (id != 0) {
                char *p = g_scriptCode[id - 1]->text;
                for (s32 i = 0; i < count; i++) {
                    g_scriptFile->Gets(f, p, 200);
                    p += strlen(p);
                }
            } else {
                g_scriptHost->Error("Error allocating code block");
            }
        }
    } else if (strcmp(word, "FCODE") == 0) {
        Script_CopyTrimmed(word, Script_SkipWords(line, 1));
        do {
            if (g_scriptFile->Gets(f, line, 200) == NULL) {
                g_scriptHost->Error("Unexpected End of File in FCODE block.");
                return 0;
            }
            sscanf(line, "%s", fname);
        } while (strcmp(fname, "FCSTART") != 0);
        s32 bodyStart = g_scriptFile->Tell(f);
        count = -1;
        do {
            if (g_scriptFile->Gets(f, line, 200) == NULL) {
                g_scriptHost->Error("Unexpected End of File in FCODE block.");
                return 0;
            }
            sscanf(line, "%s", fname);
            count++;
        } while (strcmp(fname, "FCEND") != 0);
        if (count > 0) {
            g_scriptFile->Seek(f, bodyStart, 0);
            id = Script_AllocCode(count * 200, symtab, word);
            if (id != 0) {
                char *p = g_scriptCode[id - 1]->text;
                for (s32 i = 0; i < count; i++) {
                    g_scriptFile->Gets(f, p, 200);
                    p += strlen(p);
                }
            } else {
                g_scriptHost->Error("Error allocating code block");
            }
            g_scriptFile->Gets(f, line, 200);
        }
    } else {
        g_scriptHost->Error("Unknown code type %s", word);
    }
    if (id != 0)
        Script_Preprocess(id);
    return id;
}
RE_HOOK(0x0050E0B5, Script_ReadCode);

// @ 0x0050e643  Script_WriteCode   (SCRIPT slot 6)
// Writes a code block in the text form Script_ReadCode reads, each line prefixed by `indent` blanks:
// "CODE n name" + n lines (fewer than 5 lines), "FCODE name" + FCSTART/FCEND frame (5 or more),
// "XCODE name file" for a block loaded from a file, "CODE 0" for an empty slot. The text is
// unpreprocessed for writing and preprocessed again. Original return value (eax): the Preprocess
// result or the last Printf's, unused by the vtable's void signature.
// Quirk kept: the 76-byte indent buffer is not bounds checked.
void __cdecl Script_WriteCode(void *f, s32 code, s32 indent)
{
    char pad[0x4c];
    ClamiCode *c = code != 0 ? g_scriptCode[code - 1] : NULL;
    pad[0] = '\0';
    for (s32 i = 0; i < indent; i++)
        strcat(pad, " ");
    if (code != 0 && c != NULL && c->xcodeFile[0] == '\0') {
        Script_Unpreprocess(code);
        s32 lines = Script_CountLines(code);
        if (lines < 5) {
            g_scriptFile->Printf(f, "%sCODE %d %s\n", pad, lines, c->name);
            for (s32 i = 0; i < lines; i++)
                g_scriptFile->Printf(f, "%s\n", Script_GetLine(code, i));
        } else {
            g_scriptFile->Printf(f, "%sFCODE %s\n", pad, c->name);
            g_scriptFile->Printf(f, "%s   FCSTART -----------------\n", pad);
            for (s32 i = 0; i < lines; i++)
                g_scriptFile->Printf(f, "%s\n", Script_GetLine(code, i));
            g_scriptFile->Printf(f, "%s   FCEND -------------------\n", pad);
        }
        Script_Preprocess(code);
    } else if (code != 0 && c->xcodeFile[0] != '\0') {
        g_scriptFile->Printf(f, "%sXCODE %s %s\n", pad, c->xcodeFile, c->name);
    } else {
        g_scriptFile->Printf(f, "%sCODE 0\n", pad);
    }
}
RE_HOOK(0x0050E643, Script_WriteCode);

// The file holds a thread as it is in memory with 4-byte pointers (kFileThreadSize bytes): three numbers, pc, base, end, the
// interpreter state, the user pointer, the rest of the native context.
enum { kFileThreadState = 0x5474, kFileThreadRest = kFileThreadSize - 0x18 - kFileThreadState - 4 };

#if UINTPTR_MAX > 0xffffffffu
_Static_assert(offsetof(ClamiExec, pad547e) + 2 - offsetof(ClamiExec, token) == kFileThreadState, "thread state");
_Static_assert(offsetof(ClamiNativeCtx, owner) + 4 - offsetof(ClamiNativeCtx, unk04) == kFileThreadRest, "native context");

static void ReadThread(void *f, ClamiThread *t, u32 oldText)
{
    u32 pointers[3], user;
    g_scriptFile->Read(f, t, 12);
    g_scriptFile->Read(f, pointers, sizeof pointers);
    g_scriptFile->Read(f, &t->exec.token, kFileThreadState);
    g_scriptFile->Read(f, &user, 4);
    g_scriptFile->Read(f, &t->exec.native.unk04, kFileThreadRest);
    char *text = g_scriptCode[t->codeIndex - 1]->text;
    t->exec.pc = text + (s32)(pointers[0] - oldText);
    t->exec.base = text + (s32)(pointers[1] - oldText);
    t->exec.end = text + (s32)(pointers[2] - oldText);
    t->exec.native.user = NULL;   // Script_RunThreads sets it
}
#endif

static inline void WriteThread(void *f, ClamiThread *t)
{
    if (sizeof(void *) == 4) {
        g_scriptFile->Write(f, t, kThreadSize);
        return;
    }
    const char *text = g_scriptCode[t->codeIndex - 1]->text;   // as if it were at the address 0: Script_Save writes that
    u32 pointers[3] = {(u32)(t->exec.pc - text), (u32)(t->exec.base - text), (u32)(t->exec.end - text)}, user = 0;
    g_scriptFile->Write(f, t, 12);
    g_scriptFile->Write(f, pointers, sizeof pointers);
    g_scriptFile->Write(f, &t->exec.token, kFileThreadState);
    g_scriptFile->Write(f, &user, 4);
    g_scriptFile->Write(f, &t->exec.native.unk04, kFileThreadRest);
}

// @ 0x0050e82e  Script_Save   (SCRIPT slot 3)
// Chunk "CODE" {"CHDR" len 12: u32 version 0x1001, u32 block count, u32 thread count}, then per code
// block "BLCK" {u32 size, u32 index, raw block image: header + text (nothing of the text for XCODE blocks)}
// and per thread "THRD" {u32 0x54cc, u32 index, u32 address of the block's text, raw 0x54c4-byte thread}.
// Big endian; the chunk length is patched at the end. Returns 0 or -0x6c.
s32 __cdecl Script_Save(void *f)
{
    s32 start = g_scriptFile->Tell(f);
    if (g_scriptFile->Write(f, "CODExxxxCHDR", 0xc) == 0)
        return -0x6c;
    PutBE32(f, 0xc);
    s32 blocks = 0;
    for (s32 i = 0; i < g_scriptMaxCode; i++)
        if (g_scriptCode[i] != NULL)
            blocks++;
    s32 threads = 0;
    for (s32 i = 0; i < g_scriptMaxThreads; i++)
        if (ThreadAt(i)->codeIndex != 0)
            threads++;
    PutBE32(f, 0x1001);
    PutBE32(f, blocks);
    PutBE32(f, threads);
    for (s32 i = 0; i < g_scriptMaxCode; i++) {
        ClamiCode *c = g_scriptCode[i];
        if (c == NULL)
            continue;
        s32 textSize = c->xcodeFile[0] != '\0' ? 0 : c->textSize;
        g_scriptFile->Write(f, "BLCK", 4);
        PutBE32(f, textSize + 0x110);
        PutBE32(f, i);
        g_scriptFile->Write(f, c, textSize + 0x10c);
    }
    for (s32 i = 0; i < g_scriptMaxThreads; i++) {
        ClamiThread *t = ThreadAt(i);
        if (t->codeIndex == 0)
            continue;
        g_scriptFile->Write(f, "THRD", 4);
        PutBE32(f, 0x54cc);
        PutBE32(f, i);
        PutBE32(f, sizeof(void *) == 4 ? (u32)(uintptr_t)g_scriptCode[t->codeIndex - 1]->text : 0);
        WriteThread(f, t);
    }
    s32 here = g_scriptFile->Tell(f);
    g_scriptFile->Seek(f, start + 4, 0);
    PutBE32(f, here - start - 8);
    g_scriptFile->Seek(f, here, 0);
    return 0;
}
RE_HOOK(0x0050E82E, Script_Save);

// @ 0x0050eed9  Script_Load   (SCRIPT slot 4)
// Resets the engine and reads a Script_Save chunk: returns 0, -0x6b (nothing to read), -0x66 (bad tag or
// version), -1 (allocation failed) or -0x67 (an XCODE file cannot be opened; "Can't load code module").
// Threads get their pc/base/end pointers moved from the saved text address to the new one.
// Quirk kept: the index read from each BLCK/THRD record is stored in the loop counter itself, so the loop
// runs until an index + 1 reaches the count, not for `count` records. Chunk sizes are not checked and the
// indexes are not range checked.
s32 __cdecl Script_Load(void *f)
{
    u8 tag[0x10];
    Script_Reset();
    if (g_scriptFile->Read(f, tag, 0x10) == 0)
        return -0x6b;
    u32 version = GetBE32(f);
    s32 blocks = (s32)GetBE32(f);
    s32 threads = (s32)GetBE32(f);
    if (((u32)tag[0] << 24 | (u32)tag[1] << 16 | (u32)tag[2] << 8 | tag[3]) != 0x434f4445 /* "CODE" */ || version != 0x1001)
        return -0x66;
    s32 n;
    for (n = 0; n < blocks; n++) {
        u8 head[0x10c];
        g_scriptFile->Read(f, tag, 8);
        n = (s32)GetBE32(f);   // the index overwrites the loop counter
        g_scriptFile->Read(f, head, 0x10c);
        s32 textSize = ((ClamiCode *)head)->textSize;
        g_scriptCode[n] = g_scriptMemory->Alloc(textSize + 0x10c, kSrcFile, 0x319);
        if (g_scriptCode[n] == NULL)
            return -1;
        memset(g_scriptCode[n], 0, textSize + 0x10c);
        memcpy(g_scriptCode[n], head, 0x10c);
        if (g_scriptCode[n]->xcodeFile[0] != '\0') {
            void *xf = g_scriptFile->Open(g_scriptCode[n]->xcodeFile, "rb");
            if (xf == NULL) {
                g_scriptHost->Error("Can't load code module %s", g_scriptCode[n]->xcodeFile);
                return -0x67;
            }
            g_scriptFile->Read(xf, g_scriptCode[n]->text, g_scriptCode[n]->textSize);
            g_scriptFile->Close(xf);
        } else {
            g_scriptFile->Read(f, (u8 *)g_scriptCode[n] + 0x10c, g_scriptCode[n]->textSize);
        }
    }
    for (n = 0; n < threads; n++) {
        g_scriptFile->Read(f, tag, 8);
        n = (s32)GetBE32(f);
        u32 oldText = GetBE32(f);
        ClamiThread *t = ThreadAt(n);
#if UINTPTR_MAX > 0xffffffffu
        ReadThread(f, t, oldText);
#else
        g_scriptFile->Read(f, t, kThreadSize);
        u32 delta = (u32)g_scriptCode[t->codeIndex - 1]->text - oldText;
        t->exec.base = (char *)((u32)t->exec.base + delta);
        t->exec.end = (char *)((u32)t->exec.end + delta);
        t->exec.pc = (char *)((u32)t->exec.pc + delta);
#endif
    }
    return 0;
}
RE_HOOK(0x0050EED9, Script_Load);

extern s32 __cdecl Clami_NativeSleep();
RE_VAR_DATA(0x00632C90, 0x30, ClamiFunction[2], g_scriptDefaultFunctions,
{
    {"sleep", (void*)Clami_NativeSleep, 0, 1, 0, 0}, {0, 0, 0, 0, 0, 0},
});

RE_VAR_DATA(0x00632CC0, 0x18, ClamiConstant[3], g_scriptDefaultConstants,
{
    {"TRUE", 1}, {"FALSE", 0}, {0, 0},
});

RE_VAR_DATA(0x00632CD8, 0x4, ClamiFunction *, g_scriptFunctionTable,
g_scriptDefaultFunctions);

RE_VAR_DATA(0x00632CDC, 0x4, ClamiConstant *, g_scriptConstantTable,
g_scriptDefaultConstants);

RE_VAR_DATA(0x00632CE0, 0x10, void *[4], g_scriptLecModule,
{
    (void*)Script_Register, (void*)Script_Unregister, (void*)Script_Startup, (void*)Script_Shutdown,
});

RE_VAR_DATA(0x00632CF0, 0x44, void *[17], g_scriptInterface,
{
    (void*)Script_Reset, (void*)Script_CreateCode, (void*)Script_FreeCode, (void*)Script_Save, (void*)Script_Load,
    (void*)Script_ReadCode, (void*)Script_WriteCode, (void*)Script_GetSource, (void*)Script_IsCodeRunning,
    (void*)Script_StartThread, (void*)Script_StopThreads, (void*)Script_IsOwnerRunning, (void*)Script_RunThreads,
    (void*)Script_GetFunctionCount, (void*)Script_GetFunction, (void*)Script_GetConstantCount,
    (void*)Script_GetConstant,
});

RE_VAR_DATA(0x00632D38, 0xc, void *[3], g_scriptDebugInterface,
{
    (void*)Script_DebugDescribe, (void*)Script_DebugSetFlags, (void*)Script_DebugGetFlags,
});
