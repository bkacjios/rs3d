// Hook installer: patches `JMP rel32` over the entry of each registered
// original function.
#include "re/hook.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace re {

static HookReg* g_hookList = nullptr;   // filled by static constructors

HookReg::HookReg(uintptr_t addr, void* fn, const char* n)
    : original(addr), replacement(fn), name(n), next(g_hookList)
{
    g_hookList = this;
}

// RE_DISABLE=all or RE_DISABLE=name1,name2
static bool IsDisabled(const char* name)
{
    const char* list = getenv("RE_DISABLE");
    if (!list || !*list)
        return false;
    if (strcmp(list, "all") == 0)
        return true;
    size_t len = strlen(name);
    for (const char* p = list; (p = strstr(p, name)) != nullptr; p += len) {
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

int InstallHooks()
{
    int count = 0;
    for (HookReg* h = g_hookList; h; h = h->next) {
        if (IsDisabled(h->name)) {
            Log("hook %-28s 0x%08X  DISABLED (original code runs)", h->name,
                (unsigned)h->original);
            continue;
        }
        if (!WriteJmp(h->original, (uintptr_t)h->replacement)) {
            Log("hook %-28s 0x%08X  FAILED (VirtualProtect %lu)", h->name,
                (unsigned)h->original, GetLastError());
            continue;
        }
        Log("hook %-28s 0x%08X -> %p", h->name, (unsigned)h->original, h->replacement);
        count++;
    }
    return count;
}

} // namespace re
