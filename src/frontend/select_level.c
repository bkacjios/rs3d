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
    Fade_Begin(g_BridgePool, (const s32*)RE_ADDR(0x00649130), 24.0f);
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
    Font_SetText(0, (char*)RE_ADDR(0x005F299C), 6, -0x140, 0x72);
    Font_SetText(0, (char*)RE_ADDR(0x005F29A0), 9, -0x140, 0x72);
    Font_CentreLayer(0, 6, 1.0f);
    Font_CentreLayer(0, 9, 1.0f);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 6), 0x19);
    LayerPool_SetPriority(g_BridgePool, Font_GetLayer(0, 9), 0x19);
    Font_SetText(0, (char*)RE_ADDR(0x005F29A4), 4, -0x140, 0x76);
    Font_SetText(0, (char*)RE_ADDR(0x005F29A8), 7, -0x140, 0x76);
    Font_SetText(0, (char*)RE_ADDR(0x005F29AC), 5, -0x140, 0x76);
    Font_SetText(0, (char*)RE_ADDR(0x005F29B0), 8, -0x140, 0x76);
    for (u8 i = 4; i < 10; i++) {
        Font_SetLayerAlpha(0, i, 0);
        Font_SetLayerColour(0, i, (u8*)RE_ADDR(0x005F24D4));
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
    u32 flags = RE_GLOBAL(0x0070423C, u32);
    const char* a = (flags & 0x400) ? TextRes_GetString(0x4b) : (const char*)RE_ADDR(0x00649270);
    sprintf(text, "%s%s", TextRes_GetString(0x48), a);
    const char* s4a = TextRes_GetString(0x4a);
    const char* s4d = TextRes_GetString(0x4d);
    sprintf(text + strlen(text), "%s\n%s", s4d, s4a);
    const char* b = (flags & 0x20000) ? TextRes_GetString(0x4b) : (const char*)RE_ADDR(0x00649274);
    sprintf(text + strlen(text), "%s%s", b, TextRes_GetString(0x4c));
    s16 y = (count == 1) ? -3 : -0x30;
    Font_SetText(2, text, 1, -0x140, y);
    Font_SetLayerColour(2, 1, (u8*)RE_ADDR(0x005F24D4));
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
        f32* timer = (f32*)RE_ADDR(0x00649070);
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
    char* buf = (char*)RE_ADDR(0x00648218) + slot * 0x30;
    u32 flags = RE_GLOBAL(0x0070423C, u32);
    if (st != 0xff) {
        if ((st == 2 || st == 3) && (flags & 0x800))
            isNew = 1;
        if (st == 4 && (flags & 0x10000))
            isNew = 1;
        if (st == 5 && (flags & 0x2000))
            isNew = 1;
        u8 text = (u8)stateText[st];
        const char* marker = isNew ? TextRes_GetString(0x4b) : (const char*)RE_ADDR(0x006486D4);
        sprintf(buf, "%s%s%s", TextRes_GetString(0x49), marker, TextRes_GetString(text));
    } else {
        sprintf(buf, "%s%s", TextRes_GetString(0x49), TextRes_GetString(0x57));
    }
    RE_GLOBAL(0x006486C8, u8) = (u8)((RE_GLOBAL(0x006486C8, u8) + 1) & 3);
    return (char*)RE_ADDR(0x00648218) + slot * 0x30;
}
RE_HOOK(0x004472C4, Bridge_FormatLevelName);

#define BR_ASSERT(cond, text, line) FE_ASSERT(cond, text, "select_level.c", line)
RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));

#define g_ShipImages    RE_ARRAY(0x00649078, u16)         // [9] material per craft icon (HAL_MATERR if missing)
#define g_ShipLayers    RE_ARRAY(0x00648EA0, FontLayer)   // [9] one single-glyph layer per icon
#define g_ShipIconPos   RE_ARRAY(0x00649100, s16)         // [9][2] icon x,y in 640x480 screen pixels
#define g_ShipScaleX    RE_ARRAY(0x005F24E8, f32)         // [9]
#define g_ShipScaleY    RE_ARRAY(0x005F2510, f32)         // [9]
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
#if defined(RE_ENHANCEMENTS) && !defined(RE_V10)
        if (i == 8)
            Bridge_DrawNabooIcon(tex);
#endif
#ifdef RE_FIXES
        HalMaterial mat = {};   // RE_FIXES: zeroed; the original leaves all but the flags and name uninitialised
#else
        HalMaterial mat;        // the callee (reset 1) overwrites flags, scales and unk_0c/unk_10, the rest is only copied
#endif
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
    u32 mask1 = BR_CRAFT_MASK(Level_GetCraftMask(level));
    u32 mask2 = BR_CRAFT_MASK(Level_GetCraftMaskBasic(level));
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

RE_FUNC(0x00568550, void, __thiscall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x005685F0, void, __thiscall, hal_MtxPreScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x005690D0, void, __fastcall, hal_MtxMulQuat, (HalMatrix* m, const f32* q));   // fastcall: q in edx
RE_FUNC(0x00568870, void, __thiscall, hal_MtxRotateZ, (HalMatrix* m, f32 deg));

// 00447483: build the matrices (at +0x1c) of two bridge models from their transform records `ta`/`tb`
// (a, b = the models, c, d = their records): optional -origin translation (flag 1), pre-scale (2),
// quaternion (4), then the roll about Z (negated for the second one) and the position (flag 8 adds
// +0x78 offsets to the origin)
void __cdecl Bridge_ApplyTransform(u8* a, u8* b, u8* ta, u8* tb, f32 roll)
{
    if (a == NULL || b == NULL)
        return;
    for (u16 i = 0; i < 2; i++) {
        HalMatrix* m = (HalMatrix*)((i == 0 ? a : b) + 0x1c);
        u8* t = i == 0 ? ta : tb;
        u32 flags;
        hal_MtxIdentity(m);
        flags = *(u32*)(t + 0x4c);
        if (flags & 1)
            hal_MtxAddTranslation(m, -*(f32*)(t + 0x50), -*(f32*)(t + 0x54), -*(f32*)(t + 0x58));
        if (*(u32*)(t + 0x4c) & 2)
            hal_MtxPreScale(m, *(f32*)(t + 0x5c), *(f32*)(t + 0x60), *(f32*)(t + 0x64));
        if (*(u32*)(t + 0x4c) & 4)
            hal_MtxMulQuat(m, (const f32*)(t + 0x68));
        hal_MtxRotateZ(m, i == 0 ? roll : -roll);
        if ((*(u32*)(t + 0x4c) & 8) && (*(u32*)(t + 0x4c) & 1)) {
            hal_MtxAddTranslation(m, *(f32*)(t + 0x78) + *(f32*)(t + 0x50), *(f32*)(t + 0x7c) + *(f32*)(t + 0x54),
                                  *(f32*)(t + 0x80) + *(f32*)(t + 0x58));
        } else if ((*(u32*)(t + 0x4c) & 8) && !(*(u32*)(t + 0x4c) & 1)) {
            hal_MtxAddTranslation(m, *(f32*)(t + 0x78), *(f32*)(t + 0x7c), *(f32*)(t + 0x80));
        } else if (*(u32*)(t + 0x4c) & 1) {
            hal_MtxAddTranslation(m, *(f32*)(t + 0x50), *(f32*)(t + 0x54), *(f32*)(t + 0x58));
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

#define BR_REC(i, off, T)   (*(T*)(RE_ADDR(0x006486E8) + (u32)(i) * 0x58 + (off)))   // 4 linked records of 0x58 bytes
#define BR_OBJ(i, off, T)   (*(T*)(RE_ADDR(0x006491E8) + (u32)(i) * 0x20 + (off)))   // 4 level objects: name, inst, actor, ...
#define BR_W32(addr, v)     (RE_AT(addr, u32) = (v))
#define BR_W8(addr, v)      (RE_AT(addr, u8) = (v))

// 00447680: set up the bridge: pick the first level of `firstMask` as the current one, init the sound,
// the node records and per-screen constants, load frontend/bridge (L3d actors and the four models
// +bridge -console -steps -lights), fonts/text, the level backdrop and craft icons. Constants are
// written as raw words (floats in the comments).
void __cdecl Bridge_Init(u8 curLevel, u32 firstMask, u32 lastMask)
{
    RE_GLOBAL(0x006491A4, u32) = lastMask;
    if ((firstMask & lastMask) == 0)
        firstMask = 1;
    RE_GLOBAL(0x006490BC, u8) = 0xff;
    for (u32 i = 0; i < 0x13; i++) {
        if (firstMask & (1u << i)) {
            RE_GLOBAL(0x006490BC, u8) = (u8)i;
            RE_GLOBAL(0x00649050, u8) = RE_GLOBAL(0x006490BC, u8);
            RE_GLOBAL(0x006491A8, u8) = RE_GLOBAL(0x00649050, u8);
            break;
        }
    }
    if (RE_GLOBAL(0x006490BC, u8) == 0xff)
        gsys_AssertFail("curr_level != 0xff", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0xe3);
    BR_W8(RE_ADDR(0x00649054), 0);
    BR_W32(RE_ADDR(0x0064884C), 0xffffff);
    BR_W8(RE_ADDR(0x00648850), 0);
    BR_W8(RE_ADDR(0x006491C8), 0);
    BR_W8(RE_ADDR(0x006491E0), 0);
    BR_W32(RE_ADDR(0x0064926C), 0x3f800000);
    BR_W8(RE_ADDR(0x00649190), 0);
    BR_W32(RE_ADDR(0x00649070), 0x40000000);
    BR_W32(RE_ADDR(0x00649194), 0);
    BR_W32(RE_ADDR(0x006486E0), 0);
    Speech_Init(0, RE_GLOBAL(0x00704252, u8));
    BR_W32(RE_ADDR(0x006491C0), 0);
    BR_W8(RE_ADDR(0x006491A0), 0);
    Audio_PushGroup(3);
    Audio_LoadSong(RE_GLOBAL(0x00704FF0, u32), 5);
    sndVolume(0x74, 0, 0xfd);
    sndVolume(0x7f, 0, 0xfe);
    RE_GLOBAL(0x00649124, u32) = sndSeqPlay(3, 5, Audio_GetSongData(5), NULL);
    RE_GLOBAL(0x00649060, u32) = sndFXStart(0x2b, 0x3c, 0x40);
    RE_GLOBAL(0x00649068, u8) = curLevel;
    BR_W32(RE_ADDR(0x00704FE4), 0);
    BR_W32(RE_ADDR(0x006491B0), 0);
    RE_GLOBAL(0x006491CC, u32) = RE_GLOBAL(0x006491B0, u32);
    BR_W32(RE_ADDR(0x00649134), RE_ADDR(0x006486E8));
    BR_W32(RE_ADDR(0x00649138), 0);
    BR_W32(RE_ADDR(0x0064913C), 0);
    BR_W32(RE_ADDR(0x00649140), 0x280);
    BR_W32(RE_ADDR(0x00649144), 0x154);
    BR_W32(RE_ADDR(0x00649148), 0x140);
    BR_W32(RE_ADDR(0x0064914C), 0xaa);
    BR_W32(RE_ADDR(0x00649150), 0x42340000);   // 45.0
    BR_W32(RE_ADDR(0x00649154), 0x3df00000);   // 0.1171875
    BR_W32(RE_ADDR(0x00649158), 0x42c35000);   // 97.65625
    hal_MtxIdentity((HalMatrix*)RE_ADDR(0x0064915C));
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagB(1);
    hal_SetBorderFlagC(0);
    g_BridgePool = LayerPool_Create(0x40);
    for (u32 i = 0; i < 4; i++) {
        BR_REC(i, 4, u32) = i > 0 ? RE_ADDR(0x006486E8) + (i - 1) * 0x58 : 0;
        BR_REC(i, 0, u32) = i < 3 ? RE_ADDR(0x006486E8) + (i + 1) * 0x58 : 0;
        BR_REC(i, 8, u8) = 1;
        BR_REC(i, 0xc, u32) = 0;
        BR_REC(i, 0x10, u32) = 0;
        BR_REC(i, 0x14, u32) = 0;
        BR_REC(i, 0x18, u32) = 0;
        BR_REC(i, 0x1c, u32) = 0x3f800000;
        BR_REC(i, 0x20, u32) = 0;
        BR_REC(i, 0x24, u32) = 0x3e99999a;   // 0.3
        BR_REC(i, 0x28, u32) = 0x3e99999a;
        BR_REC(i, 0x2c, u32) = 0x3e99999a;
        BR_REC(i, 0x30, u32) = 0;
        BR_REC(i, 0x34, u32) = 0x3f800000;
    }
    BR_W8(RE_ADDR(0x00648748), 0);
    BR_W32(RE_ADDR(0x00648764), 0x3dcccccd);   // 0.1
    BR_W32(RE_ADDR(0x00648768), 0x3dcccccd);
    BR_W32(RE_ADDR(0x0064876C), 0x3dcccccd);
    BR_W8(RE_ADDR(0x006487A0), 2);
    BR_W32(RE_ADDR(0x006487BC), 0x3f800000);
    BR_W32(RE_ADDR(0x006487C0), 0x3f800000);
    BR_W32(RE_ADDR(0x006487C4), 0x3fe66666);   // 1.8
    BR_W32(RE_ADDR(0x006487A4), 0);
    BR_W32(RE_ADDR(0x006487A8), 0xc1000000);   // -8.0
    BR_W32(RE_ADDR(0x006487AC), 0);
    BR_W32(RE_ADDR(0x006487C8), 0x425c0000);   // 55.0
    BR_W8(RE_ADDR(0x006487F8), 2);
    BR_W32(RE_ADDR(0x00648814), 0x3f4ccccd);   // 0.8
    BR_W32(RE_ADDR(0x00648818), 0x3f4ccccd);
    BR_W32(RE_ADDR(0x0064881C), 0x3f4ccccd);
    BR_W32(RE_ADDR(0x006487FC), 0);
    BR_W32(RE_ADDR(0x00648800), 0);
    BR_W32(RE_ADDR(0x00648804), 0);
    BR_W32(RE_ADDR(0x00648820), 0x437a0000);   // 250.0
    void* level = L3d_Load("frontend/bridge");
    RE_GLOBAL(0x006490C0, void*) = level;
    if (RE_GLOBAL(0x006490C0, void*) == NULL)
        gsys_AssertFail("bridge_level != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x12e);
    u32 n = 0;
    BR_OBJ(n, 0, const char*) = "+bridge";
    n++;
    BR_OBJ(n, 0, const char*) = "-console";
    n++;
    BR_OBJ(n, 0, const char*) = "-steps";
    n++;
    BR_OBJ(n, 0, const char*) = "-lights";
    n++;
    if (n != 4)
        gsys_AssertFail("i == FRONT_MAX_OBJ", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x136);
    Model_InitSystem();
    Model_LoadPackage("frontend/bridge/bridge", NULL, 0, 0);
    for (u32 i = 0; i < 4; i++) {
        BR_OBJ(i, 4, u8*) = Model_CreateInst(Hangar_ParseLabel(BR_OBJ(i, 0, const char*)));
        if (BR_OBJ(i, 4, u8*) == NULL)
            gsys_AssertFail("level_objs[i].Inst != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x13d);
        hal_MtxIdentity((HalMatrix*)(BR_OBJ(i, 4, u8*) + 0x28));
        Model_SetDrawFlags(BR_OBJ(i, 4, u8*), NULL, 0x14800000, 0);
        BR_OBJ(i, 8, u8*) = Actor_FindIn(RE_GLOBAL(0x006490C0, void*), BR_OBJ(i, 0, const char*) + 1);
        u8* g = BR_OBJ(i, 8, u8*);
        if (g == NULL)
            gsys_AssertFail("g != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_level.c", 0x145);
        memcpy(&BR_OBJ(i, 0xc, u8), g + 0x10, 12);
        BR_OBJ(i, 0x18, u8*) = g + 0x1c;
        BR_OBJ(i, 0x1c, u32) = *(u32*)(g + 0x28);
    }
    Model_SetDrawFlags(BR_OBJ(0, 4, u8*), NULL, 0x40000, 0);
    Font_LoadEffectMaterials(0);
    Font_Load(g_BridgePool, 0, 10, 0x80);
    Font_Load(g_BridgePool, 2, 2, 0x80);
    Font_Load(g_BridgePool, 6, 1, 0x200);
    Font_SetLayoutMode(2, 0x280, 0);
    Font_AddLayersToPool(0, 0xa);
    Font_AddLayersToPool(2, 0xa);
    Font_AddLayersToPool(6, 0x14);
    Font_SetLayerColour(0, 0, (u8*)RE_ADDR(0x005F24D4));
    Font_SetLayerColour(0, 1, (u8*)RE_ADDR(0x005F24D4));
    Font_SetLayerColour(0, 2, (u8*)RE_ADDR(0x005F24D0));
    Font_SetLayerColour(0, 3, (u8*)RE_ADDR(0x005F24D0));
    Bridge_SetBriefingText(0);
    RE_GLOBAL(0x0064919C, FontFade*) = FontFade_Create(0, TextRes_GetString(RE_GLOBAL(0x006490BC, u8)), 0x10, 0, -320, 0x75);
    RE_GLOBAL(0x00648854, FontFade*) = FontFade_Create(0, TextRes_GetString(0x39), 0x10, 2, -320, -163);
    Font_SetLayerColour(0, 2, (u8*)RE_ADDR(0x005F24D4));
    Font_SetText(2, TextRes_GetString(0x37), 0, -320, 0x97);
    Font_SetLayerColour(6, 0, (u8*)RE_ADDR(0x005F24D8));
    RE_GLOBAL(0x00649128, FontGlow*) = FontGlow_Create(6, 0x3c, 0, -212, -95, 0x96, 1.35f);
    char name[0x24];
    sprintf(name, "level%d", RE_GLOBAL(0x006490BC, u8));
    RE_GLOBAL(0x0064905C, Backdrop*) = Backdrop_Load(name, 2, 0x40, 0x14, (void*)4, RE_GLOBAL(0x00704FF0, u32));
    RE_GLOBAL(0x00648E98, FontLayer*) = Backdrop_GetLayer(RE_GLOBAL(0x0064905C, Backdrop*));
    RE_GLOBAL(0x00648E98, FontLayer*)->flags |= 0x9000003;
    RE_GLOBAL(0x006486E4, u32) = RE_ADDR(0x006490C8);
    memcpy((void*)RE_ADDR(0x006490C8), RE_GLOBAL(0x00648E98, FontLayer*), sizeof(FontLayer));
    Bridge_UpdateIcons();
    Bridge_LoadCraftIcons(g_BridgePool);
    Bridge_InitFonts();
    LayerPool_Add(g_BridgePool, RE_GLOBAL(0x00648E98, FontLayer*), 0xa);
    LayerPool_Add(g_BridgePool, RE_GLOBAL(0x006486E4, FontLayer*), 0xa);
    LayerPool_SetVisible(g_BridgePool, RE_GLOBAL(0x00648E98, FontLayer*), 1);
    LayerPool_SetVisible(g_BridgePool, RE_GLOBAL(0x006486E4, FontLayer*), 1);
    Bridge_ShowCraftInfo(g_BridgePool, RE_GLOBAL(0x006490BC, u8));
    Frontend_NoOp1();
    BR_W8(RE_ADDR(0x006491BC), 0);
    BR_W8(RE_ADDR(0x006491B4), 0);
}
RE_HOOK(0x00447680, Bridge_Init);

RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));
u16 __cdecl Font_GetAlphaMaterial(u16 fontId, s8 ch);   // fonts.c
// Forces a value through a 32-bit store, like the original's float locals, so x87 excess precision
// cannot leak into later arithmetic.
static inline f32 F32(double v)
{
    volatile f32 r = (f32)v;
    return r;
}
#define g_BridgeTitleFade RE_GLOBAL(0x0064919C, FontFade*)
#define g_BridgeUnlockMask RE_GLOBAL(0x006491A4, u32)
#define g_LevelMedalTable  RE_ARRAY(0x0070494C, u8)       // per level: 0 or medal grade (material = grade + 1)

// font 0 layer base+2 holds the two level pick marks "XX", base and base+1 the "{" "}" arrows
// (base 4 for the front text of the fade, 7 for the back one). The marks sit around the text
// run `text`; the arrows pulse with sin(clock / 9) when their flag is set.
static void Bridge_PlaceHighlight(FontLayer* text, u16 base, u8 markIndex, u8 arrowL, u8 arrowR, f32 alpha)
{
    s16 left = (s16)(text->offsets[0] - 0x22);
    s16 right = (s16)(text->offsets[text->numChars * 2 - 2] + 0x1c);
    FontLayer* l = Font_GetLayer(0, base);
    l->offsets[0] = (s16)(left + 2);
    l = Font_GetLayer(0, base + 1);
    l->offsets[0] = (s16)(right - 2);
    FontLayer* mark = Font_GetLayer(0, base + 2);
    u16 mat = g_LevelMedalTable[markIndex] ? (u16)Font_GetAlphaMaterial(0, (s8)(g_LevelMedalTable[markIndex] + 1)) : 0xffff;
    mark->materials[1] = mat;
    mark->materials[0] = mat;
    mark->offsets[0] = (s16)(left - 2);
    mark->offsets[2] = (s16)(right - 7);
    s32 v = text->rgba[3];
    if (v > 0xfe)
        v = 0xfe;
    u8 a = (u8)(s32)((double)v * (double)alpha);
    Font_SetLayerAlpha(0, base + 2, (s8)a);
    LayerPool_SetVisible(g_BridgePool, mark, mark->materials[0] != 0xffff);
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

// one of the 7 level-select icon quads (0xe4 bytes at 0x648858): a HalObject at +0x4c, a vertex
// block at +0x90 (one primitive of 3 indices, a colour per corner at +0xb4) and the corner
// positions at +0xc0
typedef struct BridgeIcon {
    u32  node[4];           // +0x00 list links, cleared
    u32  objPtr;            // +0x10 -> +0x4c
    u32  unk_14;
    u8   pad_18[0x34];
    u32  obj[17];           // +0x4c HalObject head
    u32  vtx[2];            // +0x90
    u32  prim;              // +0x98 -> +0xa0
    u32  primCount;         // +0x9c
    u32  primFlags;         // +0xa0
    u32  unk_a4;
    u32  unk_a8;
    u16  index[3];          // +0xac
    u16  pad_b2;
    u8   colour[3][4];      // +0xb4 RGBA per corner
    f32  pos[9];            // +0xc0 3 corner positions
} BridgeIcon;
_Static_assert(sizeof(BridgeIcon) == 0xe4, "BridgeIcon");

// 00449d5d (misnamed UpdateIcons): initialise the 7 icon quads: pointers/flags reset, a gold colour
// set for the first icon, white/blue for 1-3 and dark blue for the rest, and the same triangle
void __cdecl Bridge_UpdateIcons(void)
{
    for (u32 i = 0; i < 7; i++) {
        BridgeIcon* ic = (BridgeIcon*)(RE_ADDR(0x00648858) + i * 0xe4);
        ic->node[3] = 0;
        ic->node[2] = 0;
        ic->node[1] = 0;
        ic->node[0] = 0;
        ic->objPtr = (u32)&ic->obj[0];
        ic->unk_14 = 0;
        ic->obj[1] = 0;
        ic->obj[0] = 0;
        ic->obj[2] = 0;
        ic->obj[3] = 0x9000009;
        ic->obj[7] = 0;
        ic->obj[4] = 0;
        ic->obj[5] = 3;
        ic->obj[6] = 0;
        ic->obj[8] = (u32)&ic->vtx[0];
        ic->obj[9] = (u32)&ic->pos[0];
        ic->obj[10] = 0;
        hal_ClearObjectViewFlags(&ic->obj[0]);
        ic->vtx[1] = 0;
        ic->vtx[0] = 0;
        ic->prim = (u32)&ic->primFlags;
        ic->primCount = 1;
        ic->primFlags = 0x10;
        ic->unk_a4 = 0x80c5000;
        ic->unk_a8 = 0;
        ic->primFlags |= 0x82;
        ic->unk_a8 = 0;
        for (u32 k = 0; k < 3; k++)
            ic->index[k] = (u16)k;
        static const u8 gold[3][4] = {{0xb4, 0xb4, 0xf5, 0}, {0xb4, 0xb4, 0xf5, 0}, {0, 0, 0xa0, 0}};
        static const u8 white[3][4] = {{0xff, 0xff, 0xff, 0}, {0xff, 0xff, 0xff, 0}, {0x50, 0x50, 0xff, 0xc8}};
        static const u8 dark[3][4] = {{0, 0, 0x37, 0}, {0, 0, 0x37, 0}, {0x1e, 0x1e, 0xe1, 0x9b}};
        memcpy(ic->colour, i == 0 ? gold : i < 4 ? white : dark, 12);
        ic->pos[0] = 1.0f;
        ic->pos[1] = -2.0f;
        ic->pos[2] = 0.0f;
        ic->pos[3] = -1.0f;
        ic->pos[4] = -2.0f;
        ic->pos[5] = 0.0f;
        ic->pos[6] = 0.0f;
        ic->pos[7] = 0.0f;
        ic->pos[8] = 0.0f;
    }
}
RE_HOOK(0x00449D5D, Bridge_UpdateIcons);

RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568790, void, __thiscall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568B20, void, __fastcall, hal_VecCross, (HalVec3* out, HalVec3* a, HalVec3* b));
RE_FUNC(0x00568C50, void, __fastcall, hal_QuatFromAxisAngle, (HalQuat* q, HalVec3* axis, f32 deg));
RE_FUNC(0x0059DCB0, int, __cdecl, crt_rand, (void));
f32 __cdecl Math_SmoothStep(f32 t);   // math_utility.c

#define g_BridgeIcons      ((BridgeIcon*)RE_ADDR(0x00648858))
#define g_BridgeIntro      RE_GLOBAL(0x00648848, f32)   // 0..1 transition
#define g_BridgeYaw        RE_GLOBAL(0x006486DC, f32)
#define g_BridgePulse      RE_GLOBAL(0x006491B0, f32)

// put icon i on the front of the view's node list and flag it visible (an inlined macro)
static void Bridge_QueueIcon(u32 i)
{
    BridgeIcon* ic = &g_BridgeIcons[i];
    ic->obj[3] |= 0x20;
    ic->node[0] = g_BridgeView[0];
    if (g_BridgeView[0] != 0)
        *(u32*)(ic->node[0] + 4) = (u32)ic;
    ic->node[1] = 0;
    g_BridgeView[0] = (u32)ic;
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

    hal_MtxSetScale((HalMatrix*)RE_ADDR(0x00648874), Math_SmoothStep(g_BridgeIntro) * 11.0f + 1.0f, 4.0f, 8.0f);
    hal_MtxRotateY((HalMatrix*)RE_ADDR(0x00648874), g_BridgeYaw);
    hal_MtxAddTranslation((HalMatrix*)RE_ADDR(0x00648874), 0.0f, 5.8f, 0.0f);
    g_BridgeIcons[0].colour[2][3] = (u8)(s32)(crt_sin((double)g_BridgePulse / (double)8.0f) * 100.0 + 155.0);
    Bridge_QueueIcon(0);
    for (u8 i = 1; i < 4; i++) {
        HalMatrix* m = (HalMatrix*)(RE_ADDR(0x00648874) + i * 0xe4);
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
        HalMatrix* m = (HalMatrix*)(RE_ADDR(0x00648874) + i * 0xe4);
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

#define g_BridgeStateA     RE_GLOBAL(0x006491B4, u8)    // 2/3 normal, 4 leaving
#define g_BridgePopup      RE_GLOBAL(0x006491BC, u8)
#define g_BridgeFlicker    RE_GLOBAL(0x00649198, f32)   // countdown for the flicker of the title card
#define g_BridgeFadeT      RE_GLOBAL(0x006491D0, f32)
#define g_BridgeFlash      RE_GLOBAL(0x0064926C, f32)
#define g_BridgeCardA      RE_GLOBAL(0x00648E98, FontLayer*)
#define g_BridgeCardB      RE_GLOBAL(0x006486E4, FontLayer*)
#define g_BridgeCraftLayers ((FontLayer*)RE_ADDR(0x00648EA0))    // 9 layers (craft names)
#define g_BridgeCraftXY    RE_ARRAY(0x00649100, s16)    // 9 (x, y) pairs
#define g_BridgeScaleX     RE_ARRAY(0x005F24E8, f32)
#define g_BridgeScaleY     RE_ARRAY(0x005F2510, f32)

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
    RE_GLOBAL(0x006487BC, f32) = F32((double)pulse * (double)0.25f);
    RE_GLOBAL(0x006487C0, f32) = F32((double)pulse * (double)0.4f);
    RE_GLOBAL(0x006487C4, f32) = pulse;
    RE_GLOBAL(0x00648800, u32) = RE_GLOBAL(0x006490FC, u32);
    if (g_BridgePopup == 2 || g_BridgeStateA == 4) {
        Model_SetDrawFlags(RE_GLOBAL(0x006491EC, void*), NULL, 0, 0x20);
        Model_SetDrawFlags(RE_GLOBAL(0x0064920C, void*), NULL, 0, 0x20);
        Model_SetDrawFlags(RE_GLOBAL(0x0064922C, void*), NULL, 0, 0x20);
        Model_SetDrawFlags(RE_GLOBAL(0x0064924C, void*), NULL, 0, 0x20);
    } else {
        Model_SetDrawFlags(RE_GLOBAL(0x006491EC, void*), NULL, 0x20, 0x100000);
        Model_SetDrawFlags(RE_GLOBAL(0x0064920C, void*), NULL, 0x20, 0x100000);
        Model_SetDrawFlags(RE_GLOBAL(0x0064922C, void*), NULL, 0x20, 0x100000);
        Model_SetDrawFlags(RE_GLOBAL(0x0064924C, void*), NULL, 0x20, 0x100000);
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
    if (RE_GLOBAL(0x00649054, u8) == 1) {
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
    g_BridgeCardA->rgba[3] = (u8)(s32)((double)Math_SmoothStep(g_BridgeFlash) * (double)ia * (double)fadeT);
    f32 ib = F32((double)g_BridgeCardB->rgba[3] * (double)g_BridgeIntro);
    g_BridgeCardB->rgba[3] = (u8)(s32)((double)Math_SmoothStep(g_BridgeFlash) * (double)ib * (double)fadeT);
    f32 hl;
    if (RE_GLOBAL(0x00649054, u8) != 1) {
        hl = 0.0f;
    } else {
        hl = F32((double)245.0f * (double)g_BridgeIntro * (double)g_BridgeFlash);
        if (g_BridgeFlicker < 0.0f)
            hl = F32((double)(crt_rand() % 0x3f + 0x50) * (double)g_BridgeIntro);
    }
    for (u32 i = 0; i < 9; i++) {
        if ((BR_CRAFT_MASK(Level_GetCraftMaskBasic(RE_GLOBAL(0x006490BC, u8))) & (1u << i)) == 0)
            continue;
        FontLayer* l = &g_BridgeCraftLayers[i];
        l->rgba[3] = (u8)(s32)hl;
        l->scaleX = F32((double)sx * (double)g_BridgeScaleX[i]);
        l->scaleY = F32((double)sy * (double)g_BridgeScaleY[i]);
        l->x = F32((double)g_BridgeCraftXY[i * 2] - (((double)l->scaleX * (double)64.0f - (double)64.0f) / (double)2.0f));
        l->y = F32((double)g_BridgeCraftXY[i * 2 + 1] - (((double)l->scaleY * (double)64.0f - (double)64.0f) / (double)2.0f));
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
    double dw = ((double)g_BridgeFlash - (double)0.3f) * (double)1.4285715f;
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

#define g_BridgeSel        RE_GLOBAL(0x006490BC, u8)    // highlighted level
#define g_BridgeShown      RE_GLOBAL(0x00649050, u8)    // level whose backdrop/craft info is shown (0xff none)
#define g_BridgePlayer     RE_GLOBAL(0x00649068, u8)
#define g_BridgeVoice      RE_GLOBAL(0x005F24E0, u32)   // briefing voice handle, -1 none
#define g_BridgeGlowText   RE_GLOBAL(0x00649128, FontGlow*)
#define g_BridgeStatus     RE_GLOBAL(0x00648854, FontFade*)
#define g_BridgeTransT     RE_GLOBAL(0x006491C4, f32)   // 0..1 popup transition
#define g_BridgeIntroT     RE_GLOBAL(0x006491DC, f32)   // seconds since the bridge opened
#define g_BridgeTextOn     RE_GLOBAL(0x00648850, u8)    // briefing glow text active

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
        if (g_BridgeShown != g_BridgeSel) {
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
            if (RE_GLOBAL(0x006491D8, u8) == 1) {
                if (!Fade_IsActive())
                    Bridge_FadeMusic();
                g_BridgeStateA = 4;
                g_BridgeResult = g_BridgeSel;
            } else {
                RE_GLOBAL(0x006490B8, u8) = 0;
                g_BridgePopup = 2;
                g_BridgeShown = g_BridgeSel;
                if (RE_GLOBAL(0x006491AC, u8) == 0) {
                    sprintf((char*)RE_ADDR(0x00649090), "level%d", g_BridgeShown);
                    Backdrop_ReloadMasked(RE_GLOBAL(0x0064905C, Backdrop*), (char*)RE_ADDR(0x00649090));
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
        if (Frontend_ClearByte(&scratch) != 0 || RE_GLOBAL(0x006491AC, u8) != 0) {
#ifdef RE_V10
            if (RE_GLOBAL(0x006491AC, u8) == 0)
                Bridge_ShowCraftInfo(g_BridgePool, g_BridgeShown);
#endif
            u32 vid = sndFXStart(0x2c, 0x51, 0x40);
            sndFXPitchBend(vid, 0x3000);
            g_BridgeTransT = 0.0f;
            RE_GLOBAL(0x006491AC, u8) = 0;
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
        if (RE_GLOBAL(0x00649064, u8) == 1) {
            RE_GLOBAL(0x006490FC, f32) = F32((double)Math_SmoothStep(g_BridgeTransT) * (double)-300.0f);
            g_BridgeFadeScale = s;
            RE_GLOBAL(0x006491B8, f32) = F32(((double)1.0f - (double)s) * (double)-8.0f + (double)s * (double)-1.6f);
            RE_GLOBAL(0x006490F8, f32) = F32(((double)1.0f - (double)s) * (double)-6.1f + (double)s * (double)-3.6f);
            RE_GLOBAL(0x0064918C, f32) = F32(((double)1.0f - (double)s) * (double)-43.0f + (double)s * (double)-36.5f);
        }
        if (g_BridgeTransT == 1.0f) {
            if (RE_GLOBAL(0x00649064, u8) == 1) {
                RE_GLOBAL(0x00648798, u32) = 0;
                Model_SetDrawFlags(RE_GLOBAL(0x0064922C, void*), NULL, 0x20000000, 0);
                Model_SetDrawFlags(RE_GLOBAL(0x0064924C, void*), NULL, 0x20000000, 0);
                Particle_UncacheModel(RE_GLOBAL(0x0064922C, void*));
                Particle_UncacheModel(RE_GLOBAL(0x0064924C, void*));
                hal_IsRenderReady();
                RE_GLOBAL(0x00649064, u8) = 0;
            }
            g_BridgeTransT = 0.0f;
            g_BridgeStateA = RE_GLOBAL(0x00649054, u8) != 1 ? 2 : 3;
            RE_GLOBAL(0x006491A0, u8) = 0;
            g_BridgePopup = 0;
        }
        break;
    }
    }
    // any key on the level list while idle starts the glow text of the briefing
    if ((g_BridgeStateA == 2 || g_BridgeStateA == 3) && g_BridgePopup == 0 && RE_GLOBAL(0x006491E0, s8) == 0 &&
        ((Input_GetMenuKeys(g_BridgePlayer) & 0xf) != 0 || RE_GLOBAL(0x006491D4, u8) != 0)) {
        RE_GLOBAL(0x006491D4, u8) = 0;
        if (g_BridgeTextOn == 0) {
            if (FontGlow_IsIdle(g_BridgeGlowText)) {
                g_BridgeTextOn = 1;
                Font_SetLayoutMode(5, 0, 0x1a8);
                FontGlow_Start(g_BridgeGlowText, TextRes_GetString(g_BridgeSel + 0x21), 8);
                Font_SetLayoutMode(2, 0x280, 0);
                RE_GLOBAL(0x006491E0, s8) = -1;
            }
        } else {
            Bridge_StopGlowText();
            RE_GLOBAL(0x006491C8, u8) = 1;
            RE_GLOBAL(0x006491A0, u8) = 1;
            RE_GLOBAL(0x00649070, f32) = -10.0f;
        }
    }
    switch (g_BridgeStateA) {
    case 0:
        g_BridgeIntroT = 0.0f;
        RE_GLOBAL(0x00649058, f32) = 0.0f;
        RE_GLOBAL(0x006490FC, f32) = 0.0f;
        RE_GLOBAL(0x00649064, u8) = 1;
        RE_GLOBAL(0x006491D8, u8) = 0;
        g_BridgeIntro = 0.0f;
        RE_GLOBAL(0x00648E94, u32) = 0;
        g_BridgeFadeScale = 0.0f;
        g_BridgeFlicker = 5.0f;
        RE_GLOBAL(0x006491B8, f32) = -8.0f;
        RE_GLOBAL(0x006490F8, f32) = -6.1f;
        RE_GLOBAL(0x0064918C, f32) = -43.0f;
        g_BridgeStateA = 1;
        RE_GLOBAL(0x006491AC, u8) = 0;
        RE_GLOBAL(0x006491D4, u8) = 0;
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
        RE_GLOBAL(0x00649058, f32) = F32(sp);
        if (!(sp < (double)0.3f))
            RE_GLOBAL(0x00649058, f32) = 0.3f;
        if ((Input_GetMenuKeys(g_BridgePlayer) & 0x800200) != 0) {
            RE_GLOBAL(0x006491A8, u8) = g_BridgeSel;
            if (g_BridgeSel > 0)
                g_BridgeSel--;
        } else if ((Input_GetMenuKeys(g_BridgePlayer) & 0x400100) != 0) {
            RE_GLOBAL(0x006491A8, u8) = g_BridgeSel;
            if ((1u << ((g_BridgeSel + 1) & 31)) & g_BridgeUnlockMask)
                g_BridgeSel++;
        } else {
            if ((Input_GetMenuKeys(g_BridgePlayer) & 0x9000) != 0 && !FontFade_IsBusy(g_BridgeStatus) && g_BridgePopup == 0) {
                if (g_BridgeTextOn != 0) {
                    Bridge_StopGlowText();
                    g_BridgeTextOn = 0;
                    RE_GLOBAL(0x006491C8, u8) = 1;
                }
                sndFXStart(0x18, 0x5f, 0x40);
                FontFade_SetText(g_BridgeStatus, TextRes_GetString(0x3a));
                Bridge_SetBriefingText(g_BridgeSel);
#ifndef RE_V10
                Bridge_ShowCraftInfo(g_BridgePool, g_BridgeSel);
#endif
                g_BridgeHlRate = -1.0f;
                g_BridgeStateA = 3;
                RE_GLOBAL(0x00649054, u8) = 1;
            }
            break;
        }
        if (RE_GLOBAL(0x006491A8, u8) != g_BridgeSel) {
            sndFXStart(0x17, 0x64, 0x40);
            FontFade_SetText(g_BridgeTitleFade, TextRes_GetString(g_BridgeSel));
            if (g_BridgeSpeech)
                Scroller_RequestStop((Scroller*)g_BridgeSpeech);
            RE_GLOBAL(0x00649070, f32) = 1.0f;
            if (g_BridgeTextOn != 0) {
                Bridge_StopGlowText();
                g_BridgeTextOn = 0;
                RE_GLOBAL(0x006491C8, u8) = 1;
                RE_GLOBAL(0x006491D4, u8) = 1;
            }
        }
        break;
    }
    case 3:
        if ((Input_GetMenuKeys(g_BridgePlayer) & 0x9000) != 0 && !FontFade_IsBusy(g_BridgeStatus) &&
            RE_GLOBAL(0x006491D8, u8) == 0) {
            if (g_BridgeTextOn != 0) {
                Bridge_StopGlowText();
                g_BridgeTextOn = 0;
                RE_GLOBAL(0x006491C8, u8) = 1;
            }
            sndFXStart(0x18, 0x5f, 0x40);
            sndSeqVolume(0, 1000, RE_GLOBAL(0x00649124, u32), 1);
            sndVolume(0, 1000, 0xfe);
            RE_GLOBAL(0x006491D8, u8) = 1;
            RE_GLOBAL(0x006491AC, u8) = 1;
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
    hal_MtxRotateX(&view, RE_GLOBAL(0x006491B8, f32));
    double z = (double)RE_GLOBAL(0x0064918C, f32);
    f32 bob = F32(crt_sin((double)g_BridgeClock / (double)10.0f) * (double)RE_GLOBAL(0x00649058, f32) * (double)0.1f + z + (double)0.2f);
    hal_MtxAddTranslation(&view, 0.0f, RE_GLOBAL(0x006490F8, f32), bob);
    hal_MtxRotateY(&view, g_BridgeYaw);
    hal_MtxInverse((HalMatrix*)RE_ADDR(0x0064915C), &view);
}
RE_HOOK(0x004482C6, Bridge_Update);
