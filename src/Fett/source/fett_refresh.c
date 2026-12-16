// Fett/source/fett_refresh.c: Refresh class slots (vtbl slot 8) of the Fett classes, read from the disassembly.
// Field offsets are into the object. Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf_r, (char *dst, const char *fmt, ...));
RE_FUNC(0x004F39CC, void, __cdecl, FettAnim_StopModule, (void));
#define g_fettAnimSvc RE_GLOBAL(0x00708610, void **)   // slot 1 opens an animation, slot 5 releases a handle

typedef s32(__cdecl *AnimOpenFn)(void *handle, const char *path, s32 frame, s32 w, s32 h, s32 flag);

// 004f30fc: reopens the animation file "dir name" (+0x2e8 / +0x3b0) at frame +0x3f0 (1 when 0).
void __cdecl FettAnim_Refresh(FettObject *obj, s32 force)
{
    char path[0x108];
    if (FIELD(obj, 0x3fc) != 0)
        ((void(__cdecl *)(void *))g_fettAnimSvc[0x14 / 4])((u8 *)obj + 0x3fc);
    FettAnim_StopModule();
    if (FCHARS(obj, 0x3b0)[0] != 0) {
        Crt_Sprintf_r(path, STR(RE_ADDR(0x0060F040)), FCHARS(obj, 0x2e8), FCHARS(obj, 0x3b0));
        s32 frame = FIELD(obj, 0x3f0) != 0 ? FIELD(obj, 0x3f0) : 1;
        if (((AnimOpenFn)g_fettAnimSvc[1])((u8 *)obj + 0x3fc, path, frame, FIELD(obj, 0x410), FIELD(obj, 0x40c), 0xc) == 0) {
            FIELD(obj, 0x418) = 0;
            if ((FIELD(obj, 0x3f8) & 2) == 0)
                FettAnim_StopModule();
        }
    }
    FIELD(obj, 0x414) = 0;
}
RE_HOOK(0x004F30FC, FettAnim_Refresh);

// ---- SCROLL -------------------------------------------------------------------------------------------
// Fields: flags +0x9bc (4 = scroll bar on the left, 8 = no scroll bar), font +0x9b8, visible rows +0x9c0,
// total rows +0x9c4, row height +0x9c8, margins +0x9cc top / +0x9d0 bottom / +0x9d4 left / +0x9d8 right,
// extra row spacing +0x9dc, database +0x9e0, first visible row +0xb04, list rectangle +0xb08, scroll bar window +0xb18.
RE_FUNC(0x00504158, void *, __cdecl, dbs_DatabaseOpen_r, (const char *dir, const char *name));
RE_FUNC(0x00504B3F, s32, __cdecl, dbs_RecordCount_r, (void *db));
RE_FUNC(0x004F4538, void, __cdecl, FettScroll_UpdateItems, (FettObject *obj));
RE_FUNC(0x004EAF35, void, __cdecl, Fett_RunFrameDrawFirst_r, (s32 a));

#define g_textSvc_r RE_GLOBAL(0x0070862C, void **)
#define g_guiSvc_r RE_GLOBAL(0x00708640, void **)

// 004f4487: scroll bar callback (msg 5 = position changed to `pos`).
s32 __cdecl FettScroll_BarEvent(void *win, s32 msg, s32 what, s32 userObj, s32 pos)
{
    FettObject *obj = (FettObject *)userObj;
    if (msg == 5) {
        if (what == 7 || FIELD(obj, 0xb04) == pos) {
            Fett_RunFrameDrawFirst_r(0);
        } else {
            FIELD(obj, 0xb04) = pos;
            FettScroll_UpdateItems(obj);
            FIELD(obj, 0xb1c) = 0;
            if (what == 0x1f || what == 0x20)
                Fett_RunFrameDrawFirst_r(0);
            if ((FIELD(obj, 0x98) & 0x10) != 0 && FIELD(obj, 0x9c) != 0)
                ((void(__cdecl *)(s32, s32))RE_GLOBAL(0x0070865C, void **)[0x24 / 4])(FIELD(obj, 0x9c), 0);
        }
    }
    return 0;
}
RE_HOOK(0x004F4487, FettScroll_BarEvent);

// 004f4042: recomputes the list rectangle, the visible row count and the scroll bar.
void __cdecl FettScroll_Refresh(FettObject *obj, s32 force)
{
    char text[12];
    FIELD(obj, 0x98) |= 0x20;
    memcpy((u8 *)obj + 0xb08, (u8 *)obj + 0x34, 16);
    FIELD(obj, 0xb08) += FIELD(obj, 0x9d4);
    FIELD(obj, 0xb0c) += FIELD(obj, 0x9cc);
    FIELD(obj, 0xb10) -= FIELD(obj, 0x9d4) + FIELD(obj, 0x9d8);
    FIELD(obj, 0xb14) -= FIELD(obj, 0x9cc) + FIELD(obj, 0x9d0);
    if ((FIELD(obj, 0x9bc) & 4) == 0) {
        FIELD(obj, 0xb10) -= 0x14;
        if ((FIELD(obj, 0x9bc) & 4) != 0)
            FIELD(obj, 0xb08) += 0x14;
    }
    Crt_Sprintf_r(text, STR(RE_ADDR(0x00610E74)), FIELD(obj, 0x9b8));
    FIELD(obj, 0x9c8) = ((s32(__cdecl *)(s32, const char *))g_textSvc_r[3])(-1, text) + FIELD(obj, 0x9dc);
    FIELD(obj, 0x9c0) = FIELD(obj, 0xb14) / FIELD(obj, 0x9c8);
    FIELD(obj, 0x9c0) = FIELD(obj, 0x9c0) > 500 ? 500 : (FIELD(obj, 0x9c0) < 1 ? 1 : FIELD(obj, 0x9c0));

    if (FIELD(obj, 0x9e0) == 0)
        FIELD(obj, 0x9e0) = (s32)dbs_DatabaseOpen_r(FCHARS(obj, 0x9ec), FCHARS(obj, 0xab4));
    if (FIELD(obj, 0x9e0) != 0)
        FIELD(obj, 0x9c4) = dbs_RecordCount_r((void *)FIELD(obj, 0x9e0));

    s32 lastFirst = FIELD(obj, 0x9c4) - FIELD(obj, 0x9c0) < 0 ? 0 : FIELD(obj, 0x9c4) - FIELD(obj, 0x9c0);
    if (FIELD(obj, 0xb04) > lastFirst)
        FIELD(obj, 0xb04) = lastFirst;
    else
        FIELD(obj, 0xb04) = FIELD(obj, 0xb04) < 0 ? 0 : FIELD(obj, 0xb04);
    FettScroll_UpdateItems(obj);

    s32 oldBar = FIELD(obj, 0xb18);
    FIELD(obj, 0xb18) = 0;
    if ((FIELD(obj, 0x9bc) & 8) == 0) {
        s32 range = FIELD(obj, 0x9c0) > FIELD(obj, 0x9c4) ? FIELD(obj, 0x9c0) : FIELD(obj, 0x9c4);
        s32 maxFirst = FIELD(obj, 0x9c4) - FIELD(obj, 0x9c0) < 0 ? 0 : FIELD(obj, 0x9c4) - FIELD(obj, 0x9c0);
        s32 barX = (FIELD(obj, 0x9bc) & 4) ? FIELD(obj, 0x34) + FIELD(obj, 0x9d4)
                                           : FIELD(obj, 0x34) + FIELD(obj, 0x3c) - FIELD(obj, 0x9d8) - 0xf;
        ((void(__cdecl *)(s32 *, s32, s32, s32, s32, s32, s32, void *, FettObject *, s32, s32, s32, s32, s32, s32, s32))
             g_guiSvc_r[0x6c / 4])(FPTR(obj, 0xb18), 0x29, 0, barX, FIELD(obj, 0xb0c), 0xf, FIELD(obj, 0xb14),
                                   (void *)FettScroll_BarEvent, obj, 0, 0, FIELD(obj, 0xb04), maxFirst,
                                   FIELD(obj, 0x9c0), range, 1);
        if (FIELD(obj, 0xb18) != 0)
            ((void(__cdecl *)(s32, s32, s32))g_guiSvc_r[0x3c / 4])(FIELD(obj, 0xb18), 0, 0);
    }
    if (oldBar != 0)
        ((void(__cdecl *)(s32 *))g_guiSvc_r[0x1c / 4])(&oldBar);
    FIELD(obj, 0xb1c) = 0;
}
RE_HOOK(0x004F4042, FettScroll_Refresh);

// ---- RADIO ----------------------------------------------------------------------------------------------
// Texts: +0x1e0 / +0x1f5 (captions), +0x20c multi-line text; line starts at +0x238[n], lengths at +0x288[n],
// count +0x234 (at most 20); +0x22c, +0x230 measured sizes.
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_r, (const char *s));
typedef s32(__cdecl *TextMeasureFn)(s32 font, const char *text);
typedef s32(__cdecl *TextMeasureNFn)(s32 font, const char *text, s32 n);
#define TEXT_HEIGHT(s) ((TextMeasureFn)g_textSvc_r[3])(-1, (s))
#define TEXT_WIDTH(s) ((TextMeasureFn)g_textSvc_r[2])(-1, (s))

// 004fa28a: measures the captions and the multi-line text, lays out the check boxes and label areas.
void __cdecl FettRadio_Refresh(FettObject *obj, s32 force)
{
    FIELD(obj, 0x98) = (FIELD(obj, 0x98) & ~8) | 0x10 | 2;
    FIELD(obj, 0x234) = 0;
    s32 h1 = TEXT_HEIGHT(FCHARS(obj, 0x1e0)), h2 = TEXT_HEIGHT(FCHARS(obj, 0x1f5));
    FIELD(obj, 0x22c) = h1 > h2 ? h1 : h2;

    s32 len = 0;
    if (FIELD(obj, 0x20c) != 0)
        len = Crt_Strlen_r((const char *)FIELD(obj, 0x20c));
    if (len != 0) {
        const char *text = (const char *)FIELD(obj, 0x20c);
        s32 start = 0;
        for (s32 j = 0; j < len; j++) {
            if (text[j + 1] == 0xa || text[j + 1] == 0xd) {
                if (text[j] != 0xa && text[j] != 0xd) {
                    FIELD(obj, 0x238 + FIELD(obj, 0x234) * 4) = start;
                    FIELD(obj, 0x288 + FIELD(obj, 0x234) * 4) = j - start + 1;
                    FIELD(obj, 0x234)++;
                    s32 w = ((TextMeasureNFn)g_textSvc_r[5])(-1, text + start, j - start + 1);
                    if (w > FIELD(obj, 0x22c))
                        FIELD(obj, 0x22c) = w;
                    if (FIELD(obj, 0x234) >= 0x14)
                        break;
                }
                start = j + 2;
            }
        }
    } else {
        FIELD(obj, 0x234) = 1;
        FIELD(obj, 0x22c) = 0xc;
    }
    s32 w1 = TEXT_WIDTH(FCHARS(obj, 0x1e0)), w2 = TEXT_WIDTH(FCHARS(obj, 0x1f5));
    FIELD(obj, 0x230) = w1 > w2 ? w1 : w2;
    FIELD(obj, 0x44) = FIELD(obj, 0x34);
    FIELD(obj, 0x48) = FIELD(obj, 0x38);
    FIELD(obj, 0x4c) = FIELD(obj, 0x34) + FIELD(obj, 0x230) + 0xe;
    FIELD(obj, 0x50) = FIELD(obj, 0x38);
    FIELD(obj, 0x54) = FIELD(obj, 0x34) + FIELD(obj, 0x230) + 0xe;
    FIELD(obj, 0x58) = FIELD(obj, 0x38) + FIELD(obj, 0x40);
    FIELD(obj, 0x5c) = FIELD(obj, 0x34);
    FIELD(obj, 0x60) = FIELD(obj, 0x38) + FIELD(obj, 0x40);
    FIELD(obj, 0x2d8) = 0;
}
RE_HOOK(0x004FA28A, FettRadio_Refresh);
