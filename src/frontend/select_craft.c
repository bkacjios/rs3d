// frontend/select_craft.c: the hangar (craft select) screen. Only helpers are ported so far;
// Hangar_Init/Run/Draw are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c.
#include "frontend/common.h"
#include "vr/vr.h"
#include "frontend/fonts.h"
#include "frontend/hangar.h"
#ifdef RE_ENHANCEMENTS
#include "craft/tie_variants.h"
#include "craft/scripted_ship.h"
#include "main/speech_files.h"
#endif
#define g_HangarSelected    RE_GLOBAL(0x006481D8, u8)
#define HD_STATE     RE_GLOBAL(0x006486B0, u8)         // 0 init, 1 intro, 2 craft select, 3 craft shown, 4 falcon detour, 5 fly in, 6 turn, 7 take off, 8 leaving
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
// The hangar has no lights, its light and shade are painted in: for the sun shadows (lighting "ray traced") a light from
// above, a little aslant. y goes down here (the crafts' shadows at 29.35 are under them). Only what is within 5 units
// shadows: the crafts on the floor (they hover up to 3.35 over it, 3.6 along the light), not the roofs of the bays. Its
// shadows take 55% of the light: the floor is darker than the terrain the shadows' brightness follows elsewhere.
static const f32 s_hangarSun[3] = {0.35f, 1.0f, 0.25f};
#ifdef RE_SMALL   // shadows fall on terrain only (s30/s30_dev.c): the hangar keeps the game's own
#define HANGAR_SUN() ((void)s_hangarSun)
#define modern_RtShadows() 0
#else
#define HANGAR_SUN() modern_RtNoteSun(s_hangarSun, 5.0f, 0.55f)
#endif
#else
#define HANGAR_SUN() ((void)0)
#endif
#include <stdio.h>

RE_VAR(0x0064848C, FontFade *, g_HangarLabel);  // mission name fade at the top of the screen
RE_VAR_DEF(0x0064848C, 0x4, FontFade *, g_HangarLabel);
#define g_HangarLabelCraft RE_GLOBAL(0x0064839C, u8)         // craft whose weapon the label shows
#define g_HangarFadeScale  RE_GLOBAL(0x0064820C, f32)
RE_VAR(0x00648158, LayerPool *, g_HangarPool);
RE_VAR_DEF(0x00648158, 0x4, LayerPool *, g_HangarPool);
#define object_count RE_GLOBAL(0x00648210, u16)
RE_VAR(0x006482FC, HangarEntry *, hangar_objs);  // [HANGAR_ENTRIES]
RE_VAR_DEF(0x006482FC, 0x4, HangarEntry *, hangar_objs);
RE_VAR(0x00648500, HangarRoute[6], g_HangarRoutes);
RE_VAR_DEF(0x00648500, 0xd8, HangarRoute[6], g_HangarRoutes);
#define g_HangarParseBuf   ((char*)RE_ADDR(0x00648130))
#define g_LabelColour      ((u8*)RE_ADDR(0x005F1C04))
#define g_HangarLodDist            RE_GLOBAL(0x005F1A40, f32)   // 100.0: distance of the only level of detail of the models here (ModelInst.lodDist)
#define g_HangarWobble             RE_GLOBAL(0x005F1A44, f32)   // how much the player's craft wobbles: 0.5, rises to 3.0 during the take-off (the others 0.5)
#define g_HangarEye                RE_ARRAY(0x005F1A48, f32)   // [3] camera position of the frame: g_HangarCamPos and a slow sway
#define g_HangarTurnRate           RE_ARRAY(0x005F1AB4, f32)   // [entry 1..8] speed of the turn before the take-off, 1 / seconds
#define g_HangarListenerUp         RE_ARRAY(0x005F1B00, f32)   // [3]
#define g_HangarListenerHeading    RE_ARRAY(0x005F1B10, f32)   // [3]
#define g_HangarShadowShape        RE_ARRAY(0x005F1B90, u8)   // [entry 1..8] g_ShadowMaterials index of the craft's shadow
#define g_HangarTitleColour        RE_ARRAY(0x005F1C00, u8)   // rgba of the title line
#define g_HangarShadowColour       RE_ARRAY(0x005F1C08, u8)   // rgba of the shadows
#define g_HangarExitSide           RE_ARRAY(0x005F1C60, u8)   // [level] 0/1: the planet at x = -18 or 18; the take-off follows route 2 or 3
#define g_HangarPlanetScale        RE_ARRAY(0x005F1C78, f32)   // [level]
#define g_HangarHumVoice           RE_GLOBAL(0x00648128, u32)   // voice of the engine hum (sound 0x15)
#define g_HangarDetourDir          RE_GLOBAL(0x00648150, f32)   // state 4: 1.0 on the way to the TIE interceptor, -1.0 on the way back
#define g_HangarCamBlend           RE_GLOBAL(0x00648154, f32)   // position blend 0..1
#define g_HangarPosRoute           RE_GLOBAL(0x0064815C, u8)   // camera route of the position (0)
#define g_HangarRestEntry          RE_GLOBAL(0x00648160, u8)   // entry whose model has the draw flags of a craft at rest, 0 = none
#define g_HangarTurnFromRot        RE_ARRAY(0x006481C8, f32)   // [3] degrees: the craft's rotation when state 6 starts
#define g_HangarCamFromPos         RE_ARRAY(0x006481E0, f32)   // [3] camera position when its flight started (Hangar_SetCamera)
#define g_HangarXwingEntry         RE_GLOBAL(0x006481F4, u16)   // entry of "+xwing"
#define g_HangarTurnFromPos        RE_ARRAY(0x00648200, f32)   // [3] the craft's position when state 6 starts
#define g_HangarCamFromTarget      RE_ARRAY(0x006482D8, f32)   // [3] the same for the point the camera looks at
#define g_HangarPicked             RE_GLOBAL(0x006482E4, u8)   // a craft was chosen while the camera was still moving to it
#define g_HangarStarsEntry         RE_GLOBAL(0x006482E8, u16)   // entry of "-stars" (not read)
#define g_HangarDetourReturn       RE_GLOBAL(0x00648300, u8)   // selected index to go back to after state 4
#define g_HangarListenerOn         RE_GLOBAL(0x00648304, u8)   // the sound listener has been added
#define g_HangarFalconOpen         RE_GLOBAL(0x00648308, u8)   // the falcon can be selected on this level
#define g_HangarBackTarget         RE_ARRAY(0x00648310, f32)   // [3] g_HangarCamTarget when state 4 started
#define g_HangarFlyCamPos          RE_ARRAY(0x00648320, f32)   // [3] where the camera goes to in state 5
#define g_HangarCamWatch           RE_ARRAY(0x00648330, f32)   // [9][3] positions of the actors "camwatch_N"
#define g_HangarCamStart           RE_ARRAY(0x006483A0, f32)   // [8][3] positions of the actors "camstart_N"
#define g_HangarSpeechCut          RE_GLOBAL(0x00648400, u8)   // the speech was stopped by the speech key: 5.0 in place of 3.0 in g_HangarSpeechTimer after it
#define g_HangarShownIndex         RE_GLOBAL(0x00648404, u8)   // selected index at which the camera last came to rest
#define g_HangarSong               RE_GLOBAL(0x00648408, u32)   // sequence of the hangar's song (group 3, song 3)
#define g_HangarFlyT               RE_GLOBAL(0x0064840C, f32)   // 0..1 progress of the step in states 5, 6 and 7
#define g_HangarTakeoffSong        RE_GLOBAL(0x00648490, u32)   // sequence of the take-off's song, set by sndSeqCrossFade
#define g_HangarPilotAnim          RE_GLOBAL(0x00648498, u16)   // texture animation "rp_run" of the running pilots
#define g_HangarDetourTarget       RE_ARRAY(0x006484A0, f32)   // [3] point the camera looks at in state 4 (route 5)
#define g_HangarTargetRoute        RE_GLOBAL(0x006484AC, u8)   // camera route of the point it looks at (1)
#define g_HangarTargetBlend        RE_GLOBAL(0x006484B4, f32)   // target blend 0..1
#define g_HangarCamPos             RE_ARRAY(0x006484B8, f32)   // [3] camera position
#define g_HangarCamPitch           RE_GLOBAL(0x006484C8, f32)   // degrees
#define g_HangarCamYaw             RE_GLOBAL(0x006484CC, f32)   // degrees
#define g_HangarCamRoll            RE_GLOBAL(0x006484D0, f32)   // degrees: follows the change of the yaw
#define g_HangarOtherEntry         RE_GLOBAL(0x006484D4, u16)   // entry number of every model that needs no name (not read)
#define g_HangarDetourT            RE_GLOBAL(0x006484D8, f32)   // 0..1 position on the routes 4 and 5
#define g_HangarBackPos            RE_ARRAY(0x006484E8, f32)   // [3] g_HangarCamPos when state 4 started
#define g_HangarLabelAlpha         RE_GLOBAL(0x006485E8, f32)   // 0..1 of the title line (font 2); goes to 0 while the Naboo starfighter is shown
#define g_HangarDetourPos          RE_ARRAY(0x006485F0, f32)   // [3] camera position in state 4 (route 4)
#define g_HangarCraftY             RE_GLOBAL(0x006485FC, f32)   // y of the shown craft before it rises to 26.0
#define g_HangarCraftMask          RE_GLOBAL(0x00648600, u32)   // crafts that can be chosen, a bit each
#define g_HangarPlanetEntry        RE_GLOBAL(0x0064869C, u16)   // entry of the level's planet
#define g_HangarCamTarget          RE_ARRAY(0x006486A0, f32)   // [3] point the camera looks at
#define g_HangarRoomEntry          RE_GLOBAL(0x006486AC, u16)   // entry of "+hangar_pc" (not read)
#define g_HangarListenerPos        RE_ARRAY(0x006486B8, f32)   // [3]

RE_FUNC(0x004472C4, char*, __cdecl, Hangar_FormatSecondaryWeapon, (u8 level, u8 craft));
RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, u8, __cdecl, sndIsIdle, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool));

// 00441360: text of a label after its first character, up to a '#' or '*' (shared buffer)
__attribute__((noipa)) char* __cdecl Hangar_ParseLabel(const char* s)
{
    s32 n = 0;
    for (s32 i = 1; s[i] != '\0' && s[i] != '#' && s[i] != '*'; i++)
        g_HangarParseBuf[n++] = s[i];
    g_HangarParseBuf[n] = '\0';
    return g_HangarParseBuf;
}
RE_HOOK(0x00441360, Hangar_ParseLabel);

// 00443015: append a model entry; its index is stored in *outId
__attribute__((noipa)) void __cdecl Hangar_AddEntry(u16* outId, const char* name, u16 flags)
{
    *outId = object_count;
    hangar_objs[object_count].name = name;
    hangar_objs[object_count].flags = flags;
    object_count++;
}
RE_HOOK(0x00443015, Hangar_AddEntry);

// 004435e3: silence, wait for the sound hardware to drain, end the scene, drop the fade
__attribute__((noipa)) void __cdecl Hangar_Shutdown(void)
{
    sndSilence();
    while (!sndIsIdle())
        ;
    hal_BackendEndScene();
    Fade_End(g_HangarPool);
    Speech_Shutdown();
}
RE_HOOK(0x004435E3, Hangar_Shutdown);

// 00446f39: set the alpha of a shadow's polygons
__attribute__((noipa)) void __cdecl Hangar_SetEntryFlag(ShadowPrimList* list, u8 flag)
{
    ShadowPoly* e = list->polys;
    for (u32 i = 0; i < list->count; i++) {
        e->rgba[3] = flag;
        e++;
    }
}
RE_HOOK(0x00446F39, Hangar_SetEntryFlag);

// 004470b1: camera position and target (3 floats each), reset of the transition state
__attribute__((noipa)) void __cdecl Hangar_SetCamera(const u32* pos, const u32* target)
{
    *(u32*)&g_HangarTargetBlend = 0;
    *(u32*)&g_HangarCamBlend = 0;
    *(u32*)g_HangarCamFromPos = pos[0];
    *(u32*)&g_HangarCamFromPos[1] = pos[1];
    *(u32*)&g_HangarCamFromPos[2] = pos[2];
    *(u32*)g_HangarCamFromTarget = target[0];
    *(u32*)&g_HangarCamFromTarget[1] = target[1];
    *(u32*)&g_HangarCamFromTarget[2] = target[2];
}
RE_HOOK(0x004470B1, Hangar_SetCamera);

// 0044720a: create the label with the secondary weapon (font 2, layers 1 and 2)
__attribute__((noipa)) void __cdecl Hangar_CreateLabel(u8 level, u8 craft)
{
    char* text = Hangar_FormatSecondaryWeapon(level, craft);
    g_HangarLabel = FontFade_Create(2, text, 0x10, 1, -0x140, 0x97);
    Font_SetLayerColour(2, 1, g_LabelColour);
    Font_SetLayerColour(2, 2, g_LabelColour);
    g_HangarLabelCraft = craft;
}
RE_HOOK(0x0044720A, Hangar_CreateLabel);

// 00447268: change the label text when the craft changed, then advance its fade
void __cdecl Hangar_SetLabel(u8 level, s8 craft, f32 dt)
{
    if ((u8)craft != g_HangarLabelCraft) {
        FontFade_SetText(g_HangarLabel, Hangar_FormatSecondaryWeapon(level, (u8)craft));
        g_HangarLabelCraft = (u8)craft;
    }
    FontFade_Update(g_HangarLabel, g_HangarFadeScale, dt);
}
RE_HOOK(0x00447268, Hangar_SetLabel);

RE_FUNC(0x0043D9C4, f32, __cdecl, Math_SmoothStep, (f32 t));
RE_FUNC(0x0043E04E, void, __cdecl, Vec3_Lerp, (f32* out, const f32* a, const f32* b, f32 t));
RE_FUNC(0x0043E4BE, u32, __cdecl, Input_GetMenuKeys, (u32 player));
RE_FUNC(0x0043E9A0, SpeechQueue*, __cdecl, SpeechQueue_Create, (const s16* ids, f32 gap, u8 volume));
RE_FUNC(0x0043EC20, void, __cdecl, Scroller_RequestStop, (SpeechQueue* q));

RE_VAR(0x006484E0, SpeechQueue *, g_HangarSpeech);
RE_VAR_DEF(0x006484E0, 0x4, SpeechQueue *, g_HangarSpeech);
RE_VAR(0x00648494, FontFade *, g_HangarLabelFade);
RE_VAR_DEF(0x00648494, 0x4, FontFade *, g_HangarLabelFade);
RE_VAR(0x006486C4, void *, hangar_level);
RE_VAR_DEF(0x006486C4, 0x4, void *, hangar_level);
#define g_HangarSpeechTimer RE_GLOBAL(0x00648698, f32)
#define g_HangarSpeechCraft RE_GLOBAL(0x00648690, u8)
#define g_HangarSpoken      RE_ARRAY(0x006484F7, u8)      // per craft: speech already played
RE_VAR(0x005F1B64, const s16*[9], g_HangarSpeechIds);  // per craft: -1 terminated speech ids

#define g_HangarPlayerEntry RE_GLOBAL(0x00648164, u8)    // entry that gets the full-strength glow
#define g_HangarOptionA    RE_GLOBAL(0x006482F8, u8)      // the TIE interceptor is there
RE_FUNC(0x0048CD2A, char*, __cdecl, TextRes_GetString, (s32 index));

#ifdef RE_ENHANCEMENTS
// ---- ships that are not in the original (craft/tie_variants.h) ----
// Each stands there with its passcode, and can be chosen where its missions are (tie_ShipsFor). It has a place (HANGAR_PLACE_*, s_places). The places beside the interceptor are
// reached from the Falcon with up, and left and right go between them (s_tieRow). The others are stops on the camera's way round the
// hangar (Hangar_NextSel); for those that are not beside that way, the camera leaves it (Hangar_LeaveRound). Ships that have the same place
// take turns there: down and up at a stop, up beside the interceptor. The original's ship comes first.
enum { SEL_TIE = 7, SEL_CLOUD_CAR = 8, SEL_BOMBER = 9, SEL_SLAVE1 = 10, SEL_FREE = 11, SEL_COUNT = SEL_FREE + HANGAR_PLACES - HANGAR_PLACE_FREE };

// From a place to the way out of the hangar.
typedef struct HangarWay {
    f32 keys[6][3];             // a spline, flown from the second to the fifth; x and z, and y from the actor's
    f32 times[5];               // the last is never reached
    f32 seconds;
    u8  like;                   // entry whose take-off it has: the camera's place and the speed of the last turn
    f32 camPos[3], camTarget[3];// where it is looked at from, if that is not on the way round
} HangarWay;

typedef struct HangarPlace {
    f32 reach;                  // what fits there: from the ship's middle to its farthest side
    f32 tab, tabTarget;         // where on the camera's way round it is (as HD_TAB_POS)
    HangarWay way;              // none: the original's ships have theirs in the level
} HangarPlace;

#define OUT_KEYS    {0.01f, 0, 7.62f}, {0.01f, 0, 7.62f}
static const HangarPlace s_places[HANGAR_PLACES] = {
    [HANGAR_PLACE_XWING] = {4.5f}, [HANGAR_PLACE_AWING] = {4.0f}, [HANGAR_PLACE_YWING] = {4.6f}, [HANGAR_PLACE_VWING] = {4.0f},
    [HANGAR_PLACE_SPEEDER] = {4.0f}, [HANGAR_PLACE_FALCON] = {9.5f}, [HANGAR_PLACE_NABOO] = {4.2f}, [HANGAR_PLACE_INTERCEPTOR] = {2.3f},
    [HANGAR_PLACE_INTERCEPTOR_LEFT] = {2.6f, 0, 0, {{{33.0f, 0, -27.0f}, {32.6f, 0, -25.6f}, {28.4f, 0, -12.5f}, {7.73f, 0, -4.28f}, OUT_KEYS},
        {0.0f, 0.305f, 0.716f, 1.0f, 2.0f}, 42.0f, 7, {31.6f, 26.7f, -18.9f}, {32.6f, 27.1f, -25.6f}}},
    [HANGAR_PLACE_INTERCEPTOR_RIGHT] = {3.0f, 0, 0, {{{37.7f, 0, -14.9f}, {36.2f, 0, -14.5f}, {28.4f, 0, -12.5f}, {7.73f, 0, -4.28f}, OUT_KEYS},
        {0.0f, 0.2f, 0.66f, 1.0f, 2.0f}, 38.0f, 7, {29.8f, 26.7f, -11.2f}, {36.2f, 27.3f, -14.5f}}},
    [HANGAR_PLACE_BOMBER] = {3.6f, 0.078f, 0.0698f, {{{-27.4f, 0, -15.6f}, {-26.5f, 0, -14.5f}, {-18.0f, 0, -5.5f}, {-8.0f, 0, 1.8f}, OUT_KEYS},
        {0.0f, 0.36f, 0.7f, 1.0f, 2.0f}, 34.0f, 4}},
    [HANGAR_PLACE_CLOUD_CAR] = {3.6f, 0.59f, 0.6f, {{{23.6f, 0, 15.5f}, {22.0f, 0, 14.2f}, {15.4f, 0, 9.8f}, {8.0f, 0, 7.6f}, OUT_KEYS},
        {0.0f, 0.36f, 0.68f, 1.0f, 2.0f}, 25.0f, 1, {17.5f, 26.9f, 7.6f}, {22.0f, 28.0f, 14.2f}}},
    [HANGAR_PLACE_SLAVE1] = {5.6f, 0.945f, 0.945f, {{{-7.9f, 0, -4.5f}, {-7.2f, 0, -3.45f}, {-4.7f, 0, 0.25f}, {-2.3f, 0, 3.95f}, OUT_KEYS},
        {0.0f, 0.33f, 0.66f, 1.0f, 2.0f}, 17.0f, 3, {-0.4f, 26.5f, 3.5f}, {-7.4f, 28.0f, -3.2f}}},
    [HANGAR_PLACE_LEFT_CORNER] = {4.3f, 0.845f, 0.845f, {{{-21.7f, 0, 18.6f}, {-21.0f, 0, 18.0f}, {-17.0f, 0, 14.4f}, {-9.0f, 0, 9.8f}, OUT_KEYS},
        {0.0f, 0.23f, 0.61f, 1.0f, 2.0f}, 29.1f, 2, {-13.8f, 26.7f, 13.2f}, {-21.0f, 27.7f, 18.0f}}},
    [HANGAR_PLACE_LEFT_BAY] = {4.0f, 0.965f, 0.965f, {{{-30.3f, 0, 4.3f}, {-29.0f, 0, 4.2f}, {-22.0f, 0, 3.4f}, {-11.0f, 0, 5.0f}, OUT_KEYS},
        {0.0f, 0.24f, 0.62f, 1.0f, 2.0f}, 35.0f, 5, {-22.6f, 26.9f, 0.4f}, {-29.0f, 27.7f, 4.2f}}},
    [HANGAR_PLACE_LEFT_WALL] = {3.6f, 0.110f, 0.110f, {{{-25.8f, 0, -22.7f}, {-24.0f, 0, -21.5f}, {-14.0f, 0, -14.8f}, {-1.5f, 0, -5.0f}, OUT_KEYS},
        {0.0f, 0.30f, 0.69f, 1.0f, 2.0f}, 46.7f, 4, {-17.2f, 26.8f, -17.2f}, {-24.0f, 27.7f, -21.5f}}},
    [HANGAR_PLACE_RIGHT_BAY] = {3.2f, 0.520f, 0.520f, {{{30.8f, 0, 2.8f}, {29.5f, 0, 3.0f}, {22.5f, 0, 4.2f}, {10.5f, 0, 5.6f}, OUT_KEYS},
        {0.0f, 0.24f, 0.64f, 1.0f, 2.0f}, 35.4f, 4, {22.8f, 26.8f, 6.2f}, {29.5f, 27.7f, 3.0f}}},
    [HANGAR_PLACE_RIGHT_WALL] = {3.0f, 0.480f, 0.480f, {{{37.4f, 0, -6.6f}, {36.0f, 0, -6.5f}, {28.0f, 0, -6.2f}, {13.0f, 0, -5.0f}, OUT_KEYS},
        {0.0f, 0.19f, 0.56f, 1.0f, 2.0f}, 47.2f, 1, {29.4f, 26.8f, -3.4f}, {36.0f, 27.7f, -6.5f}}},
    [HANGAR_PLACE_CENTRE] = {5.5f, 0.420f, 0.420f, {{{1.3f, 0, -11.2f}, {1.0f, 0, -10.0f}, {-0.6f, 0, -3.5f}, {-0.6f, 0, 2.2f}, OUT_KEYS},
        {0.0f, 0.38f, 0.69f, 1.0f, 2.0f}, 22.7f, 2, {7.2f, 26.6f, -5.2f}, {1.0f, 27.7f, -10.0f}}},
    [HANGAR_PLACE_LEFT_DOORS] = {3.0f, 0.870f, 0.870f, {{{-31.9f, 0, 16.1f}, {-30.5f, 0, 16.0f}, {-23.0f, 0, 15.6f}, {-12.0f, 0, 9.0f}, OUT_KEYS},
        {0.0f, 0.23f, 0.63f, 1.0f, 2.0f}, 38.0f, 2, {-23.2f, 26.9f, 16.6f}, {-30.5f, 27.7f, 16.0f}}},
    [HANGAR_PLACE_RIGHT_DOORS] = {3.0f, 0.570f, 0.570f, {{{33.2f, 0, 19.4f}, {32.0f, 0, 18.0f}, {25.5f, 0, 10.4f}, {12.0f, 0, 7.8f}, OUT_KEYS},
        {0.0f, 0.28f, 0.66f, 1.0f, 2.0f}, 41.5f, 4, {26.6f, 26.8f, 12.4f}, {32.0f, 27.7f, 18.0f}}},
    [HANGAR_PLACE_DOORS] = {3.2f, 0.752f, 0.752f, {{{4.3f, 0, 19.8f}, {4.0f, 0, 19.2f}, {2.6f, 0, 16.0f}, {1.2f, 0, 11.8f}, OUT_KEYS},
        {0.0f, 0.28f, 0.65f, 1.0f, 2.0f}, 16.9f, 3, {-1.6f, 26.7f, 13.6f}, {4.0f, 27.7f, 19.2f}}},
};

typedef struct HangarShip {
    u8  variant;                // TIEV_MOD_FIRST and on
    u8  craft;                  // CRAFT_*
    const char* label;          // "+model"
    u8  place;                  // HANGAR_PLACE_*
    f32 y, scale;               // height at rest
    f32 lightX, lightZ;         // size of the shadow on the floor
    u8  shadow;                 // SHADOW_*
    u16 fx;                     // engine
    HangarWay way;              // of its place (Hangar_PlaceShips)
} HangarShip;
static HangarShip s_ships[HANGAR_SHIPS_MAX];             // those of modship_Get, in its order
static ShipPose s_shipPose[HANGAR_SHIPS_MAX];           // of their scripts
static f32 s_shipOut[HANGAR_SHIPS_MAX];                 // how far each is on its way out: 0 parked .. 1 in the air
static StaticActor s_shipActor[HANGAR_SHIPS_MAX];
static u16 s_shipEntry[HANGAR_SHIPS_MAX];
static f32 s_shipLightY[HANGAR_SHIPS_MAX];
static u32 s_shipsHere;                 // those that stand there, 1 << variant: unlocked, on every level, as the original's
static u32 s_shipsFly;                  // tie_ShipsFor the level: of these, those that can be chosen
enum { NUM_ROWS = 3 };
static u8  s_tieRow;                    // in s_rows, the place beside the interceptor that is looked at
static const u8 s_rows[NUM_ROWS] = {HANGAR_PLACE_INTERCEPTOR, HANGAR_PLACE_INTERCEPTOR_LEFT, HANGAR_PLACE_INTERCEPTOR_RIGHT};
static f32 s_rowWay[NUM_ROWS];          // how much of the way from the Falcon bends to each (Hangar_TieWay)
static const HangarShip* s_onPlace[HANGAR_PLACES];      // the ship that stands there; NULL the original's, or nothing
static f32 s_view[HANGAR_PLACES];       // of the places off the camera's way round: 0 the camera is on it, 1 in front of the ship
static u8  s_shownVariant;              // whose weapon the label shows

// The ship of an entry, NULL for the original's.
static const HangarShip* Hangar_Ship(u32 entry)
{
    for (u32 i = 0; i < HANGAR_SHIPS; i++)
        if (s_shipEntry[i] == entry)
            return &s_ships[i];
    return NULL;
}

static u8 Hangar_Kind(u32 entry) { return Hangar_Ship(entry) ? Hangar_Ship(entry)->craft : HANGAR_ENTRY_KIND[entry]; }
static const char* Hangar_ShipPackage(const HangarShip* ship)
{
    return tie_VariantInfo(ship->variant)->package;
}
static char* Hangar_ShipTitle(const HangarShip* ship)
{
    return (char*)tie_VariantInfo(ship->variant)->title;
}
// The entry of the original's ship at a place, 0 for the places it does not have.
static u32 Hangar_GameEntry(u32 place)
{
    static const u8 crafts[HANGAR_PLACE_INTERCEPTOR + 1] = {0, CRAFT_XWING, CRAFT_AWING, CRAFT_YWING, CRAFT_VWING, CRAFT_SPEEDER, CRAFT_FALCON, CRAFT_NABOO, CRAFT_TIE};
    if (place == HANGAR_PLACE_ANY || place > HANGAR_PLACE_INTERCEPTOR)
        return 0;
    for (u32 i = 1; i <= 8; i++)
        if (HANGAR_ENTRY_KIND[i] == crafts[place])
            return i;
    return 0;
}

static u32 Hangar_PlaceOf(u32 sel)
{
    if (sel == SEL_TIE)
        return s_rows[s_tieRow];
    if (sel >= SEL_FREE)
        return HANGAR_PLACE_FREE + sel - SEL_FREE;
    if (sel > SEL_TIE)
        return sel == SEL_CLOUD_CAR ? HANGAR_PLACE_CLOUD_CAR : sel == SEL_BOMBER ? HANGAR_PLACE_BOMBER : HANGAR_PLACE_SLAVE1;
    u32 place = HANGAR_PLACE_XWING;
    while (place < HANGAR_PLACE_NABOO && Hangar_GameEntry(place) != g_HangarCraftMap[sel])
        place++;
    return place;
}

static bool Hangar_ShipHere(const HangarShip* ship) { return (s_shipsHere >> ship->variant & 1) != 0; }
static bool Hangar_ShipFlies(const HangarShip* ship) { return (s_shipsFly >> ship->variant & 1) != 0; }
static const HangarShip* Hangar_ShipAt(u32 sel) { return s_onPlace[Hangar_PlaceOf(sel)]; }      // NULL the original's
static u8 Hangar_EntryOf(u32 sel) { const HangarShip* s = Hangar_ShipAt(sel); return s ? (u8)s_shipEntry[s - s_ships] : g_HangarCraftMap[sel]; }
static u8 Hangar_CraftOf(u32 sel) { return Hangar_ShipAt(sel) ? Hangar_ShipAt(sel)->craft : g_HangarCraftLabel[sel]; }
static bool Hangar_ShipStands(const HangarShip* ship) { return Hangar_ShipHere(ship) && s_onPlace[ship->place] == ship; }

// Another ship has the place now, or it is not here at all.
static bool Hangar_PutAway(u32 entry)
{
    const HangarShip* ship = Hangar_Ship(entry);
    if (ship)
        return !Hangar_ShipStands(ship);
    for (u32 place = HANGAR_PLACE_XWING; place <= HANGAR_PLACE_INTERCEPTOR; place++)
        if (Hangar_GameEntry(place) == entry)
            return s_onPlace[place] != NULL;
    return false;
}

// The ships that take turns at a place, NULL is the original's. How many.
static u32 Hangar_ShipsOn(u32 place, const HangarShip* list[1 + HANGAR_SHIPS_MAX])
{
    u32 n = 0;
    if (place == HANGAR_PLACE_INTERCEPTOR ? g_HangarOptionA != 0 : place == HANGAR_PLACE_NABOO ? RE_GLOBAL(0x00648694, u8) != 0 :   // g_HangarOptionB
        Hangar_GameEntry(place) != 0)
        list[n++] = NULL;
    for (u32 i = 0; i < HANGAR_SHIPS; i++)
        if (s_ships[i].place == place && Hangar_ShipHere(&s_ships[i]))
            list[n++] = &s_ships[i];
    return n;
}

// The next (1) or the last (-1) of them takes the place; false: there is no other.
static bool Hangar_TakeTurn(u32 place, s32 step)
{
    const HangarShip* list[1 + HANGAR_SHIPS_MAX];
    const u32 n = Hangar_ShipsOn(place, list);
    if (n < 2)
        return false;
    u32 i = 0;
    while (i < n - 1 && list[i] != s_onPlace[place])
        i++;
    s_onPlace[place] = list[(i + n + (u32)step) % n];
    return true;
}

// The name of the ship at a stop, and which one of how many it is there.
static char* Hangar_Name(u32 sel)
{
    static char text[4][40];            // the label keeps a pointer to the one before
    static u32 used;
    const HangarShip* ship = Hangar_ShipAt(sel);
    char* title = ship ? Hangar_ShipTitle(ship) : TextRes_GetString(g_HangarCraftLabel[sel] + 0x18);
    const HangarShip* list[1 + HANGAR_SHIPS_MAX];
    const u32 n = Hangar_ShipsOn(Hangar_PlaceOf(sel), list);
    u32 i = 0;
    while (i < n && list[i] != ship)
        i++;
    if (n < 2 || i == n)
        return title;
    char* out = text[used++ & 3];
    snprintf(out, sizeof text[0], "%s %u/%u", title, (unsigned)i + 1, (unsigned)n);
    return out;
}

// Where a ship goes that names no place: where the fewest are of those that it fits. If it fits none, the largest.
static u32 Hangar_FindPlace(f32 reach, const u8 count[HANGAR_PLACES])
{
    u32 best = HANGAR_PLACE_ANY;
    for (u32 p = HANGAR_PLACE_FREE; p < HANGAR_PLACES; p++)
        if (reach <= s_places[p].reach && (best == HANGAR_PLACE_ANY || count[p] < count[best]))
            best = p;
    return best == HANGAR_PLACE_ANY ? HANGAR_PLACE_CENTRE : best;
}

// A mod's ship at its place. count: how many are at each, those that name one already counted.
static void Hangar_FitShip(HangarShip* s, const ModShip* m, bool usable, u8 count[HANGAR_PLACES])
{
    s->place = m->place;
    s->scale = m->scale;
    if (s->place == HANGAR_PLACE_ANY) {
        s->place = usable ? (u8)Hangar_FindPlace(m->reach * m->scale, count) : HANGAR_PLACE_CENTRE;
        count[s->place] += usable;
    }
    // One that is too large for its place is shown smaller, and none stands in the floor; but a script puts its ship where it wants.
    const bool scripted = shipscript_Works(m->script);
    const f32 room = s_places[s->place].reach, tall = (m->above + m->below) * s->scale;
    if (m->reach * s->scale > room)
        s->scale = room / m->reach;
    if (!scripted && s->place != HANGAR_PLACE_FALCON && tall > 0.0f && (m->above + m->below) * s->scale > 4.4f)
        s->scale = 4.4f / (m->above + m->below);
    s->lightX = m->shadow[0] * (s->scale / m->scale);
    s->lightZ = m->shadow[1] * (s->scale / m->scale);
    s->y = m->height > 0.0f ? m->height : 28.44f - m->below * s->scale;     // as high above the floor as the TIEs
    if (!scripted && s->y > 29.25f - m->below * s->scale)
        s->y = 29.25f - m->below * s->scale;
}

// When the hangar opens; s_shipsHere is known, and which of the original's ships are there.
static void Hangar_PlaceShips(void)
{
    static const u8 engines[] = {0xe, 0x11, 0xf, 0x12, 0x13, 0x2e, 7, 7, 0x6f, 0x51, 0x39};     // of the crafts, as Hangar_Init has them, and ENGINE_*
    u8 count[HANGAR_PLACES] = {};
    // All mods' ships that work get a place, here or not, so that one does not stand elsewhere on another level.
    for (u32 i = 0; i < modship_Count(); i++)
        if (modship_Usable(i))
            count[modship_Get(i)->place]++;
    for (u32 i = 0; i < modship_Count(); i++) {
        const ModShip* m = modship_Get(i);
        HangarShip* s = &s_ships[i];
        *s = (HangarShip){.variant = (u8)(TIEV_MOD_FIRST + i), .craft = m->craft, .label = m->label, .shadow = m->v.shadowType,
            .fx = engines[m->v.soundCraft]};
        Hangar_FitShip(s, m, modship_Usable(i), count);
        s_shipPose[i] = k_shipPose;
        s_shipOut[i] = 0.0f;
        scripted_Begin(m);
    }
    for (u32 i = 0; i < HANGAR_SHIPS; i++) {
        s_ships[i].way = s_places[s_ships[i].place].way;
        if (Hangar_GameEntry(s_ships[i].place))
            s_ships[i].way.like = (u8)Hangar_GameEntry(s_ships[i].place);
    }
    memset(s_view, 0, sizeof s_view);
    for (u32 p = 0; p < HANGAR_PLACES; p++) {
        const HangarShip* list[1 + HANGAR_SHIPS_MAX];
        const u32 n = Hangar_ShipsOn(p, list);
        s_onPlace[p] = n ? list[0] : NULL;
        for (u32 i = 0; i < n && s_onPlace[p] && !Hangar_ShipFlies(s_onPlace[p]); i++)      // one that can be chosen comes first
            if (list[i] && Hangar_ShipFlies(list[i]))
                s_onPlace[p] = list[i];
    }
}

// Beside the interceptor.
static bool Hangar_RowHere(u32 row) { return s_onPlace[s_rows[row]] != NULL || (row == 0 && g_HangarOptionA != 0); }
static bool Hangar_AnyTie(void) { return Hangar_RowHere(0) || Hangar_RowHere(1) || Hangar_RowHere(2); }
static u8 Hangar_NextRow(u32 row, u32 step)     // the same one if it is alone
{
    do
        row = (row + step) % NUM_ROWS;
    while (!Hangar_RowHere(row));
    return (u8)row;
}
static bool Hangar_IsFalconStop(u32 sel) { return sel < SEL_TIE && g_HangarCraftLabel[sel] == CRAFT_FALCON; }
static bool Hangar_MayFly(u32 sel)
{
    const HangarShip* ship = Hangar_ShipAt(sel);
    return ship ? Hangar_ShipFlies(ship) : (g_HangarCraftMask >> g_HangarCraftLabel[sel] & 1) != 0;
}
// Stops that are passed over. The Falcon's is not when a TIE is behind it, as the way there is from it, or another ship is there too.
static bool Hangar_Skips(u32 sel)
{
    const HangarShip* list[1 + HANGAR_SHIPS_MAX];
    if (Hangar_ShipAt(sel))
        return false;
    if (sel >= SEL_TIE)
        return true;                    // nothing stands there
    return (Hangar_IsFalconStop(sel) && g_HangarFalconOpen == 0 && !Hangar_AnyTie() && Hangar_ShipsOn(HANGAR_PLACE_FALCON, list) < 2) ||
           (g_HangarCraftLabel[sel] == CRAFT_NABOO && RE_GLOBAL(0x00648694, u8) == 0);      // g_HangarOptionB
}
static f32 Hangar_TabPos(u32 sel);
static f32 Hangar_TabTarget(u32 sel);
static u32 Hangar_Like(u32 entry) { const HangarShip* s = Hangar_Ship(entry); return s ? s->way.like : entry; }

// The next stop to the left (1) or right (-1) on the camera's way round.
static u8 Hangar_NextSel(u32 sel, s32 dir)
{
    u32 next = sel;
    f32 least = 2.0f;
    for (u32 i = 0; i < SEL_COUNT; i++) {
        if (i == sel || i == SEL_TIE)
            continue;
        f32 d = (Hangar_TabPos(i) - Hangar_TabPos(sel)) * (f32)dir;
        if (d <= 0.0f)
            d += 1.0f;
        if (d < least) {
            least = d;
            next = i;
        }
    }
    return (u8)next;
}

// The variant that is shown, for the mission and for the line with the secondary weapon.
static void Hangar_NoteVariant(void)
{
    const u32 sel = g_HangarSelected;
    const HangarShip* ship = Hangar_ShipAt(sel);
    g_TieVariant = ship ? ship->variant : TIEV_INTERCEPTOR;
    if (g_TieVariant != s_shownVariant) {
        s_shownVariant = g_TieVariant;
        g_HangarLabelCraft = 0xff;      // set it again
    }
}

#define Hangar_ShownEntry()     Hangar_EntryOf(g_HangarSelected)

// What is said about the ships that the game itself says nothing about, if there are sounds for it (main/speech_files.h). NULL: none.
static s16* Hangar_ExtraLines(u32 entry)
{
    const HangarShip* ship = Hangar_Ship(entry);
    if (ship == NULL && HANGAR_ENTRY_KIND[entry] != CRAFT_NABOO)
        return NULL;
    return speechfiles_OfShip(ship == NULL ? -1 : (s32)(ship - s_ships));
}
#else
#define Hangar_ShownEntry()     g_HangarCraftMap[g_HangarSelected]
#define Hangar_Kind(entry)      HANGAR_ENTRY_KIND[entry]
#define Hangar_EntryOf(sel)     g_HangarCraftMap[sel]
#define Hangar_CraftOf(sel)     g_HangarCraftLabel[sel]
#define Hangar_MayFly(sel)      ((g_HangarCraftMask & (1u << g_HangarCraftLabel[sel])) != 0)
#define Hangar_Skips(sel)       ((g_HangarCraftLabel[sel] == 5 && g_HangarFalconOpen == 0) || (g_HangarCraftLabel[sel] == 8 && g_HangarOptionB == 0))
#define Hangar_AnyTie()         (g_HangarOptionA != 0)
#define Hangar_Like(entry)      (entry)
#define Hangar_IsFalconStop(sel) (g_HangarCraftLabel[sel] == 5)
#define Hangar_TabPos(sel)      HD_TAB_POS[sel]
#define Hangar_TabTarget(sel)   HD_TAB_TGT[sel]
#endif

// 00446f7d: pressing a menu key (0xf) arms the craft's briefing speech again; a speech for
// another craft is stopped. After the timer passes 5 s (and < 6 s) the craft's speech queue starts.
__attribute__((noipa)) void __cdecl Hangar_HandleInput(void)
{
#ifdef RE_ENHANCEMENTS
    const u8 shown = Hangar_ShownEntry();
    s16* const extra = Hangar_ExtraLines(shown);
    if (extra != NULL) {                // as below; g_HangarSpoken has no room for the ships that are not the game's
        if (HD_STATE < 5 && (Input_GetMenuKeys(g_HangarMenuPlayer) & MENUKEYS_C) != 0) {
            if (g_HangarSpeech == NULL) {
                g_HangarSpeech = SpeechQueue_Create(extra, 0.7f, 0x78);
                g_HangarSpeechCraft = shown;
            } else if (shown != g_HangarSpeechCraft) {
                Scroller_RequestStop(g_HangarSpeech);
            }
        }
        return;
    }
    if (Hangar_Ship(shown) || (g_HangarSelected == SEL_TIE && g_HangarOptionA == 0))
        return;                         // nothing is said about these
#endif
    if ((Input_GetMenuKeys(g_HangarMenuPlayer) & MENUKEYS_C) != 0) {
        u16 craft = g_HangarCraftMap[g_HangarSelected];
        g_HangarSpoken[craft] = 0;
        if (g_HangarSpeech == NULL) {
            g_HangarSpeechTimer = 5.01f;
        } else if (craft != g_HangarSpeechCraft) {
            Scroller_RequestStop(g_HangarSpeech);
            g_HangarSpeechCut = 1;
        }
    }
    if (HD_STATE < 5 && g_HangarSpeechTimer > 5.0f && g_HangarSpeechTimer < 6.0f) {
        u16 craft = g_HangarCraftMap[g_HangarSelected];
        if (g_HangarSpeech == NULL && g_HangarSpoken[craft] == 0) {
            g_HangarSpeech = SpeechQueue_Create(g_HangarSpeechIds[craft], 0.7f, 0x78);
            g_HangarSpoken[craft] = 1;
            g_HangarSpeechTimer = 6.0f;
            g_HangarSpeechCraft = (u8)craft;
        }
    }
}
RE_HOOK(0x00446F7D, Hangar_HandleInput);

// 00447102: advance the two camera blends (position over 7.5 s, target over 5 s) and ease the
// camera between the two stored poses; returns 1 once both blends are complete
__attribute__((noipa)) u8 __cdecl Hangar_UpdateCamera(f32* posOut, f32* targetOut, f32 dt)
{
    if (g_HangarCamBlend < 1.0f) {
        g_HangarCamBlend = dt / 7.5f + g_HangarCamBlend;
        if (g_HangarCamBlend > 1.0f)
            g_HangarCamBlend = 1.0f;
    }
    if (g_HangarTargetBlend < 1.0f) {
        g_HangarTargetBlend = dt / 5.0f + g_HangarTargetBlend;
        if (g_HangarTargetBlend >= 1.0f)
            g_HangarTargetBlend = 1.0f;
    }
    Vec3_Lerp(g_HangarCamPos, g_HangarCamFromPos, posOut, Math_SmoothStep(g_HangarCamBlend));
    Vec3_Lerp(g_HangarCamTarget, g_HangarCamFromTarget, targetOut, Math_SmoothStep(g_HangarTargetBlend));
    return !(g_HangarTargetBlend < 1.0f) && !(g_HangarCamBlend < 1.0f);
}
RE_HOOK(0x00447102, Hangar_UpdateCamera);

RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));

// 00446b6d: load the 14 craft shadow bitmaps from "pl_crafts/shadows_TM" (a list of length-prefixed
// texture records, each a HalTexFile at +4), mark them alpha (flag 0x2000) and make a material of each
__attribute__((noipa)) void __cdecl Hangar_LoadShadows(void)
{
    u8* data = (u8*)Data_Load("pl_crafts/shadows_TM");
    for (s32 i = 0; i < 14; i++) {
        u8* rec = data;
        for (s32 k = 0; k < i; k++)
            rec = (u8*)(((uintptr_t)rec + *(u32*)rec + 7) & ~(uintptr_t)3);
        HalTexFile* file = (HalTexFile*)(rec + sizeof(u32));
        HalTexInfo info;
        HalTexInfo* tex = BITMAP_OPEN(file, &info);
        tex->flags |= HALTEXF_INTENSITY_A;
#ifdef RE_FIXES
        HalMaterial mat = {};   // RE_FIXES: zeroed; the original leaves all but the flags uninitialised
#else
        HalMaterial mat;        // the callee (reset 1) overwrites flags, scales and unk_0c/unk_10 and copies the rest
        mat.name[0] = 0;        // it also runs strlen(name) under an assert (<= 16): an unset name could fail it here
#endif
        mat.flags = HALMATF_TEXTURED;
        mat.scaleU = 1.0f;
        mat.scaleV = 1.0f;
        g_ShadowMaterials[i] = (s16)hal_MaterialCreateAuto(&mat, tex, 1);
    }
    gsys_free(data);
}
RE_HOOK(0x00446B6D, Hangar_LoadShadows);

RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E330, u8, __cdecl, hal_FinishView, (void));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056EAB0, u8, __fastcall, hal_SetBorderFlagC, (u8 on));
RE_FUNC(0x0056EAA0, u8, __fastcall, hal_SetBorderFlagB, (u8 on));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x0048C52A, void, __cdecl, TexAnim_Tick, (f32 dt));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const HalView* view, f32 speed));
RE_FUNC(0x0042896B, u8, __cdecl, Fade_Update, (LayerPool* pool, const HalView* view, f32 dt));
RE_FUNC(0x0042895A, u8, __cdecl, Fade_IsActive, (void));
RE_FUNC(0x0043EA9E, u8, __cdecl, SpeechQueue_Update, (SpeechQueue* q, f32 dt));
void __cdecl Hangar_Draw(u8 index);
void __cdecl Hangar_UpdateLights(void);
RE_FUNC(0x0043DA43, u8, __cdecl, Frustum_TestBox, (HalView* view, HalMatrix* m, f32* min, f32* max, s8 skipDepth));
void __cdecl Hangar_DrawObjects(void);
f32 __cdecl Frontend_GetFrameDelta(void);
void __cdecl Input_PollMenu(void);
FontLayer* __cdecl LayerPool_BuildDrawList(LayerPool* pool);

RE_VAR(0x00648430, HalView, g_HangarView);
RE_VAR_DEF(0x00648430, 0x5c, HalView, g_HangarView);

// 0044341d: frustum-test hangar entry `idx` (u16) and mark it `visible`; a visible entry is
// pushed on the front of the view's node list. Entries flagged 8 are always visible, flag 0x10
// skips the depth planes of the test.
void __cdecl Hangar_UpdateVisible(u32 idx)
{
    HangarEntry* e = &hangar_objs[(u16)idx];
    u16 flags = e->flags;
    if ((flags & HANGARF_ALWAYS) == 0) {
        ModelInst* inst = e->Inst;
        if (!Frustum_TestBox(&g_HangarView, &inst->nodes[0].local, &inst->def->boxMin.x,
                             &inst->def->boxMax.x, (flags & HANGARF_NO_NEAR) == HANGARF_NO_NEAR)) {
            e->visible = 0;
            return;
        }
    }
    ModelInst* inst = e->Inst;
#ifdef RE_MODERN_RENDERER
    if (!(flags & HANGARF_CRAFT) && modern_RtShadows())   // the room and its fittings take the crafts' shadows, cast none (HANGAR_SUN)
        modern_RtNoCast(inst);
#endif
    ModelNode* node = inst->nodes;
    node->drawNext = g_HangarView.root;
    if (node->drawNext != NULL)
        ((ModelNode*)node->drawNext)->drawPrev = node;
    node->drawPrev = NULL;
    g_HangarView.root = (HalNode*)node;
    e->visible = 1;
}
RE_HOOK(0x0044341D, Hangar_UpdateVisible);

RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005686B0, void, __thiscall, hal_MtxRotateX, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568790, void, __thiscall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568870, void, __thiscall, hal_MtxRotateZ, (HalMatrix* m, f32 deg));
RE_FUNC(0x00569100, u32, __fastcall, hal_SphereInView, (void* view, HalMatrix* m, HalVec3* center, f32 radius, f32* out));
RE_FUNC(0x0059E160, double, __cdecl, crt_fabs, (double x));

#define HANGAR_LIGHT_ENTRY RE_ARRAY(0x005F1B88, u8)      // [8] hangar entry of each floor light
#define HANGAR_LIGHT_SIZE  RE_ARRAY(0x005F1BA0, f32)     // [8][3] light scales (x at +0, z at +8)
#define g_HangarLightY     RE_ARRAY(0x00648410, f32)     // [8] last height used to set the light's glow
#define g_HangarOptionB    RE_GLOBAL(0x00648694, u8)
#define g_HangarDt          RE_GLOBAL(0x0064830C, f32)
#define g_HangarClock       RE_GLOBAL(0x006485D8, f32)    // seconds * 30
RE_VAR(0x00648168, HalLight[1], g_HangarLights);
RE_VAR_DEF(0x00648168, 0x58, HalLight[1], g_HangarLights);
#define g_HangarObjCount   RE_GLOBAL(0x006484DC, u16)
#define g_HangarOptEntryB   RE_GLOBAL(0x006485E0, u16)   // entry shown only while g_HangarOptionB

// push a node on the front of the hangar view's node list
static void Hangar_LinkNode(HalNode* node)
{
    node->next = g_HangarView.root;
    if (node->next != NULL)
        node->next->prev = node;
    node->prev = NULL;
    g_HangarView.root = node;
}

// 00443637: place the floor lights (the first 8 entries' flat light quads, the entries' shadow) under the craft
// positions and the shadow/marker nodes of every entry flagged 0xc0; whatever is in the view is linked in.
// Per light: when the entry's height changed its glow brightness (shadow.prims) follows
// ((y - 26) / 3.35 * 128 + 130); scale is the light's x/z size (table 0x5f1ba0), y is fixed at 29.35.
// Entries of kind 6 / 8 are skipped while their option flag is off.
void __cdecl Hangar_UpdateLights(void)
{
    for (u8 i = 0; i < 8 + HANGAR_SHIPS; i++) {
#ifdef RE_ENHANCEMENTS
        u8 idx = i < 8 ? HANGAR_LIGHT_ENTRY[i] : (u8)s_shipEntry[i - 8];
        f32* lightY = i < 8 ? &g_HangarLightY[i] : &s_shipLightY[i - 8];
#else
        u8 idx = HANGAR_LIGHT_ENTRY[i];
        f32* lightY = &g_HangarLightY[i];
#endif
        HangarEntry* ent = &hangar_objs[idx];
        HalNode* node = &ent->shadow.hal.node;
        f32 pos[3];
        f32 sizeX, sizeZ, radius;
        f32 depth;
        pos[0] = ent->pos.x;
        pos[1] = ent->pos.y;
        pos[2] = ent->pos.z;
        if (*lightY < pos[1] || *lightY > pos[1]) {
            Hangar_SetEntryFlag(&ent->shadow.prims, (u8)(s32)(((double)pos[1] - (double)26.0f) / (double)3.3500004f * (double)128.0f +
                                                        (double)130.0f));
            *lightY = pos[1];
        }
#ifdef RE_ENHANCEMENTS
        if (i >= 8) {
            sizeX = s_ships[i - 8].lightX;
            sizeZ = s_ships[i - 8].lightZ;
        } else
#endif
        {
        sizeX = HANGAR_LIGHT_SIZE[i * 3];
        sizeZ = HANGAR_LIGHT_SIZE[i * 3 + 2];
        }
        pos[1] = 29.35f;
#ifdef RE_ENHANCEMENTS
        const ShipPose* pose = i >= 8 ? &s_shipPose[i - 8] : &k_shipPose;
        sizeX *= pose->shadowW;
        sizeZ *= pose->shadowL;
#endif
        hal_MtxSetScale(&node->local, sizeX, 1.0f, sizeZ);
        hal_MtxRotateZ(&node->local, -ent->rot.z);
#ifdef RE_ENHANCEMENTS
        if (pose->turn != 0.0f)
            hal_MtxRotateY(&node->local, pose->turn);
#endif
        hal_MtxRotateY(&node->local, (f32)((double)ent->rot.y + (double)180.0f));
        hal_MtxAddTranslation(&node->local, pos[0], pos[1], pos[2]);
        radius = sizeX > sizeZ ? sizeX : sizeZ;
        if (!(hal_SphereInView(&g_HangarView, NULL, (HalVec3*)pos, radius, &depth) & 0xff))
            continue;
#ifdef RE_ENHANCEMENTS
        if (Hangar_PutAway(idx) || (i < 8 && HANGAR_ENTRY_KIND[idx] == 6 && g_HangarOptionA == 0))
            continue;
#else
        if (HANGAR_ENTRY_KIND[idx] == 6 && g_HangarOptionA == 0)
            continue;
#endif
        if (idx == g_HangarOptEntryB && g_HangarOptionB == 0)
            continue;
#ifdef RE_MODERN_RENDERER
        if (modern_RtShadows())   // these are the crafts' shadows (g_ShadowMaterials): ray traced instead (HANGAR_SUN)
            continue;
#endif
        Hangar_LinkNode(node);
    }
    for (u8 i = 0; i < g_HangarObjCount; i++) {
        HangarEntry* ent = &hangar_objs[i];
        if (!(ent->flags & (HANGARF_SHADOW | HANGARF_SHADOW_OVAL)))
            continue;
        f32 pos[3];
        volatile f32 w, d;
        HalNode* node = &ent->shadow.hal.node;
        ModelDef* box = ent->Inst->def;
        pos[0] = ent->pos.x;
        pos[1] = ent->pos.y;
        pos[2] = ent->pos.z;
        w = (f32)crt_fabs((double)box->boxMax.x - (double)box->boxMin.x);
        d = (f32)crt_fabs((double)box->boxMax.z - (double)box->boxMin.z);
        if (ent->flags & HANGARF_SHADOW_BIG) {
            w = (f32)((double)w * (double)2.5f);
            d = (f32)((double)d * (double)2.5f);
        }
        if (ent->flags & HANGARF_SHADOW_SMALL) {
            w = (f32)((double)w * (double)0.35f);
            d = (f32)((double)d * (double)0.35f);
        }
        hal_MtxSetScale(&node->local, w, 1.0f, d);
        hal_MtxRotateX(&node->local, ent->rot.x);
        hal_MtxRotateY(&node->local, ent->rot.y);
        hal_MtxRotateZ(&node->local, ent->rot.z);
        hal_MtxAddTranslation(&node->local, pos[0], 29.35f, pos[2]);
#ifdef RE_MODERN_RENDERER
        if (modern_RtShadows())   // the crafts cast their shadows by ray tracing (HANGAR_SUN): not the pictures too
            continue;
#endif
        if (Frustum_TestBox(&g_HangarView, &node->local, &box->boxMin.x, &box->boxMax.x, 0))
            Hangar_LinkNode(node);
    }
}
RE_HOOK(0x00443637, Hangar_UpdateLights);

RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x0056E960, void, __fastcall, hal_ClearObjectViewFlags, (void* obj));

// 00446c2d: set up the shadow of a hangar entry: a flat square of 3x3 points (-0.5..0.5) with four polygons (copied from the
// template 0x5f1cc8), black with the alpha of rgba. With the shadow materials 5 and 0xc the
// polygons span half as much of the picture.
__attribute__((noipa)) void __cdecl Hangar_InitList(HangarShadow* s, u16 material, const u8* rgba)
{
    HalNode* n = &s->hal.node;
    HalObject* o = &s->hal.obj;
    n->children = NULL;
    n->parent = NULL;
    n->prev = NULL;
    n->next = NULL;
    n->objects = o;
    n->unk_14 = 0;
    o->prev = NULL;
    o->next = NULL;
    o->source = NULL;
    o->flags = 0x2860021;
    o->fogDist = 0.0f;
    o->lights = NULL;
    o->numVerts = 9;
    o->numNormals = 0;
    o->prims = &s->prims;
    o->verts = s->verts;
    o->normals = NULL;
    hal_ClearObjectViewFlags(o);
    s->prims.prev = NULL;
    s->prims.next = NULL;
    s->prims.polys = s->polys;
    s->prims.count = 4;
    hal_MemCopy(s->polys, (void*)RE_ADDR(0x005F1CC8), sizeof s->polys);
    for (s32 i = 3; i >= 0; i--) {
        s->polys[i].pad08 = 0;
        s->polys[i].material = material;
    }
    if (material == (u16)g_ShadowMaterials[SHADOW_FALCON] || material == (u16)g_ShadowMaterials[SHADOW_BURN]) {
        s->polys[3].uv[1][0] = 0x800;
        s->polys[3].uv[0][0] = 0x800;
        s->polys[2].uv[3][0] = 0x800;
        s->polys[2].uv[2][0] = 0x800;
        s->polys[1].uv[1][0] = 0x800;
        s->polys[1].uv[0][0] = 0x800;
        s->polys[0].uv[3][0] = 0x800;
        s->polys[0].uv[2][0] = 0x800;
        s->polys[3].uv[3][0] = 0x1000;
        s->polys[3].uv[2][0] = 0x1000;
        s->polys[1].uv[3][0] = 0x1000;
        s->polys[1].uv[2][0] = 0x1000;
    }
    for (s32 i = 0; i < 4; i++) {
        s->polys[i].rgba[0] = 0;
        s->polys[i].rgba[1] = 0;
        s->polys[i].rgba[2] = 0;
        s->polys[i].rgba[3] = rgba[3];
    }
    HalVec3* v = o->verts;
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 3; j++) {
            v->x = (f32)((double)(j - 1) * (double)0.5f);
            v->y = 0.0f;
            v->z = (f32)((double)(i - 1) * (double)0.5f);
            v++;
        }
    }
}
RE_HOOK(0x00446C2D, Hangar_InitList);

RE_FUNC(0x0043D5F5, void, __cdecl, Camera_SplineLookAt, (void* spline, f32* offset, f32* outPos, f32* angles, f32 t));
RE_FUNC(0x0043D62A, void, __cdecl, Camera_SplineLookAtEx, (void* spline, f32* offset, f32* outPos, f32* angles, f32 smooth, f32 unused, f32 t));
RE_FUNC(0x004153E0, void, __cdecl, Glow_Draw, (void* glow, f32* eye, f32 speed));
RE_FUNC(0x0058AE40, u32, __fastcall, sndCheckEmitter, (void* em));
RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 vid, u16 pb));
RE_FUNC(0x0058A620, u8, __fastcall, snd3d_SetEmitter, (void* em, f32* pos, f32* vel, u8 volume));
RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));

#define g_HangarPlayerGlow  RE_GLOBAL(0x006481F8, f32)
#define g_HangarSlideA      RE_GLOBAL(0x006485E4, u16)   // entries that slide sideways (flip direction at +-14)
#define g_HangarDriftA      RE_GLOBAL(0x006481F0, u16)   // entries that drift left, wrapping at -50
#define g_HangarDriftB      RE_GLOBAL(0x006484B0, u16)
#define g_HangarOptEntryA   RE_GLOBAL(0x006485DC, u16)   // entry shown only while g_HangarOptionA

#ifdef RE_ENHANCEMENTS
// What the ship's script says of it, NULL if it has none. It turns the matrix before the entry's own turn.
static const ShipPose* Hangar_PoseShip(HangarEntry* e, u32 entry, HalMatrix* m)
{
    const HangarShip* ship = Hangar_Ship(entry);
    if (ship == NULL || !Hangar_ShipHere(ship))
        return NULL;
    const u32 i = (u32)(ship - s_ships);
    const ModShip* mod = modship_Get(i);
    if (!mod->hasScript)
        return NULL;
    const u8 state = entry == g_HangarPlayerEntry ? HD_STATE : 0;       // it stays where it is while another one flies out
    if (state < 5)
        s_shipOut[i] = 0.0f;
    else if (state < 8)
        s_shipOut[i] = state == 5 ? (g_HangarFlyT < 1.0f ? g_HangarFlyT : 1.0f) : 1.0f;
    scripted_Hangar(mod, e->Inst, s_shipOut[i], e->scale, e->pos.y, &s_shipPose[i]);
    hal_MtxRotateX(m, s_shipPose[i].tilt);
    hal_MtxRotateY(m, s_shipPose[i].turn);
    return &s_shipPose[i];
}
#endif

// 0044624c: animate every hangar entry (not flagged 2) and place its model; then frustum-cull it.
void __cdecl Hangar_DrawObjects(void)
{
    for (u32 i = 0; i < g_HangarObjCount; i++) {
        HangarEntry* e = &hangar_objs[i];
        u16 flags = e->flags;
        if (flags & HANGARF_STATIC)
            continue;
        HalMatrix* m = &e->Inst->nodes[0].local;
        e->prevPos.x = e->pos.x;
        e->prevPos.y = e->pos.y;
        e->prevPos.z = e->pos.z;
        f32 scale = e->scale;
        hal_MtxSetScale(m, scale, scale, scale);
#ifdef RE_ENHANCEMENTS
        const ShipPose* pose = Hangar_PoseShip(e, i, m);
#endif
        if (e->routeTime > 0.0f) {
            if (!(flags & HANGARF_CRAFT)) {
                volatile f32* pos = &e->routePos;   // stored and reloaded as f32
                volatile f32 t = *pos / e->routeTime;
                *pos = (f32)((double)*pos + (double)g_HangarDt);
                if (t >= 1.0f) {   // fcomp + test ah,1: a NaN skips
                    *pos = (f32)((double)*pos - (double)e->routeTime);
                    t = *pos / e->routeTime;
                    Camera_SplineLookAt(&e->route, &e->actor->hdr.pos.x, &e->pos.x, &e->rot.x, t);
                }
                Camera_SplineLookAtEx(&e->route, &e->actor->hdr.pos.x, &e->pos.x, &e->rot.x,
                                      e->routeLean, e->scale, t);
            } else {
                f32 amp = (i == g_HangarPlayerEntry) ? g_HangarWobble : 0.5f;
#ifdef RE_ENHANCEMENTS
                if (pose)
                    amp *= pose->hover;
#endif
                if (flags & HANGARF_WOBBLE) {
                    hal_MtxRotateZ(m, (f32)(crt_sin((double)g_HangarClock / (double)9.0f) * (double)amp));
                    hal_MtxRotateX(m, (f32)(crt_sin((double)g_HangarClock / (double)11.0f) * (double)amp));
                }
            }
            hal_MtxRotateZ(m, e->rot.z);
            hal_MtxRotateX(m, e->rot.x);
            hal_MtxRotateY(m, e->rot.y);
        } else {
            if (i == g_HangarSlideA) {
                volatile f32 d = e->slideBack == 0 ? g_HangarDt : -g_HangarDt;
                volatile f32* px = &e->pos.x;   // stored, then reloaded for the limit tests
                *px = (f32)((double)2.0f * (double)d + (double)*px);
                if ((!(*px >= -14.0f) && e->slideBack != 0) || (*px > 14.0f && e->slideBack == 0))
                    e->slideBack = (u16)~e->slideBack;
            } else if (i == g_HangarDriftA || i == g_HangarDriftB) {
                volatile f32* px = &e->pos.x;
                *px = (f32)((double)*px - (double)g_HangarDt / (double)1.2717f);
                if (!(*px >= -50.0f))   // a NaN also wraps
                    *px = 50.0f;
            }
            hal_MtxRotateX(m, e->rot.x);
            hal_MtxRotateY(m, e->rot.y);
            hal_MtxRotateZ(m, e->rot.z);
        }
#ifdef RE_ENHANCEMENTS
        hal_MtxAddTranslation(m, e->pos.x, e->pos.y + (pose ? pose->lift : 0.0f), e->pos.z);
#else
        hal_MtxAddTranslation(m, e->pos.x, e->pos.y, e->pos.z);
#endif
        if (flags & HANGARF_CRAFT) {
#ifdef RE_ENHANCEMENTS
            if ((flags & HANGARF_GLOW) && !Hangar_PutAway(i))
#else
            if (flags & HANGARF_GLOW)
#endif
                Glow_Draw(e->glow, g_HangarEye, (i == g_HangarPlayerEntry) ? g_HangarPlayerGlow : 3.0f);
            if (e->sound.flags != 0) {
                u16 pitch = e->pitch;
                sndFXPitchBend(sndCheckEmitter(&e->sound), pitch);
                e->vel.x = (f32)((double)e->pos.x - (double)e->prevPos.x);
                e->vel.y = (f32)((double)e->pos.y - (double)e->prevPos.y);
                e->vel.z = (f32)((double)e->pos.z - (double)e->prevPos.z);
                snd3d_SetEmitter(&e->sound, &e->pos.x, &e->vel.x, e->volume);
            }
        }
#ifdef RE_ENHANCEMENTS
        if ((flags & HANGARF_CRAFT) && Hangar_PutAway(i))
            continue;
#endif
        if ((i == g_HangarOptEntryA && g_HangarOptionA == 0) || (i == g_HangarOptEntryB && g_HangarOptionB == 0) ||
            (flags & HANGARF_NOT_DRAWN))
            continue;
        Hangar_UpdateVisible(i);
    }
}
RE_HOOK(0x0044624C, Hangar_DrawObjects);

#define g_HangarResult      RE_GLOBAL(0x006482F4, s32)    // 0xfffffe = back
RE_FUNC(0x00568550, void, __thiscall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x005694B0, void, __fastcall, hal_SplineEval, (const HalSpline* spline, HalVec3* out, f32 t));
RE_FUNC(0x00568020, f32, __stdcall, Math_Asin, (f32 x));
RE_FUNC(0x00568A80, f32, __fastcall, hal_VecNormalize, (HalVec3* v));
RE_FUNC(0x00568950, void, __fastcall, hal_MtxTransformPoint, (HalMatrix* m, HalVec3* in, HalVec3* out));
RE_FUNC(0x00568820, void, __thiscall, hal_MtxSetRotY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568400, void, __fastcall, hal_MtxInverse, (HalMatrix* out, HalMatrix* in));
RE_FUNC(0x0058B021, u32, __fastcall, sndAddListener, (void* li, HalVec3* pos, HalVec3* dir, HalVec3* heading, HalVec3* up, f32 frontSurDis, f32 backSurDis, f32 soundSpeed, u32 flags, u8 vol));
RE_FUNC(0x0058AEB7, u32, __fastcall, sndUpdateListener, (void* li, HalVec3* pos, HalVec3* dir, HalVec3* heading, HalVec3* up, u8 vol));
RE_FUNC(0x0059538D, void, __fastcall, sndSeqCrossFade, (void* cf, u32* newSeqId));
RE_FUNC(0x0058ADA8, u32, __fastcall, sndRemoveEmitter, (void* em));
RE_FUNC(0x0058F878, u32, __fastcall, sndFXKeyOff, (u32 vid));
RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (u8 vol, u16 timeMs, u32 seqId, u8 endAction));
RE_FUNC(0x00473139, void, __cdecl, Particle_UncacheModel, (void* model));
RE_FUNC(0x00471C50, ModelNode*, __cdecl, Model_FindNode, (void* inst, const char* name, void** outInfo));


#define HD_POS       RE_GLOBAL(0x006481C0, f32)        // position on the spline of the selected craft's camera
#define HD_TARGET    RE_GLOBAL(0x006482EC, f32)        // the same for the look-at spline
#define HD_POSVEL    RE_GLOBAL(0x006481D4, f32)
#define HD_TARGETVEL RE_GLOBAL(0x006481EC, f32)
#define HD_TAB_POS   RE_ARRAY(0x005F1A78, f32)         // [8] spline position at which each craft is shown
#define HD_TAB_TGT   RE_ARRAY(0x005F1A98, f32)
#define HD_ENT(i)    (&hangar_objs[i])
RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol));
#ifdef RE_ENHANCEMENTS
static f32 Hangar_TabPos(u32 sel) { return sel <= SEL_TIE ? HD_TAB_POS[sel] : s_places[Hangar_PlaceOf(sel)].tab; }
static f32 Hangar_TabTarget(u32 sel) { return sel <= SEL_TIE ? HD_TAB_TGT[sel] : s_places[Hangar_PlaceOf(sel)].tabTarget; }
#endif
#define HD_F(x)      ((double)(x))
#define HD_BITS(a)   RE_AT(a, u32)
#define HD_SEL       g_HangarSelected
#define HD_PLAYER    g_HangarPlayerEntry
#define HD_ROUTE(i)  (&g_HangarRoutes[i])
#define HD_PLAYER_Y  (*(u32*)&HD_ENT(HD_PLAYER)->actor->hdr.pos.y)   // the actor's y of the shown craft
#define HD_KEYS      Input_GetMenuKeys(g_HangarMenuPlayer)
#define HD_FILE_NAME "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"

// out += the origin of a route
static void Hangar_AddOffset(uintptr_t out, const HangarRoute* route)
{
    const HalVec3* off = route->origin;
    RE_AT(out, f32) = (f32)(HD_F(RE_AT(out, f32)) + HD_F(off->x));
    RE_AT(out + 4, f32) = (f32)(HD_F(RE_AT(out + 4, f32)) + HD_F(off->y));
    RE_AT(out + 8, f32) = (f32)(HD_F(RE_AT(out + 8, f32)) + HD_F(off->z));
}

// |a - b| as the original builds it (the smaller from the larger, stored as f32; a NaN takes the b - a side)
static f32 Hangar_AbsDiff(f32 a, f32 b)
{
    return !(a > b) ? (f32)(HD_F(b) - HD_F(a)) : (f32)(HD_F(a) - HD_F(b));
}

RE_VAR(0x005F1AD8, SND_CROSSFADE, g_HangarCrossFade);  // from the hangar's song to the take-off's
RE_VAR(0x00648608, SND_LISTENER, g_HangarListener);
RE_VAR_DEF(0x00648608, 0x88, SND_LISTENER, g_HangarListener);

// state 2: ease the velocity *vel of one spline position `cur` toward the craft's spot `tab` (the camera
// spins on the shortest way round: the distance is folded to 0..0.5, the target speed is that distance + 0.005
// capped at `cap` and signed by the direction, the step per frame is capped at `stepCap`)
static void Hangar_EaseVelocity(f32 cur, f32 tab, f32* vel, f32 cap, f32 stepCap)
{
    // the original keeps every one of these in a stack slot, i.e. rounded to f32 between the steps
    volatile f32 dir, dist, want, step, gap;
    double v;
    dir = (f32)(HD_F(tab) - HD_F(cur));
    dist = !(tab >= cur) ? (f32)(HD_F(cur) - HD_F(tab)) : (f32)(HD_F(tab) - HD_F(cur));
    if (dist > 0.5f) {
        dir = -dir;
        dist = (f32)(1.0 - HD_F(dist));
    }
    v = HD_F(dist) + HD_F(0.005f);
    want = (f32)v;          // the compare below uses the unrounded sum
    if (v > HD_F(cap))
        want = cap;
    want = (f32)(HD_F(want) * HD_F(dir >= 0.0f ? 1.0f : -1.0f));
    gap = !(*vel >= want) ? (f32)(HD_F(want) - HD_F(*vel)) : (f32)(HD_F(*vel) - HD_F(want));
    if (gap > stepCap) {
        step = stepCap;
    } else {
        gap = !(*vel >= want) ? (f32)(HD_F(want) - HD_F(*vel)) : (f32)(HD_F(*vel) - HD_F(want));
        step = (f32)(HD_F(gap) / HD_F(2.0f));
    }
    if (!(*vel >= want))
        *vel = (f32)(HD_F(*vel) + HD_F(step));
    if (*vel > want)
        *vel = (f32)(HD_F(*vel) - HD_F(step));
}

#ifdef RE_ENHANCEMENTS
static bool s_upWaits;      // up was pressed on the way to the Falcon

// The camera has only the slow last bit of its way round to go (the ships stand 0.1 to 0.25 apart).
static bool Hangar_NearTab(f32 at, f32 tab)
{
    const f32 d = Hangar_AbsDiff(at, tab);
    return d < 0.05f || d > 0.95f;
}

// Whether the camera is on its way round, or at least there where it leaves it for the ship that is chosen (`there`).
static bool Hangar_ViewsDone(bool there)
{
    for (u32 p = 0; p < HANGAR_PLACES; p++)
        if (s_view[p] != (there && Hangar_PlaceOf(HD_SEL) == p && s_places[p].way.camPos[1] > 0.0f && HD_SEL != SEL_TIE ? 1.0f : 0.0f))
            return false;
    return true;
}

// The original's way from the Falcon ends in front of the interceptor. It bends on the way there and back, so that it ends in front of
// the ship that is looked at. now: at once, else a turn to another ship takes a while.
static void Hangar_TieWay(bool now)
{
    const f32 t = Math_SmoothStep(g_HangarDetourT);
    f32 end[2][3];
    f32* const at[2] = {g_HangarDetourPos, g_HangarDetourTarget};
    for (u32 k = 0; k < 2; k++) {
        hal_SplineEval(&HD_ROUTE(4 + k)->spline, (HalVec3*)at[k], t);
        Hangar_AddOffset((uintptr_t)at[k], HD_ROUTE(4 + k));
        hal_SplineEval(&HD_ROUTE(4 + k)->spline, (HalVec3*)end[k], 1.0f);
        Hangar_AddOffset((uintptr_t)end[k], HD_ROUTE(4 + k));
    }
    for (u32 row = 0; row < NUM_ROWS; row++) {
        const f32 v = s_rowWay[row] + (row == s_tieRow ? g_HangarDt : -g_HangarDt) / 2.2f;
        s_rowWay[row] = now ? (f32)(row == s_tieRow) : v > 1.0f ? 1.0f : v > 0.0f ? v : 0.0f;
        const HangarWay* w = &s_places[s_rows[row]].way;
        const f32 bend = row == 0 ? 0.0f : t * Math_SmoothStep(s_rowWay[row]);
        for (u32 i = 0; i < 3; i++) {
            at[0][i] += (w->camPos[i] - end[0][i]) * bend;
            at[1][i] += (w->camTarget[i] - end[1][i]) * bend;
        }
    }
}

// While a ship off the way round is chosen, takes the camera to where it is seen from, and back afterwards.
static void Hangar_LeaveRound(void)
{
    for (u32 p = 0; p < HANGAR_PLACES; p++) {
        const bool chosen = HD_SEL != SEL_TIE && Hangar_PlaceOf(HD_SEL) == p && s_places[p].way.camPos[1] > 0.0f;
        const f32 v = s_view[p] + (chosen ? g_HangarDt : -g_HangarDt) / 2.2f;
        s_view[p] = v > 1.0f ? 1.0f : v > 0.0f ? v : 0.0f;
        if (s_view[p] > 0.0f) {
            f32 pos[3], target[3];
            memcpy(pos, s_places[p].way.camPos, sizeof pos);
            memcpy(target, s_places[p].way.camTarget, sizeof target);
            const f32 t = Math_SmoothStep(s_view[p]);
            Vec3_Lerp(g_HangarCamPos, g_HangarCamPos, pos, t);
            Vec3_Lerp(g_HangarCamTarget, g_HangarCamTarget, target, t);
        }
    }
}
#endif

// 00443b88: one step of the hangar state machine (HD_STATE), then the camera orientation and the sound
// listener, every frame. `index` is the level index (picks the take-off route at 0x5f1c60).
// Quirks kept: states 6 and 7 enter the state-5 walk code when a fade is already running (the original's
// shared key handler falls into it); in state 3 the wing flags are set again every frame while the craft rests.
__attribute__((noipa)) void __cdecl Hangar_Draw(u8 index)
{
    f32 anglesOut[3] = {0, 0, 0};   // lcc, lc8, lc4
    f32 posOut[3];                  // lbc, lb8, lb4 (written by Camera_SplineLookAt)
    HalMatrix mRotY, mCam;
    f32 diff[3], dir[3];
    f32 yawOld;
    volatile f32 yawDelta;   // the original keeps it in a stack slot (rounded to f32 between the steps)
    u8 first = 0;                   // l44

    if (HD_STATE == 2) {
        f32 ldc = Hangar_AbsDiff(Hangar_TabPos(HD_SEL), HD_POS);
        if (!(ldc >= 0.0002f)) {
            f32 le0 = Hangar_AbsDiff(Hangar_TabTarget(HD_SEL), HD_TARGET);
#ifdef RE_ENHANCEMENTS
            if (!Hangar_ViewsDone(true))
                le0 = 1.0f;     // still on the way there or back
#endif
            if (!(le0 >= 0.0002f)) {
                HD_STATE = 3;
                g_HangarShownIndex = HD_SEL;
                HD_PLAYER = Hangar_EntryOf(g_HangarShownIndex);
                HD_BITS(&g_HangarCraftY) = HD_PLAYER_Y;
            }
        }
        Hangar_EaseVelocity(HD_POS, Hangar_TabPos(HD_SEL), &HD_POSVEL, 0.13f, 0.004f);
        if (!(Hangar_AbsDiff(Hangar_TabPos(HD_SEL), HD_POS) >= 0.0002f))
            HD_POSVEL = 0;
        Hangar_EaseVelocity(HD_TARGET, Hangar_TabTarget(HD_SEL), &HD_TARGETVEL, 0.17f, 0.007f);
        if (!(Hangar_AbsDiff(Hangar_TabTarget(HD_SEL), HD_TARGET) >= 0.0002f))
            HD_TARGETVEL = 0;
    }
    Hangar_HandleInput();
    first = 0;
    switch (HD_STATE) {
    case 0:
        HD_POS = 0;
        HD_STATE = 1;
        first = 1;
        HD_BITS(&g_HangarPlayerGlow) = 0x40400000;   // 3.0
        HD_BITS(&g_HangarCraftY) = HD_PLAYER_Y;
        g_HangarPicked = 0;
        HD_BITS(&g_HangarWobble) = 0x3f000000;   // 0.5
        HD_BITS(&g_HangarSpeechTimer) = 0;
        g_HangarSpeechCraft = 0;
        HD_BITS(&g_HangarFadeScale) = 0;
        g_HangarPosRoute = 0;
        g_HangarTargetRoute = 1;
        // fall through
    case 1: {
        u16 la8;
        HD_POS = (f32)(HD_F(g_HangarDt) / HD_F(3.0f) + HD_F(HD_POS));
        for (la8 = 0; la8 < 8; la8++) {
            if (g_HangarCraftMap[la8] == HD_PLAYER)
                break;
        }
        if (HD_POS >= 1.0f) {
            HD_SEL = (u8)la8;
            g_HangarShownIndex = HD_SEL;
            HD_BITS(&HD_POS) = ((u32*)HD_TAB_POS)[la8];
            HD_BITS(&HD_TARGET) = ((u32*)HD_TAB_TGT)[la8];
            HD_BITS(&g_HangarFadeScale) = 0x3f800000;
            HD_STATE = 3;
            goto after;
        }
        g_HangarFadeScale = Math_SmoothStep(HD_POS);
        hal_SplineEval(&HD_ROUTE(g_HangarTargetRoute)->spline, (HalVec3*)g_HangarCamTarget, HD_TAB_TGT[la8]);
        Hangar_AddOffset((uintptr_t)g_HangarCamTarget, HD_ROUTE(g_HangarTargetRoute));
        hal_SplineEval(&HD_ROUTE(g_HangarPosRoute)->spline, (HalVec3*)g_HangarCamPos, HD_TAB_POS[la8]);
        Hangar_AddOffset((uintptr_t)g_HangarCamPos, HD_ROUTE(g_HangarPosRoute));
        if (HD_STATE != 3)
            Vec3_Lerp(g_HangarCamPos, (f32*)((uintptr_t)g_HangarCamStart + ((u32)HD_PLAYER - 1) * 0xc), g_HangarCamPos, Math_SmoothStep(HD_POS));
        goto after;
    }
    case 2:
        HD_POS = (f32)(HD_F(HD_POSVEL) * HD_F(g_HangarDt) + HD_F(HD_POS));
        HD_TARGET = (f32)(HD_F(HD_TARGETVEL) * HD_F(g_HangarDt) + HD_F(HD_TARGET));
        if (!(HD_POS >= 0.0f))
            HD_POS = (f32)(HD_F(HD_POS) + HD_F(1.0f));
        if (HD_POS >= 1.0f)
            HD_POS = (f32)(HD_F(HD_POS) - HD_F(1.0f));
        if (!(HD_TARGET >= 0.0f))
            HD_TARGET = (f32)(HD_F(HD_TARGET) + HD_F(1.0f));
        if (HD_TARGET >= 1.0f)
            HD_TARGET = (f32)(HD_F(HD_TARGET) - HD_F(1.0f));
        hal_SplineEval(&HD_ROUTE(g_HangarTargetRoute)->spline, (HalVec3*)g_HangarCamTarget, HD_TARGET);
        Hangar_AddOffset((uintptr_t)g_HangarCamTarget, HD_ROUTE(g_HangarTargetRoute));
        hal_SplineEval(&HD_ROUTE(g_HangarPosRoute)->spline, (HalVec3*)g_HangarCamPos, HD_POS);
        Hangar_AddOffset((uintptr_t)g_HangarCamPos, HD_ROUTE(g_HangarPosRoute));
#ifdef RE_ENHANCEMENTS
        Hangar_LeaveRound();
#endif
        // fall through
    case 3: {
        f32 l118 = Hangar_Kind(HD_PLAYER) == 8 ? -1.0f : 1.0f;
        double v = HD_F(g_HangarDt) * HD_F(l118) + HD_F(g_HangarLabelAlpha);
        g_HangarLabelAlpha = (f32)v;
        if (v > 1.0)
            g_HangarLabelAlpha = 1.0f;
        if (!(g_HangarLabelAlpha >= 0.0f))
            g_HangarLabelAlpha = 0;
        if (HD_STATE == 3 && g_HangarPicked != 0)
            goto enter5;
        if (g_HangarPicked == 0 && (HD_KEYS & MENUKEYS_SELECT)) {
            if (!Hangar_MayFly(HD_SEL)) {
                sndFXStart(0x19, 0x5f, 0x40);
            } else if (HD_STATE != 3) {
                sndFXStart(0x18, 0x5f, 0x40);
                g_HangarPicked = 1;
            } else {
                sndFXStart(0x18, 0x5f, 0x40);
                goto enter5;
            }
        }
        goto select;
    }
    case 4: {
#ifdef RE_ENHANCEMENTS
        if (g_HangarDetourDir > 0.0f && g_HangarDetourT >= 1.0f && Hangar_RowHere(s_tieRow)) {      // at the TIEs: between them
            const u8 row = !(HD_KEYS & (MENUKEYS_LEFT | MENUKEYS_RIGHT)) ? s_tieRow : Hangar_NextRow(s_tieRow, HD_KEYS & MENUKEYS_LEFT ? 1 : NUM_ROWS - 1);
            if (row != s_tieRow || ((HD_KEYS & MENUKEYS_UP) && Hangar_TakeTurn(s_rows[row], 1))) {
                s_tieRow = row;
                HD_PLAYER = Hangar_EntryOf(SEL_TIE);
                HD_BITS(&g_HangarCraftY) = HD_PLAYER_Y;
                sndFXStart(0x17, 0x64, 0x40);
                FontFade_SetText(g_HangarLabelFade, Hangar_Name(SEL_TIE));
                Hangar_SetCamera((u32*)g_HangarCamPos, (u32*)g_HangarCamTarget);
                Hangar_TieWay(true);
                if (g_HangarSpeech != NULL)
                    Scroller_RequestStop(g_HangarSpeech);
            } else if (HD_KEYS & MENUKEYS_SELECT) {
                sndFXStart(0x18, 0x5f, 0x40);
                goto enter5;
            } else if (HD_KEYS & MENUKEYS_DOWN) {
                sndFXStart(0x17, 0x64, 0x40);
                HD_BITS(&g_HangarDetourDir) = 0xbf800000;   // -1.0
            }
        } else if (g_HangarDetourDir > 0.0f && g_HangarDetourT < 1.0f && (HD_KEYS & (MENUKEYS_LEFT | MENUKEYS_RIGHT))) {
            // on the way there: right to another one
            const u8 row = Hangar_NextRow(s_tieRow, HD_KEYS & MENUKEYS_LEFT ? 1 : NUM_ROWS - 1);
            if (row != s_tieRow)
                sndFXStart(0x17, 0x64, 0x40);
            s_tieRow = row;
        }
#endif
        u8 back = !(g_HangarDetourDir >= 0.0f) && !(g_HangarDetourT < 0.0f || g_HangarDetourT > 0.0f);
        f32* camTarget = back ? g_HangarBackTarget : g_HangarDetourTarget;
        f32* camPos = back ? g_HangarBackPos : g_HangarDetourPos;
        if (!(Hangar_UpdateCamera(camPos, camTarget, (f32)(HD_F(g_HangarDt) * HD_F(3.5f))) & 0xff))
            goto after;
        {
#ifdef RE_ENHANCEMENTS
            Hangar_TieWay(false);
#else
            f32 ld0 = Math_SmoothStep(g_HangarDetourT);
            hal_SplineEval(&HD_ROUTE(4)->spline, (HalVec3*)g_HangarDetourPos, ld0);
            Hangar_AddOffset((uintptr_t)g_HangarDetourPos, HD_ROUTE(4));
            hal_SplineEval(&HD_ROUTE(5)->spline, (HalVec3*)g_HangarDetourTarget, ld0);
            Hangar_AddOffset((uintptr_t)g_HangarDetourTarget, HD_ROUTE(5));
#endif
        }
        if (g_HangarDetourDir > 0.0f) {
            if (!(g_HangarDetourT >= 1.0f)) {
                double v = HD_F(g_HangarDt) / HD_F(5.0f) + HD_F(g_HangarDetourT);
                g_HangarDetourT = (f32)v;
                if (v > 1.0) {
                    g_HangarDetourT = 1.0f;
#ifdef RE_ENHANCEMENTS
                    FontFade_SetText(g_HangarLabelFade, Hangar_Name(SEL_TIE));
                    HD_PLAYER = Hangar_EntryOf(SEL_TIE);
#else
                    FontFade_SetText(g_HangarLabelFade, TextRes_GetString(0x1e));
                    HD_PLAYER = 7;
#endif
                    HD_BITS(&g_HangarCraftY) = HD_PLAYER_Y;
                    HD_BITS(&g_HangarSpeechTimer) = 0x40800000;   // 4.0
                }
            } else if (HD_KEYS & MENUKEYS_SELECT) {
                sndFXStart(0x18, 0x5f, 0x40);
                goto enter5;
            } else if (HD_KEYS & MENUKEYS_DOWN) {
                sndFXStart(0x17, 0x64, 0x40);
                HD_BITS(&g_HangarDetourDir) = 0xbf800000;   // -1.0
            }
        } else if (g_HangarDetourT < 0.0f || g_HangarDetourT > 0.0f) {
            double v = HD_F(g_HangarDetourT) - HD_F(g_HangarDt) / HD_F(5.0f);
            g_HangarDetourT = (f32)v;
            if (!(v >= 0.0)) {
                g_HangarDetourT = 0;
                Hangar_SetCamera((u32*)g_HangarCamPos, (u32*)g_HangarCamTarget);
            }
        } else {
            HD_SEL = g_HangarDetourReturn;
            g_HangarShownIndex = HD_SEL;
            goto newcraft;
        }
        goto after;
    }
    case 5:
        if (!(HD_KEYS & MENUKEYS_SELECT))
            goto walk5;
    leave:
        if (!(Fade_IsActive() & 0xff)) {
            g_HangarResult = Hangar_Kind(HD_PLAYER);
            Fade_Begin(g_HangarPool, &g_HangarView, 24.0f);
            sndSeqVolume(0, 0x15e, g_HangarTakeoffSong, 1);
            sndVolume(0, 0x15e, 0xfe);
            HD_STATE = 8;
            goto after;
        }
    walk5: {
        HangarEntry* ent;
        if (g_HangarFadeScale > 0.0f) {
            double v = HD_F(g_HangarFadeScale) - HD_F(g_HangarDt) * HD_F(200.0f) / HD_F(255.0f);
            g_HangarFadeScale = (f32)v;
            if (!(v > 0.0))
                g_HangarFadeScale = 0;
        }
        ent = HD_ENT(HD_PLAYER);
        if (Hangar_Kind(HD_PLAYER) == 6 && Hangar_Like(HD_PLAYER) == 7) {
            f32 l84 = (f32)(HD_F(ent->routePos) / HD_F(ent->routeTime));
            Vec3_Lerp(g_HangarFlyCamPos, (f32*)((uintptr_t)g_HangarCamWatch + (Hangar_Like(HD_PLAYER) - 1) * 0xc), &g_HangarCamWatch[24], Math_SmoothStep(l84));
        } else {
            u32* w = (u32*)((uintptr_t)g_HangarCamWatch + (Hangar_Like(HD_PLAYER) - 1) * 0xc);
            HD_BITS(g_HangarFlyCamPos) = w[0];
            HD_BITS(&g_HangarFlyCamPos[1]) = w[1];
            HD_BITS(&g_HangarFlyCamPos[2]) = w[2];
        }
        Hangar_UpdateCamera(g_HangarFlyCamPos, &ent->pos.x, g_HangarDt);
        {
            double v = HD_F(g_HangarDt) / HD_F(3.4953814f) + HD_F(g_HangarFlyT);
            g_HangarFlyT = (f32)v;
            if (v > 1.0)
                g_HangarFlyT = 1.0f;
        }
        {
            f32 ay = ent->actor->hdr.pos.y;
            if (ay < 26.0f || ay > 26.0f) {
                f32 s = Math_SmoothStep((f32)(1.0 - HD_F(g_HangarFlyT)));
                ent->actor->hdr.pos.y = (f32)((double)s * (HD_F(g_HangarCraftY) - HD_F(26.0f)) + HD_F(26.0f));
                ent->pitch = (u16)(s32)(long long)(HD_F(g_HangarFlyT) * HD_F(12032.0f) + HD_F(256.0f));
            }
        }
        if (ent->routePos >= ent->routeTime)
            goto after;
        if (!(ent->actor->hdr.pos.y >= 26.5f))
            ent->routePos = (f32)(HD_F(g_HangarDt) * HD_F(4.5f) + HD_F(ent->routePos));
        {
            double q = HD_F(ent->routePos) / HD_F(ent->routeTime);
            f32 l84 = (f32)q;
            f32 t = q > 1.0 ? 1.0f : Math_SmoothStep(l84);
            Camera_SplineLookAtEx(&ent->route, &ent->actor->hdr.pos.x, &ent->pos.x, &ent->rot.x,
                                  ent->routeLean, ent->scale, t);
            if (*(u32*)&t != 0x3f800000)
                goto after;
        }
        HD_BITS(&g_HangarFlyT) = 0;
        {
            u16 r = (u16)(g_HangarExitSide[index] + 2);
            HangarRoute* rt = HD_ROUTE(r);
            ent->route = rt->spline;
            ent->actor->hdr.pos = *rt->origin;
        }
        HD_BITS(g_HangarTurnFromPos) = *(u32*)&ent->pos.x;
        HD_BITS(&g_HangarTurnFromPos[1]) = *(u32*)&ent->pos.y;
        HD_BITS(&g_HangarTurnFromPos[2]) = *(u32*)&ent->pos.z;
        HD_BITS(g_HangarTurnFromRot) = *(u32*)&ent->rot.x;
        HD_BITS(&g_HangarTurnFromRot[1]) = *(u32*)&ent->rot.y;
        HD_BITS(&g_HangarTurnFromRot[2]) = *(u32*)&ent->rot.z;
        if (!(g_HangarTurnFromRot[1] >= -180.0f))
            g_HangarTurnFromRot[1] = (f32)(HD_F(g_HangarTurnFromRot[1]) + HD_F(360.0f));
        if (g_HangarTurnFromRot[1] > 180.0f)
            g_HangarTurnFromRot[1] = (f32)(HD_F(g_HangarTurnFromRot[1]) - HD_F(360.0f));
        HD_STATE = 6;
        goto after;
    }
    case 6: {
        HangarEntry* ent;
        double v;
        if (HD_KEYS & MENUKEYS_SELECT)
            goto leave;
        v = HD_F(g_HangarDt) * HD_F(g_HangarTurnRate[Hangar_Like(HD_PLAYER)]) + HD_F(g_HangarFlyT);
        g_HangarFlyT = (f32)v;
        if (v > 1.0)
            g_HangarFlyT = 1.0f;
        ent = HD_ENT(HD_PLAYER);
        Camera_SplineLookAt(&ent->route, &ent->actor->hdr.pos.x, posOut, anglesOut, 0.0f);
        Vec3_Lerp(&ent->pos.x, g_HangarTurnFromPos, posOut, Math_SmoothStep(g_HangarFlyT));
        Vec3_Lerp(&ent->rot.x, g_HangarTurnFromRot, anglesOut, Math_SmoothStep(g_HangarFlyT));
        if (HD_BITS(&g_HangarFlyT) == 0x3f800000) {
            HD_BITS(&g_HangarFlyT) = 0;
            HD_STATE = 7;
        }
        HD_BITS(g_HangarCamTarget) = *(u32*)&ent->pos.x;
        HD_BITS(&g_HangarCamTarget[1]) = *(u32*)&ent->pos.y;
        HD_BITS(&g_HangarCamTarget[2]) = *(u32*)&ent->pos.z;
        goto after;
    }
    case 7: {
        HangarEntry* ent;
        double v;
        if (HD_KEYS & MENUKEYS_SELECT)
            goto leave;
        v = HD_F(g_HangarDt) / HD_F(4.2129f) + HD_F(g_HangarFlyT);
        g_HangarFlyT = (f32)v;
        if (v > 1.0)
            g_HangarFlyT = 1.0f;
        if (g_HangarFlyT > 0.95f && !(Fade_IsActive() & 0xff)) {
            g_HangarResult = Hangar_Kind(HD_PLAYER);
            Fade_Begin(g_HangarPool, &g_HangarView, 24.0f);
            sndSeqVolume(0, 0x190, g_HangarTakeoffSong, 1);
            sndVolume(0, 0x190, 0xfe);
        }
        if (!(g_HangarWobble >= 3.0f))
            g_HangarWobble = (f32)(HD_F(g_HangarDt) / HD_F(3.0f) + HD_F(g_HangarWobble));
        HD_BITS(&g_HangarPlayerGlow) = 0x41000000;   // 8.0
        HD_BITS(g_HangarCamPos) = HD_BITS(g_HangarFlyCamPos);
        g_HangarCamPos[1] = (f32)(HD_F(Math_SmoothStep(g_HangarFlyT)) + HD_F(g_HangarFlyCamPos[1]));
        g_HangarCamPos[2] = (f32)(HD_F(Math_SmoothStep(g_HangarFlyT)) + HD_F(g_HangarFlyCamPos[2]));
        ent = HD_ENT(HD_PLAYER);
        HD_BITS(g_HangarCamTarget) = *(u32*)&ent->pos.x;
        HD_BITS(&g_HangarCamTarget[1]) = *(u32*)&ent->pos.y;
        HD_BITS(&g_HangarCamTarget[2]) = *(u32*)&ent->pos.z;
        Camera_SplineLookAtEx(&ent->route, &ent->actor->hdr.pos.x, &ent->pos.x, &ent->rot.x,
                              ent->routeLean, ent->scale,
                              (f32)(HD_F(Math_SmoothStep((f32)(HD_F(g_HangarFlyT) / HD_F(2.0f)))) * HD_F(2.0f)));
        goto after;
    }
    case 8:
        goto after;
    default:
        gsys_AssertFail("FALSE", HD_FILE_NAME, 0x628);
        goto after;
    }
    // ---- shared tails of the states above ----
enter5:   // 00443be2 .. leave the craft pick: fly the camera to the craft, switch the music, drop the other engines
    Hangar_SetCamera((u32*)g_HangarCamPos, (u32*)g_HangarCamTarget);
    HD_BITS(&g_HangarFlyT) = 0;
    Model_SetDrawFlags(HD_ENT(g_HangarXwingEntry)->Inst, NULL, 0x10000000, 0x20000000);
    HD_STATE = 5;
    if (g_HangarSpeech != NULL)
        Scroller_RequestStop(g_HangarSpeech);
    g_HangarCrossFade.seqId1 = g_HangarSong;
    g_HangarCrossFade.songData2 = Audio_GetSongData(4);
    sndSeqCrossFade(&g_HangarCrossFade, &g_HangarTakeoffSong);
    if (g_GameInfo.volume[0] > 0x6e)
        sndFXKeyOff(g_HangarHumVoice);
    for (u16 i = 1; i <= 8; i++) {
        if (HD_ENT(i)->sound.flags != 0 && i != HD_PLAYER)
            sndRemoveEmitter(&HD_ENT(i)->sound);
    }
#ifdef RE_ENHANCEMENTS
    if (Hangar_Ship(HD_PLAYER)) {
        HangarEntry* e = HD_ENT(HD_PLAYER);
        const u32 lower = tie_VariantInfo(Hangar_Ship(HD_PLAYER)->variant)->soundFlags;
        const u8 engine = tie_VariantInfo(Hangar_Ship(HD_PLAYER)->variant)->soundCraft;
        if (engine == ENGINE_SHUTTLE) {
            e->volume = SHUTTLE_ENGINE_VOL_HANGAR;
            tie_AddShuttleEngine(&e->sound, &e->pos, &e->vel, lower, SHUTTLE_ENGINE_VOL_HANGAR);
        } else if (engine == ENGINE_CLOUD_CAR) {
            e->volume = CLOUD_CAR_ENGINE_VOL_HANGAR;
            tie_AddCloudCarEngine(&e->sound, &e->pos, &e->vel, lower, CLOUD_CAR_ENGINE_VOL_HANGAR);
        } else
        sndAddEmitter(&e->sound, &e->pos, &e->vel, 10.0f, 0.7f, 0xfu | lower, Hangar_Ship(HD_PLAYER)->fx, (u8)e->volume, 0);
    }
#endif
select:   // 00443d2c: left / right / the falcon detour key
    if (g_HangarPicked != 0)
        goto after;
    if (HD_KEYS & MENUKEYS_LEFT) {
        do {
#ifdef RE_ENHANCEMENTS
            HD_SEL = Hangar_NextSel(HD_SEL, 1);
#else
            HD_SEL = HD_SEL != 6 ? HD_SEL + 1 : 0;
#endif
        } while (Hangar_Skips(HD_SEL));
        goto pick;
    }
    if (HD_KEYS & MENUKEYS_RIGHT) {
        do {
#ifdef RE_ENHANCEMENTS
            HD_SEL = Hangar_NextSel(HD_SEL, -1);
#else
            HD_SEL = HD_SEL != 0 ? HD_SEL - 1 : 6;
#endif
        } while (Hangar_Skips(HD_SEL));
        goto pick;
    }
#ifdef RE_ENHANCEMENTS
    if (HD_STATE < 4) {         // the next ship that has this place; up at the Falcon is the way to the TIEs
        const s32 step = HD_KEYS & MENUKEYS_DOWN ? 1 : (HD_KEYS & MENUKEYS_UP) && !(Hangar_IsFalconStop(HD_SEL) && Hangar_AnyTie()) ? -1 : 0;
        if (step != 0 && Hangar_TakeTurn(Hangar_PlaceOf(HD_SEL), step)) {
            if (g_HangarSpeech != NULL)
                Scroller_RequestStop(g_HangarSpeech);       // it is about the one before
            goto pick;
        }
    }
    // The original takes the key only once the camera stands still, 2.5 s after it is as good as there. Pressed even earlier, it waits.
    if (HD_STATE == 2 && Hangar_IsFalconStop(HD_SEL) && Hangar_AnyTie()) {
        if (HD_KEYS & MENUKEYS_UP)
            s_upWaits = true;
        if (!s_upWaits || !Hangar_NearTab(HD_POS, Hangar_TabPos(HD_SEL)) || !Hangar_NearTab(HD_TARGET, Hangar_TabTarget(HD_SEL)) || !Hangar_ViewsDone(false))
            goto after;
        // The way back ends in front of the Falcon.
        g_HangarShownIndex = HD_SEL;
        HD_PLAYER = Hangar_EntryOf(HD_SEL);
        HD_BITS(&g_HangarCraftY) = HD_PLAYER_Y;
        HD_POS = Hangar_TabPos(HD_SEL);
        HD_TARGET = Hangar_TabTarget(HD_SEL);
        HD_POSVEL = HD_TARGETVEL = 0;
        hal_SplineEval(&HD_ROUTE(g_HangarPosRoute)->spline, (HalVec3*)g_HangarBackPos, HD_POS);
        Hangar_AddOffset((uintptr_t)g_HangarBackPos, HD_ROUTE(g_HangarPosRoute));
        hal_SplineEval(&HD_ROUTE(g_HangarTargetRoute)->spline, (HalVec3*)g_HangarBackTarget, HD_TARGET);
        Hangar_AddOffset((uintptr_t)g_HangarBackTarget, HD_ROUTE(g_HangarTargetRoute));
        goto ties;
    }
#endif
    if ((HD_KEYS & MENUKEYS_UP) && Hangar_IsFalconStop(g_HangarShownIndex) && Hangar_AnyTie()) {
        HD_BITS(g_HangarBackPos) = HD_BITS(g_HangarCamPos);
        HD_BITS(&g_HangarBackPos[1]) = HD_BITS(&g_HangarCamPos[1]);
        HD_BITS(&g_HangarBackPos[2]) = HD_BITS(&g_HangarCamPos[2]);
        HD_BITS(g_HangarBackTarget) = HD_BITS(g_HangarCamTarget);
        HD_BITS(&g_HangarBackTarget[1]) = HD_BITS(&g_HangarCamTarget[1]);
        HD_BITS(&g_HangarBackTarget[2]) = HD_BITS(&g_HangarCamTarget[2]);
#ifdef RE_ENHANCEMENTS
    ties:
        s_upWaits = false;
#endif
        g_HangarDetourReturn = g_HangarShownIndex;
        hal_SplineEval(&HD_ROUTE(4)->spline, (HalVec3*)g_HangarDetourPos, 0.0f);
        Hangar_AddOffset((uintptr_t)g_HangarDetourPos, HD_ROUTE(4));
        hal_SplineEval(&HD_ROUTE(5)->spline, (HalVec3*)g_HangarDetourTarget, 0.0f);
        Hangar_AddOffset((uintptr_t)g_HangarDetourTarget, HD_ROUTE(5));
        sndFXStart(0x17, 0x64, 0x40);
        HD_SEL = 7;
        g_HangarShownIndex = HD_SEL;
#ifdef RE_ENHANCEMENTS
        s_tieRow = Hangar_RowHere(0) ? 0 : Hangar_NextRow(0, 1);        // only the others may be there
        for (u32 row = 0; row < NUM_ROWS; row++)
            s_rowWay[row] = (f32)(row == s_tieRow);
#endif
        HD_BITS(&g_HangarDetourT) = 0;
        HD_BITS(&g_HangarDetourDir) = 0x3f800000;
        Hangar_SetCamera((u32*)g_HangarCamPos, (u32*)g_HangarCamTarget);
        if (g_HangarSpeech != NULL) {
            g_HangarSpeechCraft = g_HangarCraftMap[6];
            Scroller_RequestStop(g_HangarSpeech);
        }
        HD_BITS(&g_HangarSpeechTimer) = 0x41100000;   // 9.0
        HD_STATE = 4;
    }
    goto after;
pick:
    sndFXStart(0x17, 0x64, 0x40);
newcraft:   // 00443e97: back to the free spin with the new craft's name
#ifdef RE_ENHANCEMENTS
    s_upWaits = false;
#endif
    HD_STATE = 2;
    HD_BITS(&g_HangarSpeechTimer) = 0;
#ifdef RE_ENHANCEMENTS
    FontFade_SetText(g_HangarLabelFade, Hangar_Name(HD_SEL));
#else
    FontFade_SetText(g_HangarLabelFade, TextRes_GetString(g_HangarCraftLabel[HD_SEL] + 0x18));
#endif
after:   // 00443cf1: aim the camera: yaw and pitch from the position/target difference, then the listener
    yawOld = g_HangarCamYaw;
    diff[0] = (f32)(HD_F(g_HangarCamTarget[0]) - HD_F(g_HangarCamPos[0]));
    diff[1] = (f32)(HD_F(g_HangarCamTarget[1]) - HD_F(g_HangarCamPos[1]));
    diff[2] = (f32)(HD_F(g_HangarCamTarget[2]) - HD_F(g_HangarCamPos[2]));
    dir[0] = diff[0];
    dir[1] = diff[1];
    dir[2] = diff[2];
    dir[1] = 0;
    hal_VecNormalize((HalVec3*)dir);
    // yaw (0x6484cc) from the horizontal direction; the four quadrant tests run one after the other
    if (!(dir[0] >= 0.0f) && !(dir[2] >= 0.0f))
        g_HangarCamYaw = (f32)(crt_fabs(HD_F(Math_Asin(-dir[0])) * HD_F(57.29578f)) - 180.0);
    if (dir[0] >= 0.0f && !(dir[2] >= 0.0f))
        g_HangarCamYaw = (f32)(-crt_fabs(HD_F(Math_Asin(dir[0])) * HD_F(57.29578f)) - 180.0);
    if (!(dir[0] >= 0.0f) && dir[2] >= 0.0f)
        g_HangarCamYaw = (f32)(-crt_fabs(HD_F(Math_Asin(-dir[0])) * HD_F(57.29578f)));
    if (dir[0] >= 0.0f && dir[2] >= 0.0f)
        g_HangarCamYaw = (f32)crt_fabs(HD_F(Math_Asin(dir[0])) * HD_F(57.29578f));
    if (!(g_HangarCamYaw >= 0.0f))
        g_HangarCamYaw = (f32)(HD_F(g_HangarCamYaw) + HD_F(360.0f));
    hal_MtxSetRotY(&mRotY, -g_HangarCamYaw);
    hal_MtxTransformPoint(&mRotY, (HalVec3*)diff, (HalVec3*)dir);
    dir[0] = 0;
    hal_VecNormalize((HalVec3*)dir);
    // pitch (0x6484c8) from the rotated direction
    if (!(dir[1] >= 0.0f) && !(dir[2] >= 0.0f))
        g_HangarCamPitch = (f32)(crt_fabs(HD_F(Math_Asin(-dir[2])) * HD_F(57.29578f)) - 270.0);
    if (dir[1] >= 0.0f && !(dir[2] >= 0.0f))
        g_HangarCamPitch = (f32)(-crt_fabs(HD_F(Math_Asin(-dir[2])) * HD_F(57.29578f)) - 90.0);
    if (!(dir[1] >= 0.0f) && dir[2] >= 0.0f)
        g_HangarCamPitch = (f32)(-crt_fabs(HD_F(Math_Asin(dir[2])) * HD_F(57.29578f)) - 270.0);
    if (dir[1] >= 0.0f && dir[2] >= 0.0f)
        g_HangarCamPitch = (f32)(crt_fabs(HD_F(Math_Asin(dir[2])) * HD_F(57.29578f)) - 90.0);
    {
        double d = HD_F(g_HangarCamYaw) - HD_F(yawOld);
        yawDelta = (f32)d;
        if (d > HD_F(180.0f))
            yawDelta = (f32)(HD_F(yawDelta) - HD_F(360.0f));
        if (!(yawDelta >= -180.0f))
            yawDelta = (f32)(HD_F(yawDelta) + HD_F(360.0f));
        yawDelta = HD_STATE == 1 ? 0.0f : (f32)(HD_F(yawDelta) * HD_F(0.5f) + HD_F(g_HangarCamRoll));
        g_HangarCamRoll = first != 0 ? 0.0f : (f32)(HD_F(yawDelta) * HD_F(337.5f) / HD_F(360.0f));
    }
    hal_MtxIdentity(&mCam);
    hal_MtxRotateZ(&mCam, g_HangarCamRoll);
    hal_MtxRotateX(&mCam, g_HangarCamPitch);
    hal_MtxRotateY(&mCam, g_HangarCamYaw);
    {
        double x0 = HD_F(g_HangarCamPos[0]);
        g_HangarEye[0] = (f32)(crt_sin(HD_F(g_HangarClock) / HD_F(21.0f)) * 0.10999999940395355 + x0);
        HD_BITS(&g_HangarEye[1]) = HD_BITS(&g_HangarCamPos[1]);
        double z0 = HD_F(g_HangarCamPos[2]);
        g_HangarEye[2] = (f32)(crt_sin(HD_F(g_HangarClock) / HD_F(27.0f)) * 0.09000000357627869 + z0);
    }
    hal_MtxAddTranslation(&mCam, g_HangarEye[0], g_HangarEye[1], g_HangarEye[2]);
    HD_BITS(g_HangarListenerPos) = HD_BITS(g_HangarEye);
    HD_BITS(&g_HangarListenerPos[1]) = HD_BITS(&g_HangarEye[1]);
    HD_BITS(&g_HangarListenerPos[2]) = HD_BITS(&g_HangarEye[2]);
    HD_BITS(g_HangarListenerHeading) = ((u32*)&mCam)[2];
    HD_BITS(&g_HangarListenerHeading[1]) = ((u32*)&mCam)[5];
    HD_BITS(&g_HangarListenerHeading[2]) = ((u32*)&mCam)[8];
    g_HangarListenerUp[0] = -((f32*)&mCam)[1];
    g_HangarListenerUp[1] = -((f32*)&mCam)[4];
    g_HangarListenerUp[2] = -((f32*)&mCam)[7];
    if (g_HangarListenerOn == 0) {
        sndAddListener(&g_HangarListener, (HalVec3*)g_HangarListenerPos, (HalVec3*)g_HangarListenerHeading, (HalVec3*)g_HangarListenerHeading, (HalVec3*)g_HangarListenerUp, 2.0f, 2.0f, 200.0f, 0, 0x7f);
        g_HangarListenerOn = 1;
    }
    sndUpdateListener(&g_HangarListener, (HalVec3*)g_HangarListenerPos, (HalVec3*)g_HangarListenerHeading, (HalVec3*)g_HangarListenerHeading, (HalVec3*)g_HangarListenerUp, 0x7f);
    hal_MtxInverse(&g_HangarView.matrix, &mCam);
    // wing animation of the x-wing (flag 0x10000000 on its nodes "wngrot_a/b") while a craft rests
    if (!(HD_POSVEL < 0.0f || HD_POSVEL > 0.0f) && !(HD_TARGETVEL < 0.0f || HD_TARGETVEL > 0.0f) && HD_STATE == 3) {
        if (g_HangarRestEntry != HD_PLAYER) {
            if (Hangar_Kind(HD_PLAYER) != 0) {
                Model_SetDrawFlags(HD_ENT(HD_PLAYER)->Inst, NULL, 0x20000000, 0x10000000);
                Particle_UncacheModel(HD_ENT(HD_PLAYER)->Inst);
                g_HangarRestEntry = HD_PLAYER;
            } else {
                ModelNode* n = Model_FindNode(HD_ENT(g_HangarXwingEntry)->Inst, "wngrot_a", NULL);
                Model_SetDrawFlags(NULL, n->objects->source, 0x20000000, 0x10000000);
                n = Model_FindNode(HD_ENT(g_HangarXwingEntry)->Inst, "wngrot_b", NULL);
                Model_SetDrawFlags(NULL, n->objects->source, 0x20000000, 0x10000000);
                Particle_UncacheModel(HD_ENT(g_HangarXwingEntry)->Inst);
            }
        }
    } else if (g_HangarRestEntry != 0) {
        if (Hangar_Kind(g_HangarRestEntry) != 0) {
            Model_SetDrawFlags(HD_ENT(g_HangarRestEntry)->Inst, NULL, 0x10000000, 0x20000000);
            Particle_UncacheModel(HD_ENT(g_HangarRestEntry)->Inst);
            g_HangarRestEntry = 0;
        } else {
            ModelNode* n = Model_FindNode(HD_ENT(g_HangarXwingEntry)->Inst, "wngrot_a", NULL);
            Model_SetDrawFlags(NULL, n->objects->source, 0x10000000, 0x20000000);
            n = Model_FindNode(HD_ENT(g_HangarXwingEntry)->Inst, "wngrot_b", NULL);
            Model_SetDrawFlags(NULL, n->objects->source, 0x10000000, 0x20000000);
            Particle_UncacheModel(HD_ENT(g_HangarXwingEntry)->Inst);
            g_HangarRestEntry = 0;
        }
    }
    hal_IsRenderReady();
    hal_IsRenderReady();
}

RE_HOOK(0x00443B88, Hangar_Draw);


// 00443070: one frame of the hangar; 0xffffff while running, else the result (0xfffffe on back)
u32 __cdecl Hangar_Run(u8 index)
{
    g_HangarDt = Frontend_GetFrameDelta();
    gsys_PollInput();
    Input_PollMenu();
    g_HangarClock = g_HangarDt * 30.0f + g_HangarClock;
    hal_IsRenderReady();
    hal_BeginFrame();
    FontFade_Update(g_HangarLabelFade, g_HangarFadeScale, g_HangarDt);
    Font_SetLayerAlpha(0, 0, (s8)(s32)(g_HangarFadeScale * 255.0f));
    Font_SetLayerAlpha(2, 0, (s8)(s32)(g_HangarLabelAlpha * g_HangarFadeScale * 255.0f));
    if (g_HangarSpeech != NULL && SpeechQueue_Update(g_HangarSpeech, g_HangarDt) == 1) {
        g_HangarSpeech = NULL;
        if (Hangar_ShownEntry() != g_HangarSpeechCraft) {
            f32 delay = g_HangarSpeechCut ? 5.0f : 3.0f;
            g_HangarSpeechTimer = delay;
            g_HangarSpeechCut = 0;
        }
    }
    TexAnim_Tick(g_HangarDt);
#ifdef RE_ENHANCEMENTS
    Hangar_NoteVariant();
#endif
    Hangar_SetLabel(index, (s8)Hangar_CraftOf(g_HangarSelected), g_HangarDt);
    Hangar_Draw(index);
    vr_Scene(&g_HangarView, VR_SCENE_HANGAR);
    g_HangarView.root = NULL;
    g_HangarView.bitmaps = NULL;
    Hangar_UpdateLights();
    Hangar_UpdateVisible(g_HangarDriftA);
    Hangar_UpdateVisible(g_HangarDriftB);
    if (g_HangarObjCount == HANGAR_MAX_OBJ)
        Hangar_UpdateVisible(g_HangarPlanetEntry);
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagC(0);
    hal_SetBorderFlagB(1);
    for (s32 i = 0; i < (s32)g_HangarObjCount; i++) {
        u16 f = hangar_objs[i].flags;
        if (!(f & HANGARF_NOT_DRAWN) && (f & HANGARF_FIRST))
            Hangar_UpdateVisible((u16)i);
    }
    HANGAR_SUN();
    hal_RenderView(&g_HangarView);
    hal_FinishView();
    hal_SetBorderFlagA(0);
    g_HangarView.root = NULL;
    g_HangarView.bitmaps = LayerPool_BuildDrawList(g_HangarPool);
    Hangar_DrawObjects();
    for (s32 i = 0; i < (s32)g_HangarObjCount; i++) {
        u16 f = hangar_objs[i].flags;
        if (!(f & HANGARF_NOT_DRAWN) && (f & HANGARF_STATIC) && !(f & HANGARF_FIRST))
            Hangar_UpdateVisible((u16)i);
    }
    HANGAR_SUN();
    hal_RenderView(&g_HangarView);
    vr_SceneEnd(&g_HangarView);
    hal_TerminateFrameDL();
    hal_EndFrame();
    if ((Input_GetMenuKeys(g_HangarMenuPlayer) & MENUKEY_CANCEL) && !Fade_IsActive()) {
        sndVolume(0, 400, 0xfd);
        sndVolume(0, 400, 0xfe);
        g_HangarResult = 0xfffffe;
        if (g_HangarSpeech != NULL)
            Scroller_RequestStop(g_HangarSpeech);
        Fade_Begin(g_HangarPool, &g_HangarView, 24.0f);
    }
    if (Fade_Update(g_HangarPool, &g_HangarView, g_HangarDt))
        return g_HangarResult;
    return 0xffffff;
}
RE_HOOK(0x00443070, Hangar_Run);

RE_FUNC(0x0048AF00, void, __cdecl, Speech_Init, (u8 packageId, u8 volume));
RE_FUNC(0x0043CEC8, u32, __cdecl, Level_GetCraftMask, (u32 level));
RE_FUNC(0x0056E9C0, u32, __fastcall, hal_SetDefaultRenderMode, (u32 mode));
RE_FUNC(0x004CAB56, void*, __cdecl, L3d_Load, (const char* name));
RE_FUNC(0x0048C380, void, __cdecl, TexAnim_Init, (s32 count));
RE_FUNC(0x00414850, u16, __cdecl, Glow_LoadTexture, (const char* name));
RE_FUNC(0x0046F820, void, __cdecl, Model_InitSystem, (void));
RE_FUNC(0x0046FA6C, void, __cdecl, Model_LoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004706D7, ModelInst*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x0048C617, u16, __cdecl, TexAnim_Load, (const char* materialName, const char* resName));
RE_FUNC(0x0048C451, void, __cdecl, TexAnim_Play, (u16 idx, f32 fps, u16 flags));
RE_FUNC(0x004CBA60, u8*, __cdecl, Actor_FindIn, (void* table, const char* name));
RE_FUNC(0x004CBB36, u8*, __cdecl, Actor_GetPosition, (void* table, void* out, const char* name));
RE_FUNC(0x0043D5B0, void, __cdecl, Spline_EvalOffset, (void* spline, f32* offset, HalVec3* out));
RE_FUNC(0x004155AD, void*, __cdecl, Glow_Create, (void* inst));
RE_FUNC(0x0045D488, void, __cdecl, Audio_PushGroup, (u16 groupId));
RE_FUNC(0x0045D4B4, void, __cdecl, Audio_LoadSong, (u32 threadId, s32 songId));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 groupId, u16 songId, void* data, void* para));
RE_FUNC(0x004339A3, void, __cdecl, Font_LoadEffectMaterials, (s8 skipSolid));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059ED00, size_t, __cdecl, crt_strlen, (const char* s));

#define HI_FILE "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define HI_ENT(i)       (&hangar_objs[i])
#define HI_TABLE_LEVEL  RE_ARRAY(0x005F1A59, u8)       // the same table one byte on (compared with the level)
RE_VAR(0x005F1C10, const char*[20], HI_PLANET_NAME);  // per level: planet entry name ("+e_tatooine"...)

// 004413d5: set up the hangar screen: the per-craft globals, the layer pool, the hangar level
// ("frontend/hangar" actors), the HANGAR_MAX_OBJ entries (hangar_pc, the 8 crafts, props, floor, transports, stars,
// the level's planet), the model packages, per entry model instance / position / spline route, the three
// route and camera tables, the music and engine hum, sound emitters of the crafts, and the fonts.
//   player = player number for the menu keys, level = mission whose craft sits on the pad (0x5f1a59),
//   craftMask = selectable crafts (kept at 0x648600), index = level index (picks planet name, craft masks).
// Quirks (kept): the 1-iteration list-link loop at 0x648168 writes the same zero fields as always; Hangar_Draw
// receives the level index with stack garbage above its low byte.
void __cdecl Hangar_Init(u8 player, s8 level, u32 craftMask, u8 index)
{
    char buf[0x84];
    StaticActor* g;
    StaticActor* spl;
    u32 lastOne;

    if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_CAR)) {
        g_HangarShadowShape[5] = 0xb;
        HANGAR_LIGHT_SIZE[3] = HANGAR_LIGHT_SIZE[3] / 2.0f;
    }
    g_HangarSpeechCut = 0;
    for (u32 i = 0; i < 8; i++)
        (g_HangarSpoken + 1)[i] = 0;
    Speech_Init(0, g_GameInfo.volume[2]);
    g_HangarSpeech = NULL;
    g_HangarMenuPlayer = player;
    g_HangarCraftMask = craftMask;
    g_HangarPlayerEntry = 0;
    g_HangarRestEntry = 0;
    if ((u8)level == LEVEL_CONSTRUCTION_YARDS)
        g_HangarPlayerEntry = 0;
    for (u32 i = 0; i < 8; i++) {
        if (HI_TABLE_LEVEL[i] == (u8)level) {
            g_HangarPlayerEntry = (u8)(i + 1);
            break;
        }
    }
    if (g_HangarPlayerEntry == 0)
        gsys_AssertFail("aim", HI_FILE, 0x1c4);
    for (u32 i = 0; i < 8; i++) {
        if (g_HangarCraftMap[i] == g_HangarPlayerEntry) {
            g_HangarShownIndex = (u8)i;
            g_HangarSelected = (u8)i;
            break;
        }
    }
    g_HangarFalconOpen = (Level_GetCraftMask(index) & CRAFTBIT_FALCON) != 0;
    g_HangarOptionA = (Level_GetCraftMask(index) & CRAFTBIT_TIE) != 0;
#ifdef RE_ENHANCEMENTS
    // Unlocked, it stands there on every level, as the other ships do; the original leaves it out where it cannot be chosen.
    if ((g_ProgressWords[0] & CHEAT_BIT(CHEAT_TIE)) || (g_GameInfo.cheatFlags & (CTRLF_TIE | CTRLF_ALL_CRAFT)))
        g_HangarOptionA = 1;
    s_shipsHere = modship_Here(~0u);
    s_shipsFly = tie_ShipsFor(index);
    s_tieRow = 0;
#endif
#ifdef RE_V10
    g_HangarOptionB = g_NabooKey != 0;
    if (g_HangarOptionB != 0 && g_LevelDefaultCraft[index] != 4)
        g_HangarCraftMask |= 0x100;
    g_HangarOptionB = 0;                        // 1.0 always takes the Naboo starfighter out again
    g_HangarCraftMask &= ~0x100u;
#else
    g_HangarOptionB = 1;
#endif
#ifdef RE_ENHANCEMENTS
    Hangar_PlaceShips();
#endif
    g_RenderFrameCount = 0;
    g_HangarClock = 0.0f;
    *(u32*)&g_HangarLabelAlpha = 0x3f800000;
    g_HangarView.lights = NULL;
    g_HangarView.bitmaps = NULL;
    g_HangarView.backBitmaps = NULL;
    g_HangarView.width = 0x280;
    g_HangarView.height = 0x154;
    g_HangarView.centerX = 0x140;
    g_HangarView.centerY = 0xaa;
    g_HangarView.fovDeg = 45.0f;
    g_HangarView.zNear = 0.1171875f;
    g_HangarView.zFar = 93.75f;
    hal_MtxIdentity(&g_HangarView.matrix);
    hal_SetDefaultRenderMode(1);
    hal_IsRenderReady();
    g_HangarPool = LayerPool_Create(8);
    for (u32 i = 0; i < 1; i++) {
        HalLight* n = &g_HangarLights[i];
        n->prev = i > 0 ? n - 1 : NULL;
        n->next = NULL;               // (i + 1 < 0 is never true)
        n->type = 0;
        memset(&n->worldPos, 0, offsetof(HalLight, pos) - offsetof(HalLight, worldPos));
    }
    g_HangarLights[0].type = HALLIGHT_AMBIENT;
    g_HangarLights[0].color[0] = 3.9f;
    g_HangarLights[0].color[1] = 3.5f;
    g_HangarLights[0].color[2] = 3.1f;
    hangar_level = L3d_Load("frontend/hangar");
    if (hangar_level == NULL)
        gsys_AssertFail("hangar_level != NULL", HI_FILE, 0x211);
    object_count = 0;
    hangar_objs = gsys_malloc(HANGAR_ENTRIES * sizeof(HangarEntry), 0);
    if (hangar_objs == NULL)
        gsys_AssertFail("hangar_objs", HI_FILE, 0x216);
    g_HangarObjCount = HANGAR_MAX_OBJ;
    Hangar_AddEntry(&g_HangarRoomEntry, "+hangar_pc", HANGARF_STATIC | HANGARF_FIRST | HANGARF_ALWAYS);
    Hangar_AddEntry(&g_HangarOtherEntry, "+snowspeeder", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry(&g_HangarXwingEntry, "+xwing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry(&g_HangarOtherEntry, "+awing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry(&g_HangarOtherEntry, "+ywing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry(&g_HangarOtherEntry, "+vwing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry(&g_HangarOtherEntry, "+falcon", 0x20 | HANGARF_CRAFT | HANGARF_GLOW);
    Hangar_AddEntry(&g_HangarOptEntryA, "+tie_inter", 0x20 | HANGARF_CRAFT | HANGARF_WOBBLE);
    Hangar_AddEntry(&g_HangarOptEntryB, "+koelsch", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry(&g_HangarOtherEntry, "-r2d2*1", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_BIG);
    Hangar_AddEntry(&g_HangarOtherEntry, "-r2d2*2", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_BIG);
    Hangar_AddEntry(&g_HangarOtherEntry, "-gt_rprun*1", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry(&g_HangarOtherEntry, "-gt_rprun*2", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry(&g_HangarOtherEntry, "-gt_rprun*3", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry(&g_HangarOtherEntry, "-gt_rprun*4", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry(&g_HangarOtherEntry, "-gt_rprun*5", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry(&g_HangarOtherEntry, "-gt_rprun*6", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry(&g_HangarOtherEntry, "-gt_rprun*7", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry(&g_HangarOtherEntry, "-platform#1", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry(&g_HangarOtherEntry, "-platform#2", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry(&g_HangarOtherEntry, "-platform#3", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry(&g_HangarOtherEntry, "-platform#4", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry(&g_HangarOtherEntry, "-platform#6", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry(&g_HangarOtherEntry, "-redbox#1", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-redbox#2", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-redbox#3", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-redbox#4", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-redbox#5", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-redbox#6", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-container#1", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-container#2", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-container#3", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarOtherEntry, "-container#4", HANGARF_STATIC);
    Hangar_AddEntry(&g_HangarSlideA, "-roof", 0);
    Hangar_AddEntry(&g_HangarOtherEntry, "-floor_fl", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-floor_fr", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-floor_bl", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-floor_br", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-ceiling", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-int_ceiling", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-int_front", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-int_west", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-int_east", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarOtherEntry, "-int_south", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry(&g_HangarDriftA, "-transport*1", 0x20 | HANGARF_NOT_DRAWN);
    Hangar_AddEntry(&g_HangarDriftB, "-transport*2", 0x20 | HANGARF_NOT_DRAWN);
    Hangar_AddEntry(&g_HangarStarsEntry, "-stars", 0x20 | HANGARF_STATIC | HANGARF_FIRST);
#ifdef RE_ENHANCEMENTS
    for (u32 i = 0; i < HANGAR_SHIPS; i++)
        Hangar_AddEntry(&s_shipEntry[i], s_ships[i].label, 0x20 | HANGARF_CRAFT | HANGARF_WOBBLE);
    s_tieRow = 0;
    s_shownVariant = g_TieVariant = TIEV_INTERCEPTOR;
#endif
    Hangar_AddEntry(&g_HangarPlanetEntry, HI_PLANET_NAME[index], 0x20 | HANGARF_STATIC | HANGARF_NOT_DRAWN);
    if (object_count != HANGAR_MAX_OBJ)
        gsys_AssertFail("object_count == HANGAR_MAX_OBJ", HI_FILE, 0x253);
    TexAnim_Init(0x10);
    Glow_LoadTexture("frontend/ref_TM");
    Hangar_LoadShadows();
    Model_InitSystem();
    Model_LoadPackage("frontend/hangar/hangar", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/snowspeeder", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/falcon", NULL, 0, 0);
    Model_LoadPackage((g_ProgressWords[0] & CHEAT_BIT(CHEAT_CAR)) ? "pl_crafts/rmobil" : "pl_crafts/vwing", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/xwing", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/ywing", NULL, 0, 0);
    Model_LoadPackage("imp_stuff/tieinter", NULL, 0, 0);
#ifdef RE_ENHANCEMENTS
    for (u32 i = 0; i < HANGAR_SHIPS; i++)
        if (Hangar_ShipHere(&s_ships[i]))
            Model_LoadPackage((char*)Hangar_ShipPackage(&s_ships[i]), NULL, 0, 0);
#endif
    if (g_HangarOptionB != 0)
#ifdef RE_V10
        Model_LoadPackage("pl_crafts/koelsch", (void*)(uintptr_t)g_NabooKey, 0x8000, 0);
#else
        Model_LoadPackage("koelsch", NULL, 0, 0);
#endif
    Model_LoadPackage("pl_crafts/awing", NULL, 0, 0);
    if (crt_strlen(HI_PLANET_NAME[index]) != 0) {
        crt_sprintf(buf, "frontend/%s/%s", HI_PLANET_NAME[index] + 1, HI_PLANET_NAME[index] + 1);
        Model_LoadPackage(buf, NULL, 0, 0);
    } else {
        g_HangarObjCount--;
    }
    Model_LoadPackage("reb_stuff/r_pilot", NULL, 0, 0);
    g_HangarPilotAnim = TexAnim_Load("rp_run", "reb_stuff/r_pilot_anm");
    TexAnim_Play(g_HangarPilotAnim, 12.0f, 0);
    lastOne = 0;
    for (u32 i = 0; i < g_HangarObjCount; i++) {
        HangarEntry* e = HI_ENT(i);
        const char* name = e->name;
        s8 last = name[crt_strlen(name) - 1];
        if (last >= '2' && last <= '9') {
            e->isCopy = 1;
            e->firstCopy = (u8)lastOne;
        } else if (last == '1') {
            lastOne = i;
        }
        const char* model;
        if (i == g_HangarOptEntryB && g_HangarOptionB == 0)
            model = "xwing";
#ifdef RE_ENHANCEMENTS
        else if (Hangar_Ship(i) && !Hangar_ShipHere(Hangar_Ship(i)))
            model = "tie_inter";        // not drawn
#endif
        else
            model = Hangar_ParseLabel(name);
        e->Inst = Model_CreateInst(model);
        if (e->Inst == NULL)
            gsys_AssertFail("hangar_objs[i].Inst != NULL", HI_FILE, 0x28e);
        e->Inst->lodDist = (void*)&g_HangarLodDist;
        const char* actorName;
        if (i == g_HangarPlanetEntry)
            actorName = "planet";
        else
            actorName = name + 1;
#ifdef RE_ENHANCEMENTS
        const HangarShip* ship = Hangar_Ship(i);
        if (ship) {             // the level has none for it
            g = &s_shipActor[ship - s_ships];
            memset(g, 0, sizeof *g);
            g->hdr.pos.y = ship->y;
            g->scale = ship->scale;
            g->pathTime = ship->way.seconds;
            g->pathLean = 0.2f;
            const HangarEntry* game = Hangar_GameEntry(ship->place) ? HI_ENT(Hangar_GameEntry(ship->place)) : NULL;
            if (game) {         // from where the original's ship stands; that one is an entry before
                g->hdr.pos = game->actor->hdr.pos;
                g->hdr.pos.y += ship->y - game->pos.y;
                g->pathTime = game->routeTime;
                g->pathLean = game->routeLean;
            }
        } else
#endif
        g = (StaticActor*)Actor_FindIn(hangar_level, actorName);
        e->actor = g;
        if (g == NULL)
            gsys_AssertFail("g != NULL", HI_FILE, 0x295);
        e->pos.x = g->hdr.pos.x;
        e->pos.y = g->hdr.pos.y;
        e->pos.z = g->hdr.pos.z;
        e->rot.x = g->hdr.euler.x;
        e->rot.y = g->hdr.euler.y;
        e->rot.z = g->hdr.euler.z;
        e->scale = g->scale;
        e->vel.x = 0.0f;
        e->vel.y = 0.0f;
        e->vel.z = 0.0f;
        if (i == g_HangarPlanetEntry) {   // the planet: placed by the level's table
            s32 px = (g_HangarExitSide[index] != 0 ? 0x24 : 0) - 0x12;
            e->pos.x = (f32)px;
            e->pos.y = 22.0f;
            e->pos.z = 55.0f;
            *(u32*)&e->scale = ((u32*)g_HangarPlanetScale)[index];
        }
        e->slideBack = 0;
        crt_sprintf(buf, "%s_route", name + 1);
#ifdef RE_ENHANCEMENTS
        if (ship) {
            HangarShip* own = &s_ships[ship - s_ships];
            spl = g;
            e->route = Hangar_GameEntry(ship->place) ? HI_ENT(Hangar_GameEntry(ship->place))->route : (HalSpline){6, own->way.keys[0], own->way.times};
            e->sound.flags = 0;
            e->volume = 0x5a;
            e->pitch = 0x100;
        } else
#endif
        spl = (StaticActor*)Actor_GetPosition(hangar_level, &e->route, buf);
        if (spl != NULL) {
            if ((g_ProgressWords[0] & CHEAT_BIT(CHEAT_CAR)) && i == 5)
                spl->hdr.pos.y = spl->hdr.pos.y + 0.9f;
            g->hdr.pos.x = spl->hdr.pos.x;
            g->hdr.pos.y = spl->hdr.pos.y;
            g->hdr.pos.z = spl->hdr.pos.z;
            Camera_SplineLookAt(&e->route, &g->hdr.pos.x, &e->pos.x, &e->rot.x, 0.0f);
        }
        *(u32*)&e->routeTime = spl != NULL ? *(u32*)&spl->pathTime : 0;
        *(u32*)&e->routeLean = spl != NULL ? *(u32*)&spl->pathLean : 0x3f800000;
        e->routePos = 0.0f;
        if (e->flags & HANGARF_FIRST)
            Model_SetDrawFlags(e->Inst, NULL, 0x40000, 0);
        if (e->flags & HANGARF_STATIC) {
            HalMatrix* m = &e->Inst->nodes[0].local;
            hal_MtxSetScale(m, e->scale, e->scale, e->scale);
            hal_MtxRotateX(m, e->rot.x);
            hal_MtxRotateY(m, e->rot.y);
            hal_MtxRotateZ(m, e->rot.z);
            hal_MtxAddTranslation(m, e->pos.x, e->pos.y, e->pos.z);
        }
        if (e->flags & (HANGARF_SHADOW | HANGARF_SHADOW_OVAL))
            Hangar_InitList(&e->shadow, (u16)g_ShadowMaterials[((e->flags & HANGARF_SHADOW_OVAL) != 0 ? SHADOW_BLOB : SHADOW_BOX)], (const u8*)g_HangarShadowColour);
    }
    Model_SetDrawFlags(hangar_objs[g_HangarDriftA].Inst, NULL, 0x60000, 0);
    Model_SetDrawFlags(hangar_objs[g_HangarDriftB].Inst, NULL, 0x60000, 0);
    if (g_HangarObjCount == HANGAR_MAX_OBJ)
        Model_SetDrawFlags(hangar_objs[g_HangarPlanetEntry].Inst, NULL, 0x60000, 0);
    for (u32 i = 0; i < 6; i++) {
        HangarRoute* r = &g_HangarRoutes[i];
        crt_sprintf(buf, "camroute_%ld", i);
        spl = (StaticActor*)Actor_GetPosition(hangar_level, &r->spline, buf);
        if (spl == NULL)
            gsys_AssertFail("s", HI_FILE, 0x2d2);
        r->origin = &spl->hdr.pos;
        Spline_EvalOffset(&r->spline, &r->origin->x, &r->start);
        r->time = spl->pathTime;
        r->lean = spl->pathLean;
    }
    for (u32 i = 0; i < 9; i++) {
        StaticActor* loc;
        if (i < 8) {
            crt_sprintf(buf, "camstart_%ld", i);
            loc = (StaticActor*)Actor_FindIn(hangar_level, buf);
            if (loc == NULL)
                gsys_AssertFail("loc", HI_FILE, 0x2e2);
            *(u32*)((uintptr_t)g_HangarCamStart + i * 0xc) = *(u32*)&loc->hdr.pos.x;
            *(u32*)((uintptr_t)&g_HangarCamStart[1] + i * 0xc) = *(u32*)&loc->hdr.pos.y;
            *(u32*)((uintptr_t)&g_HangarCamStart[2] + i * 0xc) = *(u32*)&loc->hdr.pos.z;
        }
        if (i < 9) {
            crt_sprintf(buf, "camwatch_%ld", i);
            loc = (StaticActor*)Actor_FindIn(hangar_level, buf);
            if (loc == NULL)
                gsys_AssertFail("loc", HI_FILE, 0x2e9);
            *(u32*)((uintptr_t)g_HangarCamWatch + i * 0xc) = *(u32*)&loc->hdr.pos.x;
            *(u32*)((uintptr_t)&g_HangarCamWatch[1] + i * 0xc) = *(u32*)&loc->hdr.pos.y;
            *(u32*)((uintptr_t)&g_HangarCamWatch[2] + i * 0xc) = *(u32*)&loc->hdr.pos.z;
        }
    }
    Audio_PushGroup(3);
    Audio_LoadSong(g_GameThreadId, 3);
    Audio_LoadSong(g_GameThreadId, 4);
    g_HangarSong = sndSeqPlay(3, 3, Audio_GetSongData(3), NULL);
    sndVolume(0x7a, 0xfa, 0xfe);
    sndVolume(0x7a, 0x1964, 0xfd);
    g_HangarHumVoice = sndFXStart(0x15, 0x50, 0x40);
    for (u32 i = 1; i <= 8; i++) {
        HangarEntry* e = HI_ENT(i);
        u16 fx;
        switch (HANGAR_ENTRY_KIND[i]) {
        case 0: fx = 0xe; break;
        case 1: fx = 0x11; break;
        case 2: fx = 0xf; break;
        case 3: fx = 0x12; break;
        case 4: fx = 0x13; break;
        case 5: fx = 0x2e; break;
        case 6: fx = 7; break;
        case 8: fx = 0x6f; break;
        default:
            e->sound.flags = 0;
            e->pitch = 0x100;
            continue;
        }
        sndAddEmitter(&e->sound, &e->pos, &e->vel, 10.0f, 0.7f, 0xf, fx, 0x5a, 0);
        e->volume = 0x5a;
        e->pitch = 0x100;
    }
    g_HangarListenerOn = 0;
    HD_STATE = 0;
    Hangar_Draw(index);
    for (u32 i = 1; i <= 8; i++) {
        HangarEntry* e = HI_ENT(i);
        if (e->flags & HANGARF_GLOW)
            e->glow = Glow_Create(e->Inst);
        Hangar_InitList(&e->shadow, (u16)g_ShadowMaterials[g_HangarShadowShape[i]], (const u8*)g_HangarShadowColour);
        ((u32*)(g_HangarLightY - 1))[i] = 0;
    }
#ifdef RE_ENHANCEMENTS
    for (u32 i = 0; i < HANGAR_SHIPS; i++) {
        Hangar_InitList(&HI_ENT(s_shipEntry[i])->shadow, (u16)g_ShadowMaterials[s_ships[i].shadow], (const u8*)g_HangarShadowColour);
        s_shipLightY[i] = 0.0f;
        if (Hangar_ShipHere(&s_ships[i]) && modship_Get(i)->hasScript) {
            HangarEntry* e = HI_ENT(s_shipEntry[i]);
            e->glow = Glow_Create(e->Inst);
            e->flags |= HANGARF_GLOW;
        }
    }
#endif
    Font_LoadEffectMaterials(0);
    Font_Load(g_HangarPool, 0, 3, 0x80);
    Font_Load(g_HangarPool, 2, 3, 0x80);
    Font_AddLayersToPool(0, 0xa);
    Font_AddLayersToPool(2, 0xa);
    Font_SetLayoutMode(2, 0x280, 0);
    Font_SetLayerColour(0, 0, g_HangarTitleColour);
    Font_SetLayerColour(0, 1, g_LabelColour);
    Font_SetLayerColour(0, 2, g_LabelColour);
    Font_SetText(0, TextRes_GetString(0x38), 0, -0x140, -0xa3);
#ifdef RE_ENHANCEMENTS
    g_HangarLabelFade = FontFade_Create(0, Hangar_Name(g_HangarSelected), 0x10, 1, -0x140, 0x75);
#else
    g_HangarLabelFade = FontFade_Create(0, TextRes_GetString(HANGAR_ENTRY_KIND[g_HangarPlayerEntry] + 0x18), 0x10, 1, -0x140, 0x75);
#endif
    Font_SetLayerColour(2, 0, g_LabelColour);
    Font_SetText(2, TextRes_GetString(0x35), 0, -0x140, -0x82);
    Hangar_CreateLabel(index, HANGAR_ENTRY_KIND[g_HangarPlayerEntry]);
}
RE_HOOK(0x004413D5, Hangar_Init);

RE_VAR_DATA(0x005F1AD8, 0x28, SND_CROSSFADE, g_HangarCrossFade,
{
    .time1 = 5000, .time2 = 1500, .groupId2 = 3, .songId2 = 4, .volume2 = 0x7a,
});

RE_VAR_DATA(0x005F1B64, 0x24, const s16*[9], g_HangarSpeechIds,
{
    NULL, (const s16*)RE_ADDR(0x005F1B48), (const s16*)RE_ADDR(0x005F1B38), (const s16*)RE_ADDR(0x005F1B20),
    (const s16*)RE_ADDR(0x005F1B40), (const s16*)RE_ADDR(0x005F1B28), (const s16*)RE_ADDR(0x005F1B50),
    (const s16*)RE_ADDR(0x005F1B58), (const s16*)RE_ADDR(0x005F1B60),
});

RE_VAR_DATA(0x005F1C10, 0x50, const char*[20], HI_PLANET_NAME,
{
    "+e_tatooine", "+e_barkesh", "+e_chorax", "+e_corellia", "+e_kasan", "+e_jade", "+e_con", "+e_kile", "+e_kessel",
    "+e_kessel", "+e_taloraan", "+e_research", "+e_chandrila", "+e_volcano", "+e_bacta", "+e_calamari", "",
    "+e_dread", "",
});

#ifdef RE_EDITOR
// ---- for the editor's hangar (editor/hangar_info.c) ----
#include "editor/hangar_info.h"

void hangar_EdPlace(u32 place, EdPlace* out)
{
    static const char* const actors[9] = {"", "snowspeeder", "xwing", "awing", "ywing", "vwing", "falcon", "tie_inter", "koelsch"};   // of the entries
    const HangarPlace* p = &s_places[place];
    const u32 game = Hangar_GameEntry(place);
    *out = (EdPlace){.name = modship_EdPlaceName(place), .actor = actors[game], .reach = p->reach, .tab = p->tab, .tabTarget = p->tabTarget,
        .seconds = p->way.seconds, .offRound = p->way.camPos[1] > 0.0f, .free = place >= HANGAR_PLACE_FREE,
        .behindFalcon = place == s_rows[0] || place == s_rows[1] || place == s_rows[2]};
    memcpy(out->keys, p->way.keys, sizeof out->keys);
    memcpy(out->times, p->way.times, sizeof out->times);
    memcpy(out->camPos, p->way.camPos, sizeof out->camPos);
    memcpy(out->camTarget, p->way.camTarget, sizeof out->camTarget);
    out->like = game ? (int)game : p->way.like;
    out->turnRate = g_HangarTurnRate[out->like];
    for (u32 i = 0; game && i < 8; i++)
        if (HANGAR_LIGHT_ENTRY[i] == game) {
            out->shadow[0] = HANGAR_LIGHT_SIZE[i * 3];
            out->shadow[1] = HANGAR_LIGHT_SIZE[i * 3 + 2];
            out->shape = g_HangarShadowShape[game];
        }
    for (u32 sel = 0; game && sel < SEL_TIE; sel++)
        if (g_HangarCraftMap[sel] == game) {
            out->tab = HD_TAB_POS[sel];
            out->tabTarget = HD_TAB_TGT[sel];
        }
}

void hangar_EdFit(const ModShip* const* ships, const u8* usable, u32 n, EdFit* out)
{
    u8 count[HANGAR_PLACES] = {};
    for (u32 i = 0; i < n; i++)
        if (usable[i])
            count[ships[i]->place]++;
    for (u32 i = 0; i < n; i++) {
        HangarShip s = {0};
        Hangar_FitShip(&s, ships[i], usable[i], count);
        out[i] = (EdFit){s.place, s.y, s.scale, {s.lightX, s.lightZ}, s.shadow};
    }
}

void hangar_EdSky(u32 level, const char** planet, f32* scale, int* right)
{
    *planet = level < 19 && HI_PLANET_NAME[level] && HI_PLANET_NAME[level][0] ? HI_PLANET_NAME[level] + 1 : "";
    *scale = g_HangarPlanetScale[level];
    *right = g_HangarExitSide[level] != 0;
}

// For editor/hangar_gpu.c. The materials of the shadows are apart from the level's, which has some of its own.
void hangar_EdLoadShadows(s16 materials[14])
{
    s16 level[14];
    memcpy(level, g_ShadowMaterials, sizeof level);
    Hangar_LoadShadows();
    memcpy(materials, g_ShadowMaterials, sizeof level);
    memcpy(g_ShadowMaterials, level, sizeof level);
}

void hangar_EdMakeShadow(HangarShadow* s, const s16 materials[14], u32 shape)
{
    s16 level[14];
    memcpy(level, g_ShadowMaterials, sizeof level);
    memcpy(g_ShadowMaterials, materials, sizeof level);
    Hangar_InitList(s, (u16)materials[shape], (const u8*)g_HangarShadowColour);
    memcpy(g_ShadowMaterials, level, sizeof level);
}

void hangar_EdShadowAlpha(HangarShadow* s, u8 alpha) { Hangar_SetEntryFlag(&s->prims, alpha); }
u8 hangar_EdShadowColour(void) { return g_HangarShadowColour[3]; }
void hangar_EdSun(void) { HANGAR_SUN(); }           // for the next view
#endif
