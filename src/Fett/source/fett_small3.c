// Fett/source/*: string compare natives of the database scripts, CSV row writer, animation player,
// graphic list startup, object list reload. Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "fett_classio.h"
#include "Fett/source/file_masks.h"
RE_VAR(0x00708610, void* *, g_animSvc_d);
RE_VAR(0x0070861C, void* *, g_videoSvc);
RE_VAR(0x00708624, void* *, g_readSvc);
RE_VAR(0x00708634, void* *, g_mouseSvc);

RE_FUNC(0x005A17D0, s32, __cdecl, Crt_Tolower, (s32 c));
RE_FUNC(0x005A2B90, s32, __cdecl, Crt_Toupper, (s32 c));
RE_FUNC(0x0059F180, s32, __cdecl, Crt_Atoi, (const char *s));
RE_FUNC(0x0059ED00, s32, __cdecl, Crt_Strlen_s3, (const char *s));
RE_FUNC(0x005A2850, void *, __cdecl, Crt_Memmove_s3, (void *dst, const void *src, u32 n));
RE_FUNC(0x0059E470, s32, __cdecl, Crt_Sprintf_s3, (char *dst, const char *fmt, ...));
RE_FUNC(0x00504700, s32, __cdecl, dbs_RecordSeek, (void *db, s32 index, s32 mode));
RE_FUNC(0x00504D91, s32, __cdecl, dbs_FieldGet, (void *db, char *buf, s32 max, s32 field));
RE_FUNC(0x0052C5E1, s32, __cdecl, Bl16_Config_s3, (s32 tag, ...));
RE_FUNC(0x004F03C8, void, __cdecl, FettObject_Relayout, (FettObject * obj, s32 ticks, s32 invalidate, s32 force));
RE_FUNC(0x004F1A14, void, __cdecl, FettLink_FreeLists, (void));
RE_FUNC(0x0050306E, void, __cdecl, FettDirty_AddXYWH, (s32 x, s32 y, s32 w, s32 h));

#define OBJ_FIRST ((FettObject *)g_fettObjList.first)
#define OBJ_END   ((FettObject *)&g_fettObjList.last)
#define OBJ_NEXT(o) ((FettObject *)((o)->node.succ))
#define g_fettClassCount RE_GLOBAL(0x00659988, s32)
#define CLASS_VTBL(i) (g_fettClasses[i].vtbl)

// 004f1214: script native "ShowAutoHideObjects". After a view load: objects already shown
// (0x8000) are refreshed; with reset == 0 hidden ones inside the visible area are shown;
// with reset != 0 the shown ones lose 0x100 and are laid out again.
void __cdecl FettApi_ShowAutoHideObjects(s32 reset)
{
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o)) {
        if (reset == 0) {
            if (o->flags & 0x8000) {
                o->flags |= 0x100;
                o->flags |= 1;
                FettObject_Relayout(o, 0, 1, 1);
            } else if (!(o->flags & 0x100) && o->rect.x > 12 && o->rect.x < 0x204 && o->rect.y > 0x41 &&
                       o->rect.y < 0x1b7) {
                o->flags |= 0x8000;
                o->flags |= 0x100;
                o->flags |= 1;
                FettObject_Relayout(o, 0, 1, 1);
            }
        } else if (o->flags & 0x8000) {
            o->flags &= ~0x100u;
            o->laidOut = 0;
        }
    }
}
RE_HOOK(0x004F1214, FettApi_ShowAutoHideObjects);

// 004eec5d: runs every class and object reload slot in turn (class slots 5 and 6, object slots 7
// and 8 with force = 1).
void __cdecl FettObject_Fn4eec5d(void)
{
    FettLink_FreeLists();
    for (s32 i = 0; i < g_fettClassCount; i++)
        ((void(__cdecl *)(void))CLASS_VTBL(i)->slot5)();
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o))
        ((void(__cdecl *)(FettObject *))o->vtbl->slot7)(o);
    for (s32 i = 0; i < g_fettClassCount; i++)
        ((void(__cdecl *)(void))CLASS_VTBL(i)->slot6)();
    for (FettObject *o = OBJ_FIRST; o != OBJ_END; o = OBJ_NEXT(o))
        o->vtbl->Refresh(o, 1);
}
RE_HOOK(0x004EEC5D, FettObject_Fn4eec5d);

// 00505714: compares two strings ignoring case, quotes and brackets; -1 / 0 / 1.
s32 __cdecl FettDb_Fn505714(const char *a, const char *b)
{
    for (;;) {
        if (*a == 0 || *b == 0) {
            if (*a == *b)
                return 0;
            return *a <= *b ? -1 : 1;
        }
        if (*a == '\'' || *a == '[' || *a == ']') {
            a++;
            continue;
        }
        if (*b == '\'' || *b == '[' || *b == ']') {
            b++;
            continue;
        }
        s32 ca = Crt_Tolower(*a);
        s32 cb = Crt_Tolower(*b);
        if (ca != cb) {
            ca = Crt_Tolower(*a);
            cb = Crt_Tolower(*b);
            return ca <= cb ? -1 : 1;
        }
        if (*a == 0)
            return 0;
        a++;
        b++;
    }
}
RE_HOOK(0x00505714, FettDb_Fn505714);

// 00505849: script native "strcmpi": case-insensitive compare of two strings; a leading '[' is
// skipped, two numbers compare by value, otherwise FettDb_Fn505714 decides.
s32 __cdecl FettApi_strcmpi(const char *a, const char *b)
{
    if (*a == '[')
        a++;
    if (*b == '[')
        b++;
    if (*a < '0' || *a > '9' || *b < '0' || *b > '9') {
        for (;;) {
            if (Crt_Toupper(*a) != Crt_Toupper(*b))
                break;
            if (*a == 0 && *b == 0)
                return 0;
            a++;
            b++;
        }
    }
    if (*a == '[' || *a == ']')
        a++;
    if (*b == '[' || *b == ']')
        b++;
    if (*a == 0)
        return -1;
    if (*b == 0)
        return 1;
    if (*a < '0' || *a > '9' || *b < '0' || *b > '9')
        return FettDb_Fn505714(a, b);
    return Crt_Atoi(a) - Crt_Atoi(b);
}
RE_HOOK(0x00505849, FettApi_strcmpi);

// 005055c0: writes one database record as a CSV row: `fields` quoted values (inner quotes are
// removed, an empty field is written as the text at 0x619ca8), each followed by a comma, then CR LF.
// The quirk of the original is kept: an empty field emits no comma of its own.
void __cdecl FettDb_Fn5055c0(void *file, void *db, s32 record, s32 fields)
{
    #define g_csvBuf RE_ARRAY(0x006ABA08, char)
    dbs_RecordSeek(db, record, 0);
    for (s32 f = 0; f < fields; f++) {
        dbs_FieldGet(db, g_csvBuf, 9999, f);
        for (s32 i = 0; g_csvBuf[i] != 0; i++) {
            if (g_csvBuf[i] == '"') {
                Crt_Memmove_s3(g_csvBuf + i, g_csvBuf + i + 1, 9999 - i);
                i++;
            }
        }
        if (g_csvBuf[0] == 0) {
            ((s32(__cdecl *)(void *, const char *))((void **)g_fettFile)[0x28 / 4])(file, (const char *)RE_ADDR(0x00619CA8));
        } else {
            void **svc = (void **)g_fettFile;
            ((s32(__cdecl *)(void *, s32))svc[0x30 / 4])(file, '"');
            s32 n = Crt_Strlen_s3(g_csvBuf);
            ((s32(__cdecl *)(void *, const void *, s32))svc[0x0c / 4])(file, g_csvBuf, n);
            ((s32(__cdecl *)(void *, s32))svc[0x30 / 4])(file, '"');
            ((s32(__cdecl *)(void *, s32))svc[0x30 / 4])(file, ',');
        }
    }
    void **svc = (void **)g_fettFile;
    ((s32(__cdecl *)(void *, s32))svc[0x30 / 4])(file, 13);
    ((s32(__cdecl *)(void *, s32))svc[0x30 / 4])(file, 10);
    #undef g_csvBuf
}
RE_HOOK(0x005055C0, FettDb_Fn5055c0);

// 0050389a: script native "anm_AnimPlay": plays the animation "<a0><a1>" through the animation
// service (slot 0) with the 16 bit blit hooks installed; negative a7 means "do not repaint".
s32 __cdecl anm_AnimPlay(const char *a0, const char *a1, s32 a2, s32 a3, s32 a4, s32 a5, s32 a6, s32 a7)
{
    char name[200];
    Crt_Sprintf_s3(name, "%s%s", a0, a1);
    void **mod = g_mouseSvc;
    ((void(__cdecl *)(void))mod[0x10 / 4])();
    RE_GLOBAL(0x006A6AC0, s32) = a3;
    RE_GLOBAL(0x006A6AC4, s32) = a4;
    Bl16_Config_s3(1, (void *)RE_CODE(0x00503A34), 0);
    s32 abs7 = a7 < 0 ? -a7 : a7;
    typedef s32(__cdecl * PlayFn)(const char *, s32, s32, s32, s32, s32, s32, s32, s32, void *, s32, s32, s32);
    s32 result = ((PlayFn)g_animSvc_d[0])(name, a2, 0x400d, a3, a4, a5, a6, -1, 0, (void *)RE_CODE(0x005039A9),
                                                             abs7, 1000000, 1000000);
    Bl16_Config_s3(1, (void *)0, 0);
    ((void(__cdecl *)(void))mod[0x14 / 4])();
    if (a7 >= 0) {
        InsaneBitmap *screen = ((InsaneBitmap * (__cdecl *)(void)) g_videoSvc[1])();
        if (screen)
            FettDirty_AddXYWH(0, 0, screen->width, screen->height);
    }
    return result;
}
RE_HOOK(0x0050389A, anm_AnimPlay);

// 004ff257: fills the list of graphic file masks "*<ext>" (18 slots of 20 bytes at 0x6a5cb8,
// pointer table g_graphicMasks) from string ids 100.., then appends "*.*" and selects it.
s32 __cdecl FettGraphic_Startup(void)
{
    #define g_maskStore RE_ARRAY(0x006A5CB8, char)
    typedef char *(__cdecl * StrFn)(s32 id);
    g_graphicMasks.count = 0;
    while (g_graphicMasks.count < 0x13) {
        char *ext = ((StrFn)g_readSvc[0])(g_graphicMasks.count + 100);
        if (ext == 0 || *ext == 0)
            break;
        Crt_Sprintf_s3(g_maskStore + g_graphicMasks.count * 0x14, "*%s", ext);
        g_graphicMasks.patterns[g_graphicMasks.count] = g_maskStore + g_graphicMasks.count * 0x14;
        g_graphicMasks.count++;
    }
    g_graphicMasks.patterns[g_graphicMasks.count] = g_maskStore + g_graphicMasks.count * 0x14;
    char *last = g_maskStore + g_graphicMasks.count * 0x14;
    g_graphicMasks.count++;
    Crt_Strcpy(last, "*.*");
    g_graphicMasks.selected = g_graphicMasks.count - 1;
    return 0;
    #undef g_maskStore
}
RE_HOOK(0x004FF257, FettGraphic_Startup);

RE_VAR_DATA(0x00618A48, 0x58, FettFileMasks, g_graphicMasks,
{
    0, 1, {""},
});
