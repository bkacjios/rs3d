// Shared helpers of the Fett class sources (O_*.c): service tables and the common shape of the
// Create / Destroy / WriteScript functions. Included by the O_*.c files only.
#pragma once
#include <string.h>

#include "re/hook.h"
#include "Fett/source/fett.h"

#define STR(a) ((char *)(a))
#define FIELD(o, off) (*(s32 *)((u8 *)(o) + (off)))
#define FPTR(o, off) ((s32 *)((u8 *)(o) + (off)))   // address of the int at +off
#define FCHARS(o, off) ((char *)((u8 *)(o) + (off)))   // address of the text at +off

typedef struct FettMemSvc {   // MEMORY service (0x708658)
    void *(*Alloc)(u32 size, const char *file, s32 line);
    void (*Free)(void *p, const char *file, s32 line);
} FettMemSvc;

typedef struct FettFileSvc {   // FILE service (0x708644)
    void *slots0_2[3];                                         // +0 open, +4 close, +8 read
    s32 (*Write)(void *file, const void *buf, s32 n);          // +0x0c
    s32 (*Tell)(void *file);                                   // +0x10
    s32 (*Seek)(void *file, s32 pos, s32 whence);               // +0x14
    void *slots6_7[2];
    char *(*Gets)(void *file, char *buf, s32 n);               // +0x20 reads one line
    void *slot9;
    s32 (*Printf)(void *file, const char *fmt, ...);           // +0x28
} FettFileSvc;

#define g_fettMem RE_GLOBAL(0x00708658, FettMemSvc *)
#define g_fettFile RE_GLOBAL(0x00708644, FettFileSvc *)

RE_FUNC(0x00550950, void, __cdecl, Insane_ErrorPrintf, (const char *fmt, ...));
RE_FUNC(0x005A24A0, int, __cdecl, Crt_Sscanf, (const char *buf, const char *fmt, ...));
RE_FUNC(0x0059EC20, char *, __cdecl, Crt_Strcat, (char *dst, const char *src));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
s32 __cdecl str_SkipTokens(s32 text, s32 n);   // fett_misc.c; also the line parser of the ReadScript functions
RE_FUNC(0x00505220, s32, __cdecl, FettDb_ReadRecordRef, (void *out, const char *text));   // copies/looks up a record reference

// Allocates and zeroes an object of `size` bytes (vtbl slot 1). Returns 0 and stores it in *out, or -1.
static inline s32 FettClassAlloc(FettObject **out, u32 size, u32 fileStr, s32 line)
{
    *out = g_fettMem->Alloc(size, STR(fileStr), line);
    if (*out == 0)
        return -1;
    memset(*out, 0, size);
    return 0;
}

// Writes `indent` single spaces (the string at 0x615160 etc.) into buf.
static inline void FettClassIndent(char *buf, s32 indent, const char *space)
{
    buf[0] = 0;
    for (s32 i = 0; i < indent; i++)
        Crt_Strcat(buf, space);
}

static inline char *FettSkipTokens(char *line, s32 n)
{
    return (char *)str_SkipTokens((s32)line, n);
}

// Helpers of the Draw slots (not decompiled yet): rectangle clip, object shade fill and editor selection frame.
// Shade / frame: (object, destination bitmap, clip rectangle, x, y, w, h, alpha 0..255).
RE_FUNC(0x005507E3, s32, __cdecl, Fett_RectIntersect, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));
RE_FUNC(0x004F09A7, void, __cdecl, Fett_DrawShade,
        (FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 alpha));
RE_FUNC(0x004F0C44, void, __cdecl, Fett_DrawEditorFrame,
        (FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 alpha));
#define g_fettTextSvc RE_GLOBAL(0x0070862C, void **)   // text service: [2] width, [3] height, [6] draw text (10 args)
// [6](font -1 = current, dst, clip, x, y, ?, ?, 0x40, 0, text): draws `text` with its vertical centre at y
typedef void(__cdecl *FettDrawTextFn)(s32 font, InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, s32 a, s32 b, s32 c, s32 d,
                                      const char *text);
