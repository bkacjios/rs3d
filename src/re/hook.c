// Hook installer: patches `JMP rel32` over the entry of each registered
// original function.
#include "re/hook.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static re_HookReg* g_hookList = NULL;   // filled by RE_HOOK constructors

void re_RegisterHook(re_HookReg* h)
{
    h->next = g_hookList;
    g_hookList = h;
}

// RE_DISABLE=all, RE_DISABLE=name1,name2, or RE_DISABLE=@path: the names in a file, separated by commas or
// newlines (for bisecting over more names than fit in an environment variable).
static const char* DisableList(void)
{
    static const char* list;
    static bool loaded;
    if (loaded)
        return list;
    loaded = true;
    list = getenv("RE_DISABLE");
    if (!list || list[0] != '@')
        return list;
    FILE* f = fopen(list + 1, "rb");
    if (!f) {
        re_Log("RE_DISABLE: cannot open %s", list + 1);
        return list = NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* buf = malloc((size_t)n + 1);
    n = (long)fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[n] = 0;
    for (char* c = buf; *c; c++)
        if (*c == '\n' || *c == '\r')
            *c = ',';
    return list = buf;
}

static bool IsDisabled(const char* name)
{
    const char* list = DisableList();
    if (!list || !*list)
        return false;
    if (strcmp(list, "all") == 0)
        return true;
    size_t len = strlen(name);
    for (const char* p = list; (p = strstr(p, name)) != NULL; p += len) {
        bool startOk = (p == list || p[-1] == ',');
        bool endOk = (p[len] == '\0' || p[len] == ',');
        if (startOk && endOk)
            return true;
    }
    return false;
}

static bool WriteJmp(uintptr_t from, uintptr_t to)
{
    uint8_t patch[5];
    patch[0] = 0xE9;  // JMP rel32
    int32_t rel = (int32_t)(to - (from + 5));
    memcpy(&patch[1], &rel, 4);

    DWORD oldProt;
    if (!VirtualProtect((void*)from, sizeof patch, PAGE_EXECUTE_READWRITE, &oldProt))
        return false;
    memcpy((void*)from, patch, sizeof patch);
    VirtualProtect((void*)from, sizeof patch, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), (void*)from, sizeof patch);
    return true;
}

int InstallHooks(void)
{
    int count = 0;
    for (re_HookReg* h = g_hookList; h; h = h->next) {
        if (h->pointersOnly)
            continue;
        if (IsDisabled(h->name)) {
            re_Log("hook %-28s 0x%08X  DISABLED (original code runs)", h->name,
                (unsigned)h->original);
            continue;
        }
        if (!WriteJmp(h->original, (uintptr_t)h->replacement)) {
            re_Log("hook %-28s 0x%08X  FAILED (VirtualProtect %lu)", h->name,
                (unsigned)h->original, GetLastError());
            continue;
        }
        re_Log("hook %-28s 0x%08X -> %p", h->name, (unsigned)h->original, h->replacement);
        count++;
    }
    return count;
}

#ifdef RE_DIRECT
static int CompareHooks(const void* a, const void* b)
{
    uintptr_t x = (*(re_HookReg* const*)a)->original, y = (*(re_HookReg* const*)b)->original;
    return (x > y) - (x < y);
}

// Every 32-bit address stored in the EXE (handler tables in .data, `push offset fn` in leftover code) has an entry in
// its relocation table. Those that name the start of a hooked function are set to the replacement.
int RedirectPointers(void)
{
    int n = 0, changed = 0;
    for (re_HookReg* h = g_hookList; h; h = h->next)
        n++;
    re_HookReg** sorted = malloc(n * sizeof *sorted);
    if (!sorted)
        return 0;
    n = 0;
    for (re_HookReg* h = g_hookList; h; h = h->next)
        sorted[n++] = h;
    qsort(sorted, n, sizeof *sorted, CompareHooks);

    uint8_t* base = (uint8_t*)GetModuleHandleA(NULL);
    const IMAGE_NT_HEADERS32* nt = (const IMAGE_NT_HEADERS32*)(base + ((const IMAGE_DOS_HEADER*)base)->e_lfanew);
    const IMAGE_DATA_DIRECTORY* dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    const uint8_t* p = base + dir->VirtualAddress;
    const uint8_t* end = p + dir->Size;
    while (dir->VirtualAddress && p + sizeof(IMAGE_BASE_RELOCATION) <= end) {
        const IMAGE_BASE_RELOCATION* block = (const IMAGE_BASE_RELOCATION*)p;
        if (block->SizeOfBlock < sizeof *block)
            break;
        const uint16_t* e = (const uint16_t*)(block + 1);
        const uint16_t* stop = (const uint16_t*)(p + block->SizeOfBlock);
        for (; e < stop; e++) {
            if (*e >> 12 != IMAGE_REL_BASED_HIGHLOW)
                continue;
            uint8_t* at = base + block->VirtualAddress + (*e & 0xfff);
            uint32_t target;
            memcpy(&target, at, 4);
            re_HookReg key = {target, NULL, NULL, NULL, false};
            re_HookReg* keyp = &key;
            re_HookReg** hit = bsearch(&keyp, sorted, n, sizeof *sorted, CompareHooks);
            if (!hit || IsDisabled((*hit)->name))
                continue;
            DWORD old;
            if (!VirtualProtect(at, 4, PAGE_EXECUTE_READWRITE, &old))
                continue;
            target = (uint32_t)(uintptr_t)(*hit)->replacement;
            memcpy(at, &target, 4);
            VirtualProtect(at, 4, old, &old);
            changed++;
        }
        p += block->SizeOfBlock;
    }
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    free(sorted);
    return changed;
}
#endif
