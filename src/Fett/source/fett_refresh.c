// Fett/source/fett_refresh.c: Refresh class slots (vtbl slot 8) of the Fett classes, read from the disassembly.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "O_anim.h"
#include "O_radio.h"
#include "O_scroll.h"

RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf_r, (char *dst, const char *fmt, ...));
RE_FUNC(0x004F39CC, void, __cdecl, FettAnim_StopModule, (void));
RE_VAR(0x00708610, void* *, g_animSvc_d);  // slot 1 opens an animation, slot 5 releases a handle
RE_VAR(0x0070865C, void* *, g_fettScript);

typedef s32(__cdecl *AnimOpenFn)(void *handle, const char *path, s32 frame, s32 w, s32 h, s32 flag);

// 004f30fc: reopens the animation file "dir name" at frame `frameRate` (1 when 0).
void __cdecl FettAnim_Refresh(FettObject *obj, s32 force)
{
    FettAnim *self = (FettAnim *)obj;
    char path[0x108];
    if (self->player != 0)
        ((void(__cdecl *)(void *))g_animSvc_d[0x14 / 4])(&self->player);
    FettAnim_StopModule();
    if (self->file[0] != 0) {
        Crt_Sprintf_r(path, STR(RE_ADDR(0x0060F040)), self->dir, self->file);
        s32 frame = self->frameRate != 0 ? self->frameRate : 1;
        if (((AnimOpenFn)g_animSvc_d[1])(&self->player, path, frame, self->spoolSize, self->maxFrameSize, 0xc) == 0) {
            self->finished = 0;
            if ((self->options & 2) == 0)
                FettAnim_StopModule();
        }
    }
    self->laidOut = 0;
}
RE_HOOK(0x004F30FC, FettAnim_Refresh);

// ---- SCROLL -------------------------------------------------------------------------------------------
RE_FUNC(0x00504158, void *, __cdecl, dbs_DatabaseOpen_r, (const char *dir, const char *name));
RE_FUNC(0x00504B3F, s32, __cdecl, dbs_RecordCount_r, (void *db));
RE_FUNC(0x004F4538, void, __cdecl, FettScroll_UpdateItems, (FettObject *obj));
RE_FUNC(0x004EAF35, void, __cdecl, Fett_RunFrameDrawFirst_r, (s32 a));

#define g_guiSvc_r RE_VIEW(void* *, g_fettGui)

// 004f4487: scroll bar callback (msg 5 = position changed to `pos`).
s32 __cdecl FettScroll_BarEvent(void *win, s32 msg, s32 what, FettObject *obj, s32 pos)
{
    FettScroll *self = (FettScroll *)obj;
    if (msg == 5) {
        if (what == 7 || self->firstRow == pos) {
            Fett_RunFrameDrawFirst_r(0);
        } else {
            self->firstRow = pos;
            FettScroll_UpdateItems(obj);
            self->laidOut = 0;
            if (what == 0x1f || what == 0x20)
                Fett_RunFrameDrawFirst_r(0);
            if ((obj->flags & 0x10) != 0 && obj->code != 0)
                ((void(__cdecl *)(void *, s32))g_fettScript[0x24 / 4])(obj->code, 0);
        }
    }
    return 0;
}
RE_HOOK(0x004F4487, FettScroll_BarEvent);

// 004f4042: recomputes the list rectangle, the visible row count and the scroll bar.
void __cdecl FettScroll_Refresh(FettObject *obj, s32 force)
{
    FettScroll *self = (FettScroll *)obj;
    char text[12];
    obj->flags |= 0x20;
    self->listRect = obj->rect;
    self->listRect.x += self->marginLeft;
    self->listRect.y += self->marginTop;
    self->listRect.w -= self->marginLeft + self->marginRight;
    self->listRect.h -= self->marginTop + self->marginBottom;
    if ((self->options & 4) == 0) {
        self->listRect.w -= 0x14;
        if ((self->options & 4) != 0)
            self->listRect.x += 0x14;
    }
    Crt_Sprintf_r(text, STR(RE_ADDR(0x00610E74)), self->fontNumber);
    self->rowHeight = ((s32(__cdecl *)(void *, const char *))g_fettTextSvc[3])(FETT_CURRENT_FONT, text) + self->rowGap;
    self->visibleRows = self->listRect.h / self->rowHeight;
    self->visibleRows = self->visibleRows > 500 ? 500 : (self->visibleRows < 1 ? 1 : self->visibleRows);

    if (self->db == 0)
        self->db = dbs_DatabaseOpen_r(self->dbDir, self->dbName);
    if (self->db != 0)
        self->recordCount = dbs_RecordCount_r(self->db);

    s32 lastFirst = self->recordCount - self->visibleRows < 0 ? 0 : self->recordCount - self->visibleRows;
    if (self->firstRow > lastFirst)
        self->firstRow = lastFirst;
    else
        self->firstRow = self->firstRow < 0 ? 0 : self->firstRow;
    FettScroll_UpdateItems(obj);

    void *oldBar = self->bar;
    self->bar = 0;
    if ((self->options & 8) == 0) {
        s32 range = self->visibleRows > self->recordCount ? self->visibleRows : self->recordCount;
        s32 maxFirst = self->recordCount - self->visibleRows < 0 ? 0 : self->recordCount - self->visibleRows;
        s32 barX = (self->options & 4) ? obj->rect.x + self->marginLeft
                                           : obj->rect.x + obj->rect.w - self->marginRight - 0xf;
        ((void(__cdecl *)(void **, s32, void *, s32, s32, s32, s32, void *, FettObject *, s32, void *, s32, s32, s32, s32, s32))
             g_guiSvc_r[0x6c / 4])(&self->bar, 0x29, 0, barX, self->listRect.y, 0xf, self->listRect.h,
                                   (void *)FettScroll_BarEvent, obj, 0, 0, self->firstRow, maxFirst,
                                   self->visibleRows, range, 1);
        if (self->bar != 0)
            g_fettGui->WinInvalidate(self->bar, 0, 0);
    }
    if (oldBar != 0)
        g_fettGui->WinDestroy(&oldBar);
    self->laidOut = 0;
}
RE_HOOK(0x004F4042, FettScroll_Refresh);

// ---- RADIO ----------------------------------------------------------------------------------------------
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_r, (const char *s));
typedef s32(__cdecl *TextMeasureFn)(void *font, const char *text);
typedef s32(__cdecl *TextMeasureNFn)(void *font, const char *text, s32 n);
#define TEXT_HEIGHT(s) ((TextMeasureFn)g_fettTextSvc[3])(FETT_CURRENT_FONT, (s))
#define TEXT_WIDTH(s) ((TextMeasureFn)g_fettTextSvc[2])(FETT_CURRENT_FONT, (s))

// 004fa28a: measures the captions and the multi-line text, lays out the check boxes and label areas.
void __cdecl FettRadio_Refresh(FettObject *obj, s32 force)
{
    FettRadio *self = (FettRadio *)obj;
    obj->flags = (obj->flags & ~8) | 0x10 | 2;
    self->lineCount = 0;
    s32 h1 = TEXT_HEIGHT(self->onText), h2 = TEXT_HEIGHT(self->offText);
    self->lineHeight = h1 > h2 ? h1 : h2;

    s32 len = 0;
    if (self->text != 0)
        len = Crt_Strlen_r(self->text);
    if (len != 0) {
        const char *text = self->text;
        s32 start = 0;
        for (s32 j = 0; j < len; j++) {
            if (text[j + 1] == 0xa || text[j + 1] == 0xd) {
                if (text[j] != 0xa && text[j] != 0xd) {
                    self->lineStart[self->lineCount] = start;
                    self->lineLength[self->lineCount] = j - start + 1;
                    self->lineCount++;
                    s32 w = ((TextMeasureNFn)g_fettTextSvc[5])(FETT_CURRENT_FONT, text + start, j - start + 1);
                    if (w > self->lineHeight)
                        self->lineHeight = w;
                    if (self->lineCount >= 0x14)
                        break;
                }
                start = j + 2;
            }
        }
    } else {
        self->lineCount = 1;
        self->lineHeight = 0xc;
    }
    s32 w1 = TEXT_WIDTH(self->onText), w2 = TEXT_WIDTH(self->offText);
    self->captionWidth = w1 > w2 ? w1 : w2;
    obj->anchors[0][0] = obj->rect.x;
    obj->anchors[0][1] = obj->rect.y;
    obj->anchors[1][0] = obj->rect.x + self->captionWidth + 0xe;
    obj->anchors[1][1] = obj->rect.y;
    obj->anchors[2][0] = obj->rect.x + self->captionWidth + 0xe;
    obj->anchors[2][1] = obj->rect.y + obj->rect.h;
    obj->anchors[3][0] = obj->rect.x;
    obj->anchors[3][1] = obj->rect.y + obj->rect.h;
    self->laidOut = 0;
}
RE_HOOK(0x004FA28A, FettRadio_Refresh);
