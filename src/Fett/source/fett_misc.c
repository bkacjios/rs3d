// Fett/source/*: script natives for strings (str_*), drawing (gra_*), records (dbs_*) and a few
// shell service wrappers. The interpreter passes their pointer arguments as full pointers (ClamiFunction.pointerArgs);
// it makes script values of returned pointers.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include <string.h>

#include "re/hook.h"
#include "Libs/insane/source/clami/script.h"
#include "Fett/source/fett.h"
RE_VAR(0x00708608, void* *, g_fettShell);
RE_VAR(0x00708610, void* *, g_animSvc_d);
RE_VAR(0x0070861C, void* *, g_videoSvc);
RE_VAR(0x0070862C, void* *, g_fettTextSvc);
typedef struct FettFileSvc FettFileSvc;
RE_VAR(0x00708644, FettFileSvc *, g_fettFile);
#define g_fettFile_slots RE_VIEW(void* *, g_fettFile)
RE_VAR(0x0070864C, void* *, g_inputSvc_m);

RE_FUNC(0x005A24A0, int, __cdecl, Crt_Sscanf, (const char *buf, const char *fmt, ...));
RE_FUNC(0x005A2B90, int, __cdecl, Crt_Toupper, (int c));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x0050306E, void, __cdecl, FettDirty_AddXYWH, (s32 x, s32 y, s32 w, s32 h));
RE_FUNC(0x00504700, s32, __cdecl, dbs_RecordSeek, (void *rec, s32 index, s32 mode));
RE_FUNC(0x00531F90, void, __cdecl, Bitmap_FrameRect,
        (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
RE_FUNC(0x005309E0, void, __cdecl, Bitmap_DrawLine,
        (InsaneBitmap * bm, InsaneRect *clip, s32 x1, s32 y1, s32 x2, s32 y2, u32 color));
RE_FUNC(0x00530830, void, __cdecl, Bitmap_FillRect,
        (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color));
RE_FUNC(0x00532030, void, __cdecl, Bitmap_FillRectBlend,
        (InsaneBitmap * bm, InsaneRect *clip, s32 x, s32 y, s32 w, s32 h, u32 color, u32 alpha));

typedef s32(__cdecl * SvcFn)(...);   // any cdecl service slot
#define g_fettDiskMessage RE_ARRAY(0x00619860, char)   // text up to 199 characters; "Please Insert Disk %d.\nPress any key to continue, ESC to quit." at the start
#define k_strLongFmt      RE_ARRAY(0x00619CA0, char)   // "%ld"
#define k_strHexLongFmt   RE_ARRAY(0x00619CA4, char)   // "%lx"

// ---- str_*: text scanning natives (the text pointer comes back advanced) ---------------------------
typedef signed char schar;
static inline bool IsBlank(schar c) { return c == ' ' || c == '\t'; }
// "Space" for the scanners: 1..0x20 (a signed char test: bytes >= 0x80 are not space)
static inline bool IsSpace(schar c) { return c > 0 && c < '!'; }
static inline bool IsWord(schar c) { return c < 0 || c > ' '; }

// 00505307: skips leading blanks, then n whitespace separated tokens.
char *__cdecl str_SkipTokens(const char *text, s32 n)
{
    const schar *p = (const schar *)text;
    while (IsBlank(*p))
        p++;
    while (n != 0) {
        n--;
        while (IsBlank(*p))
            p++;
        while (*p != 0 && !IsBlank(*p))
            p++;
    }
    return (char *)p;
}
RE_HOOK(0x00505307, str_SkipTokens);

// 0050538e / 005053f4: sscanf one number (formats at 0x619ca0 / 0x619ca4) into *out, then step past
// the token and the white space before it.
char *__cdecl str_ReadLong(const char *text, s32 *out)
{
    const schar *p = (const schar *)text;
    *out = 0;
    Crt_Sscanf(text, k_strLongFmt, out);
    while (IsSpace(*p))
        p++;
    while (IsWord(*p))
        p++;
    return (char *)p;
}
RE_HOOK(0x0050538E, str_ReadLong);

char *__cdecl str_ReadHexLong(const char *text, s32 *out)
{
    const schar *p = (const schar *)text;
    *out = 0;
    Crt_Sscanf(text, k_strHexLongFmt, out);
    while (IsSpace(*p))
        p++;
    while (IsWord(*p))
        p++;
    return (char *)p;
}
RE_HOOK(0x005053F4, str_ReadHexLong);

// 0050545a: copies the next token (at most max-1 characters) into dst.
char *__cdecl str_ReadToken(const char *text, char *dst, s32 max)
{
    const schar *p = (const schar *)text;
    char *d = dst;
    while (IsSpace(*p))
        p++;
    if (max > 0) {
        while (IsWord(*p) && --max != 0)
            *d++ = *p++;
        *d = 0;
    }
    return (char *)p;
}
RE_HOOK(0x0050545A, str_ReadToken);

// 005054db: copies the rest of the line (control characters end it), then skips the line break.
char *__cdecl str_ReadLine(const char *text, char *dst, s32 max)
{
    const schar *p = (const schar *)text;
    char *d = dst;
    if (max > 0) {
        while ((*p < 0 || *p > 0x1f) && --max != 0)
            *d++ = *p++;
        while (*p > 0 && *p < ' ')
            p++;
        *d = 0;
    }
    return (char *)p;
}
RE_HOOK(0x005054DB, str_ReadLine);

// 00505553: skips n lines (LF, CR or CRLF terminated).
char *__cdecl str_SkipLines(const char *text, s32 n)
{
    const schar *p = (const schar *)text;
    while (n != 0) {
        n--;
        while (*p != 0 && *p != '\n' && *p != '\r')
            p++;
        while (*p == '\n' || *p == '\r')
            p++;
    }
    return (char *)p;
}
RE_HOOK(0x00505553, str_SkipLines);

// 00503e74: case insensitive strstr; returns the match pointer or 0. An empty needle matches at once
// (unless the text is empty).
char *__cdecl FettApi_strstri(const char *text, const char *needle)
{
    s32 len = (s32)strlen(needle);
    const char *t = text;
    const char *n = needle;
    for (; *t != 0; t++) {
        s32 i = 0;
        for (;; i++) {
            if (i >= len)
                return (char *)t;
            if (Crt_Toupper(t[i]) != Crt_Toupper(n[i]))
                break;
        }
    }
    return 0;
}
RE_HOOK(0x00503E74, FettApi_strstri);

// ---- gra_*: drawing natives. ctx->user points at { InsaneBitmap *target; InsaneRect *clip; }. -------
typedef struct FettDrawTarget {
    InsaneBitmap *bitmap;
    InsaneRect *clip;
} FettDrawTarget;

s32 __cdecl gra_DrawRect(ClamiNativeCtx *ctx, s32 x, s32 y, s32 w, s32 h, s32 color)   // 00503b18
{
    FettDrawTarget *t = (FettDrawTarget *)ctx->user;
    FettDirty_AddXYWH(x, y, w, h);
    Bitmap_FrameRect(t->bitmap, t->clip, x, y, w, h, (u32)color);
    return 0;
}
RE_HOOK(0x00503B18, gra_DrawRect);

s32 __cdecl gra_DrawBox(ClamiNativeCtx *ctx, s32 x, s32 y, s32 w, s32 h, s32 color)   // 00503c86
{
    FettDrawTarget *t = (FettDrawTarget *)ctx->user;
    FettDirty_AddXYWH(x, y, w, h);
    Bitmap_FillRect(t->bitmap, t->clip, x, y, w, h, (u32)color);
    return 0;
}
RE_HOOK(0x00503C86, gra_DrawBox);

s32 __cdecl gra_DrawBoxAlpha(ClamiNativeCtx *ctx, s32 x, s32 y, s32 w, s32 h, s32 color, s32 alpha)   // 00503cd2
{
    FettDrawTarget *t = (FettDrawTarget *)ctx->user;
    FettDirty_AddXYWH(x, y, w, h);
    Bitmap_FillRectBlend(t->bitmap, t->clip, x, y, w, h, (u32)color, (u32)alpha);
    return 0;
}
RE_HOOK(0x00503CD2, gra_DrawBoxAlpha);

// 00503b64: script native gra_DrawRectAlpha: a one pixel blended frame (four edges), then a plain frame.
s32 __cdecl gra_DrawRectAlpha(ClamiNativeCtx *ctx, s32 x, s32 y, s32 w, s32 h, s32 color, s32 alpha)
{
    FettDrawTarget *t = (FettDrawTarget *)ctx->user;
    FettDirty_AddXYWH(x, y, w, h);
    Bitmap_FillRectBlend(t->bitmap, t->clip, x, y, w, 1, (u32)color, (u32)alpha);
    Bitmap_FillRectBlend(t->bitmap, t->clip, x, y + h - 1, w, 1, (u32)color, (u32)alpha);
    Bitmap_FillRectBlend(t->bitmap, t->clip, x, y + 1, 1, h - 2, (u32)color, (u32)alpha);
    Bitmap_FillRectBlend(t->bitmap, t->clip, x + w - 1, y + 1, 1, h - 2, (u32)color, (u32)alpha);
    Bitmap_FrameRect(t->bitmap, t->clip, x, y, w, h, (u32)color);
    return 0;
}
RE_HOOK(0x00503B64, gra_DrawRectAlpha);

// 00503d22: script native gra_DrawLine: the bounding box becomes dirty.
s32 __cdecl gra_DrawLine(ClamiNativeCtx *ctx, s32 x1, s32 y1, s32 x2, s32 y2, s32 color)
{
    FettDrawTarget *t = (FettDrawTarget *)ctx->user;
    s32 dy = y1 - y2 < 0 ? -(y1 - y2) : y1 - y2;
    s32 dx = x1 - x2 < 0 ? -(x1 - x2) : x1 - x2;
    s32 top = y1 < y2 ? y1 : y2;
    s32 left = x1 < x2 ? x1 : x2;
    FettDirty_AddXYWH(left, top, dx + 1, dy + 1);
    Bitmap_DrawLine(t->bitmap, t->clip, x1, y1, x2, y2, (u32)color);
    return 0;
}
RE_HOOK(0x00503D22, gra_DrawLine);

// 00503ded: formatted text through the text service (0x70862c slot 7). The original forwards 12 stack
// words after ctx unchanged (a1 is the y position; the rest are the format string and its arguments),
// then marks the rows it drew (y .. returned bottom) dirty across the bitmap width.
s32 __cdecl gra_XYPrintf(ClamiNativeCtx *ctx, s32 a0, s32 a1, s32 a2, s32 a3, s32 a4, const char *a5, uintptr_t a6,
                         uintptr_t a7, uintptr_t a8, uintptr_t a9, uintptr_t a10, uintptr_t a11)
{
    FettDrawTarget *t = (FettDrawTarget *)ctx->user;
    s32 bottom = ((SvcFn)g_fettTextSvc[7])((void *)(intptr_t)-1, t->bitmap, t->clip, a0, a1, a2, a3, a4, t->clip,
                                                            a5, a6, a7, a8, a9, a10, a11);
    FettDirty_AddXYWH(0, a1, t->bitmap->width, bottom - a1 + 1);
    return 0;
}
RE_HOOK(0x00503DED, gra_XYPrintf);

// ---- records and shell services -----------------------------------------------------------------
// 00504bcc: size in bytes of the current record: seeks to the next record and measures with FILE
// service tell / seek on its file, restores position and cursor.
s32 __cdecl dbs_RecordSize(void *rec)
{
    FettDb *r = (FettDb *)rec;
    void **file = g_fettFile_slots;
    s32 start = ((SvcFn)file[4])(r->file);
    s32 cursor = r->cursor;
    dbs_RecordSeek(r, 1, 1);
    s32 end = ((SvcFn)file[4])(r->file);
    ((SvcFn)file[5])(r->file, start, 0);
    r->cursor = cursor;
    return end - start;
}
RE_HOOK(0x00504BCC, dbs_RecordSize);

// 0050376f: sets the "Please Insert Disk %d. Press any key" text (buffer at 0x619860).
void __cdecl wor_SetDiskMessage(const char *text)
{
    if (text && strlen(text) < 200)
        Crt_Strcpy(g_fettDiskMessage, text);
}
RE_HOOK(0x0050376F, wor_SetDiskMessage);

// 0050386a: script native GetTicks: TIMER service +0x18 (PIT counts) in about 1/100 s... divided by 0x2e9b.
s32 __cdecl FettApi_GetTicks(void)
{
    s32 t = ((SvcFn)g_fettShell[6])();
    return t / 0x2e9b;
}
RE_HOOK(0x0050386A, FettApi_GetTicks);

// 00503a34: copies the shell screen to a destination bitmap (VIDEO service +8) with the saved geometry
// at 0x6a6ac0/4.
s32 __cdecl FettDb_Fn503a34(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src)
{
    (void)dst; (void)x; (void)y;
    ((SvcFn)g_videoSvc[2])(src, g_animPlayX, g_animPlayY, clip);
    return 0;
}
RE_HOOK(0x00503A34, FettDb_Fn503a34);

// 005039a9: pause screen helper: ESC (0x1b) notifies service 0x708610 slot 7; SPACE waits for a key
// release then a key press (polling the TIMER service, slot 5, with 0x9b5c) and notifies slot 11.
s32 __cdecl FettDb_Fn5039a9(void *player)
{
    void **keys = g_inputSvc_m;
    void **timer = g_fettShell;
    void **disp = g_animSvc_d;
    s32 key = ((SvcFn)keys[0])(1);
    if (key == 0x1b)
        ((SvcFn)disp[7])(player);
    if (key == 0x20) {
        while (((SvcFn)keys[0])(1) != 0)
            ((SvcFn)timer[5])(0x9b5c);
        while (((SvcFn)keys[0])(1) == 0)
            ((SvcFn)timer[5])(0x9b5c);
        ((SvcFn)disp[11])(player);
    }
    return 0;
}
RE_HOOK(0x005039A9, FettDb_Fn5039a9);
