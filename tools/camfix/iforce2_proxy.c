/* IFORCE2.dll proxy for rogue_camfix: the game imports IFORCE2.dll from its own folder, so
 * this DLL is loaded without changing the EXE (SteamStub refuses a modified EXE). Each export
 * jumps to the same export of the original, renamed to IFORCE2_orig.dll. The camera fix is
 * installed by src/re/dllmain.cpp linked into the same DLL. */
#include <windows.h>

static FARPROC g_fn[10];
static const char* const kNames[10] = {
    "_IFCreateEffectStructs@12", "_IFCreateEffects@12", "_IFLoadProjectFile@8",
    "_IFLoadProjectObjectPointer@8", "_IFLoadProjectPointer@8", "_IFLoadProjectResource@12",
    "_IFReleaseEffectStructs@8", "_IFReleaseEffects@8", "_IFReleaseProject@4", "_IForceDLLMain@12",
};

__attribute__((constructor)) static void LoadOriginal(void)
{
    char path[MAX_PATH];
    HMODULE self = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)&LoadOriginal, &self);
    DWORD n = GetModuleFileNameA(self, path, MAX_PATH);
    while (n > 0 && path[n - 1] != '\\' && path[n - 1] != '/') n--;
    lstrcpyA(path + n, "IFORCE2_orig.dll");
    HMODULE orig = LoadLibraryA(path);
    for (int i = 0; i < 10; i++)
        g_fn[i] = orig ? GetProcAddress(orig, kNames[i]) : NULL;
}

/* Thunks: tail-jump to the original with the caller's stack untouched (stdcall args stay). */
#define THUNK(i, name) \
    __attribute__((naked)) void name(void) { __asm__ volatile("jmp *%0" : : "m"(g_fn[i])); }
THUNK(0, px_IFCreateEffectStructs)
THUNK(1, px_IFCreateEffects)
THUNK(2, px_IFLoadProjectFile)
THUNK(3, px_IFLoadProjectObjectPointer)
THUNK(4, px_IFLoadProjectPointer)
THUNK(5, px_IFLoadProjectResource)
THUNK(6, px_IFReleaseEffectStructs)
THUNK(7, px_IFReleaseEffects)
THUNK(8, px_IFReleaseProject)
THUNK(9, px_IForceDLLMain)
