// Fett/source/fett_draw.c: Draw class slots (vtbl slot 10) of the Fett classes, read from the disassembly.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"
#include "Libs/insane/source/window/dialog.h"
#include "O_anim.h"
#include "O_arrow.h"
RE_VAR(0x00669BD4, InsaneBitmap *, g_fettDrawTarget);
RE_VAR_DEF(0x00669BD4, 0x4, InsaneBitmap *, g_fettDrawTarget);
RE_VAR(0x00670180, FettObject *, g_fettDrawObj);

RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect_d, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));
#define g_guiSvc_d RE_VIEW(void* *, g_fettGui)

// 004fc39d: the FIELD class draws nothing itself: it owns an edit window placed inside the object.
s32 __cdecl FettField_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    FettField *self = (FettField *)obj;
    InsaneRect visible;   // uninitialised when clip is 0, as in the original
    if (clip != 0 && Rect_Intersect_d(&visible, &obj->rect, clip) != 0)
        return 0;
    if (self->window == 0) {
        if (obj->rect.w > 0x14 && obj->rect.h > 0x14) {
            ((void(__cdecl *)(void **, s32, void *, s32, s32, s32, s32, void *, FettObject *, u32, void *, const char *, s32))
                 g_guiSvc_d[0x64 / 4])(&self->window, 0x32, 0, obj->rect.x + 5, obj->rect.y + 5, obj->rect.w - 10,
                                       obj->rect.h - 10, (void *)RE_CODE(0x004FC4A2), obj, 0, 0, STR(RE_ADDR(0x00670270)), self->maxLen);
            if (self->window != 0)
                g_fettGui->WinInvalidate(self->window, 0, 0);
        }
    } else {
        g_fettGui->WinUpdate(self->window, &visible, 0);
    }
    return 0;
}
RE_HOOK(0x004FC39D, FettField_Draw);

// ---- EditProperties ---------------------------------------------------------------------------------------
// Property dialogs are static templates (Dlg_Run slot +0x98) whose value cells are pointers patched at run time.

RE_VAR(0x006145B8, DlgItem[8], g_arrowDlgItems);
RE_VAR_DATA(0x006145B8, 0x2e0, DlgItem[8], g_arrowDlgItems, {
    {4, {0}, 0, "^f01Body Type:", 5, 2, 5, 20, 140, 25,
     .choices = (const char *[]){"^f01Up", "^f01Down", "^f01Left", "^f01Right", "^f01Left - Up", "^f01Right - Up",
     "^f01Left - Down", "^f01Right - Down", "^f01Up - Left", "^f01Down - Left", "^f01Up - Right", "^f01Down - Right"},
     .choiceCount = 12},
    {4, {0}, 0, "^f01Head Type:", 5, 47, 5, 65, 140, 25,
     .choices = (const char *[]){"^f01None", "^f01Standard"}, .choiceCount = 2},
    {7, {0}, 0, "", 0, 0, 5, 100, 170, 90},
    {6, {0}, 0, "^f02Arrow Color", 10, 103, 10, 103, 0, 0},
    {1, {0}, 0, "R: %03ld", 130, 125, 10, 125, 110, 18, 0, 255},
    {1, {0}, 0, "G: %03ld", 130, 145, 10, 145, 110, 18, 0, 255},
    {1, {0}, 0, "B: %03ld", 130, 165, 10, 165, 110, 18, 0, 255},
    {0, {0}, 0, "^f01Animation...", 0, 0, 5, 205, 140, 25, 0, 1, .choices = (const char **)'n'},
});
RE_VAR(0x00614898, DlgTemplate, g_arrowDlg);
RE_VAR_DATA(0x00614898, 0x30, DlgTemplate, g_arrowDlg,
            {0, 0, 220, 90, 200, 300, "^f02Arrow Properties", 0, 8, g_arrowDlgItems});

// 004fbcdb: ARROW properties: shape, hasHead, colour (as r, g, b).
void __cdecl FettArrow_EditProperties(FettObject *obj)
{
    FettArrow *self = (FettArrow *)obj;
    s32 r = obj->color & 0xff, g = (obj->color >> 8) & 0xff, b = (obj->color >> 16) & 0xff;
    s32 r2 = obj->backColor & 0xff, g2 = (obj->backColor >> 8) & 0xff, b2 = (obj->backColor >> 16) & 0xff;
    s32 value = self->shape;
    s32 other = self->hasHead;
    (void)r2; (void)g2; (void)b2;   // read but never written back
    g_fettDrawObj = obj;
    g_arrowDlg.callback = (void *)RE_CODE(0x004FBE07);
    g_arrowDlgItems[0].value = &value;
    g_arrowDlgItems[1].value = &other;
    g_arrowDlgItems[4].value = &r;
    g_arrowDlgItems[5].value = &g;
    g_arrowDlgItems[6].value = &b;
    if (((s32(__cdecl *)(void *, void *))g_guiSvc_d[0x98 / 4])(0, &g_arrowDlg) == 0) {
        self->shape = value;
        self->hasHead = other;
        obj->color = (r & 0xff) | ((g & 0xff) << 8) | ((b & 0xff) << 16) | 0xff000000;
    }
}
RE_HOOK(0x004FBCDB, FettArrow_EditProperties);

RE_FUNC(0x004F30FC, void, __cdecl, FettAnim_Refresh_d, (FettObject *obj, s32 force));

// 004f3643: ANIM properties: type (0..2 = loop kind from flag bits 1 / 2, +3 when playOnce is set), YShift,
// frame rate, spool size, maximum frame size. Reopens the animation afterwards.
void __cdecl FettAnim_EditProperties(FettObject *obj)
{
    FettAnim *self = (FettAnim *)obj;
    s32 maxFrame = self->maxFrameSize;
    s32 spool = self->spoolSize;
    s32 rate = self->frameRate;
    s32 kind = (self->options & 2) ? 2 : ((self->options & 1) != 0);
    s32 type = kind + (self->playOnce != 0 ? 3 : 0);
    s32 yShift = self->shiftY;
    if (((s32(__cdecl *)(void *, const char *, s32, ...))g_guiSvc_d[0x78 / 4])(
            0, STR(RE_ADDR(0x0060F0C8)), 5, STR(RE_ADDR(0x0060F078)), &type, 0, -5, STR(RE_ADDR(0x0060F070)), &yShift, 0, 0x64, STR(RE_ADDR(0x0060F064)),
            &rate, 0, 0x32, STR(RE_ADDR(0x0060F058)), &spool, 0xfa00, 0x1e8480, STR(RE_ADDR(0x0060F048)), &maxFrame, 0xfa00, 0x1e8480) != 0)
        return;
    self->shiftY = yShift;
    self->maxFrameSize = maxFrame;
    self->spoolSize = spool;
    self->frameRate = rate;
    self->options &= ~1;
    self->options &= ~2;
    if (type % 3 == 2)
        self->options |= 2;
    else if (type % 3 == 1)
        self->options |= 1;
    self->playOnce = type >= 3 ? 1 : 0;
    FettAnim_Refresh_d(obj, 1);
}
RE_HOOK(0x004F3643, FettAnim_EditProperties);

// ---- ANIM -------------------------------------------------------------------------------------------------
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_d, (InsaneRect *r));
RE_FUNC(0x0052C5E1, s32, __cdecl, Bl16_Config_d, (s32 tag, ...));
RE_FUNC(0x004F39CC, void, __cdecl, FettAnim_StopModule_d, (void));
RE_VAR(0x00708610, void* *, g_animSvc_d);  // [3] decode next frame, [12] (0x30) is playing
RE_VAR_DEF(0x00708610, 0x4, void* *, g_animSvc_d);
RE_VAR(0x0070861C, void* *, g_videoSvc);
RE_VAR_DEF(0x0070861C, 0x4, void* *, g_videoSvc);
typedef s32(__cdecl *Svc2Fn)(s32, s32);

RE_VAR(0x00669BD8, const void *, g_animBlitLookup);  // color table of the last blit
RE_VAR_DEF(0x00669BD8, 0x4, const void *, g_animBlitLookup);
#define g_animBlitSkip RE_GLOBAL(0x0060EE10, s32)   // frames FettAnim_BlitHook still leaves out; 1 at the start
#define g_animInBlit   RE_GLOBAL(0x006BEE90, s32)   // 1 while FettAnim_BlitHook runs; never read

// 004f3a55: blit hook handed to Bl16_Config: forwards the frame to video slot 10 unless a skip count is pending.
s32 __cdecl FettAnim_BlitHook(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette, const void *lookup)
{
    if (src != 0) {
        g_animBlitLookup = lookup;
        g_animInBlit = 1;
        if (g_animBlitSkip == 0)
            ((void(__cdecl *)(InsaneBitmap *, s32, s32, InsaneRect *, const void *))g_videoSvc[0x28 / 4])(src, x, y, clip, lookup);
        else
            g_animBlitSkip--;
        g_animInBlit = 0;
    }
    return 0;
}
RE_HOOK(0x004F3A55, FettAnim_BlitHook);

// 004f3201: plays the animation for this frame. The first layout only marks the object dirty. For the flagged
// (loop / blit) kinds, decodes up to 4 frames straight to the screen, otherwise just polls "playing".
void __cdecl FettAnim_Layout(FettObject *obj, s32 scale, s32 force)
{
    FettAnim *self = (FettAnim *)obj;
    s32 changed = 0;
    if (self->laidOut == 0) {
        changed = 1;
    } else if (self->player != 0) {
        if ((self->options & 3) != 0) {
            if (((s32(__cdecl *)(void *))g_animSvc_d[0x30 / 4])(self->player) != 0 && self->finished == 0) {
                s32 stop = 0, unused = 0, budget = 4, r;
                Bl16_Config_d(1, (void *)RE_CODE(0x004F3A55), 0);
                for (;;) {
                    u32 *palette = ((u32 * (__cdecl *)(void)) g_videoSvc[0x1c / 4])();
                    InsaneBitmap *screen = ((InsaneBitmap * (__cdecl *)(void)) g_videoSvc[1])();
                    r = ((s32(__cdecl *)(void *, InsaneBitmap *, InsaneRect *, s32, s32, u32 *, s32 *, s32 *, s32, s32))g_animSvc_d[3])(
                        self->player, screen, &obj->rect, obj->rect.x - self->shiftX,
                        obj->rect.y - self->shiftY, palette, &stop, &unused, 1, 0);
                    if (budget-- == 0 || stop != 0)
                        break;
                    if (((s32(__cdecl *)(void *))g_animSvc_d[0x30 / 4])(self->player) == 0)
                        break;
                    if (r != 5 && r != 0 && r != 1)
                        break;
                }
                Bl16_Config_d(1, (void *)0, 0);
                if (r == 4)
                    self->finished = 1;
                if (r < 0 || self->frameRate == 0) {
                    FettAnim_StopModule_d();
                    self->finished = 1;
                }
            }
        } else {
            changed = ((s32(__cdecl *)(void *))g_animSvc_d[0x30 / 4])(self->player);
        }
    }
    if (changed != 0) {
        if ((self->options & 2) == 0 && (self->options & 1) == 0)
            FettDirty_Add_d(&obj->rect);
        self->laidOut = 1;
    }
}
RE_HOOK(0x004F3201, FettAnim_Layout);

RE_FUNC(0x0052EAA7, void, __cdecl, Bl16_Blit_d,
        (InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette, const void *lookup));

// 004f39d1: blit hook used while drawing: blits the frame, or (when no bitmap is passed) the last bitmap
// displayed by the 16 bit blitter (Bl16_Config tag 3).
s32 __cdecl FettAnim_DrawHook(InsaneBitmap *dst, InsaneRect *clip, s32 x, s32 y, InsaneBitmap *src, u32 *palette, const void *lookup)
{
    if (src != 0) {
        g_animBlitLookup = lookup;
        Bl16_Blit_d(dst, clip, x, y, src, palette, lookup);
    } else {
        InsaneBitmap *last = 0;
        Bl16_Config_d(3, &last, 0);
        if (last != 0)
            Bl16_Blit_d(dst, clip, x, y, last, palette, g_animBlitLookup);
    }
    return 1;
}
RE_HOOK(0x004F39D1, FettAnim_DrawHook);

// 004f3412: draws the animation: decodes the current frame into dst clipped to the object. When the animation
// is finished it re-blits the last bitmap. Kinds with flag 2 are drawn from Layout instead.
s32 __cdecl FettAnim_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    FettAnim *self = (FettAnim *)obj;
    InsaneRect visible;   // uninitialised when clip is 0, as in the original
    u8 frameBuf[0x400];
    g_fettDrawTarget = dst;
    if (self->options & 2)
        return 0;
    if (clip != 0 && Rect_Intersect_d(&visible, &obj->rect, clip) != 0)
        return 0;
    if (self->player != 0) {
        s32 stop = 0, unused = 0;
        s32 r = 0;   // the original leaves it uninitialised when the animation already ended
        if (self->finished == 0) {
            Bl16_Config_d(1, (void *)RE_CODE(0x004F39D1), 0);
            r = ((s32(__cdecl *)(void *, InsaneBitmap *, InsaneRect *, s32, s32, u8 *, s32 *, s32 *, s32, s32))g_animSvc_d[3])(
                self->player, dst, &visible, obj->rect.x - self->shiftX, obj->rect.y - self->shiftY,
                frameBuf, &stop, &unused, 1, 0);
            Bl16_Config_d(1, (void *)0, 0);
        }
        if (stop == 0)
            FettAnim_DrawHook(dst, &visible, obj->rect.x - self->shiftX, obj->rect.y - self->shiftY, 0, 0, 0);
        if (r == 4)
            self->finished = 1;
        if (r < 0 || self->frameRate == 0) {
            FettAnim_StopModule_d();
            self->finished = 1;
        }
    } else if (self->frameRate == 0) {
        FettAnim_DrawHook(dst, &visible, obj->rect.x, obj->rect.y, 0, 0, 0);
    }
    return 0;
}
RE_HOOK(0x004F3412, FettAnim_Draw);
