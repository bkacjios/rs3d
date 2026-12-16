// Fett/source/*: shell lifetime (Fett_Shutdown), the screen object list and a few class slots.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"

// ---- originals ----------------------------------------------------------------------------------
RE_FUNC(0x00506146, void, __cdecl, FettDb_Fn506146, (void));
RE_FUNC(0x00503F46, void, __cdecl, FettDb_Shutdown, (void));
RE_FUNC(0x0050841B, void, __cdecl, FettGui_Fn50841b, (void));
RE_FUNC(0x004ECC05, void, __cdecl, FettObject_Destroy, (FettObject * obj));
RE_FUNC(0x004EDE73, s32, __cdecl, FettObject_HandleInput,
        (s32 screen, s32 flag, s32 mx, s32 my, s32 buttons, s32 wheel, s32 ticks, s32 a7, s32 *a8));
RE_FUNC(0x004F7CFC, void, __cdecl, FettNavMap_Refresh, (FettObject * obj, s32 force));
RE_FUNC(0x004F7581, s32, __cdecl, FettMapNode_Fn4f7581, (s32 arg));
RE_FUNC(0x004FBE2E, void, __cdecl, FettField_Fn4fbe2e, (s32 arg));
RE_FUNC(0x005017BC, void, __cdecl, FettGraphic_Fn5017bc, (FettObject * obj, void *a, void *b, s32 c));
RE_FUNC(0x00550A90, void, __cdecl, LecList_Init, (void *list));
RE_FUNC(0x0059EC10, char *, __cdecl, Crt_Strcpy, (char *dst, const char *src));
RE_FUNC(0x005A1A60, void *, __cdecl, Crt_Memcpy, (void *dst, const void *src, u32 n));
RE_FUNC(0x0050309C, void, __cdecl, FettDirty_AddRect, (InsaneRect * r));

typedef s32(__cdecl * SvcFn)(...);   // any cdecl service slot

// ---- shell state --------------------------------------------------------------------------------
#define g_fettScreen RE_GLOBAL(0x00658E08, s32)   // the shell's screen bitmap
#define g_bitmapSvc  RE_GLOBAL(0x0070860C, void **)
#define g_videoSvc   RE_GLOBAL(0x0070861C, void **)
#define g_gameSvc    RE_GLOBAL(0x00708638, void **)
#define g_guiSvc     RE_GLOBAL(0x00708640, void **)
#define g_scriptSvc  RE_GLOBAL(0x00708664, void **)

// 004eac5e
void __cdecl Fett_Shutdown(void)
{
    FettDb_Fn506146();
    FettDb_Shutdown();
    FettGui_Fn50841b();
    ((void(__cdecl *)(s32 *))g_bitmapSvc[2])(&g_fettScreen);   // BITMAP service +8: free *pp and clear it
}
RE_HOOK(0x004EAC5E, Fett_Shutdown);

// 004eb162: script native, copies the raw screen via VIDEO service +8.
s32 __cdecl gra_BlitRawScreen(void)
{
    ((SvcFn)g_videoSvc[2])(g_fettScreen, 0, 0, 0);
    return 0;
}
RE_HOOK(0x004EB162, gra_BlitRawScreen);

// 004ec2b4: feeds the sampled input and the clock to the object walk.
s32 __cdecl Fett_InputToObjects(void)
{
    return FettObject_HandleInput(g_fettScreen, 0, RE_GLOBAL(0x00658E2C, s32), RE_GLOBAL(0x00658E30, s32),
                                  RE_GLOBAL(0x00658E38, s32), RE_GLOBAL(0x00658E3C, s32),
                                  RE_GLOBAL(0x00658E20, s32), RE_GLOBAL(0x00658DF4, s32),
                                  &RE_GLOBAL(0x00658E00, s32));
}
RE_HOOK(0x004EC2B4, Fett_InputToObjects);

// ---- screen object list -------------------------------------------------------------------------
// Sentinel LecNode at 0x7085f0 (next at +4 = 0x7085f4, end marker 0x7085f8).
#define OBJ_LIST_FIRST RE_GLOBAL(0x007085F4, FettObject *)
#define OBJ_LIST_END   ((FettObject *)RE_ADDR(0x007085F8))

// 004ec9b8: destroys every object (each Destroy unlinks itself from the list).
void __cdecl FettObject_DestroyAll(void)
{
    while (OBJ_LIST_FIRST != OBJ_LIST_END)
        FettObject_Destroy(OBJ_LIST_FIRST);
    RE_GLOBAL(0x00659984, s32) = 0;
}
RE_HOOK(0x004EC9B8, FettObject_DestroyAll);

// 004ec973: destroys all objects, then releases every class module acquired at startup
// (table at 0x6596f0, 3 words per class, count at 0x659988) through the LecShare host (0x708614).
void __cdecl FettObject_Cleanup(void)
{
    FettObject_DestroyAll();
    for (s32 i = 0; i < RE_GLOBAL(0x00659988, s32); i++)
        ((SvcFn)RE_GLOBAL(0x00708614, void **)[3])(RE_ARRAY(0x006596F0, void *)[i * 3]);
}
RE_HOOK(0x004EC973, FettObject_Cleanup);

// 004eca7c: sets the highlighted object (0x659990) and, unless 0x659994 is set, tells the GAME-side
// service (slot +0x28) its name (0 for no object).
void __cdecl FettObject_SetHilite(FettObject *obj)
{
    RE_GLOBAL(0x00659990, FettObject *) = obj;
    if (RE_GLOBAL(0x00659994, s32) == 0) {
        const char *name = RE_GLOBAL(0x00659990, FettObject *) ? RE_GLOBAL(0x00659990, FettObject *)->name : 0;
        ((SvcFn)g_gameSvc[10])(name);
    }
}
RE_HOOK(0x004ECA7C, FettObject_SetHilite);

// 004edb86: number of objects in the list.
s32 __cdecl FettObject_Count(void)
{
    s32 n = 0;
    for (FettObject *o = OBJ_LIST_FIRST; o != OBJ_LIST_END; o = *(FettObject **)((u8 *)o + 4))
        n++;
    return n;
}
RE_HOOK(0x004EDB86, FettObject_Count);

// ---- link list ----------------------------------------------------------------------------------
// 004f1f87: clears word +0x2c of every link record (list 0x6599d0, next at +0) whose word +0x44 == key.
void __cdecl FettObject_Fn4f1f87(s32 key)
{
    for (u32 *n = RE_GLOBAL(0x006599D8, u32 *); n != (u32 *)RE_ADDR(0x006599D0); n = (u32 *)*n) {
        if ((s32)n[0x11] == key)
            n[0xb] = 0;
    }
}
RE_HOOK(0x004F1F87, FettObject_Fn4f1f87);

// 004f2225: SCRIPT service key filter: codes 0x5b/0x5d are refused when the key's state (+0x1c) is
// above 0x100; otherwise slot +0x14 handles it.
s32 __cdecl FettObject_Fn4f2225(s32 key, s32 code)
{
    if ((code == 0x5b || code == 0x5d) && ((s32(__cdecl *)(s32))g_scriptSvc[7])(key) > 0x100)
        return 0;
    return ((s32(__cdecl *)(s32, s32))g_scriptSvc[5])(key, code);
}
RE_HOOK(0x004F2225, FettObject_Fn4f2225);

// 004f265a: DEBUG=swe_link_debug slot 0, strings in .rdata.
char *__cdecl FettLink_DebugDescribe(s32 what)
{
    switch (what) {
    case 0: return RE_ARRAY(0x0060EBD4, char);
    case 1: return RE_ARRAY(0x0060EBE0, char);
    case 2: return RE_ARRAY(0x0060EC00, char);
    default: return RE_ARRAY(0x00669A2C, char);
    }
}
RE_HOOK(0x004F265A, FettLink_DebugDescribe);

// ---- classes ------------------------------------------------------------------------------------
// 004f2beb: anim debug switch: 0/1 set, 2 toggles.
void __cdecl FettAnim_Fn4f2beb(u32 mode)
{
    if (mode == 1 || mode == 0)
        RE_GLOBAL(0x00669ADC, u32) = mode;
    else if (mode == 2)
        RE_GLOBAL(0x00669ADC, u32) = (RE_GLOBAL(0x00669ADC, u32) == 0);
}
RE_HOOK(0x004F2BEB, FettAnim_Fn4f2beb);

s32 __cdecl FettMapNode_Startup(void)   // 004f5c3d
{
    LecList_Init(RE_ARRAY(0x0066C530, u8));
    LecList_Init(RE_ARRAY(0x0066C550, u8));
    RE_GLOBAL(0x0066C564, s32) = 0;
    RE_GLOBAL(0x0066C330, s32) = 0;
    return 0;
}
RE_HOOK(0x004F5C3D, FettMapNode_Startup);

// 004f7538: GUI service +0x94 (pick-from-list dialog) with Fn4f7581 as the callback; returns the
// callback's result for the picked entry or 0.
s32 __cdecl FettMapNode_Fn4f7538(s32 prompt)
{
    s32 picked = 0;
    typedef s32(__cdecl * PickFn)(s32, s32, s32, s32, s32 *, void *);
    if (((PickFn)g_guiSvc[0x94 / 4])(0, prompt, RE_GLOBAL(0x0066C564, s32), 1, &picked, (void *)RE_CODE(0x004F7581)) == 0)
        return FettMapNode_Fn4f7581(picked);
    return 0;
}
RE_HOOK(0x004F7538, FettMapNode_Fn4f7538);

// 004f940e: EditText of the navmap: ask for a node ("Move to node") and store its name at +0x2f0.
void __cdecl FettNavMap_EditText(FettObject *obj)
{
    const char *node = (const char *)FettMapNode_Fn4f7538(RE_ADDR(0x00613680));
    if (node) {
        Crt_Strcpy((char *)obj + 0x2f0, node);
        FettNavMap_Refresh(obj, 1);
    }
}
RE_HOOK(0x004F940E, FettNavMap_EditText);

// 004fade4 / 004fae1b: radio value (message 0x100) lives at +0x228.
s32 __cdecl FettRadio_SetValue(FettObject *obj, s32 msg, s32 value)
{
    if (msg == 0x100 && *(s32 *)((u8 *)obj + 0x228) != value) {
        *(s32 *)((u8 *)obj + 0x228) = value;
        *(s32 *)((u8 *)obj + 0x2d8) = 0;
    }
    return 0;
}
RE_HOOK(0x004FADE4, FettRadio_SetValue);
s32 __cdecl FettRadio_GetValue(FettObject *obj, s32 msg, s32 *out)
{
    if (msg == 0x100 && out)
        *out = *(s32 *)((u8 *)obj + 0x228);
    return 0;
}
RE_HOOK(0x004FAE1B, FettRadio_GetValue);

// 004fbe07: field MouseEvent-like slot: code 7 -> Fn4fbe2e(0x670180).
s32 __cdecl FettField_Fn4fbe07(s32 a, s32 b, s32 code)
{
    (void)a; (void)b;
    if (code == 7)
        FettField_Fn4fbe2e(RE_GLOBAL(0x00670180, s32));
    return 0;
}
RE_HOOK(0x004FBE07, FettField_Fn4fbe07);

// 004fc32b: Refresh: drops the cached image (+0x1e0) through the GUI service (+0x1c), marks stale.
void __cdecl FettField_Refresh(FettObject *obj, s32 force)
{
    (void)force;
    u8 *o = (u8 *)obj;
    if (*(s32 *)(o + 0x1e0) != 0)
        ((SvcFn)g_guiSvc[7])(o + 0x1e0);
    *(s32 *)(o + 0x1f0) = 0;
}
RE_HOOK(0x004FC32B, FettField_Refresh);

// 004fc367: Layout: first time after a refresh, the object's rect (+0x34) becomes dirty.
void __cdecl FettField_Layout(FettObject *obj)
{
    u8 *o = (u8 *)obj;
    if (*(s32 *)(o + 0x1f0) == 0) {
        FettDirty_AddRect((InsaneRect *)(o + 0x34));
        *(s32 *)(o + 0x1f0) = 1;
    }
}
RE_HOOK(0x004FC367, FettField_Layout);

// 004fc4a2: text object: message 5 (object pointer in the fourth argument) marks it stale.
s32 __cdecl FettText_Fn4fc4a2(s32 a, s32 msg, s32 c, u8 *obj)
{
    (void)a; (void)c;
    if (msg == 5)
        *(s32 *)(obj + 0x1f0) = 0;
    return 0;
}
RE_HOOK(0x004FC4A2, FettText_Fn4fc4a2);

// 004ff910: Refresh: rebuilds the cached layout.
void __cdecl FettGraphic_Refresh(FettObject *obj, s32 force)
{
    (void)force;
    FettGraphic_Fn5017bc(obj, (u8 *)obj + 0x200, (u8 *)obj + 0x2c8, 0);
    *(s32 *)((u8 *)obj + 0xb58) = 0;
}
RE_HOOK(0x004FF910, FettGraphic_Refresh);

// 005022f1: graphic palette entry: optionally copies the 0x400 byte table (+0x14) to dst, returns
// entry idx of the table at +0x414.
s32 __cdecl FettGraphic_Fn5022f1(u8 *g, s32 idx, void *dst)
{
    if (!g)
        return 0;
    if (dst)
        Crt_Memcpy(dst, g + 0x14, 0x400);
    return (*(s32 **)(g + 0x414))[idx];
}
RE_HOOK(0x005022F1, FettGraphic_Fn5022f1);

// ---- GAME service: high score and game data -----------------------------------------------------
s32 __cdecl FettApi_SetHighScore(s32 a, s32 b, s32 c, s32 d)   // 00503656
{
    return ((s32(__cdecl *)(s32, s32, s32, s32))g_gameSvc[5])(a, b, c, d);
}
RE_HOOK(0x00503656, FettApi_SetHighScore);
s32 __cdecl FettApi_GetGameData(s32 a, s32 b, s32 c, s32 d, s32 e)   // 0050369a
{
    return ((s32(__cdecl *)(s32, s32, s32, s32, s32))g_gameSvc[6])(a, b, c, d, e);
}
RE_HOOK(0x0050369A, FettApi_GetGameData);
s32 __cdecl FettApi_SetGameData(s32 a, s32 b, s32 c, s32 d, s32 e)   // 005036bf
{
    return ((s32(__cdecl *)(s32, s32, s32, s32, s32))g_gameSvc[7])(a, b, c, d, e);
}
RE_HOOK(0x005036BF, FettApi_SetGameData);
