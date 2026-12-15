// Build variants of the game EXE (compile options, see CMakeLists.txt and README "Version").
//
// RE_GOG: the GOG/Steam "Rogue Squadron.EXE" = the 1.2 build plus two byte patches. Until the
// functions they sit in are decompiled (then they become `#ifdef RE_GOG` branches there), this
// applies the same bytes to the loaded EXE, so a build with -DRE_GOG=ON behaves like the GOG
// EXE also when run on the CD EXE. Patches whose bytes already match are left alone.
#include "re/hook.h"

#include <windows.h>
#include <string.h>
#ifdef RE_GOG
typedef struct BytePatch BytePatch;
struct BytePatch {
    const char* what;
    uint32_t addr;
    uint8_t orig[8];
    uint8_t gog[8];
    uint32_t len;
};

static const BytePatch kGogPatches[] = {
    // CD_VerifyDisc (0x4EC466): mov al,[0x60DB0C] -> mov [0x60DB0C],al: eax stays 0, the
    // check is skipped (no-CD).
    {"CD_VerifyDisc no-CD", 0x004EC47E, {0xA0}, {0xA2}, 1},
    // d3d_LockFrameBuffer (0x57C3B0): movsx eax,word [0x73A50C] -> mov eax,0; nop; nop: no row
    // offset on the locked frame-buffer pointer.
    {"d3d_LockFrameBuffer row offset", 0x0057C489, {0x0F, 0xBF, 0x05, 0x0C, 0xA5, 0x73, 0x00},
     {0xB8, 0x00, 0x00, 0x00, 0x00, 0x90, 0x90}, 7},
};
#endif

void ApplyVariantPatches()
{
#ifdef RE_GOG
    for (const BytePatch& p : kGogPatches) {
        void* at = (void*)(uintptr_t)p.addr;
        if (memcmp(at, p.gog, p.len) == 0) {
            re_Log("variant GOG: %s already present", p.what);
            continue;
        }
        if (memcmp(at, p.orig, p.len) != 0) {
            re_Log("variant GOG: %s: unexpected bytes, not applied", p.what);
            continue;
        }
        DWORD old;
        if (!VirtualProtect(at, p.len, PAGE_EXECUTE_READWRITE, &old)) {
            re_Log("variant GOG: %s: VirtualProtect failed", p.what);
            continue;
        }
        memcpy(at, p.gog, p.len);
        VirtualProtect(at, p.len, old, &old);
        FlushInstructionCache(GetCurrentProcess(), at, p.len);
        re_Log("variant GOG: %s applied", p.what);
    }
#endif
}
