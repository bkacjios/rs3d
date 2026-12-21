// frontend/title.c: title screen, save slots, menus, tally, credits, ending. Only the small
// helpers are ported so far; Title_Run, Tally_Run, Credits_Run, Ending_Run are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\title.c.
#include "frontend/common.h"
#include "frontend/fonts.h"
#include <stdio.h>
#include <stddef.h>

// Title_Run (0044aea0, below) calls these same-file functions; the original calls them, so they must not be inlined or analysed (noipa)
// (the differential test stubs every callee).
typedef struct ControlButton ControlButton;
__attribute__((noipa)) u32 __cdecl ControlDiagram_Create(void);
__attribute__((noipa)) void __cdecl Frontend_FormatTitle(char* buf);
__attribute__((noipa)) void __cdecl Menu_Reset(Menu* m);
__attribute__((noipa)) void __cdecl Menu_SetItemStates(Menu* m, u32 player);
__attribute__((noipa)) void __cdecl Menu_SetPending(Menu* m, u32 v);
__attribute__((noipa)) void* __cdecl Menu_Setup(Menu* def);
__attribute__((noipa)) void __cdecl Menu_SetupConfirm(Menu* m, u8 a, s8 b);
__attribute__((noipa)) void __cdecl Menu_SetupDifficulty(Menu* m);
__attribute__((noipa)) void __cdecl Menu_ShowItems(Menu* m, u32 mask, u8 visible);
__attribute__((noipa)) void __cdecl Menu_Update(Menu* m, f32 a, f32 b, s8 c, s8 d);
__attribute__((noipa)) void __cdecl Menu_UpdatePending(Menu* m, f32 dt);
__attribute__((noipa)) void* __cdecl Passcode_Reset(void);
__attribute__((noipa)) void __cdecl Passcode_Screen(s32 tableBase, u8* st, u32 player, f32 dt, f32 fade, s8 keys);
__attribute__((noipa)) void __cdecl Passcode_Submit(const char* code);
__attribute__((noipa)) void __cdecl SaveSlots_Clear(void);
__attribute__((noipa)) void __cdecl SaveSlots_Load(void);
__attribute__((noipa)) void __cdecl SaveSlots_Refresh(u32 slot, s32 arg, f32 t);
__attribute__((noipa)) void __cdecl SaveSlots_Select(u8 slot, s32 arg);
__attribute__((noipa)) void __cdecl SaveSlots_SetColours(f32 a, u8 b, u8 c, u8 d, u8 e);
__attribute__((noipa)) void __cdecl SaveSlots_Update(f32 dt);
__attribute__((noipa)) void __cdecl SaveSlots_UpdateScroll(u32 a, f32 dt);
__attribute__((noipa)) void __cdecl Slider_Create(LayerPool* pool, u32 priority);
__attribute__((noipa)) void __cdecl Slider_SetStyle(s8 style);
__attribute__((noipa)) void __cdecl Slider_Update(LayerPool* pool, f32 v, f32 y, u8 max);
__attribute__((noipa)) void* __cdecl Star_Alloc(void);
__attribute__((noipa)) void __cdecl Star_Init(u32* s, u32 a, u32 b, u32 c);
__attribute__((noipa)) bool __cdecl Star_Update(f32* s, f32 dt);
__attribute__((noipa)) void __cdecl Title_CreateLayer(u8** list, f32 b, f32 c, f32 d);
__attribute__((noipa)) void __cdecl Title_CreateLogo(void);
__attribute__((noipa)) void __cdecl Title_InitGoldMedals(void);
__attribute__((noipa)) u32 __cdecl ControlDiagram_SetLabels(ControlButton* buttons, u32 scheme);
__attribute__((noipa)) void __cdecl ControlDiagram_Draw(u8** list, ControlButton* buttons, f32 alpha);
__attribute__((noipa)) void __cdecl Title_SetFontAlpha(f32 a);
__attribute__((noipa)) void __cdecl Title_Shutdown(s8 stopSpeech);
__attribute__((noipa)) void __cdecl Title_StartMusic(void);
__attribute__((noipa)) u16 __cdecl Title_StepConfirm(s8 reset, u16 b, f32 dt, s32 menu, f32 alpha, u8 player);
__attribute__((noipa)) void* __cdecl TitleText_Create(void);
__attribute__((noipa)) u8 __cdecl TitleText_Update(u32* t, u8* u, u32 a, f32 b, f32 c, s8 d, s16 e, s8 f);
__attribute__((noipa)) void __cdecl Title_UpdateLogoFade(u32 a, f32 t);
__attribute__((noipa)) void __cdecl Title_UpdateTransition(u8* screen, f32 a);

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

#define g_PasscodeState ((u8*)RE_ADDR(0x0064AA18))   // [0] [1] flags, +4 dword
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x0048CD2A, const char*, __cdecl, TextRes_GetString, (s32 index));
void __cdecl SaveSlots_Refresh(u32 slot, s32 arg, f32 t);
void __cdecl SaveSlots_Update(f32 dt);
void* __cdecl Starfield_Create(void);   // 004533a8, below
void __cdecl Starfield_BuildMesh(f32* s);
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
void __cdecl SaveSlots_Select(u8 slot, s32 arg)
{
    SaveSlots_Refresh(slot, arg, 0.0f);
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

// 004521b7: clear the menu's pending/confirm state (byte +0x95, word +0x98)
void __cdecl Menu_Reset(Menu* m)
{
    m->unk_00[0x95] = 0;
    *(u16*)&m->unk_00[0x98] = 0;
}
RE_HOOK(0x004521B7, Menu_Reset);

// 0045286e: record the pending selection while the menu is idle (timer at +0xa4 == 0)
void __cdecl Menu_SetPending(Menu* m, u32 v)
{
    if (*(f32*)&m->unk_00[0xa4] == 0.0f)
        *(u32*)&m->unk_00[0xac] = v;
}
RE_HOOK(0x0045286E, Menu_SetPending);

// 00455dc8: clear the passcode entry state; returns it
void* __cdecl Passcode_Reset(void)
{
    g_PasscodeState[0] = 0;
    g_PasscodeState[1] = 0;
    *(u32*)(g_PasscodeState + 4) = 0;
    return g_PasscodeState;
}
RE_HOOK(0x00455DC8, Passcode_Reset);

// 0045aeb4: free the credits' text buffers (pointers at +0x18..+0x54)
void __cdecl Credits_Free(u8* c)
{
    gsys_free(*(void**)(c + 0x18));
    gsys_free(*(void**)(c + 0x1c));
    for (u8 i = 2; i < 0x10; i++)
        gsys_free(*(void**)(c + 0x18 + (u32)i * 4));
}
RE_HOOK(0x0045AEB4, Credits_Free);

#define TITLE_MAX_POLYGON_TILES 0x30
#define SF_VX(m, j) (*(f32*)((m) + 0xa64 + 12 * (j)))
#define SF_VY(m, j) (*(f32*)((m) + 0xa68 + 12 * (j)))
#define SF_VZ(m, j) (*(u32*)((m) + 0xa6c + 12 * (j)))

// 00453549: rebuild the quad mesh (s+0x14: u16 tile count, +0x64 vertex count, +0xa0 tile count again,
// 0x34 byte tiles from +0xa4, 12 byte vertices from +0xa64, four per tile) of a star sweep. `s` is the
// star: +0 sweep time, +4/+8 the two layer meshes (width, rows and the tile plane in their data block),
// +0xc mode. Mode 0 sweeps the lit column in from the left, mode 1 from the right; one tile row per
// plane row, three tiles per row (the middle one is the moving edge, the outer two the full and the
// empty side). Per tile the fractional position f of the edge is turned into UVs (f * 0x1000) and
// vertex alphas (f * 255). Other modes build nothing (0 tiles); modes 2 and 3 hit assert FALSE.
__attribute__((noipa)) void __cdecl Starfield_BuildMesh(f32* s)
{
    s32 startCol = 0;
    s32 step = 0;
    u32 numTiles = 0;
    u8* m = *(u8**)((u8*)s + 0x14);
    u8* dataA = *(u8**)(*(u8**)((u8*)s + 4) + 0xc);
    u8* dataB = *(u8**)(*(u8**)((u8*)s + 8) + 0xc);
    volatile f32 x0 = 0.0f;
    volatile f32 y0 = 0.0f;
    u8 mode = *((u8*)s + 0xc);
    u16 width = *(u16*)(dataA + 8);
    u16 height = *(u16*)(dataA + 0xa);

    switch (mode) {
    case 0:
        x0 = (f32)(-(double)width / (double)2.0f + (double)s[0] - (double)1.0f);
        y0 = (f32)(-(double)height / (double)2.0f);
        step = 1;
        numTiles = (u32)height * 3;
        startCol = (s32)(long long)s[0] - 1;
        break;
    case 1:
        x0 = (f32)((double)width / (double)2.0f - (double)s[0]);
        y0 = (f32)(-(double)height / (double)2.0f);
        step = -1;
        numTiles = (u32)height * 3;
        startCol = (s32)width - (s32)(long long)s[0];
        break;
    case 2:
    case 3:
        FE_ASSERT(false, "FALSE", "title.c", 0x101d);
        break;
    }
    if (numTiles > TITLE_MAX_POLYGON_TILES)
        FE_ASSERT(false, "num_tiles <= TITLE_MAX_POLYGON_TILES", "title.c", 0x1021);

    *(u16*)m = (u16)numTiles;
    *(u32*)(m + 0x64) = numTiles * 4;
    *(u32*)(m + 0xa0) = numTiles;

    s32 k = 0;   // first vertex of the tile
    for (u32 i = 0; i < numTiles; i++, k += 4) {
        u8* tile = m + 0xa4 + i * 0x34;
        u32 sel = (i % 3 == 1) ? (u32)step : 0;
        u32 col = (u32)startCol + sel;   // (the original's clamp at 0 compares unsigned: never fires)
        col = col < width ? col : (u32)width - 1;
        col += (i / 3) * width;
        *(u32*)(tile + 8) = (u32)(*(u16**)(dataB + 0xc))[col] << 16;

        for (s32 jj = 0; jj < 2; jj++) {
            for (s32 ii = 0; ii < 2; ii++) {
                SF_VX(m, k + ii + jj * 2) = (f32)((double)ii + (double)x0);
                SF_VY(m, k + ii + jj * 2) = (f32)((double)jj + (double)y0);
                SF_VZ(m, k + ii + jj * 2) = 0;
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
                SF_VX(m, k + 1) = (f32)xi;
                SF_VX(m, k + 3) = (f32)xi;
                *(u16*)(tile + 0x14) = u;
                *(u16*)(tile + 0x18) = 0x1000;
                *(u16*)(tile + 0x1c) = 0x1000;
                *(u16*)(tile + 0x20) = u;
                tile[0x27] = 0xff;
                tile[0x2b] = c;
                tile[0x2f] = c;
                tile[0x33] = 0xff;
                break;
            case 1:
                SF_VX(m, k) = (f32)xi;
                SF_VX(m, k + 2) = (f32)xi;
                *(u16*)(tile + 0x14) = 0;
                *(u16*)(tile + 0x18) = u;
                *(u16*)(tile + 0x1c) = u;
                *(u16*)(tile + 0x20) = 0;
                tile[0x27] = c;
                tile[0x2b] = 0;
                tile[0x2f] = 0;
                tile[0x33] = c;
                break;
            case 2:
                SF_VX(m, k) = (f32)(xi - 1);
                SF_VX(m, k + 2) = (f32)(xi - 1);
                SF_VX(m, k + 1) = (f32)((double)SF_VX(m, k + 1) - 1.0);
                SF_VX(m, k + 3) = (f32)((double)SF_VX(m, k + 3) - 1.0);
                *(u16*)(tile + 0x14) = 0;
                *(u16*)(tile + 0x18) = u;
                *(u16*)(tile + 0x1c) = u;
                *(u16*)(tile + 0x20) = 0;
                tile[0x33] = 0xff;
                tile[0x2f] = 0xff;
                tile[0x2b] = 0xff;
                tile[0x27] = 0xff;
                break;
            }
        } else if (mode == 1) {
            double g = (double)1.0f - (double)f;   // (not rounded to f32 in the original)
            u16 u = (u16)(s32)(long long)((double)g * (double)4096.0f);
            u8 c = (u8)(s32)(long long)((double)g * (double)255.0f);
            switch (i % 3) {
            case 0:
                SF_VX(m, k) = (f32)xi;
                SF_VX(m, k + 2) = (f32)xi;
                *(u16*)(tile + 0x14) = 0;
                *(u16*)(tile + 0x18) = (u16)(0x1000 - u);
                *(u16*)(tile + 0x1c) = (u16)(0x1000 - u);
                *(u16*)(tile + 0x20) = 0;
                tile[0x27] = c;
                tile[0x2b] = 0xff;
                tile[0x2f] = 0xff;
                tile[0x33] = c;
                break;
            case 1:
                SF_VX(m, k + 1) = (f32)xi;
                SF_VX(m, k + 3) = (f32)xi;
                *(u16*)(tile + 0x14) = (u16)(0x1000 - u);
                *(u16*)(tile + 0x18) = 0x1000;
                *(u16*)(tile + 0x1c) = 0x1000;
                *(u16*)(tile + 0x20) = (u16)(0x1000 - u);
                tile[0x27] = 0;
                tile[0x2b] = c;
                tile[0x2f] = c;
                tile[0x33] = 0;
                break;
            case 2:
                SF_VX(m, k + 1) = (f32)(xi + 1);
                SF_VX(m, k + 3) = (f32)(xi + 1);
                SF_VX(m, k) = (f32)((double)SF_VX(m, k) + 1.0);
                SF_VX(m, k + 2) = (f32)((double)SF_VX(m, k + 2) + 1.0);
                *(u16*)(tile + 0x14) = (u16)(0x1000 - u);
                *(u16*)(tile + 0x18) = 0x1000;
                *(u16*)(tile + 0x1c) = 0x1000;
                *(u16*)(tile + 0x20) = (u16)(0x1000 - u);
                tile[0x33] = 0xff;
                tile[0x2f] = 0xff;
                tile[0x2b] = 0xff;
                tile[0x27] = 0xff;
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

// 00452fa4: 0x18 byte star with its mesh (+0x14)
void* __cdecl Star_Alloc(void)
{
    u8* s = (u8*)gsys_malloc(0x18, 0);
    FE_ASSERT(s != NULL, "swap", "title.c", 0xf83);
    *(void**)(s + 0x14) = Starfield_Create();
    return s;
}
RE_HOOK(0x00452FA4, Star_Alloc);

// 00452fe3: star with random bit +0xc, start time 0, two parameters and 0xcdcd marker
void __cdecl Star_Init(u32* s, u32 a, u32 b, u32 c)
{
    (void)a;
    *(u8*)(s + 3) = (u8)(crt_rand() & 1);
    s[0] = 0;
    s[1] = b;
    s[2] = c;
    s[4] = 0xcdcd;
    Starfield_BuildMesh((f32*)s);
}
RE_HOOK(0x00452FE3, Star_Init);

// A star's two meshes (s[1], s[2]) are double buffers: +0xc points to a data block (+8 width, +0xa
// rows, +0xc a u16 plane), +0x14 is a second u16 plane; each plane has `rows` lines of `width` entries.
// Swap column `col` of both planes between the two meshes.
static void Star_SwapColumn(u8** s, s32 width, s32 col)
{
    for (u16 j = 0; j < *(u16*)(*(u8**)(s[1] + 0xc) + 0xa); j++) {
        u32 idx = (u32)j * width + col;
        u16 t = (*(u16**)(*(u8**)(s[1] + 0xc) + 0xc))[idx];
        (*(u16**)(*(u8**)(s[1] + 0xc) + 0xc))[idx] = (*(u16**)(*(u8**)(s[2] + 0xc) + 0xc))[idx];
        (*(u16**)(*(u8**)(s[2] + 0xc) + 0xc))[idx] = t;
        t = (*(u16**)(s[1] + 0x14))[idx];
        (*(u16**)(s[1] + 0x14))[idx] = (*(u16**)(s[2] + 0x14))[idx];
        (*(u16**)(s[2] + 0x14))[idx] = t;
    }
}

// 00453027: advance a star's sweep time by 10.5 per second. Mode 0 (+0xc) reveals column
// ftol(t) - 2 from the left, mode 1 column width - (ftol(t) - 1); when the column changes it is swapped
// between the two meshes and remembered in s[4]. Returns true once the sweep has run off the end.
bool __cdecl Star_Update(f32* s, f32 dt)
{
    bool done = false;
    u8** m = (u8**)s;
    s32 width = *(u16*)(*(u8**)(m[1] + 0xc) + 8);
    Starfield_BuildMesh(s);
    s[0] = (f32)((long double)dt * 10.5f + s[0]);
    if (*(u8*)(s + 3) == 0) {
        s32 col = (s32)s[0] - 2;
        if (col != ((s32*)s)[4] && col >= 0 && col < width) {
            Star_SwapColumn(m, width, col);
            ((s32*)s)[4] = col;
        }
        done = (s32) * (u16*)(*(u8**)(m[1] + 0xc) + 8) <= col;
    } else if (*(u8*)(s + 3) == 1) {
        s32 col = width - ((s32)s[0] - 1);
        if (col != ((s32*)s)[4] && col >= 0 && col < width) {
            Star_SwapColumn(m, width, col);
            ((s32*)s)[4] = col;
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
#define g_GameThread RE_GLOBAL(0x00704FF0, u32)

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

// 004548e0: pixel width of the title text column for the current layout (table of 0x24 byte
// records at 005f29fc: u16 width, u16 limit); 0 when x is past the limit. Width * 640 / 512.
u16 __cdecl Title_GetTextWidth(s16 x)
{
    u8* rec = (u8*)RE_ADDR(0x005F29FC) + (s32)RE_GLOBAL(0x00649804, s8) * 0x24;
    s32 w = 0;
    if (*(u16*)(rec + 2) > x)
        w = *(u16*)rec;
    return (u16)(w * 0x280 / 512);
}
RE_HOOK(0x004548E0, Title_GetTextWidth);

// 0045d070: "<mission/difficulty text> <title>" into buf; the two parts swap in language 2
void __cdecl Frontend_FormatTitle(char* buf)
{
    const char *a, *b;
    if (RE_GLOBAL(0x00704226, u8) == 2) {
        a = TextRes_GetString(RE_GLOBAL(0x00704225, u8) + 0x7f);
        b = TextRes_GetString(0xb4);
        sprintf(buf, "%s %s", b, a);
    } else {
        a = TextRes_GetString(0xb4);
        b = TextRes_GetString(RE_GLOBAL(0x00704225, u8) + 0x7f);
        sprintf(buf, "%s %s", b, a);
    }
}
RE_HOOK(0x0045D070, Frontend_FormatTitle);

// 004579a4: result screen music: groups 0xc and 0x1d, songs 0x1c and 0x35..0x37, volumes
void __cdecl Tally_StartMusic(void)
{
    Audio_PushGroup(0xc);
    Audio_PushGroup(0x1d);
    Audio_LoadSong(g_GameThread, 0x1c);
    Audio_LoadSong(g_GameThread, 0x35);
    Audio_LoadSong(g_GameThread, 0x36);
    Audio_LoadSong(g_GameThread, 0x37);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
}
RE_HOOK(0x004579A4, Tally_StartMusic);

// Reverb / environment setup block (0x26 bytes of u16/u8 fields) written before snd_HwCallIfActive
static void Frontend_SetReverb(u8* p)
{
    *(u16*)(p + 0x00) = 0xa0;
    *(u8*)(p + 0x1a) = 1;
    *(u16*)(p + 0x02) = 0x9b;
    *(u8*)(p + 0x12) = 0x78;
    *(u8*)(p + 0x1b) = 0x41;
    *(u8*)(p + 0x1c) = 1;
    *(u16*)(p + 0x1e) = 0x51e;
    *(u16*)(p + 0x20) = 0xf5c;
    *(u16*)(p + 0x22) = 0x1999;
    *(u16*)(p + 0x24) = 0x800;
    snd_HwCallIfActive(p);
}

// 00450348: title music: group 1, song 1
void __cdecl Title_StartMusic(void)
{
    Audio_PushGroup(1);
    Audio_LoadSong(g_GameThread, 1);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
    Frontend_SetReverb((u8*)RE_ADDR(0x0064A980));
}
RE_HOOK(0x00450348, Title_StartMusic);

// 0045c786: ending music: group 0x1d, song 0x3b
void __cdecl Ending_StartMusic(void)
{
    Audio_PushGroup(0x1d);
    Audio_LoadSong(g_GameThread, 0x3b);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
    Frontend_SetReverb((u8*)RE_ADDR(0x0064A808));
}
RE_HOOK(0x0045C786, Ending_StartMusic);

// 0045005a: title text alpha (0..1 scaled by the constant at 005bff00) on font 8 layers 1..3
void __cdecl Title_SetFontAlpha(f32 a)
{
    s8 alpha = (s8)(s32)(a * RE_GLOBAL(0x005BFF00, f32));
    Font_SetLayerAlpha(8, 1, alpha);
    Font_SetLayerAlpha(8, 2, alpha);
    Font_SetLayerAlpha(8, 3, alpha);
}
RE_HOOK(0x0045005A, Title_SetFontAlpha);

// 00459403: tally text alpha: font 5 layers 0..3 and font 8 layers 2..15
void __cdecl Tally_SetFontAlpha(f32 a)
{
    s8 alpha = (s8)(s32)(a * RE_GLOBAL(0x005BFF00, f32));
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
#define g_FrontendPool    RE_GLOBAL(0x006493E0, LayerPool*)
#define g_FrontendPool2   RE_GLOBAL(0x006493F0, LayerPool*)
#define g_RenderFrameCount RE_GLOBAL(0x00704FE4, u32)
#define g_FrontendView    RE_ARRAY(0x0064A5AC, u32)           // viewport/projection block of the intro-like screens

// Viewport block shared by Credits_InitState and Intro_InitState (0064a5ac..0064a5d0):
// x/y/z origin, width/height, centre x/y, then three float constants (45.0, 0.1171875, 93.75)
static void Frontend_SetViewport(u32 height, u32 centreY)
{
    g_FrontendView[0] = 0;
    g_FrontendView[1] = 0;
    g_FrontendView[2] = 0;
    g_FrontendView[3] = 0x280;
    g_FrontendView[4] = height;
    g_FrontendView[5] = 0x140;
    g_FrontendView[6] = centreY;
    g_FrontendView[7] = 0x42340000;
    g_FrontendView[8] = 0x3df00000;
    g_FrontendView[9] = 0x42bb8000;
}

// 004598d2: credits view: 640x300 letterboxed, two layer pools (0x40 and 8 layers)
void __cdecl Credits_InitState(void)
{
    Frontend_SetViewport(300, 0x96);
    hal_SetBorderFlagA(0);
    hal_SetDefaultRenderMode(0);
    hal_IsRenderReady();
    hal_MtxIdentity((HalMatrix*)RE_ADDR(0x0064A5D4));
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
    hal_MtxIdentity((HalMatrix*)RE_ADDR(0x0064A5D4));
    RE_GLOBAL(0x0064A978, u32) = 0;
    g_RenderFrameCount = 0;
    g_FrontendPool = LayerPool_Create(0x10);
    Font_Load(g_FrontendPool, 9, 0xb, 0x80);
    Font_AddLayersToPool(9, 0x14);
}
RE_HOOK(0x0045B612, Intro_InitState);

// 00459a29: 0x64 byte credits state with font 9 (0x12 layers of 0x1000 chars) in the pool
u32* __cdecl Credits_Alloc(void)
{
    u32* c = (u32*)gsys_malloc(0x64, 0);
    FE_ASSERT(c != NULL, "c", "title.c", 0x1888);
    memset(c, 0, 0x64);
    Font_Load(g_FrontendPool, 9, 0x12, 0x1000);
    Font_AddLayersToPool(9, 0x14);
    for (u8 i = 0; i < 0x12; i++) {
        Font_GetLayer(9, i);
        Font_SetLayerColour(9, i, (u8*)RE_ADDR(0x005F29CC));
    }
    c[1] = RE_GLOBAL(0x005EB3DC, u32);
    c[0] = c[1];
    *((u8*)c + 0x15) = 0;
    *((u8*)c + 0x14) = 0;
    *((u8*)c + 0x60) = 0;
    return c;
}
RE_HOOK(0x00459A29, Credits_Alloc);

// A slider (0x78 bytes): two FontLayers (track +0, knob +0x30) sharing one tile map, then the
// knob's drop shadow (ShadowInfo at +0x60)
typedef struct Slider {
    FontLayer track;
    FontLayer knob;
    ShadowInfo shadow;
} Slider;

// 00456c96: slider built on the 2x1 tiles of backdrop `a` at (x, y)
Slider* __cdecl Slider_Alloc(Backdrop* a, s16 x, s16 y)
{
    Slider* s = (Slider*)gsys_malloc(0x78, 0);
    FE_ASSERT(s != NULL, "slider", "title.c", 0x14b3);
    memset(s, 0, 0x78);
    FontLayer* src = Backdrop_GetLayer(a);
    s->knob.x = (f32)x;
    s->track.x = s->knob.x;
    s->knob.y = (f32)y;
    s->track.y = s->knob.y;
    s->knob.scaleY = 1.0f;
    s->track.scaleY = 1.0f;
    s->knob.scaleX = 1.0f;
    s->track.scaleX = 1.0f;
    s->track.flags |= 3;
    s->knob.flags |= 3;
    s->knob.materials = src->materials;
    s->track.materials = s->knob.materials;
    s->knob.numChars = 2;
    s->track.numChars = 2;
    s->knob.unk_0a = 1;
    s->track.unk_0a = 1;
    s->track.rgba[0] = 0xff;
    s->track.rgba[1] = 0x8f;
    s->track.rgba[2] = 0x20;
    s->knob.rgba[0] = 0x18;
    s->knob.rgba[1] = 0x28;
    s->knob.rgba[2] = 0x48;
    return s;
}
RE_HOOK(0x00456C96, Slider_Alloc);

// 00456bf4: the title's volume slider: a 128x16 backdrop, track and knob in `pool`, shadow
void __cdecl Slider_Create(LayerPool* pool, u32 priority)
{
    Backdrop* bd = Fade_CreateLayer(0x80, 0x10);
    Slider* s = Slider_Alloc(bd, -0x40, 0x50);
    RE_GLOBAL(0x00649278, Slider*) = s;
    LayerPool_Add(pool, &s->track, (u8)((priority & 0xff) - 1));
    LayerPool_Add(pool, &s->knob, (u8)priority);
    Shadow_Build(pool, &s->shadow, &s->knob, 0x80, 0x10, 5.0f, (u8)priority);
    *((u8*)s + 0x74) = 0;
}
RE_HOOK(0x00456BF4, Slider_Create);

// Menu fields are poked by byte offset (layout still partial)
#define M8(m, o)  (*(u8*)((u8*)(m) + (o)))
#define M16(m, o) (*(u16*)((u8*)(m) + (o)))
#define M32(m, o) (*(u32*)((u8*)(m) + (o)))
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
typedef struct ControlObject {      /* 0x54 at +0x84 */
    u8  pad00[0xc];
    u32 flags;                      /* +0x0c bit 5: set every other frame in Draw */
    u8  pad10[4];
    s32 vertCount;                  /* +0x14 */
    u8  pad18[8];
    void* vertsA;                   /* +0x20 */
    void* vertsB;                   /* +0x24 */
    u8  pad28[0x1c];
    u8  spare44[8];
    ControlPoly* polys;             /* +0x4c */
    s32 polyCount;                  /* +0x50 */
} ControlObject;
struct ControlButton {              /* 0x1a0 */
    char text[0x20];                /* +0x00 joined action names, "A/B/C" */
    f32  fromX, fromY;              /* +0x20 button position on the picture */
    f32  anchorX, anchorY;          /* +0x28 */
    f32  labelX, labelY;            /* +0x30 label position in pixels */
    void* nodeNext;                 /* +0x38 list node */
    void* nodePrev;                 /* +0x3c */
    u8   pad40[8];
    void* object;                   /* +0x48 -> obj */
    u8   pad4c[8];
    HalMatrix matrix;               /* +0x54 */
    ControlObject obj;              /* +0x84 */
    ControlPoly poly[2];            /* +0xd8 */
    ControlVert marker[4];          /* +0x140 */
    ControlVert line[4];            /* +0x170 */
};
_Static_assert(sizeof(ControlPoly) == 0x34 && sizeof(ControlObject) == 0x54 && sizeof(ControlButton) == 0x1a0, "ControlButton");
typedef struct ControlGeom { f32 labelX, labelY, anchorX, anchorY, fromX, fromY; } ControlGeom;   /* 0x18 */
#define g_ControlGeom   RE_ARRAY(0x005F2BB0, ControlGeom)   /* [14] */
#define g_ControlOrder  RE_ARRAY(0x005F2B38, u16)           /* action order, 0xffff ends */
#define g_ControlSchemes RE_ARRAY(0x005F2B28, u16*)         /* per controller style: action -> key list */
#define g_ControlTextIds RE_ARRAY(0x005F2B60, u16)
#define g_ControlButtonIds RE_ARRAY(0x005F2BA8, u32)        /* [14] {u16 button id, u32 key}; on PC only the 0xffff end entry */
#define g_ControlColour RE_GLOBAL(0x005F29BC, u32)
RE_FUNC(0x00568B20, void, __fastcall, hal_VecCross, (HalVec3* out, HalVec3* a, HalVec3* b));

// @ 00453d67  creates the button records: matrix, polygons, marker quad and line quad. Returns 0 (the dead code would
// return its record base).
u32 __cdecl ControlDiagram_Create(void)
{
    ControlButton* base = 0;   /* never assigned in the EXE */
    s32 i;
    u32 result = 0;
    goto done;
    for (i = 0; i < 14; i++) {
        ControlButton* b = &base[i];
        hal_MtxIdentity(&b->matrix);
        b->object = &b->obj;
        b->obj.vertsA = b->obj.spare44;
        b->obj.vertsB = b->marker;
        b->obj.vertCount = 8;
        b->obj.flags = 0x60009;
        b->obj.polys = b->poly;
        b->obj.polyCount = 2;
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
        hal_MtxSetScale(&b->matrix, 0x1.2428d4p-2f, 0x1.10dca2p-3f, 1.0f);
        hal_MtxAddTranslation(&b->matrix, 0.0f, 0x1.555556p-4f, 0x1.3504d6p+1f);
        for (u32 k = 0; k < 2; k++) {
            ControlPoly* p = &b->poly[k];
            p->flags = 0x9e;
            p->info = 0x0d0c9005;
            p->unk08 = 0;
            p->flags &= ~0x14u;
            p->unk08 = 0;
            p->idx[0] = (u16)(k * 4);
            p->idx[1] = (u16)(k * 4 + 1);
            p->idx[2] = (u16)(k * 4 + 3);
            p->idx[3] = (u16)(k * 4 + 2);
            p->colour[3] = g_ControlColour;
            p->colour[2] = g_ControlColour;
            p->colour[1] = g_ControlColour;
            p->colour[0] = g_ControlColour;
        }
    }
    result = (u32)base;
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
    u32 mask[14];
    u16 id, action;
    s32 n, i, j, len;
    goto done;
    for (i = 0; i < 14; i++) {
        mask[i] = 0;
        buttons[i].text[0] = 0;
    }
    Font_SetLayoutMode(1, 0, 0);
    n = 0;
    for (;;) {
        action = g_ControlOrder[n++];
        if (action == 0xffff)
            break;
        id = 0xffff;
        for (j = 0; j < 14; j++) {
            if (g_ControlButtonIds[j * 2 + 1] == keys[action]) {
                id = (u16)g_ControlButtonIds[j * 2];
                break;
            }
        }
        if (id == 0xffff || id >= 14)
            gsys_AssertFail("button_id != 0xffff && button_id < TITLE_NUM_PHYSICAL_BUTTONS", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\title.c", 0x113b);
        if (((1u << (action & 0x1f)) & mask[id]) == 0) {
            len = (s32)crt_strlen(buttons[id].text);
            if (len != 0) {
                buttons[id].text[len] = '/';
                len++;
            }
            crt_strcpy(buttons[id].text + len, TextRes_GetString(g_ControlTextIds[action]));
            mask[id] |= 1u << (action & 0x1f);
            if (((1u << (action & 0x1f)) & 0xe00) != 0)
                mask[id] |= 0xe00;
        }
    }
    for (i = 0; i < 14; i++) {
        Font_SetText(8, buttons[i].text, (u16)i, (s16)(s32)buttons[i].labelX, (s16)(s32)(buttons[i].labelY + 16.0f));
        Font_SetLayerColour(8, (u16)i, (u8*)RE_ADDR(0x005F29BC));
        Font_SetLayerAlpha(8, (u16)i, 0);
        Font_CentreLayer(8, (u16)i, 1.0f);
    }
    u16 total = 0;
    FontLayer* first = Font_GetLayer(8, 0);
    for (i = 0; i < 14; i++) {
        FontLayer* l = Font_GetLayer(8, (u16)i);
        hal_MemCopy(&RE_ARRAY(0x0064A608, u16)[total], l->materials, l->numChars * 2u);
        hal_MemCopy(&RE_ARRAY(0x00649860, s16)[total * 2u], l->offsets, l->numChars * 4u);
        if (i != 0) {
            f32 dx = l->x - first->x;
            f32 dy = l->y - first->y;
            for (j = 0; j < l->numChars; j++) {
                s16* o = &RE_ARRAY(0x00649860, s16)[(total + j) * 2u];
                o[0] = (s16)(s32)((f32)o[0] + dx);
                o[1] = (s16)(s32)((f32)o[1] + dy);
            }
        }
        total = (u16)(total + l->numChars);
    }
    first->materials = RE_ARRAY(0x0064A608, u16);
    first->offsets = RE_ARRAY(0x00649860, s16);
    first->numChars = total;
    Font_SetLayoutMode(2, 0x280, 0);
done:
    return result;
}
RE_HOOK(0x004542EA, ControlDiagram_SetLabels);

// @ 00454746  per frame: sets the alpha bytes of both polygons of every button (flicker flag every other button per
// frame), links the 14 records into the draw list when alpha > 0.05, and sets font 8 layer 0's alpha to alpha * 254.
// The two alpha bytes are unset in the EXE (their computation was dropped with the dead return).
void __cdecl ControlDiagram_Draw(u8** list, ControlButton* buttons, f32 alpha)
{
    u8 alphaA, alphaB;   /* [ebp-0xc], [ebp-0x10]: never assigned */
    s32 i;
    goto done;
    for (i = 0; i < 14; i++) {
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
        for (i = 0; i < 14; i++) {
            buttons[i].nodeNext = *list;
            if (buttons[i].nodeNext != 0)
                ((void**)buttons[i].nodeNext)[1] = &buttons[i].nodeNext;
            buttons[i].nodePrev = 0;
            *list = (u8*)&buttons[i].nodeNext;
        }
    }
    Font_SetLayerAlpha(8, 0, (s8)(s32)(alpha * 254.0f));
done:;
}
RE_HOOK(0x00454746, ControlDiagram_Draw);

// 00452b04: confirm dialog ("yes"/"no" texts 0xbd, 0xbf, 0xc0): items 2..4 shown; `b` removes one
void __cdecl Menu_SetupConfirm(Menu* m, u8 a, s8 b)
{
    M32(m, 0x10) = (u32)TextRes_GetString(0xbd);
    M32(m, 0x14) = (u32)TextRes_GetString(0xbf);
    M32(m, 0x18) = (u32)TextRes_GetString(0xc0);
    M8(m, 0x28) = a;
    M8(m, 0x2a) = 0;
    M8(m, 0x2b) = 0xb;
    M8(m, 0x2c) = 0xc;
    M16(m, 0x38) = 0;
    M16(m, 0x3c) = 0xffcc;
    M16(m, 0x40) = 0x34;
    M16(m, 0x3a) = 0x98;
    M16(m, 0x3e) = 0xa2;
    M16(m, 0x42) = 0x7e;
    M32(m, 0x5c) = 0x3f800000;
    M32(m, 0x60) = 0x3f4ccccd;
    M32(m, 0x64) = 0x3f4ccccd;
    M8(m, 0x94) = (u8)(4 - (b != 0));
    M16(m, 0x98) |= 0x1c;
    Menu_ShowItems(m, 0x1c, 0);
    M32(m, 0x9c) = 0;
}
RE_HOOK(0x00452B04, Menu_SetupConfirm);

// 00452cfd: difficulty menu: slot items 0..4 from SaveSlots_GetSlotIndex, text 0xa9 as item 2
void __cdecl Menu_SetupDifficulty(Menu* m)
{
    M32(m, 0x18) = (u32)TextRes_GetString(0xa9);
    SaveSlots_GetSlotIndex(m);
    M8(m, 0x28) = 3;
    M8(m, 0x2a) = 0;
    M8(m, 0x2b) = 0;
    M8(m, 0x2c) = 9;
    M16(m, 0x38) = 0xffba;
    M16(m, 0x3c) = 0x46;
    M16(m, 0x40) = 0;
    M16(m, 0x3a) = 0xbb;
    M16(m, 0x3e) = 0x97;
    M16(m, 0x42) = 0x9f;
    M32(m, 0x5c) = 0x3f19999a;
    M32(m, 0x60) = 0x3f19999a;
    M32(m, 0x64) = 0x3f800000;
    M8(m, 0x94) = 0;
    Menu_ShowItems(m, 0x1f, 0);
    M32(m, 0x9c) = 0;
}
RE_HOOK(0x00452CFD, Menu_SetupDifficulty);

// 00452c01: main menu: the 0xf8 byte definition is copied to 0064a4a8 first and the copy is
// returned, so the localised texts and positions set afterwards only change the source `def`
void* __cdecl Menu_Setup(Menu* def)
{
    hal_MemCopy((void*)RE_ADDR(0x0064A4A8), def, 0xf8);
    M32(def, 8) = (u32)TextRes_GetString(0xbd);
    M32(def, 0xc) = (u32)TextRes_GetString(0xbf);
    M32(def, 0x10) = (u32)TextRes_GetString(0xc0);
    M8(def, 0x28) = 0;
    M8(def, 0x29) = 0x10;
    M8(def, 0x2a) = 0x11;
    M16(def, 0x30) = 0;
    M16(def, 0x34) = 0xffcc;
    M16(def, 0x38) = 0x34;
    M16(def, 0x32) = 0x25;
    M16(def, 0x36) = 0x2f;
    M16(def, 0x3a) = 0xb;
    M32(def, 0x54) = 0x3f8ccccd;
    M32(def, 0x58) = 0x3f666666;
    M32(def, 0x5c) = 0x3f666666;
    M8(def, 0x94) = 2;
    M16(def, 0x98) = 7;
    Menu_ShowItems(def, M16(def, 0x98), 1);
    M32(def, 0x9c) = 0;
    return (void*)RE_ADDR(0x0064A4A8);
}
RE_HOOK(0x00452C01, Menu_Setup);

RE_FUNC(0x0043A9D7, void, __cdecl, LayerPool_SetPriority, (LayerPool* pool, FontLayer* layer, u8 priority));

// The save-slot picker draws 3 slot cards of 0x48 bytes at 0064a880 (partial layout)
#define SLOT(i)   ((u8*)RE_ADDR(0x0064A880) + (u32)(i) * 0x48)

// 0044f317: reset the three visible slot cards
void __cdecl SaveSlots_Clear(void)
{
    for (u8 i = 0; i < 3; i++) {
        u8* s = SLOT(i);
        *(u32*)(s + 0x00) = 0;
        *(u16*)(s + 0x04) = 0;
        *(u16*)(s + 0x06) = 0;
        *(u32*)(s + 0x08) = 0x3f800000;
        *(u32*)(s + 0x0c) = 0;
        s[0x14] = 0;
        s[0x14] = 0;
        s[0x16] = 0;
        *(u32*)(s + 0x18) = 0;
        s[0x20] = 0;
        s[0x21] = 0;
        s[0x41] = 3;
        *(u32*)(s + 0x1c) = 0x3f800000;
        s[0x15] = 1;
        *(u32*)(s + 0x44) = 0;
    }
}
RE_HOOK(0x0044F317, SaveSlots_Clear);

// 0044fda3: slot text fade. c: set the alpha (a*254) of font 5 layers 2..4; b: store `a` as the
// alpha (+0x1c) of each card, skipping the selected card unless d is set and the others when e is
void __cdecl SaveSlots_SetColours(f32 a, u8 b, u8 c, u8 d, u8 e)
{
    if (c) {
        for (u8 i = 2; i < 5; i++)
            Font_SetLayerAlpha(5, i, (s8)(s32)(a * RE_GLOBAL(0x005BFF00, f32)));
    }
    if (b) {
        s32 selected = RE_GLOBAL(0x0064A9CC, s8);
        for (u8 i = 0; i < 3; i++) {
            if ((s32)i == selected && !d)
                continue;
            if ((s32)i != selected && e)
                continue;
            *(f32*)(SLOT(i) + 0x1c) = a;
        }
    }
}
RE_HOOK(0x0044FDA3, SaveSlots_SetColours);

// 0044fe79: the medal count line (gold / silver / bronze) of the title's slot card; `medals` is
// 19 medal levels (0..3) or NULL for an empty slot
void __cdecl Title_FormatMedals(const u8* medals)
{
    u8 count[4] = {0, 0, 0, 0};
    char text[0x40];
    if (medals) {
        for (u8 i = 0; i < 0x13; i++) {
            FE_ASSERT(medals[i] <= 3, "medal_array[i] <= MEDAL_GOLD", "title.c", 0xb54);
            count[medals[i]]++;
        }
    }
    sprintf(text, "~%d\n\n~~~~~~~~~%d\n\n~~~~~~~~%d", count[3], count[2], count[1]);
    Font_SetText(8, (char*)RE_ADDR(0x005F3F5C), 1, -0xb4, -0x7f);
    Font_SetText(8, text, 2, -0xbc, -0x7f);
    Font_SetText(8, text, 3, -0xbb, -0x7d);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, 1), 0xf);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, 2), 0xa);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(8, 3), 0xc);
    Font_SetLayerColour(8, 1, (u8*)RE_ADDR(0x005F29BC));
    Font_SetLayerColour(8, 2, (u8*)RE_ADDR(0x005F29BC));
    Font_SetLayerColour(8, 3, (u8*)RE_ADDR(0x005F29B8));
    Font_CentreLayer(8, 1, 1.0f);
    Font_CentreLayer(8, 2, 1.2f);
    Font_CentreLayer(8, 3, 1.2f);
    Title_SetFontAlpha(0.0f);
}
RE_HOOK(0x0044FE79, Title_FormatMedals);

RE_FUNC(0x0043B2F2, void, __cdecl, Save_UnpackMedals, (void* progress, u8* medals19));

// 0044faaf: fill the menu's three slot entries (+8, +0x10, +0x14: card addresses; +0xc: the
// first card's text) in rotated order for the current scroll position, and show the medal
// count of the card that ends up first. Returns that card's index.
u32 __cdecl SaveSlots_GetSlotIndex(Menu* m)
{
    u8 medals[0x14];
    s8 first = (s8)((3 - RE_GLOBAL(0x00649C6C, s8)) % 3);
    M32(m, 0x8) = (u32)(RE_ADDR(0x0064A890) + (s32)first * 0x48);
    M32(m, 0xc) = (u32)TextRes_GetString(*(u8*)(RE_ADDR(0x0064A894) + (s32)first * 0x48) + 0x92);
    M32(m, 0x10) = (u32)(RE_ADDR(0x0064A890) + ((first + 1) % 3) * 0x48);
    M32(m, 0x14) = (u32)(RE_ADDR(0x0064A890) + ((first + 2) % 3) * 0x48);
    u32 progress = *(u32*)(RE_ADDR(0x0064A88C) + (s32)first * 0x48);
    if (progress != 0) {
        Save_UnpackMedals((void*)progress, medals);
        Title_FormatMedals(medals);
    } else {
        Title_FormatMedals(NULL);
    }
    return (u8)first;
}
RE_HOOK(0x0044FAAF, SaveSlots_GetSlotIndex);

// 00451ee6: lay out the menu's items selected by `mask` as text on font 5 (one layer each,
// centred vertically around +0x96, 0x24 pixels apart), and remember each layer's start position
// at +0xb0 / +0xd0 (x / y). visible == 1 starts them hidden (alpha 0). Item count at +0x95,
// texts at +8, offsets at +0x30/+0x32 (s16 pairs), scales at +0x54.
void __cdecl Menu_ShowItems(Menu* m, u32 mask, u8 visible)
{
    for (u32 i = 0; i < M8(m, 0x95); i++) {
        if ((mask & (1u << (i & 0x1f))) == 0)
            continue;
        u16 layer = (u16)i;
        s32 y = (s32)(i * 0x24) - (s32)(M8(m, 0x95) * 0x24) / 2 + *(s16*)((u8*)m + 0x96) +
                *(s16*)((u8*)m + 0x32 + i * 4);
        Font_SetText(5, *(char**)((u8*)m + 8 + i * 4), layer, (s16)(*(s16*)((u8*)m + 0x30 + i * 4) - 0x140), (s16)y);
        Font_CentreLayer(5, layer, *(f32*)((u8*)m + 0x54 + i * 4));
        if (visible == 1)
            Font_SetLayerAlpha(5, layer, 0);
        FontLayer* l = Font_GetLayer(5, layer);
        *(f32*)((u8*)m + 0xb0 + i * 4) = l->x;
        *(f32*)((u8*)m + 0xd0 + i * 4) = l->y;
    }
}
RE_HOOK(0x00451EE6, Menu_ShowItems);

// 0045998c: credits music and reverb: group 0x20, song 0x5e
void __cdecl Credits_InitView(void)
{
    u8* p = (u8*)RE_ADDR(0x0064A480);
    *(u16*)(p + 0x00) = 0xa0;
    *(u8*)(p + 0x1a) = 1;
    *(u16*)(p + 0x02) = 0xa0;
    *(u8*)(p + 0x12) = 0x78;
    *(u8*)(p + 0x1b) = 0x32;
    *(u8*)(p + 0x1c) = 1;
    *(u16*)(p + 0x1e) = 0x51e;
    *(u16*)(p + 0x20) = 0xf5c;
    *(u16*)(p + 0x22) = 0x1999;
    *(u16*)(p + 0x24) = 0x800;
    snd_HwCallIfActive(p);
    Audio_PushGroup(0x20);
    Audio_LoadSong(g_GameThread, 0x5e);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
}
RE_HOOK(0x0045998C, Credits_InitView);

// 0045807e: spin speeds (3 axes) and scales (3 axes) of the medal models: the rows of the medal
// model tables at 005f2d84/005f2ddc (gold) and 005f2e3c/005f2e94 (the other medals), as float bits
void __cdecl Medal_SetSpin(u32 unused, u8 mode)
{
    (void)unused;
    switch (mode) {
    case 0:
        RE_GLOBAL(0x005F2D84, u32) = 0x3e54ad4c;
        RE_GLOBAL(0x005F2D88, u32) = 0x3e4ccccd;
        RE_GLOBAL(0x005F2D8C, u32) = 0x3e44ec4f;
        RE_GLOBAL(0x005F2DDC, u32) = 0x3fb33333;
        RE_GLOBAL(0x005F2DE0, u32) = 0x3fac0831;
        RE_GLOBAL(0x005F2DE4, u32) = 0x3fa872b0;
        break;
    case 1:
        RE_GLOBAL(0x005F2E3C, u32) = 0x3dcccccd;
        RE_GLOBAL(0x005F2E40, u32) = 0x3d9fbe77;
        RE_GLOBAL(0x005F2E44, u32) = 0x3d9fbe77;
        RE_GLOBAL(0x005F2E94, u32) = 0x3f95c28f;
        RE_GLOBAL(0x005F2E98, u32) = 0x3f333333;
        RE_GLOBAL(0x005F2E9C, u32) = 0x3efae148;
        break;
    case 2:
        RE_GLOBAL(0x005F2E3C, u32) = 0x3dcccccd;
        RE_GLOBAL(0x005F2E40, u32) = 0x3dcccccd;
        RE_GLOBAL(0x005F2E44, u32) = 0x3dcccccd;
        RE_GLOBAL(0x005F2E94, u32) = 0x3fb33333;
        RE_GLOBAL(0x005F2E98, u32) = 0x3fb33333;
        RE_GLOBAL(0x005F2E9C, u32) = 0x3fb33333;
        break;
    case 3:
        RE_GLOBAL(0x005F2E3C, u32) = 0;
        RE_GLOBAL(0x005F2E40, u32) = 0;
        RE_GLOBAL(0x005F2E44, u32) = 0;
        RE_GLOBAL(0x005F2E94, u32) = 0x3fd9999a;
        RE_GLOBAL(0x005F2E98, u32) = 0x3f9851ec;
        RE_GLOBAL(0x005F2E9C, u32) = 0;
        break;
    }
}
RE_HOOK(0x0045807E, Medal_SetSpin);

// 00454f5b: start a title text animation: reset the scroll (+0x14bc), set the start constant (+0x14c0,
// 86.8997f) and the two parameters (+0x14c8/+0x14cc)
__attribute__((noipa)) void __cdecl TitleText_Start(s32 t, u32 a, u32 b)
{
    u8* p = (u8*)t;
    *(u32*)(p + 0x14c0) = 0x42adcca5;   // 86.8997f
    *(f32*)(p + 0x14bc) = 0.0f;
    *(u32*)(p + 0x14c8) = a;
    *(u32*)(p + 0x14cc) = b;
}
RE_HOOK(0x00454F5B, TitleText_Start);

u16 __cdecl Font_GetAlphaMaterial(u16 fontId, s8 ch);   // fonts.c
void __cdecl TitleText_Place(s32 t, u8 a, f32 b);

// 00454944: the 0x14d4 byte animated title text: two matrices (+0x1c, +0x68), two layers (+0x98 and
// +0xdc: 0x1d quads each, 0x74 vertices at +0xdf0 / +0x1360 shared, flags 0x6c6000b / 0x6d6000b) and
// 0x1d letter sprites in two rows (+0x140 front, +0x798 back; 0x38 bytes each: A-Z!?& of font 5 with
// its alpha material, quad indices 4n.. (back row wound the other way), tint colours); every letter
// is placed on the ring (TitleText_Place) and the animation started (0.65, -14.0).
void* __cdecl TitleText_Create(void)
{
    u8* t = (u8*)gsys_malloc(0x14d4, 0);
    FE_ASSERT(t != NULL, "tl", "title.c", 0x11bd);
    memset(t, 0, 0x14d4);
    hal_MtxIdentity((HalMatrix*)(t + 0x1c));
    hal_MtxIdentity((HalMatrix*)(t + 0x68));
    *(u8**)(t + 0x10) = t + 0x98;
    *(u8**)(t + 0x5c) = t + 0xdc;
    *(u8**)(t + 0xb8) = t + 0x120;
    *(u8**)(t + 0xbc) = t + 0xdf0;
    *(u32*)(t + 0xac) = 0x74;
    *(u8**)(t + 0xc0) = t + 0x1360;
    *(u32*)(t + 0xb0) = 0x1d;
    *(u32*)(t + 0xa4) = 0x6c6000b;
    *(u8**)(t + 0xfc) = t + 0x130;
    *(u8**)(t + 0x100) = t + 0xdf0;
    *(u32*)(t + 0xf0) = 0x74;
    *(u8**)(t + 0x104) = t + 0x1360;
    *(u32*)(t + 0xf4) = 0x1d;
    *(u32*)(t + 0xe8) = 0x6d6000b;
    *(u8**)(t + 0x128) = t + 0x140;
    *(u32*)(t + 0x12c) = 0x1d;
    *(u8**)(t + 0x138) = t + 0x798;
    *(u32*)(t + 0x13c) = 0x1d;
    for (s32 i = 0; i < 0x1d; i++) {
        u8* a = t + i * 0x38 + 0x140;
        u8* b = t + i * 0x38 + 0x798;
        *(u32*)a = 0x5e;
        *(u32*)(a + 4) = 0xe0c9345;
        *(u32*)(a + 8) = 0;
        *(u32*)b = 0x5e;
        *(u32*)(b + 4) = 0xe0c9345;
        *(u32*)(b + 8) = 0;
        u16 mat = Font_GetAlphaMaterial(5, (*(const u8**)RE_ADDR(0x005F2D00))[i]);
        FE_ASSERT(mat != 0xffff, "mat_id != HAL_MATERR", "title.c", 0x11e7);
        *(u32*)(a + 8) = (u32)mat << 16;
        *(u32*)(b + 8) = (u32)mat << 16;
        *(s16*)(a + 0xc) = (s16)(i << 2);
        *(s16*)(a + 0xe) = (s16)(i * 4 + 2);
        *(s16*)(a + 0x10) = (s16)(i * 4 + 3);
        *(s16*)(a + 0x12) = (s16)(i * 4 + 1);
        *(s16*)(b + 0xc) = (s16)(i << 2);
        *(s16*)(b + 0xe) = (s16)(i * 4 + 1);
        *(s16*)(b + 0x10) = (s16)(i * 4 + 3);
        *(s16*)(b + 0x12) = (s16)(i * 4 + 2);
        *(s16*)(b + 0x34) = (s16)i;
        *(s16*)(a + 0x34) = (s16)i;
        *(u16*)(a + 0x20) = 0x1000;
        *(u16*)(a + 0x1e) = 0x1000;
        *(u16*)(a + 0x1c) = 0x1000;
        *(u16*)(a + 0x1a) = 0x1000;
        *(u16*)(b + 0x18) = 0x1000;
        *(u16*)(b + 0x1e) = 0x1000;
        *(u16*)(b + 0x1c) = 0x1000;
        *(u16*)(b + 0x22) = 0x1000;
        *(u32*)(a + 0x30) = RE_GLOBAL(0x005F29CC, u32);
        *(u32*)(a + 0x24) = RE_GLOBAL(0x005F29CC, u32);
        *(u32*)(a + 0x2c) = RE_GLOBAL(0x005F29D0, u32);
        *(u32*)(a + 0x28) = RE_GLOBAL(0x005F29D0, u32);
        *(u32*)(b + 0x30) = RE_GLOBAL(0x005F29B8, u32);
        *(u32*)(b + 0x2c) = RE_GLOBAL(0x005F29B8, u32);
        *(u32*)(b + 0x28) = RE_GLOBAL(0x005F29B8, u32);
        *(u32*)(b + 0x24) = RE_GLOBAL(0x005F29B8, u32);
        TitleText_Place((s32)t, (u8)i, 1.0f);
    }
    TitleText_Start((s32)t, 0x3f266666, 0xc1600000);
    return t;
}
RE_HOOK(0x00454944, TitleText_Create);

// 0045a78f: line buffers of a credits state: slots 2..15 get 0x80 bytes, slots 0/1 0x1000 bytes
void __cdecl Credits_AllocLines(s32 c)
{
    u32* lines = (u32*)(c + 0x18);
    for (u8 i = 0; i < 0x10; i++) {
        if (i >= 2) {
            lines[i] = (u32)gsys_malloc(0x80, 0);
            FE_ASSERT(lines[i] != 0, "c->Mid[i-2]", "title.c", 0x19b8);
        }
    }
    lines[0] = (u32)gsys_malloc(0x1000, 0);
    lines[1] = (u32)gsys_malloc(0x1000, 0);
    FE_ASSERT(lines[0] != 0 && lines[1] != 0, "c->Left && c->Right", "title.c", 0x19be);
    *(u32*)(c + 0x58) = 0;
    *(f32*)(c + 0x5c) = 18.5f;
}
RE_HOOK(0x0045A78F, Credits_AllocLines);

RE_FUNC(0x0046FA6C, void, __cdecl, Model_LoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004876F2, void, __cdecl, SfxObj_InitEffects, (void));

// 0045c9b9: 0x50 byte ending-shuttle state; loads the 18 model packages listed at 0x005f3290 (16
// bytes apiece, name first), picks a random one (+1)
void* __cdecl Ending_CreateShuttle(void)
{
    u8* s = (u8*)gsys_malloc(0x50, 0);
    FE_ASSERT(s != NULL, "mb", "title.c", 0x1d4f);
    memset(s, 0, 0x50);
    for (u8 i = 0; i < 0x12; i++)
        Model_LoadPackage(*(const char**)((u8*)RE_ADDR(0x005F3290) + i * 16), NULL, 0, 0);
    SfxObj_InitEffects();
    *(u32*)s = 2;
    s[1] = (u8)(crt_rand() % 0x12);
    *(u32*)(s + 4) = 0;
    *(u32*)(s + 8) = 0;
    *(u32*)(s + 0x10) = 0;
    return s;
}
RE_HOOK(0x0045C9B9, Ending_CreateShuttle);

RE_FUNC(0x0046F44C, void, __cdecl, Frame_FromMatrix, (void* out, HalMatrix* m));
RE_FUNC(0x005685B0, void, __thiscall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x0056E960, void, __fastcall, hal_ClearObjectViewFlags, (void* obj));
RE_FUNC(0x004155AD, void*, __cdecl, Glow_Create, (void* inst));
RE_FUNC(0x004153E0, void, __cdecl, Glow_Draw, (void* glow, f32* eye, f32 speed));
RE_FUNC(0x004815A1, u32, __cdecl, Sfx_AttachCraftGlows, (u8* glow, void* inst));
RE_FUNC(0x00481C4E, void, __cdecl, Sfx_AnimateGlows, (u8* glow, void* unused, f32 dt));
RE_FUNC(0x00481D18, void, __cdecl, Sfx_DrawGlows, (u8* glow, void* inst, void* view));
RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (void* inst));
RE_FUNC(0x0059E570, int, __cdecl, crt_strcmp, (const char* a, const char* b));
RE_FUNC(0x004706D7, void*, __cdecl, Model_CreateInst, (const char* name));
u32 __cdecl Input_GetMenuKeys(u32 player);
void __cdecl Bridge_ApplyTransform(u8* a, u8* b, u8* ta, u8* tb, f32 roll);

// the ending shuttle table at 0x005f3290: 18 records of 16 bytes
//   +0 package name, +4 model instance name, +8 scale (f32), +0xc y offset (f32)
#define ENDSHUTTLE_REC(i) ((u8*)RE_ADDR(0x005F3290) + (u32)(i) * 16)

// 0045ca82: one frame of the shuttle on the ending screen. The 0x50 byte state `s`: +0 phase (0 grow in,
// 1 hold 15 s or until a button, 2 shrink and swap to the next model), +1 model number, +4 phase timer,
// +8 size 0..1, +0xc spin angle, +0x10 model instance, +0x14 glow, +0x18 engine glows.
// Also rebuilds the small fixed scene (view list at 0x6497a8 and a node at 0x64a830/0x64a9d0) every call.
// Quirk: Sfx_DrawGlows gets the fixed view list 0x6497a8, not `view`.
void __cdecl Ending_UpdateShuttle(void* view, u8* s, f32 fade, f32 dt)
{
    HalMatrix mtx;
    for (u8 i = 0; i < 4; i++) {
        ((u32*)RE_ADDR(0x00649790))[i] = 0;
        ((u32*)RE_ADDR(0x006497AC))[i] = (u32)&((u32*)RE_ADDR(0x00649790))[i];
    }
    RE_GLOBAL(0x006497A8, void*) = view;
    RE_GLOBAL(0x006497F0, u32) = RE_ADDR(0x0064A9D0);
    hal_MtxIdentity(&mtx);
    Frame_FromMatrix((void*)RE_ADDR(0x006497C0), &mtx);
    RE_GLOBAL(0x0064A83C, u32) = 0;
    RE_GLOBAL(0x0064A838, u32) = 0;
    RE_GLOBAL(0x0064A834, u32) = 0;
    RE_GLOBAL(0x0064A830, u32) = 0;
    RE_GLOBAL(0x0064A844, u32) = 0;
    RE_GLOBAL(0x0064A840, u32) = RE_ADDR(0x0064A9D0);
    hal_MtxSetTranslation((HalMatrix*)RE_ADDR(0x0064A84C), RE_GLOBAL(0x006497C0, f32), RE_GLOBAL(0x006497C4, f32),
                          RE_GLOBAL(0x006497C8, f32));
    RE_GLOBAL(0x0064A9D8, u32) = 0;
    RE_GLOBAL(0x0064A9D4, u32) = 0;
    RE_GLOBAL(0x0064A9D0, u32) = 0;
    RE_GLOBAL(0x0064A9DC, u32) = 0x49000000;
    RE_GLOBAL(0x0064A9E0, u32) = 0;
    RE_GLOBAL(0x0064A9E8, u32) = 0;
    RE_GLOBAL(0x0064A9E4, u32) = 0;
    RE_GLOBAL(0x0064A9F0, u32) = 0;
    hal_ClearObjectViewFlags((void*)RE_ADDR(0x0064A9D0));

#define S_F32(o) (*(f32*)(s + (o)))
#define S_U32(o) (*(u32*)(s + (o)))
    switch (s[0]) {
    case 0:
        S_F32(8) = S_F32(8) + dt;
        if (S_F32(8) > 1.0f) {
            S_F32(8) = 1.0f;
            s[0] = 1;
        }
        break;
    case 1:
        if (S_U32(0x14) != 0) {
            f32 eye[3];
            eye[0] = (f32)(crt_cos((double)(RE_GLOBAL(0x0064A978, f32)) * (double)1.1f * (double)3.1415927f / (double)180.0f) * (double)0.4f);
            eye[1] = (f32)(crt_sin((double)(RE_GLOBAL(0x0064A978, f32)) * (double)1.3f * (double)3.1415927f / (double)180.0f) * (double)0.4f);
            eye[2] = (f32)(crt_sin((double)(RE_GLOBAL(0x0064A978, f32)) * (double)3.1415927f / (double)180.0f) * (double)0.1f + 8.0);
            Glow_Draw((void*)S_U32(0x14), eye, 3.0f);
        }
        if (s[0x18] != 0xff) {
            Sfx_AnimateGlows(s + 0x18, (void*)S_U32(0x10), dt);
            Sfx_DrawGlows(s + 0x18, (void*)S_U32(0x10), (void*)RE_ADDR(0x006497A8));
        }
        S_F32(4) = S_F32(4) + dt;
        if (S_F32(4) > 15.0f || (Input_GetMenuKeys(0) & 0x2000) != 0)
            s[0] = 2;
        break;
    case 2:
        S_F32(8) = S_F32(8) - dt;
        if (!(S_F32(8) >= 0.0f)) {
            if (S_U32(0x10) != 0)
                Model_FreeInst((void*)S_U32(0x10));
            if (S_U32(0x14) != 0) {
                gsys_free((void*)S_U32(0x14));
                S_U32(0x14) = 0;
            }
            s[1] = (u8)(s[1] + (crt_rand() & 1) + 1) % 0x12;
            S_U32(0x10) = (u32)Model_CreateInst(*(const char**)(ENDSHUTTLE_REC(s[1]) + 4));
            FE_ASSERT(S_U32(0x10) != 0, "mb->Instance", "title.c", 0x1db0);
            S_U32(0x14) = (u32)Glow_Create((void*)S_U32(0x10));
            if (*(s16*)(S_U32(0x14) + 2) < 0) {
                gsys_free((void*)S_U32(0x14));
                S_U32(0x14) = 0;
            }
            Sfx_AttachCraftGlows(s + 0x18, (void*)S_U32(0x10));
            if (crt_strcmp(*(const char**)(ENDSHUTTLE_REC(s[1]) + 4), "imp_shuttle") == 0) {
                u8* infoA;
                u8* infoB;
                u8* nodeA = (u8*)Model_FindNode((void*)S_U32(0x10), "wngrot_a", (void**)&infoA);
                u8* nodeB = (u8*)Model_FindNode((void*)S_U32(0x10), "wngrot_b", (void**)&infoB);
                Bridge_ApplyTransform(nodeA, nodeB, infoA, infoB, 115.0f);
            }
            S_F32(8) = 0.0f;
            S_F32(4) = 0.0f;
            s[0] = 0;
        }
        break;
    }
    S_F32(0xc) = (f32)((double)dt * (double)30.0f + (double)S_F32(0xc));
    if ((double)S_F32(8) * (double)fade > (double)0.05f) {
        u8* rec = ENDSHUTTLE_REC(s[1]);
        u8* inst = (u8*)S_U32(0x10);
        HalMatrix* m = (HalMatrix*)(inst + 0x28);
        f32 sc = (f32)((double)Math_SmoothStep(S_F32(8)) * (double)*(f32*)(rec + 8) * (double)0.2f * (double)fade);
        hal_MtxSetScale(m, sc, sc, sc);
        hal_MtxRotateY(m, S_F32(0xc));
        hal_MtxRotateX(m, (f32)(crt_sin((double)RE_GLOBAL(0x0064A978, f32)) * 10.0 + 5.0));
        hal_MtxRotateZ(m, (f32)(crt_sin((double)RE_GLOBAL(0x0064A978, f32) / (double)2.0f) * 2.5));
        hal_MtxAddTranslation(m, 0.0f, (f32)((double)0.1f + (double)*(f32*)(rec + 0xc)), 7.0f);
        // link the model's node at the head of the view's list
        *(u32*)(inst + 0xc) = *(u32*)view;
        if (*(u32*)(inst + 0xc) != 0)
            *(u32*)(*(u32*)(inst + 0xc) + 4) = (u32)(inst + 0xc);
        *(u32*)(inst + 0x10) = 0;
        *(u32*)view = (u32)(inst + 0xc);
    }
#undef S_F32
#undef S_U32
}
RE_HOOK(0x0045CA82, Ending_UpdateShuttle);

// 00455dea: the paged table screen ("h_state"; Passcode_Screen in the map): five 0x1a byte records at a time
// (+0 name (0x14 bytes), +0x14 byte text id, +0x16 u16 of three 5 bit fields), drawn with fonts 0xb, 5 and 8.
// `st` (the 0xa4 byte screen state): +0 phase (0 build the text, 1 slide in, 2 wait 10 s or a key,
// 3 slide out and page), +1 first shown record (s8), +2 page direction (s8, +1 or -1), +4 phase timer,
// +8/+0x58 x/y of the font 0xb layers 1..5, +0x1c/+0x6c x/y of the font 5 layers 2..6, +0x30/+0x80 x/y of the
// font 8 header. `fade` scales the slide offset, `keys` allows the skip keys (player `player`).
// Quirk: the colour cycling of the five name layers reads 3 bytes only; the original local has a 4th
// uninitialised byte that Font_SetLayerColour ignores.
#define g_HsLine1       ((char*)RE_ADDR(0x00649C70))
#define g_HsPool        RE_GLOBAL(0x006493E0, LayerPool*)
#define g_HsHiddenPool  RE_GLOBAL(0x00649708, LayerPool*)
#define g_HsCursor      RE_GLOBAL(0x0064A958, Backdrop*)
#define g_HsCursorSlot  RE_GLOBAL(0x00704254, u8)

void __cdecl Passcode_Screen(s32 tableBase, u8* st, u32 player, f32 dt, f32 fade, s8 keys)
{
    s16 tabs[10] = {0x13d, 0x165, 0x18d, 0, 0x2d, 0x5a, 0x140, 0x168, 0x190, 0};
    char line2[0x80];
    char cols[3][0x30];
    char name[0x14 + 4];
    f32 amp = 0.0f;   // slide amount 0..254 (ebp-8)

    FE_ASSERT(st != NULL, "h_state", "title.c", 0x1350);

    switch (st[0]) {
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
        for (s8 i = (s8)st[1]; i < (s8)st[1] + 5; i++, row++) {
            u8* rec = (u8*)tableBase + i * 0x1a;
            u16 packed = *(u16*)(rec + 0x16);
            u8 grade = (u8)((packed & 0x1f) + ((packed >> 5) & 0x1f) * 2 + ((packed >> 10) & 0x1f) * 4);
            grade >>= 2;
            if (grade >= 0x10)
                grade = 0xf;
            const char* gradeText = TextRes_GetString(grade + 0x92) + 1;
            const char* kindText = TextRes_GetString(rec[0x14]);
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
            Font_SetLayerColour(5, k + 2, (u8*)RE_ADDR(0x005F29C4));
        }
        for (s8 k = 1; k <= 5; k++) {
            Font_SetLayerColour(0xb, k, (u8*)RE_ADDR(0x005F29BC));
            Font_CentreLayer(0xb, k, 1.0f);
        }
        Font_SetTabStops(8, tabs, 7);
        Font_SetText(8, (char*)RE_ADDR(0x005F4400), 1, -0xcd, -0x7a);
        LayerPool_SetPriority(g_HsPool, Font_GetLayer(8, 1), 0x19);
        Font_SetLayerColour(8, 1, (u8*)RE_ADDR(0x005F29C0));
        Font_CentreLayer(8, 1, 1.0f);
        Font_SetLayoutMode(2, 0x280, 0);
        Font_ClearTabStops(0xb);
        Font_ClearTabStops(8);
        Font_ClearTabStops(5);
        for (s8 k = 0; k < 5; k++) {
            FontLayer* l = Font_GetLayer(0xb, k + 1);
            *(f32*)(st + 8 + k * 4) = l->x;
            *(f32*)(st + 0x58 + k * 4) = l->y;
            l = Font_GetLayer(5, k + 2);
            *(f32*)(st + 0x1c + k * 4) = l->x;
            *(f32*)(st + 0x6c + k * 4) = l->y;
            if (k < 1) {
                l = Font_GetLayer(8, k + 1);
                *(f32*)(st + 0x30 + k * 4) = l->x;
                *(f32*)(st + 0x80 + k * 4) = l->y;
            }
        }
        st[0] = 1;
    }
        // fall through
    case 1: {
        f32* timer = (f32*)(st + 4);
        *timer = (f32)((double)dt * (double)1.2717f + (double)*timer);
        if (*timer > 1.0f)
            *timer = 1.0f;
        amp = (f32)((double)*timer * (double)254.0f);
        if (!(*timer < 1.0f || *timer > 1.0f)) {
            *timer = 0.0f;
            st[0] = 2;
        }
        break;
    }
    case 2: {
        f32* timer = (f32*)(st + 4);
        s8 dir = 1;
        *timer = *timer + dt;
        amp = 254.0f;
        if (keys != 0) {
            if (Input_GetMenuKeys(player) & 0x200800) {
                *timer = 10.0f;
                dir = -1;
            }
            if (Input_GetMenuKeys(player) & 0x100400)
                *timer = 10.0f;
        }
        if (*timer >= 10.0f) {
            sndFXStart(0x7b, 0x3c, 0x40);
            st[2] = (u8)dir;
            *timer = 0.0f;
            st[0] = 3;
        }
        break;
    }
    case 3: {
        f32* timer = (f32*)(st + 4);
        *timer = (f32)((double)dt * (double)1.2717f + (double)*timer);
        if (*timer > 1.0f)
            *timer = 1.0f;
        amp = (f32)(((double)1.0f - (double)*timer) * (double)254.0f);
        if (!(*timer < 1.0f || *timer > 1.0f)) {
            st[1] = (u8)((s8)st[1] + (s8)st[2] * 5);
            if ((s8)st[1] >= 10)
                st[1] = 0;
            if ((s8)st[1] < 0)
                st[1] = 5;
            *timer = 0.0f;
            st[0] = 0;
        }
        break;
    }
    }

    for (s8 k = 0; k < 8; k++)
        LayerPool_SetVisible(g_HsHiddenPool, Font_GetLayer(0xb, k), 0);

    for (s8 k = 0; k < 5; k++) {
        f32 ss = Math_SmoothStep((f32)((double)1.0f - (double)amp * (double)fade / (double)254.0f));
        volatile f32 off = (f32)((double)ss * (double)350.0f);
        if (st[0] == 3)
            off = (f32)((double)off * (double)-1.0f);
        off = (f32)((double)off * (double)1.5f);
        Font_SetLayerAlpha(0xb, k + 1, -1);
        FontLayer* l = Font_GetLayer(0xb, k + 1);
        f32 sign = k < 2 ? -1.0f : 1.0f;
        l->y = (f32)((double)sign * (double)off + (double)*(f32*)(st + 0x58 + k * 4));
        Font_SetLayerAlpha(5, k + 2, -2);
        l = Font_GetLayer(5, k + 2);
        l->y = (f32)((double)*(f32*)(st + 0x6c + k * 4) + (double)off);
        if (k < 1) {
            Font_SetLayerAlpha(8, k + 1, -2);
            l = Font_GetLayer(8, k + 1);
            l->y = (f32)((double)*(f32*)(st + 0x80 + k * 4) + (double)off);
        }
    }

    for (s8 k = 0; k < 5; k++) {
        volatile f32 t = (f32)(crt_sin((double)RE_GLOBAL(0x0064A978, f32) / (double)10.0f +
                                       (double)(4 - k) * (double)3.1415927f / (double)3.0f) * 0.5 + 0.5);
        t = Math_SmoothStep(t);
        volatile f32 u = (f32)((double)1.0f - (double)t);
        u8 rgb[4];
        rgb[0] = (u8)(s32)((double)RE_GLOBAL(0x005F29C8, u8) * (double)t + (double)u * (double)255.0f);
        rgb[1] = (u8)(s32)((double)RE_GLOBAL(0x005F29C9, u8) * (double)t + (double)u * (double)255.0f);
        rgb[2] = (u8)(s32)((double)RE_GLOBAL(0x005F29CA, u8) * (double)t + (double)u * (double)255.0f);
        Font_SetLayerColour(5, k + 2, rgb);
    }

    if (g_HsCursorSlot != 0) {
        FontLayer* l = Backdrop_GetLayer(g_HsCursor);
        s32 row = (s32)g_HsCursorSlot - 1;
        if (row < (s8)st[1] || row >= (s8)st[1] + 5) {
            LayerPool_SetVisible(g_HsPool, l, 0);
        } else {
            l->flags |= 3;
            *(u32*)l->rgba = RE_GLOBAL(0x005F29E0, u32);
            l->scaleX = 3.9f;
            l->scaleY = 3.2f;
            l->x = (f32)((double)-64.0f * (double)l->scaleX);
            l->y = (f32)((double)-16.0f * (double)l->scaleY - (double)93.0f - (double)27.0f +
                         (double)((s32)g_HsCursorSlot - (s8)st[1] - 1) * (double)68.0f);
            l->rgba[3] = (u8)(s32)((crt_sin((double)RE_GLOBAL(0x0064A978, f32) / (double)5.5f) * 15.0 + 75.0) *
                                       (double)amp / 254.0 * (double)fade);
            LayerPool_SetVisible(g_HsPool, l, l->rgba[3] != 0);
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
    hal_MtxIdentity((HalMatrix*)RE_ADDR(0x0064A5D4));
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
    Speech_Init(0, RE_GLOBAL(0x00704252, u8));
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
    hal_MtxIdentity((HalMatrix*)RE_ADDR(0x0064A5D4));
    g_FrontendPool = LayerPool_Create(0x40);
    g_FrontendPool2 = LayerPool_Create(8);
    RE_GLOBAL(0x00649708, LayerPool*) = LayerPool_Create(8);
    g_RenderFrameCount = 0;
    TexAnim_Init(4);
    RE_GLOBAL(0x0064A974, u16) = Glow_LoadTexture("frontend/gold_TM");
    FE_ASSERT(RE_GLOBAL(0x0064A974, u16) != 0xffff, "RefMat != HAL_MATERR", "title.c", 0xb9c);
    Font_LoadEffectMaterials(1);
    Font_Load(g_FrontendPool, 5, 0xd, 0x20);
    Font_Load(g_FrontendPool, 8, 0x11, 0x400);
    Font_Load(RE_GLOBAL(0x00649708, LayerPool*), 0xb, 8, 0x200);
    Font_AddLayersToPool(0xb, 0x14);
    Font_SetLayerColour(5, 8, (u8*)RE_ADDR(0x005F29B8));
    Font_SetLayerColour(5, 10, (u8*)RE_ADDR(0x005F29B8));
    Font_SetLayerColour(5, 12, (u8*)RE_ADDR(0x005F29B8));
    Font_AddLayersToPool(8, 0x14);
    Font_AddLayersToPool(5, 0x14);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 8), 0x19);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 10), 0x19);
    LayerPool_SetPriority(g_FrontendPool, Font_GetLayer(5, 12), 0x19);
    Font_SetLineOffsetFn((void*)Title_GetTextWidth);
    RE_GLOBAL(0x006493EC, FontGlow*) = FontGlow_Create(8, 0x28, 0xe, -0x108, -0x80, 0xb4, 1.35f);
    Font_SetLayerColour(8, 0xe, (u8*)RE_ADDR(0x005F29BC));
    Font_SetLayoutMode(2, 0x280, 0);
    Model_InitSystem();
    Speech_Init(0, RE_GLOBAL(0x00704252, u8));
    RE_GLOBAL(0x0064A960, u32) = 0;
    Shadow_CreateMaterials(150.0f);
    Frontend_NoOp1();
}
RE_HOOK(0x004500A3, Title_InitGoldMedals);

// 00455909: fade the letter sprites of a title text: while alpha < 1 every letter of both rows
// (29 sprites of 0x38 bytes at +0x140 and +0x798) gets the alpha in all four vertex colours, and
// the flag 0x20 is set on the two row layers (+0xa4, +0xe8)
void __cdecl TitleText_Fade(s32 t, f32 a)
{
    u8* p = (u8*)t;
    if (!(a < 1.0f))
        return;
    for (s32 i = 0; i < 0x1d; i++) {
        u8* row[2] = { p + 0x140 + i * 0x38, p + 0x798 + i * 0x38 };
        for (s32 r = 0; r < 2; r++) {
            u8 v = (u8)(s32)((double)a * 255.0);
            row[r][0x33] = v;
            row[r][0x2f] = v;
            row[r][0x2b] = v;
            row[r][0x27] = v;
        }
    }
    *(u32*)(p + 0xa4) |= 0x20;
    *(u32*)(p + 0xe8) |= 0x20;
}
RE_HOOK(0x00455909, TitleText_Fade);

// 00456dde: the volume slider: knob alpha follows `v`, track length follows `max` (127 = full), both
// at screen height y; hidden when v (or the length) is 0
void __cdecl Slider_Update(LayerPool* pool, f32 v, f32 y, u8 max)
{
    Slider* s = RE_GLOBAL(0x00649278, Slider*);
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
    u16 bit;            // +6 flag bit (0 = always shown, unless `global` and the 0x704253 switch is off)
    u16 key;            // +8 matches the caller's `key`
    u8  unk_0a;
    u8  variant;        // +0xb matches the caller's `variant`
} MenuOptionDef;
#define g_MenuOptionDefs ((const MenuOptionDef*)RE_ADDR(0x005F2AC0))
#define g_PlayerFlagWords RE_ARRAY(0x0070423C, u32)

// 00452006: append to the menu `m` (string at +8+4n, state 5 at +0x28+n, row index at +0x74+4n) every
// table row matching `key` and `variant`; `n` is the running count, returned
u8 __cdecl Menu_FindItem(u32 player, Menu* m, u16 key, u8 n, s8 variant)
{
    u8* mb = (u8*)m;
    for (u32 i = 0; i < 7; i++) {
        const MenuOptionDef* d = &g_MenuOptionDefs[i];
        if (d->bit == 0 && d->global != 0 && RE_GLOBAL(0x00704253, u8) == 0)
            continue;
        if (d->key != (u8)key || (u8)variant != d->variant)
            continue;
        u32 flags = (d->global == 0) ? g_PlayerFlagWords[player & 0xff] : g_PlayerFlagWords[1];
        u32 id = (flags & (1u << d->bit)) ? d->textOn : d->textOff;
        *(const char**)(mb + 8 + n * 4) = TextRes_GetString((s32)id);
        mb[0x28 + n] = 5;
        *(u32*)(mb + 0x74 + n * 4) = i;
        n++;
    }
    return n;
}
RE_HOOK(0x00452006, Menu_FindItem);

// 004533a8: the 0x1364 byte star mesh: 0x30 quads (0x34 byte records from +0xa4, vertex indices
// 4n..4n+3 in strip order), a matrix at +0x20, plus pointers to the vertex block (+0x94), index block
// (+0xa64) and quad list (+0x9c, count +0xa0)
void* __cdecl Starfield_Create(void)
{
    u8* m = (u8*)gsys_malloc(0x1364, 0);
    FE_ASSERT(m != NULL, "tl", "title.c", 0xfd1);
    memset(m, 0, 0x1364);
    hal_MtxIdentity((HalMatrix*)(m + 0x20));
    *(u8**)(m + 0x14) = m + 0x50;
    *(u8**)(m + 0x70) = m + 0x94;
    *(u8**)(m + 0x74) = m + 0xa64;
    *(u32*)(m + 0x64) = 0xc0;
    *(u32*)(m + 0x5c) = 0x8260001;
    *(u8**)(m + 0x9c) = m + 0xa4;
    *(u32*)(m + 0xa0) = 0x30;
    for (u32 i = 0; i < 0x30; i++) {
        u8* q = m + 0xa4 + i * 0x34;
        *(u32*)q = 0x9e;
        *(u32*)(q + 4) = 0xd0c9005;
        *(u32*)(q + 8) = 0;
        *(u32*)(q + 8) = 0xffff0000;
        *(u16*)(q + 0xc) = (u16)(i * 4);
        *(u16*)(q + 0xe) = (u16)(i * 4 + 1);
        *(u16*)(q + 0x10) = (u16)(i * 4 + 3);
        *(u16*)(q + 0x12) = (u16)(i * 4 + 2);
        *(u16*)(q + 0x1a) = 0;
        *(u16*)(q + 0x16) = 0;
        *(u16*)(q + 0x22) = 0x1000;
        *(u16*)(q + 0x1e) = 0x1000;
        u32 white = RE_GLOBAL(0x005F29C0, u32);
        *(u32*)(q + 0x30) = white;
        *(u32*)(q + 0x2c) = white;
        *(u32*)(q + 0x28) = white;
        *(u32*)(q + 0x24) = white;
    }
    return m;
}
RE_HOOK(0x004533A8, Starfield_Create);

#define g_MedalShadowBackdrop RE_GLOBAL(0x006497F4, Backdrop*)   // "rebel_sh"/"medal_sh" drop shadow
#define g_MedalShadowLayer    RE_GLOBAL(0x006497A0, FontLayer*)
#define g_MedalShadow2Layer   RE_GLOBAL(0x006493F4, FontLayer*)  // second, fixed shadow
#define g_MedalPoolA          RE_GLOBAL(0x006493F0, LayerPool*)
#define g_MedalPoolB          RE_GLOBAL(0x006493E0, LayerPool*)

// 004581ae: create the two medal shadow layers (the first one is the rebel logo's when `rebel`)
void __cdecl Medal_SetShadow(s8 rebel)
{
    const char* name = rebel ? "rebel_sh" : "medal_sh";
    g_MedalShadowBackdrop = Backdrop_CreateBlank(name, 0x40, 0x40, 1);
    g_MedalShadowLayer = Backdrop_GetLayer(g_MedalShadowBackdrop);
    g_MedalShadowLayer->flags |= 0x8c00003;
    g_MedalShadowLayer->rgba[0] = 10;
    g_MedalShadowLayer->rgba[1] = 0;
    g_MedalShadowLayer->rgba[2] = 0;
    g_MedalShadowLayer->rgba[3] = rebel ? 0xff : 0xc8;
    LayerPool_Add(g_MedalPoolA, g_MedalShadowLayer, 0xf);

    g_MedalShadow2Layer = Backdrop_GetLayer(Backdrop_CreateBlank("medal_sh", 0x40, 0x40, 1));
    g_MedalShadow2Layer->flags |= 0x2400003;
    g_MedalShadow2Layer->rgba[0] = 0;
    g_MedalShadow2Layer->rgba[1] = 0;
    g_MedalShadow2Layer->rgba[2] = 0;
    g_MedalShadow2Layer->rgba[3] = 0xff;
    LayerPool_Add(g_MedalPoolB, g_MedalShadow2Layer, 0xf);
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
    LayerPool_SetVisible(g_MedalPoolA, g_MedalShadowLayer, t > 0.05f ? 1 : 0);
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
    if (g_InputLocked) {
        FontLayer* l = Font_GetLayer(font, layer);
        Font_SetLayoutMode(2, 0x280, 0);
        s16 x = (s16)(s32)(-320.0f + xoff);
        Font_SetText(font, (char*)TextRes_GetString(0xc1), layer, x, 0xbe);
        Font_SetLayerColour(font, layer, (u8*)RE_ADDR(0x005F29C4));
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
    s16 yoff = (s16)(0x14 + (RE_GLOBAL(0x00704253, u8) ? 0x50 : 0));
    u8 row = Frontend_IsLowMemory() ? 1 : 0;
    Font_SetLayoutMode(2, 0x280, 0);
    for (u8 i = 0; i < 10; i++) {
        s16 x = (s16)((i != 8 ? 0 : 0x25) - 0x140);
        s16 y = (s16)(ys[i] - 0x14 - yoff);
        char* text = RE_ARRAY(0x005F2ED0, char*)[row * 10 + i];
        Font_SetText(9, text, i, x, y);
        Font_SetLayerColour(9, i, (u8*)RE_ADDR(0x005F29BC));
        Font_CentreLayer(9, i, scales[i]);
    }
}
RE_HOOK(0x0045B6F9, Intro_InitView);

// 0044ebb1: title transition caption ("\x05" glyph row, font 8 layers 1 and 2) while the screen's
// state byte (+4) is 0. Positions/scales differ on the low-memory path; alpha is `a` * 254.
void __cdecl Title_UpdateTransition(u8* screen, f32 a)
{
    u8 low = Frontend_IsLowMemory();
    if (screen[4] != 0)
        return;
    const char* t1 = low ? "\x05" : "\x06";
    Font_SetText(8, (char*)t1, 1, (s16)((low ? 0xa : 0) - 0x8b), (s16)((low ? 3 : 0) - 0xc1));
    Font_SetText(8, "\x05", 2, -0x86, -0x93);
    FontLayer* l1 = Font_GetLayer(8, 1);
    FontLayer* l2 = Font_GetLayer(8, 2);
    *(u32*)l1->rgba = RE_GLOBAL(0x005F29B8, u32);
    *(u32*)l2->rgba = RE_GLOBAL(0x005F29BC, u32);
    Font_CentreLayer(8, 1, low ? 0.75f : 0.6f);
    Font_CentreLayer(8, 2, 0.6f);
    l1->scaleY = 0.625f;
    l2->scaleY = 0.55f;
    Font_SetLayerAlpha(8, 1, (s8)(s32)(a * 254.0f));
    Font_SetLayerAlpha(8, 2, (s8)(s32)(a * 254.0f));
}
RE_HOOK(0x0044EBB1, Title_UpdateTransition);

RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (u32* view));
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

#define g_FrontendTimer   RE_GLOBAL(0x0064A978, f32)
#define g_IntroNodes      RE_GLOBAL(0x0064A5A8, u32)         // head of the model node list
#define g_IntroDrawList   RE_GLOBAL(0x0064A5B0, FontLayer*)

static void Intro_SetCaptionAlpha(f32 a)
{
    for (u8 i = 0; i < 10; i++)
        Font_SetLayerAlpha(9, i, (s8)(s32)(a * 254.0f));
}

// 0045b1f2: first-time intro (frontend state 10). phase 0 fades the captions in, 1 holds them (2 s, 3 s when the
// 0x704253 switch is on), 2 fades them out; 6 more frames after the fade reaches zero, then it returns.
// With the switch on a model (`obj`, a local the original never assigns) is also spun and queued; that path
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
    f32 holdLimit = RE_GLOBAL(0x00704253, u8) ? 3.0f : 2.0f;
#ifdef RE_V10
    Model_InitSystem();
    Model_LoadPackage("frontend/mempak/mempak", NULL, 0, 0);
    u8* obj = (u8*)Model_CreateInst("mempak");
    Model_SetDrawFlags(obj, NULL, 0x30800000, 0);
    FE_ASSERT(obj != NULL, "Pak != NULL", "title.c", 0x1a97);
#elif defined(RE_FIXES)
    u8* obj = NULL;   // RE_FIXES: skip the model path instead of using an unset pointer
#else
    u8* obj;          // never assigned in the original
#endif
    for (;;) {
        f32 dt = Frontend_GetFrameDelta();
        gsys_PollInput();
        Input_PollMenu();
        g_FrontendTimer = g_FrontendTimer + dt;
        g_IntroNodes = 0;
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
            if (!RE_GLOBAL(0x00704253, u8)) {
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
                    HalMatrix* m = (HalMatrix*)(obj + 0x28);
                    hal_MtxSetScale(m, s, s, s);
                    hal_MtxRotateX(m, -5.0f);
                    f32 ang = (f32)(crt_sin((double)g * (double)1.2f) * 45.0 + 180.0);
                    hal_MtxRotateY(m, ang);
                    hal_MtxAddTranslation(m, 0.0f, 0.5f, 2.4142101f);
                    *(u32*)(obj + 0xc) = g_IntroNodes;
                    if (g_IntroNodes != 0)
                        *(u32*)(*(u32*)(obj + 0xc) + 4) = (u32)(obj + 0xc);
                    *(u32*)(obj + 0x10) = 0;
                    g_IntroNodes = (u32)(obj + 0xc);
                }
            }
        }
        if (done == 1)
            break;
        hal_IsRenderReady();
        hal_BeginFrame();
        g_IntroDrawList = LayerPool_BuildDrawList(g_FrontendPool);
        RE_GLOBAL(0x0064A5B4, u32) = 0;
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    hal_BackendEndScene();
    sndSilence();
    while (!sndIsIdle())
        ;
}
RE_HOOK(0x0045B1F2, Intro_Run);

RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const s32* screen, f32 speed));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool, const s32* screen));
RE_FUNC(0x0042896B, u8, __cdecl, Fade_Update, (LayerPool* pool, const s32* screen, f32 dt));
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
//   l / c / r left / centre / right aligned layers   q mark "quit when done" (+0x60)   m:N screen kind (+0x15; 1 = leave)
//   #:NNN end of the page with a hold time of NNN (+8), flushes the last layer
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
    s32 h = (s32)l->offsets[(u32)l->numChars * 2 - 1] + (s16)Font_GetHeight(9);
    *curY = (f32)((double)h * (double)l->scaleY + (double)l->y + 5.0);
}

#define CR_COLON_ASSERT(ch, line) FE_ASSERT((ch) == ':', "chr == ':'", "title.c", line)

// 00459da0: parse one credits page from the script at c[0] into font 9 layers. Returns the mask of the layers
// used, 0 when the page asks for "m:1" (leave). The text buffer starts at -1: the first character after a
// layer start is written to buf[-1] and so lost (kept; harmless as every page begins with a command).
u32 __cdecl Credits_Parse(u32* c)
{
    const char** pp = (const char**)c;
    f32 scale[16] = {0.75f, 0.5f, 0.4f};
    char bufMem[0x82];
    char* buf = bufMem + 1;
    f32 curY = 0.0f;
    f32 groupY = 0.0f;
    bool done = false;
    s32 layer = -1;
    s32 len = -1;
    s32 type = 0;
    s32 prevType;
    s16 groupSize = -1;
    s16 grp = 0;
    char ch;

    Font_SetLayoutMode(2, 0x280, 0);
    while (!done) {
        ch = *(*pp)++;
        if (ch == 0) {
            *pp = *(const char**)((u8*)c + 4);
            *(f32*)((u8*)c + 8) = 5.0f;
            break;
        }
        if (ch != '#') {
            buf[len] = ch;
            len++;
            buf[len] = 0;
            continue;
        }
        ch = *(*pp)++;
        switch (ch) {
        case 's':
            prevType = type;
            ch = *(*pp)++;
            CR_COLON_ASSERT(ch, 0x191b);
            type = **pp - '0';
            (*pp)++;
            goto flush;
        case '#': {
            u32 n = 0;
            ch = *(*pp)++;
            CR_COLON_ASSERT(ch, 0x1970);
            for (;;) {
                ch = *(*pp)++;
                if (ch >= '0' && ch <= '9')
                    n = n * 10 + (u8)(ch - '0');
                else {
                    (*pp)--;
                    break;
                }
            }
            *(f32*)((u8*)c + 8) = (f32)n;
            done = true;
            prevType = type;
        }
        flush:
            if (layer != -1)
                Credits_PlaceLayer(buf, layer, groupSize, grp, scale[prevType], &curY);
            layer++;
            len = 0;
            FE_ASSERT((u32)layer < 0x10, "curr_layer < CREDIT_NUM_LAYERS", "title.c", 0x1935);
            break;
        case 'p': {
            ch = *(*pp)++;
            CR_COLON_ASSERT(ch, 0x193a);
            s16 gap = (s16)(**pp - '0');
            (*pp)++;
            FE_ASSERT(gap <= 9, "gap <= 9", "title.c", 0x193c);
            curY = (f32)((double)(s32)(gap * (s16)Font_GetHeight(9)) / (double)2.0f + (double)curY);
            break;
        }
        case 'g':
            ch = *(*pp)++;
            CR_COLON_ASSERT(ch, 0x1942);
            groupSize = (s16)(**pp - '0');
            (*pp)++;
            FE_ASSERT(groupSize >= 1 && groupSize <= 3, "curr_groupsize >= 1 && curr_groupsize <= 3", "title.c", 0x1944);
            groupY = curY;
            break;
        case 'e':
            ch = *(*pp)++;
            CR_COLON_ASSERT(ch, 0x194a);
            grp = (s16)(**pp - '0');
            (*pp)++;
            FE_ASSERT(grp >= 1 && grp <= groupSize, "grp >= 1 && grp <= curr_groupsize", "title.c", 0x194c);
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
            ((u8*)c)[0x60] = 1;
            break;
        case 'c':
            Font_SetLayoutMode(2, 0x280, 0);
            grp = 0;
            break;
        case 'm':
            ch = *(*pp)++;
            CR_COLON_ASSERT(ch, 0x1965);
            ((u8*)c)[0x15] = (u8)(**pp - '0');
            (*pp)++;
            if (((u8*)c)[0x15] == 1)
                return 0;
            break;
        default:
            FE_ASSERT(false, "FALSE", "title.c", 0x1983);
            break;
        }
    }

    u32 mask = (layer == 0 || layer == -1) ? 0 : (1u << (u32)layer) - 1;
    f32 minY = 2000.0f;
    f32 maxY = 0.0f;
    for (u32 i = 0; i < 0x10; i++) {
        if (!(mask & (1u << i)))
            continue;
        FontLayer* l = Font_GetLayer(9, (u16)i);
        f32 y = l->y;
        minY = (minY < y || y != y) ? minY : y;   // (compare result on NaN keeps minY)
        f32 bottom = (f32)(((double)(s32)((s32)l->offsets[(u32)l->numChars * 2 - 1] + (s16)Font_GetHeight(9))) *
                               (double)l->scaleY + (double)l->y);
        maxY = (maxY > bottom) ? maxY : bottom;
    }
    for (u32 i = 0; i < 0x10; i++) {
        if (!(mask & (1u << i)))
            continue;
        FontLayer* l = Font_GetLayer(9, (u16)i);
        l->y = (f32)((double)l->y - ((double)maxY - (double)minY) / (double)2.0f);
    }
    return mask;
}
RE_HOOK(0x00459DA0, Credits_Parse);

// 0045a869: lay the parsed page out on screen: the script text (c[0]) is split into the left (tab separated
// first column, c[6]) and right (c[7]) text blocks and up to 14 middle lines (c[8..], '#' starts one) while
// y runs down from -(scroll) - 170 in half line advances; only lines with y in -170..170 are kept
// (flag `inView`). '~' ends the credits (Credits_Free, returns 1), a line past y = 170 ends the page.
// Sets the visible-line mask (+0x10) and advances the scroll (+0x58) by dt * speed (+0x5c) * 1.007813.
u32 __cdecl Credits_Layout(u32* c, f32 dt)
{
    char* lines[16];
    u16 len[16];
    f32 lineY[16];
    f32 yTop = 0.0f;
    bool haveTop = false;
    bool inView = false;
    bool done = false;
    u8 curLine = 0;
    u8 midMax = 2;
    u8 midIdx = 2;
    f32 y;
    const char* p;

    for (u8 i = 0; i < 16; i++)
        lines[i] = (char*)c[6 + i];
    for (u8 i = 0; i < 16; i++) {
        LayerPool_SetVisible(RE_GLOBAL(0x006493E0, LayerPool*), Font_GetLayer(9, i), 0);
        lines[i][0] = 0;
        len[i] = 0;
    }
    p = *(const char**)c;
    y = (f32)(-(double)*(f32*)((u8*)c + 0x58) - (double)170.0f);
    while (!done) {
        char ch = *p++;
        if (ch == 0)
            break;
        if (ch == '~') {
            ((u8*)c)[0x15] = 0;
            Credits_Free((u8*)c);
            return 1;
        }
        if (ch == '\t') {
            curLine = 1;
            continue;
        }
        if (ch == '#') {
            FE_ASSERT(midIdx < 16, "curr_mid_layer<16", "title.c", 0x19f8);
            curLine = midIdx;
            if (inView) {
                midIdx++;
                midMax = midIdx;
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
    Font_SetText(9, (char*)c[6], 0, -7, (s16)(s32)yTop);
    FE_ASSERT(crt_strlen((char*)c[6]) < 4000, "strlen(c->Left) < 4000", "title.c", 0x1a21);
    FontLayer* l = Font_GetLayer(9, 0);
    l->scaleY = 0.5f;
    l->scaleX = 0.5f;
    Font_SetLayoutMode(1, 0, 0);
    Font_SetText(9, (char*)c[7], 1, 7, (s16)(s32)yTop);
    FE_ASSERT(crt_strlen((char*)c[7]) < 4000, "strlen(c->Right) < 4000", "title.c", 0x1a28);
    l = Font_GetLayer(9, 1);
    l->scaleY = 0.5f;
    l->scaleX = 0.5f;
    Font_SetLayoutMode(2, 0x280, 0);
    for (u8 i = 2; i < midIdx; i++) {
        Font_SetText(9, (char*)c[6 + i], i, -0x140, (s16)(s32)lineY[i]);
        FE_ASSERT(crt_strlen((char*)c[6 + i]) < 0x80, "strlen(c->Mid[i-2]) < 128", "title.c", 0x1a31);
        Font_CentreLayer(9, i, 0.6f);
    }
    c[4] = (1u << midMax) - 1;
    *(f32*)((u8*)c + 0x58) =
        (f32)((double)dt * (double)*(f32*)((u8*)c + 0x5c) * (double)1.0078130f + (double)*(f32*)((u8*)c + 0x58));
    return 0;
}
RE_HOOK(0x0045A869, Credits_Layout);
void __cdecl Credits_Update(u32* c, f32 a, f32 dt);

#define CR_U8(c, off)  (*(u8*)((u8*)(c) + (off)))
#define CR_U32(c, off) (*(u32*)((u8*)(c) + (off)))
#define CR_F32(c, off) (*(f32*)((u8*)(c) + (off)))

// 00459b05: credits state machine. c+0x14 state: 0 parse the next page, 1 fade in (t += 3 dt),
// 2 hold (c+8 counts down from 6 s), 3 fade out, 4 the page is laid out line by line while fading in
// (used when the script flag c+0x15 is set). c+0x10 is the mask of used layers (font 9), c+0xc the fade
// value t; `a` scales the final alpha.
void __cdecl Credits_Update(u32* c, f32 a, f32 dt)
{
    switch (CR_U8(c, 0x14)) {
    case 0:
        CR_U32(c, 0x10) = Credits_Parse(c);
        if (CR_U32(c, 0x10) != 0) {
            for (u8 i = 0; i < 16; i++)
                if (!(CR_U32(c, 0x10) & (1u << i)))
                    LayerPool_SetVisible(RE_GLOBAL(0x006493E0, LayerPool*), Font_GetLayer(9, i), 0);
            CR_F32(c, 0xc) = 0.0f;
            CR_U8(c, 0x14) = 1;
        } else if (CR_U8(c, 0x15) == 1) {
            Credits_AllocLines((s32)c);
            CR_F32(c, 0xc) = 0.0f;
            CR_U8(c, 0x14) = 4;
            break;
        }
        // fall through
    case 1: {
        double t = (double)dt * (double)3.0f + (double)CR_F32(c, 0xc);
        CR_F32(c, 0xc) = (f32)t;
        if (!((double)CR_F32(c, 0xc) <= 1.0)) {
            CR_F32(c, 8) = 6.0f;
            CR_F32(c, 0xc) = 1.0f;
            CR_U8(c, 0x14) = 2;
        }
        break;
    }
    case 2:
        CR_F32(c, 8) = (f32)((double)CR_F32(c, 8) - (double)dt);
        if (CR_F32(c, 8) < 0.0f) {
            if (CR_U8(c, 0x60) != 0)
                RE_GLOBAL(0x0064984C, u8) = 1;
            else
                CR_U8(c, 0x14) = 3;
        }
        break;
    case 3:
        CR_F32(c, 0xc) = (f32)((double)CR_F32(c, 0xc) - (double)dt * (double)3.0f);
        if (CR_F32(c, 0xc) < 0.0f) {
            CR_F32(c, 0xc) = 0.0f;
            CR_U8(c, 0x14) = 0;
        }
        break;
    case 4:
        CR_F32(c, 0xc) = (f32)((double)dt / (double)3.0f + (double)CR_F32(c, 0xc));
        if (!(CR_F32(c, 0xc) <= 1.0f))
            CR_F32(c, 0xc) = 1.0f;
        if (Credits_Layout(c, dt) & 0xff) {
            char ch;
            do {
                ch = **(char**)c;
                (*(char**)c)++;
            } while (ch != 0x7e);
            CR_F32(c, 0xc) = 0.0f;
            CR_U8(c, 0x14) = 0;
        }
        break;
    }
    u8 alpha = (u8)(s32)((double)CR_F32(c, 0xc) * (double)a * (double)254.0f);
    for (u8 i = 0; i < 16; i++)
        if (CR_U32(c, 0x10) & (1u << i))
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
    Backdrop* bg = Backdrop_Load("credits", 2, 0x40, 0x1e, NULL, RE_GLOBAL(0x00704FF0, u32));
    RE_GLOBAL(0x0064A474, Backdrop*) = bg;
    Credits_InitView();
    LayerPool_Add(g_FrontendPool, Backdrop_GetLayer(bg), 0xa);
    LayerPool_SetVisible(g_FrontendPool, Backdrop_GetLayer(bg), 1);
    Backdrop_SetPosition(bg, (s16)0xfec0, (s16)0xff6a);
    FontLayer* shade = Backdrop_GetLayer(Backdrop_CreateBlank("medal_sh", 0x40, 0x40, 1));
    RE_GLOBAL(0x006493F4, FontLayer*) = shade;
    shade->flags |= 0x2400003;
    shade->rgba[0] = 0;
    shade->rgba[1] = 0;
    shade->rgba[2] = 0;
    shade->rgba[3] = 0xff;
    LayerPool_Add(g_FrontendPool2, shade, 0xf);
    u32* c = Credits_Alloc();
    g_FrontendTimer = 0.0f;
    f32 scrollA = 1.0f;
    f32 clock = 0.0f;
    u8 musicStarted = 0;
    u8 done = 0;
    u32 phase = 0;
    RE_GLOBAL(0x0064984C, u8) = 0;
    f32 shown = 1.0f;
    for (;;) {
        f32 dt = Frontend_GetFrameDelta();
        dt = dt * 0.9744f;
        gsys_PollInput();
        Input_PollMenu();
        g_FrontendTimer = dt * 30.0f + g_FrontendTimer;
        crt_rand();
        clock = clock + dt;
        if (!(clock <= 0.5f) && !musicStarted) {
            RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay(0x20, 0x5e, Audio_GetSongData(0x5e), NULL);
            musicStarted = 1;
        }
        g_IntroNodes = 0;
        switch (phase) {
        case 0:
            shown = shown - dt * 1.5f;
            if (shown < 0.0f)
                shown = 0.0f;
            Credits_Update(c, scrollA, dt);
            if (RE_GLOBAL(0x0064984C, u8) != 0 || (Input_GetMenuKeys(player) & 0xd000) != 0)
                phase = 1;
            break;
        case 1:
            scrollA = scrollA - dt;
            if (scrollA < 0.0f)
                scrollA = 0.0f;
            Credits_Update(c, 1.0f, dt);
            if (scrollA == 0.0f && !Fade_IsActive()) {
                Fade_Begin(g_FrontendPool2, (const s32*)RE_ADDR(0x0064A5A8), 16.0f);
                sndSeqVolume(0, 400, RE_GLOBAL(0x0064A47C, u32), 1);
                phase = 2;
            }
            break;
        case 2:
            if (Fade_Update(g_FrontendPool2, (const s32*)RE_ADDR(0x0064A5A8), dt))
                done = 1;
            break;
        }
        if (shown > 0.05f) {
            FontLayer* l = RE_GLOBAL(0x006493F4, FontLayer*);
            l->scaleX = Math_SmoothStep(shown) * 5.0f;
            l->scaleY = Math_SmoothStep(shown) * 5.0f;
            l = RE_GLOBAL(0x006493F4, FontLayer*);
            l->x = -128.0f * l->scaleX;
            l = RE_GLOBAL(0x006493F4, FontLayer*);
            l->y = -128.0f * l->scaleY;
        }
        LayerPool_SetVisible(g_FrontendPool2, RE_GLOBAL(0x006493F4, FontLayer*), shown > 0.05f ? 1 : 0);
        if (done == 1)
            break;
        hal_IsRenderReady();
        hal_BeginFrame();
        g_IntroDrawList = LayerPool_BuildDrawList(g_FrontendPool);
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        hal_FinishView();
        g_IntroDrawList = LayerPool_BuildDrawList(g_FrontendPool2);
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_ScreenshotKey();
    }
    hal_BackendEndScene();
    Fade_End(g_FrontendPool2, (const s32*)RE_ADDR(0x0064A5A8));
    Title_Shutdown(0);
    sndSilence();
    while (!sndIsIdle())
        ;
    snd_HwCallLocked();
}
RE_HOOK(0x00459483, Credits_Run);

RE_FUNC(0x004C8516, char*, __cdecl, TextTable_Lookup, (const char* key));   // original takes one arg here
void __cdecl Glow_MapCanopy(HalObject* obj, HalMatrix* m, HalVec3* eye);   // craft_fx.c

// 004576e9: the medal "flash" model that circles in the tally. `t` is the fade (nothing at <= 0.05),
// `timer` the front end clock in 1/30 s. Wobbles the canopy mapping, scale/rotation of the model at
// 0x6493f8 and queues its node (model+0xc) on the view's node list; view[1] = light block 0x5f2d60.
void __cdecl Tally_UpdateFlash(u32* view, f32 t, f32 timer)
{
    if (!(t > 0.05f))
        return;
    u8* model = RE_GLOBAL(0x006493F8, u8*);
    HalMatrix* m = (HalMatrix*)(model + 0x28);
    RE_GLOBAL(0x005F2DD0, f32) = (f32)crt_sin((double)timer / (double)45.0f);
    RE_GLOBAL(0x005F2DD4, f32) = (f32)crt_cos((double)timer / (double)45.0f);
    RE_GLOBAL(0x005F2DD8, u32) = 0;
    hal_VecNormalize((HalVec3*)RE_ADDR(0x005F2DD0));
    f32 eye[3];
    eye[0] = (f32)(crt_cos((double)timer * (double)1.1f * (double)3.1415927f / (double)180.0f) * 0.4);
    eye[1] = (f32)(crt_sin((double)timer * (double)1.3f * (double)3.1415927f / (double)180.0f) * 0.4);
    eye[2] = (f32)(crt_sin((double)timer * (double)3.1415927f / (double)180.0f) * 0.1 + 8.0);
    Glow_MapCanopy(**(HalObject***)RE_ADDR(0x0064A478), m, (HalVec3*)eye);
    f32 sc = (f32)((double)t * (double)1.65f * (double)1.075f);
    hal_MtxSetScale(m, sc, sc, sc);
    double rx = crt_sin((double)timer / (double)39.0f) * 2.5 + 180.0;
    hal_MtxRotateX(m, (f32)(crt_sin((double)timer / (double)67.0f) * 1.2 + rx));
    double ry = crt_sin((double)timer / (double)47.0f) * 2.5;
    hal_MtxRotateY(m, (f32)(crt_sin((double)timer / (double)53.0f) * 1.1 + ry));
    hal_MtxRotateZ(m, (f32)((double)Math_SmoothStep(t) * (double)360.0f + (double)180.0f));
    hal_MtxAddTranslation(m, 0.0f, -0x1.99999cp-4f, 15.0f);   // 0xbdccccce (not -0.1f)
    view[1] = RE_ADDR(0x005F2D60);
    Model_SetDrawFlags(model, NULL, 0x20, 0x100000);
    *(u32*)(model + 0xc) = view[0];
    if (*(u32*)(model + 0xc) != 0)
        *(u32*)(*(u8**)(model + 0xc) + 4) = (u32)(model + 0xc);
    *(u32*)(model + 0x10) = 0;
    view[0] = (u32)(model + 0xc);
}
RE_HOOK(0x004576E9, Tally_UpdateFlash);

// 004583e4: "ty_complete"/"ty_failed"/"ty_over" result banner: a 64x64 blank backdrop named after the
// result (+ language suffix unless result 3), stored in 0x64aa14, scaled by 1.0 and put in the pool.
void __cdecl Tally_ShowResult(u8 result)
{
    const char* names[4] = {(const char*)RE_ADDR(0x005F46A4), (const char*)RE_ADDR(0x005F46BC), (const char*)RE_ADDR(0x005F46D4),
                            (const char*)RE_ADDR(0x005F46E8)};
    f32 scale[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    char name[0x40];
    u8 lang = RE_GLOBAL(0x00704226, u8);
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
    RE_GLOBAL(0x0064AA14, FontLayer*) = l;
    l->flags |= 0x6c00003;
    *(u32*)l->rgba = RE_GLOBAL(0x005F29DC, u32);
    l->rgba[3] = 0;
    l->scaleX = scale[result];
    l->scaleY = scale[result];
    l->x = -224.0f * l->scaleX;
    l->y = -96.0f * l->scaleY;
    LayerPool_Add(RE_GLOBAL(0x006493E0, LayerPool*), l, 0xf);
    LayerPool_SetVisible(RE_GLOBAL(0x006493E0, LayerPool*), l, 1);
}
RE_HOOK(0x004583E4, Tally_ShowResult);


u8 __cdecl Medal_Earned(s8 level, MissionStats* s);   // medals.c
MedalRequirement* __cdecl Medal_GetRequirement(u8 level, u8 medalType);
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
    u8 oldRank = RE_ARRAY(0x00704940, u8)[1];
    u8* medals = (u8*)RE_ADDR(0x0070494C);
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
    RE_ARRAY(0x00704940, u8)[1] = rank;
    Save_ResetPakState();
    Medals_UpdateCheatUnlocks(medals);
    Save_StoreCurrent(RE_GLOBAL(0x00704224, u8));
    Save_ClearDirtyFlag();

    const u16* resultText = (const u16*)RE_ADDR(0x005F2EC8);
    Font_SetText(8, (char*)TextRes_GetString(resultText[b]), 0xe, -320, -100);
    Font_SetText(8, (char*)TextRes_GetString(resultText[b]), 0xf, -319, -98);
    Font_SetText(5, (char*)TextRes_GetString(a), 0, -320, -140);
    Font_SetText(5, (char*)TextRes_GetString(a), 1, -319, -138);
    s8 lives = RE_ARRAY(0x00704940, s8)[0];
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
                crt_sprintf(out, TextRes_GetString(0xca), (u32)*(u16*)((u8*)s + 0xc));
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xcf), (u32)req->minScore);
                break;
            case 2:
                crt_sprintf(out, TextRes_GetString(0xcb), (u32)pct);
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xd0), (u32)req->minPercent);
                break;
            case 3:
                crt_sprintf(out, TextRes_GetString(0xcc), (u32)*((u8*)s + 0xe));
                crt_sprintf(textA + crt_strlen(textA), TextRes_GetString(0xd1), (u32)req->minLives);
                break;
            case 4:
                crt_sprintf(out, TextRes_GetString(0xcd), (u32)*((u8*)s + 0xf));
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
        Font_SetLayerColour(8, i, (u8*)RE_ADDR(0x005F29B8));
        if (i & 1)
            LayerPool_SetPriority(RE_GLOBAL(0x006493E0, LayerPool*), Font_GetLayer(8, i), 0x19);
    }
    Font_SetLayerColour(8, 2, (u8*)RE_ADDR(0x005F29BC));
    Font_CentreLayer(8, 2, 1.1f);
    Font_CentreLayer(8, 3, 1.1f);
    Font_SetLayerColour(8, 4, (u8*)RE_ADDR(0x005F29C4));
    Font_SetLayerColour(8, 6, (u8*)RE_ADDR(0x005F29C4));
    Font_SetLayerColour(8, 8, (u8*)RE_ADDR(0x005F29D4));
    Font_SetLayerColour(8, 0xa, (u8*)RE_ADDR(0x005F29D8));
    Font_SetLayerColour(8, 0xc, (u8*)RE_ADDR(0x005F29BC));
    Font_SetLayerColour(8, 0xe, (u8*)RE_ADDR(0x005F29C4));
    for (u16 i = 0; i < 4; i++) {
        if (i & 1) {
            Font_SetLayerColour(5, i, (u8*)RE_ADDR(0x005F29B8));
            LayerPool_SetPriority(RE_GLOBAL(0x006493E0, LayerPool*), Font_GetLayer(5, i), 0x19);
        } else {
            Font_SetLayerColour(5, i, (u8*)RE_ADDR(0x005F29BC));
        }
        Font_CentreLayer(5, i, (i < 2) ? 0.8f : 0.75f);
    }
    RE_GLOBAL(0x006492E4, u16) = 0;
    RE_GLOBAL(0x006492E0, f32) = 5.0f;
    RE_GLOBAL(0x0064985C, u16) = 0;
    return medals[a];
}
RE_HOOK(0x004586BE, Tally_BuildText);



// 0044ed23: build the title logo: the 64x32 "logo" backdrop (scale 1.075 * 1.25), a copy of its layer at
// 0x649808 (the shadow, offset +5/+5, black, with its own tile map "LogoShadowLayer.map" that is 0xffff
// everywhere except the last row/column) and the 32x32 "the_headN" pilot head, N chosen by the highest
// set progress bit among 0x80..0x40000.
void __cdecl Title_CreateLogo(void)
{
    RE_GLOBAL(0x006497F8, Backdrop*) = Backdrop_CreateBlank("logo", 0x40, 0x20, 0);
    FontLayer* l = Backdrop_GetLayer(RE_GLOBAL(0x006497F8, Backdrop*));
    l->flags |= 3;
    l->scaleY = 1.075f;
    l->scaleX = 1.075f;
    l->scaleX = l->scaleX * 1.25f;
    Backdrop_SetPosition(RE_GLOBAL(0x006497F8, Backdrop*), (s16)(s32)((double)-194.0f * (double)l->scaleX), -197);
    LayerPool_Add(RE_GLOBAL(0x006493E0, LayerPool*), l, 0x23);
    FontLayer* shadow = (FontLayer*)RE_ADDR(0x00649808);
    hal_MemCopy(shadow, l, 0x30);
    shadow->x = l->x + 5.0f;
    shadow->y = l->y + 5.0f;
    shadow->rgba[0] = 0;
    shadow->rgba[1] = 0;
    shadow->rgba[2] = 0;
    shadow->rgba[3] = 0;
    shadow->materials = (u16*)gsys_malloc((u32)l->numChars * 2 * l->unk_0a, 0);
    FE_ASSERT(shadow->materials != NULL, "LogoShadowLayer.map", "title.c", 0x9fd);
    hal_MemCopy(shadow->materials, l->materials, (u32)l->numChars * 2 * l->unk_0a);
    for (u16 y = 0; y < l->unk_0a - 1; y++)
        for (u16 x = 0; x < l->numChars - 1; x++)
            shadow->materials[(u32)y * l->numChars + x] = 0xffff;
    LayerPool_Add(RE_GLOBAL(0x006493E0, LayerPool*), shadow, 0x25);

    u16 head = 0;
    u32 prog = RE_GLOBAL(0x00704248, u32);
    for (u16 k = 0; k < 12; k++)
        if (prog & (0x80u << k))
            head = k + 1;
    char name[16];
    crt_sprintf(name, "the_head%d", (s32)head);
    RE_GLOBAL(0x0064A87C, Backdrop*) = Backdrop_CreateBlank(name, 0x20, 0x20, 0);
    FE_ASSERT(RE_GLOBAL(0x0064A87C, Backdrop*) != NULL, "SkywalkerHead", "title.c", 0xa13);
    l = Backdrop_GetLayer(RE_GLOBAL(0x0064A87C, Backdrop*));
    l->flags |= 3;
    Backdrop_SetPosition(RE_GLOBAL(0x0064A87C, Backdrop*), 0xa4, -150);
    LayerPool_Add(RE_GLOBAL(0x006493E0, LayerPool*), l, 0x22);
}
RE_HOOK(0x0044ED23, Title_CreateLogo);


u8 __cdecl Save_NoOp1(void);
u8 __cdecl Save_NoOp2(void);
ProfileProgress* __cdecl Save_GetSlot(u8 slot);
u8 __cdecl Backdrop_ReloadMasked(Backdrop* b, char* name);
u8 __cdecl Frontend_ClearByte(u8* p);
void __cdecl Backdrop_CopyTileIds(Backdrop* dst, Backdrop* src, u32 first);

// Save slot card (0x48 bytes at 0x64a880): +0 Backdrop*, +4/+6 s16 x/y, +8 f32 scale, +0xc progress,
// +0x10 name, +0x14 level text id, +0x15 empty flag, +0x16 level, +0x18 f32 timer, +0x1c f32 alpha,
// +0x20 loaded backdrop id, +0x21 pending image name, +0x41 state (0 loaded, 1 fade out, 2 fade in,
// 3 idle, 4 load pending).

// 0044f489: advance the cards' load/fade state machines. With `arg` (a name) just queue the load.
void __cdecl SaveSlots_Refresh(u32 slot, s32 arg, f32 t)
{
    u8 found = 0;
    u8 id;
    if (arg != 0) {
        crt_strcpy((char*)(SLOT(slot & 0xff) + 0x21), (const char*)arg);
        SLOT(slot & 0xff)[0x41] = 4;
        return;
    }
    for (u8 i = 0; i < 3; i++) {
        if (SLOT(i)[0x41] == 0) {
            found = Frontend_ClearByte(&id);
            break;
        }
    }
    for (u8 n = 0; n < 3; n++) {
        u8 j = (u8)((RE_GLOBAL(0x0064A9CC, s8) + n) % 3);
        u8* c = SLOT(j);
        switch (c[0x41]) {
        case 4:
            if (!(*(f32*)(c + 0x18) <= 0.0f))
                *(f32*)(c + 0x18) = *(f32*)(c + 0x18) - t;
            if (*(f32*)(c + 0x18) <= 0.0f) {
                *(f32*)(c + 0x18) = 0.0f;
                c[0x20] = Backdrop_ReloadMasked(*(Backdrop**)c, (char*)(c + 0x21));
                c[0x16] = 0;
                c[0x41] = 0;
            }
            break;
        case 0:
            if (found == 1) {
                for (u8 k = 0; k < 3; k++) {
                    if (SLOT(k)[0x20] == id) {
                        SLOT(k)[0x16] = 1;
                        SLOT(k)[0x41] = 2;
                        SLOT(k)[0x15] = (crt_strcmp((const char*)(SLOT(k) + 0x21), "empty") == 0);
                        break;
                    }
                }
            }
            break;
        case 1:
            *(f32*)(c + 0x18) = *(f32*)(c + 0x18) - t;
            if (*(f32*)(c + 0x18) < 0.0f) {
                *(f32*)(c + 0x18) = 0.0f;
                c[0x41] = 3;
            }
            break;
        case 2:
            *(f32*)(c + 0x18) = *(f32*)(c + 0x18) + t;
            if (!(*(f32*)(c + 0x18) <= 1.0f)) {
                *(f32*)(c + 0x18) = 1.0f;
                c[0x41] = 3;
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
        FontLayer* l = Backdrop_GetLayer(*(Backdrop**)SLOT(i));
        l->flags &= ~3u;
        f32 a = *(f32*)(SLOT(i) + 0x18) * *(f32*)(SLOT(i) + 0x1c);
        if (a > 0.0f && a < 1.0f)
            l->flags |= 3;
        l->rgba[3] = (u8)(s32)(a * 255.0f);
        LayerPool_SetVisible(g_FrontendPool, l, l->rgba[3] != 0);
    }
}
RE_HOOK(0x0044F489, SaveSlots_Refresh);

// 0044f911: scroll the slot cards (speed 0x649800, position 0x64a9c8 in 0..1). Fades the name texts
// around the turn, and once past the half way mark refills the menu (rotated slots) one time.
void __cdecl SaveSlots_UpdateScroll(u32 a, f32 dt)
{
    f32 ss = 1.0f;
    f32 speed = RE_GLOBAL(0x00649800, f32);
    if (!(speed == 0.0f)) {
        RE_GLOBAL(0x0064A9C8, f32) = (f32)((double)speed * (double)dt / (double)0x1.458e22p+0f + (double)RE_GLOBAL(0x0064A9C8, f32));
        f32 pos = RE_GLOBAL(0x0064A9C8, f32);
        if (!(pos > 0.0f)) {
            RE_GLOBAL(0x00649800, f32) = 0.0f;
            RE_GLOBAL(0x0064A9C8, f32) = 0.0f;
        } else if (!(pos < 1.0f)) {
            RE_GLOBAL(0x00649800, f32) = 0.0f;
            RE_GLOBAL(0x0064A9C8, f32) = 0.0f;
        }
        pos = RE_GLOBAL(0x0064A9C8, f32);
        f32 half = (pos > 0.5f) ? 1.0f - pos : pos;
        ss = Math_SmoothStep(1.0f - half * 2.0f);
        for (s8 i = 0; i < 4; i++)
            Font_SetLayerAlpha(5, i, (s8)(s32)(ss * 254.0f));
        pos = RE_GLOBAL(0x0064A9C8, f32);
        speed = RE_GLOBAL(0x00649800, f32);
        if ((pos > 0.5f && speed > 0.0f) || (pos < 0.5f && speed < 0.0f)) {
            if (RE_GLOBAL(0x0064A968, u8) == 0) {
                RE_GLOBAL(0x0064A9CC, u8) = (u8)SaveSlots_GetSlotIndex((Menu*)a);
                Menu_ShowItems((Menu*)a, 0xf, 0);
                RE_GLOBAL(0x0064A968, u8) = 1;
            }
        }
    }
    RE_GLOBAL(0x00649C68, f32) = ss;
}
RE_HOOK(0x0044F911, SaveSlots_UpdateScroll);

// 0044fb8c: orbit the three cards on a ring (angle from `dt`, 120 degrees apart): position (s16 x, y),
// scale, and the backdrop layers' placement.
void __cdecl SaveSlots_Update(f32 dt)
{
    if (RE_GLOBAL(0x00649800, f32) > 0.0f)
        {
            volatile f32 d = dt - 0x1.555556p-2f;   // the original stores the argument back as f32
            dt = d;
        }
    for (u32 i = 0; i < 3; i++) {
        u8* c = SLOT(i);
        FontLayer* l = Backdrop_GetLayer(*(Backdrop**)c);
        double r = (double)i * (double)0x1.0c157cp+1f;
        *(s16*)(c + 4) = (s16)(s32)(crt_sin(((double)dt + (double)0.5f) * (double)2.0f * (double)3.1415927f + r) * 180.0 - 128.0);
        *(s16*)(c + 6) = (s16)(s32)(crt_cos(((double)dt + (double)0.5f) * (double)2.0f * (double)3.1415927f + r) * 140.0 - 20.0);
        volatile double cs = crt_cos((double)2.0f * (double)dt * (double)3.1415927f + r) * (double)0.37f;
        volatile double cs2 = cs + 1.0;   // keep the (cos*k + 1) - k evaluation order
        *(f32*)(c + 8) = (f32)(cs2 - (double)0.37f);
        f32 sc = *(f32*)(c + 8);
        l->x = (f32)((double)*(s16*)(c + 4) + (1.0 - (double)sc * 640.0 / 640.0) * 0.5 * 256.0);
        l->y = (f32)((double)*(s16*)(c + 6) + (1.0 - (double)sc) * 0.5 * 160.0);
        l->scaleX = (f32)((double)sc * 640.0 / 640.0);
        l->scaleY = sc;
    }
}
RE_HOOK(0x0044FB8C, SaveSlots_Update);

// 0044f0c8: fill the three cards from the saved profiles (bit i of Save_NoOp1() = slot i exists)
void __cdecl SaveSlots_Load(void)
{
    u8 mask = Save_NoOp1();
    RE_GLOBAL(0x0064A9CC, u8) = Save_NoOp2();
    RE_GLOBAL(0x00649C6C, s8) = (s8)((3 - RE_GLOBAL(0x0064A9CC, s8)) % 3);
    for (u32 i = 0; i < 3; i++) {
        char text[0x14];
        u8* c = SLOT(i);
        if (mask & (1u << i)) {
            ProfileProgress* p = Save_GetSlot((u8)i);
            *(ProfileProgress**)(c + 0xc) = p;
            FE_ASSERT(p != NULL, "Slot[i].SavedGame", "title.c", 0xa35);
            u8 level = ((u8*)*(void**)(c + 0xc))[0x16];
            if (level > 0xf)
                level = 0xf;
            crt_sprintf(text, "level%d", (s32)level);
            crt_strcpy((char*)(c + 0x10), (const char*)*(void**)(c + 0xc));
            if (crt_strlen((const char*)(c + 0x10)) != 3)
                crt_strcpy((char*)(c + 0x10), "---");
            c[0x14] = ((u8*)*(void**)(c + 0xc))[0x15];
            u8 medals[0x14];
            Save_UnpackMedals(*(void**)(c + 0xc), medals);
            Title_FormatMedals(medals);
        } else {
            *(u32*)(c + 0xc) = 0;
            c[0x14] = 0;
            crt_strcpy((char*)(c + 0x10), "---");
            crt_sprintf(text, "empty");
            Title_FormatMedals(NULL);
        }
        Backdrop_CopyTileIds(*(Backdrop**)c, RE_GLOBAL(0x0064AAC0, Backdrop*), i * 0x14);
        SaveSlots_Select((u8)i, (s32)text);
        *(f32*)(c + 0x1c) = 1.0f;
        *(f32*)(c + 0x18) = 0.0f;
    }
    SaveSlots_Update((f32)((double)RE_GLOBAL(0x00649C6C, s8) / (double)3.0f));
}
RE_HOOK(0x0044F0C8, SaveSlots_Load);

RE_FUNC(0x0059471A, u8, __fastcall, sndSeqCheck, (u32 seqId));
RE_FUNC(0x0043EA9E, u8, __cdecl, SpeechQueue_Update, (SpeechQueue* q, f32 dt));
void __cdecl Scroller_RequestStop(Scroller* s);
void __cdecl Medal_LoadRequirements(void);
void __cdecl Medal_LoadModel(void);
void __cdecl Medal_Update(u32* list, f32 t, f32 ang, f32 c);

// 00457046: end-of-mission tally (frontend state 3). `result` (0..3) picks the music and text. Phases in
// [state]: 0 text fades in once the intro spin is done, 1 wait for a key (or the second song, once started),
// 2 fade text out, 3 wait >= 1.5 s (result 0 only) or a key, then stop the crawl/music, 4 unused, 5 grow the
// shadow and finish. The intro spin ramps 0..1 (the original's spin direction local is always 1.0).
// The text-fade layer is the byte at +0x2f of the layer at 0x64aa14.
void __cdecl Tally_Run(u8 player, u32* stats, u8 level, u8 result)
{
    u8 done = 0;
    s32 songs[4] = {0x35, 0x36, 0x36, 0x37};
    f32 spinT = 0.0f;
    Title_InitGoldMedals();
    Tally_StartMusic();
    Medal_LoadModel();
    char name[16];
    sprintf(name, "back%d", crt_rand() % 7 + 1);
    Backdrop* bg = Backdrop_Load(name, 2, 0x40, 0x20, NULL, RE_GLOBAL(0x00704FF0, u32));
    RE_GLOBAL(0x0064A474, Backdrop*) = bg;
    LayerPool_Add(g_FrontendPool2, Backdrop_GetLayer(bg), 0xa);
    LayerPool_SetVisible(g_FrontendPool2, Backdrop_GetLayer(bg), 1);
    Backdrop_SetPosition(bg, (s16)0xfec0, (s16)0xff10);
    Tally_ShowResult(result);
    Medal_LoadRequirements();
    u8 spin = Tally_BuildText(stats, level, result);
    Medal_SetSpin(RE_GLOBAL(0x00649404, u32), spin);
    f32 spinDir = 1.0f;
    Medal_SetShadow(spin == 0);
    Tally_SetFontAlpha(0.0f);
    if ((u8)result >= 4)
        gsys_AssertFail("mode < NUM_TALLY_MODES", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\title.c", 0x1526);
    RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay(0x1d, (u16)songs[(u8)result], Audio_GetSongData(songs[(u8)result]), NULL);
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
        g_IntroNodes = 0;
        switch (phase) {
        case 0:
            if (spinT == 1.0f) {
                fadeIn = fadeIn + dt;
                if (!(fadeIn <= 1.0f))
                    fadeIn = 1.0f;
                RE_GLOBAL(0x0064AA14, FontLayer*)->rgba[3] = (u8)(s32)(fadeIn * 255.0f);
                if (fadeIn == 1.0f)
                    phase = 1;
            }
            break;
        case 1:
            if ((Input_GetMenuKeys(player) & 0xd000) != 0 || song2 != 0)
                phase = 2;
            break;
        case 2:
            fadeOut = fadeOut + dt;
            if (!(fadeOut <= 1.0f))
                fadeOut = 1.0f;
            Tally_SetFontAlpha(fadeOut);
            RE_GLOBAL(0x0064AA14, FontLayer*)->rgba[3] = (u8)(s32)((1.0f - fadeOut) * 255.0f);
            if (fadeOut == 1.0f) {
                LayerPool_SetVisible(g_FrontendPool, RE_GLOBAL(0x0064AA14, FontLayer*), 0);
                phase = 3;
            }
            break;
        case 3:
            holdT = holdT + dt;
            if (flagA == 0 && !(holdT <= 1.5f) && result == 0)
                flagA = 1;
            if ((Input_GetMenuKeys(player) & 0xd000) != 0) {
                if (RE_GLOBAL(0x0064A960, u32) != 0)
                    Scroller_RequestStop((Scroller*)RE_GLOBAL(0x0064A960, u32));
                sndFXStart(0x44, 0x6e, 0x40);
                sndSeqVolume(0, 0x6d6, RE_GLOBAL(0x0064A47C, u32), 1);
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
            FontLayer* l = RE_GLOBAL(0x006493F4, FontLayer*);
            l->scaleX = Math_SmoothStep(grow) * 5.0f;
            l = RE_GLOBAL(0x006493F4, FontLayer*);
            l->scaleY = Math_SmoothStep(grow) * 5.0f;
            l = RE_GLOBAL(0x006493F4, FontLayer*);
            l->x = -128.0f * l->scaleX;
            l = RE_GLOBAL(0x006493F4, FontLayer*);
            l->y = -128.0f * l->scaleY;
            LayerPool_SetVisible(g_FrontendPool, RE_GLOBAL(0x006493F4, FontLayer*), 1);
            break;
        }
        default:
            break;
        }
        if (!sndSeqCheck(RE_GLOBAL(0x0064A47C, u32))) {
            reqDelay = reqDelay - dt;
            if (reqDelay < 0.0f) {
                RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay(0xc, 0x1c, Audio_GetSongData(0x1c), NULL);
                song2 = 1;
            }
        }
        if (RE_GLOBAL(0x0064A960, u32) != 0) {
            if (SpeechQueue_Update(RE_GLOBAL(0x0064A960, SpeechQueue*), dt) == 1) {
                sndSeqVolume(0x78, 500, RE_GLOBAL(0x0064A47C, u32), 0);
                RE_GLOBAL(0x0064A960, u32) = 0;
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
            Medal_Update((u32*)RE_ADDR(0x0064A5A8), t, g_FrontendTimer, 0.0f);
            Medal_UpdateFade(t, 0);
        } else {
            f32 t = Math_SmoothStep(spinT);
            Tally_UpdateFlash((u32*)RE_ADDR(0x0064A5A8), t, g_FrontendTimer);
            Medal_UpdateFade(t, 1);
        }
        u32 nodes = g_IntroNodes;
        g_IntroNodes = 0;
        RE_GLOBAL(0x0064A5B4, FontLayer*) = LayerPool_BuildDrawList(g_FrontendPool2);
        g_IntroDrawList = NULL;
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        hal_FinishView();
        g_IntroDrawList = LayerPool_BuildDrawList(g_FrontendPool);
        RE_GLOBAL(0x0064A5B4, u32) = 0;
        g_IntroNodes = nodes;
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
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
    u8* mb = (u8*)m;
    for (u32 i = 0; i < 8; i++) {
        if (mb[0x28 + i] != 5)
            continue;
        u32 row = *(u32*)(mb + 0x74 + i * 4);
        const MenuOptionDef* d = &g_MenuOptionDefs[row];
        u32 id;
        if (d->global == 1) {
            u8 on = (u8)(g_PlayerFlagWords[1] & (1u << (d->bit & 31)));
            if (d->bit == 4 && RE_GLOBAL(0x00649C64, u8) != 0)
                on = 1;
            id = on ? d->textOn : d->textOff;
        } else {
            u32 hit = g_PlayerFlagWords[player & 0xff] & (1u << (d->bit & 31));
            id = hit ? d->textOn : d->textOff;
        }
        *(const char**)(mb + 8 + i * 4) = TextRes_GetString((s32)id);
        s32 y = (s32)(i * 0x24) - (s32)(mb[0x95] * 0x24) / 2 + (s16)M16(m, 0x96);
        Font_SetText(5, *(char**)(mb + 8 + i * 4), (u16)i, -0x140, (s16)y);
    }
}
RE_HOOK(0x00452DB8, Menu_SetItemStates);

// Shared body of Frontend_ProjectPoint (0045af08) and Cutscene_ProjectPoint (00431cbb): compile-time
// identical but for the two scratch tables. Walks the display list of model `a` (+0x20 -> list at +8,
// count at +0xc; vertices at a+0x28, normals at a+0x24). For every triangle (or quad if flag 8) it
// builds, per corner, the unit vertex normal (cached per 6-bit slot in `cache`/`norms`) and projects
// the direction from point `p` to the corner onto the tangent plane, writing the pair
// (1 - x) * scale * 4096, (1 - z) * scale * 4096 as two s16 texture coordinates.
void Model_ProjectLighting(u8* a, HalMatrix* m, f32* p, f32 scale, u16* cache, HalVec3* norms)
{
    for (s32 i = 0; i < 0x40; i++)
        cache[i] = 0xffff;
    u32* dl = *(u32**)(*(u8**)(a + 0x20) + 8);
    s32 count = *(s32*)(*(u8**)(a + 0x20) + 0xc);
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
                    s16* vp = (s16*)(*(u8**)(a + 0x28) + v * 8);
                    HalVec3 in = {(f32)vp[0], (f32)vp[1], (f32)vp[2]};
                    hal_MtxRotateVector(m, &in, out);
                    hal_VecNormalize(out);
                }
                s16* np = (s16*)(*(u8**)(a + 0x24) + (u32)*nidx++ * 8);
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

void __cdecl Frontend_ProjectPoint(s32 a, HalMatrix* m, f32* p, f32 scale)
{
    Model_ProjectLighting((u8*)a, m, p, scale, (u16*)RE_ADDR(0x00649710), (HalVec3*)RE_ADDR(0x00649408));
}
RE_HOOK(0x0045AF08, Frontend_ProjectPoint);

// 00457cfe: place the three medal layers ("layer_2".."layer_0" nodes of the medal model) for a medal
// fade-in. `list` is a 2 dword header (+0 node list head, +4 light block 0x5f2e18); `t` is the fade
// (nothing happens at <= 0.05; all angle math is double: the CRT runs the x87 at 53 bit precision, so
// fdiv f32 of an f32 value is a double division), `ang` a running angle in degrees (drives the light direction, the
// wobble and the three lighting projections), `c` the spin progress. Nodes are pushed on the list
// head with a shared 0x30 byte matrix copied to node+0x1c.
void __cdecl Medal_Update(u32* list, f32 t, f32 ang, f32 c)
{
    if (!(t > 0.05f))
        return;
    void* model = RE_GLOBAL(0x00649404, void*);
    RE_GLOBAL(0x005F2E38, f32) = 0.5f;
    RE_GLOBAL(0x005F2E88, f32) = (f32)crt_sin((double)ang / (double)45.0f);
    RE_GLOBAL(0x005F2E8C, f32) = (f32)crt_cos((double)ang / (double)45.0f);
    RE_GLOBAL(0x005F2E90, f32) = 0.5f;
    hal_VecNormalize((HalVec3*)RE_ADDR(0x005F2E30));
    hal_VecNormalize((HalVec3*)RE_ADDR(0x005F2E88));
    list[1] = RE_ADDR(0x005F2E18);
    Model_SetDrawFlags(model, NULL, 0x20, 0x100000);

    f32 eye[3];
    eye[0] = (f32)(crt_cos((double)ang * (double)1.1f * (double)3.1415927f / (double)180.0f) * 0.9);
    eye[1] = (f32)(crt_sin((double)ang * (double)1.3f * (double)3.1415927f / (double)180.0f) * 0.8);
    eye[2] = (f32)(crt_sin((double)ang * (double)3.1415927f / (double)180.0f) * 0.5 + 6.0);
    HalMatrix* mm = (HalMatrix*)((u8*)model + 0x28);
    Frontend_ProjectPoint(RE_GLOBAL(0x00649840, s32), mm, eye, 0.5f);
    Frontend_ProjectPoint(RE_GLOBAL(0x00649844, s32), mm, eye, 2.5f);
    Frontend_ProjectPoint(RE_GLOBAL(0x00649848, s32), mm, eye, 1.0f);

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
        u8* node = (u8*)Model_FindNode(model, name, NULL);
        FE_ASSERT(node != NULL, "tn", "title.c", 0x1648);
        memcpy(node + 0x1c, &mtx, 0x30);
        *(u32*)node = list[0];
        if (*(u32*)node != 0)
            *(u32*)(*(u8**)node + 4) = (u32)node;
        *(u32*)(node + 4) = 0;
        list[0] = (u32)node;
    }
}
RE_HOOK(0x00457CFE, Medal_Update);


// 00454d04: place letter `a` of the title text `t` on a ring of 29 slots (radius 2.0, starting
// 0.1083 rad before slot 0). Writes the letter quad's 4 vertices (12 byte positions at t+0xdf0,
// 4 per letter: x +-halfwidth along the tangent, y row 0/1 half units, z) and the outward-pointing
// unit normal at t+0x1360 (12 bytes per letter), then sets flag 0x40 in t+0xa4.
void __cdecl TitleText_Place(s32 t, u8 a, f32 b)
{
    u8* tp = (u8*)t;
    f32 ang = ((f32)a * 6.2831855f) / 29.0f - 0.108330786f;
    f32 w = (f32)(s16)Font_GetCharWidth(5, (*(const char**)RE_ADDR(0x005F2D00))[a]);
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
            f32* out = (f32*)(tp + 0xdf0 + v * 0xc);
            out[0] = (col == 0 ? -1.0f : 1.0f) * tangent.x * b + px;
            out[1] = ((f32)row + -0.5f) * 0.5f * b;
            out[2] = (col == 0 ? -1.0f : 1.0f) * tangent.z * b + pz;
            v++;
        }
    }
    HalVec3* n = (HalVec3*)(tp + 0x1360 + a * 0xc);
    n->x = -px;
    n->y = 0.0f;
    n->z = -pz;
    hal_VecNormalize(n);
    *(u32*)(tp + 0xa4) |= 0x40;
}
RE_HOOK(0x00454D04, TitleText_Place);


// Push model node "<fmt><n>" (found in `model`) on the node list `head` with a copy of `mtx`
// (title.c inlines this at every site; assert lines differ).
static void TitleNode_Push(u32* head, void* model, int n, const HalMatrix* mtx, int line)
{
    char name[16];
    sprintf(name, "layer_%d", n);
    u8* node = (u8*)Model_FindNode(model, name, NULL);
    FE_ASSERT(node != NULL, "tn", "title.c", line);
    memcpy(node + 0x1c, mtx, 0x30);
    *(u32*)node = head[0];
    if (*(u32*)node != 0)
        *(u32*)(*(u8**)node + 4) = (u32)node;
    *(u32*)(node + 4) = 0;
    head[0] = (u32)node;
}

// 00455693: draw the title letters model: renders the previous list, then (for t > 0.05) wobbles
// the wheel (angle g = float at 0x64a978) and queues "layer_1","layer_0", renders again, and queues
// "layer_3","layer_2" for the next frame
void __cdecl TitleText_Draw(u32* view, f32 t)
{
    hal_RenderView(view);
    hal_FinishView();
    view[0] = 0;
    if (!(t > 0.05f))
        return;
    f32 g = RE_GLOBAL(0x0064A978, f32);
    void* model = RE_GLOBAL(0x0064A96C, void*);
    HalMatrix mtx;
    hal_MtxSetScale(&mtx, t * 0.12f, t * 0.11f, t * 0.12f);
    hal_MtxRotateX(&mtx, (f32)(crt_sin(g / 45.0f) * 2.0 + 2.5));
    hal_MtxRotateY(&mtx, (f32)(crt_sin(g / 35.0f) * 4.5));
    hal_MtxAddTranslation(&mtx, 0.0f, 0.1f, 2.4142101f);
    for (u8 i = 0; i < 2; i++)
        TitleNode_Push(view, model, 1 - i, &mtx, 0xc4c);
    hal_RenderView(view);
    hal_FinishView();
    view[0] = 0;
    for (u8 i = 0; i < 2; i++)
        TitleNode_Push(view, model, 3 - i, &mtx, 0xc58);
}
RE_HOOK(0x00455693, TitleText_Draw);

u32 __cdecl Input_GetMenuKeys(u32 player);
void __cdecl Input_ClearMenuBits(u32 player, u32 bits);
void __cdecl Save_ClearSlot(u8 slot);
void __cdecl SaveSlots_SetColours(f32 a, u8 b, u8 c, u8 d, u8 e);
void __cdecl Menu_SetPending(Menu* m, u32 v);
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
u16 __cdecl Title_StepConfirm(s8 reset, u16 b, f32 dt, s32 menu, f32 alpha, u8 player)
{
    u8* m = (u8*)menu;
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
        FontLayer* l = Font_GetLayer(5, m[0x94]);
        Font_SetLayerAlpha(5, 8, (s8)(s32)(85.0f * alpha * ((f32)l->rgba[3] / 255.0f)));
        if (g_TitleConfirmState == 0 && g_TitleConfirmFade == 1.0f) {
            Menu_SetupConfirm((Menu*)m, 0xd, 0);
            if (g_TitleConfirmCount) {
                *(const char**)(m + 0x10) = TextRes_GetString(0xbe);
                *(f32*)(m + 0x5c) = 1.2f;
                Menu_ShowItems((Menu*)m, 4, 0);
            }
            Menu_Update((Menu*)m, dt, alpha, 0, 0);
            g_TitleConfirmState = 1;
        }
        break;
    }
    case 2:
        if (Input_GetMenuKeys(player) & 0x9000) {
            if (m[0x94] == 3) {
                if (g_TitleConfirmCount == 0) {
                    sndFXStart(0x6a, 0x64, 0x40);
                    g_TitleConfirmCount++;
                    g_TitleConfirmState = 0;
                    break;
                }
                sndFXStart(0x18, 0x5f, 0x40);
                Save_ClearSlot(RE_GLOBAL(0x0064A9CC, u8));
                s32 slot = RE_GLOBAL(0x0064A9CC, s8) * 0x48;
                *(u32*)(RE_ADDR(0x0064A88C) + slot) = 0;
                *(u8*)(RE_ADDR(0x0064A894) + slot) = 0;
                crt_strcpy((char*)(RE_ADDR(0x0064A890) + slot), "---");
                RE_GLOBAL(0x0064AAC8, u32) = 0;
                RE_GLOBAL(0x0064AAD8, u8) = 0;
                RE_GLOBAL(0x0064AAD0, u8) = 1;
            } else {
                sndFXStart(0x19, 0x64, 0x40);
            }
            RE_GLOBAL(0x0064AAC4, f32) = 1.0f;
            RE_GLOBAL(0x0064AACC, u8) = 0;
            RE_GLOBAL(0x0064AAD4, u8) = 1;
            Menu_SetPending((Menu*)m, (u32)TextRes_GetString(0xa8));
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
void __cdecl TitleText_Fade(s32 t, f32 a);

// 00454f92: per-frame update of the title letter wheel `u` (29 letters on a ring, 360/29 degrees
// apart). Player `a` input (when `d`) spins it: keys 0x400100 add 7.5 deg/s^2 up to 150, keys 0x800200
// subtract; with no input friction slows it and it snaps to the nearest letter slot (+10 deg
// offset) once slow. Then the wheel is posed (view `t` list: node u+0x4c, optionally the TitleText_Draw
// overlay when screen `e` is 0xd or 0xe, then u itself) while fade `b` > 0.05. Returns the letter
// facing the camera and re-places it (scale pulse when `f`) with TitleText_Place; `c` = dt.
u8 __cdecl TitleText_Update(u32* t, u8* u, u32 a, f32 b, f32 c, s8 d, s16 e, s8 f)
{
    f32* vel = (f32*)(u + 0x14bc);
    f32* pos = (f32*)(u + 0x14c0);
    f32* timer = (f32*)(u + 0x14c4);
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
        f32 w = (RE_GLOBAL(0x0064A978, f32) / 30.0f) * 3.2f;
        HalMatrix* m = (HalMatrix*)(u + 0x1c);
        hal_MtxSetScale(m, 0.34f, 0.34f, 0.34f);
        hal_MtxRotateY(m, (1.0f - b) * 69.69f + *pos);
        hal_MtxRotateX(m, *(f32*)(u + 0x14cc));
        hal_MtxAddTranslation(m, 0.0f, *(f32*)(u + 0x14c8), 2.4142101f - (1.0f - b) * 0.8172f);
        hal_MemCopy(u + 0x68, u + 0x1c, 0x30);
        *(u32*)(u + 0xa4) &= 0xffffff9f;
        *(u32*)(u + 0xe8) &= 0xffffff9f;
        t[1] = RE_ADDR(0x005F2D08);
        RE_GLOBAL(0x005F2D14, u32) = 0;
        RE_GLOBAL(0x005F2D18, f32) = *(f32*)(u + 0x14c8);
        RE_GLOBAL(0x005F2D1C, u32) = 0x3ed41358;
        RE_GLOBAL(0x005F2D2C, f32) = (f32)(crt_sin((double)w) * 0.35 + 1.1);
        RE_GLOBAL(0x005F2D30, f32) = (f32)(crt_sin((double)w) * 0.3 + 1.1);
        RE_GLOBAL(0x005F2D34, f32) = (f32)(crt_sin((double)w) * 0.25 + 1.1);
        RE_GLOBAL(0x005F2D38, f32) = (f32)(crt_sin((double)((RE_GLOBAL(0x0064A978, f32) / 30.0f) * 7.2f)) * 7.5 + 20.0);
        *(u32*)(u + 0xa4) |= 0x20;
        TitleText_Fade((s32)u, b);
        *(u32*)(u + 0x4c) = t[0];
        if (*(u32*)(u + 0x4c) != 0)
            *(u32*)(*(u32*)(u + 0x4c) + 4) = (u32)(u + 0x4c);
        *(u32*)(u + 0x50) = 0;
        t[0] = (u32)(u + 0x4c);
        if ((u16)e == 0xd || (u16)e == 0xe)
            TitleText_Draw(t, b);
        *(u32*)u = t[0];
        if (*(u32*)u != 0)
            *(u32*)(*(u32*)u + 4) = (u32)u;
        *(u32*)(u + 4) = 0;
        t[0] = (u32)u;
    } else {
        u[0x14d0] = 0xff;
        *timer = 0.0f;
    }

    u8 idx = (u8)(s32)(crt_fmod((double)(*pos + 270.0f + 0.040277779f), 360.0) / 360.0 * 29.0 + 0.75);
    if (idx >= 0x1d)
        idx -= 0x1d;
    FE_ASSERT(idx < 0x1d, "j < TITLE_NUM_LETTERS", "title.c", 0x129e);
    if (idx != u[0x14d0]) {
        if (u[0x14d0] != 0xff) {
            TitleText_Place((s32)u, u[0x14d0], 1.0f);
            sndFXStart(0x7a, 0x6e, 0x40);
        }
        u[0x14d0] = idx;
        *timer = 0.0f;
    }
    f32 scale = f ? (f32)((crt_sin((double)(*timer * 6.2f)) * 0.2 + 0.1) * b + 1.0) : 1.0f;
    TitleText_Place((s32)u, idx, scale);
    *timer = *timer + c;
    return idx;
}
RE_HOOK(0x00454F92, TitleText_Update);

// 00452895: the menu's message line (text pointer at +0xac, cross-fade timer at +0xa4, 1 -> 0): a new
// text first appears on layers 0xb/0xc (the fade-in pair; 0xc is the 5px lower shadow) while layers
// 9/0xa (the old line) fade out; once the timer runs out the text moves to 9/0xa at full alpha and
// the pending pointer is cleared
void __cdecl Menu_UpdatePending(Menu* m, f32 dt)
{
    u8* mb = (u8*)m;
    f32* timer = (f32*)(mb + 0xa4);
    char** text = (char**)(mb + 0xac);
    if (*text != NULL && *timer == 0.0f) {
        FontLayer* l = Font_GetLayer(5, 9);
        Font_SetText(5, *text, 0xb, -0x140, (s16)(s32)l->y);
        Font_SetText(5, *text, 0xc, -0x13b, (s16)(s32)(l->y + 5.0f));
        Font_CentreLayer(5, 0xb, 1.0f);
        Font_SetLayerColour(5, 0xb, (u8*)RE_ADDR(0x005F29C4));
        *timer = 1.0f;
    }
    if (*timer > 0.0f) {
        *timer = *timer - dt;
        if (*timer < 0.0f)
            *timer = 0.0f;
        Font_SetLayerAlpha(5, 9, (s8)(s32)(*timer * 255.0f));
        Font_SetLayerAlpha(5, 0xa, (s8)(s32)(*timer * 85.0f));
        Font_SetLayerAlpha(5, 0xb, (s8)(s32)((1.0f - *timer) * 255.0f));
        Font_SetLayerAlpha(5, 0xc, (s8)(s32)((1.0f - *timer) * 85.0f));
        if (*timer == 0.0f) {
            FontLayer* l = Font_GetLayer(5, 9);
            Font_SetText(5, *text, 9, -0x140, (s16)(s32)l->y);
            Font_SetText(5, *text, 0xa, -0x13b, (s16)(s32)(l->y + 5.0f));
            Font_SetLayerAlpha(5, 9, (s8)0xfe);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 0xb, 0);
            Font_SetLayerAlpha(5, 0xc, 0);
            *text = NULL;
        }
    }
}
RE_HOOK(0x00452895, Menu_UpdatePending);

#define g_MenuTextColours ((const u8*)RE_ADDR(0x005F29C4))   // [0..2] selected pulse base colour; +4 (5f29c8) dimmed item colour

static s16 ClampColour(s32 v)
{
    s16 s = (s16)v;
    return s < 0 ? 0 : (s > 0xff ? 0xff : s);
}

// 004521d2: per-frame update of a menu (font 5, one layer per item, up to 8 items): colours, slide-in
// from alternating sides, drop shadow layers 8 (selection) and 10 (title line), alpha. `a` = dt,
// `b` = 0..1 fade (1 = fully shown), `c` = 1: also set per-item colours/alpha, `d` = 1: also slide
// the item layers in (alternating left/right 250, 300, ... pixels away, scaled by 1 - SmoothStep(b)).
// m+0xa0 is a phase for the pulsing selection colour, m+0x9c the selection shadow offset (ramps to 5).
void __cdecl Menu_Update(Menu* m, f32 a, f32 b, s8 c, s8 d)
{
    u8* mb = (u8*)m;
    f32* phase = (f32*)(mb + 0xa0);
    *phase = a * 2.0f + *phase;
    double bd = (double)b;
    s16 r = (s16)(s32)(crt_sin((double)(*phase * 3.1415927f + 3.1415927f)) * bd * 20.0 + (double)g_MenuTextColours[0] - 20.0);
    s16 g = (s16)(s32)(crt_sin((double)(*phase * 3.1415927f + 3.1415927f)) * bd * 55.0 + (double)g_MenuTextColours[1] - 55.0);
    s16 bl = (s16)(s32)(crt_sin((double)(*phase * 3.1415927f + 3.1415927f)) * bd * 10.0 + (double)g_MenuTextColours[2]);
    u8 pulse[4] = {(u8)ClampColour(r), (u8)ClampColour(g), (u8)ClampColour(bl), 0};
    u8 flip = 0;
    f32 slide = 250.0f;
    s16 alpha = (s16)(s32)(Math_SmoothStep(b) * 254.0f);

    if ((u8)d == 1) {
        FontLayer* l = Font_GetLayer(5, 9);
        l->x = Math_SmoothStep(1.0f - b) * (flip ? -1.0f : 1.0f) * slide + *(f32*)(mb + 0xf0);
        slide += 50.0f;
        flip = !flip;
        if (mb[4] == 8) {
            f32 v = (1.0f - Math_SmoothStep(RE_GLOBAL(0x006493E8, u8) ? 1.0f : b) / 1.75f) * 255.0f;
            FontLayer* bl2 = Backdrop_GetLayer(RE_GLOBAL(0x0064A474, Backdrop*));
            bl2->flags |= 2;
            bl2->rgba[0] = (u8)(s32)v;
            bl2->rgba[1] = (u8)(s32)v;
            bl2->rgba[2] = (u8)(s32)v;
            bl2->rgba[3] = 0xff;
        }
    }
    for (u16 i = 0; i < mb[0x95]; i++) {
        if (!(*(u16*)(mb + 0x98) & (1u << i)))
            continue;
        const u8* col = (const u8*)RE_ADDR(0x005F29C8);
        if (i == mb[0x94])
            col = pulse;
        if (mb[0x28 + i] == 0)
            col = g_MenuTextColours;
        if (mb[4] == 1 && mb[0x94] == 0 && i == 1)
            col = pulse;
        Font_SetLayerColour(5, i, (u8*)col);
        if ((u8)c == 1) {
            Font_SetLayerAlpha(5, i, (s8)alpha);
            if ((u8)d == 1) {
                FontLayer* l = Font_GetLayer(5, i);
                l->x = Math_SmoothStep(1.0f - b) * (flip ? -1.0f : 1.0f) * slide + *(f32*)(mb + 0xb0 + i * 4);
                flip = !flip;
                slide += 50.0f;
            }
        }
    }
    f32* shadow = (f32*)(mb + 0x9c);
    if (*shadow < 5.0f || b < 1.0f) {
        *shadow = a * 14.0f + *shadow;
        if (!(*shadow < 5.0f))
            *shadow = 5.0f;
        FontLayer* l10 = Font_GetLayer(5, 0xa);
        FontLayer* l9 = Font_GetLayer(5, 9);
        hal_MemCopy(l10, l9, 0x30);
        l10->x = 5.0f * b + l9->x;
        l10->y = b * 5.0f + l9->y;
        *(u32*)&l10->rgba = RE_GLOBAL(0x005F29B8, u32);
        FontLayer* l8 = Font_GetLayer(5, 8);
        FontLayer* sel = Font_GetLayer(5, mb[0x94]);
        hal_MemCopy(l8, sel, 0x30);
        l8->x = sel->x + *shadow;
        l8->y = *shadow + sel->y;
        *(u32*)&l8->rgba = RE_GLOBAL(0x005F29B8, u32);
    }
    FontLayer* sel = Font_GetLayer(5, mb[0x94]);
    Font_SetLayerAlpha(5, 8, (s8)(s32)(85.0f * b * ((f32)sel->rgba[3] / 255.0f)));
    Font_SetLayerAlpha(5, 0xa, (s8)(s32)(85.0f * b));
    Font_SetLayerAlpha(5, 9, (s8)alpha);
}
RE_HOOK(0x004521D2, Menu_Update);

RE_FUNC(0x00471CFC, void*, __cdecl, Model_FindNamed2C, (void* inst, const char* name));
RE_FUNC(0x00471DCC, void, __cdecl, Model_RemapMaterial, (void* obj, u16 from, s32 to));
#define g_MedalModel       RE_GLOBAL(0x00649404, void*)      // "medal" model instance
#define g_MedalLayerObj    RE_ARRAY(0x00649840, u8*)         // [3] HalObject of layer_0..layer_2
#define g_RebelLogoInst    RE_ARRAY(0x006493F8, void*)       // [3] "r_logo_ref" instances
#define g_RebelFaceNode    RE_GLOBAL(0x0064A478, u8**)
#define g_FrontendMaterial RE_GLOBAL(0x0064A974, u16)

#if defined(RE_V10) || defined(RE_N64)
// 1.0 only (00450154 and 0044ff52 there): models of the N64 title screen. 1.2 still has the code that draws them.
// The N64 loads the same three (0x800C4B90).
static void TitleText_LoadModel(void)
{
    Model_LoadPackage("frontend/helmet/helmet", NULL, 0, 0);
    RE_GLOBAL(0x0064A96C, void*) = Model_CreateInst("helmet");
    FE_ASSERT((RE_GLOBAL(0x0064A96C, void*) != NULL), "Helmet", "title.c", 0xc26);
    Model_SetDrawFlags(RE_GLOBAL(0x0064A96C, void*), NULL, 0x60000, 0);
    u8* node = (u8*)Model_FindNode(RE_GLOBAL(0x0064A96C, void*), "layer_0", NULL);
    FE_ASSERT(node != NULL, "tn", "title.c", 0xc2b);
    *(u32*)(*(u8**)(*(u8**)(node + 0x10) + 8) + 0xc) |= 0x800000;
}

void __cdecl RebelLogo_Load(s8 a, s8 b);   // below
static void Title_LoadModels(void)
{
    Model_LoadPackage("frontend/controller/controller", NULL, 0, 0);
    RE_GLOBAL(0x0064A5A0, void*) = Model_CreateInst("controller");
    FE_ASSERT((RE_GLOBAL(0x0064A5A0, void*) != NULL), "Controller", "title.c", 0xbf7);
    Model_SetDrawFlags(RE_GLOBAL(0x0064A5A0, void*), NULL, 0x1060000, 0);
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
        g_RebelLogoInst[i] = Model_CreateInst("r_logo_ref");
        FE_ASSERT(g_RebelLogoInst[i] != NULL, "RebelLogo[i]", "title.c", 0xc0c);
        Model_SetDrawFlags(g_RebelLogoInst[i], NULL, 0x460008, 0);
        if ((u8)a)
            Model_SetDrawFlags(g_RebelLogoInst[i], NULL, 0x200000, 0);
    }
    if ((u8)b) {
        g_RebelFaceNode = (u8**)Model_FindNamed2C(g_RebelLogoInst[0], "wnd_a");
        FE_ASSERT(g_RebelFaceNode != NULL, "RebelRefFaceNode", "title.c", 0xc15);
        *(u32*)(*g_RebelFaceNode + 0xc) = (*(u32*)(*g_RebelFaceNode + 0xc) & ~8u) | 0x1000000;
        Model_RemapMaterial(*g_RebelFaceNode, 0xffff, g_FrontendMaterial);
    } else {
        g_RebelFaceNode = NULL;
    }
}
RE_HOOK(0x00457B6F, RebelLogo_Load);

// 00457a21: load the medal model package, instantiate "medal", hide nothing yet: each of the three
// layer_N nodes keeps its HalObject (g_MedalLayerObj[N]) with draw flag 8 cleared and the frontend
// material remapped; then also loads the single rebel logo
void __cdecl Medal_LoadModel(void)
{
    Model_LoadPackage("frontend/medal/medal", NULL, 0, 0);
    g_MedalModel = Model_CreateInst("medal");
    FE_ASSERT(g_MedalModel != NULL, "Medal", "title.c", 0x1606);
    Model_SetDrawFlags(g_MedalModel, NULL, 0x1060000, 0);
    for (u8 i = 0; i < 3; i++) {
        char name[16];
        sprintf(name, "layer_%d", i);
        u8* node = (u8*)Model_FindNode(g_MedalModel, name, NULL);
        FE_ASSERT(node != NULL, "tn", "title.c", 0x160e);
        g_MedalLayerObj[i] = *(u8**)(*(u8**)(node + 0x10) + 8);
        *(u32*)(g_MedalLayerObj[i] + 0xc) &= 0xfffffff7u;
        Model_RemapMaterial(g_MedalLayerObj[i], 0xffff, g_FrontendMaterial);
    }
    RebelLogo_Load(0, 1);
}
RE_HOOK(0x00457A21, Medal_LoadModel);

// ---------------------------------------------------------------------------------------------
// Menu_Build (0045085a): fills the one global menu definition at 006492e8 for screen `a`
// ---------------------------------------------------------------------------------------------
typedef struct MenuLayout {         // 006492e8; fields beyond +0x9c are set by Menu_ShowItems/Menu_Update
    const char* title;              // +0x00
    u8   unk_04;                    // +0x04 set to the screen id
    u8   style;                     // +0x05 (screen id, then overridden per screen)
    u8   pad_06[2];
    const char* items[8];           // +0x08 item texts (an empty text hides the item)
    u8   kind[8];                   // +0x28 item type: 0 label, 1 button, 0x19 "back" ...
    s16  pos[9][2];                 // +0x30 per item (x,y) offset; [8] is the title offset
    f32  scale[8];                  // +0x54
    u32  value[8];                  // +0x74 value the item returns
    u8   selected;                  // +0x94
    u8   count;                     // +0x95
    s16  yBase;                     // +0x96 vertical offset of the whole list
    u16  mask;                      // +0x98 items with a non-empty text
    u8   pad_9a[2];
    u32  unk_9c;                    // +0x9c (float 0.0 at the end of Menu_Build)
} MenuLayout;
_Static_assert(offsetof(MenuLayout, value) == 0x74, "MenuLayout");
_Static_assert(offsetof(MenuLayout, mask) == 0x98, "MenuLayout");

#define g_MenuLayout    (*(MenuLayout*)RE_ADDR(0x006492E8))
#define g_MenuTitleOrigin RE_ARRAY(0x006493D8, u32)   // [2] x,y of text layer 9 (bit copies of the f32)
#define g_MenuLastItem  RE_GLOBAL(0x0064A470, s8)     // item to preselect on the difficulty-like screen (-1 none)
#define g_language      RE_GLOBAL(0x00704226, u8)
#define g_Difficulty    RE_GLOBAL(0x00649804, s8)
#define g_TitleIndex    RE_GLOBAL(0x00649854, u8)
#define g_TitleNames    RE_ARRAY(0x005F2F28, const char*) // [n][2]: (name, id) pairs, stride 8
#define g_LanguageText  RE_ARRAY(0x005F2B18, u16)         // text id per language
#define g_DifficultyRows ((const u8*)RE_ADDR(0x005F29E8))          // 0x24 byte rows: +0 title id, +0x10 s16 x offset

u32 __cdecl Frontend_GetDifficulty(u8 level);

#ifdef RE_N64
#define MENU_ROGUES_TEXT 0xae   // N64 0x800BA0F0: "ELITE ROGUES" (the PC table still has it, as HIGHSCORES)
#else
#define MENU_ROGUES_TEXT 0xaf   // "ROGUES GALLERY"
#endif

// screen ids: 0 profile, 1 save slots, 2 main menu, 3 options, 4 erase confirm, 5 pilot name,
// 6 mission options, 7 passcode, 8 difficulty, 9 language, 10 quit confirm, 11 ..., 12 credits, 13 ...
__attribute__((noipa)) u32* __cdecl Menu_Build(u8 a, u8 b, u32 c)
{
    MenuLayout* m = &g_MenuLayout;
    u8 i = 0;
    m->style = a;
    m->unk_04 = a;
    m->yBase = 0x28;
    *(u32*)((u8*)m + 0xa4) = 0;     // Menu_Update's timer and pending selection
    *(u32*)((u8*)m + 0xac) = 0;
    for (u8 k = 0; k < 8; k++) {
        m->pos[k][0] = 0;
        m->pos[k][1] = 0;
        m->scale[k] = 1.0f;
    }
    m->pos[8][1] = 0;
    m->pos[8][0] = 0;
    m->selected = 0;
    switch (a) {
    case 0:
        m->title = (const char*)RE_ADDR(0x0064AAE0);
        m->yBase = 0xa5;
        m->items[i] = TextRes_GetString(0xa2); m->kind[i] = 1; m->value[i] = 1; i++;
        m->items[i] = TextRes_GetString(0xa3); m->kind[i] = 1; m->value[i] = 2; i++;
        m->pos[0][0] = (s16)0xff64;
        m->pos[1][0] = (s16)0xff71;
        break;
    case 1:
        m->title = TextRes_GetString(0xa8);
        m->yBase = -0x23;
        m->items[i] = (const char*)RE_ADDR(0x0064AAE4); m->kind[i] = 3; i++;
        m->items[i] = (const char*)RE_ADDR(0x0064AAE8); m->kind[i] = 0; i++;
        m->items[i] = (const char*)RE_ADDR(0x0064AAEC); m->kind[i] = 0; i++;
        m->items[i] = (const char*)RE_ADDR(0x0064AAF0); m->kind[i] = 0; i++;
        m->items[i] = TextRes_GetString(0xa9); m->kind[i] = 9; i++;
        SaveSlots_GetSlotIndex((Menu*)m);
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
        m->style = 0;
        m->title = TextRes_GetString(0xa3);
        if (!(g_ProgressWords[0] & 0x80000) && !(g_ProgressWords[0] & 0x100000)) {
            m->items[i] = TextRes_GetString(0xac); m->kind[i] = 1; m->value[i] = 8; i++;
            m->items[i] = TextRes_GetString(MENU_ROGUES_TEXT); m->kind[i] = 1; m->value[i] = 4; i++;
            m->items[i] = TextRes_GetString(0xb0); m->kind[i] = 1; m->value[i] = 7; i++;
            m->items[i] = (const char*)RE_ADDR(0x0064AAF4); i++;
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
        m->style = 2;
        m->title = TextRes_GetString(0xb1);
        i = Menu_FindItem(b, (Menu*)m, 3, i, 0);
        const char* lang = TextRes_GetString(g_LanguageText[g_language]);
        const char* label = TextRes_GetString(0xb5);
        sprintf((char*)RE_ADDR(0x0064A9A8), "%s: %s", label, lang);
        if (Frontend_IsLowMemory()) {
            m->items[i] = TextRes_GetString(0xb5); m->kind[i] = 1; m->value[i] = 9; i++;
        } else {
            m->items[i] = (const char*)RE_ADDR(0x0064AAF8); i++;
        }
        m->items[i] = TextRes_GetString(0xb6); m->kind[i] = 0xe; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        break;
    }
    case 4:
        m->style = 2;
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
        m->style = 2;
        Frontend_FormatTitle((char*)RE_ADDR(0x0064A9A8));
        m->title = (const char*)RE_ADDR(0x0064A9A8);
        m->yBase = -0x5a;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        m->pos[0][1] = 0x109;
        break;
    case 6:
        m->style = 2;
        m->title = TextRes_GetString(0xb2);
        m->items[i] = TextRes_GetString(0xb7); m->kind[i] = 0x15; i++;
        m->items[i] = TextRes_GetString(0xb8); m->kind[i] = 0x16; i++;
        m->items[i] = TextRes_GetString(0xb9); m->kind[i] = 0x17; i++;
        i = Menu_FindItem(b, (Menu*)m, 6, 3, 0);
        m->items[i] = (const char*)RE_ADDR(0x0064AB04); i++;
        m->items[i] = TextRes_GetString(0xb6); m->kind[i] = 0xf; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        break;
    case 7:
        m->style = 2;
        m->title = TextRes_GetString(0xb0);
        m->yBase = -0x19;
        m->items[i] = (const char*)RE_ADDR(0x005F4014); m->kind[i] = 0x14; i++;   // "12345678", reset to dashes
        strcpy((char*)RE_ADDR(0x005F4014), (const char*)RE_ADDR(0x005F4020));
        m->items[i] = (const char*)RE_ADDR(0x0064AB08); i++;
        m->items[i] = TextRes_GetString(0xbc); m->kind[i] = 0x12; i++;
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x13; i++;
        m->scale[0] = 1.4f;
        m->pos[2][1] = 0x8e;
        m->pos[3][0] = (s16)0xfffc;
        m->pos[3][1] = 0xa5;
        break;
    case 8: {
        s8 d = g_Difficulty;
        m->style = 2;
        m->title = TextRes_GetString(*(const u16*)(g_DifficultyRows + d * 0x24));
        m->yBase = -0x28;
        if (d > 0) {
            m->items[i] = (const char*)RE_ADDR(0x005F400C); m->kind[i] = 7; i++;   // "<<<"
        } else {
            m->items[i] = (const char*)RE_ADDR(0x0064AAFC); m->kind[i] = 0; i++;
        }
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 6; i++;
        if ((s32)d < (s32)(Frontend_GetDifficulty(RE_GLOBAL(0x0070495F, u8)) & 0xff)) {
            m->items[i] = (const char*)RE_ADDR(0x005F4010); m->kind[i] = 8; i++;   // ">>>"
        } else {
            m->items[i] = (const char*)RE_ADDR(0x0064AB00); m->kind[i] = 0; i++;
        }
        m->pos[0][0] = (s16)0xff60;
        m->pos[2][0] = 0xa0;
        m->pos[0][1] = 0x10b;
        m->pos[1][1] = 0xe7;
        m->pos[2][1] = 0xc3;
        m->pos[8][0] = (s16)(*(const s16*)(g_DifficultyRows + 0x10 + g_Difficulty * 0x24) + 0xa0);
        m->pos[8][1] = (s16)0xfff6;
        if (g_MenuLastItem != -1 && strlen(m->items[g_MenuLastItem]) != 0)
            m->selected = (u8)g_MenuLastItem;
        else
            m->selected = 1;
        break;
    }
    case 9:
        m->style = 3;
        m->title = TextRes_GetString(0xb5);
        for (u32 k = 0; k < 5; k++) {
            m->items[i] = TextRes_GetString(0x7a + k); m->kind[i] = 0x18; m->value[i] = k; i++;
        }
        if (!(c & 8)) {
            m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 0x19; i++;
        }
        break;
    case 10: {
        m->style = 4;
        const char* t1 = TextRes_GetString(0xaf);
        const char* t2 = TextRes_GetString(0xaa);
        sprintf((char*)RE_ADDR(0x00649280), "%s %s", t2, t1);
        m->title = (const char*)RE_ADDR(0x00649280);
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
        m->title = (const char*)RE_ADDR(0x0064AB0C);
        m->style = 0xb;
        m->items[i] = (const char*)RE_ADDR(0x005F402C); m->kind[i] = 0x1c; i++;   // "<<<"
        m->items[i] = (const char*)RE_ADDR(0x005F4030); m->kind[i] = 0x1e; i++;   // "MAY THE FORCE BE WITH YOU!!!!" buffer
        m->items[i] = (const char*)RE_ADDR(0x005F4050); m->kind[i] = 0x1d; i++;   // ">>>"
        strcpy((char*)RE_ADDR(0x005F4030), g_TitleNames[g_TitleIndex * 2]);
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
        m->title = (const char*)RE_ADDR(0x0064AB10);
        m->items[i] = TextRes_GetString(0xa4); m->kind[i] = 1; m->value[i] = 0xb; i++;
        break;
    }
    m->count = i;
    FE_ASSERT(m->count <= 8, "i <= TITLE_MAX_ENTRIES", "title.c", 0xded);
    m->mask = 0;
    for (u8 k = 0; k < m->count; k++)
        if (strlen(m->items[k]) != 0)
            m->mask |= (u16)(1u << (k & 31));
    while (!(m->mask & (1u << (m->selected & 31))) || m->kind[m->selected] == 0)
        m->selected++;
    for (u8 k = 0; k < m->count; k++)
        if (m->mask & (1u << (k & 31)))
            m->pos[k][1] += (m->kind[k] != 0x19) ? 0 : 0x12;
    Menu_ShowItems((Menu*)m, (1u << (m->count & 31)) - 1, 1);
    s32 half = (s32)(m->count * 0x24) / 2;
    s16 ty = (s16)(-0x48 - half + m->yBase + m->pos[8][1]);
    s16 tx = (s16)(m->pos[8][0] - 0x140);
    Font_SetText(5, (char*)m->title, 9, tx, ty);
    Font_SetLayerColour(5, 9, (u8*)RE_ADDR(0x005F29C4));
    FontLayer* l = Font_GetLayer(5, 9);
    g_MenuTitleOrigin[0] = *(u32*)&l->x;
    g_MenuTitleOrigin[1] = *(u32*)&l->y;
    m->unk_9c = 0;
    f32 f = *(f32*)&m->unk_9c;
    s16 y = (s16)(s32)((double)(-half + m->yBase) + (double)f * 5.0f / 6.0f + m->pos[0][1]);
    s16 x = (s16)(s32)(((double)-320.0f + (double)f) + m->pos[0][0]);
    Font_SetText(5, (char*)m->items[0], 8, x, y);
    Font_SetLayerAlpha(5, 8, 0);
    Font_SetText(5, (char*)m->title, 10, tx, ty);
    Font_SetLayerAlpha(5, 10, 0);
    return (u32*)m;
}
RE_HOOK(0x0045085A, Menu_Build);

// ---------------------------------------------------------------------------------------------
RE_FUNC(0x00594A6A, void, __fastcall, sndSeqStop, (u32 seqId));
RE_FUNC(0x00596F38, u8, __cdecl, sndPopGroup, (void));
RE_FUNC(0x0045D624, void, __cdecl, Audio_FreeSong, (s32 songId));
RE_FUNC(0x00588D30, void*, __stdcall, gsys_GetMsg, (u32 id));
void __cdecl Ending_UpdateShuttle(void* view, u8* shuttle, f32 fade, f32 dt);
extern u32* __cdecl Menu_Build(u8 a, u8 b, u32 c);

// 0045b880: the ending screen ("team"/"music" backdrop, shuttle model, menu of credits / songs).
// `state` 0 fade in, 1 menu, 2 menu change (shrink then rebuild), 3 fade out and leave; `songState`
// swaps the music: 0 idle/pending, 2 wait for the fade then load and start the picked song.
void __cdecl Ending_Run(u8 a)
{
    s32 group = 0;
    s32 song = 0;
    f32 prevT = 0.0f;
    RE_GLOBAL(0x00649858, u8) = 0;
    RE_GLOBAL(0x00649854, u8) = RE_GLOBAL(0x00649858, u8);
    Ending_LoadLevel();
    Ending_StartMusic();
    const char* bgName = (RE_GLOBAL(0x00704248, u32) & 0x20) ? (const char*)RE_ADDR(0x005F4C30) : (const char*)RE_ADDR(0x005F4C38);
    RE_GLOBAL(0x0064A474, Backdrop*) = Backdrop_Load((char*)bgName, 2, 0x40, 0x1e, NULL, g_GameThread);
    LayerPool_Add(g_FrontendPool2, Backdrop_GetLayer(RE_GLOBAL(0x0064A474, Backdrop*)), 0xa);
    LayerPool_SetVisible(g_FrontendPool2, Backdrop_GetLayer(RE_GLOBAL(0x0064A474, Backdrop*)), 1);
    Backdrop_SetPosition(RE_GLOBAL(0x0064A474, Backdrop*), (s16)0xfec0, (s16)0xff6a);
    FontLayer* sh = Backdrop_GetLayer(Backdrop_CreateBlank("medal_sh", 0x40, 0x40, 1));
    RE_GLOBAL(0x006493F4, FontLayer*) = sh;
    sh->flags |= 0x2400003;
    sh->rgba[0] = 0;
    sh->rgba[1] = 0;
    sh->rgba[2] = 0;
    sh->rgba[3] = 0xff;
    LayerPool_Add(g_FrontendPool, sh, 0xf);
    u8* menu = (u8*)Menu_Build(0xb, a, 0);
    void* shuttle = Ending_CreateShuttle();
    RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay(0x1d, 0x3b, Audio_GetSongData(0x3b), NULL);
    Title_NoOp6();
    s32 pending = -1;
    s32 songState = 0;
    f32 t = 0.0f;
    RE_GLOBAL(0x0064A978, f32) = 0.0f;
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
        RE_GLOBAL(0x0064A978, f32) = RE_GLOBAL(0x0064A978, f32) + dt;
        if (!bgDone) {
            double v = (double)dt * (double)3.0f + (double)bgFade;
            bgFade = (f32)v;
            if (!(v <= 1.0))
                bgFade = 1.0f;
            FontLayer* bg = Backdrop_GetLayer(RE_GLOBAL(0x0064A474, Backdrop*));
            bg->flags |= 2;
            bg->rgba[0] = (u8)(s32)((double)bgFade * (double)255.0f);
            bg->rgba[1] = (u8)(s32)((double)bgFade * (double)255.0f);
            bg->rgba[2] = (u8)(s32)((double)bgFade * (double)255.0f);
            bg->rgba[3] = 0xff;
            if (bgFade == 1.0f)
                bgDone = 1;
        }
        RE_GLOBAL(0x0064A5A8, u32) = 0;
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
            if (RE_GLOBAL(0x00704248, u32) & 0x20) {
                if (Input_GetMenuKeys(a) & 0xd000) {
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
                    u8 oldSel = M8(menu, 0x94);
                    t = 1.0f;
                    if (Input_GetMenuKeys(a) & 0x500500) {
                        do {
                            M8(menu, 0x94)++;
                            if (M8(menu, 0x94) == M8(menu, 0x95))
                                M8(menu, 0x94) = 0;
                        } while (!((M16(menu, 0x98) & (1u << M8(menu, 0x94))) && M8(menu, 0x28 + M8(menu, 0x94)) != 0 &&
                                   M8(menu, 0x28 + M8(menu, 0x94)) != 0xd));
                    }
                    if (Input_GetMenuKeys(a) & 0xa00a00) {
                        do {
                            M8(menu, 0x94)--;
                            if (M8(menu, 0x94) == 0xff)
                                M8(menu, 0x94) = M8(menu, 0x95) - 1;
                        } while (!((M16(menu, 0x98) & (1u << M8(menu, 0x94))) && M8(menu, 0x28 + M8(menu, 0x94)) != 0 &&
                                   M8(menu, 0x28 + M8(menu, 0x94)) != 0xd));
                    }
                    if (M8(menu, 0x94) != oldSel) {
                        sndFXStart(0x17, 0x3f, 0x40);
                        M32(menu, 0x9c) = 0;
                        M32(menu, 0xa0) = 0x3f000000;
                    }
                    u8 kind = 0xff;
                    if (Input_GetMenuKeys(a) & 0x4000) {
                        if (M8(menu, 4) != 0xb) {
                            sndFXStart(0x18, 0x6e, 0x40);
                            nextMenu = M8(menu, 5);
                            state = 2;
                        } else {
                            kind = 0x19;
                        }
                    }
                    if (kind == 0xff) {
                        if (!(Input_GetMenuKeys(a) & 0x9000))
                            break;
                        kind = M8(menu, 0x28 + M8(menu, 0x94));
                    }
                    switch (kind) {
                    case 1:
                        nextMenu = M32(menu, 0x74 + M8(menu, 0x94) * 4);
                        if ((nextMenu == 0xc && !(RE_GLOBAL(0x00704248, u32) & 0x80000)) ||
                            (nextMenu == 0xd && !(RE_GLOBAL(0x00704248, u32) & 0x100000))) {
                            sndFXStart(0x19, 0x64, 0x40);
                        } else if (nextMenu == 0xd) {
                            sndFXStart(0x18, 0x6e, 0x40);
                            RE_GLOBAL(0x00704240, u32) |= 0x400;
                            state = 3;
                        } else {
                            sndFXStart(0x18, 0x6e, 0x40);
                            state = 2;
                        }
                        break;
                    case 2:
                        sndFXStart(0x44, 0x6e, 0x40);
                        sndSeqVolume(0, 0x6d6, RE_GLOBAL(0x0064A47C, u32), 1);
                        hal_IsRenderReady();
                        state = 3;
                        break;
                    case 0x19:
                        sndFXStart(0x18, 0x6e, 0x40);
                        sndSeqVolume(0, 0x3e8, RE_GLOBAL(0x0064A47C, u32), 1);
                        state = 3;
                        break;
                    case 0x1d:
                    case 0x1c:
                        sndFXStart(0x6d, 0x37, 0x40);
                        if (kind == 0x1d) {
                            RE_GLOBAL(0x00649854, u8)++;
                            if (*(const s8*)((u32*)RE_ADDR(0x005F2F28))[RE_GLOBAL(0x00649854, u8) * 2] == 0)
                                RE_GLOBAL(0x00649854, u8) = 0;
                        } else if (RE_GLOBAL(0x00649854, u8) != 0) {
                            RE_GLOBAL(0x00649854, u8)--;
                        } else {
                            for (;;) {
                                RE_GLOBAL(0x00649854, u8)++;
                                if (*(const s8*)((u32*)RE_ADDR(0x005F2F28))[RE_GLOBAL(0x00649854, u8) * 2] == 0) {
                                    RE_GLOBAL(0x00649854, u8)--;
                                    break;
                                }
                            }
                        }
                        crt_strcpy(*(char**)(menu + 0xc), (const char*)((u32*)RE_ADDR(0x005F2F28))[RE_GLOBAL(0x00649854, u8) * 2]);
                        Menu_ShowItems((Menu*)menu, 2, 0);
                        break;
                    case 0x1e:
                        sndFXStart(0x6d, 0x37, 0x40);
                        if (songState == 0) {
                            pending = RE_GLOBAL(0x00649854, u8);
                            RE_GLOBAL(0x00649858, u8) = (u8)pending;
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
                sndSeqVolume(0, 0x7d0, RE_GLOBAL(0x0064A47C, u32), 1);
                songState = 2;
            }
#ifdef RE_V10
            if (songArmed && !sndSeqCheck(RE_GLOBAL(0x0064A47C, u32))) {   // the song has ended: start it again
                sndSeqStop(RE_GLOBAL(0x0064A47C, u32));
                RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay((u16)group, (u16)song, Audio_GetSongData(song), NULL);
            }
#endif
            break;
        case 2:
            if (!sndSeqCheck(RE_GLOBAL(0x0064A47C, u32))) {
                sndSeqStop(RE_GLOBAL(0x0064A47C, u32));
                group = -1;
                song = (s32)((u32*)RE_ADDR(0x005F2F2C))[pending * 2];
                for (u32 i = 0; i < 0x5e; i++) {
                    if (*(u16*)(RE_ADDR(0x005F3118) + i * 4) == (u32)song) {
                        group = *(u16*)(RE_ADDR(0x005F311A) + i * 4);
                        break;
                    }
                }
                FE_ASSERT(group != -1, "group != -1L", "title.c", 0x1c78);
                Audio_FreeSong(-1);
                sndPopGroup();
                Audio_PushGroup((u16)group);
                Audio_LoadSong(g_GameThread, song);
                RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay((u16)group, (u16)song, Audio_GetSongData(song), NULL);
                sndSeqVolume(0x78, 0xa, RE_GLOBAL(0x0064A47C, u32), 0);
                pending = -1;
                songState = 0;
            }
            break;
        case 1:
            if (gsys_GetMsg(g_GameThread) != NULL) {
                RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay((u16)group, (u16)song, Audio_GetSongData(song), NULL);
                sndSeqVolume(0x78, 0xa, RE_GLOBAL(0x0064A47C, u32), 0);
                pending = -1;
                songState = 0;
            }
            break;
        default:
            break;
        }
        u8 changed = (t == prevT) ? 0 : 1;
        f32 menuT = (RE_GLOBAL(0x00704248, u32) & 0x20) ? 0.0f : t;
        Menu_Update((Menu*)menu, dt, menuT, (s8)changed, 1);
        if (M8(menu, 4) == 0xc && M8(menu, 0x94) != 1 && RE_GLOBAL(0x00649858, u8) == RE_GLOBAL(0x00649854, u8)) {
            double d0 = (double)(f32)RE_GLOBAL(0x005F29BC, u8) - (double)10.0f;
            double sv = crt_sin((double)*(f32*)(menu + 0xa0) * (double)3.1415927f + (double)3.1415927f);
            s16 c0 = (s16)(s32)(sv * 10.0 + d0 - 10.0);
            double d1 = (double)(f32)RE_GLOBAL(0x005F29BD, u8) - (double)10.0f;
            sv = crt_sin((double)*(f32*)(menu + 0xa0) * (double)3.1415927f + (double)3.1415927f);
            s16 c1 = (s16)(s32)(sv * 10.0 + d1 - 10.0);
            double d2 = (double)(f32)RE_GLOBAL(0x005F29BE, u8) - (double)10.0f;
            sv = crt_sin((double)*(f32*)(menu + 0xa0) * (double)3.1415927f + (double)3.1415927f);
            s16 c2 = (s16)(s32)(sv * 25.0 + d2 - 25.0);
            c0 = c0 < 0 ? 0 : (c0 > 0xff ? 0xff : c0);
            c1 = c1 < 0 ? 0 : (c1 > 0xff ? 0xff : c1);
            c2 = c2 < 0 ? 0 : (c2 > 0xff ? 0xff : c2);
            u8 col[3] = {(u8)c0, (u8)c1, (u8)c2};
            Font_SetLayerColour(5, 1, col);
        }
        if (fade > 0.05f) {
            RE_GLOBAL(0x006493F4, FontLayer*)->scaleX = Math_SmoothStep(fade) * 5.0f;
            RE_GLOBAL(0x006493F4, FontLayer*)->scaleY = Math_SmoothStep(fade) * 5.0f;
            RE_GLOBAL(0x006493F4, FontLayer*)->x = -128.0f * RE_GLOBAL(0x006493F4, FontLayer*)->scaleX;
            RE_GLOBAL(0x006493F4, FontLayer*)->y = -128.0f * RE_GLOBAL(0x006493F4, FontLayer*)->scaleY;
        }
        LayerPool_SetVisible(g_FrontendPool, RE_GLOBAL(0x006493F4, FontLayer*), fade > 0.05f);
        if (!songArmed && !sndSeqCheck(RE_GLOBAL(0x0064A47C, u32))) {
            double v = (double)delay - (double)dt;
            delay = (f32)v;
            if (v < 0.0) {
                pending = 0;
                if (RE_GLOBAL(0x00704248, u32) & 0x20)
                    pending = 0x12;
                songArmed = 1;
            }
        }
        if (!(RE_GLOBAL(0x00704248, u32) & 0x20)) {
            Ending_UpdateShuttle((void*)RE_ADDR(0x0064A5A8), shuttle, 1.0f - fade, dt);
            RE_GLOBAL(0x0064A830, u32) = RE_GLOBAL(0x0064A5A8, u32);
            if (RE_GLOBAL(0x0064A830, u32) != 0)
                *(u32*)(RE_GLOBAL(0x0064A830, u32) + 4) = RE_ADDR(0x0064A830);
            RE_GLOBAL(0x0064A834, u32) = 0;
            RE_GLOBAL(0x0064A5A8, u32) = RE_ADDR(0x0064A830);
        }
        if (done == 1)
            break;
        hal_IsRenderReady();
        hal_BeginFrame();
        u32 saved = RE_GLOBAL(0x0064A5A8, u32);
        RE_GLOBAL(0x0064A5A8, u32) = 0;
        RE_GLOBAL(0x0064A5B4, FontLayer*) = LayerPool_BuildDrawList(g_FrontendPool2);
        RE_GLOBAL(0x0064A5B0, u32) = 0;
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        hal_FinishView();
        RE_GLOBAL(0x0064A5B0, FontLayer*) = LayerPool_BuildDrawList(g_FrontendPool);
        RE_GLOBAL(0x0064A5B4, u32) = 0;
        RE_GLOBAL(0x0064A5A8, u32) = saved;
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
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
// object list *list with a shared matrix: scale b * 0.75 (skipped when b <= 0.05) pre-scaled by
// 1 - smoothstep(d) (mirrored above 0.5) / 1.4, wobbling X (90 + 3.5 sin(c / 29)) and Y (3.5 sin(c / 37))
// rotations, Z spins by smoothstep(b) and smoothstep(d) turns, then moved to (0, 0.5, 15).
void __cdecl Title_CreateLayer(u8** list, f32 b, f32 c, f32 d)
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
        u8* node = (u8*)Model_FindNode(RE_GLOBAL(0x0064A5A0, void*), name, NULL);
        FE_ASSERT(node != NULL, "tn", "title.c", 0xc7a);
        memcpy(node + 0x1c, &m, 0x30);
        *(u8**)node = *list;                    // link at the head of the list (next at +0, prev at +4)
        if (*(u8**)node != NULL)
            *(u8**)(*(u8**)node + 4) = node;
        *(u8**)(node + 4) = NULL;
        *list = node;
    }
}
RE_HOOK(0x004503E5, Title_CreateLayer);

// 004505f2: fade in the three "r_logo_ref" slot-card logos: per card (scale = t * 0.4 * card.scale *
// card.alpha-ish fields, drawn when > 0.005) spin the card's angle (+0x44) and put its matrix on the
// object list at 0064970c, at screen position (x + 128) * 0.0352, (y + 160) * 0.02842 - 2.3 and depth 15.
void __cdecl Title_UpdateLogoFade(u32 a, f32 t)
{
    (void)a;
    if (!(t > 0.05f))
        return;
    for (u8 i = 0; i < 3; i++) {
        u8* s = SLOT(i);
        if (s[0x15] == 0)
            continue;
        f32 scale = (f32)((double)t * (double)0.4f * (double)*(f32*)(s + 8) * (double)*(f32*)(s + 0x18) * (double)*(f32*)(s + 0x1c));
        if (!(scale > 0.005f))
            continue;
        f32 x = (f32)(((f32)*(s16*)(s + 4) + 128.0f) * 0.0352f);
        f32 y = (f32)(((f32)*(s16*)(s + 6) + 160.0f) * 0.02842f - 2.3f);
        u8* node = RE_ARRAY(0x006493F8, u8*)[i] + 0xc;
        HalMatrix* m = (HalMatrix*)(node + 0x1c);
        hal_MtxSetScale(m, scale, scale, scale);
        hal_MtxRotateX(m, 180.0f);
        *(f32*)(s + 0x44) = (f32)((double)*(f32*)(s + 8) / 2.0 + 2.0 + (double)*(f32*)(s + 0x44));
        f32 ang = (f32)(crt_fmod((double)*(f32*)(s + 0x44), 180.0) - 90.0);
        *(f32*)(s + 0x44) = (f32)((double)Math_SmoothStep((f32)(crt_fabs((double)ang) / 90.0)) * (double)3.5f + (double)*(f32*)(s + 0x44));
        hal_MtxRotateY(m, ang);
        hal_MtxRotateZ(m, 180.0f);
        hal_MtxAddTranslation(m, x, y, 15.0f);
        u8** head = &RE_GLOBAL(0x0064970C, u8*);
        *(u8**)node = *head;
        if (*head != NULL)
            *(u8**)(*(u8**)node + 4) = node;
        *(u8**)(node + 4) = NULL;
        *head = node;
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
void __cdecl Save_NewGame(const char* pilotName, u8 slot);                                                 // load_save.c
void __cdecl Settings_DefaultCheatFlags(void);                                                             // load_save.c
void __cdecl Settings_DefaultVolume(void);                                                                 // load_save.c
void __cdecl Settings_ApplyAudio(void);                                                                    // load_save.c
void __cdecl HighScores_InitDefaults(void);                                                                // load_save.c
HighScoreRecord* __cdecl HighScores_GetTable(void);                                                        // load_save.c
SpeechQueue* __cdecl SpeechQueue_Create(s16* ids, f32 gap, u8 volume);                                     // queue.c
void __cdecl TextRes_Free(void);                                                                           // TextResource.c
void __cdecl TextRes_LoadGame(const char* fileName);                                                       // TextResource.c
#define g_language RE_GLOBAL(0x00704226, u8)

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
#define TR_SLOT_BD(i) (*(Backdrop**)SLOT(i))            // first field of a pilot card: its backdrop
#define TR_TBL5(v)  ((const u8*)RE_ADDR(0x005F2AC4) + (u32)(v) * 0xc)  // menu option table: +0 kind (1 = flags word), +2 u16 bit
#define TR_ROW(i)   ((const u8*)RE_ADDR(0x005F29EC) + (u32)(i) * 0x24) // info screen rows
static inline f32 TR_F(u32 bits) { union { u32 u; f32 f; } x = { bits }; return x.f; }

void __cdecl Title_Run(u8 a, u8 b)
{
    u8* menu;                    // l4
    u8 quit = 0;                 // l8
    u32 noop3;                   // lc
    u8* star;                    // ld4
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
    u8* menuCopy = NULL;         // l14
    u8* passState = NULL;        // l78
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
    RE_GLOBAL(0x006493E4, void*) = TitleText_Create();
    Slider_Create(g_FrontendPool, 0xf);
    star = (u8*)Star_Alloc();
    noop3 = ControlDiagram_Create();
    bgIndex = (u8)(crt_rand() % 7);
    RE_GLOBAL(0x0064AAC0, Backdrop*) = Backdrop_Alloc(2, 0x40, 0x20, 0);
    RE_GLOBAL(0x0064A97C, Backdrop*) = Backdrop_CreateSub(RE_GLOBAL(0x0064AAC0, Backdrop*), 0xc0, 0xa0, 0, 0, 0);
    layer = Backdrop_GetLayer(RE_GLOBAL(0x0064A97C, Backdrop*));
    layer->scaleX = 1.25f;
    LayerPool_Add(g_FrontendPool, layer, 0x14);
    Shadow_Create(g_FrontendPool, RE_GLOBAL(0x0064A97C, Backdrop*), 8.0f, 0x14);
    for (u32 i = 0; i < 3; i++) {
        TR_SLOT_BD(i) = Backdrop_CreateSub(RE_GLOBAL(0x0064AAC0, Backdrop*), 0x100, 0xa0, 0, 0x100, 0xa0);
        Shadow_Create(g_FrontendPool, TR_SLOT_BD(i), 12.0f, 0x14);
        layer = Backdrop_GetLayer(TR_SLOT_BD(i));
        layer->flags |= 0x20;
        LayerPool_Add(g_FrontendPool, layer, 0x14);
    }
    RE_GLOBAL(0x0064A958, Backdrop*) = Backdrop_CreateBlank("hilite", 0x80, 0x20, 1);
    LayerPool_Add(g_FrontendPool, Backdrop_GetLayer(RE_GLOBAL(0x0064A958, Backdrop*)), 0x2d);
    crt_strcpy(name, "title");
    if (b != 0)
        crt_sprintf(name, "back%d", (s32)bgIndex + 1);
    RE_GLOBAL(0x0064A474, Backdrop*) = Backdrop_Load(name, 2, 0x40, 0x20, NULL, g_GameThread);
    Backdrop_SetPosition(RE_GLOBAL(0x0064A474, Backdrop*), (s16)-0x140, (s16)-0xf0);
    Title_CreateLogo();
    if (b != 0xb)
        RE_GLOBAL(0x0064A47C, u32) = sndSeqPlay(1, 1, Audio_GetSongData(1), NULL);
    state = 0;
    menu = (u8*)Menu_Build(0, a, b);
    menuT = 0.0f;
    carPos = 0.0f;
    carVel = 0.0f;
    TR_VB(RE_ADDR(0x0064A9C8)) = 0;
    TR_VB(RE_ADDR(0x00649800)) = 0;
    RE_GLOBAL(0x0064A9CC, u8) = 0;
    RE_GLOBAL(0x00649C6C, u8) = 0;
    TR_VB(RE_ADDR(0x0064A978)) = 0;
    carTitleSet = 0;
    TR_VB(RE_ADDR(0x00649C68)) = 0x3f800000;
    TR_VB(RE_ADDR(0x00649C60)) = 0;
    TR_VB(RE_ADDR(0x0064A95C)) = 0;
    langTimer = 30.0f;
    dt = 0.0f;
    TR_BITS(lb8) = 0x41ba2c71;
    RE_GLOBAL(0x00649850, u8) = 0;
    RE_GLOBAL(0x006493E8, u8) = 0;
    RE_GLOBAL(0x00649C64, u8) = 0;
    TR_VB(RE_ADDR(0x006497FC)) = 0;
    bgFade = 0.0f;
    bgDone = 0;
    passLeave = 0;
    passLeaveFlag = 0;
    if (b & 4) {
        passState = (u8*)Passcode_Reset();
        TR_VB(RE_ADDR(0x00649C60)) = 0;
        TR_VB(RE_ADDR(0x0064A95C)) = 0x3f800000;
        Menu_Reset((Menu*)menu);
        Menu_Build(4, a, b);
        Menu_Update((Menu*)menu, dt, 0.0f, 1, 1);
        M8(menu, 5) = 1;
        state = 0xf;
    }
    if (b & 8) {
        Menu_Reset((Menu*)menu);
        Menu_Build(9, a, b);
        Menu_Update((Menu*)menu, dt, 0.0f, 1, 1);
        state = 0;
    }
    if (b & 0x10) {
        Backdrop_Reload(RE_GLOBAL(0x0064AAC0, Backdrop*), "back1", g_GameThread);
        leaveToMenu = 0;
        infoStage = 0;
        nextScreen = 8;
        Menu_Reset((Menu*)menu);
        Menu_Build(8, a, b);
        Menu_Update((Menu*)menu, dt, 0.0f, 1, 1);
        b &= 0xfd;
        state = 5;
    }
    for (;;) {                                             // L0583
        dt = Frontend_GetFrameDelta();
        gsys_PollInput();
        Input_PollMenu();
        TR_VF(RE_ADDR(0x0064A978)) = (f32)((double)dt * (double)30.0f + (double)TR_VF(RE_ADDR(0x0064A978)));
        crt_rand();
        if (bgDone == 0) {                                 // the backdrop fades in
            s = (double)dt * (double)3.0f + (double)bgFade;
            bgFade = (f32)s;
            if (s > 1.0)
                TR_BITS(bgFade) = 0x3f800000;
            layer = Backdrop_GetLayer(RE_GLOBAL(0x0064A474, Backdrop*));
            layer->flags |= 2;
            layer->rgba[0] = (u8)TR_FTOL((double)bgFade * (double)255.0f);
            layer->rgba[1] = (u8)TR_FTOL((double)bgFade * (double)255.0f);
            layer->rgba[2] = (u8)TR_FTOL((double)bgFade * (double)255.0f);
            layer->rgba[3] = 0xff;
            if (TR_BITS(bgFade) == 0x3f800000)
                bgDone = 1;
        }
        TR_VB(RE_ADDR(0x0064970C)) = 0;
        TR_VB(RE_ADDR(0x0064A5A8)) = 0;
        TR_VB(RE_ADDR(0x0064A5AC)) = 0;
        TR_VB(RE_ADDR(0x0064A5B0)) = 0;
        hal_IsRenderReady();
        hal_BeginFrame();
        RE_GLOBAL(0x0064A5B4, FontLayer*) = Backdrop_GetLayer(RE_GLOBAL(0x0064A474, Backdrop*));
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        hal_FinishView();
        TR_VB(RE_ADDR(0x0064A5B4)) = 0;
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
                g_language = 0;
                goto L0a62;
            }
        }
    L0729:;                                                // shared menu navigation
        prevMenuT = TR_BITS(menuT);
        s = (double)menuT + (double)dt;
        menuT = (f32)s;
        if (!(s > 1.0))
            goto L127b;
        oldSel = M8(menu, 0x94);
        TR_BITS(menuT) = 0x3f800000;
        if ((Input_GetMenuKeys(a) & 0xc00300) && M8(menu, 0x28 + M8(menu, 0x94)) == 5)
            goto L0d7f;
        if (Input_GetMenuKeys(a) & 0x500500) {             // down: skip hidden rows and locked option rows
        L07ae:;
            M8(menu, 0x94)++;
            if (M8(menu, 0x94) == M8(menu, 0x95))
                M8(menu, 0x94) = 0;
            if (RE_GLOBAL(0x00649C64, u8) != 0 && M8(menu, 0x28 + M8(menu, 0x94)) == 5 &&
                TR_TBL5(M32(menu, 0x74 + M8(menu, 0x94) * 4))[0] != 0 &&
                *(u16*)(TR_TBL5(M32(menu, 0x74 + M8(menu, 0x94) * 4)) + 2) == 4)
                goto L07ae;
            if (!((M16(menu, 0x98) & (1u << M8(menu, 0x94))) && M8(menu, 0x28 + M8(menu, 0x94)) != 0 &&
                  M8(menu, 0x28 + M8(menu, 0x94)) != 0xd))
                goto L07ae;
        }
        if (Input_GetMenuKeys(a) & 0xa00a00) {             // up
        L08cb:;
            M8(menu, 0x94)--;
            if (M8(menu, 0x94) == 0xff)
                M8(menu, 0x94) = (u8)(M8(menu, 0x95) - 1);
            if (RE_GLOBAL(0x00649C64, u8) != 0 && M8(menu, 0x28 + M8(menu, 0x94)) == 5 &&
                TR_TBL5(M32(menu, 0x74 + M8(menu, 0x94) * 4))[0] != 0 &&
                *(u16*)(TR_TBL5(M32(menu, 0x74 + M8(menu, 0x94) * 4)) + 2) == 4)
                goto L08cb;
            if (!((M16(menu, 0x98) & (1u << M8(menu, 0x94))) && M8(menu, 0x28 + M8(menu, 0x94)) != 0 &&
                  M8(menu, 0x28 + M8(menu, 0x94)) != 0xd))
                goto L08cb;
        }
        if (M8(menu, 0x94) != oldSel) {
            sndFXStart(0x17, 0x7f, 0x40);
            M32(menu, 0x9c) = 0;
            M32(menu, 0xa0) = 0x3f000000;
        }
        if (b & 8)
            Input_ClearMenuBits(a, 0x4000);
        if ((Input_GetMenuKeys(a) & 0x4000) && M8(menu, 5) != M8(menu, 4)) {   // back
        L0a62:;
            sndFXStart(0x6d, 0x64, 0x40);
            Settings_Store();
            if (M8(menu, 4) == 7) {
                TR_BITS(passFade) = 0x3f800000;
                state = 0xe;
                goto L372b;
            }
        L0a98:;
            nextScreen = M8(menu, 5);
            goto L0b87;
        }
        if (!(Input_GetMenuKeys(a) & 0x9000))              // select
            goto L127b;
        switch (M8(menu, 0x28 + M8(menu, 0x94))) {
        case 1:                                            // go to screen
            sndFXStart(0x18, 0x6e, 0x40);
            nextScreen = (u8)M32(menu, 0x74 + M8(menu, 0x94) * 4);
            if (nextScreen == 8) {
                RE_GLOBAL(0x0064A470, u8) = 0xff;
                RE_GLOBAL(0x00649804, u8) = 0;
            }
            goto L0b87;
        case 2:                                            // start: fade out
        L0d35:;
            if (!(Fade_IsActive() & 0xff)) {
                Fade_Begin(RE_GLOBAL(0x006493F0, LayerPool*), (const s32*)RE_ADDR(0x0064A5A8), 16.0f);
                sndSeqVolume(0, 0x190, RE_GLOBAL(0x0064A47C, u32), 1);
                state = 3;
            }
            goto L127b;
        case 3:                                            // pilot slot: new pilot or load
            if (*(u32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0xc) == 0) {
                sndFXStart(0x7b, 0x3c, 0x40);
                nameLen = 0;
                TR_VB(RE_ADDR(0x0064AAC4)) = 0x3f800000;
                newStage = 0;
                TitleText_Start(RE_GLOBAL(0x006493E4, s32), 0x3f266666, 0xc1600000);
                Menu_SetPending((Menu*)menu, (u32)TextRes_GetString(0xab));
                TR_VB(RE_ADDR(0x006497FC)) = 0;
                state = 7;
                goto L127b;
            }
            sndFXStart(0x18, 0x5f, 0x40);
            Save_LoadSlot(RE_GLOBAL(0x0064A9CC, u8));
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
            infoKey = M8(menu, 0x28 + M8(menu, 0x94));
            goto L127b;
        case 9:                                            // erase pilot
            if (*(u32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0xc) == 0) {
                sndFXStart(0x19, 0x64, 0x40);
                goto L127b;
            }
            sndFXStart(0x6a, 0x64, 0x40);
            Menu_SetPending((Menu*)menu, (u32)TextRes_GetString(0xa9));
            Title_StepConfirm(1, (u16)state, dt, (s32)menu, menuT, a);
            state = 0xb;
            goto L127b;
        case 0xb:                                          // new pilot name entered
            sndFXStart(0x18, 0x5f, 0x40);
            Save_NewGame(*(char**)(menu + 8), RE_GLOBAL(0x0064A9CC, u8));
            slotUsed = 0;
            goto L0d18;
        case 0xc:                                          // erase: clear the name, fade the card
            sndFXStart(0x19, 0x64, 0x40);
            crt_strcpy((char*)SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x10, "---");
            RE_GLOBAL(0x0064AACC, u8) = 0;
            eraseStage = 1;
            TR_BITS(eraseFade) = 0;
            state = 9;
            goto L127b;
        case 0xe:
        case 0xf:                                          // option row: colour fade out (0xe reset cheats, 0xf volumes)
            sndFXStart(0x18, 0x6e, 0x40);
            TR_BITS(optFade) = 0;
            resetKind = (M8(menu, 0x28 + M8(menu, 0x94)) == 0xf);
            optStage = 0;
            optItem = M8(menu, 0x94);
            layer = Font_GetLayer(5, optItem);
            savedRgba = *(u32*)layer->rgba;
            state = 0x10;
            goto L127b;
        case 0x10:                                         // confirm the reset
            switch (resetKind) {
            case 0: {
                u8 keep = (u8)(RE_GLOBAL(0x00704240, u32) & 0x80);
                Settings_DefaultCheatFlags();
                Settings_Store();
                if (keep != 0)
                    RE_GLOBAL(0x00704240, u8) |= 0x80;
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
            Passcode_Submit(*(const char**)(menu + 8));
            crt_strcpy(*(char**)(menu + 8), "--------");
            Menu_ShowItems((Menu*)menu, 1, 0);
            codeLen = 0;
            if (g_ProgressWords[0] & 0x20)
                goto L0c49;
            if (g_ProgressWords[0] & 0x200000) {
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
            volIdx = (u8)(M8(menu, 0x28 + M8(menu, 0x94)) - 0x15);
            volStage = 0;
            state = 0x11;
            goto L127b;
        case 0x18:                                         // language
            sndFXStart(0x18, 0x6e, 0x40);
            TextRes_Free();
            g_language = (u8)M32(menu, 0x74 + M8(menu, 0x94) * 4);
            TextRes_LoadGame("front_TXT");
            if (g_language != 0)
                RE_GLOBAL(0x00704240, u32) &= ~0x10u;
            goto L0a98;
        case 0x19:
            sndFXStart(0x6d, 0x64, 0x40);
            nextScreen = M8(menu, 5);
            Settings_Store();
            goto L0b87;
        case 0x1a:
        L0c49:;
            sndFXStart(0x18, 0x5f, 0x40);
            b |= 2;
            RE_GLOBAL(0x00704240, u32) |= 0x200;
            goto L0b87;
        case 0x1b:
            sndFXStart(0x18, 0x5f, 0x40);
            HighScores_InitDefaults();
            nextScreen = M8(menu, 5);
            goto L0b87;
        default:
            FE_ASSERT(0, "FALSE", "title.c", 0x619);
            goto L127b;
        }
    L0b87:;                                            // switch to screen `nextScreen`: new backdrop name
        if (RE_GLOBAL(0x00649850, u8) == 0)
            bgIndex = (u8)(((u32)bgIndex + (crt_rand() & 3) + 1) % 7);
        crt_sprintf(name, "back%d", (s32)bgIndex + 1);
        if (nextScreen == 0)
            crt_strcpy(name, "title");
        if (b & 2)
            crt_strcpy(name, "black");
        if (RE_GLOBAL(0x00649850, u8) == 0)
            Backdrop_ReloadMasked(RE_GLOBAL(0x0064AAC0, Backdrop*), name);
        state = 1;
        goto L127b;
    L0d7f:;                                                // option row (kind 5): toggle its flag bit
        {
            u16 row = (u16)M32(menu, 0x74 + M8(menu, 0x94) * 4);
            if (TR_TBL5(row)[0] != 1)
                RE_ARRAY(0x0070423C, u32)[a] ^= 1u << (u8)(*(u16*)(TR_TBL5(row) + 2) & 0xff);
            else
                RE_GLOBAL(0x00704240, u32) ^= 1u << (u8)(*(u16*)(TR_TBL5(row) + 2) & 0xff);
        }
        sndFXStart(0x6a, 0x64, 0x40);
        Menu_SetItemStates((Menu*)menu, a);
        M32(menu, 0x9c) = 0x409fae14;
        Settings_ApplyAudio();
    L127b:;
        changed = (menuT < TR_F(prevMenuT) || menuT > TR_F(prevMenuT));
        Menu_Update((Menu*)menu, dt, menuT, (s8)changed, 1);
        goto L372b;

        // ---- state 1: the menu fades in (menu timer counts down), then the star field starts ----
    L12c3:;
        if (menuT > 0.0f) {
            s = (double)menuT - (double)dt;
            menuT = (f32)s;
            if (!(s >= 0.0))
                TR_BITS(menuT) = 0;
            Menu_Update((Menu*)menu, dt, menuT, 1, 1);
            goto L372b;
        }
        {
            u8 clr;
            if ((Frontend_ClearByte(&clr) & 0xff) == 0 && RE_GLOBAL(0x00649850, u8) == 0)
                goto L372b;
        }
        {
            Backdrop* g1 = RE_GLOBAL(0x0064AAC0, Backdrop*);
            Backdrop* g2 = RE_GLOBAL(0x0064A474, Backdrop*);
            u32 r = (u32)crt_rand() & 3;
            Star_Init((u32*)star, r, (u32)g2, (u32)g1);
        }
        if (b & 2)
            sndSeqVolume(0, 0x1f4, RE_GLOBAL(0x0064A47C, u32), 1);
        state = 2;
        goto L372b;

        // ---- state 2: star field; when it ends go to the screen picked in `nextScreen` ----
    L1387:;
        if (!(Star_Update((f32*)star, dt) & 0xff) && RE_GLOBAL(0x00649850, u8) == 0)
            goto L372b;
        if (b & 2) {
            quit = 1;
            goto L372b;
        }
        RE_GLOBAL(0x00649850, u8) = 0;
        switch (nextScreen) {
        case 0:
            TR_BITS(lb8) = 0x41ba2c71;
            state = 0;
            break;
        case 1:
            SaveSlots_Load();
            TR_VB(RE_ADDR(0x0064A9C8)) = 0;
            state = 6;
            break;
        case 4:
            passState = (u8*)Passcode_Reset();
            TR_VB(RE_ADDR(0x00649C60)) = 0;
            TR_VB(RE_ADDR(0x0064A95C)) = 0x3f800000;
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
            ControlDiagram_SetLabels((ControlButton*)noop3, g_GameInfo.unk_05);
            state = 4;
            break;
        case 7:
            sndFXStart(0x7b, 0x3c, 0x40);
            TitleText_Start(RE_GLOBAL(0x006493E4, s32), 0x3e0f5c29, 0xc02ccccd);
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
        Menu_Reset((Menu*)menu);
        Menu_Build(nextScreen, a, b);
        TR_BITS(menuT) = 0;
        goto L372b;

        // ---- state 3: fade out to the game ----
    L1552:;
        s = (double)menuT - (double)dt;
        menuT = (f32)s;
        if (!(s >= 0.0)) {
            TR_BITS(menuT) = 0;
            if (Fade_Update(RE_GLOBAL(0x006493F0, LayerPool*), (const s32*)RE_ADDR(0x0064A5A8), dt) & 0xff)
                quit = 1;
        }
        Menu_Update((Menu*)menu, dt, menuT, 1, 1);
        goto L372b;

        // ---- state 4: title carousel (g_GameInfo.unk_05 = picked entry 0..3) ----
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
                    Frontend_FormatTitle((char*)RE_ADDR(0x0064A9A8));
                    M32(menu, 0) = RE_ADDR(0x0064A9A8);
                    Font_SetText(5, *(char**)menu, 9, (s16)((s16)M16(menu, 0x50) - 0x140),
                                 (s16)(-0x48 - (s32)(M8(menu, 0x95) * 0x24) / 2 + (s16)M16(menu, 0x96) + (s16)M16(menu, 0x52)));
                    M32(menu, 0x9c) = 0;
                    ControlDiagram_SetLabels((ControlButton*)noop3, g_GameInfo.unk_05);
                    carTitleSet = 1;
                }
            }
        }
        if (!(carVel < 0.0f || carVel > 0.0f)) {           // at rest (or NaN): left / right pick
            if (Input_GetMenuKeys(a) & 0x800200) {
                g_GameInfo.unk_05 = (g_GameInfo.unk_05 == 0) ? 3 : (u8)(g_GameInfo.unk_05 - 1);
                sndFXStart(0x7b, 0x41, 0x40);
                TR_BITS(carPos) = 0x3f800000;
                TR_BITS(carVel) = 0xbf800000;
                carTitleSet = 0;
            }
            if (Input_GetMenuKeys(a) & 0x400100) {
                g_GameInfo.unk_05 = (g_GameInfo.unk_05 == 3) ? 0 : (u8)(g_GameInfo.unk_05 + 1);
                sndFXStart(0x7b, 0x41, 0x40);
                TR_BITS(carVel) = 0x3f800000;
                carTitleSet = 0;
            }
        }
        goto L0729;

        // ---- state 5: info screen (backdrop with a briefing text) ----
    L17f0:;
        layer = Backdrop_GetLayer(RE_GLOBAL(0x0064A97C, Backdrop*));
        Shadow_Update(g_FrontendPool, g_FrontendPool, RE_GLOBAL(0x0064A97C, Backdrop*), 0.0f);
        FontGlow_Update(RE_GLOBAL(0x006493EC, FontGlow*), dt);
        if (infoStage >= 2) {
            Font_SetText(8, (char*)TextRes_GetString(0xad), 1, (s16)-0x140, 0xd2);
            Font_SetLayerColour(8, 1, (u8*)RE_ADDR(0x005F29BC));
            Font_CentreLayer(8, 1, 1.0f);
            if (infoStage == 4)
                tF = (f32)(1.0 - (double)infoFade);
            else
                tF = infoFade;
            Font_SetLayerAlpha(8, 1, (s8)TR_FTOL((double)tF * (double)254.0f));
        }
        switch (infoStage) {
        case 0: {
            const u8* row = TR_ROW((s8)RE_GLOBAL(0x00649804, u8));
            layer = Backdrop_GetLayer(RE_GLOBAL(0x0064A97C, Backdrop*));
            layer->numChars = (u16)((s32)*(u16*)(row + 4) / 64);
            layer->unk_0a = (u16)((s32)*(u16*)(row + 6) / 32);
            *(u16*)((u8*)RE_GLOBAL(0x0064A97C, Backdrop*) + 0x30) = *(u16*)(row + 4);
            *(u16*)((u8*)RE_GLOBAL(0x0064A97C, Backdrop*) + 0x32) = *(u16*)(row + 6);
            Backdrop_CopyTileIds(RE_GLOBAL(0x0064A97C, Backdrop*), RE_GLOBAL(0x0064AAC0, Backdrop*), 0);
            Backdrop_ReloadMasked(RE_GLOBAL(0x0064A97C, Backdrop*), *(char**)row);
            Backdrop_SetPosition(RE_GLOBAL(0x0064A97C, Backdrop*), (s16)(*(u16*)(row + 8) - 0x140), (s16)(*(u16*)(row + 10) - 0xf0));
            sndSeqVolume(0x3c, 0x1f4, RE_GLOBAL(0x0064A47C, u32), 0);
            infoStage = 1;
            break;
        }
        case 1: {
            u8 clr;
            if (Frontend_ClearByte(&clr) & 0xff) {
                const u8* row = TR_ROW((s8)RE_GLOBAL(0x00649804, u8));
                RE_GLOBAL(0x0064A960, SpeechQueue*) = SpeechQueue_Create((s16*)(row + 0x14), 0.7f, 0x7d);
                Font_SetLayoutMode(0xd, 0, 0x221);
                FontGlow_Start(RE_GLOBAL(0x006493EC, FontGlow*), (char*)TextRes_GetString(*(u16*)(row + 0xe)), 8);
                Font_SetLayoutMode(2, 0x280, 0);
                LayerPool_SetVisible(g_FrontendPool, layer, 1);
                layer->flags |= 3;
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
                layer->flags &= ~3u;
                infoKey = 0;
                infoStage = 3;
            }
            break;
        case 3:
            if (Input_GetMenuKeys(a) & 0x4000)
                infoKey = 6;
            switch (infoKey) {
            case 6:
                leaveToMenu = 1;
                infoKey = 0;
                RE_GLOBAL(0x006493E8, u8) = 0;
                sndFXStart(0x6d, 0x64, 0x40);
                if (b & 0x10)
                    b |= 2;
                goto L1c73;
            case 8:
                RE_GLOBAL(0x00649850, u8) = 1;
                RE_GLOBAL(0x006493E8, u8) = 1;
                RE_GLOBAL(0x0064A470, u8) = 2;
                RE_GLOBAL(0x00649804, u8)++;
                sndFXStart(0x18, 0x6e, 0x40);
                goto L1c73;
            case 7:
                RE_GLOBAL(0x00649850, u8) = 1;
                RE_GLOBAL(0x006493E8, u8) = 1;
                RE_GLOBAL(0x0064A470, u8) = 0;
                RE_GLOBAL(0x00649804, u8)--;
                sndFXStart(0x18, 0x6e, 0x40);
            L1c73:;
                FontGlow_StartErase(RE_GLOBAL(0x006493EC, FontGlow*));
                layer->flags |= 3;
                if (RE_GLOBAL(0x0064A960, SpeechQueue*) != NULL)
                    Scroller_RequestStop((Scroller*)RE_GLOBAL(0x0064A960, SpeechQueue*));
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
            if (TR_BITS(infoFade) == 0x3f800000 && (FontGlow_IsIdle(RE_GLOBAL(0x006493EC, FontGlow*)) & 0xff)) {
                LayerPool_SetVisible(g_FrontendPool, layer, 0);
                if (leaveToMenu != 0)
                    nextScreen = M8(menu, 5);
                goto L0b87;
            }
            break;
        default:
            break;
        }
        goto L372b;

        // ---- state 6: pilot slots (three cards, left / right scroll) ----
    L1d7f:;
        SaveSlots_UpdateScroll((u32)menu, dt);
        if (!(TR_VF(RE_ADDR(0x00649800)) < 0.0f || TR_VF(RE_ADDR(0x00649800)) > 0.0f)) {
            if (Input_GetMenuKeys(a) & 0x400100) {
                sndFXStart(0x17, 0x7f, 0x40);
                TR_VF(RE_ADDR(0x0064A9C8)) = (f32)(1.0 - (double)dt);
                TR_VB(RE_ADDR(0x00649800)) = 0xbf800000;
                RE_GLOBAL(0x00649C6C, u8)--;
                if ((s8)RE_GLOBAL(0x00649C6C, u8) < 0)
                    RE_GLOBAL(0x00649C6C, u8) = 2;
                RE_GLOBAL(0x0064A968, u8) = 0;
            }
            if (Input_GetMenuKeys(a) & 0x800200) {
                sndFXStart(0x17, 0x7f, 0x40);
                TR_VB(RE_ADDR(0x00649800)) = 0x3f800000;
                RE_GLOBAL(0x00649C6C, u8)++;
                if ((s8)RE_GLOBAL(0x00649C6C, u8) == 3)
                    RE_GLOBAL(0x00649C6C, u8) = 0;
                RE_GLOBAL(0x0064A968, u8) = 0;
            }
        }
        {
            volatile f32 fm = (f32)crt_fmod((double)TR_VF(RE_ADDR(0x0064A9C8)), 1.0);
            f32 ss = Math_SmoothStep(fm);
            s32 cur = (s8)RE_GLOBAL(0x00649C6C, u8);
            SaveSlots_Update((f32)((double)ss / (double)3.0f + (double)cur / (double)3.0f));
        }
        Input_ClearMenuBits(a, 0xc00300);
        if ((TR_VF(RE_ADDR(0x0064A9C8)) < 0.0f || TR_VF(RE_ADDR(0x0064A9C8)) > 0.0f) && TR_VB(RE_ADDR(0x0064A9C8)) != 0x3f800000) {
            Input_ClearMenuBits(a, 0x9000);
            Input_ClearMenuBits(a, 0xf00);
            Input_ClearMenuBits(a, 0xf00000);
        }
        if (RE_GLOBAL(0x0064A896, u8) == 0 || RE_GLOBAL(0x0064A8DE, u8) == 0 || RE_GLOBAL(0x0064A926, u8) == 0) {
            Input_ClearMenuBits(a, 0x4000);
            goto L0729;
        }
        if (Input_GetMenuKeys(a) & 0x4000) {
            sndFXStart(0x6d, 0x64, 0x40);
            TR_BITS(slotFade) = 0x3f800000;
            slotOpened = 0;
            state = 0xa;
            goto L372b;
        }
        goto L0729;

        // ---- state 7: new pilot: slide the card in, then the name letter wheel ----
    L1f92:;
        if (TR_VF(RE_ADDR(0x0064AAC4)) > 0.0f) {
            s = (double)TR_VF(RE_ADDR(0x0064AAC4)) - (double)dt;
            TR_VF(RE_ADDR(0x0064AAC4)) = (f32)s;
            if (!(s >= 0.0))
                TR_VB(RE_ADDR(0x0064AAC4)) = 0;
        }
        if (TR_VF(RE_ADDR(0x0064AAC4)) >= 0.5f)
            tF = TR_VF(RE_ADDR(0x0064AAC4));
        else
            tF = 0.5f;
        yF = tF;                                           // l10c
        yF = (f32)(((double)yF - (double)0.5f) * (double)2.0f);
        SaveSlots_SetColours(yF, 1, 1, 0, 0);
        layer = Backdrop_GetLayer(TR_SLOT_BD((s8)RE_GLOBAL(0x0064A9CC, u8)));
        switch (newStage) {
        case 0:
            layer->flags |= 1;
            layer->rgba[3] = (u8)TR_FTOL((double)TR_VF(RE_ADDR(0x0064AAC4)) * (double)255.0f);
            if (!(TR_VF(RE_ADDR(0x0064AAC4)) < 0.0f || TR_VF(RE_ADDR(0x0064AAC4)) > 0.0f)) {
                LayerPool_SetVisible(g_FrontendPool, layer, 0);
                SaveSlots_Select(RE_GLOBAL(0x0064A9CC, u8), (u32)"level0");
                newStage = 1;
            }
            break;
        case 1:
            if (*(u8*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x16) != 0 &&
                !(*(f32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x18) < 1.0f || *(f32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x18) > 1.0f))
                newStage = 2;
            break;
        case 2:
            if (nameLen == 3) {
                Menu_SetupConfirm((Menu*)menu, 0, 1);
                Menu_Update((Menu*)menu, dt, menuT, 0, 1);
                Menu_SetPending((Menu*)menu, (u32)TextRes_GetString(0xa8));
                state = 8;
            }
            break;
        }
        if (TR_VF(RE_ADDR(0x0064AAC4)) > 0.0f)
            goto L372b;
        s = (double)TR_VF(RE_ADDR(0x006497FC)) + (double)dt;
        TR_VF(RE_ADDR(0x006497FC)) = (f32)s;
        if (s > 1.0)
            TR_VB(RE_ADDR(0x006497FC)) = 0x3f800000;
        letter = (u8)TitleText_Update((u32*)RE_ADDR(0x0064A5A8), RE_GLOBAL(0x006493E4, u8*), a, Math_SmoothStep(TR_VF(RE_ADDR(0x006497FC))), dt, 1, (s16)state, 1);
        if (*(f32*)(RE_GLOBAL(0x006493E4, u8*) + 0x14bc) < 0.0f || *(f32*)(RE_GLOBAL(0x006493E4, u8*) + 0x14bc) > 0.0f)
            goto L372b;
        if (Input_GetMenuKeys(a) & 0x9000) {
            if (nameLen < 3) {
                (*(u8**)(menu + 8))[nameLen] = (*(u8**)RE_ADDR(0x005F2D00))[letter];
                nameLen++;
                sndFXStart(0x31, 0x50, 0x40);
                Menu_ShowItems((Menu*)menu, 1, 0);
            } else {
                sndFXStart(0x19, 0x64, 0x40);
            }
        }
        if (Input_GetMenuKeys(a) & 0x4000) {
            if (nameLen > 0) {
                sndFXStart(0x7c, 0x7f, 0x40);
                nameLen--;
                (*(u8**)(menu + 8))[nameLen] = 0x2d;
                Menu_ShowItems((Menu*)menu, 1, 0);
            } else {
                sndFXStart(0x19, 0x64, 0x40);
            }
        }
        goto L372b;

        // ---- state 8: name entered, the letter wheel fades out ----
    L2333:;
        if (TR_VF(RE_ADDR(0x0064AAC4)) >= 1.0f)
            goto L0729;
        s = (double)TR_VF(RE_ADDR(0x0064AAC4)) + (double)dt;
        TR_VF(RE_ADDR(0x0064AAC4)) = (f32)s;
        if (s > 1.0)
            TR_VB(RE_ADDR(0x0064AAC4)) = 0x3f800000;
        {
            f32 arg = (f32)(1.0 - (double)TR_VF(RE_ADDR(0x0064AAC4)));
            TitleText_Update((u32*)RE_ADDR(0x0064A5A8), RE_GLOBAL(0x006493E4, u8*), a, Math_SmoothStep(arg), dt, 0, (s16)state, 0);
        }
        SaveSlots_SetColours(TR_VF(RE_ADDR(0x0064AAC4)), 0, 1, 0, 0);
        goto L372b;

        // ---- state 9: erase pilot: fade the card, then the difficulty rows ----
    L23ce:;
        layer = Backdrop_GetLayer(TR_SLOT_BD((s8)RE_GLOBAL(0x0064A9CC, u8)));
        switch (eraseStage) {
        case 1:
            s = (double)dt * (double)2.0f + (double)eraseFade;
            eraseFade = (f32)s;
            if (s > 1.0) {
                TR_BITS(eraseFade) = 0x3f800000;
                SaveSlots_Select(RE_GLOBAL(0x0064A9CC, u8), (u32)"empty");
                eraseStage = 2;
            }
            break;
        case 2:
            if (*(u8*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x16) != 0 &&
                !(*(f32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x18) < 1.0f || *(f32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x18) > 1.0f))
                eraseStage = 3;
            break;
        }
        if (TR_VF(RE_ADDR(0x0064AAC4)) > 0.0f) {
            s = (double)TR_VF(RE_ADDR(0x0064AAC4)) - (double)dt;
            TR_VF(RE_ADDR(0x0064AAC4)) = (f32)s;
            if (!(s >= 0.0))
                TR_VB(RE_ADDR(0x0064AAC4)) = 0;
            if (TR_VF(RE_ADDR(0x0064AAC4)) > 0.5f)
                tF = (f32)(1.0 - (double)TR_VF(RE_ADDR(0x0064AAC4)));
            else
                tF = TR_VF(RE_ADDR(0x0064AAC4));
            yF = tF;
            yF = (f32)(1.0 - (double)yF * (double)2.0f);
            for (u16 i = (RE_GLOBAL(0x0064AAD4, u8) != 0) ? 2 : 0; i < 5; i++)
                Font_SetLayerAlpha(5, i, (s8)TR_FTOL((double)yF * (double)254.0f));
            SaveSlots_SetColours((f32)(1.0 - (double)TR_VF(RE_ADDR(0x0064AAC4))), 1, 0, 0, 0);
            layer = Font_GetLayer(5, M8(menu, 0x94));
            Font_SetLayerAlpha(5, 8, (s8)TR_FTOL((double)85.0f * (double)menuT * ((double)layer->rgba[3] / (double)255.0f)));
            if (TR_VF(RE_ADDR(0x0064AAC4)) < 0.5f && RE_GLOBAL(0x0064AACC, u8) == 0) {
                Menu_SetupDifficulty((Menu*)menu);
                Menu_Update((Menu*)menu, dt, menuT, 0, 1);
                RE_GLOBAL(0x0064AACC, u8) = 1;
            }
        }
        if (TR_VF(RE_ADDR(0x0064AAC4)) < 0.0f || TR_VF(RE_ADDR(0x0064AAC4)) > 0.0f)
            goto L372b;
        if (eraseStage == 0 || eraseStage == 3) {
            RE_GLOBAL(0x0064AAD4, u8) = 0;
            eraseStage = 0;
            state = (RE_GLOBAL(0x0064AAD0, u8) != 0 ? 6 : 0) + 6;
            RE_GLOBAL(0x0064AAD0, u8) = 0;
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
            M8(menu, 5) = 0;
            goto L0a98;
        }
        goto L0d35;

        // ---- state 0xb: erase confirmation ----
    L2730:;
        {
            u16 r = Title_StepConfirm(0, (u16)state, dt, (s32)menu, menuT, a);
            if (r == 0xffff)
                goto L0729;
            state = r;
        }
        goto L372b;

        // ---- state 0xc: after erase ----
    L2787:;
        switch (RE_GLOBAL(0x0064AAD8, u8)) {
        case 0:
            s = (double)TR_VF(RE_ADDR(0x0064AAC8)) + (double)dt * (double)2.0;
            TR_VF(RE_ADDR(0x0064AAC8)) = (f32)s;
            if (s > 1.0)
                TR_VB(RE_ADDR(0x0064AAC8)) = 0x3f800000;
            layer = Backdrop_GetLayer(TR_SLOT_BD((s8)RE_GLOBAL(0x0064A9CC, u8)));
            layer->flags |= 1;
            layer->rgba[3] = (u8)TR_FTOL((1.0 - (double)TR_VF(RE_ADDR(0x0064AAC8))) * (double)255.0f);
            if (TR_VB(RE_ADDR(0x0064AAC8)) == 0x3f800000) {
                SaveSlots_Select(RE_GLOBAL(0x0064A9CC, u8), (u32)"empty");
                RE_GLOBAL(0x0064AAD8, u8) = 1;
            }
            break;
        case 1:
            if (*(u8*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x16) != 0 &&
                !(*(f32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x18) < 1.0f || *(f32*)(SLOT((s8)RE_GLOBAL(0x0064A9CC, u8)) + 0x18) > 1.0f))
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
        if (M8(menu, 0x94) == 0) {
            letter = (u8)TitleText_Update((u32*)RE_ADDR(0x0064A5A8), RE_GLOBAL(0x006493E4, u8*), a, Math_SmoothStep(passFade), dt, 1, (s16)state, 1);
            if (!(*(f32*)(RE_GLOBAL(0x006493E4, u8*) + 0x14bc) < 0.0f || *(f32*)(RE_GLOBAL(0x006493E4, u8*) + 0x14bc) > 0.0f)) {
                if (Input_GetMenuKeys(a) & 0x9000) {
                    if (codeLen < 8) {
                        (*(u8**)(menu + 8))[codeLen] = (*(u8**)RE_ADDR(0x005F2D00))[letter];
                        codeLen++;
                        sndFXStart(0x31, 0x50, 0x40);
                        Menu_ShowItems((Menu*)menu, 1, 0);
                    } else {
                        sndFXStart(0x19, 0x64, 0x40);
                    }
                }
                if (Input_GetMenuKeys(a) & 0x4000) {
                    if (codeLen > 0) {
                        sndFXStart(0x7c, 0x7f, 0x40);
                        codeLen--;
                        (*(u8**)(menu + 8))[codeLen] = 0x2d;
                        Menu_ShowItems((Menu*)menu, 1, 0);
                    } else {
                        sndFXStart(0x19, 0x64, 0x40);
                    }
                }
            }
            Input_ClearMenuBits(a, 0xc04300);
        } else {
            Input_ClearMenuBits(a, 0xc00300);
            TitleText_Update((u32*)RE_ADDR(0x0064A5A8), RE_GLOBAL(0x006493E4, u8*), a, Math_SmoothStep(passFade), dt, 0, (s16)state, 0);
            M32(RE_GLOBAL(0x006493E4, u8*), 0x14c4) = 0;
        }
        goto L0729;

        // ---- state 0xe: passcode text fades out, back to the previous screen ----
    L2a8e:;
        s = (double)passFade - (double)dt;
        passFade = (f32)s;
        if (!(s >= 0.0))
            TR_BITS(passFade) = 0;
        TitleText_Update((u32*)RE_ADDR(0x0064A5A8), RE_GLOBAL(0x006493E4, u8*), a, Math_SmoothStep(passFade), dt, 0, (s16)state, 0);
        if (passFade < 0.0f || passFade > 0.0f)
            goto L372b;
        nextScreen = M8(menu, 5);
        goto L0b87;

        // ---- state 0xf: passcode screen ----
    L2b04:;
        s = (double)TR_VF(RE_ADDR(0x0064A95C)) * (double)dt + (double)TR_VF(RE_ADDR(0x00649C60));
        TR_VF(RE_ADDR(0x00649C60)) = (f32)s;
        if (s > 1.0)
            TR_VB(RE_ADDR(0x00649C60)) = 0x3f800000;
        if (!(TR_VF(RE_ADDR(0x00649C60)) >= 0.0f))
            TR_VB(RE_ADDR(0x00649C60)) = 0;
        {
            void* table = HighScores_GetTable();
            u8 full = (TR_BITS(menuT) == 0x3f800000);
            Passcode_Screen((s32)table, passState, a, dt, TR_VF(RE_ADDR(0x00649C60)), (s8)full);
        }
        if (passState[0] != 2)
            goto L372b;
        if (TR_BITS(menuT) == 0x3f800000 && (Input_GetMenuKeys(a) & 0xd000)) {
            if (TR_VB(RE_ADDR(0x00649C60)) == 0x3f800000) {
                TR_VB(RE_ADDR(0x0064A95C)) = 0xbf800000;
                sndFXStart(0x6d, 0x64, 0x40);
            }
            if (M8(menu, 0x94) == 0) {
                if (b & 2) {
                    passLeaveFlag = 1;
                    b &= 0xfd;
                }
                passLeave = 1;
            }
        }
        if (!(TR_VF(RE_ADDR(0x00649C60)) < 0.0f || TR_VF(RE_ADDR(0x00649C60)) > 0.0f) && !(TR_VF(RE_ADDR(0x0064A95C)) >= 0.0f)) {
            if (passLeave == 0) {
                LayerPool_SetVisible(g_FrontendPool, Backdrop_GetLayer(RE_GLOBAL(0x0064A958, Backdrop*)), 0);
                nextScreen = M8(menu, 5);
            } else {
                LayerPool_SetVisible(g_FrontendPool, Backdrop_GetLayer(RE_GLOBAL(0x0064A958, Backdrop*)), 0);
                nextScreen = 0xa;
            }
            goto L0b87;
        }
        Input_ClearMenuBits(a, 0x30dc00);
        if (!(TR_VF(RE_ADDR(0x0064A95C)) >= 0.0f))
            TR_BITS(menuT) = TR_VB(RE_ADDR(0x00649C60));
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
            Menu_Update((Menu*)menu, dt, (f32)(1.0 - (double)optFade), 1, 0);
            rgba[0] = (u8)TR_FTOL((double)(s32)(savedRgba & 0xff) * (1.0 - (double)optFade) + (double)(s32)*(u8*)RE_ADDR(0x005F29C4) * (double)optFade);
            rgba[1] = (u8)TR_FTOL((double)(s32)((savedRgba >> 8) & 0xff) * (1.0 - (double)optFade) + (double)(s32)*(u8*)RE_ADDR(0x005F29C5) * (double)optFade);
            rgba[2] = (u8)TR_FTOL((double)(s32)((savedRgba >> 16) & 0xff) * (1.0 - (double)optFade) + (double)(s32)*(u8*)RE_ADDR(0x005F29C6) * (double)optFade);
            rgba[3] = (u8)TR_FTOL((double)(s32)((savedRgba >> 24) & 0xff) * (1.0 - (double)optFade) + (double)(s32)*(u8*)RE_ADDR(0x005F29C7) * (double)optFade);
            Font_SetLayerColour(5, optItem, rgba);
            Font_SetLayerAlpha(5, optItem, (s8)rgba[3]);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 9, 0xfe);
            if (TR_BITS(optFade) == 0x3f800000) {
                menuCopy = (u8*)Menu_Setup((Menu*)menu);
                M16(menu, 0x98) |= (u16)(1u << (optItem & 31));
                M8(menu, 0x28 + optItem) = 0;
                optStage = 1;
            }
            break;
        }
        case 1:
            s = (double)optFade - (double)dt;
            optFade = (f32)s;
            if (!(s >= 0.0))
                TR_BITS(optFade) = 0;
            Menu_Update((Menu*)menu, dt, (f32)(1.0 - (double)optFade), 1, 0);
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
            Menu_Update((Menu*)menu, dt, (f32)(1.0 - (double)optFade), 1, 0);
            Font_SetLayerAlpha(5, optItem, (s8)0xfe);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 9, 0xfe);
            if (TR_BITS(optFade) == 0x3f800000) {
                hal_MemCopy(menu, menuCopy, 0xf8);
                Menu_ShowItems((Menu*)menu, M16(menu, 0x98), 0);
                Menu_SetItemStates((Menu*)menu, a);
                TR_BITS(optFade) = 0;
                optStage = 4;
            }
            break;
        case 4:
            s = (double)optFade + (double)dt;
            optFade = (f32)s;
            if (s > 1.0)
                TR_BITS(optFade) = 0x3f800000;
            Menu_Update((Menu*)menu, dt, optFade, 1, 0);
            Font_SetLayerAlpha(5, optItem, (s8)0xfe);
            Font_SetLayerAlpha(5, 0xa, 0x55);
            Font_SetLayerAlpha(5, 9, 0xfe);
            if (TR_BITS(optFade) == 0x3f800000) {
                M32(menu, 0xa0) = 0;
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
            u8* vol = (u8*)RE_ADDR(0x00704250);
            yF = (f32)(s32)((s32)M8(menu, 0x94) * 0x24 - (s32)(M8(menu, 0x95) * 0x24) / 2 + (s16)M16(menu, 0x96) +
                            (s16)M16(menu, 0x32 + M8(menu, 0x94) * 4) + 7);
            switch (volStage) {
            case 0:
                TR_BITS(volFade) = 0;
                lastMusicVol = vol[1];
                lastSpeechVol = vol[2];
                Font_SetText(8, (char*)TextRes_GetString(0xba), 1, (s16)-0x195, (s16)TR_FTOL((double)yF + (double)2.0f));
                Font_SetText(8, (char*)TextRes_GetString(0xbb), 2, (s16)-0xe8, (s16)TR_FTOL((double)yF + (double)2.0f));
                Font_SetLayerColour(8, 1, (u8*)RE_ADDR(0x005F29BC));
                Font_CentreLayer(8, 1, 1.0f);
                Font_SetLayerColour(8, 2, (u8*)RE_ADDR(0x005F29BC));
                Font_CentreLayer(8, 2, 1.0f);
                volStage = 1;
                // fall through
            case 1:
                s = (double)dt * (double)3.0f + (double)volFade;
                volFade = (f32)s;
                if (s > 1.0)
                    TR_BITS(volFade) = 0x3f800000;
                Slider_Update(g_FrontendPool, volFade, yF, vol[volIdx]);
                Font_SetLayerAlpha(5, M8(menu, 0x94), (s8)TR_FTOL((1.0 - (double)volFade * (double)0.75f) * (double)254.0f));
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
                    if (!(Input_ReadPlayer(a) & 0xc00300) && RE_GLOBAL(0x0064A960, SpeechQueue*) == NULL) {
                        u32 r = (u32)crt_rand();
                        *(u16*)RE_ADDR(0x005F2B24) = ((u16*)RE_ADDR(0x005F2E10))[r & 3];
                        RE_GLOBAL(0x0064A960, SpeechQueue*) = SpeechQueue_Create((s16*)RE_ADDR(0x005F2B24), 0.7f, 0x7f);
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
                RE_GLOBAL(0x00649C64, u8) = (vol[2] == 0);
                Menu_SetItemStates((Menu*)menu, a);
                if (Input_GetMenuKeys(a) & 0xd000) {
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
                Font_SetLayerAlpha(5, M8(menu, 0x94), (s8)TR_FTOL((1.0 - (1.0 - (double)volFade) * (double)0.75f) * (double)254.0f));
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
        SaveSlots_Refresh(0, 0, dt);
        Title_UpdateLogoFade(RE_ADDR(0x0064A5A8), 1.0f);
        Slider_SetStyle(0);
        Menu_UpdatePending((Menu*)menu, dt);
        layer = Backdrop_GetLayer(TR_SLOT_BD((s8)RE_GLOBAL(0x0064A9CC, u8)));
        if (LayerPool_GetVisible(g_FrontendPool, layer) & 0xff)
            Title_SetFontAlpha((f32)(((double)layer->rgba[3] / (double)255.0f) * (double)TR_VF(RE_ADDR(0x00649C68))));
        for (u16 i = 0; i < 3; i++)
            Shadow_Update(g_FrontendPool, g_FrontendPool, TR_SLOT_BD(i), -2.0f);
        if (RE_GLOBAL(0x0064A960, SpeechQueue*) != NULL) {
            if ((SpeechQueue_Update(RE_GLOBAL(0x0064A960, SpeechQueue*), dt) & 0xff) == 1) {
                sndSeqVolume(0x78, 0x1f4, RE_GLOBAL(0x0064A47C, u32), 0);
                RE_GLOBAL(0x0064A960, SpeechQueue*) = NULL;
            }
        }
        if (state == 2) {                                  // the star field model is drawn as an object of the view
            u8* node = *(u8**)(star + 0x14) + 4;
            hal_MtxSetScale((HalMatrix*)(node + 0x1c), TR_F(0x3e8888d7), TR_F(0x3e086e51), 1.0f);
            hal_MtxAddTranslation((HalMatrix*)(node + 0x1c), TR_F(0xbadc3372), TR_F(0xba54562e), TR_F(0x401a826b));
            *(u32*)node = TR_VB(RE_ADDR(0x0064A5A8));
            if (TR_VB(RE_ADDR(0x0064A5A8)) != 0)
                *(u32*)(TR_VB(RE_ADDR(0x0064A5A8)) + 4) = (u32)node;
            *(u32*)(node + 4) = 0;
            TR_VB(RE_ADDR(0x0064A5A8)) = (u32)node;
        }
        if (!(b & 2) || !(lb8 >= 0.0f)) {
            layer = Backdrop_GetLayer(RE_GLOBAL(0x006497F8, Backdrop*));
            layer->rgba[3] = (u8)TR_FTOL((double)menuT * (double)255.0f);
            LayerPool_SetVisible(g_FrontendPool, layer, M8(menu, 4) == 0);
            RE_GLOBAL(0x00649837, u8) = (u8)TR_FTOL((double)menuT * (double)128.0f);
            LayerPool_SetVisible(g_FrontendPool, (FontLayer*)RE_ADDR(0x00649808), M8(menu, 4) == 0);
            layer = Backdrop_GetLayer(RE_GLOBAL(0x0064A87C, Backdrop*));
            layer->rgba[3] = (u8)TR_FTOL((double)menuT * (double)255.0f);
            LayerPool_SetVisible(g_FrontendPool, layer, M8(menu, 4) == 0);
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
            Title_CreateLayer((u8**)RE_ADDR(0x0064A5A8), logoFade, TR_F(TR_VB(RE_ADDR(0x0064A978))), carPos);
            ControlDiagram_Draw((u8**)RE_ADDR(0x0064A5A8), (ControlButton*)noop3, (1.0f - yF * 2.0f) * logoFade);
        }
        if (quit == 1)
            goto L3bbe;
        RE_GLOBAL(0x0064A5B0, FontLayer*) = LayerPool_BuildDrawList(RE_GLOBAL(0x006493F0, LayerPool*));
        RE_GLOBAL(0x0064A5B4, FontLayer*) = LayerPool_BuildDrawList(g_FrontendPool);
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        if (TR_VB(RE_ADDR(0x0064970C)) != 0) {
            hal_FinishView();
            TR_VB(RE_ADDR(0x0064A5B0)) = 0;
            TR_VB(RE_ADDR(0x0064A5B4)) = 0;
            TR_VB(RE_ADDR(0x0064A5A8)) = TR_VB(RE_ADDR(0x0064970C));
            hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        }
        hal_FinishView();
        RE_GLOBAL(0x0064A5B0, FontLayer*) = LayerPool_BuildDrawList(RE_GLOBAL(0x00649708, LayerPool*));
        TR_VB(RE_ADDR(0x0064A5B4)) = 0;
        TR_VB(RE_ADDR(0x0064A5A8)) = 0;
        hal_RenderView((u32*)RE_ADDR(0x0064A5A8));
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_ScreenshotKey();
    }
L3bbe:;
    Title_Shutdown(1);
    hal_BackendEndScene();
    Fade_End(RE_GLOBAL(0x006493F0, LayerPool*), (const s32*)RE_ADDR(0x0064A5A8));
    sndSilence();
    while (!(sndIsIdle() & 0xff))
        ;
    snd_HwCallLocked();
}
RE_HOOK(0x0044AEA0, Title_Run);
