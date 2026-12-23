// Fett/source/*: the small functions of the shell: empty slots of the screen object class vtables,
// one-line service forwarders (FettApi_*, reg_*, ctl_KeyboardQuery) and module register helpers.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// Every class (anim, scroll, mapnode, navmap, radio, arrow, field, text, graphic) publishes a
// 19 slot FettScrObjVtbl; slots a class does not need point at an empty function of its own
// (MSVC emits one per class). They are all hooked so that nothing in the shell still runs original code.
#include "re/hook.h"
#include "Libs/insane/source/insane.h"
#include "Fett/source/fett.h"
#include "O_map.h"
typedef struct FettObject FettObject;
RE_VAR(0x0066C540, FettObject *, g_navmapObj);
RE_VAR_DEF(0x0066C540, 0x4, FettObject *, g_navmapObj);
#define g_linkLastHandle       RE_GLOBAL(0x00669A14, s32)   // last handle given out by FettObject_Fn4f1e90 for the links of an object
#define k_strObjectModuleUnpub RE_ARRAY(0x0060E32C, char)   // "LECMODULE=swe_object"
#define k_strDebugModuleUnpub  RE_ARRAY(0x0060EC6C, char)   // "LECMODULE=swe_debug"

// ---- originals still called by address ---------------------------------------------------------
RE_FUNC(0x004E8D94, u8, __cdecl, KbdMod_GetKeyState, (s32 scan));
RE_FUNC(0x004EC7E6, s32, __cdecl, FettObject_EnumerateClasses, (void));
RE_FUNC(0x004EC973, void, __cdecl, FettObject_Cleanup, (void));
RE_FUNC(0x004F1A14, void, __cdecl, FettLink_FreeLists, (void));
RE_FUNC(0x004F19AB, void, __cdecl, FettLink_FreeAll, (void));
RE_FUNC(0x004F30FC, void, __cdecl, FettAnim_Refresh, (FettObject * obj, s32 force));
RE_FUNC(0x004FC32B, void, __cdecl, FettField_Refresh, (FettObject * obj, s32 force));
RE_FUNC(0x0050168B, void, __cdecl, FettGraphic_Fn50168b, (void));
RE_FUNC(0x00506B4F, s32, __cdecl, FettView_Load, (const char *dir, const char *file, s32 isSubView, s32 keep));

// ---- empty class slots -------------------------------------------------------------------------
// void, no work (push ebp; mov ebp,esp; pop ebp; ret)
#define EMPTY_SLOT(name) \
    void __cdecl name(void) {}
// returns 0
#define ZERO_SLOT(name) \
    s32 __cdecl name(void) { return 0; }
// copies its one argument into a dead local, returns nothing
#define ARG_SLOT(name) \
    void __cdecl name(void *a) { (void)a; }

EMPTY_SLOT(FettAnim_Shutdown); RE_HOOK(0x004F2C8E, FettAnim_Shutdown);
EMPTY_SLOT(FettAnim_Slot5); RE_HOOK(0x004F30E4, FettAnim_Slot5);
EMPTY_SLOT(FettAnim_Slot6); RE_HOOK(0x004F30E9, FettAnim_Slot6);
ARG_SLOT(FettAnim_Slot7); RE_HOOK(0x004F30EE, FettAnim_Slot7);
EMPTY_SLOT(FettAnim_Slot14); RE_HOOK(0x004F389B, FettAnim_Slot14);
EMPTY_SLOT(FettAnim_Fn4f39cc); RE_HOOK(0x004F39CC, FettAnim_Fn4f39cc);
ZERO_SLOT(FettAnim_Startup); RE_HOOK(0x004F2C87, FettAnim_Startup);
ZERO_SLOT(FettAnim_ResizeQuery); RE_HOOK(0x004F38A0, FettAnim_ResizeQuery);
ZERO_SLOT(FettAnim_MouseEvent); RE_HOOK(0x004F38A7, FettAnim_MouseEvent);

EMPTY_SLOT(FettScroll_Shutdown); RE_HOOK(0x004F3B2E, FettScroll_Shutdown);
EMPTY_SLOT(FettScroll_Slot5); RE_HOOK(0x004F4033, FettScroll_Slot5);
EMPTY_SLOT(FettScroll_Slot6); RE_HOOK(0x004F4038, FettScroll_Slot6);
EMPTY_SLOT(FettScroll_Slot7); RE_HOOK(0x004F403D, FettScroll_Slot7);
EMPTY_SLOT(FettScroll_Slot13); RE_HOOK(0x004F571A, FettScroll_Slot13);
EMPTY_SLOT(FettScroll_Slot14); RE_HOOK(0x004F571F, FettScroll_Slot14);
ZERO_SLOT(FettScroll_Startup); RE_HOOK(0x004F3B27, FettScroll_Startup);
ZERO_SLOT(FettScroll_ResizeQuery); RE_HOOK(0x004F5724, FettScroll_ResizeQuery);

EMPTY_SLOT(FettMapNode_Shutdown); RE_HOOK(0x004F5C72, FettMapNode_Shutdown);
EMPTY_SLOT(FettMapNode_Slot5); RE_HOOK(0x004F6239, FettMapNode_Slot5);
EMPTY_SLOT(FettMapNode_Slot6); RE_HOOK(0x004F623E, FettMapNode_Slot6);
ARG_SLOT(FettMapNode_Slot7); RE_HOOK(0x004F6243, FettMapNode_Slot7);
EMPTY_SLOT(FettMapNode_Slot13); RE_HOOK(0x004F7638, FettMapNode_Slot13);
EMPTY_SLOT(FettMapNode_Slot14); RE_HOOK(0x004F763D, FettMapNode_Slot14);
ZERO_SLOT(FettMapNode_MouseEvent); RE_HOOK(0x004F7650, FettMapNode_MouseEvent);
ZERO_SLOT(FettMapNode_SetValue); RE_HOOK(0x004F7657, FettMapNode_SetValue);
ZERO_SLOT(FettMapNode_GetValue); RE_HOOK(0x004F765E, FettMapNode_GetValue);

EMPTY_SLOT(FettNavMap_Slot5); RE_HOOK(0x004F7CE4, FettNavMap_Slot5);
EMPTY_SLOT(FettNavMap_Slot6); RE_HOOK(0x004F7CE9, FettNavMap_Slot6);
ARG_SLOT(FettNavMap_Slot7); RE_HOOK(0x004F7CEE, FettNavMap_Slot7);
EMPTY_SLOT(FettNavMap_Slot14); RE_HOOK(0x004F9AFE, FettNavMap_Slot14);
ZERO_SLOT(FettNavMap_ResizeQuery); RE_HOOK(0x004F9B03, FettNavMap_ResizeQuery);
ZERO_SLOT(FettNavMap_MouseEvent); RE_HOOK(0x004F9B0A, FettNavMap_MouseEvent);
ZERO_SLOT(FettNavMap_SetValue); RE_HOOK(0x004F9B11, FettNavMap_SetValue);
ZERO_SLOT(FettNavMap_GetValue); RE_HOOK(0x004F9B18, FettNavMap_GetValue);

EMPTY_SLOT(FettRadio_Shutdown); RE_HOOK(0x004F9C1E, FettRadio_Shutdown);
EMPTY_SLOT(FettRadio_Slot5); RE_HOOK(0x004FA27B, FettRadio_Slot5);
EMPTY_SLOT(FettRadio_Slot6); RE_HOOK(0x004FA280, FettRadio_Slot6);
EMPTY_SLOT(FettRadio_Slot7); RE_HOOK(0x004FA285, FettRadio_Slot7);
EMPTY_SLOT(FettRadio_Slot13); RE_HOOK(0x004FAD1D, FettRadio_Slot13);
EMPTY_SLOT(FettRadio_Slot14); RE_HOOK(0x004FAD22, FettRadio_Slot14);
ZERO_SLOT(FettRadio_Startup); RE_HOOK(0x004F9C17, FettRadio_Startup);
ZERO_SLOT(FettRadio_ResizeQuery); RE_HOOK(0x004FAD27, FettRadio_ResizeQuery);

EMPTY_SLOT(FettArrow_Shutdown); RE_HOOK(0x004FAEAE, FettArrow_Shutdown);
EMPTY_SLOT(FettArrow_Slot5); RE_HOOK(0x004FB1D4, FettArrow_Slot5);
EMPTY_SLOT(FettArrow_Slot6); RE_HOOK(0x004FB1D9, FettArrow_Slot6);
EMPTY_SLOT(FettArrow_Slot7); RE_HOOK(0x004FB1DE, FettArrow_Slot7);
EMPTY_SLOT(FettArrow_Refresh); RE_HOOK(0x004FB1E3, FettArrow_Refresh);
EMPTY_SLOT(FettArrow_EditText); RE_HOOK(0x004FBCD6, FettArrow_EditText);
EMPTY_SLOT(FettArrow_Slot13); RE_HOOK(0x004FBFA2, FettArrow_Slot13);
EMPTY_SLOT(FettArrow_Slot14); RE_HOOK(0x004FBFA7, FettArrow_Slot14);
ZERO_SLOT(FettArrow_Startup); RE_HOOK(0x004FAEA7, FettArrow_Startup);
ZERO_SLOT(FettArrow_ResizeQuery); RE_HOOK(0x004FBFAC, FettArrow_ResizeQuery);
ZERO_SLOT(FettArrow_MouseEvent); RE_HOOK(0x004FBFB3, FettArrow_MouseEvent);
ZERO_SLOT(FettArrow_SetValue); RE_HOOK(0x004FBFBA, FettArrow_SetValue);
ZERO_SLOT(FettArrow_GetValue); RE_HOOK(0x004FBFC1, FettArrow_GetValue);

EMPTY_SLOT(FettField_Shutdown); RE_HOOK(0x004FC03E, FettField_Shutdown);
EMPTY_SLOT(FettField_Slot5); RE_HOOK(0x004FC313, FettField_Slot5);
EMPTY_SLOT(FettField_Slot6); RE_HOOK(0x004FC318, FettField_Slot6);
ARG_SLOT(FettField_Slot7); RE_HOOK(0x004FC31D, FettField_Slot7);
EMPTY_SLOT(FettField_Slot13); RE_HOOK(0x004FC534, FettField_Slot13);
EMPTY_SLOT(FettField_Slot14); RE_HOOK(0x004FC539, FettField_Slot14);
ZERO_SLOT(FettField_Startup); RE_HOOK(0x004FC037, FettField_Startup);
ZERO_SLOT(FettField_ResizeQuery); RE_HOOK(0x004FC53E, FettField_ResizeQuery);
ZERO_SLOT(FettField_MouseEvent); RE_HOOK(0x004FC545, FettField_MouseEvent);
ZERO_SLOT(FettField_SetValue); RE_HOOK(0x004FC54C, FettField_SetValue);   // (obj, msg): stores both in dead locals

EMPTY_SLOT(FettText_Shutdown); RE_HOOK(0x004FC64E, FettText_Shutdown);
EMPTY_SLOT(FettText_Slot6); RE_HOOK(0x004FCF03, FettText_Slot6);
ARG_SLOT(FettText_Slot7); RE_HOOK(0x004FCF08, FettText_Slot7);
EMPTY_SLOT(FettText_Slot13); RE_HOOK(0x004FEC86, FettText_Slot13);
EMPTY_SLOT(FettText_Slot14); RE_HOOK(0x004FEC8B, FettText_Slot14);
ZERO_SLOT(FettText_Startup); RE_HOOK(0x004FC647, FettText_Startup);
ZERO_SLOT(FettText_ResizeQuery); RE_HOOK(0x004FEC90, FettText_ResizeQuery);
ZERO_SLOT(FettText_MouseEvent); RE_HOOK(0x004FEC97, FettText_MouseEvent);

EMPTY_SLOT(FettGraphic_Slot5); RE_HOOK(0x004FF901, FettGraphic_Slot5);
EMPTY_SLOT(FettGraphic_Slot6); RE_HOOK(0x004FF906, FettGraphic_Slot6);
EMPTY_SLOT(FettGraphic_Slot7); RE_HOOK(0x004FF90B, FettGraphic_Slot7);
ARG_SLOT(FettGraphic_Slot14); RE_HOOK(0x005011AB, FettGraphic_Slot14);
ZERO_SLOT(FettGraphic_MouseEvent); RE_HOOK(0x005026DE, FettGraphic_MouseEvent);

void __cdecl FettText_Slot5(void) { FettLink_FreeLists(); }                        // 004fcef9
RE_HOOK(0x004FCEF9, FettText_Slot5);
void __cdecl FettGraphic_Shutdown(void) { FettGraphic_Fn50168b(); }                // 004ff347
RE_HOOK(0x004FF347, FettGraphic_Shutdown);

// EditText slot: just a forced refresh.
void __cdecl FettAnim_EditText(FettObject *obj) { FettAnim_Refresh(obj, 1); }      // 004f3630
RE_HOOK(0x004F3630, FettAnim_EditText);
void __cdecl FettField_EditText(FettObject *obj) { FettField_Refresh(obj, 1); }    // 004fc4c5
RE_HOOK(0x004FC4C5, FettField_EditText);

// 004f7642: mapnode accepts every resize handle except 9.
s32 __cdecl FettMapNode_ResizeQuery(FettObject *obj, s32 handle)
{
    (void)obj;
    return handle != 9;
}
RE_HOOK(0x004F7642, FettMapNode_ResizeQuery);

// 004f7620: name of the i-th link of the map node of the chooser (0x66c540).
void *__cdecl FettMapNode_Fn4f7620(s32 i)
{
    return ((FettMapNode *)g_navmapObj)->linkNames[i];
}
RE_HOOK(0x004F7620, FettMapNode_Fn4f7620);

// ---- module level helpers ----------------------------------------------------------------------
RE_VAR(0x006596E4, LecShareHost *, g_objectHost);
RE_VAR(0x00669A34, LecShareHost *, g_dbgHost);
typedef struct FettObject FettObject;
RE_VAR(0x0065998C, FettObject *, g_lastCodeObject);
RE_VAR(0x00659990, FettObject *, g_hilite);
typedef struct GuiWindow GuiWindow;
RE_VAR(0x0072B530, GuiWindow *, g_guiFocus);

s32 __cdecl FettObject_Unregister(void) { return g_objectHost->Unpublish(k_strObjectModuleUnpub); }   // 004ec7bd
RE_HOOK(0x004EC7BD, FettObject_Unregister);
s32 __cdecl FettDebug_Unregister(void) { return g_dbgHost->Unpublish(k_strDebugModuleUnpub); }     // 004f26dd
RE_HOOK(0x004F26DD, FettDebug_Unregister);

s32 __cdecl FettObject_Startup(void) { return FettObject_EnumerateClasses(); }   // 004ec7d2
RE_HOOK(0x004EC7D2, FettObject_Startup);
void __cdecl FettObject_Shutdown(void) { FettObject_Cleanup(); }                 // 004ec7dc
RE_HOOK(0x004EC7DC, FettObject_Shutdown);
void __cdecl FettLink_Shutdown(void)                                             // 004f1476
{
    FettLink_FreeLists();
    FettLink_FreeAll();
}
RE_HOOK(0x004F1476, FettLink_Shutdown);

void *__cdecl obj_ObjectGetCurrent(void) { return g_lastCodeObject; }   // 004ef0b3
RE_HOOK(0x004EF0B3, obj_ObjectGetCurrent);
void *__cdecl obj_ObjectGetHilite(void) { return g_hilite; }    // 004ef0bd
RE_HOOK(0x004EF0BD, obj_ObjectGetHilite);

void __cdecl FettLink_DebugSetFlags(u32 flags) { g_linkDebugFlags = flags; }   // 004f2696
RE_HOOK(0x004F2696, FettLink_DebugSetFlags);
u32 __cdecl FettLink_DebugGetFlags(void) { return g_linkDebugFlags; }          // 004f26a3
RE_HOOK(0x004F26A3, FettLink_DebugGetFlags);

// 004f1e90: a new handle for the links of an object: adds 1 to g_linkLastHandle and returns it.
s32 __cdecl FettObject_Fn4f1e90(void)
{
    g_linkLastHandle++;
    return g_linkLastHandle;
}
RE_HOOK(0x004F1E90, FettObject_Fn4f1e90);

// 004f220a: returns g_linkHitHandle and (if out != 0) g_linkHitChanged through out.
s32 __cdecl FettObject_Fn4f220a(s32 *out)
{
    if (out)
        *out = g_linkHitChanged;
    return g_linkHitHandle;
}
RE_HOOK(0x004F220A, FettObject_Fn4f220a);

// ---- service forwarders ------------------------------------------------------------------------
// GAME service (0x708638, the table): +0 start, +4 pause, +8 saved games, +0xc set saved game,
// +0x10 high scores. FettApi_* are the script side wrappers.
RE_VAR(0x00708638, void* *, g_gameSvc);
RE_VAR_DEF(0x00708638, 0x4, void* *, g_gameSvc);
RE_VAR(0x0070864C, void* *, g_inputSvc_m);
typedef s32(__cdecl * SvcFn0)(void);
typedef s32(__cdecl * SvcFn1)(s32);
typedef s32(__cdecl * SvcFn2)(s32, s32);
typedef s32(__cdecl * SvcFn3)(s32, s32, s32);

s32 __cdecl FettApi_GetSavedGames(s32 a) { return ((SvcFn1)g_gameSvc[2])(a); }                 // 00503610
RE_HOOK(0x00503610, FettApi_GetSavedGames);
s32 __cdecl FettApi_SetSavedGame(s32 a, s32 b, s32 c) { return ((SvcFn3)g_gameSvc[3])(a, b, c); }   // 00503625
RE_HOOK(0x00503625, FettApi_SetSavedGame);
s32 __cdecl FettApi_GetHighScores(s32 a) { return ((SvcFn1)g_gameSvc[4])(a); }                 // 00503641
RE_HOOK(0x00503641, FettApi_GetHighScores);
s32 __cdecl FettApi_StartGame(void) { ((SvcFn0)g_gameSvc[0])(); return 1; }                     // 00503677
RE_HOOK(0x00503677, FettApi_StartGame);
s32 __cdecl FettApi_PauseGame(void) { ((SvcFn0)g_gameSvc[1])(); return 1; }                     // 00503688
RE_HOOK(0x00503688, FettApi_PauseGame);

// 005037a0 / 00503888: SCRIPT call context: sleep request and thread group.
s32 __cdecl FettApi_Sleep(ClamiNativeCtx *ctx) { ctx->yield = 1; return 0; }
RE_HOOK(0x005037A0, FettApi_Sleep);
s32 __cdecl FettApi_Priority(ClamiNativeCtx *ctx, s16 priority) { ctx->group = priority; return 0; }
RE_HOOK(0x00503888, FettApi_Priority);

s32 __cdecl anm_AnimSetRate(void) { return 0; }              // 00503a5d (script native stub)
RE_HOOK(0x00503A5D, anm_AnimSetRate);
s32 __cdecl gra_XYPrintTres(void) { return -1; }             // 00503de5 (script native stub)
RE_HOOK(0x00503DE5, gra_XYPrintTres);

// KEYBOARD service (0x70864c) +4: key query.
s32 __cdecl ctl_KeyboardQuery(s32 a) { return ((SvcFn1)g_inputSvc_m[1])(a); }   // 00503a64
RE_HOOK(0x00503A64, ctl_KeyboardQuery);
s32 __cdecl ctl_KeyboardGetKeyState(s32 scan) { return KbdMod_GetKeyState(scan); }   // 004ec122
RE_HOOK(0x004EC122, ctl_KeyboardGetKeyState);

// REGISTRY service (0x708628): +4 read value, +8 write value, +0xc read data, +0x10 write data, +0x18 write string.
RE_VAR(0x00708628, void **, g_registrySvc);
RE_VAR_DEF(0x00708628, 0x4, void **, g_registrySvc);
typedef s32(__cdecl * RegValueFn)(const char *, s32);
typedef s32(__cdecl * RegReadFn)(const char *);
typedef s32(__cdecl * RegDataFn)(const char *, void *, s32);
typedef s32(__cdecl * RegStringFn)(const char *, const char *);
s32 __cdecl reg_RegistryWriteValue(const char *a, s32 b) { return ((RegValueFn)g_registrySvc[2])(a, b); }  // 00503a99
RE_HOOK(0x00503A99, reg_RegistryWriteValue);
s32 __cdecl reg_RegistryReadValue(const char *a) { return ((RegReadFn)g_registrySvc[1])(a); }       // 00503ab2
RE_HOOK(0x00503AB2, reg_RegistryReadValue);
s32 __cdecl reg_RegistryWriteData(const char *a, void *b, s32 c) { return ((RegDataFn)g_registrySvc[4])(a, b, c); }   // 00503ac7
RE_HOOK(0x00503AC7, reg_RegistryWriteData);
s32 __cdecl reg_RegistryReadData(const char *a, void *b, s32 c) { return ((RegDataFn)g_registrySvc[3])(a, b, c); }    // 00503ae3
RE_HOOK(0x00503AE3, reg_RegistryReadData);
s32 __cdecl reg_RegistryWriteString(const char *a, const char *b) { return ((RegStringFn)g_registrySvc[6])(a, b); }      // 00503aff
RE_HOOK(0x00503AFF, reg_RegistryWriteString);

s32 __cdecl FettGui_LoadViewByName(const char *dir, const char *file)   // 00506607
{
    return FettView_Load(dir, file, 1, 0);
}
RE_HOOK(0x00506607, FettGui_LoadViewByName);

// 005046e9: number of the current record of a database.
s32 __cdecl dbs_RecordTell(FettDb *db) { return db->cursor; }
RE_HOOK(0x005046E9, dbs_RecordTell);

// ---- image writer stubs ------------------------------------------------------------------------
s32 __cdecl ImgWriteTga_Setup(void *handle) { (void)handle; return 0; }   // 0053642a
RE_HOOK(0x0053642A, ImgWriteTga_Setup);
s32 __cdecl ImgWriteTga_Slot7(void) { return -1; }                         // 00536812
RE_HOOK(0x00536812, ImgWriteTga_Slot7);
s32 __cdecl ImgWriteTga_Slot8(void) { return -1; }                         // 0053681a
RE_HOOK(0x0053681A, ImgWriteTga_Slot8);
s32 __cdecl ImgWriteAuto_Accepts(const char *name, s32 pass) { (void)name; (void)pass; return 0; }   // 00536a8e
RE_HOOK(0x00536A8E, ImgWriteAuto_Accepts);

// ---- GUI window stubs and default dialog procedures --------------------------------------------
GuiWindow *__cdecl Win_GetFocus(void) { return g_guiFocus; }  // 005675f3
RE_HOOK(0x005675F3, Win_GetFocus);

// 00567fec / 00568002: window procedures of modal "accept" dialogs: message 5 (key) sets *accepted
// (arg 3); the Enter variant only for key 0x1e. Return 0.
s32 __cdecl Gui_ProcAcceptDefault(GuiWindow *a0, s32 msg, s32 a2, s32 *accepted)
{
    (void)a0; (void)a2;
    if (msg == 5)
        *accepted = 1;
    return 0;
}
RE_HOOK(0x00567FEC, Gui_ProcAcceptDefault);
s32 __cdecl Gui_ProcAcceptEnter(GuiWindow *a0, s32 msg, s32 key, s32 *accepted)
{
    (void)a0;
    if (msg == 5 && key == 0x1e)
        *accepted = 1;
    return 0;
}
RE_HOOK(0x00568002, Gui_ProcAcceptEnter);

// 005611c8: p + (c << 8) + b (byte offset into a 256 wide image).
u8 *__cdecl WobEdit_Fn5611c8(u8 *p, s32 b, s32 c) { return p + (c << 8) + b; }
RE_HOOK(0x005611C8, WobEdit_Fn5611c8);
