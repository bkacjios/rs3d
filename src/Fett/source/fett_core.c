// Fett/source/*: shell lifetime (fett_module_terminate), the screen object list and a few class slots.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "O_graphic.h"
#include "O_map.h"
#include "O_radio.h"
RE_VAR_DEF(0x007085F0, 0x10, LecList, g_fettObjList);
RE_VAR_DEF(0x006599D0, 0x10, LecList, g_linkLocalList);
RE_VAR_DEF(0x006599E8, 0x10, LecList, g_linkIndexList);
RE_VAR_DEF(0x00669A00, 0x10, LecList, g_linkUserList);
RE_VAR_DEF(0x0066C530, 0x10, LecList, g_mapNodeList);
RE_VAR_DEF(0x0066C550, 0x10, LecList, g_navmapList);
RE_VAR_DEF(0x006596F0, 0xf0, FettClass[20], g_fettClasses);
RE_VAR(0x00658E08, InsaneBitmap *, g_fettScreenBitmap);
RE_VAR(0x00659990, FettObject *, g_hilite);
RE_VAR(0x00670180, FettObject *, g_fettDrawObj);
RE_VAR_DEF(0x00670180, 0x4, FettObject *, g_fettDrawObj);
typedef struct ShareHost ShareHost;
RE_VAR(0x00708614, ShareHost *, g_LecShare);
#define g_LecShare_slots RE_VIEW(void* *, g_LecShare)

// ---- originals ----------------------------------------------------------------------------------
RE_FUNC(0x00506146, void, __cdecl, FettDb_Fn506146, (void));
RE_FUNC(0x00503F46, void, __cdecl, FettDb_Shutdown, (void));
RE_FUNC(0x0050841B, void, __cdecl, FettGui_Fn50841b, (void));
RE_FUNC(0x004ECC05, void, __cdecl, FettObject_Destroy, (FettObject * obj));
RE_FUNC(0x004EDE73, s32, __cdecl, FettObject_HandleInput,
        (InsaneBitmap *screen, s32 flag, s32 mx, s32 my, s32 buttons, s32 wheel, s32 ticks, s32 a7, s32 *a8));
RE_FUNC(0x004F7CFC, void, __cdecl, FettNavMap_Refresh, (FettObject * obj, s32 force));
RE_FUNC(0x004F7581, char *, __cdecl, FettMapNode_Fn4f7581, (s32 arg));
RE_FUNC(0x004FBE2E, void, __cdecl, FettField_Fn4fbe2e, (FettObject *obj));
RE_FUNC(0x005017BC, void, __cdecl, FettGraphic_Fn5017bc, (FettObject * obj, void *a, void *b, s32 c));
RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (void *list));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x005A1A60, void *, __cdecl, Crt_Memcpy, (void *dst, const void *src, u32 n));
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_AddRect, (InsaneRect * r));

typedef s32(__cdecl * SvcFn)(...);   // any cdecl service slot

// ---- shell state --------------------------------------------------------------------------------
RE_VAR(0x0070860C, void* *, g_bitmapSvc);
RE_VAR(0x0070861C, void* *, g_videoSvc);
RE_VAR(0x00708638, void* *, g_gameSvc);
#define g_guiSvc RE_VIEW(void* *, g_fettGui)
#define k_strLinkDebugName        RE_ARRAY(0x0060EBD4, char)   // "Text Links"
#define k_strLinkDebugFullName    RE_ARRAY(0x0060EBE0, char)   // "SWEET text hyperlink System."
#define k_strLinkDebugDescription RE_ARRAY(0x0060EC00, char)   // "This is the debugging interface for the SWEET text-hyperlink module."
#define k_strLinkDebugEmpty       RE_ARRAY(0x00669A2C, char)   // ""
RE_VAR(0x00708664, void* *, g_animSvc);

// 004eac5e
void __cdecl fett_module_terminate(void)
{
    FettDb_Fn506146();
    FettDb_Shutdown();
    FettGui_Fn50841b();
    ((void(__cdecl *)(InsaneBitmap **))g_bitmapSvc[2])(&g_fettScreenBitmap);   // BITMAP service +8: free *pp and clear it
}
RE_HOOK(0x004EAC5E, fett_module_terminate);

// 004eb162: script native, copies the raw screen via VIDEO service +8.
s32 __cdecl gra_BlitRawScreen(void)
{
    ((SvcFn)g_videoSvc[2])(g_fettScreenBitmap, 0, 0, (void *)0);
    return 0;
}
RE_HOOK(0x004EB162, gra_BlitRawScreen);

// 004ec2b4: feeds the sampled input and the clock to the object walk.
s32 __cdecl Fett_InputToObjects(void)
{
    return FettObject_HandleInput(g_fettScreenBitmap, 0, g_fettMouseX, g_fettMouseY,
                                  g_fettMouseButtons, g_fettMousePrevButtons,
                                  g_fettFrameTicks, g_fettEditor,
                                  &g_fettCursorFlag);
}
RE_HOOK(0x004EC2B4, Fett_InputToObjects);

// ---- screen object list -------------------------------------------------------------------------
// Sentinel LecNode at 0x7085f0 (next at +4 = 0x7085f4, end marker 0x7085f8).
#define OBJ_LIST_FIRST ((FettObject *)g_fettObjList.first)
#define OBJ_LIST_END   ((FettObject *)&g_fettObjList.last)

// 004ec9b8: destroys every object (each Destroy unlinks itself from the list).
void __cdecl FettObject_DestroyAll(void)
{
    while (OBJ_LIST_FIRST != OBJ_LIST_END)
        FettObject_Destroy(OBJ_LIST_FIRST);
    g_fettObjectCount = 0;
}
RE_HOOK(0x004EC9B8, FettObject_DestroyAll);

// 004ec973: destroys all objects, then releases every class module acquired at startup
// (table at 0x6596f0, 3 words per class, count at 0x659988) through the LecShare host (0x708614).
void __cdecl FettObject_Cleanup(void)
{
    FettObject_DestroyAll();
    for (s32 i = 0; i < g_fettClassCount; i++)
        ((SvcFn)g_LecShare_slots[3])(g_fettClasses[i].vtbl);
}
RE_HOOK(0x004EC973, FettObject_Cleanup);

// 004eca7c: sets the highlighted object (0x659990) and, unless 0x659994 is set, tells the GAME-side
// service (slot +0x28) its name (0 for no object).
void __cdecl FettObject_SetHilite(FettObject *obj)
{
    g_hilite = obj;
    if (g_fettReadingObjects == 0) {
        const char *name = g_hilite ? g_hilite->name : 0;
        ((SvcFn)g_gameSvc[10])(name);
    }
}
RE_HOOK(0x004ECA7C, FettObject_SetHilite);

// 004edb86: number of objects in the list.
s32 __cdecl FettObject_Count(void)
{
    s32 n = 0;
    for (FettObject *o = OBJ_LIST_FIRST; o != OBJ_LIST_END; o = (FettObject *)o->node.succ)
        n++;
    return n;
}
RE_HOOK(0x004EDB86, FettObject_Count);

// ---- link list ----------------------------------------------------------------------------------
// 004f1f87: clears rectCount of every link (list 0x6599d0) whose handle is `key`.
void __cdecl FettObject_Fn4f1f87(s32 key)
{
    for (LecNode *n = g_linkLocalList.last; n != (LecNode *)&g_linkLocalList; n = n->pred) {
        if (((FettLink *)n)->handle == key)
            ((FettLink *)n)->rectCount = 0;
    }
}
RE_HOOK(0x004F1F87, FettObject_Fn4f1f87);

// 004f2225: glyph width of the link module's copy of the AnimRes service (slot 5): 0 for the characters 0x5b/0x5d of a font with
// more than 0x100 glyphs (slot +0x1c); otherwise slot +0x14 of the service.
s32 __cdecl FettObject_Fn4f2225(void *font, s32 code)
{
    if ((code == 0x5b || code == 0x5d) && ((s32(__cdecl *)(void *))g_animSvc[7])(font) > 0x100)
        return 0;
    return ((s32(__cdecl *)(void *, s32))g_animSvc[5])(font, code);
}
RE_HOOK(0x004F2225, FettObject_Fn4f2225);

// 004f265a: DEBUG=swe_link_debug slot 0, strings in .rdata.
char *__cdecl FettLink_DebugDescribe(s32 what)
{
    switch (what) {
    case 0: return k_strLinkDebugName;
    case 1: return k_strLinkDebugFullName;
    case 2: return k_strLinkDebugDescription;
    default: return k_strLinkDebugEmpty;
    }
}
RE_HOOK(0x004F265A, FettLink_DebugDescribe);

// ---- classes ------------------------------------------------------------------------------------
// 004f2beb: hides (0), shows (1) or toggles (2) the "Debug Data" window.
void __cdecl FettAnim_Fn4f2beb(u32 mode)
{
    if (mode == 1 || mode == 0)
        g_dbgShow = mode;
    else if (mode == 2)
        g_dbgShow = (g_dbgShow == 0);
}
RE_HOOK(0x004F2BEB, FettAnim_Fn4f2beb);

s32 __cdecl FettMapNode_Startup(void)   // 004f5c3d
{
    LecList_Init(&g_mapNodeList);
    LecList_Init(&g_navmapList);
    g_mapNodeCount = 0;
    g_navMapCount = 0;
    return 0;
}
RE_HOOK(0x004F5C3D, FettMapNode_Startup);

// 004f7538: GUI service +0x94 (pick-from-list dialog) with Fn4f7581 as the callback; returns the
// callback's result for the picked entry or 0.
char *__cdecl FettMapNode_Fn4f7538(const char *prompt)
{
    s32 picked = 0;
    typedef s32(__cdecl * PickFn)(void *, const char *, s32, s32, s32 *, void *);
    if (((PickFn)g_guiSvc[0x94 / 4])(0, prompt, g_mapNodeCount, 1, &picked, (void *)RE_CODE(0x004F7581)) == 0)
        return FettMapNode_Fn4f7581(picked);
    return 0;
}
RE_HOOK(0x004F7538, FettMapNode_Fn4f7538);

// 004f940e: EditText of the navmap: ask for a node ("Move to node") and centre the map on it.
void __cdecl FettNavMap_EditText(FettObject *obj)
{
    const char *node = FettMapNode_Fn4f7538((const char *)RE_ADDR(0x00613680));
    if (node) {
        Crt_Strcpy(((FettNavMap *)obj)->centerName, node);
        FettNavMap_Refresh(obj, 1);
    }
}
RE_HOOK(0x004F940E, FettNavMap_EditText);

// 004fade4 / 004fae1b: radio value (message 0x100): the chosen line.
s32 __cdecl FettRadio_SetValue(FettObject *obj, s32 msg, s32 value)
{
    FettRadio *self = (FettRadio *)obj;
    if (msg == 0x100 && self->value != value) {
        self->value = value;
        self->laidOut = 0;
    }
    return 0;
}
RE_HOOK(0x004FADE4, FettRadio_SetValue);
s32 __cdecl FettRadio_GetValue(FettObject *obj, s32 msg, s32 out)
{
    FettRadio *self = (FettRadio *)obj;
    if (msg == 0x100 && out)
        *(s32 *)Clami_PointerOfValue(out) = self->value;
    return 0;
}
RE_HOOK(0x004FAE1B, FettRadio_GetValue);

// 004fbe07: field MouseEvent-like slot: code 7 -> Fn4fbe2e(0x670180).
s32 __cdecl FettField_Fn4fbe07(InsaneBitmap *surface, InsaneRect *rect, s32 code)
{
    (void)surface; (void)rect;
    if (code == 7)
        FettField_Fn4fbe2e(g_fettDrawObj);
    return 0;
}
RE_HOOK(0x004FBE07, FettField_Fn4fbe07);

// 004fc32b: Refresh: destroys the edit window through the GUI service, marks stale.
void __cdecl FettField_Refresh(FettObject *obj, s32 force)
{
    (void)force;
    FettField *o = (FettField *)obj;
    if (o->window != 0)
        ((SvcFn)g_guiSvc[7])(&o->window);
    o->laidOut = 0;
}
RE_HOOK(0x004FC32B, FettField_Refresh);

// 004fc367: Layout: first time after a refresh, the object's rect becomes dirty.
void __cdecl FettField_Layout(FettObject *obj)
{
    FettField *o = (FettField *)obj;
    if (o->laidOut == 0) {
        FettDirty_AddRect(&obj->rect);
        o->laidOut = 1;
    }
}
RE_HOOK(0x004FC367, FettField_Layout);

// 004fc4a2: field object: message 5 (object pointer in the fourth argument) marks it stale.
s32 __cdecl FettText_Fn4fc4a2(void *a, s32 msg, s32 c, FettField *obj)
{
    (void)a; (void)c;
    if (msg == 5)
        obj->laidOut = 0;
    return 0;
}
RE_HOOK(0x004FC4A2, FettText_Fn4fc4a2);

// 004ff910: Refresh: rebuilds the cached layout.
void __cdecl FettGraphic_Refresh(FettObject *obj, s32 force)
{
    (void)force;
    FettGraphic *self = (FettGraphic *)obj;
    FettGraphic_Fn5017bc(obj, self->dir, self->file, 0);
    self->laidOut = 0;
}
RE_HOOK(0x004FF910, FettGraphic_Refresh);

// 005022f1: graphic palette entry: optionally copies the palette of a frame set to dst, returns
// frame idx.
InsaneBitmap *__cdecl FettGraphic_Fn5022f1(FettFrameSet *g, s32 idx, void *dst)
{
    if (!g)
        return 0;
    if (dst)
        Crt_Memcpy(dst, g->palette, 0x400);
    return g->frames[idx];
}
RE_HOOK(0x005022F1, FettGraphic_Fn5022f1);

// ---- GAME service: high score and game data -----------------------------------------------------
s32 __cdecl FettApi_SetHighScore(s32 a, s32 b, s32 c, s32 d)   // 00503656
{
    return ((s32(__cdecl *)(s32, s32, s32, s32))g_gameSvc[5])(a, b, c, d);
}
RE_HOOK(0x00503656, FettApi_SetHighScore);
s32 __cdecl FettApi_GetGameData(s32 a, s32 b, s32 c, s32 d, s32 *e)   // 0050369a
{
    return ((s32(__cdecl *)(s32, s32, s32, s32, s32 *))g_gameSvc[6])(a, b, c, d, e);
}
RE_HOOK(0x0050369A, FettApi_GetGameData);
s32 __cdecl FettApi_SetGameData(s32 a, s32 b, s32 c, s32 d, s32 e)   // 005036bf
{
    return ((s32(__cdecl *)(s32, s32, s32, s32, s32))g_gameSvc[7])(a, b, c, d, e);
}
RE_HOOK(0x005036BF, FettApi_SetGameData);
