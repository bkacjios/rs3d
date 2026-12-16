// frontend/select_craft.c: the hangar (craft select) screen. Only helpers are ported so far;
// Hangar_Init/Run/Draw are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c.
#include "frontend/common.h"
#include "frontend/fonts.h"

#define g_HangarLabel      RE_GLOBAL(0x0064848C, FontFade*)  // mission name fade at the top of the screen
#define g_HangarLabelLevel RE_GLOBAL(0x0064839C, u8)         // variant shown in the label
#define g_HangarFadeScale  RE_GLOBAL(0x0064820C, f32)
#define g_HangarPool       RE_GLOBAL(0x00648158, LayerPool*)
#define g_HangarEntryCount RE_GLOBAL(0x00648210, u16)
#define g_HangarEntries    RE_GLOBAL(0x006482FC, u8*)        // 0x260 bytes per entry
#define g_HangarParseBuf   ((char*)0x00648130)
#define g_LabelColour      ((u8*)0x005F1C04)

RE_FUNC(0x004472C4, char*, __cdecl, Bridge_FormatLevelName, (u8 level, u8 variant));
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
__attribute__((noipa)) void __cdecl Hangar_AddEntry(u16* outId, u32 model, u16 flags)
{
    *outId = g_HangarEntryCount;
    *(u32*)(g_HangarEntries + (u32)g_HangarEntryCount * 0x260) = model;
    *(u16*)(g_HangarEntries + (u32)g_HangarEntryCount * 0x260 + 0x40) = flags;
    g_HangarEntryCount++;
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

// 00446f39: set byte +0x27 of every 0x28-byte entry of a list (entries at +8, count at +0xc)
__attribute__((noipa)) void __cdecl Hangar_SetEntryFlag(u8* list, u8 flag)
{
    u8* e = *(u8**)(list + 8);
    for (u32 i = 0; i < *(u32*)(list + 0xc); i++) {
        e[0x27] = flag;
        e += 0x28;
    }
}
RE_HOOK(0x00446F39, Hangar_SetEntryFlag);

// 004470b1: camera position and target (3 floats each), reset of the transition state
void __cdecl Hangar_SetCamera(const u32* pos, const u32* target)
{
    RE_GLOBAL(0x006484B4, u32) = 0;
    RE_GLOBAL(0x00648154, u32) = 0;
    RE_GLOBAL(0x006481E0, u32) = pos[0];
    RE_GLOBAL(0x006481E4, u32) = pos[1];
    RE_GLOBAL(0x006481E8, u32) = pos[2];
    RE_GLOBAL(0x006482D8, u32) = target[0];
    RE_GLOBAL(0x006482DC, u32) = target[1];
    RE_GLOBAL(0x006482E0, u32) = target[2];
}
RE_HOOK(0x004470B1, Hangar_SetCamera);

// 0044720a: create the mission-name label (font 2, layers 1 and 2)
__attribute__((noipa)) void __cdecl Hangar_CreateLabel(u8 level, u8 variant)
{
    char* text = Bridge_FormatLevelName(level, variant);
    g_HangarLabel = FontFade_Create(2, text, 0x10, 1, -0x140, 0x97);
    Font_SetLayerColour(2, 1, g_LabelColour);
    Font_SetLayerColour(2, 2, g_LabelColour);
    g_HangarLabelLevel = variant;
}
RE_HOOK(0x0044720A, Hangar_CreateLabel);

// 00447268: change the label text when the variant changed, then advance its fade
void __cdecl Hangar_SetLabel(u8 level, s8 variant, f32 dt)
{
    if ((u8)variant != g_HangarLabelLevel) {
        FontFade_SetText(g_HangarLabel, Bridge_FormatLevelName(level, (u8)variant));
        g_HangarLabelLevel = (u8)variant;
    }
    FontFade_Update(g_HangarLabel, g_HangarFadeScale, dt);
}
RE_HOOK(0x00447268, Hangar_SetLabel);

RE_FUNC(0x0043D9C4, f32, __cdecl, Math_SmoothStep, (f32 t));
RE_FUNC(0x0043E04E, void, __cdecl, Vec3_Lerp, (f32* out, const f32* a, const f32* b, f32 t));
RE_FUNC(0x0043E4BE, u32, __cdecl, Input_GetMenuKeys, (u32 player));
RE_FUNC(0x0043E9A0, SpeechQueue*, __cdecl, SpeechQueue_Create, (const s16* ids, f32 gap, u8 volume));
RE_FUNC(0x0043EC20, void, __cdecl, Scroller_RequestStop, (Scroller* s));

#define g_HangarCamBlend    RE_GLOBAL(0x00648154, f32)    // position blend 0..1
#define g_HangarTargetBlend RE_GLOBAL(0x006484B4, f32)    // target blend 0..1
#define g_HangarSpeech      RE_GLOBAL(0x006484E0, SpeechQueue*)
#define g_HangarSpeechTimer RE_GLOBAL(0x00648698, f32)
#define g_HangarSpeechCraft RE_GLOBAL(0x00648690, u8)
#define g_HangarSpoken      RE_ARRAY(0x006484F7, u8)      // per craft: speech already played
#define g_HangarCraftMap    RE_ARRAY(0x005F1A68, u8)      // selected index -> craft
#define g_HangarSpeechIds   RE_ARRAY(0x005F1B64, const s16*) // per craft: -1 terminated speech ids

// 00446f7d: pressing a menu key (0xf) arms the craft's briefing speech again; a speech for
// another craft is stopped. After the timer passes 5 s (and < 6 s) the craft's speech queue starts.
void __cdecl Hangar_HandleInput(void)
{
    if ((Input_GetMenuKeys(RE_GLOBAL(0x006482F0, u8)) & 0xf) != 0) {
        u16 craft = g_HangarCraftMap[RE_GLOBAL(0x006481D8, u8)];
        g_HangarSpoken[craft] = 0;
        if (g_HangarSpeech == NULL) {
            g_HangarSpeechTimer = 5.01f;
        } else if (craft != g_HangarSpeechCraft) {
            Scroller_RequestStop((Scroller*)g_HangarSpeech);
            RE_GLOBAL(0x00648400, u8) = 1;
        }
    }
    if (RE_GLOBAL(0x006486B0, u8) < 5 && g_HangarSpeechTimer > 5.0f && g_HangarSpeechTimer < 6.0f) {
        u16 craft = g_HangarCraftMap[RE_GLOBAL(0x006481D8, u8)];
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
u8 __cdecl Hangar_UpdateCamera(f32* posOut, f32* targetOut, f32 dt)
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
    Vec3_Lerp((f32*)0x006484B8, (f32*)0x006481E0, posOut, Math_SmoothStep(g_HangarCamBlend));
    Vec3_Lerp((f32*)0x006486A0, (f32*)0x006482D8, targetOut, Math_SmoothStep(g_HangarTargetBlend));
    return !(g_HangarTargetBlend < 1.0f) && !(g_HangarCamBlend < 1.0f);
}
RE_HOOK(0x00447102, Hangar_UpdateCamera);

RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
#define g_ShadowMaterials RE_ARRAY(0x00704CA0, s16)   // [14] material per craft shadow

// 00446b6d: load the 14 craft shadow bitmaps from "pl_crafts/shadows_TM" (a list of length-prefixed
// texture records, each a HalTexInfo at +4), mark them alpha (flag 0x2000) and make a material of each
__attribute__((noipa)) void __cdecl Hangar_LoadShadows(void)
{
    u8* data = (u8*)Data_Load("pl_crafts/shadows_TM");
    for (s32 i = 0; i < 14; i++) {
        u8* rec = data;
        for (s32 k = 0; k < i; k++)
            rec = (u8*)(((uintptr_t)rec + *(u32*)rec + 7) & ~3u);
        Bitmap_Relocate(rec + 4, (s32)(rec + 4));
        *(u16*)(rec + 0x32) |= 0x2000;
        HalMaterial mat = {};   // the original leaves all but the flags uninitialised
        mat.flags = 1;
        mat.scaleU = 1.0f;
        mat.scaleV = 1.0f;
        g_ShadowMaterials[i] = (s16)hal_MaterialCreateAuto(&mat, (HalTexInfo*)(rec + 4), 1);
    }
    gsys_free(data);
}
RE_HOOK(0x00446B6D, Hangar_LoadShadows);

RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (u32* view));
RE_FUNC(0x0056E330, u8, __cdecl, hal_FinishView, (void));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056EAB0, u8, __fastcall, hal_SetBorderFlagC, (u8 on));
RE_FUNC(0x0056EAA0, u8, __fastcall, hal_SetBorderFlagB, (u8 on));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x0048C52A, void, __cdecl, TexAnim_Tick, (f32 dt));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const s32* screen, f32 speed));
RE_FUNC(0x0042896B, u8, __cdecl, Fade_Update, (LayerPool* pool, const s32* screen, f32 dt));
RE_FUNC(0x0042895A, u8, __cdecl, Fade_IsActive, (void));
RE_FUNC(0x0043EA9E, u8, __cdecl, SpeechQueue_Update, (SpeechQueue* q, f32 dt));
RE_FUNC(0x00443B88, void, __cdecl, Hangar_Draw, (u32 frame));
void __cdecl Hangar_UpdateLights(void);
RE_FUNC(0x0043DA43, u8, __cdecl, Frustum_TestBox, (u32* view, HalMatrix* m, f32* min, f32* max, s8 skipDepth));
void __cdecl Hangar_DrawObjects(void);
f32 __cdecl Frontend_GetFrameDelta(void);
void __cdecl Input_PollMenu(void);
FontLayer* __cdecl LayerPool_BuildDrawList(LayerPool* pool);

#define g_HangarView        RE_ARRAY(0x00648430, u32)     // [0] node list, [2] layer draw list

// 0044341d: frustum-test hangar entry `idx` (u16) and mark byte +0x259 (visible); a visible entry is
// pushed on the front of the view's node list. Entries flagged 8 are always visible, flag 0x10
// skips the depth planes of the test. +4 is the entry's model instance (matrix at +0x28).
void __cdecl Hangar_UpdateVisible(u32 idx)
{
    u8* e = g_HangarEntries + (u32)(u16)idx * 0x260;
    u16 flags = *(u16*)(e + 0x40);
    if ((flags & 8) == 0) {
        u8* inst = *(u8**)(e + 4);
        if (!Frustum_TestBox(g_HangarView, (HalMatrix*)(inst + 0x28), (f32*)(*(u8**)inst + 0x5c),
                             (f32*)(*(u8**)inst + 0x68), (flags & 0x10) == 0x10)) {
            e[0x259] = 0;
            return;
        }
    }
    u8* inst = *(u8**)(e + 4);
    *(u32*)(inst + 0xc) = g_HangarView[0];
    if (g_HangarView[0] != 0)
        *(u32*)(*(u32*)(inst + 0xc) + 4) = (u32)(inst + 0xc);
    *(u32*)(inst + 0x10) = 0;
    g_HangarView[0] = (u32)(inst + 0xc);
    e[0x259] = 1;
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
#define HANGAR_ENTRY_KIND  RE_ARRAY(0x005F1A58, u8)      // per entry: kind (6 and 8 are optional ones)
#define HANGAR_LIGHT_SIZE  ((const f32*)0x005F1BA0)      // [8][3] light scales (x at +0, z at +8)
#define g_HangarLightY     RE_ARRAY(0x00648410, f32)     // [8] last height used to set the light's glow
#define g_HangarOptionA    RE_GLOBAL(0x006482F8, u8)
#define g_HangarOptionB    RE_GLOBAL(0x00648694, u8)
#define g_HangarDt          RE_GLOBAL(0x0064830C, f32)
#define g_HangarClock       RE_GLOBAL(0x006485D8, f32)    // seconds * 30
#define g_HangarObjCount   RE_GLOBAL(0x006484DC, u16)

// push a node on the front of the hangar view's node list (+0 next, +4 prev)
static void Hangar_LinkNode(u8* node)
{
    *(u32*)node = g_HangarView[0];
    if (g_HangarView[0] != 0)
        *(u32*)(*(u32*)node + 4) = (u32)node;
    *(u32*)(node + 4) = 0;
    g_HangarView[0] = (u32)node;
}

// 00443637: place the floor lights (the first 8 entries' flat light quads, node at entry+0x48) under the craft
// positions and the shadow/marker nodes of every entry flagged 0xc0; whatever is in the view is linked in.
// Per light: when the entry's height changed its glow brightness (list at entry+0xd8) follows
// ((y - 26) / 3.35 * 128 + 130); scale is the light's x/z size (table 0x5f1ba0), y is fixed at 29.35.
// Entries of kind 6 / 8 are skipped while their option flag is off.
void __cdecl Hangar_UpdateLights(void)
{
    for (u8 i = 0; i < 8; i++) {
        u8 idx = HANGAR_LIGHT_ENTRY[i];
        u8* ent = g_HangarEntries + (u32)idx * 0x260;
        u8* node = ent + 0x48;
        f32 pos[3];
        f32 sizeX, sizeZ, radius;
        f32 depth;
        pos[0] = *(f32*)(ent + 0xc);
        pos[1] = *(f32*)(ent + 0x10);
        pos[2] = *(f32*)(ent + 0x14);
        if (g_HangarLightY[i] < pos[1] || g_HangarLightY[i] > pos[1]) {
            Hangar_SetEntryFlag(ent + 0xd8, (u8)(s32)(((double)pos[1] - (double)26.0f) / (double)3.3500004f * (double)128.0f +
                                                        (double)130.0f));
            g_HangarLightY[i] = pos[1];
        }
        sizeX = HANGAR_LIGHT_SIZE[i * 3];
        sizeZ = HANGAR_LIGHT_SIZE[i * 3 + 2];
        pos[1] = 29.35f;
        hal_MtxSetScale((HalMatrix*)(node + 0x1c), sizeX, 1.0f, sizeZ);
        hal_MtxRotateZ((HalMatrix*)(node + 0x1c), -*(f32*)(ent + 0x20));
        hal_MtxRotateY((HalMatrix*)(node + 0x1c), (f32)((double)*(f32*)(ent + 0x1c) + (double)180.0f));
        hal_MtxAddTranslation((HalMatrix*)(node + 0x1c), pos[0], pos[1], pos[2]);
        radius = sizeX > sizeZ ? sizeX : sizeZ;
        if (!(hal_SphereInView(g_HangarView, NULL, (HalVec3*)pos, radius, &depth) & 0xff))
            continue;
        if (HANGAR_ENTRY_KIND[idx] == 6 && g_HangarOptionA == 0)
            continue;
        if (HANGAR_ENTRY_KIND[idx] == 8 && g_HangarOptionB == 0)
            continue;
        Hangar_LinkNode(node);
    }
    for (u8 i = 0; i < g_HangarObjCount; i++) {
        u8* ent = g_HangarEntries + (u32)i * 0x260;
        if (!(*(u16*)(ent + 0x40) & 0xc0))
            continue;
        f32 pos[3];
        volatile f32 w, d;
        u8* node = ent + 0x48;
        u8* box = **(u8***)(ent + 4);   // the entry's model: bounding box at +0x5c (min) / +0x68 (max)
        pos[0] = *(f32*)(ent + 0xc);
        pos[1] = *(f32*)(ent + 0x10);
        pos[2] = *(f32*)(ent + 0x14);
        w = (f32)crt_fabs((double)*(f32*)(box + 0x68) - (double)*(f32*)(box + 0x5c));
        d = (f32)crt_fabs((double)*(f32*)(box + 0x70) - (double)*(f32*)(box + 0x64));
        if (*(u16*)(ent + 0x40) & 0x100) {
            w = (f32)((double)w * (double)2.5f);
            d = (f32)((double)d * (double)2.5f);
        }
        if (*(u16*)(ent + 0x40) & 0x1000) {
            w = (f32)((double)w * (double)0.35f);
            d = (f32)((double)d * (double)0.35f);
        }
        hal_MtxSetScale((HalMatrix*)(node + 0x1c), w, 1.0f, d);
        hal_MtxRotateX((HalMatrix*)(node + 0x1c), *(f32*)(ent + 0x18));
        hal_MtxRotateY((HalMatrix*)(node + 0x1c), *(f32*)(ent + 0x1c));
        hal_MtxRotateZ((HalMatrix*)(node + 0x1c), *(f32*)(ent + 0x20));
        hal_MtxAddTranslation((HalMatrix*)(node + 0x1c), pos[0], 29.35f, pos[2]);
        if (Frustum_TestBox(g_HangarView, (HalMatrix*)(node + 0x1c), (f32*)(box + 0x5c), (f32*)(box + 0x68), 0))
            Hangar_LinkNode(node);
    }
}
RE_HOOK(0x00443637, Hangar_UpdateLights);

RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
RE_FUNC(0x0056E960, void, __fastcall, hal_ClearObjectViewFlags, (void* obj));

// 00446c2d: set up a hangar entry list (0x1a8+ bytes): header counters, an embedded object at +0x4c (flags
// 0x2860021), a 4-entry sub list at +0x10c (copied from template 0x5f1cc8, 0x28-byte entries) whose first
// four 0x28-byte records get colour bytes 0,0,0,mem[3], and a 3x3 grid of offsets (x,0,z in -0.5..0.5) at +0xa0.
// `count` is a u16 shifted into the high half of four fields; for the shadow materials 5 and 0xc the four
// quads' extents are set to 0x800 and 0x1000.
__attribute__((noipa)) void __cdecl Hangar_InitList(u32* list, u16 count, s32 mem)
{
    u8* l = (u8*)list;
    list[3] = 0;
    list[2] = 0;
    list[1] = 0;
    list[0] = 0;
    list[4] = (u32)(l + 0x4c);
    list[5] = 0;
    list[0x14] = 0;
    list[0x13] = 0;
    list[0x15] = 0;
    list[0x16] = 0x2860021;
    list[0x1a] = 0;
    list[0x17] = 0;
    list[0x18] = 9;
    list[0x19] = 0;
    list[0x1b] = (u32)(l + 0x90);
    list[0x1c] = (u32)(l + 0xa0);
    list[0x1d] = 0;
    hal_ClearObjectViewFlags(l + 0x4c);
    list[0x25] = 0;
    list[0x24] = 0;
    list[0x26] = (u32)(l + 0x10c);
    list[0x27] = 4;
    hal_MemCopy(l + 0x10c, (void*)0x005F1CC8, 0xa0);
    list[99] = (u32)count << 16;
    list[0x59] = list[99];
    list[0x4f] = list[0x59];
    list[0x45] = list[0x4f];
    if (count == (u16)RE_ARRAY(0x00704CA0, s16)[5] || count == (u16)RE_ARRAY(0x00704CA0, s16)[12]) {
        *(u16*)(l + 0x19c) = 0x800;
        *(u16*)(l + 0x198) = 0x800;
        *(u16*)(l + 0x17c) = 0x800;
        *(u16*)(l + 0x178) = 0x800;
        *(u16*)(l + 0x14c) = 0x800;
        *(u16*)(l + 0x148) = 0x800;
        *(u16*)(l + 0x12c) = 0x800;
        *(u16*)(l + 0x128) = 0x800;
        *(u16*)(l + 0x1a4) = 0x1000;
        *(u16*)(l + 0x1a0) = 0x1000;
        *(u16*)(l + 0x154) = 0x1000;
        *(u16*)(l + 0x150) = 0x1000;
    }
    u8* rec = l + 0x10c;
    for (s32 i = 0; i < 2; i++) {
        for (s32 j = 0; j < 2; j++) {
            rec[0x24] = 0;
            rec[0x25] = 0;
            rec[0x26] = 0;
            rec[0x27] = *(u8*)(mem + 3);
            rec += 0x28;
        }
    }
    f32* g = *(f32**)(l + 0x70);
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 3; j++) {
            g[0] = (f32)((double)(j - 1) * (double)0.5f);
            g[1] = 0.0f;
            g[2] = (f32)((double)(i - 1) * (double)0.5f);
            g += 3;
        }
    }
}
RE_HOOK(0x00446C2D, Hangar_InitList);

RE_FUNC(0x0043D5F5, void, __cdecl, Camera_SplineLookAt, (void* spline, f32* offset, f32* outPos, f32* angles, f32 t));
RE_FUNC(0x0043D62A, void, __cdecl, Camera_SplineLookAtEx, (void* spline, f32* offset, f32* outPos, f32* angles, f32 smooth, u32 unused, f32 t));
RE_FUNC(0x004153E0, void, __cdecl, Glow_Draw, (void* glow, f32* eye, f32 speed));
RE_FUNC(0x0058AE40, u32, __fastcall, sndCheckEmitter, (void* em));
RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 vid, u16 pb));
RE_FUNC(0x0058A620, u8, __fastcall, snd3d_SetEmitter, (void* em, f32* pos, f32* vel, u8 volume));
RE_FUNC(0x0059E334, double, __cdecl, crt_sin, (double x));

#define g_HangarPlayerEntry RE_GLOBAL(0x00648164, u8)    // entry that gets the full-strength glow
#define g_HangarPlayerGlow  RE_GLOBAL(0x006481F8, f32)
#define g_HangarSlideA      RE_GLOBAL(0x006485E4, u16)   // entries that slide sideways (flip direction at +-14)
#define g_HangarDriftA      RE_GLOBAL(0x006481F0, u16)   // entries that drift left, wrapping at -50
#define g_HangarDriftB      RE_GLOBAL(0x006484B0, u16)
#define g_HangarOptEntryA   RE_GLOBAL(0x006485DC, u16)   // entry shown only while g_HangarOptionA
#define g_HangarOptEntryB   RE_GLOBAL(0x006485E0, u16)   // entry shown only while g_HangarOptionB

// 0044624c: animate every hangar entry (not flagged 2) and place its model; then frustum-cull it.
// Entry layout (0x260 bytes): +4 model instance (matrix at +0x28), +8 camera/spline owner, +0xc/+0x10/+0x14
// position, +0x18/+0x1c/+0x20 rotation, +0x30 previous position, +0x3c scale, +0x40 flags (1 craft, 2 skip,
// 0x200 glow, 0x400 wobble, 0x800 never visible), +0x1f4 glow, +0x1f8 spline (path time +0x204 / length +0x208
// when the entry follows a spline), +0x210 sound emitter with pitch +0x254 and volume +0x25b, +0x256 slide dir.
void __cdecl Hangar_DrawObjects(void)
{
    for (u32 i = 0; i < g_HangarObjCount; i++) {
        u8* e = g_HangarEntries + i * 0x260;
        u16 flags = *(u16*)(e + 0x40);
        if (flags & 2)
            continue;
        HalMatrix* m = (HalMatrix*)(*(u8**)(e + 4) + 0x28);
        ((u32*)(e + 0x30))[0] = ((u32*)(e + 0xc))[0];
        ((u32*)(e + 0x30))[1] = ((u32*)(e + 0xc))[1];
        ((u32*)(e + 0x30))[2] = ((u32*)(e + 0xc))[2];
        f32 scale = *(f32*)(e + 0x3c);
        hal_MtxSetScale(m, scale, scale, scale);
        if (*(f32*)(e + 0x208) > 0.0f) {
            if (!(flags & 1)) {
                volatile f32* pos = (volatile f32*)(e + 0x204);   // stored and reloaded as f32
                volatile f32 t = *pos / *(f32*)(e + 0x208);
                *pos = (f32)((double)*pos + (double)g_HangarDt);
                if (t >= 1.0f) {   // fcomp + test ah,1: a NaN skips
                    *pos = (f32)((double)*pos - (double)*(f32*)(e + 0x208));
                    t = *pos / *(f32*)(e + 0x208);
                    Camera_SplineLookAt(e + 0x1f8, (f32*)(*(u8**)(e + 8) + 0x10), (f32*)(e + 0xc), (f32*)(e + 0x18), t);
                }
                Camera_SplineLookAtEx(e + 0x1f8, (f32*)(*(u8**)(e + 8) + 0x10), (f32*)(e + 0xc), (f32*)(e + 0x18),
                                      *(f32*)(e + 0x20c), *(u32*)(e + 0x3c), t);
            } else {
                f32 amp = (i == g_HangarPlayerEntry) ? *(f32*)0x005F1A44 : 0.5f;
                if (flags & 0x400) {
                    hal_MtxRotateZ(m, (f32)(crt_sin((double)g_HangarClock / (double)9.0f) * (double)amp));
                    hal_MtxRotateX(m, (f32)(crt_sin((double)g_HangarClock / (double)11.0f) * (double)amp));
                }
            }
            hal_MtxRotateZ(m, *(f32*)(e + 0x20));
            hal_MtxRotateX(m, *(f32*)(e + 0x18));
            hal_MtxRotateY(m, *(f32*)(e + 0x1c));
        } else {
            if (i == g_HangarSlideA) {
                volatile f32 d = *(u16*)(e + 0x256) == 0 ? g_HangarDt : -g_HangarDt;
                volatile f32* px = (volatile f32*)(e + 0xc);   // stored, then reloaded for the limit tests
                *px = (f32)((double)2.0f * (double)d + (double)*px);
                if ((!(*px >= -14.0f) && *(u16*)(e + 0x256) != 0) || (*px > 14.0f && *(u16*)(e + 0x256) == 0))
                    *(u16*)(e + 0x256) = (u16)~*(u16*)(e + 0x256);
            } else if (i == g_HangarDriftA || i == g_HangarDriftB) {
                volatile f32* px = (volatile f32*)(e + 0xc);
                *px = (f32)((double)*px - (double)g_HangarDt / (double)1.2717f);
                if (!(*px >= -50.0f))   // a NaN also wraps
                    *px = 50.0f;
            }
            hal_MtxRotateX(m, *(f32*)(e + 0x18));
            hal_MtxRotateY(m, *(f32*)(e + 0x1c));
            hal_MtxRotateZ(m, *(f32*)(e + 0x20));
        }
        hal_MtxAddTranslation(m, *(f32*)(e + 0xc), *(f32*)(e + 0x10), *(f32*)(e + 0x14));
        if (flags & 1) {
            if (flags & 0x200)
                Glow_Draw(*(void**)(e + 0x1f4), (f32*)0x005F1A48, (i == g_HangarPlayerEntry) ? g_HangarPlayerGlow : 3.0f);
            if (*(u32*)(e + 0x218) != 0) {
                u16 pitch = *(u16*)(e + 0x254);
                sndFXPitchBend(sndCheckEmitter(e + 0x210), pitch);
                *(f32*)(e + 0x24) = (f32)((double)*(f32*)(e + 0xc) - (double)*(f32*)(e + 0x30));
                *(f32*)(e + 0x28) = (f32)((double)*(f32*)(e + 0x10) - (double)*(f32*)(e + 0x34));
                *(f32*)(e + 0x2c) = (f32)((double)*(f32*)(e + 0x14) - (double)*(f32*)(e + 0x38));
                snd3d_SetEmitter(e + 0x210, (f32*)(e + 0xc), (f32*)(e + 0x24), e[0x25b]);
            }
        }
        if ((i == g_HangarOptEntryA && g_HangarOptionA == 0) || (i == g_HangarOptEntryB && g_HangarOptionB == 0) ||
            (flags & 0x800))
            continue;
        Hangar_UpdateVisible(i);
    }
}
RE_HOOK(0x0044624C, Hangar_DrawObjects);

#define g_HangarResult      RE_GLOBAL(0x006482F4, s32)    // 0xfffffe = back
#define g_HangarSelected    RE_GLOBAL(0x006481D8, u8)
#define g_HangarCraftLabel  RE_ARRAY(0x005F1A70, u8)      // selected index -> label variant

// 00443070: one frame of the hangar; 0xffffff while running, else the result (0xfffffe on back)
u32 __cdecl Hangar_Run(u8 index)
{
    g_HangarDt = Frontend_GetFrameDelta();
    gsys_PollInput();
    Input_PollMenu();
    g_HangarClock = g_HangarDt * 30.0f + g_HangarClock;
    hal_IsRenderReady();
    hal_BeginFrame();
    FontFade_Update(RE_GLOBAL(0x00648494, FontFade*), g_HangarFadeScale, g_HangarDt);
    Font_SetLayerAlpha(0, 0, (s8)(s32)(g_HangarFadeScale * 255.0f));
    Font_SetLayerAlpha(2, 0, (s8)(s32)(RE_GLOBAL(0x006485E8, f32) * g_HangarFadeScale * 255.0f));
    if (g_HangarSpeech != NULL && SpeechQueue_Update(g_HangarSpeech, g_HangarDt) == 1) {
        g_HangarSpeech = NULL;
        if (g_HangarCraftMap[g_HangarSelected] != g_HangarSpeechCraft) {
            f32 delay = RE_GLOBAL(0x00648400, u8) ? 5.0f : 3.0f;
            g_HangarSpeechTimer = delay;
            RE_GLOBAL(0x00648400, u8) = 0;
        }
    }
    TexAnim_Tick(g_HangarDt);
    Hangar_SetLabel(index, (s8)g_HangarCraftLabel[g_HangarSelected], g_HangarDt);
    Hangar_Draw(index);
    g_HangarView[0] = 0;
    g_HangarView[2] = 0;
    Hangar_UpdateLights();
    Hangar_UpdateVisible(RE_GLOBAL(0x006481F0, u16));
    Hangar_UpdateVisible(RE_GLOBAL(0x006484B0, u16));
    if (RE_GLOBAL(0x006484DC, u16) == 0x30)
        Hangar_UpdateVisible(RE_GLOBAL(0x0064869C, u16));
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagC(0);
    hal_SetBorderFlagB(1);
    for (s32 i = 0; i < (s32)RE_GLOBAL(0x006484DC, u16); i++) {
        u16 f = *(u16*)(g_HangarEntries + i * 0x260 + 0x40);
        if (!(f & 0x800) && (f & 4))
            Hangar_UpdateVisible((u16)i);
    }
    hal_RenderView(g_HangarView);
    hal_FinishView();
    hal_SetBorderFlagA(0);
    g_HangarView[0] = 0;
    g_HangarView[2] = (u32)LayerPool_BuildDrawList(g_HangarPool);
    Hangar_DrawObjects();
    for (s32 i = 0; i < (s32)RE_GLOBAL(0x006484DC, u16); i++) {
        u16 f = *(u16*)(g_HangarEntries + i * 0x260 + 0x40);
        if (!(f & 0x800) && (f & 2) && !(f & 4))
            Hangar_UpdateVisible((u16)i);
    }
    hal_RenderView(g_HangarView);
    hal_TerminateFrameDL();
    hal_EndFrame();
    if ((Input_GetMenuKeys(RE_GLOBAL(0x006482F0, u8)) & 0x4000) && !Fade_IsActive()) {
        sndVolume(0, 400, 0xfd);
        sndVolume(0, 400, 0xfe);
        g_HangarResult = 0xfffffe;
        if (g_HangarSpeech != NULL)
            Scroller_RequestStop((Scroller*)g_HangarSpeech);
        Fade_Begin(g_HangarPool, (const s32*)g_HangarView, 24.0f);
    }
    if (Fade_Update(g_HangarPool, (const s32*)g_HangarView, g_HangarDt))
        return g_HangarResult;
    return 0xffffff;
}
RE_HOOK(0x00443070, Hangar_Run);

RE_FUNC(0x0048AF00, void, __cdecl, Speech_Init, (u8 packageId, u8 volume));
RE_FUNC(0x0043CEC8, u32, __cdecl, Level_GetCraftMask, (u32 level));
RE_FUNC(0x00568550, void, __thiscall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x0056E9C0, u32, __fastcall, hal_SetDefaultRenderMode, (u32 mode));
RE_FUNC(0x004CAB56, void*, __cdecl, L3d_Load, (const char* name));
RE_FUNC(0x0048C380, void, __cdecl, TexAnim_Init, (s32 count));
RE_FUNC(0x00414850, u16, __cdecl, Glow_LoadTexture, (const char* name));
RE_FUNC(0x0046F820, void, __cdecl, Model_InitSystem, (void));
RE_FUNC(0x0046FA6C, void, __cdecl, Model_LoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004706D7, u8*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x0048C617, u16, __cdecl, TexAnim_Load, (const char* materialName, const char* resName));
RE_FUNC(0x0048C451, void, __cdecl, TexAnim_Play, (u16 idx, f32 fps, u16 flags));
RE_FUNC(0x004CBA60, u8*, __cdecl, Actor_FindIn, (void* table, const char* name));
RE_FUNC(0x004CBB36, u8*, __cdecl, Actor_GetPosition, (void* table, void* out, const char* name));
RE_FUNC(0x0043D5B0, void, __cdecl, Spline_EvalOffset, (void* spline, f32* offset, HalVec3* out));
RE_FUNC(0x004155AD, void*, __cdecl, Glow_Create, (void* inst));
RE_FUNC(0x0045D488, void, __cdecl, Audio_PushGroup, (u16 groupId));
RE_FUNC(0x0045D4B4, void, __cdecl, Audio_LoadSong, (u32 threadId, s32 songId));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 groupId, u16 songId, void* data, void* para));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol));
RE_FUNC(0x004339A3, void, __cdecl, Font_LoadEffectMaterials, (s8 skipSolid));
RE_FUNC(0x0048CD2A, char*, __cdecl, TextRes_GetString, (s32 index));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059ED00, size_t, __cdecl, crt_strlen, (const char* s));

#define HI_FILE "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define HI_ENT(i)       (g_HangarEntries + (u32)(i) * 0x260)
#define HI_TABLE_KIND   RE_ARRAY(0x005F1A58, u8)       // per entry: kind (0..8), see the emitter switch
#define HI_TABLE_LEVEL  RE_ARRAY(0x005F1A59, u8)       // the same table one byte on (compared with the level)
#define HI_PLANET_NAME  RE_ARRAY(0x005F1C10, const char*) // per level: planet entry name ("+e_tatooine"...)

// 004413d5: set up the hangar screen: the per-craft globals, the layer pool, the hangar level
// ("frontend/hangar" actors), the 0x30 entries (hangar_pc, the 8 crafts, props, floor, transports, stars,
// the level's planet), the model packages, per entry model instance / position / spline route, the three
// route and camera tables, the music and engine hum, sound emitters of the crafts, and the fonts.
//   player = player number for the menu keys, level = mission whose craft sits on the pad (0x5f1a59),
//   craftMask = selectable crafts (kept at 0x648600), index = level index (picks planet name, craft masks).
// Quirks (kept): the 1-iteration list-link loop at 0x648168 writes the same zero fields as always; Hangar_Draw
// receives the level index with stack garbage above its low byte.
void __cdecl Hangar_Init(u8 player, s8 level, u32 craftMask, u8 index)
{
    char buf[0x84];
    u8* g;
    u8* spl;
    u32 lastOne;

    if (g_ProgressWords[0] & 2) {
        RE_GLOBAL(0x005F1B95, u8) = 0xb;
        RE_GLOBAL(0x005F1BAC, f32) = RE_GLOBAL(0x005F1BAC, f32) / 2.0f;
    }
    RE_GLOBAL(0x00648400, u8) = 0;
    for (u32 i = 0; i < 8; i++)
        RE_ARRAY(0x006484F8, u8)[i] = 0;
    Speech_Init(0, RE_GLOBAL(0x00704252, u8));
    g_HangarSpeech = NULL;
    RE_GLOBAL(0x006482F0, u8) = player;
    RE_GLOBAL(0x00648600, u32) = craftMask;
    g_HangarPlayerEntry = 0;
    RE_GLOBAL(0x00648160, u8) = 0;
    if ((u8)level == 6)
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
            RE_GLOBAL(0x00648404, u8) = (u8)i;
            g_HangarSelected = (u8)i;
            break;
        }
    }
    RE_GLOBAL(0x00648308, u8) = (Level_GetCraftMask(index) & 0x20) != 0;
    g_HangarOptionA = (Level_GetCraftMask(index) & 0x40) != 0;
    g_HangarOptionB = 1;
    RE_GLOBAL(0x00704FE4, u32) = 0;    // g_RenderFrameCount
    g_HangarClock = 0.0f;
    RE_GLOBAL(0x006485E8, u32) = 0x3f800000;
    g_HangarView[1] = 0;
    g_HangarView[2] = 0;
    g_HangarView[3] = 0;
    g_HangarView[4] = 0x280;
    g_HangarView[5] = 0x154;
    g_HangarView[6] = 0x140;
    g_HangarView[7] = 0xaa;
    g_HangarView[8] = 0x42340000;    // 45.0
    g_HangarView[9] = 0x3df00000;
    g_HangarView[10] = 0x42bb8000;   // 93.75
    hal_MtxIdentity((HalMatrix*)0x0064845C);
    hal_SetDefaultRenderMode(1);
    hal_IsRenderReady();
    g_HangarPool = LayerPool_Create(8);
    for (u32 i = 0; i < 1; i++) {
        u8* n = (u8*)0x00648168 + i * 0x58;
        *(u32*)(n + 4) = i > 0 ? (u32)((u8*)0x00648168 + (i - 1) * 0x58) : 0;
        *(u32*)n = 0;                 // (i + 1 < 0 is never true)
        n[8] = 0;
        for (u32 k = 0xc; k <= 0x34; k += 4)
            *(u32*)(n + k) = 0;
    }
    RE_GLOBAL(0x00648170, u8) = 0;
    RE_GLOBAL(0x0064818C, u32) = 0x4079999a;   // 3.9
    RE_GLOBAL(0x00648190, u32) = 0x40600000;   // 3.5
    RE_GLOBAL(0x00648194, u32) = 0x40466666;   // 3.1
    RE_GLOBAL(0x006486C4, void*) = L3d_Load("frontend/hangar");
    if (RE_GLOBAL(0x006486C4, void*) == NULL)
        gsys_AssertFail("hangar_level != NULL", HI_FILE, 0x211);
    g_HangarEntryCount = 0;
    g_HangarEntries = (u8*)gsys_malloc(0x8500, 0);
    if (g_HangarEntries == NULL)
        gsys_AssertFail("hangar_objs", HI_FILE, 0x216);
    g_HangarObjCount = 0x30;
    Hangar_AddEntry((u16*)0x006486AC, (u32)"+hangar_pc", 0xe);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"+snowspeeder", 0x621);
    Hangar_AddEntry((u16*)0x006481F4, (u32)"+xwing", 0x621);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"+awing", 0x621);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"+ywing", 0x621);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"+vwing", 0x621);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"+falcon", 0x221);
    Hangar_AddEntry((u16*)0x006485DC, (u32)"+tie_inter", 0x421);
    Hangar_AddEntry((u16*)0x006485E0, (u32)"+koelsch", 0x621);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-r2d2*1", 0x180);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-r2d2*2", 0x180);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-gt_rprun*1", 0x1080);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-gt_rprun*2", 0x1080);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-gt_rprun*3", 0x1080);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-gt_rprun*4", 0x1080);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-gt_rprun*5", 0x1080);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-gt_rprun*6", 0x1080);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-gt_rprun*7", 0x1080);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-platform#1", 0x42);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-platform#2", 0x42);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-platform#3", 0x42);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-platform#4", 0x42);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-platform#6", 0x42);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-redbox#1", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-redbox#2", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-redbox#3", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-redbox#4", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-redbox#5", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-redbox#6", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-container#1", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-container#2", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-container#3", 2);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-container#4", 2);
    Hangar_AddEntry((u16*)0x006485E4, (u32)"-roof", 0);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-floor_fl", 0x16);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-floor_fr", 0x16);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-floor_bl", 0x16);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-floor_br", 0x16);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-ceiling", 0x16);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-int_ceiling", 0x12);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-int_front", 0x12);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-int_west", 0x12);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-int_east", 0x12);
    Hangar_AddEntry((u16*)0x006484D4, (u32)"-int_south", 0x12);
    Hangar_AddEntry((u16*)0x006481F0, (u32)"-transport*1", 0x820);
    Hangar_AddEntry((u16*)0x006484B0, (u32)"-transport*2", 0x820);
    Hangar_AddEntry((u16*)0x006482E8, (u32)"-stars", 0x26);
    Hangar_AddEntry((u16*)0x0064869C, (u32)HI_PLANET_NAME[index], 0x822);
    if (g_HangarEntryCount != 0x30)
        gsys_AssertFail("object_count == HANGAR_MAX_OBJ", HI_FILE, 0x253);
    TexAnim_Init(0x10);
    Glow_LoadTexture("frontend/ref_TM");
    Hangar_LoadShadows();
    Model_InitSystem();
    Model_LoadPackage("frontend/hangar/hangar", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/snowspeeder", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/falcon", NULL, 0, 0);
    Model_LoadPackage((g_ProgressWords[0] & 2) ? "pl_crafts/rmobil" : "pl_crafts/vwing", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/xwing", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/ywing", NULL, 0, 0);
    Model_LoadPackage("imp_stuff/tieinter", NULL, 0, 0);
    if (g_HangarOptionB != 0)
        Model_LoadPackage("koelsch", NULL, 0, 0);
    Model_LoadPackage("pl_crafts/awing", NULL, 0, 0);
    if (crt_strlen(HI_PLANET_NAME[index]) != 0) {
        crt_sprintf(buf, "frontend/%s/%s", HI_PLANET_NAME[index] + 1, HI_PLANET_NAME[index] + 1);
        Model_LoadPackage(buf, NULL, 0, 0);
    } else {
        g_HangarObjCount--;
    }
    Model_LoadPackage("reb_stuff/r_pilot", NULL, 0, 0);
    RE_GLOBAL(0x00648498, u16) = TexAnim_Load("rp_run", "reb_stuff/r_pilot_anm");
    TexAnim_Play(RE_GLOBAL(0x00648498, u16), 12.0f, 0);
    lastOne = 0;
    for (u32 i = 0; i < g_HangarObjCount; i++) {
        u8* e = HI_ENT(i);
        const char* name = *(const char**)e;
        s8 last = name[crt_strlen(name) - 1];
        if (last >= '2' && last <= '9') {
            e[0x258] = 1;
            e[0x25c] = (u8)lastOne;
        } else if (last == '1') {
            lastOne = i;
        }
        const char* model;
        if (i == g_HangarOptEntryB && g_HangarOptionB == 0)
            model = "xwing";
        else
            model = Hangar_ParseLabel(name);
        *(u8**)(e + 4) = Model_CreateInst(model);
        if (*(u8**)(e + 4) == NULL)
            gsys_AssertFail("hangar_objs[i].Inst != NULL", HI_FILE, 0x28e);
        *(u32*)(*(u8**)(e + 4) + 4) = 0x005F1A40;
        const char* actorName;
        if (i == RE_GLOBAL(0x0064869C, u16))
            actorName = "planet";
        else
            actorName = name + 1;
        g = Actor_FindIn(RE_GLOBAL(0x006486C4, void*), actorName);
        *(u8**)(e + 8) = g;
        if (g == NULL)
            gsys_AssertFail("g != NULL", HI_FILE, 0x295);
        ((u32*)(e + 0xc))[0] = *(u32*)(g + 0x10);
        ((u32*)(e + 0xc))[1] = *(u32*)(g + 0x14);
        ((u32*)(e + 0xc))[2] = *(u32*)(g + 0x18);
        ((u32*)(e + 0x18))[0] = *(u32*)(g + 0x1c);
        ((u32*)(e + 0x18))[1] = *(u32*)(g + 0x20);
        ((u32*)(e + 0x18))[2] = *(u32*)(g + 0x24);
        *(u32*)(e + 0x3c) = *(u32*)(g + 0x28);
        *(u32*)(e + 0x24) = 0;
        *(u32*)(e + 0x28) = 0;
        *(u32*)(e + 0x2c) = 0;
        if (i == RE_GLOBAL(0x0064869C, u16)) {   // the planet: placed by the level's table
            s32 px = (RE_ARRAY(0x005F1C60, u8)[index] != 0 ? 0x24 : 0) - 0x12;
            *(f32*)(e + 0xc) = (f32)px;
            *(u32*)(e + 0x10) = 0x41b00000;   // 22.0
            *(u32*)(e + 0x14) = 0x425c0000;   // 55.0
            *(u32*)(e + 0x3c) = RE_ARRAY(0x005F1C78, u32)[index];
        }
        *(u16*)(e + 0x256) = 0;
        crt_sprintf(buf, "%s_route", name + 1);
        spl = Actor_GetPosition(RE_GLOBAL(0x006486C4, void*), e + 0x1f8, buf);
        if (spl != NULL) {
            if ((g_ProgressWords[0] & 2) && i == 5)
                *(f32*)(spl + 0x14) = *(f32*)(spl + 0x14) + 0.9f;
            *(u32*)(g + 0x10) = *(u32*)(spl + 0x10);
            *(u32*)(g + 0x14) = *(u32*)(spl + 0x14);
            *(u32*)(g + 0x18) = *(u32*)(spl + 0x18);
            Camera_SplineLookAt(e + 0x1f8, (f32*)(g + 0x10), (f32*)(e + 0xc), (f32*)(e + 0x18), 0.0f);
        }
        *(u32*)(e + 0x208) = spl != NULL ? *(u32*)(spl + 0x40) : 0;
        *(u32*)(e + 0x20c) = spl != NULL ? *(u32*)(spl + 0x44) : 0x3f800000;
        *(u32*)(e + 0x204) = 0;
        if (*(u16*)(e + 0x40) & 4)
            Model_SetDrawFlags(*(u8**)(e + 4), NULL, 0x40000, 0);
        if (*(u16*)(e + 0x40) & 2) {
            HalMatrix* m = (HalMatrix*)(*(u8**)(e + 4) + 0x28);
            hal_MtxSetScale(m, *(f32*)(e + 0x3c), *(f32*)(e + 0x3c), *(f32*)(e + 0x3c));
            hal_MtxRotateX(m, *(f32*)(e + 0x18));
            hal_MtxRotateY(m, *(f32*)(e + 0x1c));
            hal_MtxRotateZ(m, *(f32*)(e + 0x20));
            hal_MtxAddTranslation(m, *(f32*)(e + 0xc), *(f32*)(e + 0x10), *(f32*)(e + 0x14));
        }
        if (*(u16*)(e + 0x40) & 0xc0)
            Hangar_InitList((u32*)(e + 0x48), (u16)g_ShadowMaterials[((*(u16*)(e + 0x40) & 0x80) != 0 ? 0xa : 0xb)], 0x005F1C08);
    }
    Model_SetDrawFlags(*(u8**)(g_HangarEntries + (u32)g_HangarDriftA * 0x260 + 4), NULL, 0x60000, 0);
    Model_SetDrawFlags(*(u8**)(g_HangarEntries + (u32)g_HangarDriftB * 0x260 + 4), NULL, 0x60000, 0);
    if (g_HangarObjCount == 0x30)
        Model_SetDrawFlags(*(u8**)(g_HangarEntries + (u32)RE_GLOBAL(0x0064869C, u16) * 0x260 + 4), NULL, 0x60000, 0);
    for (u32 i = 0; i < 6; i++) {
        u8* r = (u8*)0x00648500 + i * 0x24;
        crt_sprintf(buf, "camroute_%ld", i);
        spl = Actor_GetPosition(RE_GLOBAL(0x006486C4, void*), r, buf);
        if (spl == NULL)
            gsys_AssertFail("s", HI_FILE, 0x2d2);
        *(u32*)(r + 0xc) = (u32)(spl + 0x10);
        Spline_EvalOffset(r, *(f32**)(r + 0xc), (HalVec3*)(r + 0x10));
        *(u32*)(r + 0x1c) = *(u32*)(spl + 0x40);
        *(u32*)(r + 0x20) = *(u32*)(spl + 0x44);
    }
    for (u32 i = 0; i < 9; i++) {
        u8* loc;
        if (i < 8) {
            crt_sprintf(buf, "camstart_%ld", i);
            loc = Actor_FindIn(RE_GLOBAL(0x006486C4, void*), buf);
            if (loc == NULL)
                gsys_AssertFail("loc", HI_FILE, 0x2e2);
            *(u32*)(0x006483A0 + i * 0xc) = *(u32*)(loc + 0x10);
            *(u32*)(0x006483A4 + i * 0xc) = *(u32*)(loc + 0x14);
            *(u32*)(0x006483A8 + i * 0xc) = *(u32*)(loc + 0x18);
        }
        if (i < 9) {
            crt_sprintf(buf, "camwatch_%ld", i);
            loc = Actor_FindIn(RE_GLOBAL(0x006486C4, void*), buf);
            if (loc == NULL)
                gsys_AssertFail("loc", HI_FILE, 0x2e9);
            *(u32*)(0x00648330 + i * 0xc) = *(u32*)(loc + 0x10);
            *(u32*)(0x00648334 + i * 0xc) = *(u32*)(loc + 0x14);
            *(u32*)(0x00648338 + i * 0xc) = *(u32*)(loc + 0x18);
        }
    }
    Audio_PushGroup(3);
    Audio_LoadSong(RE_GLOBAL(0x00704FF0, u32), 3);
    Audio_LoadSong(RE_GLOBAL(0x00704FF0, u32), 4);
    RE_GLOBAL(0x00648408, u32) = sndSeqPlay(3, 3, Audio_GetSongData(3), NULL);
    sndVolume(0x7a, 0xfa, 0xfe);
    sndVolume(0x7a, 0x1964, 0xfd);
    RE_GLOBAL(0x00648128, u32) = sndFXStart(0x15, 0x50, 0x40);
    for (u32 i = 1; i <= 8; i++) {
        u8* e = HI_ENT(i);
        u16 fx;
        switch (HI_TABLE_KIND[i]) {
        case 0: fx = 0xe; break;
        case 1: fx = 0x11; break;
        case 2: fx = 0xf; break;
        case 3: fx = 0x12; break;
        case 4: fx = 0x13; break;
        case 5: fx = 0x2e; break;
        case 6: fx = 7; break;
        case 8: fx = 0x6f; break;
        default:
            *(u32*)(e + 0x218) = 0;
            *(u16*)(e + 0x254) = 0x100;
            continue;
        }
        sndAddEmitter(e + 0x210, (HalVec3*)(e + 0xc), (HalVec3*)(e + 0x24), 10.0f, 0.7f, 0xf, fx, 0x5a, 0);
        e[0x25b] = 0x5a;
        *(u16*)(e + 0x254) = 0x100;
    }
    RE_GLOBAL(0x00648304, u8) = 0;
    RE_GLOBAL(0x006486B0, u8) = 0;
    Hangar_Draw(index);
    for (u32 i = 1; i <= 8; i++) {
        u8* e = HI_ENT(i);
        if (*(u16*)(e + 0x40) & 0x200)
            *(void**)(e + 0x1f4) = Glow_Create(*(u8**)(e + 4));
        Hangar_InitList((u32*)(e + 0x48), (u16)g_ShadowMaterials[RE_ARRAY(0x005F1B90, u8)[i]], 0x005F1C08);
        RE_ARRAY(0x0064840C, u32)[i] = 0;
    }
    Font_LoadEffectMaterials(0);
    Font_Load(g_HangarPool, 0, 3, 0x80);
    Font_Load(g_HangarPool, 2, 3, 0x80);
    Font_AddLayersToPool(0, 0xa);
    Font_AddLayersToPool(2, 0xa);
    Font_SetLayoutMode(2, 0x280, 0);
    Font_SetLayerColour(0, 0, (u8*)0x005F1C00);
    Font_SetLayerColour(0, 1, g_LabelColour);
    Font_SetLayerColour(0, 2, g_LabelColour);
    Font_SetText(0, TextRes_GetString(0x38), 0, -0x140, -0xa3);
    RE_GLOBAL(0x00648494, FontFade*) = FontFade_Create(0, TextRes_GetString(HI_TABLE_KIND[g_HangarPlayerEntry] + 0x18), 0x10, 1, -0x140, 0x75);
    Font_SetLayerColour(2, 0, g_LabelColour);
    Font_SetText(2, TextRes_GetString(0x35), 0, -0x140, -0x82);
    Hangar_CreateLabel(index, HI_TABLE_KIND[g_HangarPlayerEntry]);
}
RE_HOOK(0x004413D5, Hangar_Init);
