// Fett/source/*: the small functions of the shell: empty slots of the screen object class vtables,
// one-line service forwarders (FettApi_*, reg_*, ctl_KeyboardQuery) and module register helpers.
// Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/fett.md.
//
// Every class (anim, scroll, mapnode, navmap, radio, arrow, field, text, graphic) publishes a
// 19 slot FettScrObjVtbl; slots a class does not need point at an empty function of its own
// (MSVC emits one per class). They are all hooked so that nothing in the shell still runs original code.
#include "re/hook.h"
#include "insane/insane.h"
#include "fett/fett.h"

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
#define EMPTY_SLOT(name, addr) \
    void __cdecl name(void) {} \
    RE_HOOK(addr, name)
// returns 0
#define ZERO_SLOT(name, addr) \
    s32 __cdecl name(void) { return 0; } \
    RE_HOOK(addr, name)
// copies its one argument into a dead local, returns nothing
#define ARG_SLOT(name, addr) \
    void __cdecl name(void *a) { (void)a; } \
    RE_HOOK(addr, name)

EMPTY_SLOT(FettAnim_Shutdown, 0x004F2C8E);
EMPTY_SLOT(FettAnim_Slot5, 0x004F30E4);
EMPTY_SLOT(FettAnim_Slot6, 0x004F30E9);
ARG_SLOT(FettAnim_Slot7, 0x004F30EE);
EMPTY_SLOT(FettAnim_Slot14, 0x004F389B);
EMPTY_SLOT(FettAnim_Fn4f39cc, 0x004F39CC);
ZERO_SLOT(FettAnim_Startup, 0x004F2C87);
ZERO_SLOT(FettAnim_ResizeQuery, 0x004F38A0);
ZERO_SLOT(FettAnim_MouseEvent, 0x004F38A7);

EMPTY_SLOT(FettScroll_Shutdown, 0x004F3B2E);
EMPTY_SLOT(FettScroll_Slot5, 0x004F4033);
EMPTY_SLOT(FettScroll_Slot6, 0x004F4038);
EMPTY_SLOT(FettScroll_Slot7, 0x004F403D);
EMPTY_SLOT(FettScroll_Slot13, 0x004F571A);
EMPTY_SLOT(FettScroll_Slot14, 0x004F571F);
ZERO_SLOT(FettScroll_Startup, 0x004F3B27);
ZERO_SLOT(FettScroll_ResizeQuery, 0x004F5724);

EMPTY_SLOT(FettMapNode_Shutdown, 0x004F5C72);
EMPTY_SLOT(FettMapNode_Slot5, 0x004F6239);
EMPTY_SLOT(FettMapNode_Slot6, 0x004F623E);
ARG_SLOT(FettMapNode_Slot7, 0x004F6243);
EMPTY_SLOT(FettMapNode_Slot13, 0x004F7638);
EMPTY_SLOT(FettMapNode_Slot14, 0x004F763D);
ZERO_SLOT(FettMapNode_MouseEvent, 0x004F7650);
ZERO_SLOT(FettMapNode_SetValue, 0x004F7657);
ZERO_SLOT(FettMapNode_GetValue, 0x004F765E);

EMPTY_SLOT(FettNavMap_Slot5, 0x004F7CE4);
EMPTY_SLOT(FettNavMap_Slot6, 0x004F7CE9);
ARG_SLOT(FettNavMap_Slot7, 0x004F7CEE);
EMPTY_SLOT(FettNavMap_Slot14, 0x004F9AFE);
ZERO_SLOT(FettNavMap_ResizeQuery, 0x004F9B03);
ZERO_SLOT(FettNavMap_MouseEvent, 0x004F9B0A);
ZERO_SLOT(FettNavMap_SetValue, 0x004F9B11);
ZERO_SLOT(FettNavMap_GetValue, 0x004F9B18);

EMPTY_SLOT(FettRadio_Shutdown, 0x004F9C1E);
EMPTY_SLOT(FettRadio_Slot5, 0x004FA27B);
EMPTY_SLOT(FettRadio_Slot6, 0x004FA280);
EMPTY_SLOT(FettRadio_Slot7, 0x004FA285);
EMPTY_SLOT(FettRadio_Slot13, 0x004FAD1D);
EMPTY_SLOT(FettRadio_Slot14, 0x004FAD22);
ZERO_SLOT(FettRadio_Startup, 0x004F9C17);
ZERO_SLOT(FettRadio_ResizeQuery, 0x004FAD27);

EMPTY_SLOT(FettArrow_Shutdown, 0x004FAEAE);
EMPTY_SLOT(FettArrow_Slot5, 0x004FB1D4);
EMPTY_SLOT(FettArrow_Slot6, 0x004FB1D9);
EMPTY_SLOT(FettArrow_Slot7, 0x004FB1DE);
EMPTY_SLOT(FettArrow_Refresh, 0x004FB1E3);
EMPTY_SLOT(FettArrow_EditText, 0x004FBCD6);
EMPTY_SLOT(FettArrow_Slot13, 0x004FBFA2);
EMPTY_SLOT(FettArrow_Slot14, 0x004FBFA7);
ZERO_SLOT(FettArrow_Startup, 0x004FAEA7);
ZERO_SLOT(FettArrow_ResizeQuery, 0x004FBFAC);
ZERO_SLOT(FettArrow_MouseEvent, 0x004FBFB3);
ZERO_SLOT(FettArrow_SetValue, 0x004FBFBA);
ZERO_SLOT(FettArrow_GetValue, 0x004FBFC1);

EMPTY_SLOT(FettField_Shutdown, 0x004FC03E);
EMPTY_SLOT(FettField_Slot5, 0x004FC313);
EMPTY_SLOT(FettField_Slot6, 0x004FC318);
ARG_SLOT(FettField_Slot7, 0x004FC31D);
EMPTY_SLOT(FettField_Slot13, 0x004FC534);
EMPTY_SLOT(FettField_Slot14, 0x004FC539);
ZERO_SLOT(FettField_Startup, 0x004FC037);
ZERO_SLOT(FettField_ResizeQuery, 0x004FC53E);
ZERO_SLOT(FettField_MouseEvent, 0x004FC545);
ZERO_SLOT(FettField_SetValue, 0x004FC54C);   // (obj, msg): stores both in dead locals

EMPTY_SLOT(FettText_Shutdown, 0x004FC64E);
EMPTY_SLOT(FettText_Slot6, 0x004FCF03);
ARG_SLOT(FettText_Slot7, 0x004FCF08);
EMPTY_SLOT(FettText_Slot13, 0x004FEC86);
EMPTY_SLOT(FettText_Slot14, 0x004FEC8B);
ZERO_SLOT(FettText_Startup, 0x004FC647);
ZERO_SLOT(FettText_ResizeQuery, 0x004FEC90);
ZERO_SLOT(FettText_MouseEvent, 0x004FEC97);

EMPTY_SLOT(FettGraphic_Slot5, 0x004FF901);
EMPTY_SLOT(FettGraphic_Slot6, 0x004FF906);
EMPTY_SLOT(FettGraphic_Slot7, 0x004FF90B);
ARG_SLOT(FettGraphic_Slot14, 0x005011AB);
ZERO_SLOT(FettGraphic_MouseEvent, 0x005026DE);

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

// 004f7620: i-th 0x32 byte entry of the map node table at (0x66c540) + 0x27c.
void *__cdecl FettMapNode_Fn4f7620(s32 i)
{
    return (u8 *)RE_GLOBAL(0x0066C540, u8 *) + i * 0x32 + 0x27c;
}
RE_HOOK(0x004F7620, FettMapNode_Fn4f7620);

// ---- module level helpers ----------------------------------------------------------------------
#define g_objectHost RE_GLOBAL(0x006596E4, LecShareHost *)
#define g_debugHost  RE_GLOBAL(0x00669A34, LecShareHost *)

s32 __cdecl FettObject_Unregister(void) { return g_objectHost->Unpublish(RE_ARRAY(0x0060E32C, char)); }   // 004ec7bd
RE_HOOK(0x004EC7BD, FettObject_Unregister);
s32 __cdecl FettDebug_Unregister(void) { return g_debugHost->Unpublish(RE_ARRAY(0x0060EC6C, char)); }     // 004f26dd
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

void *__cdecl obj_ObjectGetCurrent(void) { return RE_GLOBAL(0x0065998C, void *); }   // 004ef0b3
RE_HOOK(0x004EF0B3, obj_ObjectGetCurrent);
void *__cdecl obj_ObjectGetHilite(void) { return RE_GLOBAL(0x00659990, void *); }    // 004ef0bd
RE_HOOK(0x004EF0BD, obj_ObjectGetHilite);

void __cdecl FettLink_DebugSetFlags(u32 flags) { RE_GLOBAL(0x00669A10, u32) = flags; }   // 004f2696
RE_HOOK(0x004F2696, FettLink_DebugSetFlags);
u32 __cdecl FettLink_DebugGetFlags(void) { return RE_GLOBAL(0x00669A10, u32); }          // 004f26a3
RE_HOOK(0x004F26A3, FettLink_DebugGetFlags);

// 004f1e90: pre-increments a counter at 0x669a14 and returns it.
s32 __cdecl FettObject_Fn4f1e90(void)
{
    RE_GLOBAL(0x00669A14, s32)++;
    return RE_GLOBAL(0x00669A14, s32);
}
RE_HOOK(0x004F1E90, FettObject_Fn4f1e90);

// 004f220a: returns the value at 0x669a18 and (if out != 0) the value at 0x669a1c through out.
s32 __cdecl FettObject_Fn4f220a(s32 *out)
{
    if (out)
        *out = RE_GLOBAL(0x00669A1C, s32);
    return RE_GLOBAL(0x00669A18, s32);
}
RE_HOOK(0x004F220A, FettObject_Fn4f220a);

// ---- service forwarders ------------------------------------------------------------------------
// GAME service (0x708638, platform's table): +0 start, +4 pause, +8 saved games, +0xc set saved game,
// +0x10 high scores. FettApi_* are the script side wrappers.
#define g_gameSvc RE_GLOBAL(0x00708638, void **)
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

// 005037a0 / 00503888: SCRIPT call context: field +8 = "sleep requested", +0xc = priority (s16).
s32 __cdecl FettApi_Sleep(u8 *ctx) { *(s32 *)(ctx + 8) = 1; return 0; }
RE_HOOK(0x005037A0, FettApi_Sleep);
s32 __cdecl FettApi_Priority(u8 *ctx, s16 priority) { *(s16 *)(ctx + 0xc) = priority; return 0; }
RE_HOOK(0x00503888, FettApi_Priority);

s32 __cdecl anm_AnimSetRate(void) { return 0; }              // 00503a5d (script native stub)
RE_HOOK(0x00503A5D, anm_AnimSetRate);
s32 __cdecl gra_XYPrintTres(void) { return -1; }             // 00503de5 (script native stub)
RE_HOOK(0x00503DE5, gra_XYPrintTres);

// KEYBOARD service (0x70864c) +4: key query.
s32 __cdecl ctl_KeyboardQuery(s32 a) { return ((SvcFn1)RE_GLOBAL(0x0070864C, void **)[1])(a); }   // 00503a64
RE_HOOK(0x00503A64, ctl_KeyboardQuery);
s32 __cdecl ctl_KeyboardGetKeyState(s32 scan) { return KbdMod_GetKeyState(scan); }   // 004ec122
RE_HOOK(0x004EC122, ctl_KeyboardGetKeyState);

// REGISTRY service (0x708628): +4 read value, +8 write value, +0xc read data, +0x10 write data, +0x18 write string.
#define g_registrySvc RE_GLOBAL(0x00708628, void **)
s32 __cdecl reg_RegistryWriteValue(s32 a, s32 b) { return ((SvcFn2)g_registrySvc[2])(a, b); }       // 00503a99
RE_HOOK(0x00503A99, reg_RegistryWriteValue);
s32 __cdecl reg_RegistryReadValue(s32 a) { return ((SvcFn1)g_registrySvc[1])(a); }                  // 00503ab2
RE_HOOK(0x00503AB2, reg_RegistryReadValue);
s32 __cdecl reg_RegistryWriteData(s32 a, s32 b, s32 c) { return ((SvcFn3)g_registrySvc[4])(a, b, c); }   // 00503ac7
RE_HOOK(0x00503AC7, reg_RegistryWriteData);
s32 __cdecl reg_RegistryReadData(s32 a, s32 b, s32 c) { return ((SvcFn3)g_registrySvc[3])(a, b, c); }    // 00503ae3
RE_HOOK(0x00503AE3, reg_RegistryReadData);
s32 __cdecl reg_RegistryWriteString(s32 a, s32 b) { return ((SvcFn2)g_registrySvc[6])(a, b); }      // 00503aff
RE_HOOK(0x00503AFF, reg_RegistryWriteString);

s32 __cdecl FettGui_LoadViewByName(const char *dir, const char *file)   // 00506607
{
    return FettView_Load(dir, file, 1, 0);
}
RE_HOOK(0x00506607, FettGui_LoadViewByName);
void *__cdecl FettGui_Fn5081c5(void) { return RE_ARRAY(0x006AED00, void); }   // 005081c5: address of a global block
RE_HOOK(0x005081C5, FettGui_Fn5081c5);

// 005046e9: field +0x110 of a database record.
s32 __cdecl dbs_RecordTell(u8 *rec) { return *(s32 *)(rec + 0x110); }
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
s32 __cdecl Gui_Stub3(void) { return RE_GLOBAL(0x0072B520, s32); }   // 00556bf7
RE_HOOK(0x00556BF7, Gui_Stub3);
EMPTY_SLOT(Gui_Stub4, 0x00556C01);
ZERO_SLOT(Gui_Stub5, 0x00556C06);
s32 __cdecl Win_Stub11(void) { return RE_GLOBAL(0x0072B530, s32); }  // 005675f3
RE_HOOK(0x005675F3, Win_Stub11);

// 00567fec / 00568002: window procedures of modal "accept" dialogs: message 5 (key) sets *accepted
// (arg 3); the Enter variant only for key 0x1e. Return 0.
s32 __cdecl Gui_ProcAcceptDefault(s32 a0, s32 msg, s32 a2, s32 *accepted)
{
    (void)a0; (void)a2;
    if (msg == 5)
        *accepted = 1;
    return 0;
}
RE_HOOK(0x00567FEC, Gui_ProcAcceptDefault);
s32 __cdecl Gui_ProcAcceptEnter(s32 a0, s32 msg, s32 key, s32 *accepted)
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
