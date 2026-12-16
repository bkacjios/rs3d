// Fett/source/fett_draw.c: Draw class slots (vtbl slot 10) of the Fett classes, read from the disassembly.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "fett_classio.h"

RE_FUNC(0x005507E3, s32, __cdecl, Rect_Intersect_d, (InsaneRect *out, const InsaneRect *a, const InsaneRect *b));
#define g_guiSvc_d RE_GLOBAL(0x00708640, void **)

// 004fc39d: the FIELD class draws nothing itself: it owns an edit window (+0x1e0) placed inside the object.
s32 __cdecl FettField_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    InsaneRect visible;   // uninitialised when clip is 0, as in the original
    if (clip != 0 && Rect_Intersect_d(&visible, &obj->rect, clip) != 0)
        return 0;
    if (FIELD(obj, 0x1e0) == 0) {
        if (obj->rect.w > 0x14 && obj->rect.h > 0x14) {
            ((void(__cdecl *)(s32 *, s32, s32, s32, s32, s32, s32, void *, FettObject *, s32, s32, const char *, s32))
                 g_guiSvc_d[0x64 / 4])(FPTR(obj, 0x1e0), 0x32, 0, obj->rect.x + 5, obj->rect.y + 5, obj->rect.w - 10,
                                       obj->rect.h - 10, (void *)RE_CODE(0x004FC4A2), obj, 0, 0, STR(RE_ADDR(0x00670270)), FIELD(obj, 0x1e4));
            if (FIELD(obj, 0x1e0) != 0)
                ((void(__cdecl *)(s32, s32, s32))g_guiSvc_d[0x3c / 4])(FIELD(obj, 0x1e0), 0, 0);
        }
    } else {
        ((void(__cdecl *)(s32, InsaneRect *, s32))g_guiSvc_d[0x40 / 4])(FIELD(obj, 0x1e0), &visible, 0);
    }
    return 0;
}
RE_HOOK(0x004FC39D, FettField_Draw);

// ---- EditProperties ---------------------------------------------------------------------------------------
// Property dialogs are static templates (Dlg_Run slot +0x98) whose value cells are pointers patched at run time.

// 004fbcdb: ARROW properties: image number (+0x1e4), +0x1e0, colour (+0x70 as r, g, b).
void __cdecl FettArrow_EditProperties(FettObject *obj)
{
    s32 r = obj->color & 0xff, g = (obj->color >> 8) & 0xff, b = (obj->color >> 16) & 0xff;
    s32 r2 = FIELD(obj, 0x74) & 0xff, g2 = (FIELD(obj, 0x74) >> 8) & 0xff, b2 = (FIELD(obj, 0x74) >> 16) & 0xff;
    s32 value = FIELD(obj, 0x1e4);
    s32 other = FIELD(obj, 0x1e0);
    (void)r2; (void)g2; (void)b2;   // read but never written back
    RE_GLOBAL(0x00670180, FettObject *) = obj;
    RE_GLOBAL(0x006148B4, u32) = RE_CODE(0x004FBE07);
    RE_GLOBAL(0x006145BC, s32 *) = &value;
    RE_GLOBAL(0x00614618, s32 *) = &other;
    RE_GLOBAL(0x0061472C, s32 *) = &r;
    RE_GLOBAL(0x00614788, s32 *) = &g;
    RE_GLOBAL(0x006147E4, s32 *) = &b;
    if (((s32(__cdecl *)(s32, void *))g_guiSvc_d[0x98 / 4])(0, (void *)RE_ADDR(0x00614898)) == 0) {
        FIELD(obj, 0x1e4) = value;
        FIELD(obj, 0x1e0) = other;
        obj->color = (r & 0xff) | ((g & 0xff) << 8) | ((b & 0xff) << 16) | 0xff000000;
    }
}
RE_HOOK(0x004FBCDB, FettArrow_EditProperties);

RE_FUNC(0x004F30FC, void, __cdecl, FettAnim_Refresh_d, (FettObject *obj, s32 force));

// 004f3643: ANIM properties: type (0..2 = loop kind from flag bits 1 / 2, +3 when +0x408 is set), YShift,
// frame rate, spool size, maximum frame size. Reopens the animation afterwards.
void __cdecl FettAnim_EditProperties(FettObject *obj)
{
    s32 maxFrame = FIELD(obj, 0x40c);
    s32 spool = FIELD(obj, 0x410);
    s32 rate = FIELD(obj, 0x3f0);
    s32 kind = (FIELD(obj, 0x3f8) & 2) ? 2 : ((FIELD(obj, 0x3f8) & 1) != 0);
    s32 type = kind + (FIELD(obj, 0x408) != 0 ? 3 : 0);
    s32 yShift = FIELD(obj, 0x404);
    if (((s32(__cdecl *)(s32, const char *, s32, ...))g_guiSvc_d[0x78 / 4])(
            0, STR(RE_ADDR(0x0060F0C8)), 5, STR(RE_ADDR(0x0060F078)), &type, 0, -5, STR(RE_ADDR(0x0060F070)), &yShift, 0, 0x64, STR(RE_ADDR(0x0060F064)),
            &rate, 0, 0x32, STR(RE_ADDR(0x0060F058)), &spool, 0xfa00, 0x1e8480, STR(RE_ADDR(0x0060F048)), &maxFrame, 0xfa00, 0x1e8480) != 0)
        return;
    FIELD(obj, 0x404) = yShift;
    FIELD(obj, 0x40c) = maxFrame;
    FIELD(obj, 0x410) = spool;
    FIELD(obj, 0x3f0) = rate;
    FIELD(obj, 0x3f8) &= ~1;
    FIELD(obj, 0x3f8) &= ~2;
    if (type % 3 == 2)
        FIELD(obj, 0x3f8) |= 2;
    else if (type % 3 == 1)
        FIELD(obj, 0x3f8) |= 1;
    FIELD(obj, 0x408) = type >= 3 ? 1 : 0;
    FettAnim_Refresh_d(obj, 1);
}
RE_HOOK(0x004F3643, FettAnim_EditProperties);

// ---- ANIM -------------------------------------------------------------------------------------------------
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_Add_d, (InsaneRect *r));
RE_FUNC(0x0052C5E1, s32, __cdecl, Bl16_Config_d, (s32 tag, ...));
RE_FUNC(0x004F39CC, void, __cdecl, FettAnim_StopModule_d, (void));
#define g_animSvc_d RE_GLOBAL(0x00708610, void **)    // [3] decode next frame, [12] (0x30) is playing
#define g_videoSvc_d RE_GLOBAL(0x0070861C, void **)
typedef s32(__cdecl *Svc2Fn)(s32, s32);

// 004f3a55: blit hook handed to Bl16_Config: forwards the frame to video slot 10 unless a skip count is pending.
s32 __cdecl FettAnim_BlitHook(s32 a0, s32 a1, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6)
{
    if (a4 != 0) {
        RE_GLOBAL(0x00669BD8, s32) = a6;
        RE_GLOBAL(0x006BEE90, s32) = 1;
        if (RE_GLOBAL(0x0060EE10, s32) == 0)
            ((void(__cdecl *)(s32, s32, s32, s32, s32))g_videoSvc_d[0x28 / 4])(a4, a2, a3, a1, a6);
        else
            RE_GLOBAL(0x0060EE10, s32)--;
        RE_GLOBAL(0x006BEE90, s32) = 0;
    }
    return 0;
}
RE_HOOK(0x004F3A55, FettAnim_BlitHook);

// 004f3201: plays the animation for this frame. The first layout only marks the object dirty. For the flagged
// (loop / blit) kinds, decodes up to 4 frames straight to the screen, otherwise just polls "playing".
void __cdecl FettAnim_Layout(FettObject *obj, s32 scale, s32 force)
{
    s32 changed = 0;
    if (FIELD(obj, 0x414) == 0) {
        changed = 1;
    } else if (FIELD(obj, 0x3fc) != 0) {
        if ((FIELD(obj, 0x3f8) & 3) != 0) {
            if (((s32(__cdecl *)(s32))g_animSvc_d[0x30 / 4])(FIELD(obj, 0x3fc)) != 0 && FIELD(obj, 0x418) == 0) {
                s32 stop = 0, unused = 0, budget = 4, r;
                Bl16_Config_d(1, (s32)(void *)RE_CODE(0x004F3A55), 0);
                for (;;) {
                    s32 buf = ((s32(__cdecl *)(void))g_videoSvc_d[0x1c / 4])();
                    s32 screen = ((s32(__cdecl *)(void))g_videoSvc_d[1])();
                    r = ((s32(__cdecl *)(s32, s32, InsaneRect *, s32, s32, s32, s32 *, s32 *, s32, s32))g_animSvc_d[3])(
                        FIELD(obj, 0x3fc), screen, &obj->rect, obj->rect.x - FIELD(obj, 0x400),
                        obj->rect.y - FIELD(obj, 0x404), buf, &stop, &unused, 1, 0);
                    if (budget-- == 0 || stop != 0)
                        break;
                    if (((s32(__cdecl *)(s32))g_animSvc_d[0x30 / 4])(FIELD(obj, 0x3fc)) == 0)
                        break;
                    if (r != 5 && r != 0 && r != 1)
                        break;
                }
                Bl16_Config_d(1, 0, 0);
                if (r == 4)
                    FIELD(obj, 0x418) = 1;
                if (r < 0 || FIELD(obj, 0x3f0) == 0) {
                    FettAnim_StopModule_d();
                    FIELD(obj, 0x418) = 1;
                }
            }
        } else {
            changed = ((s32(__cdecl *)(s32))g_animSvc_d[0x30 / 4])(FIELD(obj, 0x3fc));
        }
    }
    if (changed != 0) {
        if ((FIELD(obj, 0x3f8) & 2) == 0 && (FIELD(obj, 0x3f8) & 1) == 0)
            FettDirty_Add_d(&obj->rect);
        FIELD(obj, 0x414) = 1;
    }
}
RE_HOOK(0x004F3201, FettAnim_Layout);

RE_FUNC(0x0052EAA7, void, __cdecl, Bl16_Blit_d, (s32 a0, s32 a1, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6));

// 004f39d1: blit hook used while drawing: blits the frame, or (when no bitmap is passed) the last bitmap
// displayed by the 16 bit blitter (Bl16_Config tag 3).
s32 __cdecl FettAnim_DrawHook(s32 a0, s32 a1, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6)
{
    if (a4 != 0) {
        RE_GLOBAL(0x00669BD8, s32) = a6;
        Bl16_Blit_d(a0, a1, a2, a3, a4, a5, a6);
    } else {
        s32 last = 0;
        Bl16_Config_d(3, &last, 0);
        if (last != 0)
            Bl16_Blit_d(a0, a1, a2, a3, last, a5, RE_GLOBAL(0x00669BD8, s32));
    }
    return 1;
}
RE_HOOK(0x004F39D1, FettAnim_DrawHook);

// 004f3412: draws the animation: decodes the current frame into dst clipped to the object. When the animation
// is finished (+0x418) it re-blits the last bitmap. Kinds with flag 2 are drawn from Layout instead.
s32 __cdecl FettAnim_Draw(FettObject *obj, InsaneBitmap *dst, InsaneRect *clip, s32 a, s32 b)
{
    InsaneRect visible;   // uninitialised when clip is 0, as in the original
    u8 frameBuf[0x400];
    RE_GLOBAL(0x00669BD4, InsaneBitmap *) = dst;
    if (FIELD(obj, 0x3f8) & 2)
        return 0;
    if (clip != 0 && Rect_Intersect_d(&visible, &obj->rect, clip) != 0)
        return 0;
    if (FIELD(obj, 0x3fc) != 0) {
        s32 stop = 0, unused = 0;
        s32 r = 0;   // the original leaves it uninitialised when the animation already ended
        if (FIELD(obj, 0x418) == 0) {
            Bl16_Config_d(1, (s32)(void *)RE_CODE(0x004F39D1), 0);
            r = ((s32(__cdecl *)(s32, InsaneBitmap *, InsaneRect *, s32, s32, u8 *, s32 *, s32 *, s32, s32))g_animSvc_d[3])(
                FIELD(obj, 0x3fc), dst, &visible, obj->rect.x - FIELD(obj, 0x400), obj->rect.y - FIELD(obj, 0x404),
                frameBuf, &stop, &unused, 1, 0);
            Bl16_Config_d(1, 0, 0);
        }
        if (stop == 0)
            FettAnim_DrawHook((s32)dst, (s32)&visible, obj->rect.x - FIELD(obj, 0x400), obj->rect.y - FIELD(obj, 0x404), 0, 0, 0);
        if (r == 4)
            FIELD(obj, 0x418) = 1;
        if (r < 0 || FIELD(obj, 0x3f0) == 0) {
            FettAnim_StopModule_d();
            FIELD(obj, 0x418) = 1;
        }
    } else if (FIELD(obj, 0x3f0) == 0) {
        FettAnim_DrawHook((s32)dst, (s32)&visible, obj->rect.x, obj->rect.y, 0, 0, 0);
    }
    return 0;
}
RE_HOOK(0x004F3412, FettAnim_Draw);
