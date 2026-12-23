// Fett/source/Dirty.c (file name guessed): the SWEET dirty rectangle list. Screen objects add the
// rectangles they redraw; the frame loop reads them back and FettDirty_Flush empties the list.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// The original code still reads this state, so everything is bound by address. String literals
// and the module tables the original publishes live in the EXE's .rdata and are referenced there.
#include <string.h>

#include "re/hook.h"
#include "Fett/source/fett.h"
#include "Libs/insane/source/insane.h"

RE_FUNC(0x005506F0, void, __cdecl, Rect_Union, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect, (InsaneRect * out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));

#define DIRTY_MAX 50

RE_VAR(0x006A5F78, LecShareHost *, g_dirtyHost);
RE_VAR_DEF(0x006A5F78, 0x4, LecShareHost *, g_dirtyHost);
RE_VAR(0x006A5F7C, void* *, g_dirtyVirtherc);  // VIRTHERC "dump_rects" window service
RE_VAR_DEF(0x006A5F7C, 0x4, void* *, g_dirtyVirtherc);
RE_VAR(0x006196D8, void *[4], g_dirtyModule);
RE_VAR(0x006196E8, void *[3], g_dirtyDebugTable);
#define g_dirtyRects    RE_ARRAY(0x006A5F80, InsaneRect)     // DIRTY_MAX entries
RE_VAR(0x006A62B0, void *, g_dirtyParam);
RE_VAR_DEF(0x006A62B0, 0x4, void *, g_dirtyParam);
#define g_dirtyCount    RE_GLOBAL(0x006A62B4, s32)
#define g_fettDirtyFlags RE_GLOBAL(0x006A62B8, u32)          // bits 30/31: dump the rects to a window
RE_VAR(0x00708618, void* *, g_fettDebugSvc);  // VIRTHERC service of the shell
#define k_strDirtyModulePub   RE_ARRAY(0x006196F4, char)   // "LECMODULE=swe_dirtyrect"
#define k_strDirtyDebugPub    RE_ARRAY(0x0061970C, char)   // "DEBUG=swe_dirtyrect_debug"
#define k_strDirtyDebugUnpub  RE_ARRAY(0x00619728, char)   // "DEBUG=swe_dirtyrect_debug"
#define k_strDirtyModuleUnpub RE_ARRAY(0x00619744, char)   // "LECMODULE=swe_dirtyrect"
#define k_strDirtyVirtherc    RE_ARRAY(0x0061975C, char)   // "VIRTHERC.dump_rects"
#define k_strDirtyHeading     RE_ARRAY(0x00619770, char)   // "Dirty Rectangles\n"
#define k_strDirtyRectFmt     RE_ARRAY(0x00619784, char)   // "   (%d,%d,%d,%d)\n"
#define k_strDirtySourceFile  RE_ARRAY(0x00619798, char)   // "D:\\Scoundrel\\Code\\Fett\\source\\Dirty.c"
#define k_strDirtyBadIndexFmt RE_ARRAY(0x006197C0, char)   // "%s, line %d: Error, invalid index"
#define k_strDirtyName        RE_ARRAY(0x006197E4, char)   // "Dirty Rectangles"
#define k_strDirtyFullName    RE_ARRAY(0x006197F8, char)   // "SWEET Dirty Rectangle System."
#define k_strDirtyDescription RE_ARRAY(0x00619818, char)   // "This is the debugging interface for the SWEET dirty-rectangles module."
#define k_strDirtyEmpty       RE_ARRAY(0x006A62BC, char)   // ""

typedef void *(__cdecl * Fn0)(void);
typedef void *(__cdecl * Fn1)(void *);
typedef void (__cdecl * Fn3)(s32, s32, void *);
typedef void (__cdecl * FnPrintf)(const char *, ...);

// 00502ee0: LECMODULE "swe_dirtyrect" and its debug interface (tables at 0x6196d8 / 0x6196e8).
s32 __cdecl FettDirty_Register(LecShareHost *host, void *param)
{
    g_dirtyHost = host;
    g_dirtyParam = param;
    host->Publish(k_strDirtyModulePub, g_dirtyModule);
    g_dirtyHost->Publish(k_strDirtyDebugPub, g_dirtyDebugTable);
    return 0;
}
RE_HOOK(0x00502EE0, FettDirty_Register);

void __cdecl FettDirty_Unregister(void)   // 00502f21
{
    g_dirtyHost->Unpublish(k_strDirtyDebugUnpub);
    g_dirtyHost->Unpublish(k_strDirtyModuleUnpub);
}
RE_HOOK(0x00502F21, FettDirty_Unregister);

// 00502f47: acquires the "VIRTHERC=dump_rects" window service used by the debug dump.
s32 __cdecl FettDirty_Startup(void)
{
    g_dirtyCount = 0;
    g_dirtyVirtherc = (void **)g_dirtyHost->Acquire(k_strDirtyVirtherc, g_dirtyParam);
    return 0;
}
RE_HOOK(0x00502F47, FettDirty_Startup);

void __cdecl FettDirty_Shutdown(void)   // 00502f74
{
    if (g_dirtyVirtherc)
        g_dirtyHost->Release(g_dirtyVirtherc);
}
RE_HOOK(0x00502F74, FettDirty_Shutdown);

// 00502f94: called once per frame after drawing. With the debug flags set the rectangles are
// printed to the "Dirty Rectangles" window; the list is always cleared.
void __cdecl FettDirty_Flush(void *debugBitmap)
{
    (void)debugBitmap;
    if (g_dirtyVirtherc && (g_fettDirtyFlags & 0xc0000000u) != 0) {
        void **w = g_dirtyVirtherc;
        void *a = ((Fn1)w[6])((void *)0x20);
        a = ((Fn1)w[7])(a);
        ((Fn3)w[5])(0, 0, a);
        ((void (__cdecl *)(s32, s32))w[0])(0, 0);
        ((Fn1)w[3])(k_strDirtyHeading);
        for (s32 i = 0; i < g_dirtyCount; i++) {
            ((FnPrintf)g_fettDebugSvc[3])(k_strDirtyRectFmt, g_dirtyRects[i].x, g_dirtyRects[i].y,
                                       g_dirtyRects[i].w, g_dirtyRects[i].h);
        }
    }
    g_dirtyCount = 0;
}
RE_HOOK(0x00502F94, FettDirty_Flush);

// 0050309c: adds r to the list. Empty rects are ignored. If r overlaps (or touches, Rect_Intersect
// returns 0 for "non-empty") an entry, that entry grows to the union and is then merged with every
// other entry it now overlaps. With a full list (50) everything folds into entry 0.
void __cdecl FettDirty_Add(InsaneRect *r)
{
    InsaneRect tmp;
    if (r->w <= 0 || r->h <= 0)
        return;
    s32 i = g_dirtyCount;
    for (;;) {
        i--;
        if (i < 0) {
            if (g_dirtyCount < DIRTY_MAX) {
                g_dirtyRects[g_dirtyCount] = *r;
                g_dirtyCount++;
                return;
            }
            Rect_Union(&g_dirtyRects[0], &g_dirtyRects[0], r);
            return;
        }
        if (Rect_Intersect(&tmp, r, &g_dirtyRects[i]) == 0)
            break;
    }
    s32 m = i;
    Rect_Union(&g_dirtyRects[m], &g_dirtyRects[m], r);
    s32 n = g_dirtyCount;
    for (;;) {
        s32 j = n - 1;
        if (j < 0)
            break;
        n = j;
        if (j != m && Rect_Intersect(&tmp, &g_dirtyRects[m], &g_dirtyRects[j]) == 0) {
            Rect_Union(&g_dirtyRects[j], &g_dirtyRects[j], &g_dirtyRects[m]);
            memmove(&g_dirtyRects[m], &g_dirtyRects[m + 1], (size_t)(g_dirtyCount - m - 1) * sizeof(InsaneRect));
            m = (m < j) ? n - 1 : j;
            g_dirtyCount--;
            n = g_dirtyCount;
        }
    }
}
RE_HOOK(0x0050309C, FettDirty_Add);

void __cdecl FettDirty_AddXYWH(s32 x, s32 y, s32 w, s32 h)   // 0050306e
{
    InsaneRect r = {x, y, w, h};
    FettDirty_Add(&r);
}
RE_HOOK(0x0050306E, FettDirty_AddXYWH);

s32 __cdecl FettDirty_GetCount(void) { return g_dirtyCount; }   // 0050327e
RE_HOOK(0x0050327E, FettDirty_GetCount);

InsaneRect *__cdecl FettDirty_Get(s32 index)   // 00503288
{
    if (index < 0 || g_dirtyCount <= index)
        Insane_ErrorPrintf(k_strDirtyBadIndexFmt, k_strDirtySourceFile, 0xf3);
    return &g_dirtyRects[index];
}
RE_HOOK(0x00503288, FettDirty_Get);

// 005032c0: DEBUG=swe_dirtyrect_debug slot 0.
char *__cdecl FettDirty_DebugDescribe(s32 what)
{
    switch (what) {
    case 0: return k_strDirtyName;   // "Dirty Rectangles"
    case 1: return k_strDirtyFullName;
    case 2: return k_strDirtyDescription;
    default: return k_strDirtyEmpty;  // ""
    }
}
RE_HOOK(0x005032C0, FettDirty_DebugDescribe);

void __cdecl FettDirty_DebugSetFlags(u32 flags) { g_fettDirtyFlags = flags; }   // 005032fc
RE_HOOK(0x005032FC, FettDirty_DebugSetFlags);
u32 __cdecl FettDirty_DebugGetFlags(void) { return g_fettDirtyFlags; }          // 00503309
RE_HOOK(0x00503309, FettDirty_DebugGetFlags);

RE_VAR_DATA(0x006196D8, 0x10, void *[4], g_dirtyModule,
{
    (void *)FettDirty_Register, (void *)FettDirty_Unregister, (void *)FettDirty_Startup, (void *)FettDirty_Shutdown,
});

RE_VAR_DATA(0x006196E8, 0xc, void *[3], g_dirtyDebugTable,
{
    (void *)FettDirty_DebugDescribe, (void *)FettDirty_DebugSetFlags, (void *)FettDirty_DebugGetFlags,
});
