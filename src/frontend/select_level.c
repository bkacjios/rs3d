// frontend/select_level.c: briefing bridge (level select). Only small helpers are ported so far.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_level.c.
#include "frontend/common.h"
#include "frontend/fonts.h"
#include <stdio.h>

#define g_BridgePool   RE_GLOBAL(0x006486D8, LayerPool*)
#define g_BridgeSpeech RE_GLOBAL(0x006491C0, SpeechQueue*)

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
RE_FUNC(0x0043EC20, void, __cdecl, Scroller_RequestStop, (Scroller* s));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x00473139, void, __cdecl, Particle_UncacheModel, (void* model));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const s32* screen, f32 speed));

#define g_BridgeGlowDir    RE_GLOBAL(0x006491E0, s8)    // -1 fading out, 1 fading in, 0 idle
#define g_BridgeGlowValue  RE_GLOBAL(0x0064926C, f32)
#define g_BridgeGlowStep   RE_GLOBAL(0x0064906C, f32)

// 00449399: leave the bridge: fade the music and effects out over 400 ms, stop the speech,
// hide both craft models and start the screen fade
void __cdecl Bridge_FadeMusic(void)
{
    sndSeqVolume(0, 400, RE_GLOBAL(0x00649124, u32), 1);
    sndVolume(0, 400, 0xfe);
    if (g_BridgeSpeech)
        Scroller_RequestStop((Scroller*)g_BridgeSpeech);
    Model_SetDrawFlags(RE_GLOBAL(0x0064922C, void*), NULL, 0x10000000, 0);
    Model_SetDrawFlags(RE_GLOBAL(0x0064924C, void*), NULL, 0x10000000, 0);
    Particle_UncacheModel(RE_GLOBAL(0x0064922C, void*));
    Particle_UncacheModel(RE_GLOBAL(0x0064924C, void*));
    hal_IsRenderReady();
    Fade_Begin(g_BridgePool, (const s32*)0x00649130, 24.0f);
}
RE_HOOK(0x00449399, Bridge_FadeMusic);

// 0044944a: ramp the highlight glow value up/down by a fixed step. Once the text glow is idle a
// pending (0x6491c8) fade-in is started; fading out stops at 0.3 (then idle), fading in at 1.0.
void __cdecl Bridge_UpdateGlow(void)
{
    if (RE_GLOBAL(0x006491C8, u8) != 0 && FontGlow_IsIdle(RE_GLOBAL(0x00649128, FontGlow*)) != 0) {
        g_BridgeGlowDir = 1;
        RE_GLOBAL(0x006491C8, u8) = 0;
    }
    if (g_BridgeGlowDir == -1) {
        if (g_BridgeGlowValue <= 0.3f) {
            g_BridgeGlowValue = 0.3f;
            g_BridgeGlowDir = 0;
        } else {
            g_BridgeGlowValue = g_BridgeGlowValue - g_BridgeGlowStep;
            if (g_BridgeGlowValue <= 0.0f)
                g_BridgeGlowValue = 0.0f;
        }
    } else if (g_BridgeGlowDir == 1) {
        if (g_BridgeGlowValue >= 1.0f) {
            g_BridgeGlowValue = 1.0f;
            g_BridgeGlowDir = 0;
            RE_GLOBAL(0x00648850, u8) = 0;
        } else {
            g_BridgeGlowValue = g_BridgeGlowValue + g_BridgeGlowStep;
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
    Font_SetText(0, (char*)0x005F299C, 6, -0x140, 0x72);
    Font_SetText(0, (char*)0x005F29A0, 9, -0x140, 0x72);
    Font_CentreLayer(0, 6, 1.0f);
    Font_CentreLayer(0, 9, 1.0f);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 6), 0x19);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 9), 0x19);
    Font_SetText(0, (char*)0x005F29A4, 4, -0x140, 0x76);
    Font_SetText(0, (char*)0x005F29A8, 7, -0x140, 0x76);
    Font_SetText(0, (char*)0x005F29AC, 5, -0x140, 0x76);
    Font_SetText(0, (char*)0x005F29B0, 8, -0x140, 0x76);
    for (u8 i = 4; i < 10; i++) {
        Font_SetLayerAlpha(0, i, 0);
        Font_SetLayerColour(0, i, (u8*)0x005F24D4);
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
    u8 state = RE_GLOBAL(0x006491B4, u8);
    if ((state == 2 || state == 3) && RE_GLOBAL(0x006491BC, u8) == 0 && RE_GLOBAL(0x006491E0, s8) == 0 &&
        (Input_GetMenuKeys(RE_GLOBAL(0x00649068, u8)) & 0x4000) && RE_GLOBAL(0x00649190, u8) == 0)
        go = 1;
    if (go || RE_GLOBAL(0x00649190, u8) != 0) {
        if (FontFade_IsBusy(RE_GLOBAL(0x00648854, FontFade*)) == 0) {
            if (RE_GLOBAL(0x00648850, u8)) {
                FontGlow_StartErase(RE_GLOBAL(0x00649128, FontGlow*));
                if (RE_GLOBAL(0x005F24E0, s32) != -1) {
                    sndFXKeyOff(RE_GLOBAL(0x005F24E0, u32));
                    RE_GLOBAL(0x005F24E0, s32) = -1;
                }
                RE_GLOBAL(0x00648850, u8) = 0;
                RE_GLOBAL(0x006491C8, u8) = 1;
            }
            if (RE_GLOBAL(0x00649054, u8) == 1) {
                FontFade_SetText(RE_GLOBAL(0x00648854, FontFade*), TextRes_GetString(0x39));
                sndFXStart(0x19, 0x5f, 0x40);
                RE_GLOBAL(0x006491B4, u8) = 2;
                RE_GLOBAL(0x006486E0, f32) = 1.0f;
                RE_GLOBAL(0x00649054, u8) = 0;
            } else if (!Fade_IsActive()) {
                Bridge_FadeMusic();
                RE_GLOBAL(0x006491B4, u8) = 4;
                RE_GLOBAL(0x006491BC, u8) = 0;
                RE_GLOBAL(0x0064884C, u32) = 0xfffffe;
            }
        }
    }
}
RE_HOOK(0x0044923E, Bridge_CheckExit);

u32 __cdecl Level_GetCraftMask(u32 level);
u32 __cdecl Level_GetCraftMaskBasic(s32 level);

// 0044a4fc: briefing hint text of font 2 layer 1: strings 0x48 (+ 0x4b when the 0x400 progress bit
// is set), "0x4d\n0x4a", then (0x4b when bit 0x20000 is set) + 0x4c. The Y position is -3 when exactly
// one craft (excluding bit 8) is available for `level`, else 208.
void __cdecl Bridge_SetBriefingText(u8 level)
{
    char text[0x100];
    u32 mask = Level_GetCraftMaskBasic(level) & 0xfffffeff;
    s32 count = 0;
    for (u8 i = 0; i < 9; i++)
        if (mask & (1u << i))
            count++;
    u32 flags = RE_GLOBAL(0x0070423C, u32);
    const char* a = (flags & 0x400) ? TextRes_GetString(0x4b) : (const char*)0x00649270;
    sprintf(text, "%s%s", TextRes_GetString(0x48), a);
    const char* s4a = TextRes_GetString(0x4a);
    const char* s4d = TextRes_GetString(0x4d);
    sprintf(text + strlen(text), "%s\n%s", s4d, s4a);
    const char* b = (flags & 0x20000) ? TextRes_GetString(0x4b) : (const char*)0x00649274;
    sprintf(text + strlen(text), "%s%s", b, TextRes_GetString(0x4c));
    s16 y = (count == 1) ? -3 : 0xd0;
    Font_SetText(2, text, 1, -0x140, y);
    Font_SetLayerColour(2, 1, (u8*)0x005F24D4);
}
RE_HOOK(0x0044A4FC, Bridge_SetBriefingText);

SpeechQueue* __cdecl SpeechQueue_Create(s16* ids, f32 gap, u8 volume);   // queue.c

// Start the level briefing speech (sample 0x279 + level at 0x6490bc), volume 0x6e
static void Bridge_StartSpeech(void)
{
    s16 ids[2];
    ids[0] = (s16)(RE_GLOBAL(0x006490BC, u8) + 0x279);
    ids[1] = -1;
    g_BridgeSpeech = SpeechQueue_Create(ids, 0.7f, 0x6e);
    RE_GLOBAL(0x006491A0, u8) = 1;
    RE_GLOBAL(0x00649070, f32) = -10.0f;
}

// 0044a6bc: advance the briefing text glow by dt and react to its events (1 start: begin the speech
// unless running, typing sound; 2 step done: release it; 3 end: stop speech, release it, click;
// 4: click). While no popup is open (0x6491bc), a timer (0x649070) counts down and restarts the
// speech when it passes 0 (not in state 4, no speech running)
void __cdecl Bridge_UpdateBriefing(f32 dt)
{
    switch (FontGlow_Update(RE_GLOBAL(0x00649128, FontGlow*), dt)) {
    case 1:
        if (g_BridgeSpeech == NULL)
            Bridge_StartSpeech();
        RE_GLOBAL(0x005F24E0, u32) = sndFXStart(0x43, 0x32, 0x40);
        break;
    case 2:
        sndFXKeyOff(RE_GLOBAL(0x005F24E0, u32));
        RE_GLOBAL(0x005F24E0, s32) = -1;
        break;
    case 3:
        if (g_BridgeSpeech)
            Scroller_RequestStop((Scroller*)g_BridgeSpeech);
        sndFXKeyOff(RE_GLOBAL(0x005F24E0, u32));
        sndFXStart(0x42, 0x55, 0x40);
        break;
    case 4:
        sndFXStart(0x42, 0x55, 0x40);
        break;
    default:
        break;
    }
    if (RE_GLOBAL(0x006491BC, u8) == 0) {
        f32* timer = (f32*)0x00649070;
        *timer = *timer - dt;
        if (*timer > -5.0f && *timer < 0.0f && RE_GLOBAL(0x006491A0, u8) == 0 && g_BridgeSpeech == NULL &&
            RE_GLOBAL(0x006491B4, u8) != 4)
            Bridge_StartSpeech();
    }
}
RE_HOOK(0x0044A6BC, Bridge_UpdateBriefing);

u32 __cdecl Frontend_NextState(s8 result, s8 lastState, u32 idx);   // main_frontend.c

// 004472c4: build the title line of the level-select screen in one of four 0x30 byte slots
// (0x648218, round robin via 0x6486c8): "<0x49><new marker 0x4b if still unseen><state text>", or
// "<0x49><0x57>" when Frontend_NextState has no next state (0xff). The state text ids are
// 0, 0x4e, 0x50..0x53, 0x4f, 0x54..0x56 for states 0..9.
char* __cdecl Bridge_FormatLevelName(u8 level, u8 variant)
{
    static const u16 stateText[10] = {0, 0x4e, 0x50, 0x51, 0x52, 0x53, 0x4f, 0x54, 0x55, 0x56};
    u8 isNew = 0;
    u8 slot = RE_GLOBAL(0x006486C8, u8);
    u8 st = (u8)Frontend_NextState((s8)level, (s8)variant, RE_GLOBAL(0x006482F0, u8));
    char* buf = (char*)0x00648218 + slot * 0x30;
    u32 flags = RE_GLOBAL(0x0070423C, u32);
    if (st != 0xff) {
        if ((st == 2 || st == 3) && (flags & 0x800))
            isNew = 1;
        if (st == 4 && (flags & 0x10000))
            isNew = 1;
        if (st == 5 && (flags & 0x2000))
            isNew = 1;
        u8 text = (u8)stateText[st];
        const char* marker = isNew ? TextRes_GetString(0x4b) : (const char*)0x006486D4;
        sprintf(buf, "%s%s%s", TextRes_GetString(0x49), marker, TextRes_GetString(text));
    } else {
        sprintf(buf, "%s%s", TextRes_GetString(0x49), TextRes_GetString(0x57));
    }
    RE_GLOBAL(0x006486C8, u8) = (u8)((RE_GLOBAL(0x006486C8, u8) + 1) & 3);
    return (char*)0x00648218 + slot * 0x30;
}
RE_HOOK(0x004472C4, Bridge_FormatLevelName);

#define BR_ASSERT(cond, text, line) FRONTEND_ASSERT(cond, text, "select_level.c", line)
RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));

#define g_ShipImages    RE_ARRAY(0x00649078, u16)         // [9] material per craft icon (HAL_MATERR if missing)
#define g_ShipLayers    RE_ARRAY(0x00648EA0, FontLayer)   // [9] one single-glyph layer per icon
#define g_ShipIconPos   RE_ARRAY(0x00649100, s16)         // [9][2] icon x,y in 640x480 screen pixels
#define g_ShipScaleX    RE_ARRAY(0x005F24E8, f32)         // [9]
#define g_ShipScaleY    RE_ARRAY(0x005F2510, f32)         // [9]
#define g_ShipSlotPos   RE_ARRAY(0x005F2538, s16)         // [8 icons-1][8 slots][x,y] icon layout per count

// 0044a0e4: load the nine craft icon bitmaps "blueprints/<name>" (xwing ... t16, xwing), make a
// material of each and a one-glyph layer (scale from the 005f24e8/005f2510 tables, alpha 0xff)
// in the bridge pool. The icon record is relocated in place and freed again after the material
// was made.
void __cdecl Bridge_LoadCraftIcons(LayerPool* pool)
{
    static const char* const names[9] = {"xwing", "ywing", "awing", "vwing", "speeder",
                                          "falcon", "interceptor", "t16", "xwing"};
    for (u32 i = 0; i < 9; i++) {
        char path[32];
        sprintf(path, "blueprints/%s", names[i]);
        void* data = Data_Load(path);
        BR_ASSERT(data != NULL, "tmp", 0x478);
        HalTexInfo* tex = (HalTexInfo*)((u8*)data + 4);
        Bitmap_Relocate(tex, (s32)tex);
        HalMaterial mat = {};   // the original leaves all but the flags and name uninitialised
        mat.flags = 1;
        mat.scaleU = 1.0f;
        mat.scaleV = 1.0f;
        crt_strcpy(mat.name, tex->name);
        *(u16*)((u8*)tex + 0x2e) = 0x2004;
        g_ShipImages[i] = (u16)hal_MaterialCreateAuto(&mat, tex, 1);
        BR_ASSERT(g_ShipImages[i] != 0xffff, "ShipImages[i] != HAL_MATERR", 0x483);
        FontLayer* l = &g_ShipLayers[i];
        memset(l, 0, sizeof(*l));
        l->materials = &g_ShipImages[i];
        l->unk_0a = 1;
        l->numChars = 1;
        l->scaleX = g_ShipScaleX[i];
        l->scaleY = g_ShipScaleY[i];
        l->flags = 3;
        l->rgba[0] = 0;
        l->rgba[1] = 0;
        l->rgba[2] = 0;
        l->rgba[3] = 0xff;
        LayerPool_Add(pool, l, 10);
        gsys_free(data);
    }
}
RE_HOOK(0x0044A0E4, Bridge_LoadCraftIcons);

#define g_CraftIconTint   RE_ARRAY(0x005F24D8, u32)   // [0] tint of an available craft, [1] of a locked one

// 0044a2f2: lay out the craft icons of a level. Icon i is shown when craft i is selectable
// (mask2: Level_GetCraftMaskBasic) and takes the next slot of the row for that many icons; it is
// tinted by whether the full mask (Level_GetCraftMask) also has it.
void __cdecl Bridge_ShowCraftInfo(LayerPool* pool, u8 level)
{
    u32 mask1 = Level_GetCraftMask(level) & ~0x100u;
    u32 mask2 = Level_GetCraftMaskBasic(level) & ~0x100u;
    s32 count = 0;
    for (u32 i = 0; i < 9; i++)
        if (mask2 & (1u << i))
            count++;
    s32 slot = 0;
    for (u32 i = 0; i < 9; i++) {
        FontLayer* l = &g_ShipLayers[i];
        if (mask2 & (1u << i)) {
            const s16* p = &g_ShipSlotPos[(count - 1) * 16 + slot * 2];
            l->x = (f32)(((double)p[0] / 1.5f - 32.0f) * 640.0f / 512.0f);   // x87: one rounding at the store
            g_ShipIconPos[i * 2] = (s16)(s32)l->x;
            l->y = (f32)(((double)p[1] / 1.1f - 75.0f) * 340.0f / 340.0f);
            g_ShipIconPos[i * 2 + 1] = (s16)(s32)l->y;
            slot++;
        }
        *(u32*)l->rgba = (mask1 & (1u << i)) ? g_CraftIconTint[0] : g_CraftIconTint[1];
        LayerPool_SetVisible(pool, l, (mask2 & (1u << i)) != 0);
    }
}
RE_HOOK(0x0044A2F2, Bridge_ShowCraftInfo);

RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (void* view));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x004482C6, void, __cdecl, Bridge_Update, (void));
RE_FUNC(0x0044953F, void, __cdecl, Bridge_UpdateModels, (f32 dt));
RE_FUNC(0x00448CBB, void, __cdecl, Bridge_UpdateCamera, (void));
RE_FUNC(0x0044A9AA, void, __cdecl, Bridge_SetHighlight, (u8 index, u8 slot, f32 alpha));
f32 __cdecl Frontend_GetFrameDelta(void);
FontLayer* __cdecl LayerPool_BuildDrawList(LayerPool* pool);
void __cdecl Input_PollMenu(void);
void __cdecl Bridge_UpdateGlow(void);
void __cdecl Bridge_UpdateBriefing(f32 dt);
void __cdecl Bridge_CheckExit(void);
u8 __cdecl Fade_Update(u32 unused0, u32 unused1, f32 dt);

#define g_BridgeDt         RE_GLOBAL(0x0064906C, f32)
#define g_BridgeClock      RE_GLOBAL(0x006491CC, f32)   // seconds * 30
#define g_BridgeHlAlpha    RE_GLOBAL(0x00649194, f32)   // 0..1 highlight blend
#define g_BridgeHlRate     RE_GLOBAL(0x006486E0, f32)
#define g_BridgeFadeScale  RE_GLOBAL(0x00649268, f32)
#define g_BridgeResult     RE_GLOBAL(0x0064884C, s32)   // selected level, 0xfffffe = back
#define g_BridgeView       RE_ARRAY(0x00649130, u32)    // HalView: [0] = node list head, [2] = layer draw list

// Push the model node `obj + 0xc` on the front of the view's node list (an inlined macro)
static void Bridge_QueueNode(u32* view, u32 obj)
{
    *(u32*)(obj + 0xc) = view[0];
    if (view[0] != 0)
        *(u32*)(*(u32*)(obj + 0xc) + 4) = obj + 0xc;
    *(u32*)(obj + 0x10) = 0;
    view[0] = obj + 0xc;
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
    FontFade_Update(RE_GLOBAL(0x0064919C, FontFade*), g_BridgeFadeScale, g_BridgeDt);
    FontFade_Update(RE_GLOBAL(0x00648854, FontFade*), g_BridgeFadeScale, g_BridgeDt);
    g_BridgeHlAlpha = g_BridgeHlRate * g_BridgeDt + g_BridgeHlAlpha;
    if (g_BridgeHlAlpha > 1.0f)
        g_BridgeHlAlpha = 1.0f;
    if (g_BridgeHlAlpha < 0.0f)
        g_BridgeHlAlpha = 0.0f;
    Bridge_SetHighlight(RE_GLOBAL(0x006490BC, u8), RE_GLOBAL(0x006491A8, u8), g_BridgeHlAlpha);
    Font_SetLayerAlpha(2, 0, (s8)(s32)(g_BridgeFadeScale * 255.0f));
    Bridge_UpdateModels(g_BridgeDt);
    g_BridgeView[0] = 0;
    Bridge_UpdateCamera();
    Bridge_QueueNode(g_BridgeView, RE_GLOBAL(0x0064924C, u32));
    Bridge_QueueNode(g_BridgeView, RE_GLOBAL(0x0064920C, u32));
    Bridge_QueueNode(g_BridgeView, RE_GLOBAL(0x0064922C, u32));
    Bridge_QueueNode(g_BridgeView, RE_GLOBAL(0x006491EC, u32));
    hal_BeginFrame();
    g_BridgeView[2] = (u32)LayerPool_BuildDrawList(g_BridgePool);
    hal_RenderView(g_BridgeView);
    hal_TerminateFrameDL();
    hal_EndFrame();
    Bridge_CheckExit();
    if (!Fade_Update((u32)g_BridgePool, (u32)g_BridgeView, g_BridgeDt))
        return 0xffffff;
    if (g_BridgeResult == 0xfffffe)
        return 0xfffffe;
    return g_BridgeResult;
}
RE_HOOK(0x00447F9F, Bridge_Run);
