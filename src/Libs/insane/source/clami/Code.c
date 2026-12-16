// INSANE clami script module "SCRIPT=insane_clami": code blocks, threads, source access
// (Libs/insane/source/clami/Code.c, original path F:\btm\insane\source\clami\Code.c).
//
// A code block (ClamiCode) holds the script text; ids are 1-based indexes into g_scriptCode.
// Threads (ClamiThread, 0x54c4 bytes) run blocks through the interpreter in Symbol.c / Exec.c.
// See decomp/docs/insane_script.md.

#include <stdarg.h>
#include <string.h>

#include "re/hook.h"
#include "insane/script.h"

static const char kSrcFile[] = "F:\\btm\\insane\\source\\clami\\Code.c";

// ---- original globals -------------------------------------------------------------------------
#define g_scriptDefaultFunctions RE_ARRAY(0x00632C90, ClamiFunction)
#define g_scriptDefaultConstants RE_ARRAY(0x00632CC0, ClamiConstant)
#define g_scriptFunctionTable    RE_GLOBAL(0x00632CD8, ClamiFunction *)
#define g_scriptConstantTable    RE_GLOBAL(0x00632CDC, ClamiConstant *)
#define g_scriptLecModule        ((void *)0x00632CE0)
#define g_scriptInterface        ((void *)0x00632CF0)
#define g_scriptDebugInterface   ((void *)0x00632D38)
#define g_scriptMaxCode          RE_GLOBAL(0x00632D44, s32)
#define g_scriptMaxThreads       RE_GLOBAL(0x00632D48, s32)
#define g_scriptPrecompile       RE_GLOBAL(0x00632D4C, s32)
#define g_scriptMemory           RE_GLOBAL(0x006B4820, MemoryVtbl *)
#define g_scriptMaxThreadsConfig RE_GLOBAL(0x006B4824, s32)
#define g_scriptFile             RE_GLOBAL(0x006B4828, ClamiFileVtbl *)
#define g_scriptConstants        RE_GLOBAL(0x006B482C, ClamiConstant *)
#define g_scriptHost             RE_GLOBAL(0x006B4830, LecShareHost *)
#define g_scriptFunctions        RE_GLOBAL(0x006B4834, ClamiFunction *)
#define g_scriptLineBuf          RE_ARRAY(0x006B4838, char)          // [200]
#define g_scriptFunctionCount    RE_GLOBAL(0x006B4904, s32)
#define g_scriptDebugOut         RE_GLOBAL(0x006B4908, ClamiDebugOut *)
#define g_scriptMaxCodeConfig    RE_GLOBAL(0x006B490C, s32)
#define g_scriptHostParam        RE_GLOBAL(0x006B4910, void *)
#define g_scriptConstantCount    RE_GLOBAL(0x006B4914, s32)
#define g_scriptSymtab           RE_GLOBAL(0x006B4918, ClamiSymtabVtbl *)
#define g_scriptCode             RE_GLOBAL(0x006B491C, ClamiCode **)
#define g_scriptThreads          RE_GLOBAL(0x006B4920, ClamiThread *)
#define g_scriptDebugFlags       RE_GLOBAL(0x006B4924, u32)
#define g_scriptEmptyString      ((const char *)0x006B4930)

enum { kThreadSize = 0x54C4 };

// Not yet decompiled / defined in other files.
s32 __cdecl Clami_Init(ClamiFunction *functions, s32 functionCount, ClamiConstant *constants,
                       s32 constantCount, ClamiSymtabVtbl *symtab);
void __cdecl Clami_Term(void);
RE_FUNC(0x0050F5D2, s32, __cdecl, Script_Preprocess, (s32 code));
RE_FUNC(0x0050FBAA, s32, __cdecl, Script_Unpreprocess, (s32 code));
RE_FUNC(0x00510534, s32, __cdecl, Script_Compile, (s32 code, s32 mode));
RE_FUNC(0x00510A49, s32, __cdecl, Script_CreateThread, (s32 code, s32 parent, s32 start, s32 end, s32 owner));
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

    g_scriptCode = g_scriptMemory->Alloc(g_scriptMaxCode * 4, kSrcFile, 0x175);
    if (!g_scriptCode)
        return -1;
    memset(g_scriptCode, 0, g_scriptMaxCode * 4);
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
