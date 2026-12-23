// frontend/title.c: title screen, save slots, menus, tally, credits, ending. Only the small
// helpers are ported so far; Title_Run, Tally_Run, Credits_Run, Ending_Run are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\title.c.
#include "frontend/common.h"
#include "main/viewport.h"
#include "frontend/fonts.h"
#include "frontend/title.h"
#include <stdio.h>
#include <stddef.h>
#define g_FrontendTimer   RE_GLOBAL(0x0064A978, f32)
#define RefMat RE_GLOBAL(0x0064A974, u16)
#define g_BiographyPage    RE_GLOBAL(0x00649804, s8)
#define k_FontAlphaMax       RE_GLOBAL(0x005BFF00, f32)   // 254.0: alpha of a font layer that is fully shown
#define g_TitleBlack         RE_ARRAY(0x005F29B8, u8)   // rgba 00 00 00 ff
#define g_TitlePale          RE_ARRAY(0x005F29BC, u8)   // rgba eb e1 d7 ff, the usual text
#define g_TitleWhite         RE_ARRAY(0x005F29C0, u8)   // rgba ff ff ff ff
#define g_TitleGold          RE_ARRAY(0x005F29C4, u8)   // rgba e1 af 00 ff: titles, and the pulse of the selected menu item
#define g_TitleDarkGold      RE_ARRAY(0x005F29C8, u8)   // rgba a0 7d 00 ff: menu items
#define g_TitleLightBlue     RE_ARRAY(0x005F29CC, u8)   // rgba 7a b2 ff ff: credits, inner side of the pilot letters
#define g_TitleBlue          RE_ARRAY(0x005F29D0, u8)   // rgba 14 4a a5 ff: outer side of the pilot letters
#define g_TitleGreen         RE_ARRAY(0x005F29D4, u8)   // rgba 4f d9 26 ff: tally, line 8
#define g_TitleRed           RE_ARRAY(0x005F29D8, u8)   // rgba ff 6e 6e ff: tally, line 10
#define g_TitleAmber         RE_ARRAY(0x005F29DC, u8)   // rgba ff c8 00 ff: result banner of the tally
#define g_HsCursorColour     RE_ARRAY(0x005F29E0, u8)   // rgba 66 ad f3 80
#define g_VolumeSpeech       RE_ARRAY(0x005F2B24, u16)   // {speech id, 0xffff} spoken after a change of the speech volume
#define k_VolumeSpeechIds    RE_ARRAY(0x005F2E10, u16)   // [4] ids to pick from
#define k_TallyResultText    RE_ARRAY(0x005F2EC8, const u16)   // [NUM_TALLY_MODES] text id per mode
#define k_SongGroups         RE_ARRAY(0x005F3118, u16)   // [0x5e][2] {song, sound group}
#define k_strMedalIcons      RE_ARRAY(0x005F3F5C, char)   // medal symbols of the slot card: "\4\n\n\n\3..."
#define k_strBiographyPrev   RE_ARRAY(0x005F400C, const char)   // "<<<"
#define k_strBiographyNext   RE_ARRAY(0x005F4010, const char)   // ">>>"
#define g_PasscodeText       RE_ARRAY(0x005F4014, char)   // "12345678" in the file; the passcode being entered
#define k_strPasscodeBlank   RE_ARRAY(0x005F4020, const char)   // "--------"
#define k_strSongPrev        RE_ARRAY(0x005F402C, const char)   // "<<<"
#define g_SongNameText       RE_ARRAY(0x005F4030, char)   // "MAY THE FORCE BE WITH YOU!!!!" in the file; name of song g_TitleIndex
#define k_strSongNext        RE_ARRAY(0x005F4050, const char)   // ">>>"
#define k_strHsMedalHeads    RE_ARRAY(0x005F4400, char)   // medal symbols over the high score columns: "\t\4\t\3\t\2~~~"
#define k_strTyComplete      RE_ARRAY(0x005F46A4, const char)   // "ty_complete"
#define k_strTyFailed1       RE_ARRAY(0x005F46BC, const char)   // "ty_failed"
#define k_strTyFailed2       RE_ARRAY(0x005F46D4, const char)   // "ty_failed"
#define k_strTyOver          RE_ARRAY(0x005F46E8, const char)   // "ty_over"
#define k_strEndingTeam      RE_ARRAY(0x005F4C30, const char)   // "team"
#define k_strEndingMusic     RE_ARRAY(0x005F4C38, const char)   // "music"
#define g_EraseTitleText     RE_ARRAY(0x00649280, char)   // "<erase> <rogues gallery>", title of menu screen 10
#define g_TallyUnk6492e0     RE_GLOBAL(0x006492E0, f32)   // set to 5.0 with the tally's text, never read
#define g_TallyUnk6492e4     RE_GLOBAL(0x006492E4, u16)   // set to 0 with the tally's text, never read
#define g_BiographyTurning   RE_GLOBAL(0x006493E8, u8)   // going to another page of the biographies: the backdrop stays dim
#define g_TitleProjNorms     RE_ARRAY(0x00649408, HalVec3)   // scratch of Frontend_ProjectPoint
#define g_TitleProjCache     RE_ARRAY(0x00649710, u16)   // scratch of Frontend_ProjectPoint
#define g_LettersIn          RE_GLOBAL(0x006497FC, f32)   // 0..1 while the letter wheel of the pilot name comes in
#define g_CardSpeed          RE_GLOBAL(0x00649800, f32)   // the slot cards turn: 1.0, -1.0 or 0 = at rest
#define g_CreditsDone        RE_GLOBAL(0x0064984C, u8)   // the last page of the credits has been shown
#define g_KeepBackdrop       RE_GLOBAL(0x00649850, u8)   // next menu screen without a new backdrop (biography pages)
#define g_EndingSongIndex    RE_GLOBAL(0x00649858, u8)   // title index of the song that plays
#define g_TallyUnk64985c     RE_GLOBAL(0x0064985C, u16)   // set to 0 with the tally's text, never read
#define g_ControlLabelPos    RE_ARRAY(0x00649860, s16)   // [][2] x, y of the glyphs of all button labels
#define g_HsFade             RE_GLOBAL(0x00649C60, f32)   // 0..1 fade of the high score screen
#define g_SpeechMuted        RE_GLOBAL(0x00649C64, u8)   // speech volume is 0: subtitles are on and cannot be switched off
#define g_CardTextFade       RE_GLOBAL(0x00649C68, f32)   // 0..1 alpha of the card texts while the cards turn
#define g_CardTurn           RE_GLOBAL(0x00649C6C, u8)   // thirds of a turn of the slot cards, 0..2; (3 - it) % 3 is in front
#define g_TitleSongSeq       RE_GLOBAL(0x0064A47C, u32)   // sequence of the music of these screens
#define g_CreditsReverb      RE_GLOBAL(0x0064A480, ReverbParams)
#define g_ControlLabelTiles  RE_ARRAY(0x0064A608, u16)   // glyphs of all button labels, joined into one layer
#define g_EndingReverb       RE_GLOBAL(0x0064A808, ReverbParams)
#define g_HsFadeSpeed        RE_GLOBAL(0x0064A95C, f32)   // of g_HsFade: 1.0 in, -1.0 out
#define g_CardTextsSet       RE_GLOBAL(0x0064A968, u8)   // the texts have been changed to the new card in this turn
#define g_TitleReverb        RE_GLOBAL(0x0064A980, ReverbParams)
#define g_MenuText           RE_ARRAY(0x0064A9A8, char)   // "LANGUAGE: ..." or the title with the passcode state
#define g_CardScroll         RE_GLOBAL(0x0064A9C8, f32)   // 0..1 way of the slot cards to the next third of a turn
#define g_CardSel            RE_GLOBAL(0x0064A9CC, u8)   // save slot of the card in front
#define g_SlotFade           RE_GLOBAL(0x0064AAC4, f32)   // 1..0 change between the slot screen, a new pilot and the erase prompt
#define g_EraseFade          RE_GLOBAL(0x0064AAC8, f32)   // 0..1 the card of the erased pilot fades out
#define g_SlotMenuSet        RE_GLOBAL(0x0064AACC, u8)   // the menu has been changed in the middle of g_SlotFade
#define g_PilotErased        RE_GLOBAL(0x0064AAD0, u8)   // go on with the fade of the erased card (state 0xc)
#define g_SlotFromErase      RE_GLOBAL(0x0064AAD4, u8)   // g_SlotFade comes from the erase prompt: leave text layers 0 and 1 alone
#define g_EraseStage         RE_GLOBAL(0x0064AAD8, u8)   // 0 the card fades out, 1 wait for the empty card
#define g_MenuEmpty(i)       (RE_ARRAY(0x0064AAE0, const char) + (i) * 4)   // [13] empty strings, 4 bytes each, one per place in the menus

// Title_Run (0044aea0, below) calls these same-file functions; the original calls them, so they must not be inlined or analysed (noipa)
// (the differential test stubs every callee).
typedef struct ControlButton ControlButton;
__attribute__((noipa)) ControlButton* __cdecl ControlDiagram_Create(void);
__attribute__((noipa)) void __cdecl Frontend_FormatTitle(char* buf);
__attribute__((noipa)) void __cdecl Menu_Reset(Menu* m);
__attribute__((noipa)) void __cdecl Menu_SetItemStates(Menu* m, u32 player);
__attribute__((noipa)) void __cdecl Menu_SetPending(Menu* m, const char* text);
__attribute__((noipa)) Menu* __cdecl Menu_Setup(Menu* def);
__attribute__((noipa)) void __cdecl Menu_SetupConfirm(Menu* m, u8 a, s8 b);
__attribute__((noipa)) void __cdecl Menu_SetupDifficulty(Menu* m);
__attribute__((noipa)) void __cdecl Menu_ShowItems(Menu* m, u32 mask, u8 visible);
__attribute__((noipa)) void __cdecl Menu_Update(Menu* m, f32 a, f32 b, s8 c, s8 d);
__attribute__((noipa)) void __cdecl Menu_UpdatePending(Menu* m, f32 dt);
__attribute__((noipa)) HighScoreState* __cdecl Passcode_Reset(void);
__attribute__((noipa)) void __cdecl Passcode_Screen(const HighScoreRecord* table, HighScoreState* st, u32 player, f32 dt, f32 fade, s8 keys);
__attribute__((noipa)) void __cdecl Passcode_Submit(const char* code);
__attribute__((noipa)) void __cdecl SaveSlots_Clear(void);
__attribute__((noipa)) void __cdecl SaveSlots_Load(void);
__attribute__((noipa)) void __cdecl SaveSlots_Refresh(u32 slot, const char* name, f32 t);
__attribute__((noipa)) void __cdecl SaveSlots_Select(u8 slot, const char* name);
__attribute__((noipa)) void __cdecl SaveSlots_SetColours(f32 a, u8 b, u8 c, u8 d, u8 e);
__attribute__((noipa)) void __cdecl SaveSlots_Update(f32 dt);
__attribute__((noipa)) void __cdecl SaveSlots_UpdateScroll(Menu* m, f32 dt);
__attribute__((noipa)) void __cdecl Slider_Create(LayerPool* pool, u32 priority);
__attribute__((noipa)) void __cdecl Slider_SetStyle(s8 style);
__attribute__((noipa)) void __cdecl Slider_Update(LayerPool* pool, f32 v, f32 y, u8 max);
typedef struct Star Star;
__attribute__((noipa)) Star* __cdecl Star_Alloc(void);
__attribute__((noipa)) void __cdecl Star_Init(Star* s, u32 a, Backdrop* shown, Backdrop* next);
__attribute__((noipa)) bool __cdecl Star_Update(Star* s, f32 dt);
__attribute__((noipa)) void __cdecl Title_CreateLayer(HalView* view, f32 b, f32 c, f32 d);
__attribute__((noipa)) void __cdecl Title_CreateLogo(void);
__attribute__((noipa)) void __cdecl Title_InitGoldMedals(void);
__attribute__((noipa)) u32 __cdecl ControlDiagram_SetLabels(ControlButton* buttons, u32 scheme);
__attribute__((noipa)) void __cdecl ControlDiagram_Draw(HalView* view, ControlButton* buttons, f32 alpha);
__attribute__((noipa)) void __cdecl Title_SetFontAlpha(f32 a);
__attribute__((noipa)) void __cdecl Title_Shutdown(s8 stopSpeech);
__attribute__((noipa)) void __cdecl Title_StartMusic(void);
__attribute__((noipa)) u16 __cdecl Title_StepConfirm(s8 reset, u16 b, f32 dt, Menu* m, f32 alpha, u8 player);
__attribute__((noipa)) TitleText* __cdecl TitleText_Create(void);
__attribute__((noipa)) u8 __cdecl TitleText_Update(HalView* view, TitleText* u, u32 a, f32 b, f32 c, s8 d, s16 e, s8 f);
__attribute__((noipa)) void __cdecl Title_UpdateLogoFade(HalView* view, f32 t);
__attribute__((noipa)) void __cdecl Title_UpdateTransition(Menu* screen, f32 a);

RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x005689D0, void, __fastcall, hal_MtxRotateVector, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x00568A80, f32, __fastcall, hal_VecNormalize, (HalVec3* v));
RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x005685F0, void, __thiscall, hal_MtxPreScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005686B0, void, __thiscall, hal_MtxRotateX, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568790, void, __thiscall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568870, void, __thiscall, hal_MtxRotateZ, (HalMatrix* m, f32 deg));
RE_FUNC(0x00471C50, void*, __cdecl, Model_FindNode, (void* inst, const char* name, void** outInfo));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));
RE_FUNC(0x0059E094, double, __cdecl, crt_cos, (double x));
f32 __cdecl Math_SmoothStep(f32 t);   // math_utility.c
bool __cdecl Frontend_IsLowMemory(void);   // main_frontend.c

#define g_PasscodeState RE_GLOBAL(0x0064AA18, HighScoreState)
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x0048CD2A, const char*, __cdecl, TextRes_GetString, (s32 index));
void __cdecl SaveSlots_Refresh(u32 slot, const char* name, f32 t);
void __cdecl SaveSlots_Update(f32 dt);
StarMesh* __cdecl Starfield_Create(void);   // 004533a8, below
void __cdecl Starfield_BuildMesh(Star* s);
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059ED00, u32, __cdecl, crt_strlen, (const char* s));
RE_FUNC(0x00428A72, void, __cdecl, Frontend_NoOp2, (void));

// 0045d066, 0045d06b
void __cdecl Title_NoOp6(void) {}
RE_HOOK(0x0045D066, Title_NoOp6);
void __cdecl Title_NoOp7(void) {}
RE_HOOK(0x0045D06B, Title_NoOp7);

// 0045b1dc: text of the front-end string table (message index + 0x92)
const char* __cdecl Frontend_LookupString(s32 idx)
{
    return TextRes_GetString(idx + 0x92);
}
RE_HOOK(0x0045B1DC, Frontend_LookupString);

// 0044f472: select a save slot (SaveSlots_Refresh with t = 0)
void __cdecl SaveSlots_Select(u8 slot, const char* name)
{
    SaveSlots_Refresh(slot, name, 0.0f);
}
RE_HOOK(0x0044F472, SaveSlots_Select);

// 0045032d: leave the title; optionally stop the speech
void __cdecl Title_Shutdown(s8 stopSpeech)
{
    Frontend_NoOp2();
    if (stopSpeech)
        Speech_Shutdown();
}
RE_HOOK(0x0045032D, Title_Shutdown);

// 004521b7: forget the menu's items (count and mask)
void __cdecl Menu_Reset(Menu* m)
{
    m->count = 0;
    m->mask = 0;
}
RE_HOOK(0x004521B7, Menu_Reset);

// 0045286e: record the pending selection while the menu is idle (messageTime == 0)
void __cdecl Menu_SetPending(Menu* m, const char* text)
{
    if (m->messageTime == 0.0f)
        m->message = text;
}
RE_HOOK(0x0045286E, Menu_SetPending);

// 00455dc8: clear the passcode entry state; returns it
HighScoreState* __cdecl Passcode_Reset(void)
{
    g_PasscodeState.phase = 0;
    g_PasscodeState.first = 0;
    g_PasscodeState.time = 0.0f;
    return &g_PasscodeState;
}
RE_HOOK(0x00455DC8, Passcode_Reset);

// 0045aeb4: free the credits' text buffers (lines)
void __cdecl Credits_Free(Credits* c)
{
    gsys_free(c->Left);
    gsys_free(c->Right);
    for (u8 i = 2; i < CREDIT_NUM_LAYERS; i++)
        gsys_free(c->lines[i]);
}
RE_HOOK(0x0045AEB4, Credits_Free);


// The sweep that replaces the title's picture by the next one, column by column: the tiles of the two backdrops are swapped.
struct Star {                   // 0x18 bytes in the original
    f32 time;                   // +0x00 columns swept
    Backdrop* shown;            // +0x04 the picture on the screen
    Backdrop* next;             // +0x08
    u8 mode;                    // +0x0c 0 from the left, 1 from the right
    s32 column;                 // +0x10 the last column swapped
    StarMesh* mesh;             // +0x14
};
RE_LAYOUT32(Star, 0x18);

// 00453549: rebuild the quad mesh of a star sweep (StarMesh: numTiles tiles with four vertices each).
// Mode 0 sweeps the lit column in from the left, mode 1 from the right; one tile row per
// plane row, three tiles per row (the middle one is the moving edge, the outer two the full and the
// empty side). Per tile the fractional position f of the edge is turned into UVs (f * 0x1000) and
// vertex alphas (f * 255). Other modes build nothing (0 tiles); modes 2 and 3 hit assert FALSE.
__attribute__((noipa)) void __cdecl Starfield_BuildMesh(Star* s)
{
    s32 startCol = 0;
    s32 step = 0;
    u32 num_tiles = 0;
    StarMesh* m = s->mesh;
    const FontLayer* shown = s->shown->Layer;
    const FontLayer* next = s->next->Layer;
    volatile f32 x0 = 0.0f;
    volatile f32 y0 = 0.0f;
    u8 mode = s->mode;
    u16 width = shown->cols;
    u16 height = shown->rows;

    switch (mode) {
    case 0:
        x0 = (f32)(-(double)width / (double)2.0f + (double)s->time - (double)1.0f);
        y0 = (f32)(-(double)height / (double)2.0f);
        step = 1;
        num_tiles = (u32)height * 3;
        startCol = (s32)(long long)s->time - 1;
        break;
    case 1:
        x0 = (f32)((double)width / (double)2.0f - (double)s->time);
        y0 = (f32)(-(double)height / (double)2.0f);
        step = -1;
        num_tiles = (u32)height * 3;
        startCol = (s32)width - (s32)(long long)s->time;
        break;
    case 2:
    case 3:
        FE_ASSERT(false, "FALSE", "title.c", 0x101d);
        break;
    }
    if (num_tiles > TITLE_MAX_POLYGON_TILES)
        FE_ASSERT(false, "num_tiles <= TITLE_MAX_POLYGON_TILES", "title.c", 0x1021);

    m->numTiles = (u16)num_tiles;
    m->obj.numVerts = num_tiles * 4;
    m->mesh.numPolys = num_tiles;

    s32 k = 0;   // first vertex of the tile
    for (u32 i = 0; i < num_tiles; i++, k += 4) {
        TitleQuad* tile = &m->tiles[i];
        u32 sel = (i % 3 == 1) ? (u32)step : 0;
        u32 col = (u32)startCol + sel;   // (the original's clamp at 0 compares unsigned: never fires)
        col = col < width ? col : (u32)width - 1;
        col += (i / 3) * width;
        tile->material = (u32)next->tiles[col] << 16;

        for (s32 jj = 0; jj < 2; jj++) {
            for (s32 ii = 0; ii < 2; ii++) {
                m->verts[k + ii + jj * 2].x = (f32)((double)ii + (double)x0);
                m->verts[k + ii + jj * 2].y = (f32)((double)jj + (double)y0);
                m->verts[k + ii + jj * 2].z = 0.0f;
            }
        }

        // integer part xi and fraction f (in 0..1) of the edge position x0 (negative x0 is not shifted first)
        volatile f32 tmp;
        if (!(x0 >= 0.0f))
            tmp = x0;
        else
            tmp = (f32)((double)x0 + (double)1.0f);
        s32 xi = (s32)(long long)tmp;   // __ftol is a 64-bit truncation: NaN gives 0
        volatile f32 f = (f32)((double)x0 - (double)xi + (double)1.0f);

        if (mode == 0) {
            u16 u = (u16)(s32)(long long)((double)f * (double)4096.0f);
            u8 c = (u8)(s32)(long long)((double)f * (double)255.0f);
            switch (i % 3) {
            case 0:
                m->verts[k + 1].x = (f32)xi;
                m->verts[k + 3].x = (f32)xi;
                tile->uv[0][0] = u;
                tile->uv[1][0] = 0x1000;
                tile->uv[2][0] = 0x1000;
                tile->uv[3][0] = u;
                tile->rgba[0][3] = 0xff;
                tile->rgba[1][3] = c;
                tile->rgba[2][3] = c;
                tile->rgba[3][3] = 0xff;
                break;
            case 1:
                m->verts[k].x = (f32)xi;
                m->verts[k + 2].x = (f32)xi;
                tile->uv[0][0] = 0;
                tile->uv[1][0] = u;
                tile->uv[2][0] = u;
                tile->uv[3][0] = 0;
                tile->rgba[0][3] = c;
                tile->rgba[1][3] = 0;
                tile->rgba[2][3] = 0;
                tile->rgba[3][3] = c;
                break;
            case 2:
                m->verts[k].x = (f32)(xi - 1);
                m->verts[k + 2].x = (f32)(xi - 1);
                m->verts[k + 1].x = (f32)((double)m->verts[k + 1].x - 1.0);
                m->verts[k + 3].x = (f32)((double)m->verts[k + 3].x - 1.0);
                tile->uv[0][0] = 0;
                tile->uv[1][0] = u;
                tile->uv[2][0] = u;
                tile->uv[3][0] = 0;
                tile->rgba[3][3] = 0xff;
                tile->rgba[2][3] = 0xff;
                tile->rgba[1][3] = 0xff;
                tile->rgba[0][3] = 0xff;
                break;
            }
        } else if (mode == 1) {
            double g = (double)1.0f - (double)f;   // (not rounded to f32 in the original)
            u16 u = (u16)(s32)(long long)((double)g * (double)4096.0f);
            u8 c = (u8)(s32)(long long)((double)g * (double)255.0f);
            switch (i % 3) {
            case 0:
                m->verts[k].x = (f32)xi;
                m->verts[k + 2].x = (f32)xi;
                tile->uv[0][0] = 0;
                tile->uv[1][0] = (u16)(0x1000 - u);
                tile->uv[2][0] = (u16)(0x1000 - u);
                tile->uv[3][0] = 0;
                tile->rgba[0][3] = c;
                tile->rgba[1][3] = 0xff;
                tile->rgba[2][3] = 0xff;
                tile->rgba[3][3] = c;
                break;
            case 1:
                m->verts[k + 1].x = (f32)xi;
                m->verts[k + 3].x = (f32)xi;
                tile->uv[0][0] = (u16)(0x1000 - u);
                tile->uv[1][0] = 0x1000;
                tile->uv[2][0] = 0x1000;
                tile->uv[3][0] = (u16)(0x1000 - u);
                tile->rgba[0][3] = 0;
                tile->rgba[1][3] = c;
                tile->rgba[2][3] = c;
                tile->rgba[3][3] = 0;
                break;
            case 2:
                m->verts[k + 1].x = (f32)(xi + 1);
                m->verts[k + 3].x = (f32)(xi + 1);
                m->verts[k].x = (f32)((double)m->verts[k].x + 1.0);
                m->verts[k + 2].x = (f32)((double)m->verts[k + 2].x + 1.0);
                tile->uv[0][0] = (u16)(0x1000 - u);
                tile->uv[1][0] = 0x1000;
                tile->uv[2][0] = 0x1000;
                tile->uv[3][0] = (u16)(0x1000 - u);
                tile->rgba[3][3] = 0xff;
                tile->rgba[2][3] = 0xff;
                tile->rgba[1][3] = 0xff;
                tile->rgba[0][3] = 0xff;
                break;
            }
        }
        if (i % 3 == 2) {
            x0 = (f32)((double)x0 + 0.0);
            y0 = (f32)((double)y0 + 1.0);
        }
    }
}
RE_HOOK(0x00453549, Starfield_BuildMesh);

// 00452fa4: a star with its mesh
Star* __cdecl Star_Alloc(void)
{
    Star* swap = (Star*)gsys_malloc(sizeof(Star), 0);
    FE_ASSERT(swap != NULL, "swap", "title.c", 0xf83);
    swap->mesh = Starfield_Create();
    return swap;
}
RE_HOOK(0x00452FA4, Star_Alloc);

// 00452fe3: start a sweep from `shown` to `next`, from a random side
void __cdecl Star_Init(Star* s, u32 a, Backdrop* shown, Backdrop* next)
{
    (void)a;
    s->mode = (u8)(crt_rand() & 1);
    s->time = 0.0f;
    s->shown = shown;
    s->next = next;
    s->column = 0xcdcd;
    Starfield_BuildMesh(s);
}
RE_HOOK(0x00452FE3, Star_Init);

static inline void SwapTile(u16* a, u16* b)
{
    u16 t = *a;
    *a = *b;
    *b = t;
}

// Swap column `col` of the two pictures: the tiles that are drawn and the backdrops' own lists of them.
static void Star_SwapColumn(Star* s, s32 width, s32 col)
{
    for (u16 j = 0; j < s->shown->Layer->rows; j++) {
        u32 idx = (u32)j * width + col;
        SwapTile(&s->shown->Layer->tiles[idx], &s->next->Layer->tiles[idx]);
        SwapTile(&s->shown->MaterialIDs[idx], &s->next->MaterialIDs[idx]);
    }
}

// 00453027: advance a star's sweep time by 10.5 per second. Mode 0 reveals column ftol(t) - 2 from the
// left, mode 1 column width - (ftol(t) - 1); when the column changes it is swapped between the two
// pictures and remembered. Returns true once the sweep has run off the end.
bool __cdecl Star_Update(Star* s, f32 dt)
{
    bool done = false;
    s32 width = s->shown->Layer->cols;
    Starfield_BuildMesh(s);
    s->time = (f32)((long double)dt * 10.5f + s->time);
    if (s->mode == 0) {
        s32 col = (s32)s->time - 2;
        if (col != s->column && col >= 0 && col < width) {
            Star_SwapColumn(s, width, col);
            s->column = col;
        }
        done = (s32)s->shown->Layer->cols <= col;
    } else if (s->mode == 1) {
        s32 col = width - ((s32)s->time - 1);
        if (col != s->column && col >= 0 && col < width) {
            Star_SwapColumn(s, width, col);
            s->column = col;
        }
        if (col < 0)
            done = true;
    }
    return done;
}
RE_HOOK(0x00453027, Star_Update);

RE_FUNC(0x0045D488, s32, __cdecl, Audio_PushGroup, (u16 groupId));
RE_FUNC(0x0045D4B4, s32, __cdecl, Audio_LoadSong, (u32 threadId, s32 songId));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x00593B8D, void, __fastcall, snd_HwCallIfActive, (void* params));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x004291E0, s8, __cdecl, Cheat_Apply, (const char* code, s8 mode, u8* outSavable));
RE_FUNC(0x0043BAA8, void, __cdecl, Settings_Store, (void));

// 00455d62: apply a typed passcode; plays a rejection (0x67) or acceptance (0x18) sound and
// stores the settings when the cheat is one of the saved ones
void __cdecl Passcode_Submit(const char* code)
{
    u32 savable = 0;
    s8 r = Cheat_Apply(code, 0, (u8*)&savable);
    if (r == 0)
        sndFXStart(0x67, 0x6e, 0x40);
    else if (r == 1)
        sndFXStart(0x18, 0x5f, 0x40);
    if ((savable & 0xff) != 0)
        Settings_Store();
}
RE_HOOK(0x00455D62, Passcode_Submit);

#define g_WheelLetters ((const u8*)RE_IMAGE_PTR(*RE_IMAGE(0x005F2D00, u32)))   // [TITLE_NUM_LETTERS] of the wheel
#define g_BiographyDefs RE_IMAGE(0x005F29E8, BiographyDef)

// 004548e0: pixel width of the title text column for the current layout (BiographyDef); 0 when x is past the limit. Width * 640 / 512.
u16 __cdecl Title_GetTextWidth(s16 x)
{
    const BiographyDef* rec = &g_BiographyDefs[g_BiographyPage];
    s32 w = 0;
    if (rec->textBottom > x)
        w = rec->textWidth;
    return (u16)(w * 0x280 / 512);
}
RE_HOOK(0x004548E0, Title_GetTextWidth);

// 0045d070: "<control scheme> SETTINGS" into buf (text 0x7f + GameInfo.controlScheme); the two parts swap in language 2
void __cdecl Frontend_FormatTitle(char* buf)
{
    const char *a, *b;
    if (g_GameInfo.language == 2) {
        a = TextRes_GetString(g_GameInfo.controlScheme + 0x7f);
        b = TextRes_GetString(0xb4);
        sprintf(buf, "%s %s", b, a);
    } else {
        a = TextRes_GetString(0xb4);
        b = TextRes_GetString(g_GameInfo.controlScheme + 0x7f);
        sprintf(buf, "%s %s", b, a);
    }
}
RE_HOOK(0x0045D070, Frontend_FormatTitle);

// 004579a4: result screen music: groups 0xc and 0x1d, songs 0x1c and 0x35..0x37, volumes
void __cdecl Tally_StartMusic(void)
{
    Audio_PushGroup(0xc);
    Audio_PushGroup(0x1d);
    Audio_LoadSong(g_GameThreadId, 0x1c);
    Audio_LoadSong(g_GameThreadId, 0x35);
    Audio_LoadSong(g_GameThreadId, 0x36);
    Audio_LoadSong(g_GameThreadId, 0x37);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
}
RE_HOOK(0x004579A4, Tally_StartMusic);

// Reverb / environment setup block (0x26 bytes of u16/u8 fields) written before snd_HwCallIfActive
static void Frontend_SetReverb(ReverbParams* p)
{
    p->unk_00 = 0xa0;
    p->unk_1a = 1;
    p->unk_02 = 0x9b;
    p->unk_12 = 0x78;
    p->unk_1b = 0x41;
    p->unk_1c = 1;
    p->unk_1e = 0x51e;
    p->unk_20 = 0xf5c;
    p->unk_22 = 0x1999;
    p->unk_24 = 0x800;
    snd_HwCallIfActive(p);
}

// 00450348: title music: group 1, song 1
void __cdecl Title_StartMusic(void)
{
    Audio_PushGroup(1);
    Audio_LoadSong(g_GameThreadId, 1);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
    Frontend_SetReverb(&g_TitleReverb);
}
RE_HOOK(0x00450348, Title_StartMusic);

// 0045c786: ending music: group 0x1d, song 0x3b
void __cdecl Ending_StartMusic(void)
{
    Audio_PushGroup(0x1d);
    Audio_LoadSong(g_GameThreadId, 0x3b);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
    Frontend_SetReverb(&g_EndingReverb);
}
RE_HOOK(0x0045C786, Ending_StartMusic);

// 0045005a: title text alpha (0..1 scaled by the constant at 005bff00) on font 8 layers 1..3
void __cdecl Title_SetFontAlpha(f32 a)
{
    s8 alpha = (s8)(s32)(a * k_FontAlphaMax);
    Font_SetLayerAlpha(8, 1, alpha);
    Font_SetLayerAlpha(8, 2, alpha);
    Font_SetLayerAlpha(8, 3, alpha);
}
RE_HOOK(0x0045005A, Title_SetFontAlpha);

// 00459403: tally text alpha: font 5 layers 0..3 and font 8 layers 2..15
void __cdecl Tally_SetFontAlpha(f32 a)
{
    s8 alpha = (s8)(s32)(a * k_FontAlphaMax);
    for (u8 i = 0; i < 4; i++)
        Font_SetLayerAlpha(5, i, alpha);
    for (u8 i = 2; i < 0x10; i++)
        Font_SetLayerAlpha(8, i, alpha);
}
RE_HOOK(0x00459403, Tally_SetFontAlpha);

RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056EAA0, u8, __fastcall, hal_SetBorderFlagB, (u8 on));
RE_FUNC(0x0056EAB0, u8, __fastcall, hal_SetBorderFlagC, (u8 on));
RE_FUNC(0x0056EA70, u8, __fastcall, hal_SetBorderColor, (u8 r, u8 g, u8 b));
RE_FUNC(0x0056E9C0, u32, __fastcall, hal_SetDefaultRenderMode, (u32 mode));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x00428A6D, void, __cdecl, Frontend_NoOp1, (void));
RE_FUNC(0x00428EA3, void, __cdecl, Shadow_Build, (LayerPool* pool, ShadowInfo* info, FontLayer* src, s16 w, s16 h, f32 y, u8 flag));
RE_VAR(0x006493E0, LayerPool *, g_FrontendPool);
RE_VAR_DEF(0x006493E0, 0x4, LayerPool *, g_FrontendPool);
RE_VAR(0x006493F0, LayerPool *, g_FrontendPool2);
RE_VAR_DEF(0x006493F0, 0x4, LayerPool *, g_FrontendPool2);
RE_VAR(0x0064A5A8, HalView, g_TitleView);           // the view of the title and of the intro-like screens
RE_VAR_DEF(0x0064A5A8, 0x5c, HalView, g_TitleView);

// Viewport block shared by Credits_InitState and Intro_InitState (0064a5ac..0064a5d0):
// x/y/z origin, width/height, centre x/y, then three float constants (45.0, 0.1171875, 93.75)
static void Frontend_SetViewport(u32 height, u32 centreY)
{
    g_TitleView.lights = NULL;
    g_TitleView.bitmaps = NULL;
    g_TitleView.backBitmaps = NULL;
    g_TitleView.width = 0x280;
    g_TitleView.height = height;
    g_TitleView.centerX = 0x140;
    g_TitleView.centerY = centreY;
    g_TitleView.fovDeg = 45.0f;
    g_TitleView.zNear = 0.1171875f;
    g_TitleView.zFar = 93.75f;
}

// 004598d2: credits view: 640x300 letterboxed, two layer pools (0x40 and 8 layers)
void __cdecl Credits_InitState(void)
{
    Frontend_SetViewport(300, 0x96);
    hal_SetBorderFlagA(0);
    hal_SetDefaultRenderMode(0);
    hal_IsRenderReady();
    hal_MtxIdentity(&g_TitleView.matrix);
    g_FrontendPool = LayerPool_Create(0x40);
    g_FrontendPool2 = LayerPool_Create(8);
    g_RenderFrameCount = 0;
    Frontend_NoOp1();
}
RE_HOOK(0x004598D2, Credits_InitState);

// 0045b612: intro view: full 640x480 with black borders on, font 9 in a 0x10 layer pool
void __cdecl Intro_InitState(void)
{
    Frontend_SetViewport(0x1e0, 0xf0);
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagC(1);
    hal_SetBorderFlagB(1);
    hal_SetBorderColor(0, 0, 0);
    hal_SetDefaultRenderMode(0);
    hal_IsRenderReady();
    hal_MtxIdentity(&g_TitleView.matrix);
    *(u32*)&g_FrontendTimer = 0;
    g_RenderFrameCount = 0;
    g_FrontendPool = LayerPool_Create(0x10);
    Font_Load(g_FrontendPool, 9, 0xb, 0x80);
    Font_AddLayersToPool(9, 0x14);
}
RE_HOOK(0x0045B612, Intro_InitState);

// 00459a29: 0x64 byte credits state with font 9 (0x12 layers of 0x1000 chars) in the pool
Credits* __cdecl Credits_Alloc(void)
{
    Credits* c = gsys_malloc(sizeof(Credits), 0);
    FE_ASSERT(c != NULL, "c", "title.c", 0x1888);
    memset(c, 0, sizeof(Credits));
    Font_Load(g_FrontendPool, 9, 0x12, 0x1000);
    Font_AddLayersToPool(9, 0x14);
    for (u8 i = 0; i < 0x12; i++) {
        Font_GetLayer(9, i);
        Font_SetLayerColour(9, i, g_TitleLightBlue);
    }
    c->script = (const char*)RE_IMAGE_PTR(*RE_IMAGE(0x005EB3DC, u32));
    c->text = c->script;
    c->scrolls = 0;
    c->state = 0;
    c->isLast = 0;
    return c;
}
RE_HOOK(0x00459A29, Credits_Alloc);

// A slider (0x78 bytes in the original): two FontLayers (track, knob) sharing one
// tile map, then the knob's drop shadow
typedef struct Slider {
    FontLayer track;
    FontLayer knob;
    ShadowInfo shadow;
    u8 unk_74[0xc];
} Slider;
RE_VAR(0x00649278, Slider *, g_TitleSlider);
RE_VAR_DEF(0x00649278, 0x4, Slider *, g_TitleSlider);

// 00456c96: slider built on the 2x1 tiles of backdrop `a` at (x, y)
Slider* __cdecl Slider_Alloc(Backdrop* a, s16 x, s16 y)
{
    Slider* slider = (Slider*)gsys_malloc(sizeof(Slider), 0);
    FE_ASSERT(slider != NULL, "slider", "title.c", 0x14b3);
    memset(slider, 0, sizeof(Slider));
    FontLayer* src = Backdrop_GetLayer(a);
    slider->knob.x = (f32)x;
    slider->track.x = slider->knob.x;
    slider->knob.y = (f32)y;
    slider->track.y = slider->knob.y;
    slider->knob.scaleY = 1.0f;
    slider->track.scaleY = 1.0f;
    slider->knob.scaleX = 1.0f;
    slider->track.scaleX = 1.0f;
    slider->track.flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    slider->knob.flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    slider->knob.tiles = src->tiles;
    slider->track.tiles = slider->knob.tiles;
    slider->knob.cols = 2;
    slider->track.cols = 2;
    slider->knob.rows = 1;
    slider->track.rows = 1;
    slider->track.rgba[0] = 0xff;
    slider->track.rgba[1] = 0x8f;
    slider->track.rgba[2] = 0x20;
    slider->knob.rgba[0] = 0x18;
    slider->knob.rgba[1] = 0x28;
    slider->knob.rgba[2] = 0x48;
    return slider;
}
RE_HOOK(0x00456C96, Slider_Alloc);

// 00456bf4: the title's volume slider: a 128x16 backdrop, track and knob in `pool`, shadow
void __cdecl Slider_Create(LayerPool* pool, u32 priority)
{
    Backdrop* bd = Fade_CreateLayer(0x80, 0x10);
    Slider* s = Slider_Alloc(bd, -0x40, 0x50);
    g_TitleSlider = s;
    LayerPool_Add(pool, &s->track, (u8)((priority & 0xff) - 1));
    LayerPool_Add(pool, &s->knob, (u8)priority);
    Shadow_Build(pool, &s->shadow, &s->knob, 0x80, 0x10, 5.0f, (u8)priority);
    s->unk_74[0] = 0;
}
RE_HOOK(0x00456BF4, Slider_Create);

// Menu fields are poked by byte offset (layout still partial)
void __cdecl Menu_ShowItems(Menu* m, u32 mask, u8 visible);
u32 __cdecl SaveSlots_GetSlotIndex(Menu* m);
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));

// ---- Control diagram (cut screen: the preset screen's controller picture, title state 4) ----------------------------
// 00453d67 Create, 004542ea SetLabels, 00454746 Draw. In the PC build all three are stubs: each starts with an early
// jump to its epilogue and the code behind it is never run. The EXE still contains that code; it is written out here
// after the `goto` (the compiler drops it, the hooks replace only the first bytes). The picture has 14 buttons, one
// 0x1a0 byte record each (label text at +0): a marker quad on the button and a line quad to the label.
// What MSVC dropped together with the dead `return`: the loop start values (the loops count with a pre-increment
// of an unset counter), the allocation of the 14 records in Create (the base pointer is never assigned) and the
// two alpha bytes in Draw. Those are left unset below, as in the EXE. Draw's three arguments are pushed by its only
// call site (list, buttons, alpha).
typedef struct ControlVert { f32 x, y, z; } ControlVert;
typedef struct ControlPoly {        /* 0x34 */
    u32 flags;                      /* +0x00 */
    u32 info;                       /* +0x04 */
    u32 unk08;
    u16 idx[4];                     /* +0x0c */
    u8  pad14[0x10];
    u32 colour[4];                  /* +0x24, alpha is byte 3 */
} ControlPoly;
struct ControlButton {              /* 0x1a0 */
    char text[0x20];                /* +0x00 joined action names, "A/B/C" */
    f32  fromX, fromY;              /* +0x20 button position on the picture */
    f32  anchorX, anchorY;          /* +0x28 */
    f32  labelX, labelY;            /* +0x30 label position in pixels */
    HalNode   node;                 /* +0x38 */
    HalObject obj;                  /* +0x84 */
    HalMesh   mesh;                 /* +0xc8 */
    ControlPoly poly[2];            /* +0xd8 */
    ControlVert marker[4];          /* +0x140 */
    ControlVert line[4];            /* +0x170 */
};
_Static_assert(sizeof(void*) != 4 || (sizeof(ControlPoly) == 0x34 && sizeof(ControlButton) == 0x1a0), "ControlButton");
typedef struct ControlGeom { f32 labelX, labelY, anchorX, anchorY, fromX, fromY; } ControlGeom;   /* 0x18 */
#define g_ControlGeom   RE_ARRAY(0x005F2BB0, ControlGeom)   /* [TITLE_NUM_PHYSICAL_BUTTONS] */
RE_VAR(0x00649840, HalObject*[3], g_MedalLayerObj);
RE_VAR_DEF(0x00649840, 0xc, HalObject*[3], g_MedalLayerObj);
RE_VAR(0x006493F8, void*[3], RebelLogo);
RE_VAR_DEF(0x006493F8, 0xc, void*[3], RebelLogo);
#define g_ControlOrder  RE_ARRAY(0x005F2B38, u16)           /* action order, 0xffff ends */
RE_VAR(0x005F2B28, u16*[4], g_ControlSchemes);  // per controller style: action -> key list
#define g_ControlTextIds RE_ARRAY(0x005F2B60, u16)
#define g_ControlButtonIds RE_ARRAY(0x005F2BA8, u32)        /* [TITLE_NUM_PHYSICAL_BUTTONS] {u16 button id, u32 key}; on PC only the 0xffff end entry */
RE_FUNC(0x00568B20, void, __fastcall, hal_VecCross, (HalVec3* out, HalVec3* a, HalVec3* b));

// @ 00453d67  creates the button records: matrix, polygons, marker quad and line quad. Returns NULL (the dead code would
// return its record base).
ControlButton* __cdecl ControlDiagram_Create(void)
{
    ControlButton* base = 0;   /* never assigned in the EXE */
    s32 i;
    ControlButton* result = NULL;
    goto done;
    for (i = 0; i < TITLE_NUM_PHYSICAL_BUTTONS; i++) {
        ControlButton* b = &base[i];
        hal_MtxIdentity(&b->node.local);
        b->node.objects = &b->obj;
        b->obj.prims = &b->mesh;
        b->obj.verts = b->marker;
        b->obj.numVerts = 8;
        b->obj.flags = 0x60009;
        b->mesh.polys = (u32*)b->poly;
        b->mesh.numPolys = 2;
        const ControlGeom* g = (const ControlGeom*)((u8*)g_ControlGeom + i * 0x18);
        b->labelX = g->labelX;
        b->labelY = (f32)((double)g->labelY - 240.0 + 64.0);
        b->anchorX = g->anchorX;
        b->anchorY = g->anchorY;
        b->fromX = g->fromX;
        b->fromY = g->fromY;
        f32 x0 = b->fromX, y0 = b->fromY, z0 = 0.0f;
        f32 x1 = b->labelX / 64.0f + b->anchorX, y1 = b->labelY / 32.0f + b->anchorY, z1 = 0.0f;
        HalVec3 dir = { x1 - x0, y1 - y0, z1 - z0 };
        dir.x = dir.x * 0x1.2428d4p-2f;
        dir.y = dir.y * 0x1.10dca2p-3f;
        hal_VecNormalize(&dir);
        HalVec3 up = { 0.0f, 0.0f, 1.0f };
        HalVec3 side;
        hal_VecCross(&side, &dir, &up);
        side.x = side.x * 0x1.47ae14p-8f;
        side.y = side.y * 0x1.47ae14p-8f;
        side.z = side.z * 0x1.47ae14p-8f;
        side.x = side.x * 0x1.c0a1b4p+1f;
        side.y = side.y * 0x1.e05c3cp+2f;
        ControlVert* q = b->line;
        q[0].x = x0 - side.x; q[0].y = y0 - side.y;
        q[1].x = x0 + side.x; q[1].y = y0 + side.y;
        q[2].x = x1 - side.x; q[2].y = y1 - side.y;
        q[3].x = x1 + side.x; q[3].y = y1 + side.y;
        q = b->marker;
        q[0].x = b->fromX - 0x1.47ae14p-5f; q[0].y = b->fromY - 0x1.47ae14p-4f;
        q[1].x = b->fromX + 0x1.47ae14p-5f; q[1].y = b->fromY - 0x1.47ae14p-4f;
        q[2].x = b->fromX - 0x1.47ae14p-5f; q[2].y = b->fromY + 0x1.47ae14p-4f;
        q[3].x = b->fromX + 0x1.47ae14p-5f; q[3].y = b->fromY + 0x1.47ae14p-4f;
        hal_MtxSetScale(&b->node.local, 0x1.2428d4p-2f, 0x1.10dca2p-3f, 1.0f);
        hal_MtxAddTranslation(&b->node.local, 0.0f, 0x1.555556p-4f, 0x1.3504d6p+1f);
        for (u32 k = 0; k < 2; k++) {
            ControlPoly* p = &b->poly[k];
            p->flags = HALPOLY_TRANSLUCENT | HALPOLY_TEXTURED | HALPOLY_QUAD | HALPOLY_COLOURS | HALPOLY_ONE_SIDED;
            p->info = 0x0d0c9005;
            p->unk08 = 0;
            p->flags &= ~(HALPOLY_TEXTURED | HALPOLY_COLOURS);
            p->unk08 = 0;
            p->idx[0] = (u16)(k * 4);
            p->idx[1] = (u16)(k * 4 + 1);
            p->idx[2] = (u16)(k * 4 + 3);
            p->idx[3] = (u16)(k * 4 + 2);
            p->colour[3] = *(u32*)g_TitlePale;
            p->colour[2] = *(u32*)g_TitlePale;
            p->colour[1] = *(u32*)g_TitlePale;
            p->colour[0] = *(u32*)g_TitlePale;
        }
    }
    result = base;
done:
    return result;
}
RE_HOOK(0x00453D67, ControlDiagram_Create);

// @ 004542ea  writes each button's label ("A/B/C" from the text ids of the actions bound to it) and merges the 14
// text layers of font 8 into layer 0. Returns the scheme's low byte (what the live stub leaves in eax).
u32 __cdecl ControlDiagram_SetLabels(ControlButton* buttons, u32 scheme)
{
    u32 result = scheme & 0xff;
    u16* keys = g_ControlSchemes[result];
    u32 mask[TITLE_NUM_PHYSICAL_BUTTONS];
    u16 button_id, action;
    s32 n, i, j, len;
    goto done;
    for (i = 0; i < TITLE_NUM_PHYSICAL_BUTTONS; i++) {
        mask[i] = 0;
        buttons[i].text[0] = 0;
    }
    Font_SetLayoutMode(1, 0, 0);
    n = 0;
    for (;;) {
        action = g_ControlOrder[n++];
        if (action == 0xffff)
            break;
        button_id = 0xffff;
        for (j = 0; j < TITLE_NUM_PHYSICAL_BUTTONS; j++) {
            if (g_ControlButtonIds[j * 2 + 1] == keys[action]) {
                button_id = (u16)g_ControlButtonIds[j * 2];
                break;
            }
        }
        if (button_id == 0xffff || button_id >= TITLE_NUM_PHYSICAL_BUTTONS)
            gsys_AssertFail("button_id != 0xffff && button_id < TITLE_NUM_PHYSICAL_BUTTONS", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\title.c", 0x113b);
        if (((1u << (action & 0x1f)) & mask[button_id]) == 0) {
            len = (s32)crt_strlen(buttons[button_id].text);
            if (len != 0) {
                buttons[button_id].text[len] = '/';
                len++;
            }
            crt_strcpy(buttons[button_id].text + len, TextRes_GetString(g_ControlTextIds[action]));
            mask[button_id] |= 1u << (action & 0x1f);
            if (((1u << (action & 0x1f)) & 0xe00) != 0)
                mask[button_id] |= 0xe00;
        }
    }
    for (i = 0; i < TITLE_NUM_PHYSICAL_BUTTONS; i++) {
        Font_SetText(8, buttons[i].text, (u16)i, (s16)(s32)buttons[i].labelX, (s16)(s32)(buttons[i].labelY + 16.0f));
        Font_SetLayerColour(8, (u16)i, g_TitlePale);
        Font_SetLayerAlpha(8, (u16)i, 0);
        Font_CentreLayer(8, (u16)i, 1.0f);
    }
    u16 total = 0;
    FontLayer* first = Font_GetLayer(8, 0);
    for (i = 0; i < TITLE_NUM_PHYSICAL_BUTTONS; i++) {
        FontLayer* l = Font_GetLayer(8, (u16)i);
        hal_MemCopy(&g_ControlLabelTiles[total], l->tiles, l->cols * 2u);
        hal_MemCopy(&g_ControlLabelPos[total * 2u], l->positions, l->cols * 4u);
        if (i != 0) {
            f32 dx = l->x - first->x;
            f32 dy = l->y - first->y;
            for (j = 0; j < l->cols; j++) {
                s16* o = &g_ControlLabelPos[(total + j) * 2u];
                o[0] = (s16)(s32)((f32)o[0] + dx);
                o[1] = (s16)(s32)((f32)o[1] + dy);
            }
        }
        total = (u16)(total + l->cols);
    }
    first->tiles = g_ControlLabelTiles;
    first->positions = g_ControlLabelPos;
    first->cols = total;
    Font_SetLayoutMode(2, 0x280, 0);
done:
    return result;
}
RE_HOOK(0x004542EA, ControlDiagram_SetLabels);

// @ 00454746  per frame: sets the alpha bytes of both polygons of every button (flicker flag every other button per
// frame), links the 14 records into the draw list when alpha > 0.05, and sets font 8 layer 0's alpha to alpha * 254.
// The two alpha bytes are unset in the EXE (their computation was dropped with the dead return).
void __cdecl ControlDiagram_Draw(HalView* view, ControlButton* buttons, f32 alpha)
{
    u8 alphaA, alphaB;   /* [ebp-0xc], [ebp-0x10]: never assigned */
    s32 i;
    goto done;
    for (i = 0; i < TITLE_NUM_PHYSICAL_BUTTONS; i++) {
        ControlPoly* p = &buttons[i].poly[1];
        for (s32 k = 0; k < 4; k++)
            ((u8*)&p->colour[k])[3] = alphaA;
        p = &buttons[i].poly[0];
        for (s32 k = 0; k < 4; k++)
            ((u8*)&p->colour[k])[3] = alphaB;
        if (((g_RenderFrameCount + i) & 1) != 0)
            buttons[i].obj.flags |= 0x20;
    }
    if (alpha > 0.05f) {
        for (i = 0; i < TITLE_NUM_PHYSICAL_BUTTONS; i++) {
            HalNode* node = &buttons[i].node;
            node->next = view->root;
            if (node->next != NULL)
                node->next->prev = node;
            node->prev = NULL;
            view->root = node;
        }
    }
    Font_SetLayerAlpha(8, 0, (s8)(s32)(alpha * 254.0f));
done:;
}
RE_HOOK(0x00454746, ControlDiagram_Draw);

// 00452b04: confirm dialog ("yes"/"no" texts 0xbd, 0xbf, 0xc0): items 2..4 shown; `b` removes one
void __cdecl Menu_SetupConfirm(Menu* m, u8 a, s8 b)
{
    m->items[2] = TextRes_GetString(0xbd);
    m->items[3] = TextRes_GetString(0xbf);
    m->items[4] = TextRes_GetString(0xc0);
    m->kind[0] = a;
    m->kind[2] = 0;
    m->kind[3] = 0xb;
    m->kind[4] = 0xc;
    m->pos[2][0] = 0;
    m->pos[3][0] = 0xffcc;
    m->pos[4][0] = 0x34;
    m->pos[2][1] = 0x98;
    m->pos[3][1] = 0xa2;
    m->pos[4][1] = 0x7e;
    m->scale[2] = 1.0f;
    m->scale[3] = 0.8f;
    m->scale[4] = 0.8f;
    m->selected = (u8)(4 - (b != 0));
    m->mask |= 0x1c;
    Menu_ShowItems(m, 0x1c, 0);
    m->shadow = 0.0f;
}
RE_HOOK(0x00452B04, Menu_SetupConfirm);

// 00452cfd: difficulty menu: slot items 0..4 from SaveSlots_GetSlotIndex, text 0xa9 as item 2
void __cdecl Menu_SetupDifficulty(Menu* m)
{
    m->items[4] = TextRes_GetString(0xa9);
    SaveSlots_GetSlotIndex(m);
    m->kind[0] = 3;
    m->kind[2] = 0;
    m->kind[3] = 0;
    m->kind[4] = 9;
    m->pos[2][0] = 0xffba;
    m->pos[3][0] = 0x46;
    m->pos[4][0] = 0;
    m->pos[2][1] = 0xbb;
    m->pos[3][1] = 0x97;
    m->pos[4][1] = 0x9f;
    m->scale[2] = 0.6f;
    m->scale[3] = 0.6f;
    m->scale[4] = 1.0f;
    m->selected = 0;
    Menu_ShowItems(m, 0x1f, 0);
    m->shadow = 0.0f;
}
RE_HOOK(0x00452CFD, Menu_SetupDifficulty);

RE_VAR(0x0064A4A8, Menu, g_MenuCopy);
RE_VAR_DEF(0x0064A4A8, 0xf8, Menu, g_MenuCopy);

// 00452c01: main menu: the 0xf8 byte definition is copied to 0064a4a8 first and the copy is
// returned, so the localised texts and positions set afterwards only change the source `def`
Menu* __cdecl Menu_Setup(Menu* def)
{
    hal_MemCopy(&g_MenuCopy, def, sizeof(Menu));
    def->items[0] = TextRes_GetString(0xbd);
    def->items[1] = TextRes_GetString(0xbf);
    def->items[2] = TextRes_GetString(0xc0);
    def->kind[0] = 0;
    def->kind[1] = 0x10;
    def->kind[2] = 0x11;
    def->pos[0][0] = 0;
    def->pos[1][0] = 0xffcc;
    def->pos[2][0] = 0x34;
    def->pos[0][1] = 0x25;
    def->pos[1][1] = 0x2f;
    def->pos[2][1] = 0xb;
    def->scale[0] = 1.1f;
    def->scale[1] = 0.9f;
    def->scale[2] = 0.9f;
    def->selected = 2;
    def->mask = 7;
    Menu_ShowItems(def, def->mask, 1);
    def->shadow = 0.0f;
    return &g_MenuCopy;
}
RE_HOOK(0x00452C01, Menu_Setup);

RE_FUNC(0x0043A9D7, void, __cdecl, LayerPool_SetPriority, (LayerPool* pool, FontLayer* layer, u8 priority));

RE_VAR(0x0064A880, SaveSlot[3], Slot);
RE_VAR_DEF(0x0064A880, 0xd8, SaveSlot[3], Slot);
#define SLOT(i)   (&Slot[i])

// 0044f317: reset the three visible slot cards
void __cdecl SaveSlots_Clear(void)
{
    for (u8 i = 0; i < 3; i++) {
        SaveSlot* s = SLOT(i);
        s->picture = NULL;
        s->x = 0;
        s->y = 0;
        s->scale = 1.0f;
        s->SavedGame = NULL;
        s->rank = 0;
        s->rank = 0;
        s->isLoaded = 0;
        s->fade = 0.0f;
        s->loadId = 0;
        s->file[0] = 0;
        s->state = 3;
        s->alpha = 1.0f;
        s->isEmpty = 1;
        s->logoAngle = 0.0f;
    }
}
RE_HOOK(0x0044F317, SaveSlots_Clear);

// 0044fda3: slot text fade. c: set the alpha (a*254) of font 5 layers 2..4; b: store `a` as the
// alpha of each card, skipping the selected card unless d is set and the others when e is
void __cdecl SaveSlots_SetColours(f32 a, u8 b, u8 c, u8 d, u8 e)
{
    if (c) {
        for (u8 i = 2; i < 5; i++)
            Font_SetLayerAlpha(5, i, (s8)(s32)(a * k_FontAlphaMax));
    }
    if (b) {
        s32 selected = *(s8*)&g_CardSel;
        for (u8 i = 0; i < 3; i++) {
            if ((s32)i == selected && !d)
                continue;
            if ((s32)i != selected && e)
                continue;
            SLOT(i)->alpha = a;
        }
    }
}
RE_HOOK(0x0044FDA3, SaveSlots_SetColours);

// 0044fe79: the medal count line (gold / silver / bronze) of the title's slot card; `medal_array` is
// 19 medal levels (0..3) or NULL for an empty slot
void __cdecl Title_FormatMedals(const u8* medal_array)
{
    u8 count[4] = {0, 0, 0, 0};
    char text[0x40];
    if (medal_array) {
        for (u8 i = 0; i < MAX_LEVELS; i++) {
            FE_ASSERT(medal_array[i] <= MEDAL_GOLD, "medal_array[i] <= MEDAL_GOLD", "title.c", 0xb54);
            count[medal_array[i]]++;
        }
    }
    sprintf(text, "~%d\n\n~~~~~~~~~%d\n\n~~~~~~~~%d", count[3], count[2], count[1]);
    Font_SetText(8, k_strMedalIcons, 1, -0xb4, -0x7f);
    Font_SetText(8, text, 2, -0xbc, -0x7f);
    Font_SetText(8, text, 3, -0xbb, -0x7d);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, 1), 0xf);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, 2), 0xa);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, 3), 0xc);
    Font_SetLayerColour(8, 1, g_TitlePale);
    Font_SetLayerColour(8, 2, g_TitlePale);
    Font_SetLayerColour(8, 3, g_TitleBlack);
    Font_CentreLayer(8, 1, 1.0f);
    Font_CentreLayer(8, 2, 1.2f);
    Font_CentreLayer(8, 3, 1.2f);
    Title_SetFontAlpha(0.0f);
}
RE_HOOK(0x0044FE79, Title_FormatMedals);

RE_FUNC(0x0043B2F2, void, __cdecl, Save_UnpackMedals, (void* progress, u8* medals19));

// 0044faaf: fill the menu's items (the names on the three slot cards; items[1] is the rank of the first one) in rotated order
// for the current scroll position, and show the medal count of the card that ends up first. Returns that card's index.
u32 __cdecl SaveSlots_GetSlotIndex(Menu* m)
{
    u8 medals[0x14];
    s8 first = (s8)((3 - *(s8*)&g_CardTurn) % 3);
    m->items[0] = Slot[first].name;
    m->items[1] = TextRes_GetString(Slot[first].rank + 0x92);
    m->items[2] = Slot[(first + 1) % 3].name;
    m->items[3] = Slot[(first + 2) % 3].name;
    ProfileProgress* progress = Slot[first].SavedGame;
    if (progress != NULL) {
        Save_UnpackMedals(progress, medals);
        Title_FormatMedals(medals);
    } else {
        Title_FormatMedals(NULL);
    }
    return (u8)first;
}
RE_HOOK(0x0044FAAF, SaveSlots_GetSlotIndex);

// 00451ee6: lay out the menu's items selected by `mask` as text on font 5 (one layer each, centred vertically
// around yBase, 0x24 pixels apart, moved by pos and scaled by scale), and remember each layer's start position
// in itemX / itemY. visible == 1 starts them hidden (alpha 0).
void __cdecl Menu_ShowItems(Menu* m, u32 mask, u8 visible)
{
    for (u32 i = 0; i < m->count; i++) {
        if ((mask & (1u << (i & 0x1f))) == 0)
            continue;
        u16 layer = (u16)i;
        s32 y = (s32)(i * 0x24) - (s32)(m->count * 0x24) / 2 + m->yBase +
                m->pos[i][1];
        Font_SetText(5, (char*)m->items[i], layer, (s16)(m->pos[i][0] - 0x140), (s16)y);
        Font_CentreLayer(5, layer, m->scale[i]);
        if (visible == 1)
            Font_SetLayerAlpha(5, layer, 0);
        FontLayer* l = Font_GetLayer(5, layer);
        m->itemX[i] = l->x;
        m->itemY[i] = l->y;
    }
}
RE_HOOK(0x00451EE6, Menu_ShowItems);

// 0045998c: credits music and reverb: group 0x20, song 0x5e
void __cdecl Credits_InitView(void)
{
    ReverbParams* p = &g_CreditsReverb;
    p->unk_00 = 0xa0;
    p->unk_1a = 1;
    p->unk_02 = 0xa0;
    p->unk_12 = 0x78;
    p->unk_1b = 0x32;
    p->unk_1c = 1;
    p->unk_1e = 0x51e;
    p->unk_20 = 0xf5c;
    p->unk_22 = 0x1999;
    p->unk_24 = 0x800;
    snd_HwCallIfActive(p);
    Audio_PushGroup(0x20);
    Audio_LoadSong(g_GameThreadId, 0x5e);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
}
RE_HOOK(0x0045998C, Credits_InitView);

// Lights of the title's models: the letter wheel, the rebel logo, the medal. The second of a pair shines from the front.
RE_VAR(0x005F2D08, HalLight[1], g_LetterLight);
RE_VAR_DATA(0x005F2D08, 0x58, HalLight[1], g_LetterLight,
{
    { .type = HALLIGHT_POINT, .worldDir = {0.0f, 0.0f, 1.0f}, .color = {1.0f, 0.95f, 0.9f} },
});
RE_VAR(0x005F2D60, HalLight[2], g_RebelLights);
RE_VAR_DATA(0x005F2D60, 0xb0, HalLight[2], g_RebelLights,
{
    { .next = &g_RebelLights[1], .type = HALLIGHT_DIRECTIONAL, .worldDir = {0.0f, 0.0f, 1.0f}, .color = {0.25f, 0.25f, 0.25f} },
    { .prev = &g_RebelLights[0], .type = HALLIGHT_DIRECTIONAL, .worldDir = {-0.5f, 0.5f, 4.0f}, .color = {1.0f, 1.0f, 1.0f} },
});
RE_VAR(0x005F2E18, HalLight[2], g_MedalLights);
RE_VAR_DATA(0x005F2E18, 0xb0, HalLight[2], g_MedalLights,
{
    { .next = &g_MedalLights[1], .type = HALLIGHT_DIRECTIONAL, .worldDir = {0.0f, 0.0f, 1.0f}, .color = {0.5f, 0.5f, 0.5f} },
    { .prev = &g_MedalLights[0], .type = HALLIGHT_DIRECTIONAL, .worldDir = {-0.5f, 0.5f, 4.0f}, .color = {2.0f, 1.5f, 1.0f} },
});

// 0045807e: colours of the lights of the rebel logo (mode 0) or of the medal
void __cdecl Medal_SetSpin(void* unused, u8 mode)
{
    (void)unused;
    switch (mode) {
    case 0:
        g_RebelLights[0].color[0] = 0.20769233f;
        g_RebelLights[0].color[1] = 0.2f;
        g_RebelLights[0].color[2] = 0.1923077f;
        g_RebelLights[1].color[0] = 1.4f;
        g_RebelLights[1].color[1] = 1.344f;
        g_RebelLights[1].color[2] = 1.316f;
        break;
    case 1:
        g_MedalLights[0].color[0] = 0.1f;
        g_MedalLights[0].color[1] = 0.078f;
        g_MedalLights[0].color[2] = 0.078f;
        g_MedalLights[1].color[0] = 1.17f;
        g_MedalLights[1].color[1] = 0.7f;
        g_MedalLights[1].color[2] = 0.49f;
        break;
    case 2:
        g_MedalLights[0].color[0] = 0.1f;
        g_MedalLights[0].color[1] = 0.1f;
        g_MedalLights[0].color[2] = 0.1f;
        g_MedalLights[1].color[0] = 1.4f;
        g_MedalLights[1].color[1] = 1.4f;
        g_MedalLights[1].color[2] = 1.4f;
        break;
    case 3:
        g_MedalLights[0].color[0] = 0.0f;
        g_MedalLights[0].color[1] = 0.0f;
        g_MedalLights[0].color[2] = 0.0f;
        g_MedalLights[1].color[0] = 1.7f;
        g_MedalLights[1].color[1] = 1.19f;
        g_MedalLights[1].color[2] = 0.0f;
        break;
    }
}
RE_HOOK(0x0045807E, Medal_SetSpin);

// 00454f5b: start a title text animation: the wheel stands still (speed 0) at its start angle (86.8997 degrees) with the given
// height and tilt
__attribute__((noipa)) void __cdecl TitleText_Start(TitleText* t, f32 y, f32 tilt)
{
    t->angle = 0x1.5b994ap+6f;
    t->speed = 0.0f;
    t->y = y;
    t->tilt = tilt;
}
RE_HOOK(0x00454F5B, TitleText_Start);

u16 __cdecl Font_GetAlphaMaterial(u16 font_id, s8 ch);   // fonts.c
void __cdecl TitleText_Place(TitleText* t, u8 a, f32 b);

// 00454944: the animated title text (TitleText): two nodes with an object each (0x1d quads, sharing 0x74 vertices and the
// normals, flags 0x6c6000b / 0x6d6000b) and 0x1d letter sprites in two rows (front, back: A-Z!?& of font 5 with
// its alpha material, quad indices 4n.. (back row wound the other way), tint colours); every letter
// is placed on the ring (TitleText_Place) and the animation started (0.65, -14.0).
TitleText* __cdecl TitleText_Create(void)
{
    TitleText* tl = gsys_malloc(sizeof(TitleText), 0);
    FE_ASSERT(tl != NULL, "tl", "title.c", 0x11bd);
    memset(tl, 0, sizeof(TitleText));
    hal_MtxIdentity(&tl->node[0].local);
    hal_MtxIdentity(&tl->node[1].local);
    tl->node[0].objects = &tl->obj[0];
    tl->node[1].objects = &tl->obj[1];
    tl->obj[0].prims = &tl->mesh[0];
    tl->obj[0].verts = tl->verts;
    tl->obj[0].numVerts = TITLE_NUM_LETTERS * 4;
    tl->obj[0].normals = tl->normals;
    tl->obj[0].numNormals = TITLE_NUM_LETTERS;
    tl->obj[0].flags = 0x6c6000b;
    tl->obj[1].prims = &tl->mesh[1];
    tl->obj[1].verts = tl->verts;
    tl->obj[1].numVerts = TITLE_NUM_LETTERS * 4;
    tl->obj[1].normals = tl->normals;
    tl->obj[1].numNormals = TITLE_NUM_LETTERS;
    tl->obj[1].flags = 0x6d6000b;
    tl->mesh[0].polys = (u32*)tl->letters[0];
    tl->mesh[0].numPolys = TITLE_NUM_LETTERS;
    tl->mesh[1].polys = (u32*)tl->letters[1];
    tl->mesh[1].numPolys = TITLE_NUM_LETTERS;
    for (s32 i = 0; i < TITLE_NUM_LETTERS; i++) {
        TitleLetter* a = &tl->letters[0][i];
        TitleLetter* b = &tl->letters[1][i];
        a->quad.flags = HALPOLY_TRANSLUCENT | HALPOLY_TEXTURED | HALPOLY_QUAD | HALPOLY_COLOURS | HALPOLY_LIT;
        a->quad.offsets = 0xe0c9345;
        a->quad.material = 0;
        b->quad.flags = HALPOLY_TRANSLUCENT | HALPOLY_TEXTURED | HALPOLY_QUAD | HALPOLY_COLOURS | HALPOLY_LIT;
        b->quad.offsets = 0xe0c9345;
        b->quad.material = 0;
        u16 mat_id = Font_GetAlphaMaterial(5, g_WheelLetters[i]);
        FE_ASSERT(mat_id != HAL_MATERR, "mat_id != HAL_MATERR", "title.c", 0x11e7);
        a->quad.material = (u32)mat_id << 16;
        b->quad.material = (u32)mat_id << 16;
        a->quad.vtx[0] = (s16)(i << 2);
        a->quad.vtx[1] = (s16)(i * 4 + 2);
        a->quad.vtx[2] = (s16)(i * 4 + 3);
        a->quad.vtx[3] = (s16)(i * 4 + 1);
        b->quad.vtx[0] = (s16)(i << 2);
        b->quad.vtx[1] = (s16)(i * 4 + 1);
        b->quad.vtx[2] = (s16)(i * 4 + 3);
        b->quad.vtx[3] = (s16)(i * 4 + 2);
        b->normal = (s16)i;
        a->normal = (s16)i;
        a->quad.uv[3][0] = 0x1000;
        a->quad.uv[2][1] = 0x1000;
        a->quad.uv[2][0] = 0x1000;
        a->quad.uv[1][1] = 0x1000;
        b->quad.uv[1][0] = 0x1000;
        b->quad.uv[2][1] = 0x1000;
        b->quad.uv[2][0] = 0x1000;
        b->quad.uv[3][1] = 0x1000;
        a->quad.colour[3] = *(u32*)g_TitleLightBlue;
        a->quad.colour[0] = *(u32*)g_TitleLightBlue;
        a->quad.colour[2] = *(u32*)g_TitleBlue;
        a->quad.colour[1] = *(u32*)g_TitleBlue;
        b->quad.colour[3] = *(u32*)g_TitleBlack;
        b->quad.colour[2] = *(u32*)g_TitleBlack;
        b->quad.colour[1] = *(u32*)g_TitleBlack;
        b->quad.colour[0] = *(u32*)g_TitleBlack;
        TitleText_Place(tl, (u8)i, 1.0f);
    }
    TitleText_Start(tl, 0.649999976f, -14.0f);
    return tl;
}
RE_HOOK(0x00454944, TitleText_Create);

// 0045a78f: line buffers of a credits state: slots 2..15 get 0x80 bytes, slots 0/1 0x1000 bytes
void __cdecl Credits_AllocLines(Credits* c)
{
    for (u8 i = 0; i < CREDIT_NUM_LAYERS; i++) {
        if (i >= 2) {
            c->lines[i] = gsys_malloc(0x80, 0);
            FE_ASSERT(c->lines[i] != NULL, "c->Mid[i-2]", "title.c", 0x19b8);
        }
    }
    c->Left = gsys_malloc(0x1000, 0);
    c->Right = gsys_malloc(0x1000, 0);
    FE_ASSERT(c->Left != NULL && c->Right != NULL, "c->Left && c->Right", "title.c", 0x19be);
    c->scroll = 0.0f;
    c->speed = 18.5f;
}
RE_HOOK(0x0045A78F, Credits_AllocLines);

RE_FUNC(0x0046FA6C, void, __cdecl, Model_LoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004876F2, void, __cdecl, SfxObj_InitEffects, (void));

#define g_EndShuttleDefs RE_IMAGE(0x005F3290, EndShuttleDef)            // [18]

// 0045c9b9: the state of the ending's shuttle; loads the 18 model packages of g_EndShuttleDefs and picks a random
// model
EndShuttle* __cdecl Ending_CreateShuttle(void)
{
    EndShuttle* mb = gsys_malloc(sizeof(EndShuttle), 0);
    FE_ASSERT(mb != NULL, "mb", "title.c", 0x1d4f);
    memset(mb, 0, sizeof(EndShuttle));
    for (u8 i = 0; i < 0x12; i++)
        Model_LoadPackage((const char*)RE_IMAGE_PTR(g_EndShuttleDefs[i].package), NULL, 0, 0);
    SfxObj_InitEffects();
    mb->phase = 2;
    mb->model = (u8)(crt_rand() % 0x12);
    mb->time = 0.0f;
    mb->size = 0.0f;
    mb->Instance = NULL;
    return mb;
}
RE_HOOK(0x0045C9B9, Ending_CreateShuttle);

RE_FUNC(0x0046F44C, void, __cdecl, Frame_FromMatrix, (void* out, HalMatrix* m));
RE_FUNC(0x005685B0, void, __thiscall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x0056E960, void, __fastcall, hal_ClearObjectViewFlags, (void* obj));
RE_FUNC(0x004155AD, void*, __cdecl, Glow_Create, (void* inst));
RE_FUNC(0x004153E0, void, __cdecl, Glow_Draw, (void* glow, f32* eye, f32 speed));
RE_FUNC(0x004815A1, u32, __cdecl, Sfx_AttachCraftGlows, (void* glow, void* inst));
RE_FUNC(0x00481C4E, void, __cdecl, Sfx_AnimateGlows, (void* glow, void* unused, f32 dt));
RE_FUNC(0x00481D18, void, __cdecl, Sfx_DrawGlows, (void* glow, void* inst, void* view));
RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (void* inst));
RE_FUNC(0x0059E570, int, __cdecl, crt_strcmp, (const char* a, const char* b));
RE_FUNC(0x004706D7, void*, __cdecl, Model_CreateInst, (const char* name));
u32 __cdecl Input_GetMenuKeys(u32 player);
void __cdecl Bridge_ApplyTransform(HalNode* a, HalNode* b, ModelNodeInfo* ta, ModelNodeInfo* tb, f32 roll);

RE_VAR(0x0064A830, HalNode, g_EndingNode);
RE_VAR_DEF(0x0064A830, 0x4c, HalNode, g_EndingNode);
RE_VAR(0x0064A9D0, HalObject, g_EndingObj);
RE_VAR_DEF(0x0064A9D0, 0x44, HalObject, g_EndingObj);

// The ending's own MSG_DRAW data and lists. Its last word (never written here) is g_MedalShadowBackdrop.
RE_VAR(0x006497A8, DrawMsgArgs, g_EndingDraw);
RE_VAR_DEF(0x006497A8, 0x50, DrawMsgArgs, g_EndingDraw);
RE_VAR(0x00649790, HalNode*[VPLIST_COUNT], g_EndingDrawLists);
RE_VAR_DEF(0x00649790, 0x10, HalNode*[VPLIST_COUNT], g_EndingDrawLists);

// 0045ca82: one frame of the shuttle on the ending screen (EndShuttle has its phases).
// Also rebuilds the small fixed scene (g_EndingDraw, g_EndingNode and g_EndingObj) every call.
// Quirk: Sfx_DrawGlows gets g_EndingDraw, not `view`.
void __cdecl Ending_UpdateShuttle(HalView* view, EndShuttle* mb, f32 fade, f32 dt)
{
    HalMatrix mtx;
    for (u8 i = 0; i < 4; i++) {
        g_EndingDrawLists[i] = NULL;
        g_EndingDraw.drawList[i] = &g_EndingDrawLists[i];
    }
    g_EndingDraw.view = view;
    g_EndingDraw.overlay = &g_EndingObj;
    hal_MtxIdentity(&mtx);
    Frame_FromMatrix(&g_EndingDraw.camera, &mtx);
    HalNode* sceneNode = &g_EndingNode;
    sceneNode->children = NULL;
    sceneNode->parent = NULL;
    sceneNode->prev = NULL;
    sceneNode->next = NULL;
    sceneNode->unk_14 = 0;
    sceneNode->objects = &g_EndingObj;
    hal_MtxSetTranslation(&sceneNode->local, g_EndingDraw.camera.pos.x, g_EndingDraw.camera.pos.y,
                          g_EndingDraw.camera.pos.z);
    HalObject* sceneObj = &g_EndingObj;
    sceneObj->source = NULL;
    sceneObj->prev = NULL;
    sceneObj->next = NULL;
    sceneObj->flags = HALOBJ_SPRITES | 0x9000000;
    sceneObj->lights = NULL;
    sceneObj->numNormals = 0;
    sceneObj->numVerts = 0;
    sceneObj->prims = NULL;
    hal_ClearObjectViewFlags(sceneObj);

    switch (mb->phase) {
    case 0:
        mb->size = mb->size + dt;
        if (mb->size > 1.0f) {
            mb->size = 1.0f;
            mb->phase = 1;
        }
        break;
    case 1:
        if (mb->glow != NULL) {
            f32 eye[3];
            eye[0] = (f32)(crt_cos((double)(g_FrontendTimer) * (double)1.1f * (double)3.1415927f / (double)180.0f) * (double)0.4f);
            eye[1] = (f32)(crt_sin((double)(g_FrontendTimer) * (double)1.3f * (double)3.1415927f / (double)180.0f) * (double)0.4f);
            eye[2] = (f32)(crt_sin((double)(g_FrontendTimer) * (double)3.1415927f / (double)180.0f) * (double)0.1f + 8.0);
            Glow_Draw(mb->glow, eye, 3.0f);
        }
        if (mb->engineGlows.type != SFXGLOW_NONE) {
            Sfx_AnimateGlows(&mb->engineGlows, mb->Instance, dt);
            Sfx_DrawGlows(&mb->engineGlows, mb->Instance, &g_EndingDraw);
        }
        mb->time = mb->time + dt;
        if (mb->time > 15.0f || (Input_GetMenuKeys(0) & MENUKEY_Z) != 0)
            mb->phase = 2;
        break;
    case 2:
        mb->size = mb->size - dt;
        if (!(mb->size >= 0.0f)) {
            if (mb->Instance != NULL)
                Model_FreeInst(mb->Instance);
            if (mb->glow != NULL) {
                gsys_free(mb->glow);
                mb->glow = NULL;
            }
            mb->model = (u8)(mb->model + (crt_rand() & 1) + 1) % 0x12;
            mb->Instance = Model_CreateInst((const char*)RE_IMAGE_PTR(g_EndShuttleDefs[mb->model].model));
            FE_ASSERT(mb->Instance != NULL, "mb->Instance", "title.c", 0x1db0);
            mb->glow = Glow_Create(mb->Instance);
            if (((s16*)mb->glow)[1] < 0) {
                gsys_free(mb->glow);
                mb->glow = NULL;
            }
            Sfx_AttachCraftGlows(&mb->engineGlows, mb->Instance);
            if (crt_strcmp((const char*)RE_IMAGE_PTR(g_EndShuttleDefs[mb->model].model), "imp_shuttle") == 0) {
                ModelNodeInfo* infoA;
                ModelNodeInfo* infoB;
                HalNode* nodeA = (HalNode*)Model_FindNode(mb->Instance, "wngrot_a", (void**)&infoA);
                HalNode* nodeB = (HalNode*)Model_FindNode(mb->Instance, "wngrot_b", (void**)&infoB);
                Bridge_ApplyTransform(nodeA, nodeB, infoA, infoB, 115.0f);
            }
            mb->size = 0.0f;
            mb->time = 0.0f;
            mb->phase = 0;
        }
        break;
    }
    mb->angle = (f32)((double)dt * (double)30.0f + (double)mb->angle);
    if ((double)mb->size * (double)fade > (double)0.05f) {
        const EndShuttleDef* rec = &g_EndShuttleDefs[mb->model];
        ModelInst* inst = mb->Instance;
        HalMatrix* m = &inst->nodes[0].local;
        f32 sc = (f32)((double)Math_SmoothStep(mb->size) * (double)rec->scale * (double)0.2f * (double)fade);
        hal_MtxSetScale(m, sc, sc, sc);
        hal_MtxRotateY(m, mb->angle);
        hal_MtxRotateX(m, (f32)(crt_sin((double)g_FrontendTimer) * 10.0 + 5.0));
        hal_MtxRotateZ(m, (f32)(crt_sin((double)g_FrontendTimer / (double)2.0f) * 2.5));
        hal_MtxAddTranslation(m, 0.0f, (f32)((double)0.1f + (double)rec->y), 7.0f);
        // link the model's node at the head of the view's list
        HalNode* node = (HalNode*)inst->nodes;
        node->next = view->root;
        if (node->next != NULL)
            node->next->prev = node;
        node->prev = NULL;
        view->root = node;
    }
}
RE_HOOK(0x0045CA82, Ending_UpdateShuttle);

// 00455dea: the paged table screen ("h_state"; Passcode_Screen in the map): five 0x1a byte records at a time
// (+0 name (0x14 bytes), +0x14 byte text id, +0x16 u16 of three 5 bit fields), drawn with fonts 0xb, 5 and 8.
// `h_state` has the phases and the places of the layers. `fade` scales the slide offset, `keys` allows the skip keys (player `player`).
// Quirk: the colour cycling of the five name layers reads 3 bytes only; the original local has a 4th
// uninitialised byte that Font_SetLayerColour ignores.
#define g_HsLine1       ((char*)RE_ADDR(0x00649C70))
RE_VAR(0x00649708, LayerPool *, g_HsHiddenPool);
RE_VAR_DEF(0x00649708, 0x4, LayerPool *, g_HsHiddenPool);
RE_VAR(0x0064A958, Backdrop *, g_HsCursor);
RE_VAR_DEF(0x0064A958, 0x4, Backdrop *, g_HsCursor);
RE_VAR(0x006493EC, FontGlow *, g_TitleInfoGlow);
RE_VAR_DEF(0x006493EC, 0x4, FontGlow *, g_TitleInfoGlow);
RE_VAR(0x0064A960, SpeechQueue *, g_TitleSpeechQueue);
RE_VAR_DEF(0x0064A960, 0x4, SpeechQueue *, g_TitleSpeechQueue);

void __cdecl Passcode_Screen(const HighScoreRecord* table, HighScoreState* h_state, u32 player, f32 dt, f32 fade, s8 keys)
{
    s16 tabs[10] = {0x13d, 0x165, 0x18d, 0, 0x2d, 0x5a, 0x140, 0x168, 0x190, 0};
    char line2[0x80];
    char cols[3][0x30];
    char name[0x14 + 4];
    f32 amp = 0.0f;   // slide amount 0..254 (ebp-8)

    FE_ASSERT(h_state != NULL, "h_state", "title.c", 0x1350);

    switch (h_state->phase) {
    case 0: {
        Font_SetTabStops(0xb, tabs + 4, 5);
        Font_SetTabStops(5, tabs + 4, 5);
        Font_SetLayoutMode(1, 0, 0);
        line2[0] = 0;
        g_HsLine1[0] = 0;
        cols[2][0] = 0;
        cols[1][0] = 0;
        cols[0][0] = 0;
        s8 row = 0;
        for (s8 i = h_state->first; i < h_state->first + 5; i++, row++) {
            const HighScoreRecord* rec = table + i;
            u16 packed = rec->packedScore;
            u8 grade = (u8)((packed & 0x1f) + ((packed >> 5) & 0x1f) * 2 + ((packed >> 10) & 0x1f) * 4);
            grade >>= 2;
            if (grade >= 0x10)
                grade = 0xf;
            const char* gradeText = TextRes_GetString(grade + 0x92) + 1;
            const char* kindText = TextRes_GetString(rec->mission);
            crt_sprintf(g_HsLine1 + crt_strlen(g_HsLine1), "\t\t%s\t\t\t\n\t\t%s", kindText, gradeText);
            g_HsLine1[crt_strlen(g_HsLine1) - 1] = 0;
            crt_sprintf(g_HsLine1 + crt_strlen(g_HsLine1), "\n\n\n");
            const char* rankText;
            if (i == 0)
                rankText = TextRes_GetString(0xc2);
            else if (i == 1)
                rankText = TextRes_GetString(0xc3);
            else if (i == 2)
                rankText = TextRes_GetString(0xc4);
            else
                rankText = TextRes_GetString(0xc5);
            crt_sprintf(line2 + crt_strlen(line2), "%d%s\n\n\n\n", i + 1, rankText);
            crt_sprintf(cols[0] + crt_strlen(cols[0]), "%d\n\n\n\n", (packed >> 10) & 0x1f);
            crt_sprintf(cols[1] + crt_strlen(cols[1]), "%d\n\n\n\n", (packed >> 5) & 0x1f);
            crt_sprintf(cols[2] + crt_strlen(cols[2]), "%d\n\n\n\n", packed & 0x1f);
            crt_strcpy(name, (const char*)rec);
            Font_SetText(5, name, row + 2, -0xb1, row * 0x44 - 0x9c);
        }
        Font_SetText(0xb, g_HsLine1, 1, -0x103, -0x80);
        Font_SetText(0xb, line2, 2, -0xda, -0x80);
        Font_SetLayoutMode(2, 0x280, 0);
        for (s8 k = 0; k < 3; k++)
            Font_SetText(0xb, cols[k], k + 3, (u16)tabs[k] - 0x20e + (k == 2), -0x82);
        Font_SetLayoutMode(1, 0, 0);
        for (s8 k = 0; k < 5; k++) {
            Font_CentreLayer(5, k + 2, 0.71f);
            Font_SetLayerColour(5, k + 2, g_TitleGold);
        }
        for (s8 k = 1; k <= 5; k++) {
            Font_SetLayerColour(0xb, k, g_TitlePale);
            Font_CentreLayer(0xb, k, 1.0f);
        }
        Font_SetTabStops(8, tabs, 7);
        Font_SetText(8, k_strHsMedalHeads, 1, -0xcd, -0x7a);
        LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, 1), 0x19);
        Font_SetLayerColour(8, 1, g_TitleWhite);
        Font_CentreLayer(8, 1, 1.0f);
        Font_SetLayoutMode(2, 0x280, 0);
        Font_ClearTabStops(0xb);
        Font_ClearTabStops(8);
        Font_ClearTabStops(5);
        for (s8 k = 0; k < 5; k++) {
            FontLayer* l = Font_GetLayer(0xb, k + 1);
            h_state->textX[k] = l->x;
            h_state->textY[k] = l->y;
            l = Font_GetLayer(5, k + 2);
            h_state->nameX[k] = l->x;
            h_state->nameY[k] = l->y;
            if (k < 1) {
                l = Font_GetLayer(8, k + 1);
                h_state->headX[k] = l->x;
                h_state->headY[k] = l->y;
            }
        }
        h_state->phase = 1;
    }
        // fall through
    case 1: {
        f32* timer = &h_state->time;
        *timer = (f32)((double)dt * (double)1.2717f + (double)*timer);
        if (*timer > 1.0f)
            *timer = 1.0f;
        amp = (f32)((double)*timer * (double)254.0f);
        if (!(*timer < 1.0f || *timer > 1.0f)) {
            *timer = 0.0f;
            h_state->phase = 2;
        }
        break;
    }
    case 2: {
        f32* timer = &h_state->time;
        s8 dir = 1;
        *timer = *timer + dt;
        amp = 254.0f;
        if (keys != 0) {
            if (Input_GetMenuKeys(player) & MENUKEYS_UP) {
                *timer = 10.0f;
                dir = -1;
            }
            if (Input_GetMenuKeys(player) & MENUKEYS_DOWN)
                *timer = 10.0f;
        }
        if (*timer >= 10.0f) {
            sndFXStart(0x7b, 0x3c, 0x40);
            h_state->dir = dir;
            *timer = 0.0f;
            h_state->phase = 3;
        }
        break;
    }
    case 3: {
        f32* timer = &h_state->time;
        *timer = (f32)((double)dt * (double)1.2717f + (double)*timer);
        if (*timer > 1.0f)
            *timer = 1.0f;
        amp = (f32)(((double)1.0f - (double)*timer) * (double)254.0f);
        if (!(*timer < 1.0f || *timer > 1.0f)) {
            h_state->first = (s8)(h_state->first + h_state->dir * 5);
            if (h_state->first >= 10)
                h_state->first = 0;
            if (h_state->first < 0)
                h_state->first = 5;
            *timer = 0.0f;
            h_state->phase = 0;
        }
        break;
    }
    }

    for (s8 k = 0; k < 8; k++)
        LayerPool_SetVisible(g_HsHiddenPool, Font_GetLayer(0xb, k), 0);

    for (s8 k = 0; k < 5; k++) {
        f32 ss = Math_SmoothStep((f32)((double)1.0f - (double)amp * (double)fade / (double)254.0f));
        volatile f32 off = (f32)((double)ss * (double)350.0f);
        if (h_state->phase == 3)
            off = (f32)((double)off * (double)-1.0f);
        off = (f32)((double)off * (double)1.5f);
        Font_SetLayerAlpha(0xb, k + 1, -1);
        FontLayer* l = Font_GetLayer(0xb, k + 1);
        f32 sign = k < 2 ? -1.0f : 1.0f;
        l->y = (f32)((double)sign * (double)off + (double)h_state->textY[k]);
        Font_SetLayerAlpha(5, k + 2, -2);
        l = Font_GetLayer(5, k + 2);
        l->y = (f32)((double)h_state->nameY[k] + (double)off);
        if (k < 1) {
            Font_SetLayerAlpha(8, k + 1, -2);
            l = Font_GetLayer(8, k + 1);
            l->y = (f32)((double)h_state->headY[k] + (double)off);
        }
    }

    for (s8 k = 0; k < 5; k++) {
        volatile f32 t = (f32)(crt_sin((double)g_FrontendTimer / (double)10.0f +
                                       (double)(4 - k) * (double)3.1415927f / (double)3.0f) * 0.5 + 0.5);
        t = Math_SmoothStep(t);
        volatile f32 u = (f32)((double)1.0f - (double)t);
        u8 rgb[4];
        rgb[0] = (u8)(s32)((double)g_TitleDarkGold[0] * (double)t + (double)u * (double)255.0f);
        rgb[1] = (u8)(s32)((double)g_TitleDarkGold[1] * (double)t + (double)u * (double)255.0f);
        rgb[2] = (u8)(s32)((double)g_TitleDarkGold[2] * (double)t + (double)u * (double)255.0f);
        Font_SetLayerColour(5, k + 2, rgb);
    }

    if (g_HighScoreRank != 0) {
        FontLayer* l = Backdrop_GetLayer(g_HsCursor);
        s32 row = (s32)g_HighScoreRank - 1;
        if (row < h_state->first || row >= h_state->first + 5) {
            LayerPool_SetVisible(g_FrontendPool, l, 0);
        } else {
            l->flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
            *(u32*)l->rgba = *(u32*)g_HsCursorColour;
            l->scaleX = 3.9f;
            l->scaleY = 3.2f;
            l->x = (f32)((double)-64.0f * (double)l->scaleX);
            l->y = (f32)((double)-16.0f * (double)l->scaleY - (double)93.0f - (double)27.0f +
                         (double)((s32)g_HighScoreRank - h_state->first - 1) * (double)68.0f);
            l->rgba[3] = (u8)(s32)((crt_sin((double)g_FrontendTimer / (double)5.5f) * 15.0 + 75.0) *
                                       (double)amp / 254.0 * (double)fade);
            LayerPool_SetVisible(g_FrontendPool, l, l->rgba[3] != 0);
        }
    }
}
RE_HOOK(0x00455DEA, Passcode_Screen);

RE_FUNC(0x0046F820, void, __cdecl, Model_InitSystem, (void));
RE_FUNC(0x0048AF00, void, __cdecl, Speech_Init, (u8 packageId, u8 volume));
RE_FUNC(0x0048C380, void, __cdecl, TexAnim_Init, (s32 count));
RE_FUNC(0x00414850, u16, __cdecl, Glow_LoadTexture, (const char* name));
RE_FUNC(0x0046D250, void, __cdecl, Node_InitPool, (void));
RE_FUNC(0x0046D9C8, void, __cdecl, Obj_InitPool, (void));
RE_FUNC(0x00466160, void, __cdecl, ObjLists_Create, (void));
RE_FUNC(0x004731E0, void, __cdecl, Particle_Init, (void));

// 0045c823: set up the ending scene: 640x300 view, two 0x10 layer pools, font 5 (priority 0x19 for
// layers 8, 10, 12), the model/effect pools and the "level/lv_5/ref_TM" reflection texture
void __cdecl Ending_LoadLevel(void)
{
    Frontend_SetViewport(300, 0x96);
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagC(0);
    hal_SetBorderFlagB(1);
    hal_SetDefaultRenderMode(1);
    hal_IsRenderReady();
    hal_MtxIdentity(&g_TitleView.matrix);
    g_FrontendPool = LayerPool_Create(0x10);
    g_FrontendPool2 = LayerPool_Create(0x10);
    g_RenderFrameCount = 0;
    Font_Load(g_FrontendPool, 5, 0xd, 0x80);
    Font_SetLayoutMode(2, 0x280, 0);
    Font_AddLayersToPool(5, 0x14);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 8), 0x19);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 10), 0x19);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 12), 0x19);
    Model_InitSystem();
    Speech_Init(0, g_GameInfo.volume[2]);
    Frontend_NoOp1();
    TexAnim_Init(0x20);
    Glow_LoadTexture("level/lv_5/ref_TM");
    Node_InitPool();
    Obj_InitPool();
    ObjLists_Create();
    Particle_Init();
}
RE_HOOK(0x0045C823, Ending_LoadLevel);

void __cdecl Shadow_CreateMaterials(f32 scale);   // backdrop.c
RE_FUNC(0x004339A3, void, __cdecl, Font_LoadEffectMaterials, (s8 skipSolid));

// 004500a3: set up the gold medal screen: 640x480 view with the borders off, three layer pools (0x40,
// 8, 8), the "frontend/gold_TM" material (kept at 0x64a974, asserted valid), fonts 5, 8 and 11
// (5's layers 8/10/12 get the pale colour and priority 0x19, 8 gets the centred line offset and a
// glow (font 8, layer 14) in the second colour), centre-mode layout, models, speech, shadows.
void __cdecl Title_InitGoldMedals(void)
{
    Frontend_SetViewport(0x1e0, 0xf0);
    hal_SetBorderFlagA(0);
    hal_SetDefaultRenderMode(0);
    hal_IsRenderReady();
    hal_MtxIdentity(&g_TitleView.matrix);
    g_FrontendPool = LayerPool_Create(0x40);
    g_FrontendPool2 = LayerPool_Create(8);
    g_HsHiddenPool = LayerPool_Create(8);
    g_RenderFrameCount = 0;
    TexAnim_Init(4);
    RefMat = Glow_LoadTexture("frontend/gold_TM");
    FE_ASSERT(RefMat != HAL_MATERR, "RefMat != HAL_MATERR", "title.c", 0xb9c);
    Font_LoadEffectMaterials(1);
    Font_Load(g_FrontendPool, 5, 0xd, 0x20);
    Font_Load(g_FrontendPool, 8, 0x11, 0x400);
    Font_Load(g_HsHiddenPool, 0xb, 8, 0x200);
    Font_AddLayersToPool(0xb, 0x14);
    Font_SetLayerColour(5, 8, g_TitleBlack);
    Font_SetLayerColour(5, 10, g_TitleBlack);
    Font_SetLayerColour(5, 12, g_TitleBlack);
    Font_AddLayersToPool(8, 0x14);
    Font_AddLayersToPool(5, 0x14);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 8), 0x19);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 10), 0x19);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 12), 0x19);
    Font_SetLineOffsetFn((void*)Title_GetTextWidth);
    g_TitleInfoGlow = FontGlow_Create(8, 0x28, 0xe, -0x108, -0x80, 0xb4, 1.35f);
    Font_SetLayerColour(8, 0xe, g_TitlePale);
    Font_SetLayoutMode(2, 0x280, 0);
    Model_InitSystem();
    Speech_Init(0, g_GameInfo.volume[2]);
    g_TitleSpeechQueue = NULL;
    Shadow_CreateMaterials(150.0f);
    Frontend_NoOp1();
}
RE_HOOK(0x004500A3, Title_InitGoldMedals);

// 00455909: fade the letter sprites of a title text: while alpha < 1 every letter of both rows
// gets the alpha in all four vertex colours, and the flag 0x20 is set on the objects of the two rows
void __cdecl TitleText_Fade(TitleText* t, f32 a)
{
    if (!(a < 1.0f))
        return;
    for (s32 i = 0; i < TITLE_NUM_LETTERS; i++) {
                for (s32 r = 0; r < 2; r++) {
            u8 v = (u8)(s32)((double)a * 255.0);
            t->letters[r][i].quad.rgba[3][3] = v;
            t->letters[r][i].quad.rgba[2][3] = v;
            t->letters[r][i].quad.rgba[1][3] = v;
            t->letters[r][i].quad.rgba[0][3] = v;
        }
    }
    t->obj[0].flags |= 0x20;
    t->obj[1].flags |= 0x20;
}
RE_HOOK(0x00455909, TitleText_Fade);

// 00456dde: the volume slider: knob alpha follows `v`, track length follows `max` (127 = full), both
// at screen height y; hidden when v (or the length) is 0
void __cdecl Slider_Update(LayerPool* pool, f32 v, f32 y, u8 max)
{
    Slider* s = g_TitleSlider;
    FontLayer* track = &s->track;
    FontLayer* knob = &s->knob;
    track->scaleX = (f32)max / 127.0f;
    knob->rgba[3] = (u8)(s32)((double)v * 255.0);
    track->rgba[3] = knob->rgba[3];
    knob->y = y;
    track->y = y;
    LayerPool_SetVisible(pool, track, (v != 0.0f && track->scaleX != 0.0f) ? 1 : 0);
    LayerPool_SetVisible(pool, knob, v != 0.0f ? 1 : 0);
    Shadow_UpdateLayers(pool, pool, &s->shadow, 0.0f);
}
RE_HOOK(0x00456DDE, Slider_Update);

// One row of the option table at 0x005f2ac0 (12 bytes, 7 rows)
typedef struct MenuOptionDef {
    u16 textOff;        // +0 string id when the progress bit is clear
    u16 textOn;         // +2 string id when it is set
    u8  global;         // +4 0: bit tested in the player's own flag word, else in word 1
    u8  unk_05;
    u16 bit;            // +6 flag bit (0 = always shown, unless `global` and there is no N64 memory expansion)
    u16 key;            // +8 matches the caller's `key`
    u8  unk_0a;
    u8  variant;        // +0xb matches the caller's `variant`
} MenuOptionDef;
#define g_MenuOptionDefs ((const MenuOptionDef*)RE_ADDR(0x005F2AC0))

// 00452006: append to the menu `m` (text, kind 5, row index as the value) every
// table row matching `key` and `variant`; `n` is the running count, returned
u8 __cdecl Menu_FindItem(u32 player, Menu* m, u16 key, u8 n, s8 variant)
{
    for (u32 i = 0; i < 7; i++) {
        const MenuOptionDef* d = &g_MenuOptionDefs[i];
        if (d->bit == 0 && d->global != 0 && g_GameInfo.expansionPak == 0)
            continue;
        if (d->key != (u8)key || (u8)variant != d->variant)
            continue;
        u32 flags = (d->global == 0) ? g_PlayerCtrlFlags[player & 0xff] : g_PlayerCtrlFlags[1];
        u32 id = (flags & (1u << d->bit)) ? d->textOn : d->textOff;
        m->items[n] = TextRes_GetString((s32)id);
        m->kind[n] = 5;
        m->value[n] = i;
        n++;
    }
    return n;
}
RE_HOOK(0x00452006, Menu_FindItem);

// 004533a8: the star mesh: a node with one object of TITLE_MAX_POLYGON_TILES quads (vertex indices 4n..4n+3 in strip order)
StarMesh* __cdecl Starfield_Create(void)
{
    StarMesh* tl = gsys_malloc(sizeof(StarMesh), 0);
    FE_ASSERT(tl != NULL, "tl", "title.c", 0xfd1);
    memset(tl, 0, sizeof(StarMesh));
    hal_MtxIdentity(&tl->node.local);
    tl->node.objects = &tl->obj;
    tl->obj.prims = &tl->mesh;
    tl->obj.verts = tl->verts;
    tl->obj.numVerts = TITLE_MAX_POLYGON_TILES * 4;
    tl->obj.flags = 0x8260001;
    tl->mesh.polys = (u32*)tl->tiles;
    tl->mesh.numPolys = TITLE_MAX_POLYGON_TILES;
    for (u32 i = 0; i < TITLE_MAX_POLYGON_TILES; i++) {
        TitleQuad* q = &tl->tiles[i];
        q->flags = HALPOLY_TRANSLUCENT | HALPOLY_TEXTURED | HALPOLY_QUAD | HALPOLY_COLOURS | HALPOLY_ONE_SIDED;
        q->offsets = 0xd0c9005;
        q->material = 0;
        q->material = 0xffff0000;
        q->vtx[0] = (u16)(i * 4);
        q->vtx[1] = (u16)(i * 4 + 1);
        q->vtx[2] = (u16)(i * 4 + 3);
        q->vtx[3] = (u16)(i * 4 + 2);
        q->uv[1][1] = 0;
        q->uv[0][1] = 0;
        q->uv[3][1] = 0x1000;
        q->uv[2][1] = 0x1000;
        u32 white = *(u32*)g_TitleWhite;
        q->colour[3] = white;
        q->colour[2] = white;
        q->colour[1] = white;
        q->colour[0] = white;
    }
    return tl;
}
RE_HOOK(0x004533A8, Starfield_Create);

RE_VAR(0x006497F4, Backdrop *, g_MedalShadowBackdrop);  // "rebel_sh"/"medal_sh" drop shadow
RE_VAR_DEF(0x006497F4, 0x4, Backdrop *, g_MedalShadowBackdrop);
RE_VAR(0x006497A0, FontLayer *, g_MedalShadowLayer);
RE_VAR_DEF(0x006497A0, 0x4, FontLayer *, g_MedalShadowLayer);
RE_VAR(0x006493F4, FontLayer *, g_MedalShadow2Layer);  // second, fixed shadow
RE_VAR_DEF(0x006493F4, 0x4, FontLayer *, g_MedalShadow2Layer);
RE_VAR(0x0064A474, Backdrop *, g_TitleBackdrop);
RE_VAR_DEF(0x0064A474, 0x4, Backdrop *, g_TitleBackdrop);
RE_VAR(0x0064AA14, FontLayer *, g_TitleFadeLayer);
RE_VAR_DEF(0x0064AA14, 0x4, FontLayer *, g_TitleFadeLayer);

// 004581ae: create the two medal shadow layers (the first one is the rebel logo's when `rebel`)
void __cdecl Medal_SetShadow(s8 rebel)
{
    const char* name = rebel ? "rebel_sh" : "medal_sh";
    g_MedalShadowBackdrop = Backdrop_CreateBlank(name, 0x40, 0x40, 1);
    g_MedalShadowLayer = Backdrop_GetLayer(g_MedalShadowBackdrop);
    g_MedalShadowLayer->flags |= 0x8c00000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    g_MedalShadowLayer->rgba[0] = 10;
    g_MedalShadowLayer->rgba[1] = 0;
    g_MedalShadowLayer->rgba[2] = 0;
    g_MedalShadowLayer->rgba[3] = rebel ? 0xff : 0xc8;
    LayerPool_Add(g_FrontendPool2, g_MedalShadowLayer, 0xf);

    g_MedalShadow2Layer = Backdrop_GetLayer(Backdrop_CreateBlank("medal_sh", 0x40, 0x40, 1));
    g_MedalShadow2Layer->flags |= 0x2400000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    g_MedalShadow2Layer->rgba[0] = 0;
    g_MedalShadow2Layer->rgba[1] = 0;
    g_MedalShadow2Layer->rgba[2] = 0;
    g_MedalShadow2Layer->rgba[3] = 0xff;
    LayerPool_Add(g_FrontendPool, g_MedalShadow2Layer, 0xf);
}
RE_HOOK(0x004581AE, Medal_SetShadow);

// 004582db: size and place the medal shadow for fade value t (> 0.05 shows it); `mode` makes it 7.5%
// larger
void __cdecl Medal_UpdateFade(f32 t, s8 mode)
{
    if (t > 0.05f) {
        f32 k = mode ? 1.075f : 1.0f;
        FontLayer* l = g_MedalShadowLayer;
        l->scaleX = (f32)((double)t * 1.675f * 512.0f / 640.0f * k);
        l->scaleY = (f32)((double)t * 1.675f * k);
        Backdrop_SetPosition(g_MedalShadowBackdrop, (s16)(s32)(-128.0f * (double)l->scaleX + 14.0f),
                             (s16)(s32)(-128.0f * (double)l->scaleY + 18.0f));
    }
    LayerPool_SetVisible(g_FrontendPool2, g_MedalShadowLayer, t > 0.05f ? 1 : 0);
}
RE_HOOK(0x004582DB, Medal_UpdateFade);

// 00456ee0: slider caption (text 0xc1). style 0 uses font 8 / layer 16 at scale 1.0, style 1 font 9 /
// layer 10 at scale 0.48 with the layer 1.2x taller. Shown only while menu input is locked (the
// original tests GameInfo+0x26 nonzero); otherwise just hides the layer.
void __cdecl Slider_SetStyle(s8 style)
{
    u8 st = (u8)style;
    u8 font = st ? 9 : 8;
    u8 layer = st ? 10 : 16;
    f32 scale = st ? 0.48f : 1.0f;
    f32 xoff = (f32)(st ? 0xa0 + 0x34 : 0xa0);
    if (g_GameInfo.inputLocked) {
        FontLayer* l = Font_GetLayer(font, layer);
        Font_SetLayoutMode(2, 0x280, 0);
        s16 x = (s16)(s32)(-320.0f + xoff);
        Font_SetText(font, (char*)TextRes_GetString(0xc1), layer, x, 0xbe);
        Font_SetLayerColour(font, layer, g_TitleGold);
        Font_CentreLayer(font, layer, scale);
        if (st) l->scaleY *= 1.2f;
        Font_SetLayerAlpha(font, layer, (s8)0xfe);
    } else {
        Font_SetLayerAlpha(font, layer, 0);
    }
}
RE_HOOK(0x00456EE0, Slider_SetStyle);

// 0045b6f9: intro caption layers (font 9, layers 0..9). Layer 8 sits at x = 0x25 - 0x140, the others at
// x = -0x140 (the original's `and al,0xdb` masks only the low byte: -1 -> -0x25, + 0x25 = 0); y comes from a table shifted up by 0x50 on the non-low-memory path. Text rows
// are chosen by Frontend_IsLowMemory (two tables of 10 string pointers at 0x5f2ed0).
void __cdecl Intro_InitView(void)
{
    f32 scales[10] = {0.84f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.4750000f, 0.375f, 0.5f};
    s16 ys[10] = {-0x20, 0x19, 0x2a, 0x3b, 0x59, 0x6a, 0x7b, 0x9b, 0x97, 0x124};
    s16 yoff = (s16)(0x14 + (g_GameInfo.expansionPak ? 0x50 : 0));
    u8 row = Frontend_IsLowMemory() ? 1 : 0;
    Font_SetLayoutMode(2, 0x280, 0);
    for (u8 i = 0; i < 10; i++) {
        s16 x = (s16)((i != 8 ? 0 : 0x25) - 0x140);
        s16 y = (s16)(ys[i] - 0x14 - yoff);
        char* text = (char*)RE_IMAGE_PTR(RE_IMAGE(0x005F2ED0, u32)[row * 10 + i]);
        Font_SetText(9, text, i, x, y);
        Font_SetLayerColour(9, i, g_TitlePale);
        Font_CentreLayer(9, i, scales[i]);
    }
}
RE_HOOK(0x0045B6F9, Intro_InitView);

// 0044ebb1: title transition caption ("\x05" glyph row, font 8 layers 1 and 2) while the menu's
// `screen` is 0. Positions/scales differ on the low-memory path; alpha is `a` * 254.
void __cdecl Title_UpdateTransition(Menu* screen, f32 a)
{
    u8 low = Frontend_IsLowMemory();
    if (screen->screen != 0)
        return;
    const char* t1 = low ? "\x05" : "\x06";
    Font_SetText(8, (char*)t1, 1, (s16)((low ? 0xa : 0) - 0x8b), (s16)((low ? 3 : 0) - 0xc1));
    Font_SetText(8, "\x05", 2, -0x86, -0x93);
    FontLayer* l1 = Font_GetLayer(8, 1);
    FontLayer* l2 = Font_GetLayer(8, 2);
    *(u32*)l1->rgba = *(u32*)g_TitleBlack;
    *(u32*)l2->rgba = *(u32*)g_TitlePale;
    Font_CentreLayer(8, 1, low ? 0.75f : 0.6f);
    Font_CentreLayer(8, 2, 0.6f);
    l1->scaleY = 0.625f;
    l2->scaleY = 0.55f;
    Font_SetLayerAlpha(8, 1, (s8)(s32)(a * 254.0f));
    Font_SetLayerAlpha(8, 2, (s8)(s32)(a * 254.0f));
}
RE_HOOK(0x0044EBB1, Title_UpdateTransition);

RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E330, u8, __cdecl, hal_FinishView, (void));
RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, u8, __cdecl, sndIsIdle, (void));
f32 __cdecl Frontend_GetFrameDelta(void);
void __cdecl Input_PollMenu(void);
FontLayer* __cdecl LayerPool_BuildDrawList(LayerPool* pool);


static void Intro_SetCaptionAlpha(f32 a)
{
    for (u8 i = 0; i < 10; i++)
        Font_SetLayerAlpha(9, i, (s8)(s32)(a * 254.0f));
}

// 0045b1f2: first-time intro (frontend state 10). phase 0 fades the captions in, 1 holds them (2 s, 3 s when the
// N64 memory expansion is present), 2 fades them out; 6 more frames after the fade reaches zero, then it returns.
// With the expansion a model (`obj`, a local the original never assigns) is also spun and queued; that path
// reads uninitialised stack in the original (RE_FIXES: skipped while `obj` is null).
void __cdecl Intro_Run(void)
{
    u8 loops = 6;
    Intro_InitState();
    Intro_InitView();
    f32 alpha = 0.0f;
    f32 hold = 0.0f;
    u8 done = 0;
    g_FrontendTimer = 0.0f;
    u8 phase = 0;
    f32 pulse = 1.0f;
    f32 holdLimit = g_GameInfo.expansionPak ? 3.0f : 2.0f;
#ifdef RE_V10
    Model_InitSystem();
    Model_LoadPackage("frontend/mempak/mempak", NULL, 0, 0);
    ModelInst* obj = Model_CreateInst("mempak");
    Model_SetDrawFlags(obj, NULL, 0x30800000, 0);
    FE_ASSERT(obj != NULL, "Pak != NULL", "title.c", 0x1a97);
#elif defined(RE_FIXES)
    ModelInst* obj = NULL;   // RE_FIXES: skip the model path instead of using an unset pointer
#else
    ModelInst* obj;          // never assigned in the original
#endif
    for (;;) {
        f32 dt = Frontend_GetFrameDelta();
        gsys_PollInput();
        Input_PollMenu();
        g_FrontendTimer = g_FrontendTimer + dt;
        g_TitleView.root = NULL;
        switch (phase) {
        case 0:
            alpha = dt * 2.0f + alpha;
            if (!(alpha <= 1.0f))
                alpha = 1.0f;
            Intro_SetCaptionAlpha(alpha);
            if (alpha == 1.0f)
                phase = 1;
            break;
        case 1:
            hold = hold + dt;
            if (!(hold <= holdLimit)) {
                hold = holdLimit;
                phase = 2;
            }
            break;
        case 2:
            alpha = alpha - dt * 2.0f;
            if (alpha < 0.0f) {
                alpha = 0.0f;
                loops--;
            }
            Intro_SetCaptionAlpha(alpha);
            if (alpha == 0.0f && loops == 0)
                done = 1;
            break;
        }
        Slider_SetStyle(1);
        if (phase >= 1) {
            if (!g_GameInfo.expansionPak) {
                LayerPool_SetVisible(g_FrontendPool, Font_GetLayer(9, 9), 0);
            } else {
                f32 g = g_FrontendTimer;
                f32 s = (f32)(crt_sin((double)g * 10.0) * pulse * (double)0.3f + 1.0);
                if (!(g <= 1.0f)) {
                    pulse = pulse - dt * 2.0f;
                    if (pulse < 0.0f)
                        pulse = 0.0f;
                }
                if (!(g < 0.5f) && g <= 1.0f)
                    s = (Math_SmoothStep((g - 0.5f) * 2.0f) * 0.95f + 0.05f) * s;
                if (phase == 2)
                    s = s * alpha;
                s = s * 0.018f;
                #ifdef RE_FIXES
                if (!(s <= 0.005f) && obj != NULL) {
#else
                if (!(s <= 0.005f)) {
#endif
                    HalMatrix* m = &obj->nodes[0].local;
                    hal_MtxSetScale(m, s, s, s);
                    hal_MtxRotateX(m, -5.0f);
                    f32 ang = (f32)(crt_sin((double)g * (double)1.2f) * 45.0 + 180.0);
                    hal_MtxRotateY(m, ang);
                    hal_MtxAddTranslation(m, 0.0f, 0.5f, 2.4142101f);
                    HalNode* node = (HalNode*)obj->nodes;
                    node->next = g_TitleView.root;
                    if (node->next != NULL)
                        node->next->prev = node;
                    node->prev = NULL;
                    g_TitleView.root = node;
                }
            }
        }
        if (done == 1)
            break;
        hal_IsRenderReady();
        hal_BeginFrame();
        g_TitleView.bitmaps = LayerPool_BuildDrawList(g_FrontendPool);
        g_TitleView.backBitmaps = NULL;
        hal_RenderView(&g_TitleView);
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    hal_BackendEndScene();
    sndSilence();
    while (!sndIsIdle())
        ;
}
RE_HOOK(0x0045B1F2, Intro_Run);

RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const HalView* view, f32 speed));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool, const HalView* view));
RE_FUNC(0x0042896B, u8, __cdecl, Fade_Update, (LayerPool* pool, const HalView* view, f32 dt));
RE_FUNC(0x0042895A, u8, __cdecl, Fade_IsActive, (void));
RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (u8 vol, u16 timeMs, u32 seqId, u8 endAction));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 groupId, u16 songId, void* data, void* para));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x00593BAB, void, __cdecl, snd_HwCallLocked, (void));
RE_FUNC(0x00475037, void, __cdecl, Debug_ScreenshotKey, (void));
// Credit script layout, 00459da0 and 0045a869. The script is text: plain characters build the current layer's
// text, '#' starts a command letter followed by ':' and a digit (or digits):
//   s:N new layer with scale table index N (0.75, 0.5, 0.4)   p:N gap of N half text heights
//   g:N start a group of N columns (1..3)   e:N start column N of the group (back to the group's top)
//   l / c / r left / centre / right aligned layers   q mark "quit when done" (isLast)   m:N screen kind (scrolls; 1 = scrolling page)
//   #:NNN end of the page with a hold time of NNN, flushes the last layer
// The text is laid out into font 9 layers 0..15; the vertical block is then centred on the layers' extent.
static void Credits_PlaceLayer(char* text, s32 layer, s16 groupSize, s16 grp, f32 scale, f32* curY)
{
    f32 x = -320.0f;
    if (groupSize == 2 && grp == 1)
        x = x - 128.0f;
    if (groupSize == 2 && grp == 2)
        x = x + 128.0f;
    if (groupSize == 3 && grp == 1)
        x = x - 213.0f;
    if (groupSize == 3 && grp == 3)
        x = x + 213.0f;
    Font_SetText(9, text, (u16)layer, (s16)(s32)x, (s16)(s32)*curY);
    f32 dy = Font_CentreLayer(9, (u16)layer, scale);
    FontLayer* l = Font_GetLayer(9, (u16)layer);
    l->y = l->y - dy;
    s32 h = (s32)l->positions[(s32)l->cols * 2 - 1] + (s16)Font_GetHeight(9);
    *curY = (f32)((double)h * (double)l->scaleY + (double)l->y + 5.0);
}

#define CR_COLON_ASSERT(ch, line) FE_ASSERT((ch) == ':', "chr == ':'", "title.c", line)

// 00459da0: parse one credits page from the script at c[0] into font 9 layers. Returns the mask of the layers
// used, 0 when the page asks for "m:1" (leave). The text buffer starts at -1: the first character after a
// layer start is written to buf[-1] and so lost (kept; harmless as every page begins with a command).
u32 __cdecl Credits_Parse(Credits* c)
{
    const char** pp = &c->text;
    f32 scale[CREDIT_NUM_LAYERS] = {0.75f, 0.5f, 0.4f};
    char bufMem[0x82];
    char* buf = bufMem + 1;
    f32 curY = 0.0f;
    f32 groupY = 0.0f;
    bool done = false;
    s32 curr_layer = -1;
    s32 len = -1;
    s32 type = 0;
    s32 prevType;
    s16 curr_groupsize = -1;
    s16 grp = 0;
    char chr;

    Font_SetLayoutMode(2, 0x280, 0);
    while (!done) {
        chr = *(*pp)++;
        if (chr == 0) {
            *pp = c->script;
            c->hold = 5.0f;
            break;
        }
        if (chr != '#') {
            buf[len] = chr;
            len++;
            buf[len] = 0;
            continue;
        }
        chr = *(*pp)++;
        switch (chr) {
        case 's':
            prevType = type;
            chr = *(*pp)++;
            CR_COLON_ASSERT(chr, 0x191b);
            type = **pp - '0';
            (*pp)++;
            goto flush;
        case '#': {
            u32 n = 0;
            chr = *(*pp)++;
            CR_COLON_ASSERT(chr, 0x1970);
            for (;;) {
                chr = *(*pp)++;
                if (chr >= '0' && chr <= '9')
                    n = n * 10 + (u8)(chr - '0');
                else {
                    (*pp)--;
                    break;
                }
            }
            c->hold = (f32)n;
            done = true;
            prevType = type;
        }
        flush:
            if (curr_layer != -1)
                Credits_PlaceLayer(buf, curr_layer, curr_groupsize, grp, scale[prevType], &curY);
            curr_layer++;
            len = 0;
            FE_ASSERT((u32)curr_layer < CREDIT_NUM_LAYERS, "curr_layer < CREDIT_NUM_LAYERS", "title.c", 0x1935);
            break;
        case 'p': {
            chr = *(*pp)++;
            CR_COLON_ASSERT(chr, 0x193a);
            s16 gap = (s16)(**pp - '0');
            (*pp)++;
            FE_ASSERT(gap <= 9, "gap <= 9", "title.c", 0x193c);
            curY = (f32)((double)(s32)(gap * (s16)Font_GetHeight(9)) / (double)2.0f + (double)curY);
            break;
        }
        case 'g':
            chr = *(*pp)++;
            CR_COLON_ASSERT(chr, 0x1942);
            curr_groupsize = (s16)(**pp - '0');
            (*pp)++;
            FE_ASSERT(curr_groupsize >= 1 && curr_groupsize <= 3, "curr_groupsize >= 1 && curr_groupsize <= 3", "title.c", 0x1944);
            groupY = curY;
            break;
        case 'e':
            chr = *(*pp)++;
            CR_COLON_ASSERT(chr, 0x194a);
            grp = (s16)(**pp - '0');
            (*pp)++;
            FE_ASSERT(grp >= 1 && grp <= curr_groupsize, "grp >= 1 && grp <= curr_groupsize", "title.c", 0x194c);
            curY = groupY;
            break;
        case 'l':
            Font_SetLayoutMode(1, 0x280, 0);
            grp = 0;
            break;
        case 'r':
            Font_SetLayoutMode(0x10, 0x280, 0);
            grp = 0;
            break;
        case 'q':
            c->isLast = 1;
            break;
        case 'c':
            Font_SetLayoutMode(2, 0x280, 0);
            grp = 0;
            break;
        case 'm':
            chr = *(*pp)++;
            CR_COLON_ASSERT(chr, 0x1965);
            c->scrolls = (u8)(**pp - '0');
            (*pp)++;
            if (c->scrolls == 1)
                return 0;
            break;
        default:
            FE_ASSERT(false, "FALSE", "title.c", 0x1983);
            break;
        }
    }

    u32 mask = (curr_layer == 0 || curr_layer == -1) ? 0 : (1u << (u32)curr_layer) - 1;
    f32 minY = 2000.0f;
    f32 maxY = 0.0f;
    for (u32 i = 0; i < CREDIT_NUM_LAYERS; i++) {
        if (!(mask & (1u << i)))
            continue;
        FontLayer* l = Font_GetLayer(9, (u16)i);
        f32 y = l->y;
        minY = (minY < y || y != y) ? minY : y;   // (compare result on NaN keeps minY)
        f32 bottom = (f32)(((double)(s32)((s32)l->positions[(s32)l->cols * 2 - 1] + (s16)Font_GetHeight(9))) *
                               (double)l->scaleY + (double)l->y);
        maxY = (maxY > bottom) ? maxY : bottom;
    }
    for (u32 i = 0; i < CREDIT_NUM_LAYERS; i++) {
        if (!(mask & (1u << i)))
            continue;
        FontLayer* l = Font_GetLayer(9, (u16)i);
        l->y = (f32)((double)l->y - ((double)maxY - (double)minY) / (double)2.0f);
    }
    return mask;
}
RE_HOOK(0x00459DA0, Credits_Parse);

// 0045a869: lay the parsed page out on screen: the script text (c->text) is split into the left (tab separated
// first column, Left) and right (Right) text blocks and up to 14 middle lines (Mid, '#' starts one) while
// y runs down from -(scroll) - 170 in half line advances; only lines with y in -170..170 are kept
// (flag `inView`). '~' ends the credits (Credits_Free, returns 1), a line past y = 170 ends the page.
// Sets the mask of the visible lines (layers) and advances the scroll by dt * speed * 1.007813.
u32 __cdecl Credits_Layout(Credits* c, f32 dt)
{
    char* lines[CREDIT_NUM_LAYERS];
    u16 len[CREDIT_NUM_LAYERS];
    f32 lineY[CREDIT_NUM_LAYERS];
    f32 yTop = 0.0f;
    bool haveTop = false;
    bool inView = false;
    bool done = false;
    u8 curLine = 0;
    u8 midMax = 2;
    u8 curr_mid_layer = 2;
    f32 y;
    const char* p;

    for (u8 i = 0; i < CREDIT_NUM_LAYERS; i++)
        lines[i] = c->lines[i];
    for (u8 i = 0; i < CREDIT_NUM_LAYERS; i++) {
        LayerPool_SetVisible(g_FrontendPool, Font_GetLayer(9, i), 0);
        lines[i][0] = 0;
        len[i] = 0;
    }
    p = c->text;
    y = (f32)(-(double)c->scroll - (double)170.0f);
    while (!done) {
        char ch = *p++;
        if (ch == 0)
            break;
        if (ch == '~') {
            c->scrolls = 0;
            Credits_Free(c);
            return 1;
        }
        if (ch == '\t') {
            curLine = 1;
            continue;
        }
        if (ch == '#') {
            FE_ASSERT(curr_mid_layer < 16, "curr_mid_layer<16", "title.c", 0x19f8);
            curLine = curr_mid_layer;
            if (inView) {
                curr_mid_layer++;
                midMax = curr_mid_layer;
            }
            lineY[curLine] = y;
            continue;
        }
        if (ch == '\n') {
            if (inView) {
                for (u8 k = 0; k < 2; k++) {
                    lines[k][len[k]] = '\n';
                    len[k]++;
                    lines[k][len[k]] = 0;
                }
            }
            curLine = 0;
            double yd = (double)(s16)Font_GetLineAdvance(9) * (double)0.5f + (double)y;
            y = (f32)yd;
            if (yd >= -170.0 && !(y > 170.0f)) {
                if (!haveTop) {
                    yTop = y;
                    haveTop = true;
                }
                inView = true;
            } else {
                inView = false;
                if (y > 170.0f)
                    done = true;
            }
            continue;
        }
        if (inView) {
            lines[curLine][len[curLine]] = ch;
            len[curLine]++;
            lines[curLine][len[curLine]] = 0;
        }
    }

    Font_SetLayoutMode(0x10, 0, 0);
    Font_SetText(9, c->Left, 0, -7, (s16)(s32)yTop);
    FE_ASSERT(crt_strlen(c->Left) < 4000, "strlen(c->Left) < 4000", "title.c", 0x1a21);
    FontLayer* l = Font_GetLayer(9, 0);
    l->scaleY = 0.5f;
    l->scaleX = 0.5f;
    Font_SetLayoutMode(1, 0, 0);
    Font_SetText(9, c->Right, 1, 7, (s16)(s32)yTop);
    FE_ASSERT(crt_strlen(c->Right) < 4000, "strlen(c->Right) < 4000", "title.c", 0x1a28);
    l = Font_GetLayer(9, 1);
    l->scaleY = 0.5f;
    l->scaleX = 0.5f;
    Font_SetLayoutMode(2, 0x280, 0);
    for (u8 i = 2; i < curr_mid_layer; i++) {
        Font_SetText(9, c->lines[i], i, -0x140, (s16)(s32)lineY[i]);
        FE_ASSERT(crt_strlen(c->lines[i]) < 0x80, "strlen(c->Mid[i-2]) < 128", "title.c", 0x1a31);
        Font_CentreLayer(9, i, 0.6f);
    }
    c->layers = (1u << midMax) - 1;
    c->scroll =
        (f32)((double)dt * (double)c->speed * (double)1.0078130f + (double)c->scroll);
    return 0;
}
RE_HOOK(0x0045A869, Credits_Layout);
void __cdecl Credits_Update(Credits* c, f32 a, f32 dt);


// 00459b05: credits state machine (states: see Credits). The page fades in and out in 1/3 s, `hold` counts down from 6 s, and in
// state 4 (used when the script sets `scrolls`) the page is laid out line by line while fading in over 3 s. `a` scales the final alpha.
void __cdecl Credits_Update(Credits* c, f32 a, f32 dt)
{
    switch (c->state) {
    case 0:
        c->layers = Credits_Parse(c);
        if (c->layers != 0) {
            for (u8 i = 0; i < CREDIT_NUM_LAYERS; i++)
                if (!(c->layers & (1u << i)))
                    LayerPool_SetVisible(g_FrontendPool, Font_GetLayer(9, i), 0);
            c->fade = 0.0f;
            c->state = 1;
        } else if (c->scrolls == 1) {
            Credits_AllocLines(c);
            c->fade = 0.0f;
            c->state = 4;
            break;
        }
        // fall through
    case 1: {
        double t = (double)dt * (double)3.0f + (double)c->fade;
        c->fade = (f32)t;
        if (!((double)c->fade <= 1.0)) {
            c->hold = 6.0f;
            c->fade = 1.0f;
            c->state = 2;
        }
        break;
    }
    case 2:
        c->hold = (f32)((double)c->hold - (double)dt);
        if (c->hold < 0.0f) {
            if (c->isLast != 0)
                g_CreditsDone = 1;
            else
                c->state = 3;
        }
        break;
    case 3:
        c->fade = (f32)((double)c->fade - (double)dt * (double)3.0f);
        if (c->fade < 0.0f) {
            c->fade = 0.0f;
            c->state = 0;
        }
        break;
    case 4:
        c->fade = (f32)((double)dt / (double)3.0f + (double)c->fade);
        if (!(c->fade <= 1.0f))
            c->fade = 1.0f;
        if (Credits_Layout(c, dt) & 0xff) {
            char ch;
            do {
                ch = *c->text;
                c->text++;
            } while (ch != 0x7e);
            c->fade = 0.0f;
            c->state = 0;
        }
        break;
    }
    u8 alpha = (u8)(s32)((double)c->fade * (double)a * (double)254.0f);
    for (u8 i = 0; i < CREDIT_NUM_LAYERS; i++)
        if (c->layers & (1u << i))
            Font_SetLayerAlpha(9, i, (s8)alpha);
}
RE_HOOK(0x00459B05, Credits_Update);
u32 __cdecl Input_GetMenuKeys(u32 player);
Backdrop* __cdecl Backdrop_Load(char* name, s32 mode, s16 tileW, s16 tileH, void* palette, u32 threadId);   // backdrop.c

// 00459483: ending credits (frontend state after Ending_Run). The shared timer 0x64a978 runs in 1/30 s units.
// Phase 0 scrolls (any of the 0xd000 keys, or the flag at 0x64984c, ends it), phase 1 winds the scroll speed
// down, fades the pool out and the music, phase 2 waits for the fade. The "medal_sh" blank layer grows in
// while `shown` > 0.05.
void __cdecl Credits_Run(u8 player)
{
    Credits_InitState();
    Backdrop* bg = Backdrop_Load("credits", 2, 0x40, 0x1e, NULL, g_GameThreadId);
    g_TitleBackdrop = bg;
    Credits_InitView();
    LayerPool_Add(g_FrontendPool, Backdrop_GetLayer(bg), 0xa);
    LayerPool_SetVisible(g_FrontendPool, Backdrop_GetLayer(bg), 1);
    Backdrop_SetPosition(bg, (s16)0xfec0, (s16)0xff6a);
    FontLayer* shade = Backdrop_GetLayer(Backdrop_CreateBlank("medal_sh", 0x40, 0x40, 1));
    g_MedalShadow2Layer = shade;
    shade->flags |= 0x2400000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    shade->rgba[0] = 0;
    shade->rgba[1] = 0;
    shade->rgba[2] = 0;
    shade->rgba[3] = 0xff;
    LayerPool_Add(g_FrontendPool2, shade, 0xf);
    Credits* c = Credits_Alloc();
    g_FrontendTimer = 0.0f;
    f32 scrollA = 1.0f;
    f32 clock = 0.0f;
    u8 musicStarted = 0;
    u8 done = 0;
    u32 phase = 0;
    g_CreditsDone = 0;
    f32 shown = 1.0f;
    for (;;) {
        f32 dt = Frontend_GetFrameDelta();
        dt = dt * 1.1843f;
        gsys_PollInput();
        Input_PollMenu();
        g_FrontendTimer = dt * 30.0f + g_FrontendTimer;
        crt_rand();
        clock = clock + dt;
        if (!(clock <= 0.5f) && !musicStarted) {
            g_TitleSongSeq = sndSeqPlay(0x20, 0x5e, Audio_GetSongData(0x5e), NULL);
            musicStarted = 1;
        }
        g_TitleView.root = NULL;
        switch (phase) {
        case 0:
            shown = shown - dt * 1.5f;
            if (shown < 0.0f)
                shown = 0.0f;
            Credits_Update(c, scrollA, dt);
            if (g_CreditsDone != 0 || (Input_GetMenuKeys(player) & MENUKEYS_SKIP) != 0)
                phase = 1;
            break;
        case 1:
            scrollA = scrollA - dt;
            if (scrollA < 0.0f)
                scrollA = 0.0f;
            Credits_Update(c, 1.0f, dt);
            if (scrollA == 0.0f && !Fade_IsActive()) {
                Fade_Begin(g_FrontendPool2, &g_TitleView, 16.0f);
                sndSeqVolume(0, 400, g_TitleSongSeq, 1);
                phase = 2;
            }
            break;
        case 2:
            if (Fade_Update(g_FrontendPool2, &g_TitleView, dt))
                done = 1;
            break;
        }
        if (shown > 0.05f) {
            FontLayer* l = g_MedalShadow2Layer;
            l->scaleX = Math_SmoothStep(shown) * 5.0f;
            l->scaleY = Math_SmoothStep(shown) * 5.0f;
            l = g_MedalShadow2Layer;
            l->x = -128.0f * l->scaleX;
            l = g_MedalShadow2Layer;
            l->y = -128.0f * l->scaleY;
        }
        LayerPool_SetVisible(g_FrontendPool2, g_MedalShadow2Layer, shown > 0.05f ? 1 : 0);
        if (done == 1)
            break;
        hal_IsRenderReady();
        hal_BeginFrame();
        g_TitleView.bitmaps = LayerPool_BuildDrawList(g_FrontendPool);
        hal_RenderView(&g_TitleView);
        hal_FinishView();
        g_TitleView.bitmaps = LayerPool_BuildDrawList(g_FrontendPool2);
        hal_RenderView(&g_TitleView);
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_ScreenshotKey();
    }
    hal_BackendEndScene();
    Fade_End(g_FrontendPool2, &g_TitleView);
    Title_Shutdown(0);
    sndSilence();
    while (!sndIsIdle())
        ;
    snd_HwCallLocked();
}
RE_HOOK(0x00459483, Credits_Run);

RE_VAR(0x0064A478, ModelNamedObj *, RebelRefFaceNode);
RE_VAR_DEF(0x0064A478, 0x4, ModelNamedObj *, RebelRefFaceNode);

RE_FUNC(0x004C8516, char*, __cdecl, TextTable_Lookup, (const char* key));   // original takes one arg here
void __cdecl Glow_MapCanopy(HalObject* obj, HalMatrix* m, HalVec3* eye);   // craft_fx.c

// 004576e9: the rebel logo that circles in the tally. `t` is the fade (nothing at <= 0.05),
// `timer` the front end clock in 1/30 s. Wobbles the canopy mapping, scale/rotation of the logo and
// queues its first node on the view's node list; view->lights = g_RebelLights.
void __cdecl Tally_UpdateFlash(HalView* view, f32 t, f32 timer)
{
    if (!(t > 0.05f))
        return;
    ModelInst* model = (ModelInst*)RebelLogo[0];
    HalMatrix* m = &model->nodes[0].local;
    g_RebelLights[1].worldDir.x = (f32)crt_sin((double)timer / (double)45.0f);
    g_RebelLights[1].worldDir.y = (f32)crt_cos((double)timer / (double)45.0f);
    g_RebelLights[1].worldDir.z = 0.0f;
    hal_VecNormalize(&g_RebelLights[1].worldDir);
    f32 eye[3];
    eye[0] = (f32)(crt_cos((double)timer * (double)1.1f * (double)3.1415927f / (double)180.0f) * 0.4);
    eye[1] = (f32)(crt_sin((double)timer * (double)1.3f * (double)3.1415927f / (double)180.0f) * 0.4);
    eye[2] = (f32)(crt_sin((double)timer * (double)3.1415927f / (double)180.0f) * 0.1 + 8.0);
    Glow_MapCanopy(RebelRefFaceNode->fn, m, (HalVec3*)eye);
    f32 sc = (f32)((double)t * (double)1.65f * (double)1.075f);
    hal_MtxSetScale(m, sc, sc, sc);
    double rx = crt_sin((double)timer / (double)39.0f) * 2.5 + 180.0;
    hal_MtxRotateX(m, (f32)(crt_sin((double)timer / (double)67.0f) * 1.2 + rx));
    double ry = crt_sin((double)timer / (double)47.0f) * 2.5;
    hal_MtxRotateY(m, (f32)(crt_sin((double)timer / (double)53.0f) * 1.1 + ry));
    hal_MtxRotateZ(m, (f32)((double)Math_SmoothStep(t) * (double)360.0f + (double)180.0f));
    hal_MtxAddTranslation(m, 0.0f, -0x1.99999cp-4f, 15.0f);   // 0xbdccccce (not -0.1f)
    view->lights = g_RebelLights;
    Model_SetDrawFlags(model, NULL, 0x20, 0x100000);
    HalNode* node = (HalNode*)model->nodes;
    node->next = view->root;
    if (node->next != NULL)
        node->next->prev = node;
    node->prev = NULL;
    view->root = node;
}
RE_HOOK(0x004576E9, Tally_UpdateFlash);

// 004583e4: "ty_complete"/"ty_failed"/"ty_over" result banner: a 64x64 blank backdrop named after the
// result (+ language suffix unless result 3), stored in 0x64aa14, scaled by 1.0 and put in the pool.
void __cdecl Tally_ShowResult(u8 result)
{
    const char* names[4] = {k_strTyComplete, k_strTyFailed1, k_strTyFailed2,
                            k_strTyOver};
    f32 scale[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    char name[0x40];
    u8 lang = g_GameInfo.language;
    strcpy(name, names[result]);
    if (result != 3) {
        if (lang == 1) sprintf(name, "%s_d", names[result]);
        if (lang == 2) sprintf(name, "%s_f", names[result]);
        if (lang == 3) sprintf(name, "%s_i", names[result]);
        if (lang == 4) sprintf(name, "%s_s", names[result]);
#ifndef RE_V10
        const char* id = TextTable_Lookup("\\LANGID\\en");
        if (strcmp(id, "de") == 0)
            sprintf(name, "%s_d", names[result]);
        else if (strcmp(id, "fr") == 0)
            sprintf(name, "%s_f", names[result]);
        else if (strcmp(id, "sp") == 0)
            sprintf(name, "%s_s", names[result]);
        else if (strcmp(id, "it") == 0)
            sprintf(name, "%s_i", names[result]);
#endif
    }
    FontLayer* l = Backdrop_GetLayer(Backdrop_CreateBlank(name, 0x40, 0x40, 1));
    g_TitleFadeLayer = l;
    l->flags |= 0x6c00000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    *(u32*)l->rgba = *(u32*)g_TitleAmber;
    l->rgba[3] = 0;
    l->scaleX = scale[result];
    l->scaleY = scale[result];
    l->x = -224.0f * l->scaleX;
    l->y = -96.0f * l->scaleY;
    LayerPool_Add(g_FrontendPool, l, 0xf);
    LayerPool_SetVisible(g_FrontendPool, l, 1);
}
RE_HOOK(0x004583E4, Tally_ShowResult);


u8 __cdecl Medal_Earned(s8 level, MissionStats* s);   // medals.c
MedalRequirement* __cdecl Medal_GetRequirement(u8 level, u8 medal_type);
u8 __cdecl Medal_CheckRequirements(MedalRequirement* r, MissionStats* s);
u8 __cdecl Medal_GetPercentDestroyed(MissionStats* s);
u8 __cdecl Medals_ComputeRank(u8* medals);
void __cdecl Medals_UpdateCheatUnlocks(u8* medals);   // math_utility.c
void __cdecl HighScores_Insert(u8 mission);
void __cdecl Cheat_NoteUnlock(s8 craft);
char* __cdecl Cheat_GetUnlockMessage(s8 craft);
void __cdecl Save_ResetPakState(void);
void __cdecl Save_ClearDirtyFlag(void);
ProfileProgress* __cdecl Save_StoreCurrent(u8 slot);

// 004586be: build the tally text (font 8 = stats, font 5 = headings). `s` are the mission stats
// (time cleared for non-0 result), `a` the level (0x10 = the ending), `b` the result. For a won mission
// (b == 0) it awards the medal, records the high score and the craft unlock, then saves; the medal/rank
// lines compare the stats against the requirements of the next medal grade. Returns the level's medal.
u8 __cdecl Tally_BuildText(u32* s, u8 a, u8 b)
{
    s16 tabs[3] = {0xc0, 0x11c, 0x126};
    char textA[0x100];
    char textB[0x100];
    u8 newBest = 0;
    u8 oldRank = g_ProfileRank;
    u8* medals = g_LevelMedalTable;
    if (b != 0)
        s[0] = 0;
    if (b == 0) {
        u8 medal = Medal_Earned((s8)a, (MissionStats*)s);
        if ((s32)medal > (s32)medals[a]) {
            medals[a] = medal;
            HighScores_Insert(a);
            newBest = 1;
        }
        Cheat_NoteUnlock((s8)a);
    }
    u8 grade = (medals[a] == 3) ? 3 : medals[a] + 1;
    MedalRequirement* req = Medal_GetRequirement(a, grade);
    u8 met = Medal_CheckRequirements(req, (MissionStats*)s);
    u8 pct = Medal_GetPercentDestroyed((MissionStats*)s);
    u8 rank = Medals_ComputeRank(medals);
    const char* unlockMsg = (b == 0) ? Cheat_GetUnlockMessage((s8)a) : NULL;
    g_ProfileRank = rank;
    Save_ResetPakState();
    Medals_UpdateCheatUnlocks(medals);
    Save_StoreCurrent(g_GameInfo.saveSlot);
    Save_ClearDirtyFlag();

    const u16* resultText = k_TallyResultText;
    Font_SetText(8, (char*)TextRes_GetString(resultText[b]), 0xe, -320, -100);
    Font_SetText(8, (char*)TextRes_GetString(resultText[b]), 0xf, -319, -98);
    Font_SetText(5, (char*)TextRes_GetString(a), 0, -320, -140);
    Font_SetText(5, (char*)TextRes_GetString(a), 1, -319, -138);
    s8 lives = g_Lives[0];
    if (lives <= 0 || b == 0) {
        textA[0] = 0;
    } else {
        const char* fmt = (lives != 1) ? TextRes_GetString(0xd3) : TextRes_GetString(0xd4);
        crt_sprintf(textA, fmt, (s32)lives);
    }
    if (unlockMsg != NULL)
        crt_strcpy(textA, unlockMsg);
    Font_SetText(8, textA, 2, -320, -72);
    Font_SetText(8, textA, 3, -319, -70);
    crt_sprintf(textA, TextRes_GetString(0xc6), TextRes_GetString(grade + 0x57));
    // the two selects below are sbb masks: -50/-22 and -48/-20
    Font_SetText(8, textA, 4, -212, (a != 0x10) ? -50 : -22);
    Font_SetText(8, textA, 5, -211, (a != 0x10) ? -48 : -20);
    Font_SetTabStops(8, tabs, 3);
    Font_SetLayoutMode(1, 0, 0);
    Font_SetText(8, (char*)TextRes_GetString(a == 0x10 ? 0xc8 : 0xc7), 6, -202, -15);
    Font_SetText(8, (char*)TextRes_GetString(a == 0x10 ? 0xc8 : 0xc7), 7, -201, -13);

    if (a == 0x10) {
        u16 ids[4] = {0x63, 0x63, 0x62, 0x61};
        if (medals[a] != 3) {
            crt_sprintf(textA, "\n\n\t\t\t%s", TextRes_GetString(ids[grade]));
            crt_sprintf(textB, "\n\n\t%s", TextRes_GetString(ids[medals[a]]));
        } else {
            crt_sprintf(textA, "\n\n\t%s\t\t%s", TextRes_GetString(ids[3]), TextRes_GetString(ids[3]));
            textB[0] = 0;
        }
    } else {
        textB[0] = 0;
        textA[0] = textB[0];
        u16 lenB = 0;
        u16 lenA = lenB;
        for (u16 i = 0; i < 5; i++) {
            char* out = (met & (1u << i)) ? &textA[lenA] : &textB[lenB];
            switch (i) {
            case 0:
                crt_sprintf(out, TextRes_GetString(0xc9), s[0] / 60, s[0] % 60);
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xce), req->maxTime / 60, req->maxTime % 60);
                break;
            case 1:
                crt_sprintf(out, TextRes_GetString(0xca), (u32)((const MissionStats*)s)->score);
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xcf), (u32)req->minScore);
                break;
            case 2:
                crt_sprintf(out, TextRes_GetString(0xcb), (u32)pct);
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xd0), (u32)req->minPercent);
                break;
            case 3:
                crt_sprintf(out, TextRes_GetString(0xcc), (u32)((const MissionStats*)s)->lives);
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xd1), (u32)req->minLives);
                break;
            case 4:
                crt_sprintf(out, TextRes_GetString(0xcd), (u32)((const MissionStats*)s)->other);
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xd2), (u32)req->minOther);
                break;
            }
            crt_sprintf(textB + crt_strlen(textB), "\n");
            lenA = (u16)crt_strlen(textA);
            lenB = (u16)crt_strlen(textB);
        }
    }
    Font_SetText(8, textA, 8, -202, -15);
    Font_SetText(8, textA, 9, -201, -13);
    Font_SetText(8, textB, 10, -202, -15);
    Font_SetText(8, textB, 11, -201, -13);
    Font_ClearTabStops(8);
    Font_SetLayoutMode(2, 0x280, 0);

    if (newBest == 1)
        crt_sprintf(textB, TextRes_GetString(0xd7), TextRes_GetString(medals[a] + 0x57));
    else
        crt_sprintf(textB, TextRes_GetString(0xd8));
    if (rank != oldRank)
        crt_sprintf(textA, TextRes_GetString(0xd9), textB);
    else
        crt_sprintf(textA, TextRes_GetString(0xda), textB);
    Font_SetText(8, textA, 0xc, -320, 0x50);
    Font_SetText(8, textA, 0xd, -319, 0x52);
    Font_SetText(5, (char*)TextRes_GetString(rank + 0x92), 2, -320, newBest ? 0x96 : 0x84);
    Font_SetText(5, (char*)TextRes_GetString(rank + 0x92), 3, -319, newBest ? 0x98 : 0x86);
    for (u16 i = 2; i <= 0xf; i++) {
        Font_CentreLayer(8, i, 1.0f);
        Font_SetLayerColour(8, i, g_TitleBlack);
        if (i & 1)
            LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, i), 0x19);
    }
    Font_SetLayerColour(8, 2, g_TitlePale);
    Font_CentreLayer(8, 2, 1.1f);
    Font_CentreLayer(8, 3, 1.1f);
    Font_SetLayerColour(8, 4, g_TitleGold);
    Font_SetLayerColour(8, 6, g_TitleGold);
    Font_SetLayerColour(8, 8, g_TitleGreen);
    Font_SetLayerColour(8, 0xa, g_TitleRed);
    Font_SetLayerColour(8, 0xc, g_TitlePale);
    Font_SetLayerColour(8, 0xe, g_TitleGold);
    for (u16 i = 0; i < 4; i++) {
        if (i & 1) {
            Font_SetLayerColour(5, i, g_TitleBlack);
            LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, i), 0x19);
        } else {
            Font_SetLayerColour(5, i, g_TitlePale);
        }
        Font_CentreLayer(5, i, (i < 2) ? 0.8f : 0.75f);
    }
    g_TallyUnk6492e4 = 0;
    g_TallyUnk6492e0 = 5.0f;
    g_TallyUnk64985c = 0;
    return medals[a];
}
RE_HOOK(0x004586BE, Tally_BuildText);



RE_VAR(0x00649808, FontLayer, LogoShadowLayer);
RE_VAR(0x006493E4, TitleText *, g_TitleText);
RE_VAR_DEF(0x006493E4, 0x4, TitleText *, g_TitleText);
RE_VAR(0x00649404, void *, Medal);
RE_VAR_DEF(0x00649404, 0x4, void *, Medal);
RE_VAR(0x006497F8, Backdrop *, g_TitleLogoBackdrop);
RE_VAR_DEF(0x006497F8, 0x4, Backdrop *, g_TitleLogoBackdrop);
RE_VAR(0x0064A5A0, void *, g_ControllerInst);
RE_VAR_DEF(0x0064A5A0, 0x4, void *, g_ControllerInst);
RE_VAR(0x0064A87C, Backdrop *, SkywalkerHead);
RE_VAR_DEF(0x0064A87C, 0x4, Backdrop *, SkywalkerHead);
RE_VAR(0x0064A96C, void *, g_HelmetInst);
RE_VAR_DEF(0x0064A96C, 0x4, void *, g_HelmetInst);
RE_VAR(0x0064A97C, Backdrop *, g_TitlePanelBackdrop);
RE_VAR_DEF(0x0064A97C, 0x4, Backdrop *, g_TitlePanelBackdrop);
RE_VAR(0x0064AAC0, Backdrop *, g_TitleSheetBackdrop);
RE_VAR_DEF(0x0064AAC0, 0x4, Backdrop *, g_TitleSheetBackdrop);
RE_VAR_DEF(0x00649808, 0x30, FontLayer, LogoShadowLayer);

// 0044ed23: build the title logo: the 64x32 "logo" backdrop (scale 1.075 * 1.25), a copy of its layer in
// LogoShadowLayer (the shadow, offset +5/+5, black, with its own tile map "LogoShadowLayer.map" that is 0xffff
// everywhere except the last row/column) and the 32x32 "the_headN" pilot head, N chosen by the highest
// set progress bit among 0x80..0x40000.
void __cdecl Title_CreateLogo(void)
{
    g_TitleLogoBackdrop = Backdrop_CreateBlank("logo", 0x40, 0x20, 0);
    FontLayer* l = Backdrop_GetLayer(g_TitleLogoBackdrop);
    l->flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    l->scaleY = 1.075f;
    l->scaleX = 1.075f;
    l->scaleX = l->scaleX * 1.25f;
    Backdrop_SetPosition(g_TitleLogoBackdrop, (s16)(s32)((double)-194.0f * (double)l->scaleX), -197);
    LayerPool_Add(g_FrontendPool, l, 0x23);
    FontLayer* shadow = &LogoShadowLayer;
    hal_MemCopy(shadow, l, sizeof(FontLayer));
    shadow->x = l->x + 5.0f;
    shadow->y = l->y + 5.0f;
    shadow->rgba[0] = 0;
    shadow->rgba[1] = 0;
    shadow->rgba[2] = 0;
    shadow->rgba[3] = 0;
    shadow->tiles = (u16*)gsys_malloc((u32)l->cols * 2 * l->rows, 0);
    FE_ASSERT(shadow->tiles != NULL, "LogoShadowLayer.map", "title.c", 0x9fd);
    hal_MemCopy(shadow->tiles, l->tiles, (u32)l->cols * 2 * l->rows);
    for (u16 y = 0; y < l->rows - 1; y++)
        for (u16 x = 0; x < l->cols - 1; x++)
            shadow->tiles[(u32)y * l->cols + x] = HAL_MATERR;
    LayerPool_Add(g_FrontendPool, shadow, 0x25);

    u16 head = 0;
    u32 prog = g_GameInfo.progressFlags;
    for (u16 k = 0; k < 12; k++)
        if (prog & (0x80u << k))
            head = k + 1;
    char name[16];
    crt_sprintf(name, "the_head%d", (s32)head);
    SkywalkerHead = Backdrop_CreateBlank(name, 0x20, 0x20, 0);
    FE_ASSERT(SkywalkerHead != NULL, "SkywalkerHead", "title.c", 0xa13);
    l = Backdrop_GetLayer(SkywalkerHead);
    l->flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    Backdrop_SetPosition(SkywalkerHead, 0xa4, -150);
    LayerPool_Add(g_FrontendPool, l, 0x22);
}
RE_HOOK(0x0044ED23, Title_CreateLogo);


u8 __cdecl Save_NoOp1(void);
u8 __cdecl Save_NoOp2(void);
ProfileProgress* __cdecl Save_GetSlot(u8 slot_id);
u8 __cdecl Backdrop_ReloadMasked(Backdrop* b, char* name);
u8 __cdecl Frontend_ClearByte(u8* p);
void __cdecl Backdrop_CopyTileIds(Backdrop* dst, Backdrop* src, u32 first);

// The save slot cards: three SaveSlots at 0x64a880.

// 0044f489: advance the cards' load/fade state machines. With `name` just queue the load.
void __cdecl SaveSlots_Refresh(u32 slot, const char* name, f32 t)
{
    u8 found = 0;
    u8 id;
    if (name != NULL) {
        crt_strcpy(SLOT(slot & 0xff)->file, name);
        SLOT(slot & 0xff)->state = 4;
        return;
    }
    for (u8 i = 0; i < 3; i++) {
        if (SLOT(i)->state == 0) {
            found = Frontend_ClearByte(&id);
            break;
        }
    }
    for (u8 n = 0; n < 3; n++) {
        u8 j = (u8)((*(s8*)&g_CardSel + n) % 3);
        SaveSlot* c = SLOT(j);
        switch (c->state) {
        case 4:
            if (!(c->fade <= 0.0f))
                c->fade = c->fade - t;
            if (c->fade <= 0.0f) {
                c->fade = 0.0f;
                c->loadId = Backdrop_ReloadMasked(c->picture, c->file);
                c->isLoaded = 0;
                c->state = 0;
            }
            break;
        case 0:
            if (found == 1) {
                for (u8 k = 0; k < 3; k++) {
                    if (SLOT(k)->loadId == id) {
                        SLOT(k)->isLoaded = 1;
                        SLOT(k)->state = 2;
                        SLOT(k)->isEmpty = (crt_strcmp(SLOT(k)->file, "empty") == 0);
                        break;
                    }
                }
            }
            break;
        case 1:
            c->fade = c->fade - t;
            if (c->fade < 0.0f) {
                c->fade = 0.0f;
                c->state = 3;
            }
            break;
        case 2:
            c->fade = c->fade + t;
            if (!(c->fade <= 1.0f)) {
                c->fade = 1.0f;
                c->state = 3;
            }
            break;
        case 3:
            break;
        default:
            gsys_AssertFail("FALSE", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\title.c", 0xac8);
            break;
        }
    }
    for (u8 i = 0; i < 3; i++) {
        FontLayer* l = Backdrop_GetLayer(SLOT(i)->picture);
        l->flags &= ~(HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR);
        f32 a = SLOT(i)->fade * SLOT(i)->alpha;
        if (a > 0.0f && a < 1.0f)
            l->flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
        l->rgba[3] = (u8)(s32)(a * 255.0f);
        LayerPool_SetVisible(g_FrontendPool, l, l->rgba[3] != 0);
    }
}
RE_HOOK(0x0044F489, SaveSlots_Refresh);

// 0044f911: scroll the slot cards (speed 0x649800, position 0x64a9c8 in 0..1). Fades the name texts
// around the turn, and once past the half way mark refills the menu (rotated slots) one time.
void __cdecl SaveSlots_UpdateScroll(Menu* m, f32 dt)
{
    f32 ss = 1.0f;
    f32 speed = g_CardSpeed;
    if (!(speed == 0.0f)) {
        g_CardScroll = (f32)((double)speed * (double)dt / (double)0x1.458e22p+0f + (double)g_CardScroll);
        f32 pos = g_CardScroll;
        if (!(pos > 0.0f)) {
            g_CardSpeed = 0.0f;
            g_CardScroll = 0.0f;
        } else if (!(pos < 1.0f)) {
            g_CardSpeed = 0.0f;
            g_CardScroll = 0.0f;
        }
        pos = g_CardScroll;
        f32 half = (pos > 0.5f) ? 1.0f - pos : pos;
        ss = Math_SmoothStep(1.0f - half * 2.0f);
        for (s8 i = 0; i < 4; i++)
            Font_SetLayerAlpha(5, i, (s8)(s32)(ss * 254.0f));
        pos = g_CardScroll;
        speed = g_CardSpeed;
        if ((pos > 0.5f && speed > 0.0f) || (pos < 0.5f && speed < 0.0f)) {
            if (g_CardTextsSet == 0) {
                g_CardSel = (u8)SaveSlots_GetSlotIndex(m);
                Menu_ShowItems(m, 0xf, 0);
                g_CardTextsSet = 1;
            }
        }
    }
    g_CardTextFade = ss;
}
RE_HOOK(0x0044F911, SaveSlots_UpdateScroll);

// 0044fb8c: orbit the three cards on a ring (angle from `dt`, 120 degrees apart): position (s16 x, y),
// scale, and the backdrop layers' placement.
void __cdecl SaveSlots_Update(f32 dt)
{
    if (g_CardSpeed > 0.0f)
        {
            volatile f32 d = dt - 0x1.555556p-2f;   // the original stores the argument back as f32
            dt = d;
        }
    for (u32 i = 0; i < 3; i++) {
        SaveSlot* c = SLOT(i);
        FontLayer* l = Backdrop_GetLayer(c->picture);
        double r = (double)i * (double)0x1.0c157cp+1f;
        c->x = (s16)(s32)(crt_sin(((double)dt + (double)0.5f) * (double)2.0f * (double)3.1415927f + r) * 180.0 - 128.0);
        c->y = (s16)(s32)(crt_cos(((double)dt + (double)0.5f) * (double)2.0f * (double)3.1415927f + r) * 140.0 - 20.0);
        volatile double cs = crt_cos((double)2.0f * (double)dt * (double)3.1415927f + r) * (double)0.37f;
        volatile double cs2 = cs + 1.0;   // keep the (cos*k + 1) - k evaluation order
        c->scale = (f32)(cs2 - (double)0.37f);
        f32 sc = c->scale;
        l->x = (f32)((double)c->x + (1.0 - (double)sc * 640.0 / 640.0) * 0.5 * 256.0);
        l->y = (f32)((double)c->y + (1.0 - (double)sc) * 0.5 * 160.0);
        l->scaleX = (f32)((double)sc * 640.0 / 640.0);
        l->scaleY = sc;
    }
}
RE_HOOK(0x0044FB8C, SaveSlots_Update);

// 0044f0c8: fill the three cards from the saved profiles (bit i of Save_NoOp1() = slot i exists)
void __cdecl SaveSlots_Load(void)
{
    u8 mask = Save_NoOp1();
    g_CardSel = Save_NoOp2();
    *(s8*)&g_CardTurn = (s8)((3 - *(s8*)&g_CardSel) % 3);
    for (u32 i = 0; i < 3; i++) {
        char text[0x14];
        SaveSlot* c = SLOT(i);
        if (mask & (1u << i)) {
            ProfileProgress* p = Save_GetSlot((u8)i);
            c->SavedGame = p;
            FE_ASSERT(p != NULL, "Slot[i].SavedGame", "title.c", 0xa35);
            u8 level = c->SavedGame->missionsCompleted;
            if (level > LEVEL_CALAMARI)
                level = LEVEL_CALAMARI;
            crt_sprintf(text, "level%d", (s32)level);
            crt_strcpy(c->name, c->SavedGame->pilotName);
            if (crt_strlen(c->name) != 3)
                crt_strcpy(c->name, "---");
            c->rank = c->SavedGame->rank;
            u8 medals[0x14];
            Save_UnpackMedals(c->SavedGame, medals);
            Title_FormatMedals(medals);
        } else {
            c->SavedGame = NULL;
            c->rank = 0;
            crt_strcpy(c->name, "---");
            crt_sprintf(text, "empty");
            Title_FormatMedals(NULL);
        }
        Backdrop_CopyTileIds(c->picture, g_TitleSheetBackdrop, i * 0x14);
        SaveSlots_Select((u8)i, text);
        c->alpha = 1.0f;
        c->fade = 0.0f;
    }
    SaveSlots_Update((f32)((double)*(s8*)&g_CardTurn / (double)3.0f));
}
RE_HOOK(0x0044F0C8, SaveSlots_Load);

RE_FUNC(0x0059471A, u8, __fastcall, sndSeqCheck, (u32 seqId));
RE_FUNC(0x0043EA9E, u8, __cdecl, SpeechQueue_Update, (SpeechQueue* q, f32 dt));
void __cdecl Scroller_RequestStop(SpeechQueue* q);
void __cdecl Medal_LoadRequirements(void);
void __cdecl Medal_LoadModel(void);
void __cdecl Medal_Update(HalView* view, f32 t, f32 ang, f32 c);

// 00457046: end-of-mission tally (frontend state 3). `mode` (0..3) picks the music and text. Phases in
// [state]: 0 text fades in once the intro spin is done, 1 wait for a key (or the second song, once started),
// 2 fade text out, 3 wait >= 1.5 s (mode 0 only) or a key, then stop the crawl/music, 4 unused, 5 grow the
// shadow and finish. The intro spin ramps 0..1 (the original's spin direction local is always 1.0).
// The text fades with the alpha of g_TitleFadeLayer.
void __cdecl Tally_Run(u8 player, u32* stats, u8 level, u8 mode)
{
    u8 done = 0;
    s32 songs[NUM_TALLY_MODES] = {0x35, 0x36, 0x36, 0x37};
    f32 spinT = 0.0f;
    Title_InitGoldMedals();
    Tally_StartMusic();
    Medal_LoadModel();
    char name[16];
    sprintf(name, "back%d", crt_rand() % 7 + 1);
    Backdrop* bg = Backdrop_Load(name, 2, 0x40, 0x20, NULL, g_GameThreadId);
    g_TitleBackdrop = bg;
    LayerPool_Add(g_FrontendPool2, Backdrop_GetLayer(bg), 0xa);
    LayerPool_SetVisible(g_FrontendPool2, Backdrop_GetLayer(bg), 1);
    Backdrop_SetPosition(bg, (s16)0xfec0, (s16)0xff10);
    Tally_ShowResult(mode);
    Medal_LoadRequirements();
    u8 spin = Tally_BuildText(stats, level, mode);
    Medal_SetSpin(Medal, spin);
    f32 spinDir = 1.0f;
    Medal_SetShadow(spin == 0);
    Tally_SetFontAlpha(0.0f);
    if ((u8)mode >= NUM_TALLY_MODES)
        gsys_AssertFail("mode < NUM_TALLY_MODES", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\title.c", 0x1526);
    g_TitleSongSeq = sndSeqPlay(0x1d, (u16)songs[(u8)mode], Audio_GetSongData(songs[(u8)mode]), NULL);
    f32 fadeOut = 0.0f;
    g_FrontendTimer = 0.0f;
    u8 flagA = 0;
    f32 grow = 0.0f;
    f32 reqDelay = 1.0f;
    f32 fadeIn = 0.0f;
    f32 holdT = 0.0f;
    u8 song2 = 0;
    u32 phase = 0;
    for (;;) {
        f32 dt = Frontend_GetFrameDelta();
        gsys_PollInput();
        Input_PollMenu();
        g_FrontendTimer = dt * 30.0f + g_FrontendTimer;
        crt_rand();
        hal_IsRenderReady();
        hal_BeginFrame();
        g_TitleView.root = NULL;
        switch (phase) {
        case 0:
            if (spinT == 1.0f) {
                fadeIn = fadeIn + dt;
                if (!(fadeIn <= 1.0f))
                    fadeIn = 1.0f;
                g_TitleFadeLayer->rgba[3] = (u8)(s32)(fadeIn * 255.0f);
                if (fadeIn == 1.0f)
                    phase = 1;
            }
            break;
        case 1:
            if ((Input_GetMenuKeys(player) & MENUKEYS_SKIP) != 0 || song2 != 0)
                phase = 2;
            break;
        case 2:
            fadeOut = fadeOut + dt;
            if (!(fadeOut <= 1.0f))
                fadeOut = 1.0f;
            Tally_SetFontAlpha(fadeOut);
            g_TitleFadeLayer->rgba[3] = (u8)(s32)((1.0f - fadeOut) * 255.0f);
            if (fadeOut == 1.0f) {
                LayerPool_SetVisible(g_FrontendPool, g_TitleFadeLayer, 0);
                phase = 3;
            }
            break;
        case 3:
            holdT = holdT + dt;
            if (flagA == 0 && !(holdT <= 1.5f) && mode == 0)
                flagA = 1;
            if ((Input_GetMenuKeys(player) & MENUKEYS_SKIP) != 0) {
                if (g_TitleSpeechQueue != NULL)
                    Scroller_RequestStop(g_TitleSpeechQueue);
                sndFXStart(0x44, 0x6e, 0x40);
                sndSeqVolume(0, 0x6d6, g_TitleSongSeq, 1);
                hal_IsRenderReady();
                phase = 5;
            }
            Tally_SetFontAlpha(fadeOut);
            break;
        case 5: {
            grow = dt / 2.0f + grow;
            if (!(grow <= 1.0f)) {
                grow = 1.0f;
                done = 1;
            }
            FontLayer* l = g_MedalShadow2Layer;
            l->scaleX = Math_SmoothStep(grow) * 5.0f;
            l = g_MedalShadow2Layer;
            l->scaleY = Math_SmoothStep(grow) * 5.0f;
            l = g_MedalShadow2Layer;
            l->x = -128.0f * l->scaleX;
            l = g_MedalShadow2Layer;
            l->y = -128.0f * l->scaleY;
            LayerPool_SetVisible(g_FrontendPool, g_MedalShadow2Layer, 1);
            break;
        }
        default:
            break;
        }
        if (!sndSeqCheck(g_TitleSongSeq)) {
            reqDelay = reqDelay - dt;
            if (reqDelay < 0.0f) {
                g_TitleSongSeq = sndSeqPlay(0xc, 0x1c, Audio_GetSongData(0x1c), NULL);
                song2 = 1;
            }
        }
        if (g_TitleSpeechQueue != NULL) {
            if (SpeechQueue_Update(g_TitleSpeechQueue, dt) == 1) {
                sndSeqVolume(0x78, 500, g_TitleSongSeq, 0);
                g_TitleSpeechQueue = NULL;
            }
        }
        if (spinDir > 0.0f) {
            spinT = dt / 2.0f + spinT;
            if (!(spinT <= 1.0f))
                spinT = 1.0f;
        } else {
            spinT = spinT - dt;
            if (spinT < 0.0f)
                spinT = 0.0f;
        }
        if (spin != 0) {
            f32 t = Math_SmoothStep(spinT);
            Medal_Update(&g_TitleView, t, g_FrontendTimer, 0.0f);
            Medal_UpdateFade(t, 0);
        } else {
            f32 t = Math_SmoothStep(spinT);
            Tally_UpdateFlash(&g_TitleView, t, g_FrontendTimer);
            Medal_UpdateFade(t, 1);
        }
        HalNode* nodes = g_TitleView.root;
        g_TitleView.root = NULL;
        g_TitleView.backBitmaps = LayerPool_BuildDrawList(g_FrontendPool2);
        g_TitleView.bitmaps = NULL;
        hal_RenderView(&g_TitleView);
        hal_FinishView();
        g_TitleView.bitmaps = LayerPool_BuildDrawList(g_FrontendPool);
        g_TitleView.backBitmaps = NULL;
        g_TitleView.root = nodes;
        hal_RenderView(&g_TitleView);
        hal_TerminateFrameDL();
        hal_EndFrame();
        if (done == 1)
            break;
        Debug_ScreenshotKey();
    }
    hal_BackendEndScene();
    Title_Shutdown(1);
    sndSilence();
    while (!sndIsIdle())
        ;
}
RE_HOOK(0x00457046, Tally_Run);

// 00452db8: refresh the text of the option rows (state 5) of menu `m` for player `player`. Rows with
// `global == 1` test word 1 of the flag words, but only through the low byte of the masked value
// (the original keeps it in a byte), and bit 4 is forced on while the byte at 0x649c64 is set.
void __cdecl Menu_SetItemStates(Menu* m, u32 player)
{
    for (u32 i = 0; i < 8; i++) {
        if (m->kind[i] != 5)
            continue;
        u32 row = m->value[i];
        const MenuOptionDef* d = &g_MenuOptionDefs[row];
        u32 id;
        if (d->global == 1) {
            u8 on = (u8)(g_PlayerCtrlFlags[1] & (1u << (d->bit & 31)));
            if (d->bit == 4 && g_SpeechMuted != 0)
                on = 1;
            id = on ? d->textOn : d->textOff;
        } else {
            u32 hit = g_PlayerCtrlFlags[player & 0xff] & (1u << (d->bit & 31));
            id = hit ? d->textOn : d->textOff;
        }
        m->items[i] = TextRes_GetString((s32)id);
        s32 y = (s32)(i * 0x24) - (s32)(m->count * 0x24) / 2 + m->yBase;
        Font_SetText(5, (char*)m->items[i], (u16)i, -0x140, (s16)y);
    }
}
RE_HOOK(0x00452DB8, Menu_SetItemStates);

// Shared body of Frontend_ProjectPoint (0045af08) and Cutscene_ProjectPoint (00431cbb): compile-time
// identical but for the two scratch tables. Walks the polygons of `a`
// (its first mesh). For every triangle (or quad if flag 8) it
// builds, per corner, the unit vertex normal (cached per 6-bit slot in `cache`/`norms`) and projects
// the direction from point `p` to the corner onto the tangent plane, writing the pair
// (1 - x) * scale * 4096, (1 - z) * scale * 4096 as two s16 texture coordinates.
void Model_ProjectLighting(HalObject* a, HalMatrix* m, f32* p, f32 scale, u16* cache, HalVec3* norms)
{
    for (s32 i = 0; i < 0x40; i++)
        cache[i] = 0xffff;
    const HalMesh* mesh = a->prims;
    u32* dl = mesh->polys;
    s32 count = (s32)mesh->numPolys;
    for (; count > 0; count--) {
        u16* vidx = (u16*)((u8*)dl + ((dl[1] & 0xfc0) >> 4));
        u16* nidx = (u16*)((u8*)dl + ((dl[1] & 0xfc0000) >> 16));
        s16* uv = (s16*)(dl + (dl[1] & 0x3f));
        if (dl[0] & 4) {
            for (s32 k = ((dl[0] & 8) != 0) + 2; k >= 0; k--) {
                u32 v = *vidx++;
                HalVec3* out = &norms[v & 0x3f];
                if (cache[v & 0x3f] != v) {
                    cache[v & 0x3f] = (u16)v;
                    s16* vp = (s16*)((u8*)a->normals + v * 8);
                    HalVec3 in = {(f32)vp[0], (f32)vp[1], (f32)vp[2]};
                    hal_MtxRotateVector(m, &in, out);
                    hal_VecNormalize(out);
                }
                s16* np = (s16*)((u8*)a->verts + (u32)*nidx++ * 8);
                HalVec3 in = {(f32)np[0] / 256.0f, (f32)np[1] / 256.0f, (f32)np[2] / 256.0f};
                HalVec3 t;
                hal_MtxTransformPoint(m, &in, &t);
                t.x = t.x - p[0];
                t.y = t.y - p[1];
                t.z = t.z - p[2];
                hal_VecNormalize(&t);
                f32 d = (out->x * t.x + out->y * t.y + out->z * t.z) * 2.0f;
                t.x = t.x - d * out->x;
                t.y = t.y - d * out->y;
                t.z = t.z - d * out->z;
                uv[0] = (s16)(s32)((1.0f - t.x) * scale * 4096.0f);
                uv[1] = (s16)(s32)((1.0f - t.z) * scale * 4096.0f);
                uv += 2;
            }
        }
        dl = (u32*)((u8*)dl + ((dl[1] & 0x3f000000) >> 0x16));
    }
}

void __cdecl Frontend_ProjectPoint(HalObject* a, HalMatrix* m, f32* p, f32 scale)
{
    Model_ProjectLighting(a, m, p, scale, g_TitleProjCache, g_TitleProjNorms);
}
RE_HOOK(0x0045AF08, Frontend_ProjectPoint);

// 00457cfe: place the three medal layers ("layer_2".."layer_0" nodes of the medal model) for a medal
// fade-in. `view` gets g_MedalLights; `t` is the fade
// (nothing happens at <= 0.05; all angle math is double: the CRT runs the x87 at 53 bit precision, so
// fdiv f32 of an f32 value is a double division), `ang` a running angle in degrees (drives the light direction, the
// wobble and the three lighting projections), `c` the spin progress. Nodes are pushed on the list
// head with a shared matrix copied to their `local`.
void __cdecl Medal_Update(HalView* view, f32 t, f32 ang, f32 c)
{
    if (!(t > 0.05f))
        return;
    void* model = Medal;
    g_MedalLights[0].worldDir.z = 0.5f;
    g_MedalLights[1].worldDir.x = (f32)crt_sin((double)ang / (double)45.0f);
    g_MedalLights[1].worldDir.y = (f32)crt_cos((double)ang / (double)45.0f);
    g_MedalLights[1].worldDir.z = 0.5f;
    hal_VecNormalize(&g_MedalLights[0].worldDir);
    hal_VecNormalize(&g_MedalLights[1].worldDir);
    view->lights = g_MedalLights;
    Model_SetDrawFlags(model, NULL, 0x20, 0x100000);

    f32 eye[3];
    eye[0] = (f32)(crt_cos((double)ang * (double)1.1f * (double)3.1415927f / (double)180.0f) * 0.9);
    eye[1] = (f32)(crt_sin((double)ang * (double)1.3f * (double)3.1415927f / (double)180.0f) * 0.8);
    eye[2] = (f32)(crt_sin((double)ang * (double)3.1415927f / (double)180.0f) * 0.5 + 6.0);
    HalMatrix* mm = &((ModelInst*)model)->nodes[0].local;
    Frontend_ProjectPoint(g_MedalLayerObj[0], mm, eye, 0.5f);
    Frontend_ProjectPoint(g_MedalLayerObj[1], mm, eye, 2.5f);
    Frontend_ProjectPoint(g_MedalLayerObj[2], mm, eye, 1.0f);

    HalMatrix mtx;
    hal_MtxSetScale(&mtx, t * 1.54f, t * 1.54f, t * 1.54f);
    f32 s = Math_SmoothStep(c);
    if (!(s <= 0.5f))
        s = 1.0f - s;
    s = 1.0f - s / 1.4f;
    hal_MtxPreScale(&mtx, s, s, s);
    hal_MtxRotateX(&mtx, (f32)(crt_sin((double)ang / (double)29.0f) * 2.5 + 180.0));
    hal_MtxRotateY(&mtx, (f32)(crt_sin((double)ang / (double)37.0f) * 2.5));
    hal_MtxRotateZ(&mtx, Math_SmoothStep(t) * 360.0f + 180.0f);
    hal_MtxRotateZ(&mtx, Math_SmoothStep(c) * 360.0f);
    hal_MtxAddTranslation(&mtx, 0.0f, 0.0f, 15.0f);
    for (u8 i = 0; i < 3; i++) {
        char name[12];
        sprintf(name, "layer_%d", 2 - i);
        HalNode* tn = (HalNode*)Model_FindNode(model, name, NULL);
        FE_ASSERT(tn != NULL, "tn", "title.c", 0x1648);
        memcpy(&tn->local, &mtx, 0x30);
        tn->next = view->root;
        if (tn->next != NULL)
            tn->next->prev = tn;
        tn->prev = NULL;
        view->root = tn;
    }
}
RE_HOOK(0x00457CFE, Medal_Update);


// 00454d04: place letter `a` of the title text `t` on a ring of 29 slots (radius 2.0, starting
// 0.1083 rad before slot 0). Writes the letter quad's 4 vertices (x +-halfwidth along the tangent,
// y row 0/1 half units, z) and the outward-pointing unit normal, then sets flag 0x40 of the first object.
void __cdecl TitleText_Place(TitleText* t, u8 a, f32 b)
{
    f32 ang = ((f32)a * 6.2831855f) / 29.0f - 0.108330786f;
    f32 w = (f32)(s16)Font_GetCharWidth(5, ((const char*)g_WheelLetters)[a]);
    f32 px = (f32)(crt_cos(ang) * 2.0);
    f32 pz = (f32)(crt_sin(ang) * 2.0);
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    HalVec3 radial = {px, 0.0f, pz};
    HalVec3 tangent;
    hal_VecNormalize(&radial);
    hal_VecCross(&tangent, &radial, &up);
    tangent.x = (w / 80.0f) * tangent.x;
    tangent.y = (w / 80.0f) * tangent.y;
    tangent.z = (w / 80.0f) * tangent.z;
    s32 v = (s32)a << 2;
    for (s32 row = 0; row < 2; row++) {
        for (s32 col = 0; col < 2; col++) {
            HalVec3* out = &t->verts[v];
            out->x = (col == 0 ? -1.0f : 1.0f) * tangent.x * b + px;
            out->y = ((f32)row + -0.5f) * 0.5f * b;
            out->z = (col == 0 ? -1.0f : 1.0f) * tangent.z * b + pz;
            v++;
        }
    }
    HalVec3* n = &t->normals[a];
    n->x = -px;
    n->y = 0.0f;
    n->z = -pz;
    hal_VecNormalize(n);
    t->obj[0].flags |= 0x40;
}
RE_HOOK(0x00454D04, TitleText_Place);


// Push model node "<fmt><n>" (found in `model`) on the node list of `view` with a copy of `mtx`
// (title.c inlines this at every site; assert lines differ).
static void TitleNode_Push(HalView* view, void* model, int n, const HalMatrix* mtx, int line)
{
    char name[16];
    sprintf(name, "layer_%d", n);
    HalNode* tn = (HalNode*)Model_FindNode(model, name, NULL);
    FE_ASSERT(tn != NULL, "tn", "title.c", line);
    memcpy(&tn->local, mtx, 0x30);
    tn->next = view->root;
    if (tn->next != NULL)
        tn->next->prev = tn;
    tn->prev = NULL;
    view->root = tn;
}

// 00455693: draw the title letters model: renders the previous list, then (for t > 0.05) wobbles
// the wheel (angle g = float at 0x64a978) and queues "layer_1","layer_0", renders again, and queues
// "layer_3","layer_2" for the next frame
void __cdecl TitleText_Draw(HalView* view, f32 t)
{
    hal_RenderView(view);
    hal_FinishView();
    view->root = NULL;
    if (!(t > 0.05f))
        return;
    f32 g = g_FrontendTimer;
    void* model = g_HelmetInst;
    HalMatrix mtx;
    hal_MtxSetScale(&mtx, t * 0.12f, t * 0.11f, t * 0.12f);
    hal_MtxRotateX(&mtx, (f32)(crt_sin(g / 45.0f) * 2.0 + 2.5));
    hal_MtxRotateY(&mtx, (f32)(crt_sin(g / 35.0f) * 4.5));
    hal_MtxAddTranslation(&mtx, 0.0f, 0.1f, 2.4142101f);
    for (u8 i = 0; i < 2; i++)
        TitleNode_Push(view, model, 1 - i, &mtx, 0xc4c);
    hal_RenderView(view);
    hal_FinishView();
    view->root = NULL;
    for (u8 i = 0; i < 2; i++)
        TitleNode_Push(view, model, 3 - i, &mtx, 0xc58);
}
RE_HOOK(0x00455693, TitleText_Draw);

u32 __cdecl Input_GetMenuKeys(u32 player);
void __cdecl Input_ClearMenuBits(u32 player, u32 bits);
void __cdecl Save_ClearSlot(u8 slot_id);
void __cdecl SaveSlots_SetColours(f32 a, u8 b, u8 c, u8 d, u8 e);
void __cdecl Menu_SetPending(Menu* m, const char* text);
void __cdecl Menu_Update(Menu* m, f32 a, f32 b, s8 c, s8 d);
void __cdecl Menu_SetupConfirm(Menu* m, u8 a, s8 b);

#define g_TitleConfirmCount RE_GLOBAL(0x0064A964, u8)   // 0 = first "erase" prompt, 1 = second
#define g_TitleConfirmState RE_GLOBAL(0x0064A970, u8)   // 0 fade menu out, 1 fade in, 2 wait for answer
#define g_TitleConfirmFade  RE_GLOBAL(0x00649838, f32)

// 00455a08: the title's save-slot confirm dialog. `reset` (1) clears the state. Otherwise drives the
// three states: 0 fades the slot cards out (and opens the confirm menu `m`, text 0xbe on the second
// ask), 1 fades back, 2 waits for accept/cancel: accept on item 3 asks again, then erases the slot
// selected at 0x64a9cc; accept elsewhere or the confirm click return 9. Returns `b` unless
// answered (0xffff on no key at all is the "no answer yet" marker).
u16 __cdecl Title_StepConfirm(s8 reset, u16 b, f32 dt, Menu* m, f32 alpha, u8 player)
{
    if ((u8)reset == 1) {
        g_TitleConfirmCount = 0;
        g_TitleConfirmState = g_TitleConfirmCount;
        g_TitleConfirmFade = 0.0f;
        return 0;
    }
    switch (g_TitleConfirmState) {
    case 0:
    case 1: {
        if (g_TitleConfirmState == 0) {
            g_TitleConfirmFade = dt * 2.0f + g_TitleConfirmFade;
            if (!(g_TitleConfirmFade <= 1.0f))
                g_TitleConfirmFade = 1.0f;
            SaveSlots_SetColours(1.0f - g_TitleConfirmFade, g_TitleConfirmCount == 0, 1, 0, 0);
        } else {
            g_TitleConfirmFade = g_TitleConfirmFade - dt * 2.0f;
            if (g_TitleConfirmFade < 0.0f) {
                g_TitleConfirmFade = 0.0f;
                g_TitleConfirmState = 2;
            }
            SaveSlots_SetColours(1.0f - g_TitleConfirmFade, 0, 1, 0, 0);
        }
        FontLayer* l = Font_GetLayer(5, m->selected);
        Font_SetLayerAlpha(5, 8, (s8)(s32)(85.0f * alpha * ((f32)l->rgba[3] / 255.0f)));
        if (g_TitleConfirmState == 0 && g_TitleConfirmFade == 1.0f) {
            Menu_SetupConfirm(m, 0xd, 0);
            if (g_TitleConfirmCount) {
                m->items[2] = TextRes_GetString(0xbe);
                m->scale[2] = 1.2f;
                Menu_ShowItems(m, 4, 0);
            }
            Menu_Update(m, dt, alpha, 0, 0);
            g_TitleConfirmState = 1;
        }
        break;
    }
    case 2:
        if (Input_GetMenuKeys(player) & MENUKEYS_SELECT) {
            if (m->selected == 3) {
                if (g_TitleConfirmCount == 0) {
                    sndFXStart(0x6a, 0x64, 0x40);
                    g_TitleConfirmCount++;
                    g_TitleConfirmState = 0;
                    break;
                }
                sndFXStart(0x18, 0x5f, 0x40);
                Save_ClearSlot(g_CardSel);
                SaveSlot* slot = &Slot[*(s8*)&g_CardSel];
                slot->SavedGame = NULL;
                slot->rank = 0;
                crt_strcpy(slot->name, "---");
                *(u32*)&g_EraseFade = 0;
                g_EraseStage = 0;
                g_PilotErased = 1;
            } else {
                sndFXStart(0x19, 0x64, 0x40);
            }
            g_SlotFade = 1.0f;
            g_SlotMenuSet = 0;
            g_SlotFromErase = 1;
            Menu_SetPending(m, TextRes_GetString(0xa8));
            b = 9;
        } else {
            Input_ClearMenuBits(player, 0xd000);
            b = 0xffff;
        }
        break;
    }
    return b;
}
RE_HOOK(0x00455A08, Title_StepConfirm);

RE_FUNC(0x0059E3D0, double, __cdecl, crt_fmod, (double x, double y));
RE_FUNC(0x0059E160, double, __cdecl, crt_fabs, (double x));
u32 __cdecl Input_ReadPlayer(u8 player);
void __cdecl TitleText_Fade(TitleText* t, f32 a);

// 00454f92: per-frame update of the title letter wheel `u` (29 letters on a ring, 360/29 degrees
// apart). Player `a` input (when `d`) spins it: keys 0x400100 add 7.5 deg/s^2 up to 150, keys 0x800200
// subtract; with no input friction slows it and it snaps to the nearest letter slot (+10 deg
// offset) once slow. Then the wheel is posed (list of `view`: the back row's node, optionally the TitleText_Draw
// overlay when screen `e` is 0xd or 0xe, then the front row's) while fade `b` > 0.05. Returns the letter
// facing the camera and re-places it (scale pulse when `f`) with TitleText_Place; `c` = dt.
u8 __cdecl TitleText_Update(HalView* view, TitleText* u, u32 a, f32 b, f32 c, s8 d, s16 e, s8 f)
{
    f32* vel = &u->speed;
    f32* pos = &u->angle;
    f32* timer = &u->time;
    if (d && (Input_ReadPlayer((u8)a) & 0x400100)) {
        *vel = *vel + 7.5f;
        if (150.0f < *vel)
            *vel = 150.0f;
    } else if (d && (Input_ReadPlayer((u8)a) & 0x800200)) {
        *vel = *vel - 7.5f;
        if (*vel < -150.0f)
            *vel = -150.0f;
    } else if (*vel != 0.0f) {
        if (*vel < 0.0f) {
            *vel = (f32)(crt_fabs((double)*vel) * 5.0 / 25.0 + (double)*vel);
            if (!(*vel <= -20.0f))
                *vel = -20.0f;
        } else if (*vel > 0.0f) {
            *vel = (f32)((double)*vel - crt_fabs((double)*vel) * 5.0 / 25.0);
            if (*vel < 20.0f)
                *vel = 20.0f;
        }
        f32 snap = (f32)(((double)*pos - crt_fmod((double)*pos, 12.413793563842773)) + 10.0);
        if (crt_fabs((double)*vel) < 25.0) {
            f32 diff = (*pos < snap) ? snap - *pos : *pos - snap;
            if (diff < 0.5f) {
                *pos = snap;
                *vel = 0.0f;
            }
        }
    }
    *pos = c * *vel + *pos;
    if (*pos < 0.0f)
        *pos = *pos + 360.0f;
    if (!(*pos < 360.0f))
        *pos = *pos - 360.0f;

    if (b > 0.05f) {
        f32 w = (g_FrontendTimer / 30.0f) * 3.2f;
        HalMatrix* m = &u->node[0].local;
        hal_MtxSetScale(m, 0.34f, 0.34f, 0.34f);
        hal_MtxRotateY(m, (1.0f - b) * 69.69f + *pos);
        hal_MtxRotateX(m, u->tilt);
        hal_MtxAddTranslation(m, 0.0f, u->y, 2.4142101f - (1.0f - b) * 0.8172f);
        u->node[1].local = u->node[0].local;
        u->obj[0].flags &= 0xffffff9f;
        u->obj[1].flags &= 0xffffff9f;
        view->lights = g_LetterLight;
        g_LetterLight[0].worldPos.x = 0.0f;
        g_LetterLight[0].worldPos.y = u->y;
        g_LetterLight[0].worldPos.z = 0.41421008f;
        g_LetterLight[0].color[0] = (f32)(crt_sin((double)w) * 0.35 + 1.1);
        g_LetterLight[0].color[1] = (f32)(crt_sin((double)w) * 0.3 + 1.1);
        g_LetterLight[0].color[2] = (f32)(crt_sin((double)w) * 0.25 + 1.1);
        g_LetterLight[0].range = (f32)(crt_sin((double)((g_FrontendTimer / 30.0f) * 7.2f)) * 7.5 + 20.0);
        u->obj[0].flags |= 0x20;
        TitleText_Fade(u, b);
        HalNode* back = &u->node[1];
        back->next = view->root;
        if (back->next != NULL)
            back->next->prev = back;
        back->prev = NULL;
        view->root = back;
        if ((u16)e == 0xd || (u16)e == 0xe)
            TitleText_Draw(view, b);
        HalNode* front = &u->node[0];
        front->next = view->root;
        if (front->next != NULL)
            front->next->prev = front;
        front->prev = NULL;
        view->root = front;
    } else {
        u->current = 0xff;
        *timer = 0.0f;
    }

    u8 j = (u8)(s32)(crt_fmod((double)(*pos + 270.0f + 0.040277779f), 360.0) / 360.0 * 29.0 + 0.75);
    if (j >= TITLE_NUM_LETTERS)
        j -= TITLE_NUM_LETTERS;
    FE_ASSERT(j < TITLE_NUM_LETTERS, "j < TITLE_NUM_LETTERS", "title.c", 0x129e);
    if (j != u->current) {
        if (u->current != 0xff) {
            TitleText_Place(u, u->current, 1.0f);
            sndFXStart(0x7a, 0x6e, 0x40);
        }
        u->current = j;
        *timer = 0.0f;
    }
    f32 scale = f ? (f32)((crt_sin((double)(*timer * 6.2f)) * 0.2 + 0.1) * b + 1.0) : 1.0f;
    TitleText_Place(u, j, scale);
    *timer = *timer + c;
    return j;
}
RE_HOOK(0x00454F92, TitleText_Update);

// 00452895: the menu's message line (message, cross-fade timer messageTime, 1 -> 0): a new
// text first appears on layers 0xb/0xc (the fade-in pair; 0xc is the 5px lower shadow) while layers
// 9/0xa (the old line) fade out; once the timer runs out the text moves to 9/0xa at full alpha and
// the pending pointer is cleared
void __cdecl Menu_UpdatePending(Menu* m, f32 dt)
{
    f32* timer = &m->messageTime;
    const char** text = &m->message;
    if (*text != NULL && *timer == 0.0f) {
        FontLayer* l = Font_GetLayer(5, 9);
        Font_SetText(5, (char*)*text, 0xb, -0x140, (s16)(s32)l->y);
        Font_SetText(5, (char*)*text, 0xc, -0x13b, (s16)(s32)(l->y + 5.0f));
        Font_CentreLayer(5, 0xb, 1.0f);
        Font_SetLayerColour(5, 0xb, g_TitleGold);
        *timer = 1.0f;
    }
    if (*timer > 0.0f) {
        *timer = *timer - dt;
        if (*timer < 0.0f)
            *timer = 0.0f;
        Font_SetLayerAlpha(5, 9, (s8)(s32)(*timer * 254.0f));
        Font_SetLayerAlpha(5, 0xa, (s8)(s32)(*timer * 85.0f));
        Font_SetLayerAlpha(5, 0xb, (s8)(s32)((1.0f - *timer) * 254.0f));
        Font_SetLayerAlpha(5, 0xc, (s8)(s32)((1.0f - *timer) * 85.0f));
        if (*timer == 0.0f) {
            FontLayer* l = Font_GetLayer(5, 9);
            Font_SetText(5, (char*)*text, 9, -0x140, (s16)(s32)l->y);
            Font_SetText(5, (char*)*text, 0xa, -0x13b, (s16)(s32)(l->y + 5.0f));
            Font_SetLayerAlpha(5, 9, (s8)0xfe);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 0xb, 0);
            Font_SetLayerAlpha(5, 0xc, 0);
            *text = NULL;
        }
    }
}
RE_HOOK(0x00452895, Menu_UpdatePending);


static s16 ClampColour(s32 v)
{
    s16 s = (s16)v;
    return s < 0 ? 0 : (s > 0xff ? 0xff : s);
}

// 004521d2: per-frame update of a menu (font 5, one layer per item, up to 8 items): colours, slide-in
// from alternating sides, drop shadow layers 8 (selection) and 10 (title line), alpha. `a` = dt,
// `b` = 0..1 fade (1 = fully shown), `c` = 1: also set per-item colours/alpha, `d` = 1: also slide
// the item layers in (alternating left/right 250, 300, ... pixels away, scaled by 1 - SmoothStep(b)).
// m->phase is for the pulsing selection colour, m->shadow the selection's shadow offset (ramps to 5).
void __cdecl Menu_Update(Menu* m, f32 a, f32 b, s8 c, s8 d)
{
    f32* phase = &m->phase;
    *phase = a * 2.0f + *phase;
    double bd = (double)b;
    s16 r = (s16)(s32)(crt_sin((double)(*phase * 3.1415927f + 3.1415927f)) * bd * 20.0 + (double)g_TitleGold[0] - 20.0);
    s16 g = (s16)(s32)(crt_sin((double)(*phase * 3.1415927f + 3.1415927f)) * bd * 55.0 + (double)g_TitleGold[1] - 55.0);
    s16 bl = (s16)(s32)(crt_sin((double)(*phase * 3.1415927f + 3.1415927f)) * bd * 10.0 + (double)g_TitleGold[2]);
    u8 pulse[4] = {(u8)ClampColour(r), (u8)ClampColour(g), (u8)ClampColour(bl), 0};
    u8 flip = 0;
    f32 slide = 250.0f;
    s16 alpha = (s16)(s32)(Math_SmoothStep(b) * 254.0f);

    if ((u8)d == 1) {
        FontLayer* l = Font_GetLayer(5, 9);
        l->x = Math_SmoothStep(1.0f - b) * (flip ? -1.0f : 1.0f) * slide + m->titleX;
        slide += 50.0f;
        flip = !flip;
        if (m->screen == 8) {
            f32 v = (1.0f - Math_SmoothStep(g_BiographyTurning ? 1.0f : b) / 1.75f) * 255.0f;
            FontLayer* bl2 = Backdrop_GetLayer(g_TitleBackdrop);
            bl2->flags |= HALBMP_OWN_COLOUR;
            bl2->rgba[0] = (u8)(s32)v;
            bl2->rgba[1] = (u8)(s32)v;
            bl2->rgba[2] = (u8)(s32)v;
            bl2->rgba[3] = 0xff;
        }
    }
    for (u16 i = 0; i < m->count; i++) {
        if (!(m->mask & (1u << i)))
            continue;
        const u8* col = g_TitleDarkGold;
        if (i == m->selected)
            col = pulse;
        if (m->kind[i] == 0)
            col = g_TitleGold;
        if (m->screen == 1 && m->selected == 0 && i == 1)
            col = pulse;
        Font_SetLayerColour(5, i, (u8*)col);
        if ((u8)c == 1) {
            Font_SetLayerAlpha(5, i, (s8)alpha);
            if ((u8)d == 1) {
                FontLayer* l = Font_GetLayer(5, i);
                l->x = Math_SmoothStep(1.0f - b) * (flip ? -1.0f : 1.0f) * slide + m->itemX[i];
                flip = !flip;
                slide += 50.0f;
            }
        }
    }
    f32* shadow = &m->shadow;
    if (*shadow < 5.0f || b < 1.0f) {
        *shadow = a * 14.0f + *shadow;
        if (!(*shadow < 5.0f))
            *shadow = 5.0f;
        FontLayer* l10 = Font_GetLayer(5, 0xa);
        FontLayer* l9 = Font_GetLayer(5, 9);
        hal_MemCopy(l10, l9, sizeof(FontLayer));
        l10->x = 5.0f * b + l9->x;
        l10->y = b * 5.0f + l9->y;
        *(u32*)&l10->rgba = *(u32*)g_TitleBlack;
        FontLayer* l8 = Font_GetLayer(5, 8);
        FontLayer* sel = Font_GetLayer(5, m->selected);
        hal_MemCopy(l8, sel, sizeof(FontLayer));
        l8->x = sel->x + *shadow;
        l8->y = *shadow + sel->y;
        *(u32*)&l8->rgba = *(u32*)g_TitleBlack;
    }
    FontLayer* sel = Font_GetLayer(5, m->selected);
    Font_SetLayerAlpha(5, 8, (s8)(s32)(85.0f * b * ((f32)sel->rgba[3] / 255.0f)));
    Font_SetLayerAlpha(5, 0xa, (s8)(s32)(85.0f * b));
    Font_SetLayerAlpha(5, 9, (s8)alpha);
}
RE_HOOK(0x004521D2, Menu_Update);

RE_FUNC(0x00471CFC, ModelNamedObj*, __cdecl, Model_FindNamed2C, (void* inst, const char* name));
RE_FUNC(0x00471DCC, void, __cdecl, Model_RemapMaterial, (void* obj, u16 from, s32 to));

#if defined(RE_V10) || defined(RE_N64)
// 1.0 only (00450154 and 0044ff52 there): models of the N64 title screen. 1.2 still has the code that draws them.
// The N64 loads the same three (0x800C4B90).
static void TitleText_LoadModel(void)
{
    Model_LoadPackage("frontend/helmet/helmet", NULL, 0, 0);
    g_HelmetInst = Model_CreateInst("helmet");
    FE_ASSERT((g_HelmetInst != NULL), "Helmet", "title.c", 0xc26);
    Model_SetDrawFlags(g_HelmetInst, NULL, 0x60000, 0);
    ModelNode* tn = (ModelNode*)Model_FindNode(g_HelmetInst, "layer_0", NULL);
    FE_ASSERT(tn != NULL, "tn", "title.c", 0xc2b);
    tn->objects->source->flags |= 0x800000;
}

void __cdecl RebelLogo_Load(s8 a, s8 b);   // below
static void Title_LoadModels(void)
{
    Model_LoadPackage("frontend/controller/controller", NULL, 0, 0);
    g_ControllerInst = Model_CreateInst("controller");
    FE_ASSERT((g_ControllerInst != NULL), "Controller", "title.c", 0xbf7);
    Model_SetDrawFlags(g_ControllerInst, NULL, 0x1060000, 0);
    TitleText_LoadModel();
    RebelLogo_Load(1, 0);
}
#endif

// 00457b6f: load the rebel logo model(s) (3 when `a`, else 1; flags 0x460008, +0x200000 when a); with `b`
// find the "wnd_a" node and set it up as the logo's face (flag 8 off, 0x1000000 on, material remap)
void __cdecl RebelLogo_Load(s8 a, s8 b)
{
    Model_LoadPackage("gnrc_stuff/r_logo_ref", NULL, 0, 0);
    for (u8 i = 0; i < ((u8)a ? 3 : 1); i++) {
        RebelLogo[i] = Model_CreateInst("r_logo_ref");
        FE_ASSERT(RebelLogo[i] != NULL, "RebelLogo[i]", "title.c", 0xc0c);
        Model_SetDrawFlags(RebelLogo[i], NULL, 0x460008, 0);
        if ((u8)a)
            Model_SetDrawFlags(RebelLogo[i], NULL, 0x200000, 0);
    }
    if ((u8)b) {
        RebelRefFaceNode = Model_FindNamed2C(RebelLogo[0], "wnd_a");
        FE_ASSERT(RebelRefFaceNode != NULL, "RebelRefFaceNode", "title.c", 0xc15);
        RebelRefFaceNode->fn->flags = (RebelRefFaceNode->fn->flags & ~HALOBJ_CACHE) | 0x1000000;
        Model_RemapMaterial(RebelRefFaceNode->fn, 0xffff, RefMat);
    } else {
        RebelRefFaceNode = NULL;
    }
}
RE_HOOK(0x00457B6F, RebelLogo_Load);

// 00457a21: load the medal model package, instantiate "medal", hide nothing yet: each of the three
// layer_N nodes keeps its HalObject (g_MedalLayerObj[N]) with draw flag 8 cleared and the frontend
// material remapped; then also loads the single rebel logo
void __cdecl Medal_LoadModel(void)
{
    Model_LoadPackage("frontend/medal/medal", NULL, 0, 0);
    Medal = Model_CreateInst("medal");
    FE_ASSERT(Medal != NULL, "Medal", "title.c", 0x1606);
    Model_SetDrawFlags(Medal, NULL, 0x1060000, 0);
    for (u8 i = 0; i < 3; i++) {
        char name[16];
        sprintf(name, "layer_%d", i);
        ModelNode* tn = (ModelNode*)Model_FindNode(Medal, name, NULL);
        FE_ASSERT(tn != NULL, "tn", "title.c", 0x160e);
        g_MedalLayerObj[i] = (HalObject*)tn->objects->source;
        g_MedalLayerObj[i]->flags &= ~HALOBJ_CACHE;
        Model_RemapMaterial(g_MedalLayerObj[i], 0xffff, RefMat);
    }
    RebelLogo_Load(0, 1);
}
RE_HOOK(0x00457A21, Medal_LoadModel);

// ---------------------------------------------------------------------------------------------
// Menu_Build (0045085a): fills the one global menu definition at 006492e8 for screen `a`
// ---------------------------------------------------------------------------------------------
RE_VAR(0x006492E8, Menu, g_MenuLayout);
RE_VAR_DEF(0x006492E8, 0xf8, Menu, g_MenuLayout);
#define g_MenuLastItem  RE_GLOBAL(0x0064A470, s8)     // item to preselect on the difficulty-like screen (-1 none)
#define g_TitleIndex    RE_GLOBAL(0x00649854, u8)
#define g_TitleNames(i) ((const char*)RE_IMAGE_PTR(RE_IMAGE(0x005F2F28, u32)[(i) * 2]))    // pairs: name, song
#define g_TitleSongs(i) (RE_IMAGE(0x005F2F28, u32)[(i) * 2 + 1])
#define g_LanguageText  RE_ARRAY(0x005F2B18, u16)         // text id per language

u32 __cdecl Frontend_GetLastBiography(u8 level);

#ifdef RE_N64
#define MENU_ROGUES_TEXT 0xae   // N64 0x800BA0F0: "ELITE ROGUES" (the PC table still has it, as HIGHSCORES)
#else
#define MENU_ROGUES_TEXT 0xaf   // "ROGUES GALLERY"
#endif

// screen ids: 0 profile, 1 save slots, 2 main menu, 3 options, 4 erase confirm, 5 pilot name,
// 6 mission options, 7 passcode, 8 difficulty, 9 language, 10 quit confirm, 11 ..., 12 credits, 13 ...
__attribute__((noipa)) Menu* __cdecl Menu_Build(u8 a, u8 b, u32 c)
{
    Menu* m = &g_MenuLayout;
    u8 i = 0;
    m->back = a;
    m->screen = a;
    m->yBase = 0x28;
    m->messageTime = 0.0f;
    m->message = NULL;
    for (u8 k = 0; k < TITLE_MAX_ENTRIES; k++) {
        m->pos[k][0] = 0;
        m->pos[k][1] = 0;
        m->scale[k] = 1.0f;
    }
    m->pos[8][1] = 0;
    m->pos[8][0] = 0;
    m->selected = 0;
    switch (a) {
    case 0:
        m->title = g_MenuEmpty(0);
        m->yBase = 0xa5;
        m->items[i] = TextRes_GetString(0xa2); m->kind[i] = 1; m->value[i] = 1; i++;
        m->items[i] = TextRes_GetString(0xa3); m->kind[i] = 1; m->value[i] = 2; i++;
        m->pos[0][0] = (s16)0xff64;
        m->pos[1][0] = (s16)0xff71;
        break;
    case 1:
        m->title = TextRes_GetString(0xa8);
        m->yBase = -0x23;
        m->items[i] = g_MenuEmpty(1); m->kind[i] = 3; i++;
        m->items[i] = g_MenuEmpty(2); m->kind[i] = 0; i++;
        m->items[i] = g_MenuEmpty(3); m->kind[i] = 0; i++;
        m->items[i] = g_MenuEmpty(4); m->kind[i] = 0; i++;
        m->items[i] = TextRes_GetString(0xa9); m->kind[i] = 9; i++;
        SaveSlots_GetSlotIndex(m);
        m->pos[2][0] = (s16)0xffba;
        m->pos[3][0] = 0x46;
        m->pos[0][1] = 0x8c;
        m->pos[1][1] = 0x87;
        m->pos[2][1] = 0xbb;
        m->pos[3][1] = 0x97;
        m->pos[4][1] = 0x9f;
        m->scale[0] = 0.9f;
        m->scale[1] = 0.6f;
        m->scale[2] = 0.6f;
        m->scale[3] = 0.6f;
        break;
    case 2:
        m->back = 0;
        m->title = TextRes_GetString(0xa3);
        if (!(g_ProgressWords[0] & CHEAT_BIT(CHEAT_CONCERT_HALL)) && !(g_ProgressWords[0] & CHEAT_BIT(CHEAT_MOVIES))) {
            m->items[i] = TextRes_GetString(0xac); m->kind[i] = 1; m->value[i] = 8; i++;
            m->items[i] = TextRes_GetString(MENU_ROGUES_TEXT); m->kind[i] = 1; m->value[i] = 4; i++;
            m->items[i] = TextRes_GetString(0xb0); m->kind[i] = 1; m->value[i] = 7; i++;
            m->items[i] = g_MenuEmpty(5); i++;
            m->items[i] = TextRes_GetString(0xb1); m->kind[i] = 1; m->value[i] = 3; i++;
            m->items[i] = TextRes_GetString(0xb2); m->kind[i] = 1; m->value[i] = 6; i++;
            m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
            m->yBase = 0x1e;
            m->pos[8][1] = 10;
            m->pos[7][1] = (s16)0xfff6;
            m->pos[6][1] = m->pos[7][1];
            m->pos[5][1] = m->pos[6][1];
            m->pos[4][1] = m->pos[5][1];
        } else {
            m->items[i] = TextRes_GetString(0xac); m->kind[i] = 1; m->value[i] = 8; i++;
            m->items[i] = TextRes_GetString(MENU_ROGUES_TEXT); m->kind[i] = 1; m->value[i] = 4; i++;
            m->items[i] = TextRes_GetString(0xde); m->kind[i] = 0x1a; i++;
            m->items[i] = TextRes_GetString(0xb0); m->kind[i] = 1; m->value[i] = 7; i++;
            m->items[i] = TextRes_GetString(0xb1); m->kind[i] = 1; m->value[i] = 3; i++;
            m->items[i] = TextRes_GetString(0xb2); m->kind[i] = 1; m->value[i] = 6; i++;
            m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
            m->yBase = 0x14;
            m->pos[8][1] = 10;
            m->pos[7][1] = 0x14;
            m->pos[6][1] = m->pos[7][1];
            m->pos[5][1] = m->pos[6][1];
            m->pos[4][1] = m->pos[5][1];
        }
        break;
    case 3: {
        m->back = 2;
        m->title = TextRes_GetString(0xb1);
        i = Menu_FindItem(b, m, 3, i, 0);
        const char* lang = TextRes_GetString(g_LanguageText[g_GameInfo.language]);
        const char* label = TextRes_GetString(0xb5);
        sprintf(g_MenuText, "%s: %s", label, lang);
        if (Frontend_IsLowMemory()) {
            m->items[i] = TextRes_GetString(0xb5); m->kind[i] = 1; m->value[i] = 9; i++;
        } else {
            m->items[i] = g_MenuEmpty(6); i++;
        }
        m->items[i] = TextRes_GetString(0xb6); m->kind[i] = 0xe; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        break;
    }
    case 4:
        m->back = 2;
        m->title = TextRes_GetString(MENU_ROGUES_TEXT);
#ifdef RE_N64
        // N64: BACK only. The PC added ERASE, which leads to screen 10 (erase the table).
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        m->yBase = -0x5a;
        m->pos[0][1] = 0xfa;
#else
        m->items[i] = TextRes_GetString(0xaa); m->kind[i] = 1; m->value[i] = 10; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        m->yBase = -0x56;
        m->pos[0][0] = (s16)0xff60;
        m->pos[0][1] = 0x134;
        m->pos[1][0] = 0xa0;
        m->pos[1][1] = 0xfe;
        m->selected = 1;
#endif
        break;
    case 5:
        m->back = 2;
        Frontend_FormatTitle(g_MenuText);
        m->title = g_MenuText;
        m->yBase = -0x5a;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        m->pos[0][1] = 0x109;
        break;
    case 6:
        m->back = 2;
        m->title = TextRes_GetString(0xb2);
        m->items[i] = TextRes_GetString(0xb7); m->kind[i] = 0x15; i++;
        m->items[i] = TextRes_GetString(0xb8); m->kind[i] = 0x16; i++;
        m->items[i] = TextRes_GetString(0xb9); m->kind[i] = 0x17; i++;
        i = Menu_FindItem(b, m, 6, 3, 0);
        m->items[i] = g_MenuEmpty(9); i++;
        m->items[i] = TextRes_GetString(0xb6); m->kind[i] = 0xf; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        break;
    case 7:
        m->back = 2;
        m->title = TextRes_GetString(0xb0);
        m->yBase = -0x19;
        m->items[i] = g_PasscodeText; m->kind[i] = 0x14; i++;   // "12345678", reset to dashes
        strcpy(g_PasscodeText, k_strPasscodeBlank);
        m->items[i] = g_MenuEmpty(10); i++;
        m->items[i] = TextRes_GetString(0xbc); m->kind[i] = 0x12; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x13; i++;
        m->scale[0] = 1.4f;
        m->pos[2][1] = 0x8e;
        m->pos[3][0] = (s16)0xfffc;
        m->pos[3][1] = 0xa5;
        break;
    case 8: {
        s8 d = g_BiographyPage;
        m->back = 2;
        m->title = TextRes_GetString(g_BiographyDefs[d].title);
        m->yBase = -0x28;
        if (d > 0) {
            m->items[i] = k_strBiographyPrev; m->kind[i] = 7; i++;   // "<<<"
        } else {
            m->items[i] = g_MenuEmpty(7); m->kind[i] = 0; i++;
        }
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 6; i++;
        if ((s32)d < (s32)(Frontend_GetLastBiography(g_HighestLevel) & 0xff)) {
            m->items[i] = k_strBiographyNext; m->kind[i] = 8; i++;   // ">>>"
        } else {
            m->items[i] = g_MenuEmpty(8); m->kind[i] = 0; i++;
        }
        m->pos[0][0] = (s16)0xff60;
        m->pos[2][0] = 0xa0;
        m->pos[0][1] = 0x10b;
        m->pos[1][1] = 0xe7;
        m->pos[2][1] = 0xc3;
        m->pos[8][0] = (s16)(g_BiographyDefs[g_BiographyPage].itemX + 0xa0);
        m->pos[8][1] = (s16)0xfff6;
        if (g_MenuLastItem != -1 && strlen(m->items[g_MenuLastItem]) != 0)
            m->selected = (u8)g_MenuLastItem;
        else
            m->selected = 1;
        break;
    }
    case 9:
        m->back = 3;
        m->title = TextRes_GetString(0xb5);
        for (u32 k = 0; k < 5; k++) {
            m->items[i] = TextRes_GetString(0x7a + k); m->kind[i] = 0x18; m->value[i] = k; i++;
        }
        if (!(c & 8)) {
            m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        }
        break;
    case 10: {
        m->back = 4;
        const char* t1 = TextRes_GetString(0xaf);
        const char* t2 = TextRes_GetString(0xaa);
        sprintf(g_EraseTitleText, "%s %s", t2, t1);
        m->title = g_EraseTitleText;
        m->yBase = 0x55;
        m->items[i] = TextRes_GetString(0xbf); m->kind[i] = 0x1b; i++;
        m->items[i] = TextRes_GetString(0xc0); m->kind[i] = 1; m->value[i] = 4; i++;
        m->pos[0][0] = (s16)0xff80;
        m->pos[0][1] = 0;
        m->pos[1][0] = 0x80;
        m->pos[1][1] = (s16)0xffdc;
        m->selected = 1;
        break;
    }
    case 11:
        m->title = TextRes_GetString(0xde);
        m->items[i] = TextRes_GetString(0xdf); m->kind[i] = 1; m->value[i] = 0xc; i++;
        m->items[i] = TextRes_GetString(0xe0); m->kind[i] = 1; m->value[i] = 0xd; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        m->scale[0] = 0.9f;
        m->scale[1] = 0.9f;
        m->scale[2] = 0.9f;
        break;
    case 12:
        m->title = g_MenuEmpty(11);
        m->back = 0xb;
        m->items[i] = k_strSongPrev; m->kind[i] = 0x1c; i++;   // "<<<"
        m->items[i] = g_SongNameText; m->kind[i] = 0x1e; i++;   // "MAY THE FORCE BE WITH YOU!!!!" buffer
        m->items[i] = k_strSongNext; m->kind[i] = 0x1d; i++;   // ">>>"
        strcpy(g_SongNameText, g_TitleNames(g_TitleIndex));
        m->pos[0][0] = (s16)0xff0d;
        m->pos[0][1] = 0x7d;
        m->pos[1][1] = 0x59;
        m->pos[2][0] = 0xf3;
        m->pos[2][1] = 0x35;
        m->scale[0] = 0.9f;
        m->scale[1] = 0.9f;
        m->scale[2] = 0.9f;
        m->selected = 2;
        break;
    case 13:
        m->title = g_MenuEmpty(12);
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 1; m->value[i] = 0xb; i++;
        break;
    }
    m->count = i;
    FE_ASSERT(m->count <= TITLE_MAX_ENTRIES, "i <= TITLE_MAX_ENTRIES", "title.c", 0xded);
    m->mask = 0;
    for (u8 k = 0; k < m->count; k++)
        if (strlen(m->items[k]) != 0)
            m->mask |= (u16)(1u << (k & 31));
    while (!(m->mask & (1u << (m->selected & 31))) || m->kind[m->selected] == 0)
        m->selected++;
    for (u8 k = 0; k < m->count; k++)
        if (m->mask & (1u << (k & 31)))
            m->pos[k][1] += (m->kind[k] != 0x19) ? 0 : 0x12;
    Menu_ShowItems(m, (1u << (m->count & 31)) - 1, 1);
    s32 half = (s32)(m->count * 0x24) / 2;
    s16 ty = (s16)(-0x48 - half + m->yBase + m->pos[8][1]);
    s16 tx = (s16)(m->pos[8][0] - 0x140);
    Font_SetText(5, (char*)m->title, 9, tx, ty);
    Font_SetLayerColour(5, 9, g_TitleGold);
    FontLayer* l = Font_GetLayer(5, 9);
    *(u32*)&g_MenuLayout.titleX = *(u32*)&l->x;
    *(u32*)&g_MenuLayout.titleY = *(u32*)&l->y;
    m->shadow = 0.0f;
    f32 f = m->shadow;
    s16 y = (s16)(s32)((double)(-half + m->yBase) + (double)f * 5.0f / 6.0f + m->pos[0][1]);
    s16 x = (s16)(s32)(((double)-320.0f + (double)f) + m->pos[0][0]);
    Font_SetText(5, (char*)m->items[0], 8, x, y);
    Font_SetLayerAlpha(5, 8, 0);
    Font_SetText(5, (char*)m->title, 10, tx, ty);
    Font_SetLayerAlpha(5, 10, 0);
    return m;
}
RE_HOOK(0x0045085A, Menu_Build);

// ---------------------------------------------------------------------------------------------
RE_FUNC(0x00594A6A, void, __fastcall, sndSeqStop, (u32 seqId));
RE_FUNC(0x00596F38, u8, __cdecl, sndPopGroup, (void));
RE_FUNC(0x0045D624, void, __cdecl, Audio_FreeSong, (s32 songId));
RE_FUNC(0x00588D30, void*, __stdcall, gsys_GetMsg, (u32 id));
void __cdecl Ending_UpdateShuttle(HalView* view, EndShuttle* shuttle, f32 fade, f32 dt);
extern Menu* __cdecl Menu_Build(u8 a, u8 b, u32 c);

// 0045b880: the ending screen ("team"/"music" backdrop, shuttle model, menu of credits / songs).
// `state` 0 fade in, 1 menu, 2 menu change (shrink then rebuild), 3 fade out and leave; `songState`
// swaps the music: 0 idle/pending, 2 wait for the fade then load and start the picked song.
void __cdecl Ending_Run(u8 a)
{
    s32 group = 0;
    s32 song = 0;
    f32 prevT = 0.0f;
    g_EndingSongIndex = 0;
    g_TitleIndex = g_EndingSongIndex;
    Ending_LoadLevel();
    Ending_StartMusic();
    const char* bgName = (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_TEAM_PICTURE)) ? k_strEndingTeam : k_strEndingMusic;
    g_TitleBackdrop = Backdrop_Load((char*)bgName, 2, 0x40, 0x1e, NULL, g_GameThreadId);
    LayerPool_Add(g_FrontendPool2, Backdrop_GetLayer(g_TitleBackdrop), 0xa);
    LayerPool_SetVisible(g_FrontendPool2, Backdrop_GetLayer(g_TitleBackdrop), 1);
    Backdrop_SetPosition(g_TitleBackdrop, (s16)0xfec0, (s16)0xff6a);
    FontLayer* sh = Backdrop_GetLayer(Backdrop_CreateBlank("medal_sh", 0x40, 0x40, 1));
    g_MedalShadow2Layer = sh;
    sh->flags |= 0x2400000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    sh->rgba[0] = 0;
    sh->rgba[1] = 0;
    sh->rgba[2] = 0;
    sh->rgba[3] = 0xff;
    LayerPool_Add(g_FrontendPool, sh, 0xf);
    Menu* menu = Menu_Build(0xb, a, 0);
    EndShuttle* shuttle = Ending_CreateShuttle();
    g_TitleSongSeq = sndSeqPlay(0x1d, 0x3b, Audio_GetSongData(0x3b), NULL);
    Title_NoOp6();
    s32 pending = -1;
    s32 songState = 0;
    f32 t = 0.0f;
    g_FrontendTimer = 0.0f;
    f32 fade = 1.0f;
    f32 delay = 1.0f;
    u8 songArmed = 0;
    u8 done = 0;
    u32 nextMenu = 0;
    u8 bgDone = 0;
    f32 bgFade = 0.0f;
    s32 state = 0;
    for (;;) {
        f32 dt = Frontend_GetFrameDelta();
        gsys_PollInput();
        Input_PollMenu();
        g_FrontendTimer = g_FrontendTimer + dt;
        if (!bgDone) {
            double v = (double)dt * (double)3.0f + (double)bgFade;
            bgFade = (f32)v;
            if (!(v <= 1.0))
                bgFade = 1.0f;
            FontLayer* bg = Backdrop_GetLayer(g_TitleBackdrop);
            bg->flags |= HALBMP_OWN_COLOUR;
            bg->rgba[0] = (u8)(s32)((double)bgFade * (double)255.0f);
            bg->rgba[1] = (u8)(s32)((double)bgFade * (double)255.0f);
            bg->rgba[2] = (u8)(s32)((double)bgFade * (double)255.0f);
            bg->rgba[3] = 0xff;
            if (bgFade == 1.0f)
                bgDone = 1;
        }
        g_TitleView.root = NULL;
        switch (state) {
        case 0: {
            double v = (double)fade - (double)dt / (double)2.0f;
            fade = (f32)v;
            if (v < 0.0) {
                fade = 0.0f;
                state = 1;
            }
            break;
        }
        case 1:
            if (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_TEAM_PICTURE)) {
                if (Input_GetMenuKeys(a) & MENUKEYS_SKIP) {
                    sndFXStart(0x18, 0x6e, 0x40);
                    state = 3;
                }
                break;
            }
            {
                f32 old = t;
                prevT = old;
                double v = (double)t + (double)dt;
                t = (f32)v;
                if (!(v <= 1.0)) {
                    u8 oldSel = menu->selected;
                    t = 1.0f;
                    if (Input_GetMenuKeys(a) & (MENUKEYS_RIGHT | MENUKEYS_DOWN)) {
                        do {
                            menu->selected++;
                            if (menu->selected == menu->count)
                                menu->selected = 0;
                        } while (!((menu->mask & (1u << menu->selected)) && menu->kind[menu->selected] != 0 &&
                                   menu->kind[menu->selected] != 0xd));
                    }
                    if (Input_GetMenuKeys(a) & (MENUKEYS_LEFT | MENUKEYS_UP)) {
                        do {
                            menu->selected--;
                            if (menu->selected == 0xff)
                                menu->selected = menu->count - 1;
                        } while (!((menu->mask & (1u << menu->selected)) && menu->kind[menu->selected] != 0 &&
                                   menu->kind[menu->selected] != 0xd));
                    }
                    if (menu->selected != oldSel) {
                        sndFXStart(0x17, 0x3f, 0x40);
                        menu->shadow = 0.0f;
                        menu->phase = 0.5f;
                    }
                    u8 kind = 0xff;
                    if (Input_GetMenuKeys(a) & MENUKEY_CANCEL) {
                        if (menu->screen != 0xb) {
                            sndFXStart(0x18, 0x6e, 0x40);
                            nextMenu = menu->back;
                            state = 2;
                        } else {
                            kind = 0x19;
                        }
                    }
                    if (kind == 0xff) {
                        if (!(Input_GetMenuKeys(a) & MENUKEYS_SELECT))
                            break;
                        kind = menu->kind[menu->selected];
                    }
                    switch (kind) {
                    case 1:
                        nextMenu = menu->value[menu->selected];
                        if ((nextMenu == 0xc && !(g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_CONCERT_HALL))) ||
                            (nextMenu == 0xd && !(g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_MOVIES)))) {
                            sndFXStart(0x19, 0x64, 0x40);
                        } else if (nextMenu == 0xd) {
                            sndFXStart(0x18, 0x6e, 0x40);
                            g_GameInfo.flags |= GAMEF_ALL_CUTSCENES;
                            state = 3;
                        } else {
                            sndFXStart(0x18, 0x6e, 0x40);
                            state = 2;
                        }
                        break;
                    case 2:
                        sndFXStart(0x44, 0x6e, 0x40);
                        sndSeqVolume(0, 0x6d6, g_TitleSongSeq, 1);
                        hal_IsRenderReady();
                        state = 3;
                        break;
                    case 0x19:
                        sndFXStart(0x18, 0x6e, 0x40);
                        sndSeqVolume(0, 0x3e8, g_TitleSongSeq, 1);
                        state = 3;
                        break;
                    case 0x1d:
                    case 0x1c:
                        sndFXStart(0x6d, 0x37, 0x40);
                        if (kind == 0x1d) {
                            g_TitleIndex++;
                            if (*(const s8*)g_TitleNames(g_TitleIndex) == 0)
                                g_TitleIndex = 0;
                        } else if (g_TitleIndex != 0) {
                            g_TitleIndex--;
                        } else {
                            for (;;) {
                                g_TitleIndex++;
                                if (*(const s8*)g_TitleNames(g_TitleIndex) == 0) {
                                    g_TitleIndex--;
                                    break;
                                }
                            }
                        }
                        crt_strcpy((char*)menu->items[1], g_TitleNames(g_TitleIndex));
                        Menu_ShowItems(menu, 2, 0);
                        break;
                    case 0x1e:
                        sndFXStart(0x6d, 0x37, 0x40);
                        if (songState == 0) {
                            pending = g_TitleIndex;
                            g_EndingSongIndex = (u8)pending;
                        }
                        break;
                    default:
                        gsys_AssertFail("FALSE", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\title.c", 0x1c3a);
                        break;
                    }
                }
            }
            break;
        case 2: {
            double v = (double)t - (double)dt;
            t = (f32)v;
            if (v < 0.0) {
                t = 0.0f;
                Menu_Build((u8)nextMenu, a, 0);
                state = 1;
            }
            break;
        }
        case 3: {
            double v = (double)dt / (double)2.0f + (double)fade;
            fade = (f32)v;
            if (!(v <= 1.0)) {
                fade = 1.0f;
                done = 1;
            }
            break;
        }
        default:
            break;
        }
        switch (songState) {
        case 0:
            if (pending != -1) {
                sndSeqVolume(0, 0x7d0, g_TitleSongSeq, 1);
                songState = 2;
            }
#ifdef RE_V10
            if (songArmed && !sndSeqCheck(g_TitleSongSeq)) {   // the song has ended: start it again
                sndSeqStop(g_TitleSongSeq);
                g_TitleSongSeq = sndSeqPlay((u16)group, (u16)song, Audio_GetSongData(song), NULL);
            }
#endif
            break;
        case 2:
            if (!sndSeqCheck(g_TitleSongSeq)) {
                sndSeqStop(g_TitleSongSeq);
                group = -1;
                song = (s32)g_TitleSongs(pending);
                for (u32 i = 0; i < 0x5e; i++) {
                    if (*(u16*)((u8*)k_SongGroups + i * 4) == (u32)song) {
                        group = *(u16*)((u8*)&k_SongGroups[1] + i * 4);
                        break;
                    }
                }
                FE_ASSERT(group != -1, "group != -1L", "title.c", 0x1c78);
                Audio_FreeSong(-1);
                sndPopGroup();
                Audio_PushGroup((u16)group);
                Audio_LoadSong(g_GameThreadId, song);
                g_TitleSongSeq = sndSeqPlay((u16)group, (u16)song, Audio_GetSongData(song), NULL);
                sndSeqVolume(0x78, 0xa, g_TitleSongSeq, 0);
                pending = -1;
                songState = 0;
            }
            break;
        case 1:
            if (gsys_GetMsg(g_GameThreadId) != NULL) {
                g_TitleSongSeq = sndSeqPlay((u16)group, (u16)song, Audio_GetSongData(song), NULL);
                sndSeqVolume(0x78, 0xa, g_TitleSongSeq, 0);
                pending = -1;
                songState = 0;
            }
            break;
        default:
            break;
        }
        u8 changed = (t == prevT) ? 0 : 1;
        f32 menuT = (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_TEAM_PICTURE)) ? 0.0f : t;
        Menu_Update(menu, dt, menuT, (s8)changed, 1);
        if (menu->screen == 0xc && menu->selected != 1 && g_EndingSongIndex == g_TitleIndex) {
            double d0 = (double)(f32)g_TitlePale[0] - (double)10.0f;
            double sv = crt_sin((double)menu->phase * (double)3.1415927f + (double)3.1415927f);
            s16 c0 = (s16)(s32)(sv * 10.0 + d0 - 10.0);
            double d1 = (double)(f32)g_TitlePale[1] - (double)10.0f;
            sv = crt_sin((double)menu->phase * (double)3.1415927f + (double)3.1415927f);
            s16 c1 = (s16)(s32)(sv * 10.0 + d1 - 10.0);
            double d2 = (double)(f32)g_TitlePale[2] - (double)10.0f;
            sv = crt_sin((double)menu->phase * (double)3.1415927f + (double)3.1415927f);
            s16 c2 = (s16)(s32)(sv * 25.0 + d2 - 25.0);
            c0 = c0 < 0 ? 0 : (c0 > 0xff ? 0xff : c0);
            c1 = c1 < 0 ? 0 : (c1 > 0xff ? 0xff : c1);
            c2 = c2 < 0 ? 0 : (c2 > 0xff ? 0xff : c2);
            u8 col[3] = {(u8)c0, (u8)c1, (u8)c2};
            Font_SetLayerColour(5, 1, col);
        }
        if (fade > 0.05f) {
            g_MedalShadow2Layer->scaleX = Math_SmoothStep(fade) * 5.0f;
            g_MedalShadow2Layer->scaleY = Math_SmoothStep(fade) * 5.0f;
            g_MedalShadow2Layer->x = -128.0f * g_MedalShadow2Layer->scaleX;
            g_MedalShadow2Layer->y = -128.0f * g_MedalShadow2Layer->scaleY;
        }
        LayerPool_SetVisible(g_FrontendPool, g_MedalShadow2Layer, fade > 0.05f);
        if (!songArmed && !sndSeqCheck(g_TitleSongSeq)) {
            double v = (double)delay - (double)dt;
            delay = (f32)v;
            if (v < 0.0) {
                pending = 0;
                if (g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_TEAM_PICTURE))
                    pending = 0x12;
                songArmed = 1;
            }
        }
        if (!(g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_TEAM_PICTURE))) {
            Ending_UpdateShuttle(&g_TitleView, shuttle, 1.0f - fade, dt);
            HalNode* sceneNode = &g_EndingNode;
            sceneNode->next = g_TitleView.root;
            if (sceneNode->next != NULL)
                sceneNode->next->prev = sceneNode;
            sceneNode->prev = NULL;
            g_TitleView.root = sceneNode;
        }
        if (done == 1)
            break;
        hal_IsRenderReady();
        hal_BeginFrame();
        HalNode* saved = g_TitleView.root;
        g_TitleView.root = NULL;
        g_TitleView.backBitmaps = LayerPool_BuildDrawList(g_FrontendPool2);
        g_TitleView.bitmaps = NULL;
        hal_RenderView(&g_TitleView);
        hal_FinishView();
        g_TitleView.bitmaps = LayerPool_BuildDrawList(g_FrontendPool);
        g_TitleView.backBitmaps = NULL;
        g_TitleView.root = saved;
        hal_RenderView(&g_TitleView);
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    sndSilence();
    while (!sndIsIdle())
        ;
    hal_BackendEndScene();
    Title_Shutdown(1);
    Title_NoOp7();
}
RE_HOOK(0x0045B880, Ending_Run);

// 004503e5: put the five "layer_%d" nodes of the title logo model (model pointer at 0064a5a0) on the
// node list of `view` with a shared matrix: scale b * 0.75 (skipped when b <= 0.05) pre-scaled by
// 1 - smoothstep(d) (mirrored above 0.5) / 1.4, wobbling X (90 + 3.5 sin(c / 29)) and Y (3.5 sin(c / 37))
// rotations, Z spins by smoothstep(b) and smoothstep(d) turns, then moved to (0, 0.5, 15).
void __cdecl Title_CreateLayer(HalView* view, f32 b, f32 c, f32 d)
{
    if (!(b > 0.05f))
        return;
    HalMatrix m;
    hal_MtxSetScale(&m, b * 0.75f, b * 0.75f, b * 0.75f);
    f32 t = Math_SmoothStep(d);
    if (t > 0.5f)
        t = 1.0f - t;
    t = (f32)(1.0 - (double)t / (double)1.4f);
    hal_MtxPreScale(&m, t, t, t);
    hal_MtxRotateX(&m, (f32)(crt_sin((double)c / (double)29.0f) * 3.5 + 90.0));
    hal_MtxRotateY(&m, (f32)(crt_sin((double)c / (double)37.0f) * 3.5));
    hal_MtxRotateZ(&m, (f32)((double)Math_SmoothStep(b) * (double)360.0f));
    hal_MtxRotateZ(&m, (f32)((double)Math_SmoothStep(d) * (double)360.0f));
    hal_MtxAddTranslation(&m, 0.0f, 0.5f, 15.0f);
    for (u8 i = 0; i < 5; i++) {
        char name[16];
        crt_sprintf(name, "layer_%d", 4 - i);
        HalNode* tn = (HalNode*)Model_FindNode(g_ControllerInst, name, NULL);
        FE_ASSERT(tn != NULL, "tn", "title.c", 0xc7a);
        memcpy(&tn->local, &m, 0x30);
        tn->next = view->root;
        if (tn->next != NULL)
            tn->next->prev = tn;
        tn->prev = NULL;
        view->root = tn;
    }
}
RE_HOOK(0x004503E5, Title_CreateLayer);

RE_VAR(0x0064970C, HalNode*, g_TitleLogoNodes);      // drawn after the menu
RE_VAR_DEF(0x0064970C, 0x4, HalNode*, g_TitleLogoNodes);

// 004505f2: fade in the three "r_logo_ref" slot-card logos: per card (size = t * 0.4 * its scale * fade *
// alpha, drawn when > 0.005) spin the card's logoAngle and put its matrix on the
// list g_TitleLogoNodes, at screen position (x + 128) * 0.0352, (y + 160) * 0.02842 - 2.3 and depth 15.
void __cdecl Title_UpdateLogoFade(HalView* view, f32 t)
{
    (void)view;
    if (!(t > 0.05f))
        return;
    for (u8 i = 0; i < 3; i++) {
        SaveSlot* s = SLOT(i);
        if (s->isEmpty == 0)
            continue;
        f32 scale = (f32)((double)t * (double)0.4f * (double)s->scale * (double)s->fade * (double)s->alpha);
        if (!(scale > 0.005f))
            continue;
        f32 x = (f32)(((f32)s->x + 128.0f) * 0.0352f);
        f32 y = (f32)(((f32)s->y + 160.0f) * 0.02842f - 2.3f);
        HalNode* node = (HalNode*)((ModelInst*)RebelLogo[i])->nodes;
        HalMatrix* m = &node->local;
        hal_MtxSetScale(m, scale, scale, scale);
        hal_MtxRotateX(m, 180.0f);
        s->logoAngle = (f32)((double)s->scale / 2.0 + 2.0 + (double)s->logoAngle);
        f32 ang = (f32)(crt_fmod((double)s->logoAngle, 180.0) - 90.0);
        s->logoAngle = (f32)((double)Math_SmoothStep((f32)(crt_fabs((double)ang) / 90.0)) * (double)3.5f + (double)s->logoAngle);
        hal_MtxRotateY(m, ang);
        hal_MtxRotateZ(m, 180.0f);
        hal_MtxAddTranslation(m, x, y, 15.0f);
        node->next = g_TitleLogoNodes;
        if (node->next != NULL)
            node->next->prev = node;
        node->prev = NULL;
        g_TitleLogoNodes = node;
    }
}
RE_HOOK(0x004505F2, Title_UpdateLogoFade);

// callees defined in other source files
Backdrop* __cdecl Backdrop_Alloc(u16 id, s16 tilesX, s16 tilesY, u32 flags);                              // backdrop.c
Backdrop* __cdecl Backdrop_CreateSub(Backdrop* src, u16 a, u16 bh, u32 flags, u16 x, u16 y);              // backdrop.c
void __cdecl Shadow_Create(LayerPool* pool, Backdrop* b, f32 y, u8 flag);                                  // backdrop.c
void __cdecl Shadow_Update(LayerPool* pool, void* a, Backdrop* b, f32 t);                                  // backdrop.c
void __cdecl Backdrop_Reload(Backdrop* b, char* name, u32 threadId);                                       // backdrop.c
void __cdecl Save_LoadSlot(u8 slot);                                                                       // load_save.c
void __cdecl Save_NewGame(const char* player_name, u8 slot);                                               // load_save.c
void __cdecl Settings_DefaultCheatFlags(void);                                                             // load_save.c
void __cdecl Settings_DefaultVolume(void);                                                                 // load_save.c
void __cdecl Settings_ApplyAudio(void);                                                                    // load_save.c
void __cdecl HighScores_InitDefaults(void);                                                                // load_save.c
HighScoreRecord* __cdecl HighScores_GetTable(void);                                                        // load_save.c
SpeechQueue* __cdecl SpeechQueue_Create(s16* ids, f32 gap, u8 volume);                                     // queue.c
void __cdecl TextRes_Free(void);                                                                           // TextResource.c
void __cdecl TextRes_LoadGame(const char* fileName);                                                       // TextResource.c

// ---------------------------------------------------------------------------------------------
// 0044aea0 Title_Run: the title screen / main menu / pilot slot state machine.
// `a` is the player index, `b` the entry reason (bit 1 black backdrop, 2 skip fade, 4 passcode screen, 8 language
// screen, 0x10 difficulty/info screen; 0xb returns straight from the menus without music). Runs until `quit` is set
// by a fade out (state 2 with bit 2, or state 3), then shuts the scene down.
// States (`state`):
//   0 main menu input     1 fade the menu in     2 star field / next screen   3 fade out (start game)
//   4 title carousel      5 info screen (briefing text for the picked info)   6 pilot slots
//   7 new pilot name      8 name done, slide in difficulty   9 erase pilot    0xa slot fade out
//   0xb erase confirm     0xc after erase                    0xd passcode entry   0xe passcode fade out
//   0xf passcode screen   0x10 option reset fade / colour    0x11 volume sliders
// The shared menu navigation block (L0729: move up/down, select, back) is entered from many states, so the code
// keeps the original's goto structure; labels are the original's offsets from the function start.
// Quirks of the original kept: the state 0x10 / 0x11 / 5 / 8 / 0xd blocks end in the menu navigation block; the
// right arrow of the carousel does not set the slide position (only the left arrow does); the case-0 menu-option
// toggle writes the cheat word indexed by the player (0x70423c + 4 * a); an unknown menu kind asserts "FALSE" and goes on.
#define TR_VF(addr) (*(volatile f32*)(addr))
#define TR_VB(addr) (*(volatile u32*)(addr))
#define TR_BITS(v)  (*(volatile u32*)&(v))
#define TR_FTOL(x)  ((s32)(long long)(x))
#define TR_SLOT_BD(i) (SLOT(i)->picture)            // first field of a pilot card: its backdrop
#define TR_TBL5(v)  (&g_MenuOptionDefs[v])
static inline f32 TR_F(u32 bits) { union { u32 u; f32 f; } x = { bits }; return x.f; }

void __cdecl Title_Run(u8 a, u8 b)
{
    Menu* menu;                    // l4
    u8 quit = 0;                 // l8
    ControlButton* noop3;        // lc
    Star* star;                  // ld4
    u8 bgIndex;                  // la8
    u8 slotOpened = 0;           // l98: 1 after a pilot slot was loaded / created
    u8 leaveToMenu = 0;          // l2c
    u8 slotUsed = 1;             // lac
    u8 nameLen = 0;              // lb4
    u8 eraseStage = 0;           // lf8
    u8 infoStage = 0;            // lc0
    u8 infoKey = 0;              // la4
    u8 nextScreen = 0;           // lf4
    u8 newStage = 2;             // le4
    u8 codeLen = 0;              // l8c
    u8 lastMusicVol = 0;         // ld0
    u8 lastSpeechVol = 0;        // lf0
    u8 resetKind = 0;            // l24
    u8 optStage = 0;             // lec
    u8 volStage = 0;             // la0
    u8 volIdx = 0;               // l88
    u8 optItem = 0;              // le0
    u32 prevMenuT = 0;           // lcc (bits of the last menu timer)
    Menu* menuCopy = NULL;         // l14
    HighScoreState* passState = NULL;        // l78
    volatile f32 logoFade = 0;   // l10
    volatile f32 eraseFade = 0;  // l80
    volatile f32 optFade = 0;    // l84
    volatile f32 volFade = 0;    // le8
    volatile f32 passFade = 0;   // l7c
    volatile f32 slotFade = 0;   // l34
    volatile f32 infoFade = 0;   // ld8
    volatile f32 menuT;          // l20
    volatile f32 carPos;         // l1c
    volatile f32 carVel;         // lb0
    volatile f32 langTimer;      // l9c
    volatile f32 dt;             // l18
    volatile f32 lb8;            // lb8
    volatile f32 bgFade;         // l30
    u8 bgDone, passLeave, passLeaveFlag, carTitleSet;   // l94, lc4, l90, l28
    u32 state;                   // ldc
    char name[0x40];             // l74
    FontLayer* layer;            // l120
    u32 savedRgba = 0;           // l124
    u8 oldSel;                   // l128
    double s;
    u8 changed;
    u8 letter;                   // l104
    u8 tmp;
    volatile f32 yF;             // l118 (y of the volume sliders)
    volatile f32 tF;             // l10c, l15c, l17c ... scratch floats stored as f32 in the original

    Title_InitGoldMedals();
    Title_StartMusic();
#if defined(RE_V10) || defined(RE_N64)
    Title_LoadModels();
#endif
    SaveSlots_Clear();
    g_TitleText = TitleText_Create();
    Slider_Create(g_FrontendPool, 0xf);
    star = Star_Alloc();
    noop3 = ControlDiagram_Create();
    bgIndex = (u8)(crt_rand() % 7);
    g_TitleSheetBackdrop = Backdrop_Alloc(2, 0x40, 0x20, 0);
    g_TitlePanelBackdrop = Backdrop_CreateSub(g_TitleSheetBackdrop, 0xc0, 0xa0, 0, 0, 0);
    layer = Backdrop_GetLayer(g_TitlePanelBackdrop);
    layer->scaleX = 1.25f;
    LayerPool_Add(g_FrontendPool, layer, 0x14);
    Shadow_Create(g_FrontendPool, g_TitlePanelBackdrop, 8.0f, 0x14);
    for (u32 i = 0; i < 3; i++) {
        TR_SLOT_BD(i) = Backdrop_CreateSub(g_TitleSheetBackdrop, 0x100, 0xa0, 0, 0x100, 0xa0);
        Shadow_Create(g_FrontendPool, TR_SLOT_BD(i), 12.0f, 0x14);
        layer = Backdrop_GetLayer(TR_SLOT_BD(i));
        layer->flags |= HALBMP_POINT_FILTER;
        LayerPool_Add(g_FrontendPool, layer, 0x14);
    }
    g_HsCursor = Backdrop_CreateBlank("hilite", 0x80, 0x20, 1);
    LayerPool_Add(g_FrontendPool, Backdrop_GetLayer(g_HsCursor), 0x2d);
    crt_strcpy(name, "title");
    if (b != 0)
        crt_sprintf(name, "back%d", (s32)bgIndex + 1);
    g_TitleBackdrop = Backdrop_Load(name, 2, 0x40, 0x20, NULL, g_GameThreadId);
    Backdrop_SetPosition(g_TitleBackdrop, (s16)-0x140, (s16)-0xf0);
    Title_CreateLogo();
    if (b != 0xb)
        g_TitleSongSeq = sndSeqPlay(1, 1, Audio_GetSongData(1), NULL);
    state = 0;
    menu = Menu_Build(0, a, b);
    menuT = 0.0f;
    carPos = 0.0f;
    carVel = 0.0f;
    TR_VB(&g_CardScroll) = 0;
    TR_VB(&g_CardSpeed) = 0;
    g_CardSel = 0;
    g_CardTurn = 0;
    TR_VB(&g_FrontendTimer) = 0;
    carTitleSet = 0;
    TR_VB(&g_CardTextFade) = 0x3f800000;
    TR_VB(&g_HsFade) = 0;
    TR_VB(&g_HsFadeSpeed) = 0;
    langTimer = 30.0f;
    dt = 0.0f;
    TR_BITS(lb8) = 0x41ba2c71;
    g_KeepBackdrop = 0;
    g_BiographyTurning = 0;
    g_SpeechMuted = 0;
    TR_VB(&g_LettersIn) = 0;
    bgFade = 0.0f;
    bgDone = 0;
    passLeave = 0;
    passLeaveFlag = 0;
    if (b & 4) {
        passState = Passcode_Reset();
        TR_VB(&g_HsFade) = 0;
        TR_VB(&g_HsFadeSpeed) = 0x3f800000;
        Menu_Reset(menu);
        Menu_Build(4, a, b);
        Menu_Update(menu, dt, 0.0f, 1, 1);
        menu->back = 1;
        state = 0xf;
    }
    if (b & 8) {
        Menu_Reset(menu);
        Menu_Build(9, a, b);
        Menu_Update(menu, dt, 0.0f, 1, 1);
        state = 0;
    }
    if (b & 0x10) {
        Backdrop_Reload(g_TitleSheetBackdrop, "back1", g_GameThreadId);
        leaveToMenu = 0;
        infoStage = 0;
        nextScreen = 8;
        Menu_Reset(menu);
        Menu_Build(8, a, b);
        Menu_Update(menu, dt, 0.0f, 1, 1);
        b &= 0xfd;
        state = 5;
    }
    for (;;) {                                             // L0583
        dt = Frontend_GetFrameDelta();
        gsys_PollInput();
        Input_PollMenu();
        TR_VF(&g_FrontendTimer) = (f32)((double)dt * (double)30.0f + (double)TR_VF(&g_FrontendTimer));
        crt_rand();
        if (bgDone == 0) {                                 // the backdrop fades in
            s = (double)dt * (double)3.0f + (double)bgFade;
            bgFade = (f32)s;
            if (s > 1.0)
                TR_BITS(bgFade) = 0x3f800000;
            layer = Backdrop_GetLayer(g_TitleBackdrop);
            layer->flags |= HALBMP_OWN_COLOUR;
            layer->rgba[0] = (u8)TR_FTOL((double)bgFade * (double)255.0f);
            layer->rgba[1] = (u8)TR_FTOL((double)bgFade * (double)255.0f);
            layer->rgba[2] = (u8)TR_FTOL((double)bgFade * (double)255.0f);
            layer->rgba[3] = 0xff;
            if (TR_BITS(bgFade) == 0x3f800000)
                bgDone = 1;
        }
        g_TitleLogoNodes = NULL;
        g_TitleView.root = NULL;
        g_TitleView.lights = NULL;
        g_TitleView.bitmaps = NULL;
        hal_IsRenderReady();
        hal_BeginFrame();
        g_TitleView.backBitmaps = Backdrop_GetLayer(g_TitleBackdrop);
        hal_RenderView(&g_TitleView);
        hal_FinishView();
        g_TitleView.backBitmaps = NULL;
        switch (state) {
        case 0:  goto L06f2;
        case 1:  goto L12c3;
        case 2:  goto L1387;
        case 3:  goto L1552;
        case 4:  goto L15b0;
        case 5:  goto L17f0;
        case 6:  goto L1d7f;
        case 7:  goto L1f92;
        case 8:  goto L2333;
        case 9:  goto L23ce;
        case 0xa: goto L26b4;
        case 0xb: goto L2730;
        case 0xc: goto L2787;
        case 0xd: goto L2899;
        case 0xe: goto L2a8e;
        case 0xf: goto L2b04;
        case 0x10: goto L2cf4;
        case 0x11: goto L3180;
        default: goto L372b;
        }
        // ---- state 0: main menu ----
    L06f2:;
        if (b & 1) {                                       // language screen: the timer runs out into the default language
            s = (double)langTimer - (double)dt;
            langTimer = (f32)s;
            if (!(s >= 0.0)) {
                g_GameInfo.language = 0;
                goto L0a62;
            }
        }
    L0729:;                                                // shared menu navigation
        prevMenuT = TR_BITS(menuT);
        s = (double)menuT + (double)dt;
        menuT = (f32)s;
        if (!(s > 1.0))
            goto L127b;
        oldSel = menu->selected;
        TR_BITS(menuT) = 0x3f800000;
        if ((Input_GetMenuKeys(a) & (MENUKEYS_RIGHT | MENUKEYS_LEFT)) && menu->kind[menu->selected] == 5)
            goto L0d7f;
        if (Input_GetMenuKeys(a) & (MENUKEYS_RIGHT | MENUKEYS_DOWN)) {   // down: skip hidden rows and locked option rows
        L07ae:;
            menu->selected++;
            if (menu->selected == menu->count)
                menu->selected = 0;
            if (g_SpeechMuted != 0 && menu->kind[menu->selected] == 5 &&
                TR_TBL5(menu->value[menu->selected])->global != 0 &&
                TR_TBL5(menu->value[menu->selected])->bit == 4)
                goto L07ae;
            if (!((menu->mask & (1u << menu->selected)) && menu->kind[menu->selected] != 0 &&
                  menu->kind[menu->selected] != 0xd))
                goto L07ae;
        }
        if (Input_GetMenuKeys(a) & (MENUKEYS_LEFT | MENUKEYS_UP)) {   // up
        L08cb:;
            menu->selected--;
            if (menu->selected == 0xff)
                menu->selected = (u8)(menu->count - 1);
            if (g_SpeechMuted != 0 && menu->kind[menu->selected] == 5 &&
                TR_TBL5(menu->value[menu->selected])->global != 0 &&
                TR_TBL5(menu->value[menu->selected])->bit == 4)
                goto L08cb;
            if (!((menu->mask & (1u << menu->selected)) && menu->kind[menu->selected] != 0 &&
                  menu->kind[menu->selected] != 0xd))
                goto L08cb;
        }
        if (menu->selected != oldSel) {
            sndFXStart(0x17, 0x7f, 0x40);
            menu->shadow = 0.0f;
            menu->phase = 0.5f;
        }
        if (b & 8)
            Input_ClearMenuBits(a, 0x4000);
        if ((Input_GetMenuKeys(a) & MENUKEY_CANCEL) && menu->back != menu->screen) {   // back
        L0a62:;
            sndFXStart(0x6d, 0x64, 0x40);
            Settings_Store();
            if (menu->screen == 7) {
                TR_BITS(passFade) = 0x3f800000;
                state = 0xe;
                goto L372b;
            }
        L0a98:;
            nextScreen = menu->back;
            goto L0b87;
        }
        if (!(Input_GetMenuKeys(a) & MENUKEYS_SELECT))     // select
            goto L127b;
        switch (menu->kind[menu->selected]) {
        case 1:                                            // go to screen
            sndFXStart(0x18, 0x6e, 0x40);
            nextScreen = (u8)menu->value[menu->selected];
            if (nextScreen == 8) {
                g_MenuLastItem = -1;
                g_BiographyPage = 0;
            }
            goto L0b87;
        case 2:                                            // start: fade out
        L0d35:;
            if (!(Fade_IsActive() & 0xff)) {
                Fade_Begin(g_FrontendPool2, &g_TitleView, 16.0f);
                sndSeqVolume(0, 0x190, g_TitleSongSeq, 1);
                state = 3;
            }
            goto L127b;
        case 3:                                            // pilot slot: new pilot or load
            if (SLOT((s8)g_CardSel)->SavedGame == NULL) {
                sndFXStart(0x7b, 0x3c, 0x40);
                nameLen = 0;
                TR_VB(&g_SlotFade) = 0x3f800000;
                newStage = 0;
                TitleText_Start(g_TitleText, 0.649999976f, -14.0f);
                Menu_SetPending(menu, TextRes_GetString(0xab));
                TR_VB(&g_LettersIn) = 0;
                state = 7;
                goto L127b;
            }
            sndFXStart(0x18, 0x5f, 0x40);
            Save_LoadSlot(g_CardSel);
            slotUsed = 1;
        L0d18:;
            TR_BITS(slotFade) = 0x3f800000;
            slotOpened = 1;
            state = 0xa;
            goto L127b;
        case 5:
            goto L0d7f;
        case 6:
        case 7:
        case 8:
            infoKey = menu->kind[menu->selected];
            goto L127b;
        case 9:                                            // erase pilot
            if (SLOT((s8)g_CardSel)->SavedGame == NULL) {
                sndFXStart(0x19, 0x64, 0x40);
                goto L127b;
            }
            sndFXStart(0x6a, 0x64, 0x40);
            Menu_SetPending(menu, TextRes_GetString(0xa9));
            Title_StepConfirm(1, (u16)state, dt, menu, menuT, a);
            state = 0xb;
            goto L127b;
        case 0xb:                                          // new pilot name entered
            sndFXStart(0x18, 0x5f, 0x40);
            Save_NewGame((char*)menu->items[0], g_CardSel);
            slotUsed = 0;
            goto L0d18;
        case 0xc:                                          // erase: clear the name, fade the card
            sndFXStart(0x19, 0x64, 0x40);
            crt_strcpy(SLOT((s8)g_CardSel)->name, "---");
            g_SlotMenuSet = 0;
            eraseStage = 1;
            TR_BITS(eraseFade) = 0;
            state = 9;
            goto L127b;
        case 0xe:
        case 0xf:                                          // option row: colour fade out (0xe reset cheats, 0xf volumes)
            sndFXStart(0x18, 0x6e, 0x40);
            TR_BITS(optFade) = 0;
            resetKind = (menu->kind[menu->selected] == 0xf);
            optStage = 0;
            optItem = menu->selected;
            layer = Font_GetLayer(5, optItem);
            savedRgba = *(u32*)layer->rgba;
            state = 0x10;
            goto L127b;
        case 0x10:                                         // confirm the reset
            switch (resetKind) {
            case 0: {
                u8 keep = (u8)(g_GameInfo.flags & GAMEF_MONO);
                Settings_DefaultCheatFlags();
                Settings_Store();
                if (keep != 0)
                    g_GameInfo.flags |= GAMEF_MONO;
                Settings_ApplyAudio();
                break;
            }
            case 1:
                Settings_DefaultVolume();
                Settings_Store();
                Settings_ApplyAudio();
                break;
            }
            sndFXStart(0x18, 0x5f, 0x40);
            optStage = 3;
            goto L127b;
        case 0x11:
            sndFXStart(0x19, 0x64, 0x40);
            optStage = 3;
            goto L127b;
        case 0x12:                                         // passcode submit
            Passcode_Submit((char*)menu->items[0]);
            crt_strcpy((char*)menu->items[0], "--------");
            Menu_ShowItems(menu, 1, 0);
            codeLen = 0;
            if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_TEAM_PICTURE))
                goto L0c49;
            if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_CREDITS)) {
                sndFXStart(0x18, 0x5f, 0x40);
                b |= 2;
                goto L0b87;
            }
            goto L127b;
        case 0x13:
            sndFXStart(0x6d, 0x64, 0x40);
            TR_BITS(passFade) = 0x3f800000;
            state = 0xe;
            goto L127b;
        case 0x14:
            goto L127b;
        case 0x15:
        case 0x16:
        case 0x17:                                         // volume sliders (music, fx, speech)
            sndFXStart(0x6a, 0x64, 0x40);
            volIdx = (u8)(menu->kind[menu->selected] - 0x15);
            volStage = 0;
            state = 0x11;
            goto L127b;
        case 0x18:                                         // language
            sndFXStart(0x18, 0x6e, 0x40);
            TextRes_Free();
            g_GameInfo.language = (u8)menu->value[menu->selected];
            TextRes_LoadGame("front_TXT");
            if (g_GameInfo.language != 0)
                g_GameInfo.flags &= ~GAMEF_NO_SUBTITLES;
            goto L0a98;
        case 0x19:
            sndFXStart(0x6d, 0x64, 0x40);
            nextScreen = menu->back;
            Settings_Store();
            goto L0b87;
        case 0x1a:
        L0c49:;
            sndFXStart(0x18, 0x5f, 0x40);
            b |= 2;
            g_GameInfo.flags |= GAMEF_ENDING;
            goto L0b87;
        case 0x1b:
            sndFXStart(0x18, 0x5f, 0x40);
            HighScores_InitDefaults();
            nextScreen = menu->back;
            goto L0b87;
        default:
            FE_ASSERT(0, "FALSE", "title.c", 0x619);
            goto L127b;
        }
    L0b87:;                                            // switch to screen `nextScreen`: new backdrop name
        if (g_KeepBackdrop == 0)
            bgIndex = (u8)(((u32)bgIndex + (crt_rand() & 3) + 1) % 7);
        crt_sprintf(name, "back%d", (s32)bgIndex + 1);
        if (nextScreen == 0)
            crt_strcpy(name, "title");
        if (b & 2)
            crt_strcpy(name, "black");
        if (g_KeepBackdrop == 0)
            Backdrop_ReloadMasked(g_TitleSheetBackdrop, name);
        state = 1;
        goto L127b;
    L0d7f:;                                                // option row (kind 5): toggle its flag bit
        {
            u16 row = (u16)menu->value[menu->selected];
            if (TR_TBL5(row)->global != 1)
                g_PlayerCtrlFlags[a] ^= 1u << (u8)(TR_TBL5(row)->bit & 0xff);
            else
                g_GameInfo.flags ^= 1u << (u8)(TR_TBL5(row)->bit & 0xff);
        }
        sndFXStart(0x6a, 0x64, 0x40);
        Menu_SetItemStates(menu, a);
        menu->shadow = 4.99f;
        Settings_ApplyAudio();
    L127b:;
        changed = (menuT < TR_F(prevMenuT) || menuT > TR_F(prevMenuT));
        Menu_Update(menu, dt, menuT, (s8)changed, 1);
        goto L372b;

        // ---- state 1: the menu fades in (menu timer counts down), then the star field starts ----
    L12c3:;
        if (menuT > 0.0f) {
            s = (double)menuT - (double)dt;
            menuT = (f32)s;
            if (!(s >= 0.0))
                TR_BITS(menuT) = 0;
            Menu_Update(menu, dt, menuT, 1, 1);
            goto L372b;
        }
        {
            u8 clr;
            if ((Frontend_ClearByte(&clr) & 0xff) == 0 && g_KeepBackdrop == 0)
                goto L372b;
        }
        {
            Backdrop* g1 = g_TitleSheetBackdrop;
            Backdrop* g2 = g_TitleBackdrop;
            u32 r = (u32)crt_rand() & 3;
            Star_Init(star, r, g2, g1);
        }
        if (b & 2)
            sndSeqVolume(0, 0x1f4, g_TitleSongSeq, 1);
        state = 2;
        goto L372b;

        // ---- state 2: star field; when it ends go to the screen picked in `nextScreen` ----
    L1387:;
        if (!(Star_Update(star, dt) & 0xff) && g_KeepBackdrop == 0)
            goto L372b;
        if (b & 2) {
            quit = 1;
            goto L372b;
        }
        g_KeepBackdrop = 0;
        switch (nextScreen) {
        case 0:
            TR_BITS(lb8) = 0x41ba2c71;
            state = 0;
            break;
        case 1:
            SaveSlots_Load();
            TR_VB(&g_CardScroll) = 0;
            state = 6;
            break;
        case 4:
            passState = Passcode_Reset();
            TR_VB(&g_HsFade) = 0;
            TR_VB(&g_HsFadeSpeed) = 0x3f800000;
            passLeave = 0;
            if (passLeaveFlag != 0) {
                b |= 2;
                passLeaveFlag = 0;
            }
            state = 0xf;
            break;
        case 5:
            TR_BITS(carVel) = 0;
            TR_BITS(carPos) = TR_BITS(carVel);
            TR_BITS(logoFade) = TR_BITS(carPos);
            ControlDiagram_SetLabels(noop3, g_GameInfo.controlScheme);
            state = 4;
            break;
        case 7:
            sndFXStart(0x7b, 0x3c, 0x40);
            TitleText_Start(g_TitleText, 0.140000001f, -2.70000005f);
            TR_BITS(passFade) = 0;
            codeLen = 0;
            state = 0xd;
            break;
        case 8:
            leaveToMenu = 0;
            infoStage = 0;
            state = 5;
            break;
        default:
            state = 0;
            break;
        }
        Menu_Reset(menu);
        Menu_Build(nextScreen, a, b);
        TR_BITS(menuT) = 0;
        goto L372b;

        // ---- state 3: fade out to the game ----
    L1552:;
        s = (double)menuT - (double)dt;
        menuT = (f32)s;
        if (!(s >= 0.0)) {
            TR_BITS(menuT) = 0;
            if (Fade_Update(g_FrontendPool2, &g_TitleView, dt) & 0xff)
                quit = 1;
        }
        Menu_Update(menu, dt, menuT, 1, 1);
        goto L372b;

        // ---- state 4: title carousel (g_GameInfo.controlScheme = picked entry 0..3) ----
    L15b0:;
        if (carVel < 0.0f || carVel > 0.0f) {              // moving
            s = (double)carVel * (double)dt + (double)carPos;
            carPos = (f32)s;
            if (!(s > 0.0)) {
                TR_BITS(carVel) = 0;
                TR_BITS(carPos) = TR_BITS(carVel);
            } else if (carPos >= 1.0f) {
                TR_BITS(carVel) = 0;
                TR_BITS(carPos) = TR_BITS(carVel);
            }
            if (carTitleSet == 0) {
                if ((carPos > 0.5f && carVel > 0.0f) || (!(carPos >= 0.5f) && !(carVel >= 0.0f))) {
                    Frontend_FormatTitle(g_MenuText);
                    menu->title = g_MenuText;
                    Font_SetText(5, (char*)menu->title, 9, (s16)(menu->pos[8][0] - 0x140),
                                 (s16)(-0x48 - (s32)(menu->count * 0x24) / 2 + menu->yBase + menu->pos[8][1]));
                    menu->shadow = 0.0f;
                    ControlDiagram_SetLabels(noop3, g_GameInfo.controlScheme);
                    carTitleSet = 1;
                }
            }
        }
        if (!(carVel < 0.0f || carVel > 0.0f)) {           // at rest (or NaN): left / right pick
            if (Input_GetMenuKeys(a) & MENUKEYS_LEFT) {
                g_GameInfo.controlScheme = (g_GameInfo.controlScheme == 0) ? 3 : (u8)(g_GameInfo.controlScheme - 1);
                sndFXStart(0x7b, 0x41, 0x40);
                TR_BITS(carPos) = 0x3f800000;
                TR_BITS(carVel) = 0xbf800000;
                carTitleSet = 0;
            }
            if (Input_GetMenuKeys(a) & MENUKEYS_RIGHT) {
                g_GameInfo.controlScheme = (g_GameInfo.controlScheme == 3) ? 0 : (u8)(g_GameInfo.controlScheme + 1);
                sndFXStart(0x7b, 0x41, 0x40);
                TR_BITS(carVel) = 0x3f800000;
                carTitleSet = 0;
            }
        }
        goto L0729;

        // ---- state 5: info screen (backdrop with a briefing text) ----
    L17f0:;
        layer = Backdrop_GetLayer(g_TitlePanelBackdrop);
        Shadow_Update(g_FrontendPool, g_FrontendPool, g_TitlePanelBackdrop, 0.0f);
        FontGlow_Update(g_TitleInfoGlow, dt);
        if (infoStage >= 2) {
            Font_SetText(8, (char*)TextRes_GetString(0xad), 1, (s16)-0x140, 0xd2);
            Font_SetLayerColour(8, 1, g_TitlePale);
            Font_CentreLayer(8, 1, 1.0f);
            if (infoStage == 4)
                tF = (f32)(1.0 - (double)infoFade);
            else
                tF = infoFade;
            Font_SetLayerAlpha(8, 1, (s8)TR_FTOL((double)tF * (double)254.0f));
        }
        switch (infoStage) {
        case 0: {
            const BiographyDef* row = &g_BiographyDefs[(s8)*(u8*)&g_BiographyPage];
            layer = Backdrop_GetLayer(g_TitlePanelBackdrop);
            layer->cols = (u16)((s32)row->width / 64);
            layer->rows = (u16)((s32)row->height / 32);
            g_TitlePanelBackdrop->shadow.w = row->width;
            g_TitlePanelBackdrop->shadow.h = row->height;
            Backdrop_CopyTileIds(g_TitlePanelBackdrop, g_TitleSheetBackdrop, 0);
            Backdrop_ReloadMasked(g_TitlePanelBackdrop, (char*)RE_IMAGE_PTR(row->picture));
            Backdrop_SetPosition(g_TitlePanelBackdrop, (s16)(row->x - 0x140), (s16)(row->y - 0xf0));
            sndSeqVolume(0x3c, 0x1f4, g_TitleSongSeq, 0);
            infoStage = 1;
            break;
        }
        case 1: {
            u8 clr;
            if (Frontend_ClearByte(&clr) & 0xff) {
                const BiographyDef* row = &g_BiographyDefs[(s8)*(u8*)&g_BiographyPage];
                g_TitleSpeechQueue = SpeechQueue_Create((s16*)row->speech, 0.7f, 0x7d);
                Font_SetLayoutMode(0xd, 0, 0x221);
                FontGlow_Start(g_TitleInfoGlow, (char*)TextRes_GetString(row->text), 8);
                Font_SetLayoutMode(2, 0x280, 0);
                LayerPool_SetVisible(g_FrontendPool, layer, 1);
                layer->flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
                layer->rgba[3] = 0;
                TR_BITS(infoFade) = 0;
                infoStage = 2;
            }
            break;
        }
        case 2:
            s = (double)infoFade + (double)dt;
            infoFade = (f32)s;
            if (s > 1.0)
                TR_BITS(infoFade) = 0x3f800000;
            layer->rgba[3] = (u8)TR_FTOL((double)infoFade * (double)255.0f);
            if (TR_BITS(infoFade) == 0x3f800000) {
                layer->flags &= ~(HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR);
                infoKey = 0;
                infoStage = 3;
            }
            break;
        case 3:
            if (Input_GetMenuKeys(a) & MENUKEY_CANCEL)
                infoKey = 6;
            switch (infoKey) {
            case 6:
                leaveToMenu = 1;
                infoKey = 0;
                g_BiographyTurning = 0;
                sndFXStart(0x6d, 0x64, 0x40);
                if (b & 0x10)
                    b |= 2;
                goto L1c73;
            case 8:
                g_KeepBackdrop = 1;
                g_BiographyTurning = 1;
                g_MenuLastItem = 2;
                g_BiographyPage++;
                sndFXStart(0x18, 0x6e, 0x40);
                goto L1c73;
            case 7:
                g_KeepBackdrop = 1;
                g_BiographyTurning = 1;
                g_MenuLastItem = 0;
                g_BiographyPage--;
                sndFXStart(0x18, 0x6e, 0x40);
            L1c73:;
                FontGlow_StartErase(g_TitleInfoGlow);
                layer->flags |= HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
                if (g_TitleSpeechQueue != NULL)
                    Scroller_RequestStop(g_TitleSpeechQueue);
                TR_BITS(infoFade) = 0;
                infoStage = 4;
                infoKey = 0;
                break;
            default:
                break;
            }
            Input_ClearMenuBits(a, 0x4000);
            goto L0729;
        case 4:
            s = (double)infoFade + (double)dt;
            infoFade = (f32)s;
            if (s > 1.0)
                TR_BITS(infoFade) = 0x3f800000;
            layer->rgba[3] = (u8)TR_FTOL((1.0 - (double)infoFade) * (double)255.0f);
            if (TR_BITS(infoFade) == 0x3f800000 && (FontGlow_IsIdle(g_TitleInfoGlow) & 0xff)) {
                LayerPool_SetVisible(g_FrontendPool, layer, 0);
                if (leaveToMenu != 0)
                    nextScreen = menu->back;
                goto L0b87;
            }
            break;
        default:
            break;
        }
        goto L372b;

        // ---- state 6: pilot slots (three cards, left / right scroll) ----
    L1d7f:;
        SaveSlots_UpdateScroll(menu, dt);
        if (!(TR_VF(&g_CardSpeed) < 0.0f || TR_VF(&g_CardSpeed) > 0.0f)) {
            if (Input_GetMenuKeys(a) & MENUKEYS_RIGHT) {
                sndFXStart(0x17, 0x7f, 0x40);
                TR_VF(&g_CardScroll) = (f32)(1.0 - (double)dt);
                TR_VB(&g_CardSpeed) = 0xbf800000;
                g_CardTurn--;
                if ((s8)g_CardTurn < 0)
                    g_CardTurn = 2;
                g_CardTextsSet = 0;
            }
            if (Input_GetMenuKeys(a) & MENUKEYS_LEFT) {
                sndFXStart(0x17, 0x7f, 0x40);
                TR_VB(&g_CardSpeed) = 0x3f800000;
                g_CardTurn++;
                if ((s8)g_CardTurn == 3)
                    g_CardTurn = 0;
                g_CardTextsSet = 0;
            }
        }
        {
            volatile f32 fm = (f32)crt_fmod((double)TR_VF(&g_CardScroll), 1.0);
            f32 ss = Math_SmoothStep(fm);
            s32 cur = (s8)g_CardTurn;
            SaveSlots_Update((f32)((double)ss / (double)3.0f + (double)cur / (double)3.0f));
        }
        Input_ClearMenuBits(a, 0xc00300);
        if ((TR_VF(&g_CardScroll) < 0.0f || TR_VF(&g_CardScroll) > 0.0f) && TR_VB(&g_CardScroll) != 0x3f800000) {
            Input_ClearMenuBits(a, 0x9000);
            Input_ClearMenuBits(a, 0xf00);
            Input_ClearMenuBits(a, 0xf00000);
        }
        if (Slot[0].isLoaded == 0 || Slot[1].isLoaded == 0 || Slot[2].isLoaded == 0) {
            Input_ClearMenuBits(a, 0x4000);
            goto L0729;
        }
        if (Input_GetMenuKeys(a) & MENUKEY_CANCEL) {
            sndFXStart(0x6d, 0x64, 0x40);
            TR_BITS(slotFade) = 0x3f800000;
            slotOpened = 0;
            state = 0xa;
            goto L372b;
        }
        goto L0729;

        // ---- state 7: new pilot: slide the card in, then the name letter wheel ----
    L1f92:;
        if (TR_VF(&g_SlotFade) > 0.0f) {
            s = (double)TR_VF(&g_SlotFade) - (double)dt;
            TR_VF(&g_SlotFade) = (f32)s;
            if (!(s >= 0.0))
                TR_VB(&g_SlotFade) = 0;
        }
        if (TR_VF(&g_SlotFade) >= 0.5f)
            tF = TR_VF(&g_SlotFade);
        else
            tF = 0.5f;
        yF = tF;                                           // l10c
        yF = (f32)(((double)yF - (double)0.5f) * (double)2.0f);
        SaveSlots_SetColours(yF, 1, 1, 0, 0);
        layer = Backdrop_GetLayer(TR_SLOT_BD((s8)g_CardSel));
        switch (newStage) {
        case 0:
            layer->flags |= HALBMP_TRANSLUCENT;
            layer->rgba[3] = (u8)TR_FTOL((double)TR_VF(&g_SlotFade) * (double)255.0f);
            if (!(TR_VF(&g_SlotFade) < 0.0f || TR_VF(&g_SlotFade) > 0.0f)) {
                LayerPool_SetVisible(g_FrontendPool, layer, 0);
                SaveSlots_Select(g_CardSel, "level0");
                newStage = 1;
            }
            break;
        case 1:
            if (SLOT((s8)g_CardSel)->isLoaded != 0 &&
                !(SLOT((s8)g_CardSel)->fade < 1.0f || SLOT((s8)g_CardSel)->fade > 1.0f))
                newStage = 2;
            break;
        case 2:
            if (nameLen == 3) {
                Menu_SetupConfirm(menu, 0, 1);
                Menu_Update(menu, dt, menuT, 0, 1);
                Menu_SetPending(menu, TextRes_GetString(0xa8));
                state = 8;
            }
            break;
        }
        if (TR_VF(&g_SlotFade) > 0.0f)
            goto L372b;
        s = (double)TR_VF(&g_LettersIn) + (double)dt;
        TR_VF(&g_LettersIn) = (f32)s;
        if (s > 1.0)
            TR_VB(&g_LettersIn) = 0x3f800000;
        letter = (u8)TitleText_Update(&g_TitleView, g_TitleText, a, Math_SmoothStep(TR_VF(&g_LettersIn)), dt, 1, (s16)state, 1);
        if (g_TitleText->speed < 0.0f || g_TitleText->speed > 0.0f)
            goto L372b;
        if (Input_GetMenuKeys(a) & MENUKEYS_SELECT) {
            if (nameLen < 3) {
                ((char*)menu->items[0])[nameLen] = g_WheelLetters[letter];
                nameLen++;
                sndFXStart(0x31, 0x50, 0x40);
                Menu_ShowItems(menu, 1, 0);
            } else {
                sndFXStart(0x19, 0x64, 0x40);
            }
        }
        if (Input_GetMenuKeys(a) & MENUKEY_CANCEL) {
            if (nameLen > 0) {
                sndFXStart(0x7c, 0x7f, 0x40);
                nameLen--;
                ((char*)menu->items[0])[nameLen] = 0x2d;
                Menu_ShowItems(menu, 1, 0);
            } else {
                sndFXStart(0x19, 0x64, 0x40);
            }
        }
        goto L372b;

        // ---- state 8: name entered, the letter wheel fades out ----
    L2333:;
        if (TR_VF(&g_SlotFade) >= 1.0f)
            goto L0729;
        s = (double)TR_VF(&g_SlotFade) + (double)dt;
        TR_VF(&g_SlotFade) = (f32)s;
        if (s > 1.0)
            TR_VB(&g_SlotFade) = 0x3f800000;
        {
            f32 arg = (f32)(1.0 - (double)TR_VF(&g_SlotFade));
            TitleText_Update(&g_TitleView, g_TitleText, a, Math_SmoothStep(arg), dt, 0, (s16)state, 0);
        }
        SaveSlots_SetColours(TR_VF(&g_SlotFade), 0, 1, 0, 0);
        goto L372b;

        // ---- state 9: erase pilot: fade the card, then the difficulty rows ----
    L23ce:;
        layer = Backdrop_GetLayer(TR_SLOT_BD((s8)g_CardSel));
        switch (eraseStage) {
        case 1:
            s = (double)dt * (double)2.0f + (double)eraseFade;
            eraseFade = (f32)s;
            if (s > 1.0) {
                TR_BITS(eraseFade) = 0x3f800000;
                SaveSlots_Select(g_CardSel, "empty");
                eraseStage = 2;
            }
            break;
        case 2:
            if (SLOT((s8)g_CardSel)->isLoaded != 0 &&
                !(SLOT((s8)g_CardSel)->fade < 1.0f || SLOT((s8)g_CardSel)->fade > 1.0f))
                eraseStage = 3;
            break;
        }
        if (TR_VF(&g_SlotFade) > 0.0f) {
            s = (double)TR_VF(&g_SlotFade) - (double)dt;
            TR_VF(&g_SlotFade) = (f32)s;
            if (!(s >= 0.0))
                TR_VB(&g_SlotFade) = 0;
            if (TR_VF(&g_SlotFade) > 0.5f)
                tF = (f32)(1.0 - (double)TR_VF(&g_SlotFade));
            else
                tF = TR_VF(&g_SlotFade);
            yF = tF;
            yF = (f32)(1.0 - (double)yF * (double)2.0f);
            for (u16 i = (g_SlotFromErase != 0) ? 2 : 0; i < 5; i++)
                Font_SetLayerAlpha(5, i, (s8)TR_FTOL((double)yF * (double)254.0f));
            SaveSlots_SetColours((f32)(1.0 - (double)TR_VF(&g_SlotFade)), 1, 0, 0, 0);
            layer = Font_GetLayer(5, menu->selected);
            Font_SetLayerAlpha(5, 8, (s8)TR_FTOL((double)85.0f * (double)menuT * ((double)layer->rgba[3] / (double)255.0f)));
            if (TR_VF(&g_SlotFade) < 0.5f && g_SlotMenuSet == 0) {
                Menu_SetupDifficulty(menu);
                Menu_Update(menu, dt, menuT, 0, 1);
                g_SlotMenuSet = 1;
            }
        }
        if (TR_VF(&g_SlotFade) < 0.0f || TR_VF(&g_SlotFade) > 0.0f)
            goto L372b;
        if (eraseStage == 0 || eraseStage == 3) {
            g_SlotFromErase = 0;
            eraseStage = 0;
            state = (g_PilotErased != 0 ? 6 : 0) + 6;
            g_PilotErased = 0;
        }
        goto L372b;

        // ---- state 0xa: the picked pilot card fades out, then the game fades out (or back to the menu) ----
    L26b4:;
        s = (double)slotFade - (double)dt * (double)3.0f;
        slotFade = (f32)s;
        if (!(s >= 0.0))
            TR_BITS(slotFade) = 0;
        SaveSlots_SetColours(slotFade, 1, 0, 1, slotUsed == 0);
        if (slotFade < 0.0f || slotFade > 0.0f)
            goto L372b;
        if (slotOpened == 0) {
            menu->back = 0;
            goto L0a98;
        }
        goto L0d35;

        // ---- state 0xb: erase confirmation ----
    L2730:;
        {
            u16 r = Title_StepConfirm(0, (u16)state, dt, menu, menuT, a);
            if (r == 0xffff)
                goto L0729;
            state = r;
        }
        goto L372b;

        // ---- state 0xc: after erase ----
    L2787:;
        switch (g_EraseStage) {
        case 0:
            s = (double)TR_VF(&g_EraseFade) + (double)dt * (double)2.0;
            TR_VF(&g_EraseFade) = (f32)s;
            if (s > 1.0)
                TR_VB(&g_EraseFade) = 0x3f800000;
            layer = Backdrop_GetLayer(TR_SLOT_BD((s8)g_CardSel));
            layer->flags |= HALBMP_TRANSLUCENT;
            layer->rgba[3] = (u8)TR_FTOL((1.0 - (double)TR_VF(&g_EraseFade)) * (double)255.0f);
            if (TR_VB(&g_EraseFade) == 0x3f800000) {
                SaveSlots_Select(g_CardSel, "empty");
                g_EraseStage = 1;
            }
            break;
        case 1:
            if (SLOT((s8)g_CardSel)->isLoaded != 0 &&
                !(SLOT((s8)g_CardSel)->fade < 1.0f || SLOT((s8)g_CardSel)->fade > 1.0f))
                state = 6;
            break;
        }
        goto L372b;

        // ---- state 0xd: passcode letter entry (name wheel) ----
    L2899:;
        s = (double)passFade + (double)dt;
        passFade = (f32)s;
        if (s > 1.0)
            TR_BITS(passFade) = 0x3f800000;
        if (menu->selected == 0) {
            letter = (u8)TitleText_Update(&g_TitleView, g_TitleText, a, Math_SmoothStep(passFade), dt, 1, (s16)state, 1);
            if (!(g_TitleText->speed < 0.0f || g_TitleText->speed > 0.0f)) {
                if (Input_GetMenuKeys(a) & MENUKEYS_SELECT) {
                    if (codeLen < 8) {
                        ((char*)menu->items[0])[codeLen] = g_WheelLetters[letter];
                        codeLen++;
                        sndFXStart(0x31, 0x50, 0x40);
                        Menu_ShowItems(menu, 1, 0);
                    } else {
                        sndFXStart(0x19, 0x64, 0x40);
                    }
                }
                if (Input_GetMenuKeys(a) & MENUKEY_CANCEL) {
                    if (codeLen > 0) {
                        sndFXStart(0x7c, 0x7f, 0x40);
                        codeLen--;
                        ((char*)menu->items[0])[codeLen] = 0x2d;
                        Menu_ShowItems(menu, 1, 0);
                    } else {
                        sndFXStart(0x19, 0x64, 0x40);
                    }
                }
            }
            Input_ClearMenuBits(a, 0xc04300);
        } else {
            Input_ClearMenuBits(a, 0xc00300);
            TitleText_Update(&g_TitleView, g_TitleText, a, Math_SmoothStep(passFade), dt, 0, (s16)state, 0);
            g_TitleText->time = 0.0f;
        }
        goto L0729;

        // ---- state 0xe: passcode text fades out, back to the previous screen ----
    L2a8e:;
        s = (double)passFade - (double)dt;
        passFade = (f32)s;
        if (!(s >= 0.0))
            TR_BITS(passFade) = 0;
        TitleText_Update(&g_TitleView, g_TitleText, a, Math_SmoothStep(passFade), dt, 0, (s16)state, 0);
        if (passFade < 0.0f || passFade > 0.0f)
            goto L372b;
        nextScreen = menu->back;
        goto L0b87;

        // ---- state 0xf: passcode screen ----
    L2b04:;
        s = (double)TR_VF(&g_HsFadeSpeed) * (double)dt + (double)TR_VF(&g_HsFade);
        TR_VF(&g_HsFade) = (f32)s;
        if (s > 1.0)
            TR_VB(&g_HsFade) = 0x3f800000;
        if (!(TR_VF(&g_HsFade) >= 0.0f))
            TR_VB(&g_HsFade) = 0;
        {
            HighScoreRecord* table = HighScores_GetTable();
            u8 full = (TR_BITS(menuT) == 0x3f800000);
            Passcode_Screen(table, passState, a, dt, TR_VF(&g_HsFade), (s8)full);
        }
        if (passState->phase != 2)
            goto L372b;
        if (TR_BITS(menuT) == 0x3f800000 && (Input_GetMenuKeys(a) & MENUKEYS_SKIP)) {
            if (TR_VB(&g_HsFade) == 0x3f800000) {
                TR_VB(&g_HsFadeSpeed) = 0xbf800000;
                sndFXStart(0x6d, 0x64, 0x40);
            }
            if (menu->selected == 0) {
                if (b & 2) {
                    passLeaveFlag = 1;
                    b &= 0xfd;
                }
                passLeave = 1;
            }
        }
        if (!(TR_VF(&g_HsFade) < 0.0f || TR_VF(&g_HsFade) > 0.0f) && !(TR_VF(&g_HsFadeSpeed) >= 0.0f)) {
            if (passLeave == 0) {
                LayerPool_SetVisible(g_FrontendPool, Backdrop_GetLayer(g_HsCursor), 0);
                nextScreen = menu->back;
            } else {
                LayerPool_SetVisible(g_FrontendPool, Backdrop_GetLayer(g_HsCursor), 0);
                nextScreen = 0xa;
            }
            goto L0b87;
        }
        Input_ClearMenuBits(a, 0x30dc00);
        if (!(TR_VF(&g_HsFadeSpeed) >= 0.0f))
            TR_BITS(menuT) = TR_VB(&g_HsFade);
        goto L0729;

        // ---- state 0x10: option reset: the option row fades to the highlight colour, a confirm submenu follows ----
    L2cf4:;
        switch (optStage) {
        case 0: {
            u8 rgba[4];
            s = (double)optFade + (double)dt;
            optFade = (f32)s;
            if (s > 1.0)
                TR_BITS(optFade) = 0x3f800000;
            Menu_Update(menu, dt, (f32)(1.0 - (double)optFade), 1, 0);
            rgba[0] = (u8)TR_FTOL((double)(s32)(savedRgba & 0xff) * (1.0 - (double)optFade) + (double)(s32)g_TitleGold[0] * (double)optFade);
            rgba[1] = (u8)TR_FTOL((double)(s32)((savedRgba >> 8) & 0xff) * (1.0 - (double)optFade) + (double)(s32)g_TitleGold[1] * (double)optFade);
            rgba[2] = (u8)TR_FTOL((double)(s32)((savedRgba >> 16) & 0xff) * (1.0 - (double)optFade) + (double)(s32)g_TitleGold[2] * (double)optFade);
            rgba[3] = (u8)TR_FTOL((double)(s32)((savedRgba >> 24) & 0xff) * (1.0 - (double)optFade) + (double)(s32)g_TitleGold[3] * (double)optFade);
            Font_SetLayerColour(5, optItem, rgba);
            Font_SetLayerAlpha(5, optItem, (s8)rgba[3]);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 9, 0xfe);
            if (TR_BITS(optFade) == 0x3f800000) {
                menuCopy = Menu_Setup(menu);
                menu->mask |= (u16)(1u << (optItem & 31));
                menu->kind[optItem] = 0;
                optStage = 1;
            }
            break;
        }
        case 1:
            s = (double)optFade - (double)dt;
            optFade = (f32)s;
            if (!(s >= 0.0))
                TR_BITS(optFade) = 0;
            Menu_Update(menu, dt, (f32)(1.0 - (double)optFade), 1, 0);
            Font_SetLayerAlpha(5, optItem, (s8)0xfe);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 9, 0xfe);
            if (!(optFade < 0.0f || optFade > 0.0f)) {
                TR_BITS(optFade) = 0;
                optStage = 2;
            }
            break;
        case 2:
            goto L0729;
        case 3:
            s = (double)optFade + (double)dt;
            optFade = (f32)s;
            if (s > 1.0)
                TR_BITS(optFade) = 0x3f800000;
            Menu_Update(menu, dt, (f32)(1.0 - (double)optFade), 1, 0);
            Font_SetLayerAlpha(5, optItem, (s8)0xfe);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 9, 0xfe);
            if (TR_BITS(optFade) == 0x3f800000) {
                *menu = *menuCopy;
                Menu_ShowItems(menu, menu->mask, 0);
                Menu_SetItemStates(menu, a);
                TR_BITS(optFade) = 0;
                optStage = 4;
            }
            break;
        case 4:
            s = (double)optFade + (double)dt;
            optFade = (f32)s;
            if (s > 1.0)
                TR_BITS(optFade) = 0x3f800000;
            Menu_Update(menu, dt, optFade, 1, 0);
            Font_SetLayerAlpha(5, optItem, (s8)0xfe);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 9, 0xfe);
            if (TR_BITS(optFade) == 0x3f800000) {
                menu->phase = 0.0f;
                state = 0;
            }
            break;
        default:
            break;
        }
        goto L372b;

        // ---- state 0x11: volume sliders (volIdx 0 music, 1 effects, 2 speech) ----
    L3180:;
        {
            u8* vol = g_GameInfo.volume;
            yF = (f32)(s32)((s32)menu->selected * 0x24 - (s32)(menu->count * 0x24) / 2 + menu->yBase +
                            menu->pos[menu->selected][1] + 7);
            switch (volStage) {
            case 0:
                TR_BITS(volFade) = 0;
                lastMusicVol = vol[1];
                lastSpeechVol = vol[2];
                Font_SetText(8, (char*)TextRes_GetString(0xba), 1, (s16)-0x195, (s16)TR_FTOL((double)yF + (double)2.0f));
                Font_SetText(8, (char*)TextRes_GetString(0xbb), 2, (s16)-0xe8, (s16)TR_FTOL((double)yF + (double)2.0f));
                Font_SetLayerColour(8, 1, g_TitlePale);
                Font_CentreLayer(8, 1, 1.0f);
                Font_SetLayerColour(8, 2, g_TitlePale);
                Font_CentreLayer(8, 2, 1.0f);
                volStage = 1;
                // fall through
            case 1:
                s = (double)dt * (double)3.0f + (double)volFade;
                volFade = (f32)s;
                if (s > 1.0)
                    TR_BITS(volFade) = 0x3f800000;
                Slider_Update(g_FrontendPool, volFade, yF, vol[volIdx]);
                Font_SetLayerAlpha(5, menu->selected, (s8)TR_FTOL((1.0 - (double)volFade * (double)0.75f) * (double)254.0f));
                Font_SetLayerAlpha(8, 1, (s8)TR_FTOL((double)254.0f * (double)volFade));
                Font_SetLayerAlpha(8, 2, (s8)TR_FTOL((double)254.0f * (double)volFade));
                if (TR_BITS(volFade) == 0x3f800000)
                    volStage = 2;
                break;
            case 2:
                if (lastMusicVol != vol[1]) {
                    if (!(Input_ReadPlayer(a) & 0xc00300)) {
                        u32 r = (u32)crt_rand();
                        sndFXStart((r & 1) ? 0x1a : 0xb, 0x7f, 0x40);
                        lastMusicVol = vol[1];
                    }
                }
                if (lastSpeechVol != vol[2]) {
                    if (!(Input_ReadPlayer(a) & 0xc00300) && g_TitleSpeechQueue == NULL) {
                        u32 r = (u32)crt_rand();
                        g_VolumeSpeech[0] = k_VolumeSpeechIds[r & 3];
                        g_TitleSpeechQueue = SpeechQueue_Create((s16*)g_VolumeSpeech, 0.7f, 0x7f);
                        lastSpeechVol = vol[2];
                    }
                }
                if (Input_ReadPlayer(a) & 0x800200) {
                    if (vol[volIdx] != 0) {
                        vol[volIdx]--;
                        Settings_ApplyAudio();
                    }
                }
                if (Input_ReadPlayer(a) & 0x400100) {
                    if (vol[volIdx] < 0x80) {
                        vol[volIdx]++;
                        Settings_ApplyAudio();
                    }
                }
                Slider_Update(g_FrontendPool, volFade, yF, vol[volIdx]);
                g_SpeechMuted = (vol[2] == 0);
                Menu_SetItemStates(menu, a);
                if (Input_GetMenuKeys(a) & MENUKEYS_SKIP) {
                    sndFXStart(0x18, 0x6e, 0x40);
                    TR_BITS(volFade) = 0;
                    volStage = 3;
                }
                break;
            case 3:
                s = (double)dt * (double)3.0f + (double)volFade;
                volFade = (f32)s;
                if (s > 1.0)
                    TR_BITS(volFade) = 0x3f800000;
                Slider_Update(g_FrontendPool, (f32)(1.0 - (double)volFade), yF, vol[volIdx]);
                Font_SetLayerAlpha(5, menu->selected, (s8)TR_FTOL((1.0 - (1.0 - (double)volFade) * (double)0.75f) * (double)254.0f));
                Font_SetLayerAlpha(8, 1, (s8)TR_FTOL((1.0 - (double)volFade) * (double)254.0f));
                Font_SetLayerAlpha(8, 2, (s8)TR_FTOL((1.0 - (double)volFade) * (double)254.0f));
                if (TR_BITS(volFade) == 0x3f800000)
                    state = 0;
                break;
            default:
                break;
            }
        }
        Input_ClearMenuBits(a, 0xd000);
        Input_ClearMenuBits(a, 0xc00300);
        Input_ClearMenuBits(a, 0x300c00);
        goto L0729;

        // ---- common end of a frame: slot cards, logos, shadows, speech, rendering ----
    L372b:;
        SaveSlots_Refresh(0, NULL, dt);
        Title_UpdateLogoFade(&g_TitleView, 1.0f);
        Slider_SetStyle(0);
        Menu_UpdatePending(menu, dt);
        layer = Backdrop_GetLayer(TR_SLOT_BD((s8)g_CardSel));
        if (LayerPool_GetVisible(g_FrontendPool, layer) & 0xff)
            Title_SetFontAlpha((f32)(((double)layer->rgba[3] / (double)255.0f) * (double)TR_VF(&g_CardTextFade)));
        for (u16 i = 0; i < 3; i++)
            Shadow_Update(g_FrontendPool, g_FrontendPool, TR_SLOT_BD(i), -2.0f);
        if (g_TitleSpeechQueue != NULL) {
            if ((SpeechQueue_Update(g_TitleSpeechQueue, dt) & 0xff) == 1) {
                sndSeqVolume(0x78, 0x1f4, g_TitleSongSeq, 0);
                g_TitleSpeechQueue = NULL;
            }
        }
        if (state == 2) {                                  // the star field model is drawn as an object of the view
            HalNode* node = &star->mesh->node;
            hal_MtxSetScale(&node->local, TR_F(0x3e8888d7), TR_F(0x3e086e51), 1.0f);
            hal_MtxAddTranslation(&node->local, TR_F(0xbadc3372), TR_F(0xba54562e), TR_F(0x401a826b));
            node->next = g_TitleView.root;
            if (node->next != NULL)
                node->next->prev = node;
            node->prev = NULL;
            g_TitleView.root = node;
        }
        if (!(b & 2) || !(lb8 >= 0.0f)) {
            layer = Backdrop_GetLayer(g_TitleLogoBackdrop);
            layer->rgba[3] = (u8)TR_FTOL((double)menuT * (double)255.0f);
            LayerPool_SetVisible(g_FrontendPool, layer, menu->screen == 0);
            LogoShadowLayer.rgba[3] = (u8)TR_FTOL((double)menuT * (double)128.0f);
            LayerPool_SetVisible(g_FrontendPool, &LogoShadowLayer, menu->screen == 0);
            layer = Backdrop_GetLayer(SkywalkerHead);
            layer->rgba[3] = (u8)TR_FTOL((double)menuT * (double)255.0f);
            LayerPool_SetVisible(g_FrontendPool, layer, menu->screen == 0);
            Title_UpdateTransition(menu, menuT);
        }
        if (state == 4) {
            s = (double)logoFade + (double)dt;
            logoFade = (f32)s;
            if (s > 1.0)
                TR_BITS(logoFade) = 0x3f800000;
        } else {
            s = (double)logoFade - (double)dt;
            logoFade = (f32)s;
            if (!(s >= 0.0))
                TR_BITS(logoFade) = 0;
        }
        if (carPos > 0.5f)
            tF = (f32)(1.0 - (double)carPos);
        else
            tF = carPos;
        yF = tF;                                           // l10c
        if (logoFade > 0.025f) {
            Title_CreateLayer(&g_TitleView, logoFade, TR_F(TR_VB(&g_FrontendTimer)), carPos);
            ControlDiagram_Draw(&g_TitleView, noop3, (1.0f - yF * 2.0f) * logoFade);
        }
        if (quit == 1)
            goto L3bbe;
        g_TitleView.bitmaps = LayerPool_BuildDrawList(g_FrontendPool2);
        g_TitleView.backBitmaps = LayerPool_BuildDrawList(g_FrontendPool);
        hal_RenderView(&g_TitleView);
        if (g_TitleLogoNodes != NULL) {
            hal_FinishView();
            g_TitleView.bitmaps = NULL;
            g_TitleView.backBitmaps = NULL;
            g_TitleView.root = g_TitleLogoNodes;
            hal_RenderView(&g_TitleView);
        }
        hal_FinishView();
        g_TitleView.bitmaps = LayerPool_BuildDrawList(g_HsHiddenPool);
        g_TitleView.backBitmaps = NULL;
        g_TitleView.root = NULL;
        hal_RenderView(&g_TitleView);
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_ScreenshotKey();
    }
L3bbe:;
    Title_Shutdown(1);
    hal_BackendEndScene();
    Fade_End(g_FrontendPool2, &g_TitleView);
    sndSilence();
    while (!(sndIsIdle() & 0xff))
        ;
    snd_HwCallLocked();
}
RE_HOOK(0x0044AEA0, Title_Run);

RE_VAR_DATA(0x005F2B28, 0x10, u16*[4], g_ControlSchemes,
{
    (u16*)RE_ADDR(0x005FB440), (u16*)RE_ADDR(0x005FB3B0), (u16*)RE_ADDR(0x005FB3F8), (u16*)RE_ADDR(0x005FB488),
});
