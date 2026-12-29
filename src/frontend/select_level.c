// frontend/select_level.c: briefing bridge (level select). Only small helpers are ported so far.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_level.c.
#include "frontend/common.h"
#include "vr/vr.h"
#include "frontend/bridge.h"
#include "frontend/fonts.h"
#include <stdio.h>
#define g_BridgeHlRate     RE_GLOBAL(0x006486E0, f32)
#define g_BridgeUnlockMask RE_GLOBAL(0x006491A4, u32)
#define g_BridgeStateA     RE_GLOBAL(0x006491B4, u8)    // 2/3 normal, 4 leaving
#define g_BridgePopup      RE_GLOBAL(0x006491BC, u8)
#define curr_level        RE_GLOBAL(0x006490BC, u8)    // highlighted level
#define g_BridgeShown      RE_GLOBAL(0x00649050, u8)    // level whose backdrop/craft info is shown (0xff none)
#define g_BridgePlayer     RE_GLOBAL(0x00649068, u8)
#define g_BridgeVoice      RE_GLOBAL(0x005F24E0, u32)   // briefing voice handle, -1 none
#define g_BridgeTextOn     RE_GLOBAL(0x00648850, u8)    // briefing glow text active
#define g_BridgeTitleColour  RE_ARRAY(0x005F24D0, u8)   // rgba
#define g_BridgeTextColour   RE_ARRAY(0x005F24D4, u8)   // rgba
#define k_strBridgeMarkL     RE_ARRAY(0x005F299C, char)   // "XX": pick mark beside the level's name
#define k_strBridgeMarkR     RE_ARRAY(0x005F29A0, char)   // "XX"
#define k_strBridgeArrowL1   RE_ARRAY(0x005F29A4, char)   // "{"
#define k_strBridgeArrowL2   RE_ARRAY(0x005F29A8, char)   // "{"
#define k_strBridgeArrowR1   RE_ARRAY(0x005F29AC, char)   // "}"
#define k_strBridgeArrowR2   RE_ARRAY(0x005F29B0, char)   // "}"
#define g_WeaponLines        RE_ARRAY(0x00648218, char)   // [4][0x30] texts of Hangar_FormatSecondaryWeapon
#define g_WeaponLineSlot     RE_GLOBAL(0x006486C8, u8)   // slot of g_WeaponLines for the next text, 0..3
#define k_strWeaponPlain     RE_ARRAY(0x006486D4, char)   // "", in the place of "ADVANCED "
#define g_BridgeResult       RE_GLOBAL(0x0064884C, s32)   // selected level, 0xfffffe = back
#define g_BridgeUnk648e94    RE_GLOBAL(0x00648E94, u32)   // set to 0 when the bridge opens, never read
#define g_BridgeBriefing     RE_GLOBAL(0x00649054, u8)   // 1 while the briefing of the chosen level is up (state 3)
#define g_BridgeBob          RE_GLOBAL(0x00649058, f32)   // size of the camera's sway, grows to 0.3
#define g_BridgeHumVoice     RE_GLOBAL(0x00649060, u32)   // voice of sound 0x2b, started with the bridge (never read)
#define g_BridgeOpening      RE_GLOBAL(0x00649064, u8)   // 1 until the camera has come in at the start
#define g_BridgeSpeechTimer  RE_GLOBAL(0x00649070, f32)   // seconds until the briefing speech starts by itself; -10.0 = not again
#define g_BridgePictureName  RE_ARRAY(0x00649090, char)   // "levelN": name of the level's picture
#define g_BridgeUnk6490b8    RE_GLOBAL(0x006490B8, u8)   // set to 0 when the popup has closed, never read
#define g_BridgeCamY         RE_GLOBAL(0x006490F8, f32)   // camera height, -6.1 to -3.6 at the start
#define g_BridgeLightY       RE_GLOBAL(0x006490FC, f32)   // y of light 3, 0 to -300.0 at the start
#define g_BridgeSong         RE_GLOBAL(0x00649124, u32)   // sequence of the bridge's song (group 3, song 5)
#define g_BridgeCamZ         RE_GLOBAL(0x0064918C, f32)   // camera distance, -43.0 to -36.5 at the start
#define g_BridgeLeaveAsked   RE_GLOBAL(0x00649190, u8)   // nonzero = leave as with the cancel key; nothing sets it
#define g_BridgeSpeechDone   RE_GLOBAL(0x006491A0, u8)   // the speech of this level has been started or skipped
#define g_BridgePrevSel      RE_GLOBAL(0x006491A8, u8)   // level highlighted before curr_level
#define g_BridgeKeepPicture  RE_GLOBAL(0x006491AC, u8)   // the popup opens again without a new picture; set with g_BridgeChosen
#define g_BridgePulse        RE_GLOBAL(0x006491B0, f32)   // clock of the pulsing icons, seconds * 30, stands still while popup 2 is up
#define g_BridgeCamPitch     RE_GLOBAL(0x006491B8, f32)   // degrees, -8.0 to -1.6 at the start
#define g_BridgeGlowPending  RE_GLOBAL(0x006491C8, u8)   // fade the highlight in once the glow text is gone (Bridge_UpdateGlow)
#define g_BridgeTextPending  RE_GLOBAL(0x006491D4, u8)   // the level changed while its text was up: show the text of the new one
#define g_BridgeChosen       RE_GLOBAL(0x006491D8, u8)   // the level has been confirmed: leave when the popup has closed
#define k_strBridgePlain1    RE_ARRAY(0x00649270, char)   // "", in the place of "ADVANCED "
#define k_strBridgePlain2    RE_ARRAY(0x00649274, char)   // "", in the place of "ADVANCED "

RE_VAR(0x006486D8, LayerPool *, g_BridgePool);
RE_VAR_DEF(0x006486D8, 0x4, LayerPool *, g_BridgePool);
RE_VAR(0x00648854, FontFade *, g_BridgeStatus);
RE_VAR_DEF(0x00648854, 0x4, FontFade *, g_BridgeStatus);
RE_VAR(0x00649128, FontGlow *, g_BridgeGlowText);
RE_VAR_DEF(0x00649128, 0x4, FontGlow *, g_BridgeGlowText);
RE_VAR(0x006491C0, SpeechQueue *, g_BridgeSpeech);
RE_VAR_DEF(0x006491C0, 0x4, SpeechQueue *, g_BridgeSpeech);

RE_VAR(0x006491E8, BridgeModel[FRONT_MAX_OBJ], level_objs); // [4] "+bridge", "-console", "-steps", "-lights"
RE_VAR_DEF(0x006491E8, 0x80, BridgeModel[FRONT_MAX_OBJ], level_objs);
RE_VAR(0x006486E8, HalLight[4], g_BridgeLights);
RE_VAR_DEF(0x006486E8, 0x160, HalLight[4], g_BridgeLights);
RE_VAR(0x00649130, HalView, g_BridgeView);
RE_VAR_DEF(0x00649130, 0x5c, HalView, g_BridgeView);

RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, u8, __cdecl, sndIsIdle, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool));
RE_FUNC(0x00428A72, void, __cdecl, Frontend_NoOp2, (void));
RE_FUNC(0x0043EA9E, u8, __cdecl, SpeechQueue_Update, (SpeechQueue* q, f32 dt));

// 0044a4c7: advance the briefing speech; forget the queue once it finished
void __cdecl Bridge_UpdateSpeech(f32 dt)
{
    if (g_BridgeSpeech && SpeechQueue_Update(g_BridgeSpeech, dt) == 1)
        g_BridgeSpeech = NULL;
}
RE_HOOK(0x0044A4C7, Bridge_UpdateSpeech);

// 0044828a: silence, wait for the sound hardware to drain, end the scene
void __cdecl Bridge_Shutdown(void)
{
    sndSilence();
    while (!sndIsIdle())
        ;
    hal_BackendEndScene();
    Fade_End(g_BridgePool);
    Frontend_NoOp2();
    Speech_Shutdown();
}
RE_HOOK(0x0044828A, Bridge_Shutdown);

RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (u8 vol, u16 timeMs, u32 seqId, u8 endAction));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x0043EC20, void, __cdecl, Scroller_RequestStop, (SpeechQueue* q));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x00473139, void, __cdecl, Particle_UncacheModel, (void* model));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const HalView* view, f32 speed));

#define g_BridgeGlowDir    RE_GLOBAL(0x006491E0, s8)    // -1 fading out, 1 fading in, 0 idle

// 00449399: leave the bridge: fade the music and effects out over 400 ms, stop the speech,
// hide both craft models and start the screen fade
void __cdecl Bridge_FadeMusic(void)
{
    sndSeqVolume(0, 400, g_BridgeSong, 1);
    sndVolume(0, 400, 0xfe);
    if (g_BridgeSpeech)
        Scroller_RequestStop(g_BridgeSpeech);
    Model_SetDrawFlags(level_objs[2].Inst, NULL, 0x10000000, 0);
    Model_SetDrawFlags(level_objs[3].Inst, NULL, 0x10000000, 0);
    Particle_UncacheModel(level_objs[2].Inst);
    Particle_UncacheModel(level_objs[3].Inst);
    hal_IsRenderReady();
    Fade_Begin(g_BridgePool, &g_BridgeView, 24.0f);
}
RE_HOOK(0x00449399, Bridge_FadeMusic);

// 0044944a: ramp the highlight glow value up/down by a fixed step. Once the text glow is idle a
// pending (0x6491c8) fade-in is started; fading out stops at 0.3 (then idle), fading in at 1.0.
void __cdecl Bridge_UpdateGlow(void)
{
    if (g_BridgeGlowPending != 0 && FontGlow_IsIdle(g_BridgeGlowText) != 0) {
        g_BridgeGlowDir = 1;
        g_BridgeGlowPending = 0;
    }
    if (g_BridgeGlowDir == -1) {
        if (g_BridgeGlowValue <= 0.3f) {
            g_BridgeGlowValue = 0.3f;
            g_BridgeGlowDir = 0;
        } else {
            g_BridgeGlowValue = g_BridgeGlowValue - g_BridgeDt;
            if (g_BridgeGlowValue <= 0.0f)
                g_BridgeGlowValue = 0.0f;
        }
    } else if (g_BridgeGlowDir == 1) {
        if (g_BridgeGlowValue >= 1.0f) {
            g_BridgeGlowValue = 1.0f;
            g_BridgeGlowDir = 0;
            g_BridgeTextOn = 0;
        } else {
            g_BridgeGlowValue = g_BridgeGlowValue + g_BridgeDt;
            if (g_BridgeGlowValue >= 1.0f)
                g_BridgeGlowValue = 1.0f;
        }
    }
}
RE_HOOK(0x0044944A, Bridge_UpdateGlow);

void __cdecl LayerPool_SetPriority(LayerPool* pool, FontLayer* layer, u8 priority);   // layer_util.c

// 0044a855: font 0 layers of the bridge: 6 and 9 hold "XX" (the two level-name pick marks, priority
// 0x19), 4/7 and 5/8 the "{" and "}" arrows; all start invisible in the menu colour
void __cdecl Bridge_InitFonts(void)
{
    Font_SetText(0, k_strBridgeMarkL, 6, -0x140, 0x72);
    Font_SetText(0, k_strBridgeMarkR, 9, -0x140, 0x72);
    Font_CentreLayer(0, 6, 1.0f);
    Font_CentreLayer(0, 9, 1.0f);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 6), 0x19);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 9), 0x19);
    Font_SetText(0, k_strBridgeArrowL1, 4, -0x140, 0x76);
    Font_SetText(0, k_strBridgeArrowL2, 7, -0x140, 0x76);
    Font_SetText(0, k_strBridgeArrowR1, 5, -0x140, 0x76);
    Font_SetText(0, k_strBridgeArrowR2, 8, -0x140, 0x76);
    for (u8 i = 4; i < 10; i++) {
        Font_SetLayerAlpha(0, i, 0);
        Font_SetLayerColour(0, i, g_BridgeTextColour);
        Font_CentreLayer(0, i, 1.0f);
    }
}
RE_HOOK(0x0044A855, Bridge_InitFonts);

RE_FUNC(0x0048CD2A, char*, __cdecl, TextRes_GetString, (s32 index));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x0058F878, u32, __fastcall, sndFXKeyOff, (u32 vid));
u32 __cdecl Input_GetMenuKeys(u32 player);
u8 __cdecl Fade_IsActive(void);

// 0044923e: leave check of the bridge: when a state-2/3 screen (no popup 0x6491bc, glow idle) gets
// the 0x4000 key, or a leave request (0x649190) is pending, and the status text fade is done: stop
// the glow/engine hum, then either show the "leave?" text (0x39) once (0x649054 == 1) or, with the
// screen fade idle, start the exit (Bridge_FadeMusic, state 4).
void __cdecl Bridge_CheckExit(void)
{
    u8 go = 0;
    u8 state = g_BridgeStateA;
    if ((state == 2 || state == 3) && g_BridgePopup == 0 && g_BridgeGlowDir == 0 &&
        (Input_GetMenuKeys(g_BridgePlayer) & MENUKEY_CANCEL) && g_BridgeLeaveAsked == 0)
        go = 1;
    if (go || g_BridgeLeaveAsked != 0) {
        if (FontFade_IsBusy(g_BridgeStatus) == 0) {
            if (g_BridgeTextOn) {
                FontGlow_StartErase(g_BridgeGlowText);
                if (g_BridgeVoice != 0xffffffff) {
                    sndFXKeyOff(g_BridgeVoice);
                    g_BridgeVoice = 0xffffffff;
                }
                g_BridgeTextOn = 0;
                g_BridgeGlowPending = 1;
            }
            if (g_BridgeBriefing == 1) {
                FontFade_SetText(g_BridgeStatus, TextRes_GetString(0x39));
                sndFXStart(0x19, 0x5f, 0x40);
                g_BridgeStateA = 2;
                g_BridgeHlRate = 1.0f;
                g_BridgeBriefing = 0;
            } else if (!Fade_IsActive()) {
                Bridge_FadeMusic();
                g_BridgeStateA = 4;
                g_BridgePopup = 0;
                g_BridgeResult = 0xfffffe;
            }
        }
    }
}
RE_HOOK(0x0044923E, Bridge_CheckExit);

u32 __cdecl Level_GetCraftMask(u32 level);
#ifdef RE_V10
#define BR_CRAFT_MASK(m) (m)                  // the masks of 1.0 have no Naboo bit
#elif defined(RE_ENHANCEMENTS)
#define BR_CRAFT_MASK(m) (m)                  // the Naboo starfighter too, with its own icon (naboo_blueprint.h)
#else
#define BR_CRAFT_MASK(m) ((m) & ~0x100u)      // the bridge never shows the Naboo starfighter
#endif
u32 __cdecl Level_GetCraftMaskBasic(s32 level);

// 0044a4fc: briefing hint text of font 2 layer 1: strings 0x48 (+ 0x4b when the 0x400 progress bit
// is set), "0x4d\n0x4a", then (0x4b when bit 0x20000 is set) + 0x4c. The Y position is -3 when exactly
// one craft (excluding bit 8) is available for `level`, else -0x30 (the original's `and al,0xd3` masks only
// the low byte: -1 -> -0x2d, - 3 = -0x30).
void __cdecl Bridge_SetBriefingText(u8 level)
{
    char text[0x100];
    u32 mask = BR_CRAFT_MASK(Level_GetCraftMaskBasic(level));
    s32 count = 0;
    for (u8 i = 0; i < 9; i++)
        if (mask & (1u << i))
            count++;
    u32 flags = g_GameInfo.cheatFlags;
    const char* a = (flags & 0x400) ? TextRes_GetString(0x4b) : (const char*)k_strBridgePlain1;
    sprintf(text, "%s%s", TextRes_GetString(0x48), a);
    const char* s4a = TextRes_GetString(0x4a);
    const char* s4d = TextRes_GetString(0x4d);
    sprintf(text + strlen(text), "%s\n%s", s4d, s4a);
    const char* b = (flags & 0x20000) ? TextRes_GetString(0x4b) : (const char*)k_strBridgePlain2;
    sprintf(text + strlen(text), "%s%s", b, TextRes_GetString(0x4c));
    s16 y = (count == 1) ? -3 : -0x30;
    Font_SetText(2, text, 1, -0x140, y);
    Font_SetLayerColour(2, 1, g_BridgeTextColour);
}
RE_HOOK(0x0044A4FC, Bridge_SetBriefingText);

SpeechQueue* __cdecl SpeechQueue_Create(s16* ids, f32 gap, u8 volume);   // queue.c

// Start the level briefing speech (sample 0x279 + level at 0x6490bc), volume 0x6e
static void Bridge_StartSpeech(void)
{
    s16 ids[2];
    ids[0] = (s16)(curr_level + 0x279);
    ids[1] = -1;
    g_BridgeSpeech = SpeechQueue_Create(ids, 0.7f, 0x6e);
    g_BridgeSpeechDone = 1;
    g_BridgeSpeechTimer = -10.0f;
}

// 0044a6bc: advance the briefing text glow by dt and react to its events (1 start: begin the speech
// unless running, typing sound; 2 step done: release it; 3 end: stop speech, release it, click;
// 4: click). While no popup is open (0x6491bc), a timer (0x649070) counts down and restarts the
// speech when it passes 0 (not in state 4, no speech running)
void __cdecl Bridge_UpdateBriefing(f32 dt)
{
    switch (FontGlow_Update(g_BridgeGlowText, dt)) {
    case 1:
        if (g_BridgeSpeech == NULL)
            Bridge_StartSpeech();
        g_BridgeVoice = sndFXStart(0x43, 0x32, 0x40);
        break;
    case 2:
        sndFXKeyOff(g_BridgeVoice);
        g_BridgeVoice = 0xffffffff;
        break;
    case 3:
        if (g_BridgeSpeech)
            Scroller_RequestStop(g_BridgeSpeech);
        sndFXKeyOff(g_BridgeVoice);
        sndFXStart(0x42, 0x55, 0x40);
        break;
    case 4:
        sndFXStart(0x42, 0x55, 0x40);
        break;
    default:
        break;
    }
    if (g_BridgePopup == 0) {
        f32* timer = &g_BridgeSpeechTimer;
        *timer = *timer - dt;
        if (*timer > -5.0f && *timer < 0.0f && g_BridgeSpeechDone == 0 && g_BridgeSpeech == NULL &&
            g_BridgeStateA != 4)
            Bridge_StartSpeech();
    }
}
RE_HOOK(0x0044A6BC, Bridge_UpdateBriefing);

u32 __cdecl Craft_GetSecondaryWeapon(s8 level, s8 craft, u32 player);   // main_frontend.c

// 004472c4: the line of the hangar that names the craft's secondary weapon, in one of four 0x30 byte slots
// (0x648218, round robin via 0x6486c8): "SECONDARY WEAPON: " (text 0x49), "ADVANCED " (0x4b) if the pilot has found the
// better version, and the weapon's name, or "NONE" (0x57). weaponText is by weapon type (Craft_GetSecondaryWeapon).
char* __cdecl Hangar_FormatSecondaryWeapon(u8 level, u8 craft)
{
    static const u16 weaponText[10] = {0, 0x4e, 0x50, 0x51, 0x52, 0x53, 0x4f, 0x54, 0x55, 0x56};
    u8 advanced = 0;
    u8 slot = g_WeaponLineSlot;
    u8 type = (u8)Craft_GetSecondaryWeapon((s8)level, (s8)craft, g_HangarMenuPlayer);
    char* buf = g_WeaponLines + slot * 0x30;
    u32 flags = g_GameInfo.cheatFlags;
    if (type != 0xff) {
        if ((type == 2 || type == 3) && (flags & 0x800))
            advanced = 1;
        if (type == 4 && (flags & 0x10000))
            advanced = 1;
        if (type == 5 && (flags & 0x2000))
            advanced = 1;
        u8 text = (u8)weaponText[type];
        const char* marker = advanced ? TextRes_GetString(0x4b) : (const char*)k_strWeaponPlain;
        sprintf(buf, "%s%s%s", TextRes_GetString(0x49), marker, TextRes_GetString(text));
    } else {
        sprintf(buf, "%s%s", TextRes_GetString(0x49), TextRes_GetString(0x57));
    }
    g_WeaponLineSlot = (u8)((g_WeaponLineSlot + 1) & 3);
    return g_WeaponLines + slot * 0x30;
}
RE_HOOK(0x004472C4, Hangar_FormatSecondaryWeapon);

#define BR_ASSERT(cond, text, line) FE_ASSERT(cond, text, "select_level.c", line)
RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));

#define ShipImages    RE_ARRAY(0x00649078, u16)         // [9] material per craft icon (HAL_MATERR if missing)
RE_VAR(0x00648EA0, FontLayer[9], g_ShipLayers);            // one single-glyph layer per icon
RE_VAR(0x006486E4, FontLayer *, g_BridgeCardB);
RE_VAR_DEF(0x006486E4, 0x4, FontLayer *, g_BridgeCardB);
RE_VAR_DEF(0x00648EA0, 0x1B0, FontLayer[9], g_ShipLayers);
RE_VAR(0x006490C8, FontLayer, g_BridgeCardCopy);           // the title card's second layer (g_BridgeCardB)
RE_VAR(0x00648E98, FontLayer *, g_BridgeCardA);
RE_VAR_DEF(0x00648E98, 0x4, FontLayer *, g_BridgeCardA);
RE_VAR(0x0064905C, Backdrop *, g_BridgeLevelBackdrop);
RE_VAR_DEF(0x0064905C, 0x4, Backdrop *, g_BridgeLevelBackdrop);
RE_VAR(0x006490C0, void *, bridge_level);
RE_VAR_DEF(0x006490C0, 0x4, void *, bridge_level);
RE_VAR(0x0064919C, FontFade *, g_BridgeTitleFade);
RE_VAR_DEF(0x0064919C, 0x4, FontFade *, g_BridgeTitleFade);
RE_VAR_DEF(0x006490C8, 0x30, FontLayer, g_BridgeCardCopy);
#define g_ShipSlotPos   RE_ARRAY(0x005F2538, s16)         // [8 icons-1][8 slots][x,y] icon layout per count

#if defined(RE_ENHANCEMENTS) && !defined(RE_V10)
#include "frontend/naboo_blueprint.h"

// Puts the Naboo starfighter's picture into the second copy of the X-wing's (same size, 4 bits per pixel).
static void Bridge_DrawNabooIcon(HalTexInfo* tex)
{
    if (tex->width != NABOO_BLUEPRINT_W || tex->height != NABOO_BLUEPRINT_H)
        return;
    u8* out = tex->mip[0];
    for (u32 y = 0; y < NABOO_BLUEPRINT_H; y++) {
        for (u32 x = 0; x < NABOO_BLUEPRINT_W; x++) {
            char c = k_nabooBlueprint[y][x < NABOO_BLUEPRINT_W / 2 ? x : NABOO_BLUEPRINT_W - 1 - x];
            u8 v = (u8)(c == '.' ? 0 : c <= '9' ? c - '0' : c - 'a' + 10);
            if (x & 1)
                *out++ |= v;
            else
                *out = (u8)(v << 4);
        }
    }
    memcpy(tex->name, "naboo", 6);   // was "xwing"
}
#endif

#ifdef RE_ENHANCEMENTS
#include "frontend/tie_blueprints.h"
#include "craft/tie_variants.h"

// More icons, after the original's nine: the TIE Fighter, the TIE Bomber, the cloud car (craft/tie_variants.h), Slave I and the mods' ships.
enum { BR_ICON_FIGHTER = 9, BR_ICON_BOMBER = 10, BR_ICON_CLOUD_CAR = 11,
#ifdef RE_SLAVE1
       BR_ICON_SLAVE1 = 12,
#endif
       BR_ICON_MODS, BR_ICONS_MAX = BR_ICON_MODS + MOD_SHIPS_MAX };
#define BR_ICONS (BR_ICON_MODS + modship_Count())
static const u8 s_iconsBefore[] = {0, 1, BR_ICON_BOMBER, 2, 3, 4, 5, 6, BR_ICON_FIGHTER};      // in the order they are shown in; then the mods'
static const u8 s_iconsAfter[] = {BR_ICON_CLOUD_CAR, 7, 8,
#ifdef RE_SLAVE1
                                  BR_ICON_SLAVE1,
#endif
};
static const f32 s_tieIconScale[BR_ICON_MODS - 9][2] = {{0.9f, 0.75f}, {1.0f, 0.8f}, {0.95f, 0.8f},
#ifdef RE_SLAVE1
                                                        {1.0f, 0.87f},
#endif
};
static FontLayer s_tieLayers[BR_ICONS_MAX - 9];
static u16 s_tieImages[BR_ICONS_MAX - 9];
static s16 s_tieIconPos[BR_ICONS_MAX - 9][2];
static f32 s_iconFit = 1.0f;            // smaller when there are more than the original has places for

static u32 Bridge_IconAt(u32 n)
{
    if (n < sizeof s_iconsBefore)
        return s_iconsBefore[n];
    n -= sizeof s_iconsBefore;
    return n < modship_Count() ? BR_ICON_MODS + n : s_iconsAfter[n - modship_Count()];
}

static f32 Bridge_IconScale(u32 i, u32 axis)
{
    return i >= BR_ICON_MODS ? modship_Get(i - BR_ICON_MODS)->levelSize[axis] : s_tieIconScale[i - 9][axis];
}

static u32 Bridge_IconMask(u32 crafts, u32 level)
{
    u32 m = BR_CRAFT_MASK(crafts);
    const u32 ships = tie_ShipsFor(level);
    if (ships & 1u << TIEV_FIGHTER) m |= 1u << BR_ICON_FIGHTER;
    if (ships & 1u << TIEV_BOMBER) m |= 1u << BR_ICON_BOMBER;
    if (ships & 1u << TIEV_CLOUD_CAR) m |= 1u << BR_ICON_CLOUD_CAR;
#ifdef RE_SLAVE1
    if (ships & 1u << SHIP_ID_SLAVE1) m |= 1u << BR_ICON_SLAVE1;
#endif
    for (u32 i = 0; i < modship_Count(); i++)
        if (ships & 1u << (TIEV_MOD_FIRST + i)) m |= 1u << (BR_ICON_MODS + i);
    return m;
}

// Puts one of them into a copy of the X-wing's picture (same size, 4 bits per pixel).
static void Bridge_DrawTieIcon(HalTexInfo* tex, u32 icon)
{
    static const char names[4][6] = {"tie_f", "tie_b", "cloud", "slave"};
    const bool mod = icon >= BR_ICON_MODS;
    const u32 n = mod ? icon - BR_ICON_MODS : icon - 9;
    const char modName[6] = {'m', 'o', 'd', (char)('0' + n / 10), (char)('0' + n % 10), 0};
    if (tex->width != TIE_BLUEPRINT_W || tex->height != TIE_BLUEPRINT_H)
        return;
    u8* out = tex->mip[0];
    for (u32 y = 0; y < TIE_BLUEPRINT_H; y++) {
        for (u32 x = 0; x < TIE_BLUEPRINT_W; x++) {
            char c = tie_BlueprintRow((mod ? TIEV_MOD_FIRST : TIEV_FIGHTER) + n, y)[x];
            u8 v = (u8)(c == '.' ? 0 : c <= '9' ? c - '0' : c - 'a' + 10);
            if (x & 1)
                *out++ |= v;
            else
                *out = (u8)(v << 4);
        }
    }
    memcpy(tex->name, mod ? modName : names[n], 6);  // was "xwing"
}

// Place `slot` of `count` in two rows, for more icons than g_ShipSlotPos has.
static void Bridge_IconPlace(FontLayer* l, s32 slot, s32 count)
{
    const s32 top = count / 2, row = slot >= top, n = row ? count - top : top;
    const f32 step = 432.0f / (f32)(count - top);
    l->x = -40.0f + ((f32)(slot - (row ? top : 0)) - (f32)(n - 1) * 0.5f) * step;
    l->y = row ? -17.0f : -133.0f;
}

#define BR_ICON_AT(n)       Bridge_IconAt(n)
#define BR_ICON_LAYER(i)    ((i) < 9 ? &g_ShipLayers[i] : &s_tieLayers[(i) - 9])
#define BR_ICON_IMAGE(i)    ((i) < 9 ? &ShipImages[i] : &s_tieImages[(i) - 9])
#define BR_ICON_POS(i)      ((i) < 9 ? &g_ShipIconPos[(i) * 2] : s_tieIconPos[(i) - 9])
#define BR_ICON_SCALE_X(i)  ((i) < 9 ? g_ShipScaleX[i] : Bridge_IconScale(i, 0))
#define BR_ICON_SCALE_Y(i)  ((i) < 9 ? g_ShipScaleY[i] : Bridge_IconScale(i, 1))
#else
enum { BR_ICONS = 9 };
#define Bridge_IconMask(m, level)  BR_CRAFT_MASK(m)
#define BR_ICON_AT(n)       (n)
#define BR_ICON_LAYER(i)    (&g_ShipLayers[i])
#define BR_ICON_IMAGE(i)    (&ShipImages[i])
#define BR_ICON_POS(i)      (&g_ShipIconPos[(i) * 2])
#define BR_ICON_SCALE_X(i)  g_ShipScaleX[i]
#define BR_ICON_SCALE_Y(i)  g_ShipScaleY[i]
#endif

// 0044a0e4: load the nine craft icon bitmaps "blueprints/<name>" (xwing ... t16, xwing), make a
// material of each and a one-glyph layer (scale from the 005f24e8/005f2510 tables, alpha 0xff)
// in the bridge pool. The icon record is relocated in place and freed again after the material
// was made.
void __cdecl Bridge_LoadCraftIcons(LayerPool* pool)
{
    static const char* const names[9] = {"xwing", "ywing", "awing", "vwing", "speeder",
                                          "falcon", "interceptor", "t16", "xwing"};
    for (u32 i = 0; i < BR_ICONS; i++) {
        char path[32];
        sprintf(path, "blueprints/%s", names[i < 9 ? i : 0]);
        void* tmp = Data_Load(path);
        BR_ASSERT(tmp != NULL, "tmp", 0x478);
        HalTexFile* file = (HalTexFile*)((u8*)tmp + sizeof(u32));
        HalTexInfo info;
        HalTexInfo* tex = BITMAP_OPEN(file, &info);
#if defined(RE_ENHANCEMENTS) && !defined(RE_V10)
        if (i == 8)
            Bridge_DrawNabooIcon(tex);
#endif
#ifdef RE_ENHANCEMENTS
        if (i >= 9)
            Bridge_DrawTieIcon(tex, i);
#endif
#ifdef RE_FIXES
        HalMaterial mat = {};   // RE_FIXES: zeroed; the original leaves all but the flags and name uninitialised
#else
        HalMaterial mat;        // the callee (reset 1) overwrites flags, scales and unk_0c/unk_10, the rest is only copied
#endif
        mat.flags = HALMATF_TEXTURED;
        mat.scaleU = 1.0f;
        mat.scaleV = 1.0f;
        crt_strcpy(mat.name, tex->name);
        tex->flags = HALTEX_I4 | HALTEXF_INTENSITY_A;
        u16* image = BR_ICON_IMAGE(i);
        *image = (u16)hal_MaterialCreateAuto(&mat, tex, 1);
        BR_ASSERT(*image != HAL_MATERR, "ShipImages[i] != HAL_MATERR", 0x483);
        FontLayer* l = BR_ICON_LAYER(i);
        memset(l, 0, sizeof(*l));
        l->tiles = image;
        l->rows = 1;
        l->cols = 1;
        l->scaleX = BR_ICON_SCALE_X(i);
        l->scaleY = BR_ICON_SCALE_Y(i);
        l->flags = HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
        l->rgba[0] = 0;
        l->rgba[1] = 0;
        l->rgba[2] = 0;
        l->rgba[3] = 0xff;
        LayerPool_Add(pool, l, 10);
        gsys_free(tmp);
    }
}
RE_HOOK(0x0044A0E4, Bridge_LoadCraftIcons);

#define g_CraftIconTint   RE_ARRAY(0x005F24D8, u32)   // [0] tint of an available craft, [1] of a locked one

// 0044a2f2: lay out the craft icons of a level. Icon i is shown when craft i is selectable
// (mask2: Level_GetCraftMaskBasic) and takes the next slot of the row for that many icons; it is
// tinted by whether the full mask (Level_GetCraftMask) also has it.
void __cdecl Bridge_ShowCraftInfo(LayerPool* pool, u8 level)
{
    u32 mask1 = Bridge_IconMask(Level_GetCraftMask(level), level);
    u32 mask2 = Bridge_IconMask(Level_GetCraftMaskBasic(level), level);
    s32 count = 0;
    for (u32 i = 0; i < BR_ICONS; i++)
        if (mask2 & (1u << i))
            count++;
#ifdef RE_ENHANCEMENTS
    s_iconFit = count <= 8 ? 1.0f : count <= 10 ? 0.95f : count <= 12 ? 0.85f : count <= 14 ? 0.78f : 0.78f * 14.0f / (f32)count;
#endif
    s32 slot = 0;
    for (u32 n = 0; n < BR_ICONS; n++) {
        const u32 i = BR_ICON_AT(n);
        FontLayer* l = BR_ICON_LAYER(i);
        s16* pos = BR_ICON_POS(i);
#ifdef RE_ENHANCEMENTS
        if ((mask2 & (1u << i)) && count > 8) {
            Bridge_IconPlace(l, slot++, count);
            pos[0] = (s16)(s32)l->x;
            pos[1] = (s16)(s32)l->y;
        } else
#endif
        if (mask2 & (1u << i)) {
            const s16* p = &g_ShipSlotPos[(count - 1) * 16 + slot * 2];
            l->x = (f32)(((double)p[0] / 1.5f - 32.0f) * 640.0f / 512.0f);   // x87: one rounding at the store
            pos[0] = (s16)(s32)l->x;
            l->y = (f32)(((double)p[1] / 1.1f - 75.0f) * 340.0f / 340.0f);
            pos[1] = (s16)(s32)l->y;
            slot++;
        }
        *(u32*)l->rgba = (mask1 & (1u << i)) ? g_CraftIconTint[0] : g_CraftIconTint[1];
        LayerPool_SetVisible(pool, l, (mask2 & (1u << i)) != 0);
    }
}
RE_HOOK(0x0044A2F2, Bridge_ShowCraftInfo);

RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
void __cdecl Bridge_Update(void);
void __cdecl Bridge_UpdateModels(f32 dt);
void __cdecl Bridge_UpdateCamera(void);
void __cdecl Bridge_SetHighlight(u8 index, u8 slot, f32 alpha);
f32 __cdecl Frontend_GetFrameDelta(void);
FontLayer* __cdecl LayerPool_BuildDrawList(LayerPool* pool);
void __cdecl Input_PollMenu(void);
void __cdecl Bridge_UpdateGlow(void);
void __cdecl Bridge_UpdateBriefing(f32 dt);
void __cdecl Bridge_CheckExit(void);
u8 __cdecl Fade_Update(LayerPool* pool, const HalView* view, f32 dt);

#define g_BridgeClock      RE_GLOBAL(0x006491CC, f32)   // seconds * 30
#define g_BridgeHlAlpha    RE_GLOBAL(0x00649194, f32)   // 0..1 highlight blend
#define g_BridgeFadeScale  RE_GLOBAL(0x00649268, f32)

// Push a node on the front of the view's node list (an inlined macro)
static void Bridge_QueueNode(HalNode* node)
{
    node->next = g_BridgeView.root;
    if (g_BridgeView.root != NULL)
        node->next->prev = node;
    node->prev = NULL;
    g_BridgeView.root = node;
}

// 00447f9f: one frame of the level-select bridge; 0xffffff while running, 0xfffffe on back, else the
// selected level
s32 __cdecl Bridge_Run(void)
{
    g_BridgeDt = Frontend_GetFrameDelta();
    gsys_PollInput();
    Input_PollMenu();
    g_BridgeClock = g_BridgeDt * 30.0f + g_BridgeClock;
    hal_IsRenderReady();
    Bridge_UpdateBriefing(g_BridgeDt);
    Bridge_Update();
    Bridge_UpdateGlow();
    Bridge_UpdateSpeech(g_BridgeDt);
    FontFade_Update(g_BridgeTitleFade, g_BridgeFadeScale, g_BridgeDt);
    FontFade_Update(g_BridgeStatus, g_BridgeFadeScale, g_BridgeDt);
    g_BridgeHlAlpha = g_BridgeHlRate * g_BridgeDt + g_BridgeHlAlpha;
    if (g_BridgeHlAlpha > 1.0f)
        g_BridgeHlAlpha = 1.0f;
    if (g_BridgeHlAlpha < 0.0f)
        g_BridgeHlAlpha = 0.0f;
    Bridge_SetHighlight(curr_level, g_BridgePrevSel, g_BridgeHlAlpha);
    Font_SetLayerAlpha(2, 0, (s8)(s32)(g_BridgeFadeScale * 255.0f));
    Bridge_UpdateModels(g_BridgeDt);
    g_BridgeView.root = NULL;
    vr_Scene(&g_BridgeView, VR_SCENE_BRIDGE);
    Bridge_UpdateCamera();
    Bridge_QueueNode((HalNode*)level_objs[3].Inst->nodes);
    Bridge_QueueNode((HalNode*)level_objs[1].Inst->nodes);
    Bridge_QueueNode((HalNode*)level_objs[2].Inst->nodes);
    Bridge_QueueNode((HalNode*)level_objs[0].Inst->nodes);
    hal_BeginFrame();
    g_BridgeView.bitmaps = LayerPool_BuildDrawList(g_BridgePool);
    hal_RenderView(&g_BridgeView);
    vr_SceneEnd(&g_BridgeView);
    hal_TerminateFrameDL();
    hal_EndFrame();
    Bridge_CheckExit();
    if (!Fade_Update(g_BridgePool, &g_BridgeView, g_BridgeDt))
        return 0xffffff;
    if (g_BridgeResult == 0xfffffe)
        return 0xfffffe;
    return g_BridgeResult;
}
RE_HOOK(0x00447F9F, Bridge_Run);

RE_FUNC(0x00568550, void, __thiscall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005685F0, void, __thiscall, hal_MtxPreScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x005690D0, void, __fastcall, hal_MtxMulQuat, (HalMatrix* m, const f32* q));   // fastcall: q in edx
RE_FUNC(0x00568870, void, __thiscall, hal_MtxRotateZ, (HalMatrix* m, f32 deg));

// 00447483: build the matrices of two bridge models from their rest positions `ta`/`tb`: optional
// -pivot translation, pre-scale, rotation, then the roll about Z (negated for the second one) and the
// position (the offset counts from the pivot)
void __cdecl Bridge_ApplyTransform(HalNode* a, HalNode* b, ModelNodeInfo* ta, ModelNodeInfo* tb, f32 roll)
{
    if (a == NULL || b == NULL)
        return;
    for (u16 i = 0; i < 2; i++) {
        HalMatrix* m = &(i == 0 ? a : b)->local;
        ModelNodeInfo* t = i == 0 ? ta : tb;
        u32 flags;
        hal_MtxIdentity(m);
        flags = t->flags;
        if (flags & NODE_PIVOT)
            hal_MtxAddTranslation(m, -t->pivot.x, -t->pivot.y, -t->pivot.z);
        if (t->flags & NODE_SCALE)
            hal_MtxPreScale(m, t->scale.x, t->scale.y, t->scale.z);
        if (t->flags & NODE_ROT)
            hal_MtxMulQuat(m, (const f32*)&t->rot);
        hal_MtxRotateZ(m, i == 0 ? roll : -roll);
        if ((t->flags & NODE_OFFSET) && (t->flags & NODE_PIVOT)) {
            hal_MtxAddTranslation(m, t->offset.x + t->pivot.x, t->offset.y + t->pivot.y, t->offset.z + t->pivot.z);
        } else if ((t->flags & NODE_OFFSET) && !(t->flags & NODE_PIVOT)) {
            hal_MtxAddTranslation(m, t->offset.x, t->offset.y, t->offset.z);
        } else if (t->flags & NODE_PIVOT) {
            hal_MtxAddTranslation(m, t->pivot.x, t->pivot.y, t->pivot.z);
        }
    }
}
RE_HOOK(0x00447483, Bridge_ApplyTransform);

RE_FUNC(0x0048AF00, void, __cdecl, Speech_Init, (u8 packageId, u8 volume));
RE_FUNC(0x0045D488, void, __cdecl, Audio_PushGroup, (u16 groupId));
RE_FUNC(0x0045D4B4, void, __cdecl, Audio_LoadSong, (u32 threadId, s32 songId));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 groupId, u16 songId, void* data, void* para));
RE_FUNC(0x004CAB56, void*, __cdecl, L3d_Load, (const char* name));
RE_FUNC(0x004CBA60, u8*, __cdecl, Actor_FindIn, (void* table, const char* name));
RE_FUNC(0x0046F820, void, __cdecl, Model_InitSystem, (void));
RE_FUNC(0x0046FA6C, void*, __cdecl, Model_LoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004706D7, u8*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x004339A3, void, __cdecl, Font_LoadEffectMaterials, (s8 skipSolid));
RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056EAA0, u8, __fastcall, hal_SetBorderFlagB, (u8 on));
RE_FUNC(0x0056EAB0, u8, __fastcall, hal_SetBorderFlagC, (u8 on));
void __cdecl Bridge_UpdateIcons(void);
RE_FUNC(0x00428A6D, void, __cdecl, Frontend_NoOp1, (void));
char* __cdecl Hangar_ParseLabel(const char* s);   // select_craft.c
Backdrop* __cdecl Backdrop_Load(char* name, s32 mode, s16 tileW, s16 tileH, void* palette, u32 threadId);   // backdrop.c

#define BR_W32(addr, v)     (RE_AT(addr, u32) = (v))
#define BR_W8(addr, v)      (RE_AT(addr, u8) = (v))

// 00447680: set up the bridge: pick the first level of `firstMask` as the current one, init the sound,
// the node records and per-screen constants, load frontend/bridge (L3d actors and the four models
// +bridge -console -steps -lights), fonts/text, the level backdrop and craft icons. Constants are
// written as raw words (floats in the comments).
void __cdecl Bridge_Init(u8 curLevel, u32 firstMask, u32 lastMask)
{
    g_BridgeUnlockMask = lastMask;
    if ((firstMask & lastMask) == 0)
        firstMask = 1;
    curr_level = 0xff;
    for (u32 i = 0; i < MAX_LEVELS; i++) {
        if (firstMask & (1u << i)) {
            curr_level = (u8)i;
            g_BridgeShown = curr_level;
            g_BridgePrevSel = g_BridgeShown;
            break;
        }
    }
    if (curr_level == 0xff)
        gsys_AssertFail("curr_level != 0xff", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0xe3);
    BR_W8(&g_BridgeBriefing, 0);
    BR_W32(&g_BridgeResult, 0xffffff);
    BR_W8(&g_BridgeTextOn, 0);
    BR_W8(&g_BridgeGlowPending, 0);
    BR_W8(&g_BridgeGlowDir, 0);
    BR_W32(&g_BridgeGlowValue, 0x3f800000);
    BR_W8(&g_BridgeLeaveAsked, 0);
    BR_W32(&g_BridgeSpeechTimer, 0x40000000);
    BR_W32(&g_BridgeHlAlpha, 0);
    BR_W32(&g_BridgeHlRate, 0);
    Speech_Init(0, g_GameInfo.volume[2]);
    g_BridgeSpeech = NULL;
    BR_W8(&g_BridgeSpeechDone, 0);
    Audio_PushGroup(3);
    Audio_LoadSong(g_GameThreadId, 5);
    sndVolume(0x74, 0, 0xfd);
    sndVolume(0x7f, 0, 0xfe);
    g_BridgeSong = sndSeqPlay(3, 5, Audio_GetSongData(5), NULL);
    g_BridgeHumVoice = sndFXStart(0x2b, 0x3c, 0x40);
    g_BridgePlayer = curLevel;
    BR_W32(&g_RenderFrameCount, 0);
    BR_W32(&g_BridgePulse, 0);
    *(u32*)&g_BridgeClock = *(u32*)&g_BridgePulse;
    g_BridgeView.lights = g_BridgeLights;
    g_BridgeView.bitmaps = NULL;
    g_BridgeView.backBitmaps = NULL;
    g_BridgeView.width = 0x280;
    g_BridgeView.height = 0x154;
    g_BridgeView.centerX = 0x140;
    g_BridgeView.centerY = 0xaa;
    g_BridgeView.fovDeg = 45.0f;
    g_BridgeView.zNear = 0.1171875f;
    g_BridgeView.zFar = 97.65625f;
    hal_MtxIdentity(&g_BridgeView.matrix);
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagB(1);
    hal_SetBorderFlagC(0);
    g_BridgePool = LayerPool_Create(0x40 + BR_ICONS - 9);
    for (u32 i = 0; i < 4; i++) {
        HalLight* l = &g_BridgeLights[i];
        l->prev = i > 0 ? l - 1 : NULL;
        l->next = i < 3 ? l + 1 : NULL;
        l->type = 1;
        l->worldPos = (HalVec3){0.0f, 0.0f, 0.0f};
        l->worldDir = (HalVec3){0.0f, 1.0f, 0.0f};
        l->color[0] = 0.3f;
        l->color[1] = 0.3f;
        l->color[2] = 0.3f;
        l->range = 0.0f;
        l->coneDeg = 1.0f;
    }
    g_BridgeLights[1].type = HALLIGHT_AMBIENT;
    g_BridgeLights[1].color[0] = 0.1f;
    g_BridgeLights[1].color[1] = 0.1f;
    g_BridgeLights[1].color[2] = 0.1f;
    g_BridgeLights[2].type = HALLIGHT_POINT;
    g_BridgeLights[2].color[0] = 1.0f;
    g_BridgeLights[2].color[1] = 1.0f;
    g_BridgeLights[2].color[2] = 1.8f;
    g_BridgeLights[2].worldPos = (HalVec3){0.0f, -8.0f, 0.0f};
    g_BridgeLights[2].range = 55.0f;
    g_BridgeLights[3].type = HALLIGHT_POINT;
    g_BridgeLights[3].color[0] = 0.8f;
    g_BridgeLights[3].color[1] = 0.8f;
    g_BridgeLights[3].color[2] = 0.8f;
    g_BridgeLights[3].worldPos = (HalVec3){0.0f, 0.0f, 0.0f};
    g_BridgeLights[3].range = 250.0f;
    void* level = L3d_Load("frontend/bridge");
    bridge_level = level;
    if (bridge_level == NULL)
        gsys_AssertFail("bridge_level != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x12e);
    u32 i = 0;
    level_objs[i].name = "+bridge";
    i++;
    level_objs[i].name = "-console";
    i++;
    level_objs[i].name = "-steps";
    i++;
    level_objs[i].name = "-lights";
    i++;
    if (i != FRONT_MAX_OBJ)
        gsys_AssertFail("i == FRONT_MAX_OBJ", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x136);
    Model_InitSystem();
    Model_LoadPackage("frontend/bridge/bridge", NULL, 0, 0);
    for (u32 i = 0; i < FRONT_MAX_OBJ; i++) {
        BridgeModel* o = &level_objs[i];
        o->Inst = (ModelInst*)Model_CreateInst(Hangar_ParseLabel(o->name));
        if (o->Inst == NULL)
            gsys_AssertFail("level_objs[i].Inst != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x13d);
        hal_MtxIdentity(&o->Inst->nodes[0].local);
        Model_SetDrawFlags(o->Inst, NULL, 0x14800000, 0);
        o->actor = (StaticActor*)Actor_FindIn(bridge_level, o->name + 1);
        StaticActor* g = o->actor;
        if (g == NULL)
            gsys_AssertFail("g != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x145);
        o->pos = g->hdr.pos;
        o->rot = &g->hdr.euler;
        o->scale = g->scale;
    }
    Model_SetDrawFlags(level_objs[0].Inst, NULL, 0x40000, 0);
    Font_LoadEffectMaterials(0);
    Font_Load(g_BridgePool, 0, 10, 0x80);
    Font_Load(g_BridgePool, 2, 2, 0x80);
    Font_Load(g_BridgePool, 6, 1, 0x200);
    Font_SetLayoutMode(2, 0x280, 0);
    Font_AddLayersToPool(0, 0xa);
    Font_AddLayersToPool(2, 0xa);
    Font_AddLayersToPool(6, 0x14);
    Font_SetLayerColour(0, 0, g_BridgeTextColour);
    Font_SetLayerColour(0, 1, g_BridgeTextColour);
    Font_SetLayerColour(0, 2, g_BridgeTitleColour);
    Font_SetLayerColour(0, 3, g_BridgeTitleColour);
    Bridge_SetBriefingText(0);
    g_BridgeTitleFade = FontFade_Create(0, TextRes_GetString(curr_level), 0x10, 0, -320, 0x75);
    g_BridgeStatus = FontFade_Create(0, TextRes_GetString(0x39), 0x10, 2, -320, -163);
    Font_SetLayerColour(0, 2, g_BridgeTextColour);
    Font_SetText(2, TextRes_GetString(0x37), 0, -320, 0x97);
    Font_SetLayerColour(6, 0, (u8*)g_CraftIconTint);
    g_BridgeGlowText = FontGlow_Create(6, 0x3c, 0, -212, -95, 0x96, 1.35f);
    char name[0x24];
    sprintf(name, "level%d", curr_level);
    g_BridgeLevelBackdrop = Backdrop_Load(name, 2, 0x40, 0x14, (void*)4, g_GameThreadId);
    g_BridgeCardA = Backdrop_GetLayer(g_BridgeLevelBackdrop);
    g_BridgeCardA->flags |= 0x9000000 | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    g_BridgeCardB = &g_BridgeCardCopy;
    g_BridgeCardCopy = *g_BridgeCardA;
    Bridge_UpdateIcons();
    Bridge_LoadCraftIcons(g_BridgePool);
    Bridge_InitFonts();
    LayerPool_Add(g_BridgePool, g_BridgeCardA, 0xa);
    LayerPool_Add(g_BridgePool, g_BridgeCardB, 0xa);
    LayerPool_SetVisible(g_BridgePool, g_BridgeCardA, 1);
    LayerPool_SetVisible(g_BridgePool, g_BridgeCardB, 1);
    Bridge_ShowCraftInfo(g_BridgePool, curr_level);
    Frontend_NoOp1();
    BR_W8(&g_BridgePopup, 0);
    BR_W8(&g_BridgeStateA, 0);
}
RE_HOOK(0x00447680, Bridge_Init);

RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));
u16 __cdecl Font_GetAlphaMaterial(u16 font_id, s8 ch);   // fonts.c
// Forces a value through a 32-bit store, like the original's float locals, so x87 excess precision
// cannot leak into later arithmetic.
static inline f32 F32(double v)
{
    volatile f32 r = (f32)v;
    return r;
}

// font 0 layer base+2 holds the two level pick marks "XX", base and base+1 the "{" "}" arrows
// (base 4 for the front text of the fade, 7 for the back one). The marks sit around the text
// run `text`; the arrows pulse with sin(clock / 9) when their flag is set.
static void Bridge_PlaceHighlight(FontLayer* text, u16 base, u8 markIndex, u8 arrowL, u8 arrowR, f32 alpha)
{
    s16 left = (s16)(text->positions[0] - 0x22);
    s16 right = (s16)(text->positions[text->cols * 2 - 2] + 0x1c);
    FontLayer* l = Font_GetLayer(0, base);
    l->positions[0] = (s16)(left + 2);
    l = Font_GetLayer(0, base + 1);
    l->positions[0] = (s16)(right - 2);
    FontLayer* mark = Font_GetLayer(0, base + 2);
    u16 mat = g_LevelMedalTable[markIndex] ? (u16)Font_GetAlphaMaterial(0, (s8)(g_LevelMedalTable[markIndex] + 1)) : HAL_MATERR;
    mark->tiles[1] = mat;
    mark->tiles[0] = mat;
    mark->positions[0] = (s16)(left - 2);
    mark->positions[2] = (s16)(right - 7);
    s32 v = text->rgba[3];
    if (v > 0xfe)
        v = 0xfe;
    u8 a = (u8)(s32)((double)v * (double)alpha);
    Font_SetLayerAlpha(0, base + 2, (s8)a);
    LayerPool_SetVisible(g_BridgePool, mark, mark->tiles[0] != HAL_MATERR);
    double pulse = crt_sin((double)g_BridgeClock / (double)9.0f) * 0.5 + 0.5;
    u8 aL = arrowL ? (u8)(s32)(pulse * (double)a) : 0;
    Font_SetLayerAlpha(0, base, (s8)aL);
    pulse = crt_sin((double)g_BridgeClock / (double)9.0f) * 0.5 + 0.5;
    u8 aR = arrowR ? (u8)(s32)(pulse * (double)a) : 0;
    Font_SetLayerAlpha(0, base + 1, (s8)aR);
}

// 0044a9aa: position the "XX" marks and "{ }" arrows around the front/back highlighted level
// text of the fade. `index` marks the front text (arrow left if > 0, right if its bit in the
// unlock mask is set), `slot` the back text.
void __cdecl Bridge_SetHighlight(u8 index, u8 slot, f32 alpha)
{
    u8 arrowL = index > 0;
    u8 arrowR = (g_BridgeUnlockMask & (1u << ((index + 1) & 31))) != 0;
    Bridge_PlaceHighlight(FontFade_GetFront(g_BridgeTitleFade), 4, index, arrowL, arrowR, alpha);
    Bridge_PlaceHighlight(FontFade_GetBack(g_BridgeTitleFade), 7, slot, arrowL, arrowR, alpha);
}
RE_HOOK(0x0044A9AA, Bridge_SetHighlight);

RE_FUNC(0x0056E960, void, __fastcall, hal_ClearObjectViewFlags, (void* obj));
RE_VAR(0x00648858, BridgeIcon[7], g_BridgeIcons);
RE_VAR_DEF(0x00648858, 0x63c, BridgeIcon[7], g_BridgeIcons);

// 00449d5d (misnamed UpdateIcons): initialise the 7 icon quads: pointers/flags reset, a gold colour
// set for the first icon, white/blue for 1-3 and dark blue for the rest, and the same triangle
void __cdecl Bridge_UpdateIcons(void)
{
    for (u32 i = 0; i < 7; i++) {
        BridgeIcon* ic = &g_BridgeIcons[i];
        ic->node.children = NULL;
        ic->node.parent = NULL;
        ic->node.prev = NULL;
        ic->node.next = NULL;
        ic->node.objects = &ic->obj;
        ic->node.unk_14 = 0;
        ic->obj.prev = NULL;
        ic->obj.next = NULL;
        ic->obj.source = NULL;
        ic->obj.flags = 0x9000009;
        ic->obj.fogDist = 0.0f;
        ic->obj.lights = NULL;
        ic->obj.numVerts = 3;
        ic->obj.numNormals = 0;
        ic->obj.prims = &ic->mesh;
        ic->obj.verts = ic->pos;
        ic->obj.normals = NULL;
        hal_ClearObjectViewFlags(&ic->obj);
        ic->mesh.prev = NULL;
        ic->mesh.next = NULL;
        ic->mesh.polys = &ic->polyFlags;
        ic->mesh.numPolys = 1;
        ic->polyFlags = 0x10;
        ic->polyOffsets = 0x80c5000;
        ic->polyMaterial = 0;
        ic->polyFlags |= 0x82;
        ic->polyMaterial = 0;
        for (u32 k = 0; k < 3; k++)
            ic->index[k] = (u16)k;
        static const u8 gold[3][4] = {{0xb4, 0xb4, 0xf5, 0}, {0xb4, 0xb4, 0xf5, 0}, {0, 0, 0xa0, 0}};
        static const u8 white[3][4] = {{0xff, 0xff, 0xff, 0}, {0xff, 0xff, 0xff, 0}, {0x50, 0x50, 0xff, 0xc8}};
        static const u8 dark[3][4] = {{0, 0, 0x37, 0}, {0, 0, 0x37, 0}, {0x1e, 0x1e, 0xe1, 0x9b}};
        memcpy(ic->colour, i == 0 ? gold : i < 4 ? white : dark, 12);
        ic->pos[0] = (HalVec3){1.0f, -2.0f, 0.0f};
        ic->pos[1] = (HalVec3){-1.0f, -2.0f, 0.0f};
        ic->pos[2] = (HalVec3){0.0f, 0.0f, 0.0f};
    }
}
RE_HOOK(0x00449D5D, Bridge_UpdateIcons);

RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568790, void, __thiscall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568B20, void, __fastcall, hal_VecCross, (HalVec3* out, HalVec3* a, HalVec3* b));
RE_FUNC(0x00568C50, void, __fastcall, hal_QuatFromAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
f32 __cdecl Math_SmoothStep(f32 t);   // math_utility.c

#define g_BridgeIntro      RE_GLOBAL(0x00648848, f32)   // 0..1 transition
#define g_BridgeYaw        RE_GLOBAL(0x006486DC, f32)

// put icon i on the front of the view's node list and flag it visible (an inlined macro)
static void Bridge_QueueIcon(u32 i)
{
    g_BridgeIcons[i].obj.flags |= 0x20;
    Bridge_QueueNode(&g_BridgeIcons[i].node);
}

// 00448cbb: place the 7 icons for the frame. 0 is the big pulsing marker above the selected level,
// 1-3 are jittering beams (random scale and roll), 4-6 are the three cones sat on fixed spots that
// point away from the origin; their alpha pulses with sin(time / 8).
void __cdecl Bridge_UpdateCamera(void)
{
    static const f32 angles[3] = {-67.0f, 9.37f, 82.82f};
    static const f32 spots[3][3] = {{-11.31f, 3.39f, 4.71f}, {-1.47f, 3.39f, -12.15f}, {12.27f, 3.39f, 1.59f}};
    static const HalVec3 up = {0.0f, 1.0f, 0.0f};
    HalVec3 axis, dir, upv = up;
    HalQuat q;

    hal_MtxSetScale(&g_BridgeIcons[0].node.local, Math_SmoothStep(g_BridgeIntro) * 11.0f + 1.0f, 4.0f, 8.0f);
    hal_MtxRotateY(&g_BridgeIcons[0].node.local, g_BridgeYaw);
    hal_MtxAddTranslation(&g_BridgeIcons[0].node.local, 0.0f, 5.8f, 0.0f);
    g_BridgeIcons[0].colour[2][3] = (u8)(s32)(crt_sin((double)g_BridgePulse / (double)8.0f) * 100.0 + 155.0);
    Bridge_QueueIcon(0);
    for (u8 i = 1; i < 4; i++) {
        HalMatrix* m = &g_BridgeIcons[i].node.local;
        f32 base = F32(((double)1.0f - (double)g_BridgeIntro) * (double)4.0f + (double)2.5f);
        s32 r = crt_rand();
        hal_MtxSetScale(m, 0.2f, F32((double)(r & 0x1f) / (double)64.0f + (double)base), 8.0f);
        f32 amp = F32((double)g_BridgeIntro * (double)0.9f + (double)0.1f);
        r = crt_rand();
        hal_MtxRotateZ(m, F32((double)((r & 0x7f) - 0x40) * (double)amp / (double)1.3f));
        hal_MtxRotateY(m, g_BridgeYaw);
        hal_MtxAddTranslation(m, 0.0f, 5.8f, 0.0f);
        Bridge_QueueIcon(i);
    }
    for (u8 i = 4; i < 7; i++) {
        HalMatrix* m = &g_BridgeIcons[i].node.local;
        const f32* p = spots[i - 4];
        f32 s = F32((double)8.0f * (double)g_BridgeIntro + (double)0.1f);
        hal_MtxSetScale(m, s, s, s);
        hal_MtxRotateY(m, angles[i - 4]);
        dir.x = -p[0];
        dir.y = -p[1];
        dir.z = -p[2];
        hal_VecCross(&axis, &dir, &upv);
        hal_QuatFromAxisAngle(&q, &axis, 40.0f);
        hal_MtxMulQuat(m, (const f32*)&q);
        hal_MtxAddTranslation(m, p[0], p[1], p[2]);
        g_BridgeIcons[i].colour[2][3] = (u8)(s32)(crt_sin((double)g_BridgePulse / (double)8.0f) * 40.0 + 95.0);
        Bridge_QueueIcon(i);
    }
}
RE_HOOK(0x00448CBB, Bridge_UpdateCamera);

u32 __cdecl Level_GetCraftMaskBasic(s32 level);

#define g_BridgeFlicker    RE_GLOBAL(0x00649198, f32)   // countdown for the flicker of the title card
#define g_BridgeFadeT      RE_GLOBAL(0x006491D0, f32)

static inline u8 Bridge_ftol8(double v)
{
    return (u8)(s32)v;
}

// 0044953f: per frame update of the bridge's title card layers (flicker/pulse colours, positions,
// scale) and of the 9 craft name layers, then the overlay alpha. Timers: 0x649198 flicker countdown,
// 0x6491d0 craft block fade (0.09 .. 0.8), 0x64926c selection flash.
void __cdecl Bridge_UpdateModels(f32 dt)
{
    g_BridgeCardA->rgba[3] = 0xd2;
    g_BridgeCardB->rgba[3] = 0x8c;
    if (g_BridgeStateA == 2 || g_BridgeStateA == 3) {
        double nt = (double)g_BridgeFlicker - (double)dt;
        g_BridgeFlicker = (f32)nt;
        if (nt < 0.0) {
            if ((double)g_BridgeFlicker + (double)dt >= 0.0)
                sndFXStart(0x2d, 0x50, 0x40);
            g_BridgeCardB->rgba[3] = (u8)(crt_rand() % 0x3f + 0x50);
            if (g_BridgeFlicker < -0.4f)
                g_BridgeFlicker = F32((double)(crt_rand() & 7) + 2.0);
        }
    }
    f32 pulse = F32(crt_sin((double)g_BridgePulse / (double)8.0f) * (double)0.3f + (double)0.6f);
    if ((g_BridgePopup == 1 || g_BridgePopup == 3 || g_BridgePopup == 2) && g_BridgeStateA != 4)
        pulse = F32((double)pulse * (double)g_BridgeIntro);
    g_BridgeLights[2].color[0] = F32((double)pulse * (double)0.25f);
    g_BridgeLights[2].color[1] = F32((double)pulse * (double)0.4f);
    g_BridgeLights[2].color[2] = pulse;
    g_BridgeLights[3].worldPos.y = g_BridgeLightY;
    if (g_BridgePopup == 2 || g_BridgeStateA == 4) {
        Model_SetDrawFlags(level_objs[0].Inst, NULL, 0, 0x20);
        Model_SetDrawFlags(level_objs[1].Inst, NULL, 0, 0x20);
        Model_SetDrawFlags(level_objs[2].Inst, NULL, 0, 0x20);
        Model_SetDrawFlags(level_objs[3].Inst, NULL, 0, 0x20);
    } else {
        Model_SetDrawFlags(level_objs[0].Inst, NULL, 0x20, 0x100000);
        Model_SetDrawFlags(level_objs[1].Inst, NULL, 0x20, 0x100000);
        Model_SetDrawFlags(level_objs[2].Inst, NULL, 0x20, 0x100000);
        Model_SetDrawFlags(level_objs[3].Inst, NULL, 0x20, 0x100000);
        g_BridgePulse = F32((double)dt * (double)30.0f + (double)g_BridgePulse);
    }
    f32 c = F32(crt_sin((double)g_BridgeClock / (double)3.0f));
    f32 base = F32(((double)Math_SmoothStep(g_BridgeIntro) * (double)0.85f + (double)0.15f) * (double)0.9f);
    g_BridgeCardA->rgba[0] = Bridge_ftol8((double)c * (double)24.0f + (double)200.0f);
    g_BridgeCardA->rgba[1] = Bridge_ftol8((double)c * (double)24.0f + (double)200.0f);
    g_BridgeCardA->rgba[2] = Bridge_ftol8((double)c * (double)25.0f + (double)230.0f);
    f32 sx = F32(crt_sin((double)g_BridgeClock / (double)13.0f) * (double)0.03f + (double)base);
    f32 sy = F32(crt_sin((double)g_BridgeClock / (double)19.0f) * (double)0.03f + (double)base);
    g_BridgeCardA->x = F32((double)-160.0f * (double)sx);
    g_BridgeCardA->y = F32((double)-105.0f * (double)sy - (double)45.0f);
    g_BridgeCardA->scaleX = sx;
    g_BridgeCardA->scaleY = sy;
    if (g_BridgeFlicker < 0.0f) {
        sx = F32((double)(crt_rand() & 0xf) / (double)100.0f + (double)sx);
        sy = F32((double)(crt_rand() & 0xf) / (double)100.0f + (double)sy);
        c = F32((double)(crt_rand() & 0xf) / (double)15.0f);
    }
    g_BridgeCardB->rgba[0] = Bridge_ftol8((double)c * (double)25.0f + (double)230.0f);
    g_BridgeCardB->rgba[2] = Bridge_ftol8((double)c * (double)24.0f + (double)200.0f);
    g_BridgeCardB->rgba[1] = Bridge_ftol8((double)c * (double)24.0f + (double)200.0f);
    f32 px = F32((double)-160.0f * (double)sx);
    g_BridgeCardB->x = F32((double)(crt_rand() & 3) + (double)px);
    f32 py = F32((double)-105.0f * (double)sy - (double)45.0f);
    g_BridgeCardB->y = F32((double)(crt_rand() & 1) + (double)py);
    g_BridgeCardB->scaleX = sx;
    g_BridgeCardB->scaleY = sy;
    if (g_BridgeBriefing == 1) {
        if (g_BridgeFadeT > 0.09f) {
            double nt = (double)g_BridgeFadeT - (double)dt;
            g_BridgeFadeT = (f32)nt;
            if (nt < (double)0.09f)
                g_BridgeFadeT = 0.09f;
        }
    } else if (g_BridgeFadeT < 0.8f) {
        double nt = (double)g_BridgeFadeT + (double)dt;
        g_BridgeFadeT = (f32)nt;
        if (!(nt <= (double)0.8f))
            g_BridgeFadeT = 0.8f;
    }
    f32 fadeT = g_BridgeFadeT;
    f32 ia = F32((double)g_BridgeCardA->rgba[3] * (double)g_BridgeIntro);
    g_BridgeCardA->rgba[3] = (u8)(s32)((double)Math_SmoothStep(g_BridgeGlowValue) * (double)ia * (double)fadeT);
    f32 ib = F32((double)g_BridgeCardB->rgba[3] * (double)g_BridgeIntro);
    g_BridgeCardB->rgba[3] = (u8)(s32)((double)Math_SmoothStep(g_BridgeGlowValue) * (double)ib * (double)fadeT);
    f32 hl;
    if (g_BridgeBriefing != 1) {
        hl = 0.0f;
    } else {
        hl = F32((double)245.0f * (double)g_BridgeIntro * (double)g_BridgeGlowValue);
        if (g_BridgeFlicker < 0.0f)
            hl = F32((double)(crt_rand() % 0x3f + 0x50) * (double)g_BridgeIntro);
    }
#ifdef RE_ENHANCEMENTS
    const f32 fit = s_iconFit;
#else
    const f32 fit = 1.0f;
#endif
    for (u32 i = 0; i < BR_ICONS; i++) {
        if ((Bridge_IconMask(Level_GetCraftMaskBasic(curr_level), curr_level) & (1u << i)) == 0)
            continue;
        FontLayer* l = BR_ICON_LAYER(i);
        const s16* pos = BR_ICON_POS(i);
        l->rgba[3] = (u8)(s32)hl;
        l->scaleX = F32((double)sx * (double)BR_ICON_SCALE_X(i) * (double)fit);
        l->scaleY = F32((double)sy * (double)BR_ICON_SCALE_Y(i) * (double)fit);
        l->x = F32((double)pos[0] - (((double)l->scaleX * (double)64.0f - (double)64.0f) / (double)2.0f));
        l->y = F32((double)pos[1] - (((double)l->scaleY * (double)64.0f - (double)64.0f) / (double)2.0f));
        LayerPool_SetVisible(g_BridgePool, l, hl != 0.0f);
    }
    f32 v = F32((double)1.0f - ((double)g_BridgeFadeT - (double)0.09f) * (double)1.4084507f);
    double dv = (double)1.0f - ((double)g_BridgeFadeT - (double)0.09f) * (double)1.4084507f;
    if (dv < 0.0)
        v = 0.0f;
    if (!(v <= 1.0f))
        v = 1.0f;
    if (g_BridgeStateA == 4)
        v = F32((double)v * (double)g_BridgeIntro);
    double dw = ((double)g_BridgeGlowValue - (double)0.3f) * (double)1.4285715f;
    f32 w = F32(dw);
    if (dw < 0.0)
        w = 0.0f;
    if (!(w <= 1.0f))
        w = 1.0f;
    double prod = (double)v * (double)w;
    v = F32(prod);
    Font_SetLayerAlpha(2, 1, (s8)(u8)(s32)(prod * (double)255.0f));
}
RE_HOOK(0x0044953F, Bridge_UpdateModels);

RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 vid, u16 pb));
RE_FUNC(0x005686B0, void, __thiscall, hal_MtxRotateX, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568400, void, __fastcall, hal_MtxInverse, (HalMatrix* out, HalMatrix* in));
u8 __cdecl Frontend_ClearByte(u8* p);
u8 __cdecl Backdrop_ReloadMasked(Backdrop* b, char* name);

#define g_BridgeTransT     RE_GLOBAL(0x006491C4, f32)   // 0..1 popup transition
#define g_BridgeIntroT     RE_GLOBAL(0x006491DC, f32)   // seconds since the bridge opened

// stop the glow text and its looped voice (inlined in the original)
static void Bridge_StopGlowText(void)
{
    FontGlow_StartErase(g_BridgeGlowText);
    if (g_BridgeVoice != 0xffffffff) {
        sndFXKeyOff(g_BridgeVoice);
        g_BridgeVoice = 0xffffffff;
    }
}

// 004482c6: bridge state machine, one step. 0x6491bc is the popup/transition state (0 idle, 1 closing
// the info panel, 2 open, 3 opening), 0x6491b4 the screen state (0 start, 1 intro wait, 2 level list,
// 3 briefing, 4 leaving). Ends by building the camera matrix (inverse of the bobbing view).
void __cdecl Bridge_Update(void)
{
    g_BridgeYaw = F32((double)g_BridgeDt * (double)5.0f + (double)g_BridgeYaw);
    if (!(g_BridgeYaw < 360.0f))
        g_BridgeYaw = g_BridgeYaw - 360.0f;
    switch (g_BridgePopup) {
    case 0:
        if (g_BridgeShown != curr_level) {
            u32 vid = sndFXStart(0x2c, 0x51, 0x40);
            sndFXPitchBend(vid, 0);
            g_BridgeTransT = 0.0f;
            g_BridgePopup = 1;
        }
        break;
    case 1: {
        double nt = (double)g_BridgeDt * (double)1.2717f + (double)g_BridgeTransT;
        g_BridgeTransT = F32(nt);
        if (nt > 1.0)
            g_BridgeTransT = 1.0f;
        g_BridgeIntro = 1.0f - Math_SmoothStep(g_BridgeTransT);
        if (g_BridgeTransT >= 1.0f) {
            if (g_BridgeChosen == 1) {
                if (!Fade_IsActive())
                    Bridge_FadeMusic();
                g_BridgeStateA = 4;
                g_BridgeResult = curr_level;
            } else {
                g_BridgeUnk6490b8 = 0;
                g_BridgePopup = 2;
                g_BridgeShown = curr_level;
                if (g_BridgeKeepPicture == 0) {
                    sprintf(g_BridgePictureName, "level%d", g_BridgeShown);
                    Backdrop_ReloadMasked(g_BridgeLevelBackdrop, g_BridgePictureName);
#ifndef RE_V10
                    Bridge_ShowCraftInfo(g_BridgePool, g_BridgeShown);
#endif
                }
            }
        }
        break;
    }
    case 2: {
        u8 scratch;
        if (Frontend_ClearByte(&scratch) != 0 || g_BridgeKeepPicture != 0) {
#ifdef RE_V10
            if (g_BridgeKeepPicture == 0)
                Bridge_ShowCraftInfo(g_BridgePool, g_BridgeShown);
#endif
            u32 vid = sndFXStart(0x2c, 0x51, 0x40);
            sndFXPitchBend(vid, 0x3000);
            g_BridgeTransT = 0.0f;
            g_BridgeKeepPicture = 0;
            g_BridgePopup = 3;
        }
        break;
    }
    case 3: {
        double nt = (double)g_BridgeDt * (double)1.2717f + (double)g_BridgeTransT;
        g_BridgeTransT = F32(nt);
        if (nt > 1.0)
            g_BridgeTransT = 1.0f;
        f32 s = Math_SmoothStep(g_BridgeTransT);
        g_BridgeIntro = s;
        if (g_BridgeOpening == 1) {
            g_BridgeLightY = F32((double)Math_SmoothStep(g_BridgeTransT) * (double)-300.0f);
            g_BridgeFadeScale = s;
            g_BridgeCamPitch = F32(((double)1.0f - (double)s) * (double)-8.0f + (double)s * (double)-1.6f);
            g_BridgeCamY = F32(((double)1.0f - (double)s) * (double)-6.1f + (double)s * (double)-3.6f);
            g_BridgeCamZ = F32(((double)1.0f - (double)s) * (double)-43.0f + (double)s * (double)-36.5f);
        }
        if (g_BridgeTransT == 1.0f) {
            if (g_BridgeOpening == 1) {
                g_BridgeLights[2].next = NULL;
                Model_SetDrawFlags(level_objs[2].Inst, NULL, 0x20000000, 0);
                Model_SetDrawFlags(level_objs[3].Inst, NULL, 0x20000000, 0);
                Particle_UncacheModel(level_objs[2].Inst);
                Particle_UncacheModel(level_objs[3].Inst);
                hal_IsRenderReady();
                g_BridgeOpening = 0;
            }
            g_BridgeTransT = 0.0f;
            g_BridgeStateA = g_BridgeBriefing != 1 ? 2 : 3;
            g_BridgeSpeechDone = 0;
            g_BridgePopup = 0;
        }
        break;
    }
    }
    // any key on the level list while idle starts the glow text of the briefing
    if ((g_BridgeStateA == 2 || g_BridgeStateA == 3) && g_BridgePopup == 0 && g_BridgeGlowDir == 0 &&
        ((Input_GetMenuKeys(g_BridgePlayer) & MENUKEYS_C) != 0 || g_BridgeTextPending != 0)) {
        g_BridgeTextPending = 0;
        if (g_BridgeTextOn == 0) {
            if (FontGlow_IsIdle(g_BridgeGlowText)) {
                g_BridgeTextOn = 1;
                Font_SetLayoutMode(5, 0, 0x1a8);
                FontGlow_Start(g_BridgeGlowText, TextRes_GetString(curr_level + 0x21), 8);
                Font_SetLayoutMode(2, 0x280, 0);
                g_BridgeGlowDir = -1;
            }
        } else {
            Bridge_StopGlowText();
            g_BridgeGlowPending = 1;
            g_BridgeSpeechDone = 1;
            g_BridgeSpeechTimer = -10.0f;
        }
    }
    switch (g_BridgeStateA) {
    case 0:
        g_BridgeIntroT = 0.0f;
        g_BridgeBob = 0.0f;
        g_BridgeLightY = 0.0f;
        g_BridgeOpening = 1;
        g_BridgeChosen = 0;
        g_BridgeIntro = 0.0f;
        g_BridgeUnk648e94 = 0;
        g_BridgeFadeScale = 0.0f;
        g_BridgeFlicker = 5.0f;
        g_BridgeCamPitch = -8.0f;
        g_BridgeCamY = -6.1f;
        g_BridgeCamZ = -43.0f;
        g_BridgeStateA = 1;
        g_BridgeKeepPicture = 0;
        g_BridgeTextPending = 0;
        g_BridgeFadeT = 0.8f;
        // fall through
    case 1: {
        double nt = (double)g_BridgeIntroT + (double)g_BridgeDt;
        g_BridgeIntroT = F32(nt);
        if (!(nt < 0.5)) {
            g_BridgeIntroT = 0.0f;
            g_BridgeStateA = 2;
            g_BridgeTransT = 0.0f;
            g_BridgePopup = 3;
            u32 vid = sndFXStart(0x2c, 0x51, 0x40);
            sndFXPitchBend(vid, 0x3000);
            g_BridgeHlRate = 1.0f;
        }
        break;
    }
    case 2: {
        double nt = (double)g_BridgeIntroT + (double)g_BridgeDt;
        g_BridgeIntroT = F32(nt);
        double sp = nt / (double)5.0f;
        g_BridgeBob = F32(sp);
        if (!(sp < (double)0.3f))
            g_BridgeBob = 0.3f;
        if ((Input_GetMenuKeys(g_BridgePlayer) & MENUKEYS_LEFT) != 0) {
            g_BridgePrevSel = curr_level;
            if (curr_level > 0)
                curr_level--;
        } else if ((Input_GetMenuKeys(g_BridgePlayer) & MENUKEYS_RIGHT) != 0) {
            g_BridgePrevSel = curr_level;
            if ((1u << ((curr_level + 1) & 31)) & g_BridgeUnlockMask)
                curr_level++;
        } else {
            if ((Input_GetMenuKeys(g_BridgePlayer) & MENUKEYS_SELECT) != 0 && !FontFade_IsBusy(g_BridgeStatus) && g_BridgePopup == 0) {
                if (g_BridgeTextOn != 0) {
                    Bridge_StopGlowText();
                    g_BridgeTextOn = 0;
                    g_BridgeGlowPending = 1;
                }
                sndFXStart(0x18, 0x5f, 0x40);
                FontFade_SetText(g_BridgeStatus, TextRes_GetString(0x3a));
                Bridge_SetBriefingText(curr_level);
#ifndef RE_V10
                Bridge_ShowCraftInfo(g_BridgePool, curr_level);
#endif
                g_BridgeHlRate = -1.0f;
                g_BridgeStateA = 3;
                g_BridgeBriefing = 1;
            }
            break;
        }
        if (g_BridgePrevSel != curr_level) {
            sndFXStart(0x17, 0x64, 0x40);
            FontFade_SetText(g_BridgeTitleFade, TextRes_GetString(curr_level));
            if (g_BridgeSpeech)
                Scroller_RequestStop(g_BridgeSpeech);
            g_BridgeSpeechTimer = 1.0f;
            if (g_BridgeTextOn != 0) {
                Bridge_StopGlowText();
                g_BridgeTextOn = 0;
                g_BridgeGlowPending = 1;
                g_BridgeTextPending = 1;
            }
        }
        break;
    }
    case 3:
        if ((Input_GetMenuKeys(g_BridgePlayer) & MENUKEYS_SELECT) != 0 && !FontFade_IsBusy(g_BridgeStatus) &&
            g_BridgeChosen == 0) {
            if (g_BridgeTextOn != 0) {
                Bridge_StopGlowText();
                g_BridgeTextOn = 0;
                g_BridgeGlowPending = 1;
            }
            sndFXStart(0x18, 0x5f, 0x40);
            sndSeqVolume(0, 1000, g_BridgeSong, 1);
            sndVolume(0, 1000, 0xfe);
            g_BridgeChosen = 1;
            g_BridgeKeepPicture = 1;
            g_BridgeShown = 0xff;
            g_BridgeStateA = 4;
        }
        break;
    case 4:
        break;
    default:
        BR_ASSERT(false, "FALSE", 0x2e5);
        break;
    }
    HalMatrix view;
    hal_MtxIdentity(&view);
    hal_MtxRotateX(&view, g_BridgeCamPitch);
    double z = (double)g_BridgeCamZ;
    f32 bob = F32(crt_sin((double)g_BridgeClock / (double)10.0f) * (double)g_BridgeBob * (double)0.1f + z + (double)0.2f);
    hal_MtxAddTranslation(&view, 0.0f, g_BridgeCamY, bob);
    hal_MtxRotateY(&view, g_BridgeYaw);
    hal_MtxInverse(&g_BridgeView.matrix, &view);
}
RE_HOOK(0x004482C6, Bridge_Update);
