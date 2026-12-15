// Heightmap scratch buffers (ddraw.c, 0x00583880 / 0x005838f0): three per-mode arrays used when
// drawing heightmap objects (hmap_BuildGrid / hmap_GenerateGrid and the backend draw ops).
#include "re/hook.h"
#include "platform/base.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));

#define g_hmapBufA RE_GLOBAL(0x0072b570, void*)   // 0x144 bytes
#define g_hmapBufB RE_GLOBAL(0x0072b564, void*)   // 0x510 bytes
#define g_hmapBufC RE_GLOBAL(0x0072b56c, void*)   // 0x3cc bytes

// 00583880: returns 1 on success; on failure frees what was allocated and returns 0.
u32 hmap_Init(void)
{
    g_hmapBufA = gsys_malloc(0x144, 0x80);
    if (!g_hmapBufA)
        return 0;
    g_hmapBufB = gsys_malloc(0x510, 0x80);
    if (!g_hmapBufB) {
        gsys_free(g_hmapBufA);
        return 0;
    }
    g_hmapBufC = gsys_malloc(0x3cc, 0x80);
    if (!g_hmapBufC) {
        gsys_free(g_hmapBufB);
        gsys_free(g_hmapBufA);
        return 0;
    }
    return 1;
}
RE_HOOK(0x00583880, hmap_Init);

// 005838f0
void hmap_Shutdown(void)
{
    gsys_free(g_hmapBufC);
    gsys_free(g_hmapBufB);
    gsys_free(g_hmapBufA);
}
RE_HOOK(0x005838f0, hmap_Shutdown);
