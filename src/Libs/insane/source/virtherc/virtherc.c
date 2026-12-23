// INSANE "VIRTHERC=insane": a virtual text screen (the Hercules text mode of the original tool chain),
// 5b87d0..5b8c4b. It owns an 8-bit bitmap of (cols + 2) x rows characters (default 80 x 25); the two extra
// columns keep a NUL terminator at x = width - 2 in every row (set by Startup, never rewritten). Nothing in
// the game calls the service (the module is only registered); the code is kept as the original has it.
//
// Module table "LECMODULE=insane_virtherc" at 0x6458e8 (register, unregister, startup, shutdown) and
// service table "VIRTHERC=insane" at 0x6458f8 (9 slots, VirtHercVtbl) are at the end of this file.

#include <stdarg.h>
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/insane.h"
#include "Libs/insane/source/window/window.h"

RE_VAR(0x00703100, void *, g_vhMemory);  // "MEMORY.workspace" table
RE_VAR_DEF(0x00703100, 0x4, void *, g_vhMemory);
RE_VAR(0x00703104, BitmapVtbl *, g_vhBitmapSvc);  // "BITMAP.storage" table
RE_VAR_DEF(0x00703104, 0x4, BitmapVtbl *, g_vhBitmapSvc);
RE_VAR(0x00703108, LecShareHost *, g_vhHost);
RE_VAR_DEF(0x00703108, 0x4, LecShareHost *, g_vhHost);
#define g_vhCols      RE_GLOBAL(0x0070310C, s32)              // 0x50
#define g_vhRows      RE_GLOBAL(0x00703110, s32)              // 0x19
RE_VAR(0x00703118, InsaneBitmap *, g_vhBitmap);
RE_VAR_DEF(0x00703118, 0x4, InsaneBitmap *, g_vhBitmap);
#define g_vhCurX      RE_GLOBAL(0x0070311C, u32)
#define g_vhCurY      RE_GLOBAL(0x00703120, u32)
#define g_vhText      RE_ARRAY(0x00703124, char)              // vsprintf buffer
RE_VAR(0x0070350C, void *, g_vhParam);
RE_VAR_DEF(0x0070350C, 0x4, void *, g_vhParam);

RE_VAR(0x006458E8, void *[4], g_vhModuleTable);
RE_VAR(0x006458F8, void *[9], g_vhService);

RE_FUNC(0x0052EDE0, void, __cdecl, Bitmap_Clear, (InsaneBitmap *bm, u8 value));
RE_FUNC(0x0052EA80, void, __cdecl, Bitmap_Blit, (InsaneBitmap * dst, void *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette));
RE_FUNC(0x005A2DD0, int, __cdecl, VirtHerc_Vsprintf, (char *buf, const char *fmt, va_list args));

static void __cdecl VirtHerc_Advance(s32 newline, s32 wrap);

// @ 0x005b87d0  VirtHerc_Register
s32 __cdecl VirtHerc_Register(LecShareHost *host, void *param)
{
    g_vhHost = host;
    g_vhParam = param;
    host->Publish((char *)"LECMODULE=insane_virtherc", g_vhModuleTable);
    g_vhHost->Publish((char *)"VIRTHERC=insane", g_vhService);
    g_vhCols = 0x50;
    g_vhRows = 0x19;
    return 0;
}
RE_HOOK(0x005B87D0, VirtHerc_Register);

// @ 0x005b8825  VirtHerc_Unregister
void __cdecl VirtHerc_Unregister(void)
{
    g_vhHost->Unpublish("VIRTHERC=insane");
    g_vhHost->Unpublish("LECMODULE=insane_virtherc");
}
RE_HOOK(0x005B8825, VirtHerc_Unregister);

// @ 0x005b884b  VirtHerc_Startup
// Returns -1 without services, the bitmap Create result otherwise (nonzero = failed, nothing cleared).
s32 __cdecl VirtHerc_Startup(void)
{
    g_vhMemory = g_vhHost->Acquire("MEMORY.workspace", (const char *)g_vhParam);
    g_vhBitmapSvc = (BitmapVtbl *)g_vhHost->Acquire("BITMAP.storage", (const char *)g_vhParam);
    if (g_vhMemory == 0) {
        g_vhHost->Error("VirtHerc Module: Cannot allocate memory services.");
        return -1;
    }
    if (g_vhBitmapSvc == 0) {
        g_vhHost->Error("VirtHerc Module: Cannot allocate bitmap services.");
        return -1;
    }
    s32 result = g_vhBitmapSvc->Create(&g_vhBitmap, g_vhCols + 2, g_vhRows, 0);
    if (result == 0) {
        Bitmap_Clear(g_vhBitmap, 0x20);
        for (s32 row = 0; row < g_vhRows; row++)
            g_vhBitmap->bits[row * g_vhBitmap->pitch + g_vhBitmap->width - 2] = 0;
        g_vhCurX = 0;
        g_vhCurY = 0;
    }
    return result;
}
RE_HOOK(0x005B884B, VirtHerc_Startup);

// @ 0x005b8963  VirtHerc_Shutdown
void __cdecl VirtHerc_Shutdown(void)
{
    if (g_vhBitmap != 0)
        g_vhBitmapSvc->Free(&g_vhBitmap);
    g_vhHost->Release(g_vhMemory);
    g_vhHost->Release(g_vhBitmapSvc);
}
RE_HOOK(0x005B8963, VirtHerc_Shutdown);

// @ 0x005b89a6  VirtHerc_SetCursor  (service slot 0)
// Clamps with unsigned compares: a negative coordinate becomes the last column / row (the "negative -> 0"
// arm below is dead, as in the original).
void __cdecl VirtHerc_SetCursor(s32 x, s32 y)
{
    s32 cx;
    if ((u32)x > (u32)(g_vhBitmap->width - 3))
        cx = g_vhBitmap->width - 3;
    else
        cx = x & -(s32)!(x < 0);
    g_vhCurX = cx;
    s32 cy;
    if ((u32)y > (u32)(g_vhBitmap->height - 3))
        cy = g_vhBitmap->height - 3;
    else
        cy = y & -(s32)!(y < 0);
    g_vhCurY = cy;
}
RE_HOOK(0x005B89A6, VirtHerc_SetCursor);

// @ 0x005b8a24  VirtHerc_GetCursor  (slot 1)
void __cdecl VirtHerc_GetCursor(s32 *x, s32 *y)
{
    if (x)
        *x = g_vhCurX;
    if (y)
        *y = g_vhCurY;
}
RE_HOOK(0x005B8A24, VirtHerc_GetCursor);

// @ 0x005b8a4a  VirtHerc_PutChar  (slot 2): stores the character at the cursor and advances (with wrap).
void __cdecl VirtHerc_PutChar(s32 ch)
{
    g_vhBitmap->bits[g_vhBitmap->pitch * g_vhCurY + g_vhCurX] = (u8)ch;
    VirtHerc_Advance(0, 1);
}
RE_HOOK(0x005B8A4A, VirtHerc_PutChar);

// @ 0x005b8a7e  VirtHerc_Printf  (slot 3): printf into the screen; '\n' starts a new line, long lines wrap.
void __cdecl VirtHerc_Printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    VirtHerc_Vsprintf(g_vhText, fmt, args);
    va_end(args);
    s32 len = (s32)strlen(g_vhText);
    for (s32 i = 0; i < len; i++) {
        if (g_vhText[i] == '\n') {
            VirtHerc_Advance(1, 1);
        } else {
            g_vhBitmap->bits[g_vhBitmap->pitch * g_vhCurY + g_vhCurX] = g_vhText[i];
            VirtHerc_Advance(0, 1);
        }
    }
}
RE_HOOK(0x005B8A7E, VirtHerc_Printf);

// @ 0x005b8b28  VirtHerc_PrintfClip  (slot 4): the same without wrapping; stops at the end of the line
// (the character at the last usable column is stored, then the output ends). '\n' scrolls, no wrap.
void __cdecl VirtHerc_PrintfClip(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    VirtHerc_Vsprintf(g_vhText, fmt, args);
    va_end(args);
    s32 len = (s32)strlen(g_vhText);
    for (s32 i = 0; i < len; i++) {
        if (g_vhText[i] == '\n') {
            VirtHerc_Advance(1, 0);
        } else {
            g_vhBitmap->bits[g_vhBitmap->pitch * g_vhCurY + g_vhCurX] = g_vhText[i];
            if (g_vhCurX >= (u32)(g_vhBitmap->width - 3))
                return;
            VirtHerc_Advance(0, 0);
        }
    }
}
RE_HOOK(0x005B8B28, VirtHerc_PrintfClip);

// @ 0x005b8be8  VirtHerc_FillRect  (slot 5): fill characters of a rectangle (no clip rectangle).
void __cdecl VirtHerc_FillRect(s32 x, s32 y, s32 w, s32 h, s32 ch)
{
    Bitmap_FillRect(g_vhBitmap, 0, x, y, w, h, (s8)ch);
}
RE_HOOK(0x005B8BE8, VirtHerc_FillRect);

// @ 0x005b8c13  VirtHerc_GetRows  (slot 6)
s32 __cdecl VirtHerc_GetRows(void) { return g_vhBitmap->height; }
RE_HOOK(0x005B8C13, VirtHerc_GetRows);

// @ 0x005b8c20  VirtHerc_GetCols  (slot 7): bitmap width minus the two terminator columns
s32 __cdecl VirtHerc_GetCols(void) { return g_vhBitmap->width - 2; }
RE_HOOK(0x005B8C20, VirtHerc_GetCols);

// @ 0x005b8c30  VirtHerc_GetRowPtr  (slot 8): address of the text of one row
u8 *__cdecl VirtHerc_GetRowPtr(s32 row) { return g_vhBitmap->bits + row * g_vhBitmap->pitch; }
RE_HOOK(0x005B8C30, VirtHerc_GetRowPtr);

// @ 0x005b8c4b  VirtHerc_Advance (internal)
// newline == 0: step right; at the end of the line (x >= width - 2) either back off (wrap == 0) or fall
// through to the new line. New line: x = 0, y + 1; past the last row the screen scrolls up one row
// (blit onto itself at y = -1) and the last row is blanked.
static void __cdecl VirtHerc_Advance(s32 newline, s32 wrap)
{
    if (newline == 0) {
        g_vhCurX++;
        if (g_vhCurX < (u32)(g_vhBitmap->width - 2))
            return;
        if (wrap == 0) {
            g_vhCurX--;
            return;
        }
    }
    g_vhCurX = 0;
    g_vhCurY++;
    if (g_vhCurY < (u32)g_vhBitmap->height)
        return;
    g_vhCurY--;
    Bitmap_Blit(g_vhBitmap, 0, 0, -1, g_vhBitmap, 0);
    memset(g_vhBitmap->bits + g_vhBitmap->pitch * (g_vhBitmap->height - 1), 0x20, (u32)(g_vhBitmap->width - 2));
}
RE_HOOK(0x005B8C4B, VirtHerc_Advance);

RE_VAR_DATA(0x006458E8, 0x10, void *[4], g_vhModuleTable,
{
    (void*)VirtHerc_Register, (void*)VirtHerc_Unregister, (void*)VirtHerc_Startup, (void*)VirtHerc_Shutdown,
});

RE_VAR_DATA(0x006458F8, 0x24, void *[9], g_vhService,
{
    (void*)VirtHerc_SetCursor, (void*)VirtHerc_GetCursor, (void*)VirtHerc_PutChar, (void*)VirtHerc_Printf,
    (void*)VirtHerc_PrintfClip, (void*)VirtHerc_FillRect, (void*)VirtHerc_GetRows, (void*)VirtHerc_GetCols,
    (void*)VirtHerc_GetRowPtr,
});
