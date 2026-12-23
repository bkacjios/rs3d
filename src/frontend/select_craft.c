// frontend/select_craft.c: the hangar (craft select) screen. Only helpers are ported so far;
// Hangar_Init/Run/Draw are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c.
#include "frontend/common.h"
#include "frontend/fonts.h"
#include "frontend/hangar.h"
#ifdef RE_MODERN_RENDERER
#include "bgfx_glue/modern.h"
// The hangar has no lights, its light and shade are painted in: for the sun shadows (lighting "ray traced") a light from
// above, a little aslant. y goes down here (the crafts' shadows at 29.35 are under them). Only what is within 5 units
// shadows: the crafts on the floor (they hover up to 3.35 over it, 3.6 along the light), not the roofs of the bays. Its
// shadows take 55% of the light: the floor is darker than the terrain the shadows' brightness follows elsewhere.
static const f32 s_hangarSun[3] = {0.35f, 1.0f, 0.25f};
#ifdef RE_S30   // shadows fall on terrain only (s30/s30_dev.c): the hangar keeps the game's own
#define HANGAR_SUN() ((void)s_hangarSun)
#define modern_RtShadows() 0
#else
#define HANGAR_SUN() modern_RtNoteSun(s_hangarSun, 5.0f, 0.55f)
#endif
#else
#define HANGAR_SUN() ((void)0)
#endif

RE_VAR(0x0064848C, FontFade *, g_HangarLabel);  // mission name fade at the top of the screen
RE_VAR_DEF(0x0064848C, 0x4, FontFade *, g_HangarLabel);
#define g_HangarLabelCraft RE_GLOBAL(0x0064839C, u8)         // craft whose weapon the label shows
#define g_HangarFadeScale  RE_GLOBAL(0x0064820C, f32)
RE_VAR(0x00648158, LayerPool *, g_HangarPool);
RE_VAR_DEF(0x00648158, 0x4, LayerPool *, g_HangarPool);
#define g_HangarEntryCount RE_GLOBAL(0x00648210, u16)
RE_VAR(0x006482FC, HangarEntry *, g_HangarEntries);  // [HANGAR_ENTRIES]
RE_VAR_DEF(0x006482FC, 0x4, HangarEntry *, g_HangarEntries);
RE_VAR(0x00648500, HangarRoute[6], g_HangarRoutes);
RE_VAR_DEF(0x00648500, 0xd8, HangarRoute[6], g_HangarRoutes);
#define g_HangarParseBuf   ((char*)RE_ADDR(0x00648130))
#define g_LabelColour      ((u8*)RE_ADDR(0x005F1C04))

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
    *outId = g_HangarEntryCount;
    g_HangarEntries[g_HangarEntryCount].name = name;
    g_HangarEntries[g_HangarEntryCount].flags = flags;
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

#define g_HangarCamBlend    RE_GLOBAL(0x00648154, f32)    // position blend 0..1
#define g_HangarTargetBlend RE_GLOBAL(0x006484B4, f32)    // target blend 0..1
RE_VAR(0x006484E0, SpeechQueue *, g_HangarSpeech);
RE_VAR_DEF(0x006484E0, 0x4, SpeechQueue *, g_HangarSpeech);
RE_VAR(0x00648494, FontFade *, g_HangarLabelFade);
RE_VAR_DEF(0x00648494, 0x4, FontFade *, g_HangarLabelFade);
RE_VAR(0x006486C4, void *, g_HangarLevel);
RE_VAR_DEF(0x006486C4, 0x4, void *, g_HangarLevel);
#define g_HangarSpeechTimer RE_GLOBAL(0x00648698, f32)
#define g_HangarSpeechCraft RE_GLOBAL(0x00648690, u8)
#define g_HangarSpoken      RE_ARRAY(0x006484F7, u8)      // per craft: speech already played
#define g_HangarCraftMap    RE_ARRAY(0x005F1A68, u8)      // selected index -> craft
RE_VAR(0x005F1B64, const s16*[9], g_HangarSpeechIds);  // per craft: -1 terminated speech ids

// 00446f7d: pressing a menu key (0xf) arms the craft's briefing speech again; a speech for
// another craft is stopped. After the timer passes 5 s (and < 6 s) the craft's speech queue starts.
__attribute__((noipa)) void __cdecl Hangar_HandleInput(void)
{
    if ((Input_GetMenuKeys(RE_GLOBAL(0x006482F0, u8)) & MENUKEYS_C) != 0) {
        u16 craft = g_HangarCraftMap[RE_GLOBAL(0x006481D8, u8)];
        g_HangarSpoken[craft] = 0;
        if (g_HangarSpeech == NULL) {
            g_HangarSpeechTimer = 5.01f;
        } else if (craft != g_HangarSpeechCraft) {
            Scroller_RequestStop(g_HangarSpeech);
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
    Vec3_Lerp((f32*)RE_ADDR(0x006484B8), (f32*)RE_ADDR(0x006481E0), posOut, Math_SmoothStep(g_HangarCamBlend));
    Vec3_Lerp((f32*)RE_ADDR(0x006486A0), (f32*)RE_ADDR(0x006482D8), targetOut, Math_SmoothStep(g_HangarTargetBlend));
    return !(g_HangarTargetBlend < 1.0f) && !(g_HangarCamBlend < 1.0f);
}
RE_HOOK(0x00447102, Hangar_UpdateCamera);

RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));
#define g_NabooKey RE_GLOBAL(0x00704258, u32)          // key of the Naboo starfighter (koelsch)
#define g_ShadowMaterials RE_ARRAY(0x00704CA0, s16)   // [14] material per craft shadow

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
    HangarEntry* e = &g_HangarEntries[(u16)idx];
    u16 flags = e->flags;
    if ((flags & HANGARF_ALWAYS) == 0) {
        ModelInst* inst = e->inst;
        if (!Frustum_TestBox(&g_HangarView, &inst->nodes[0].local, &inst->def->boxMin.x,
                             &inst->def->boxMax.x, (flags & HANGARF_NO_NEAR) == HANGARF_NO_NEAR)) {
            e->visible = 0;
            return;
        }
    }
    ModelInst* inst = e->inst;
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
#define HANGAR_ENTRY_KIND  RE_ARRAY(0x005F1A58, u8)      // per entry: kind (6 and 8 are optional ones)
#define HANGAR_LIGHT_SIZE  ((const f32*)RE_ADDR(0x005F1BA0))      // [8][3] light scales (x at +0, z at +8)
#define g_HangarLightY     RE_ARRAY(0x00648410, f32)     // [8] last height used to set the light's glow
#define g_HangarOptionA    RE_GLOBAL(0x006482F8, u8)
#define g_HangarOptionB    RE_GLOBAL(0x00648694, u8)
#define g_HangarDt          RE_GLOBAL(0x0064830C, f32)
#define g_HangarClock       RE_GLOBAL(0x006485D8, f32)    // seconds * 30
RE_VAR(0x00648168, HalLight[1], g_HangarLights);
RE_VAR_DEF(0x00648168, 0x58, HalLight[1], g_HangarLights);
#define g_HangarObjCount   RE_GLOBAL(0x006484DC, u16)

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
    for (u8 i = 0; i < 8; i++) {
        u8 idx = HANGAR_LIGHT_ENTRY[i];
        HangarEntry* ent = &g_HangarEntries[idx];
        HalNode* node = &ent->shadow.hal.node;
        f32 pos[3];
        f32 sizeX, sizeZ, radius;
        f32 depth;
        pos[0] = ent->pos.x;
        pos[1] = ent->pos.y;
        pos[2] = ent->pos.z;
        if (g_HangarLightY[i] < pos[1] || g_HangarLightY[i] > pos[1]) {
            Hangar_SetEntryFlag(&ent->shadow.prims, (u8)(s32)(((double)pos[1] - (double)26.0f) / (double)3.3500004f * (double)128.0f +
                                                        (double)130.0f));
            g_HangarLightY[i] = pos[1];
        }
        sizeX = HANGAR_LIGHT_SIZE[i * 3];
        sizeZ = HANGAR_LIGHT_SIZE[i * 3 + 2];
        pos[1] = 29.35f;
        hal_MtxSetScale(&node->local, sizeX, 1.0f, sizeZ);
        hal_MtxRotateZ(&node->local, -ent->rot.z);
        hal_MtxRotateY(&node->local, (f32)((double)ent->rot.y + (double)180.0f));
        hal_MtxAddTranslation(&node->local, pos[0], pos[1], pos[2]);
        radius = sizeX > sizeZ ? sizeX : sizeZ;
        if (!(hal_SphereInView(&g_HangarView, NULL, (HalVec3*)pos, radius, &depth) & 0xff))
            continue;
        if (HANGAR_ENTRY_KIND[idx] == 6 && g_HangarOptionA == 0)
            continue;
        if (HANGAR_ENTRY_KIND[idx] == 8 && g_HangarOptionB == 0)
            continue;
#ifdef RE_MODERN_RENDERER
        if (modern_RtShadows())   // these are the crafts' shadows (g_ShadowMaterials): ray traced instead (HANGAR_SUN)
            continue;
#endif
        Hangar_LinkNode(node);
    }
    for (u8 i = 0; i < g_HangarObjCount; i++) {
        HangarEntry* ent = &g_HangarEntries[i];
        if (!(ent->flags & (HANGARF_SHADOW | HANGARF_SHADOW_OVAL)))
            continue;
        f32 pos[3];
        volatile f32 w, d;
        HalNode* node = &ent->shadow.hal.node;
        ModelDef* box = ent->inst->def;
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
    if (material == (u16)RE_ARRAY(0x00704CA0, s16)[5] || material == (u16)RE_ARRAY(0x00704CA0, s16)[12]) {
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

#define g_HangarPlayerEntry RE_GLOBAL(0x00648164, u8)    // entry that gets the full-strength glow
#define g_HangarPlayerGlow  RE_GLOBAL(0x006481F8, f32)
#define g_HangarSlideA      RE_GLOBAL(0x006485E4, u16)   // entries that slide sideways (flip direction at +-14)
#define g_HangarDriftA      RE_GLOBAL(0x006481F0, u16)   // entries that drift left, wrapping at -50
#define g_HangarDriftB      RE_GLOBAL(0x006484B0, u16)
#define g_HangarOptEntryA   RE_GLOBAL(0x006485DC, u16)   // entry shown only while g_HangarOptionA
#define g_HangarOptEntryB   RE_GLOBAL(0x006485E0, u16)   // entry shown only while g_HangarOptionB

// 0044624c: animate every hangar entry (not flagged 2) and place its model; then frustum-cull it.
void __cdecl Hangar_DrawObjects(void)
{
    for (u32 i = 0; i < g_HangarObjCount; i++) {
        HangarEntry* e = &g_HangarEntries[i];
        u16 flags = e->flags;
        if (flags & HANGARF_STATIC)
            continue;
        HalMatrix* m = &e->inst->nodes[0].local;
        e->prevPos.x = e->pos.x;
        e->prevPos.y = e->pos.y;
        e->prevPos.z = e->pos.z;
        f32 scale = e->scale;
        hal_MtxSetScale(m, scale, scale, scale);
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
                f32 amp = (i == g_HangarPlayerEntry) ? *(f32*)RE_ADDR(0x005F1A44) : 0.5f;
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
        hal_MtxAddTranslation(m, e->pos.x, e->pos.y, e->pos.z);
        if (flags & HANGARF_CRAFT) {
            if (flags & HANGARF_GLOW)
                Glow_Draw(e->glow, (f32*)RE_ADDR(0x005F1A48), (i == g_HangarPlayerEntry) ? g_HangarPlayerGlow : 3.0f);
            if (e->sound.flags != 0) {
                u16 pitch = e->pitch;
                sndFXPitchBend(sndCheckEmitter(&e->sound), pitch);
                e->vel.x = (f32)((double)e->pos.x - (double)e->prevPos.x);
                e->vel.y = (f32)((double)e->pos.y - (double)e->prevPos.y);
                e->vel.z = (f32)((double)e->pos.z - (double)e->prevPos.z);
                snd3d_SetEmitter(&e->sound, &e->pos.x, &e->vel.x, e->volume);
            }
        }
        if ((i == g_HangarOptEntryA && g_HangarOptionA == 0) || (i == g_HangarOptEntryB && g_HangarOptionB == 0) ||
            (flags & HANGARF_NOT_DRAWN))
            continue;
        Hangar_UpdateVisible(i);
    }
}
RE_HOOK(0x0044624C, Hangar_DrawObjects);

#define g_HangarResult      RE_GLOBAL(0x006482F4, s32)    // 0xfffffe = back
#define g_HangarSelected    RE_GLOBAL(0x006481D8, u8)
#define g_HangarCraftLabel  RE_ARRAY(0x005F1A70, u8)      // selected index -> craft
RE_FUNC(0x00568550, void, __thiscall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x0048CD2A, char*, __cdecl, TextRes_GetString, (s32 index));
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


#define HD_STATE     RE_GLOBAL(0x006486B0, u8)         // 0 init, 1 intro, 2 craft select, 3 craft shown, 4 falcon detour, 5 fly in, 6 turn, 7 take off, 8 leaving
#define HD_POS       RE_GLOBAL(0x006481C0, f32)        // position on the spline of the selected craft's camera
#define HD_TARGET    RE_GLOBAL(0x006482EC, f32)        // the same for the look-at spline
#define HD_POSVEL    RE_GLOBAL(0x006481D4, f32)
#define HD_TARGETVEL RE_GLOBAL(0x006481EC, f32)
#define HD_TAB_POS   RE_ARRAY(0x005F1A78, f32)         // [8] spline position at which each craft is shown
#define HD_TAB_TGT   RE_ARRAY(0x005F1A98, f32)
#define HD_ENT(i)    (&g_HangarEntries[i])
#define HD_F(x)      ((double)(x))
#define HD_BITS(a)   RE_AT(a, u32)
#define HD_SEL       g_HangarSelected
#define HD_PLAYER    g_HangarPlayerEntry
#define HD_KINDS     RE_ARRAY(0x005F1A58, u8)
#define HD_LABELS    RE_ARRAY(0x005F1A70, u8)
#define HD_CMAP      RE_ARRAY(0x005F1A68, u8)
#define HD_ROUTE(i)  (&g_HangarRoutes[i])
#define HD_PLAYER_Y  (*(u32*)&HD_ENT(HD_PLAYER)->actor->hdr.pos.y)   // the actor's y of the shown craft
#define HD_KEYS      Input_GetMenuKeys(RE_GLOBAL(0x006482F0, u8))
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
        f32 ldc = Hangar_AbsDiff(HD_TAB_POS[HD_SEL], HD_POS);
        if (!(ldc >= 0.0002f)) {
            f32 le0 = Hangar_AbsDiff(HD_TAB_TGT[HD_SEL], HD_TARGET);
            if (!(le0 >= 0.0002f)) {
                HD_STATE = 3;
                RE_GLOBAL(0x00648404, u8) = HD_SEL;
                HD_PLAYER = HD_CMAP[RE_GLOBAL(0x00648404, u8)];
                HD_BITS(RE_ADDR(0x006485FC)) = HD_PLAYER_Y;
            }
        }
        Hangar_EaseVelocity(HD_POS, HD_TAB_POS[HD_SEL], &HD_POSVEL, 0.13f, 0.004f);
        if (!(Hangar_AbsDiff(HD_TAB_POS[HD_SEL], HD_POS) >= 0.0002f))
            HD_POSVEL = 0;
        Hangar_EaseVelocity(HD_TARGET, HD_TAB_TGT[HD_SEL], &HD_TARGETVEL, 0.17f, 0.007f);
        if (!(Hangar_AbsDiff(HD_TAB_TGT[HD_SEL], HD_TARGET) >= 0.0002f))
            HD_TARGETVEL = 0;
    }
    Hangar_HandleInput();
    first = 0;
    switch (HD_STATE) {
    case 0:
        HD_POS = 0;
        HD_STATE = 1;
        first = 1;
        HD_BITS(RE_ADDR(0x006481F8)) = 0x40400000;   // 3.0
        HD_BITS(RE_ADDR(0x006485FC)) = HD_PLAYER_Y;
        RE_GLOBAL(0x006482E4, u8) = 0;
        HD_BITS(RE_ADDR(0x005F1A44)) = 0x3f000000;   // 0.5
        HD_BITS(RE_ADDR(0x00648698)) = 0;
        RE_GLOBAL(0x00648690, u8) = 0;
        HD_BITS(RE_ADDR(0x0064820C)) = 0;
        RE_GLOBAL(0x0064815C, u8) = 0;
        RE_GLOBAL(0x006484AC, u8) = 1;
        // fall through
    case 1: {
        u16 la8;
        HD_POS = (f32)(HD_F(g_HangarDt) / HD_F(3.0f) + HD_F(HD_POS));
        for (la8 = 0; la8 < 8; la8++) {
            if (HD_CMAP[la8] == HD_PLAYER)
                break;
        }
        if (HD_POS >= 1.0f) {
            HD_SEL = (u8)la8;
            RE_GLOBAL(0x00648404, u8) = HD_SEL;
            HD_BITS(RE_ADDR(0x006481C0)) = ((u32*)RE_ADDR(0x005F1A78))[la8];
            HD_BITS(RE_ADDR(0x006482EC)) = ((u32*)RE_ADDR(0x005F1A98))[la8];
            HD_BITS(RE_ADDR(0x0064820C)) = 0x3f800000;
            HD_STATE = 3;
            goto after;
        }
        RE_GLOBAL(0x0064820C, f32) = Math_SmoothStep(HD_POS);
        hal_SplineEval(&HD_ROUTE(RE_GLOBAL(0x006484AC, u8))->spline, (HalVec3*)RE_ADDR(0x006486A0), ((f32*)RE_ADDR(0x005F1A98))[la8]);
        Hangar_AddOffset(RE_ADDR(0x006486A0), HD_ROUTE(RE_GLOBAL(0x006484AC, u8)));
        hal_SplineEval(&HD_ROUTE(RE_GLOBAL(0x0064815C, u8))->spline, (HalVec3*)RE_ADDR(0x006484B8), ((f32*)RE_ADDR(0x005F1A78))[la8]);
        Hangar_AddOffset(RE_ADDR(0x006484B8), HD_ROUTE(RE_GLOBAL(0x0064815C, u8)));
        if (HD_STATE != 3)
            Vec3_Lerp((f32*)RE_ADDR(0x006484B8), (f32*)(RE_ADDR(0x006483A0) + ((u32)HD_PLAYER - 1) * 0xc), (f32*)RE_ADDR(0x006484B8), Math_SmoothStep(HD_POS));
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
        hal_SplineEval(&HD_ROUTE(RE_GLOBAL(0x006484AC, u8))->spline, (HalVec3*)RE_ADDR(0x006486A0), HD_TARGET);
        Hangar_AddOffset(RE_ADDR(0x006486A0), HD_ROUTE(RE_GLOBAL(0x006484AC, u8)));
        hal_SplineEval(&HD_ROUTE(RE_GLOBAL(0x0064815C, u8))->spline, (HalVec3*)RE_ADDR(0x006484B8), HD_POS);
        Hangar_AddOffset(RE_ADDR(0x006484B8), HD_ROUTE(RE_GLOBAL(0x0064815C, u8)));
        // fall through
    case 3: {
        f32 l118 = HD_KINDS[HD_PLAYER] == 8 ? -1.0f : 1.0f;
        double v = HD_F(g_HangarDt) * HD_F(l118) + HD_F(RE_GLOBAL(0x006485E8, f32));
        RE_GLOBAL(0x006485E8, f32) = (f32)v;
        if (v > 1.0)
            RE_GLOBAL(0x006485E8, f32) = 1.0f;
        if (!(RE_GLOBAL(0x006485E8, f32) >= 0.0f))
            RE_GLOBAL(0x006485E8, f32) = 0;
        if (HD_STATE == 3 && RE_GLOBAL(0x006482E4, u8) != 0)
            goto enter5;
        if (RE_GLOBAL(0x006482E4, u8) == 0 && (HD_KEYS & MENUKEYS_SELECT)) {
            if (!(RE_GLOBAL(0x00648600, u32) & (1u << HD_LABELS[HD_SEL]))) {
                sndFXStart(0x19, 0x5f, 0x40);
            } else if (HD_STATE != 3) {
                sndFXStart(0x18, 0x5f, 0x40);
                RE_GLOBAL(0x006482E4, u8) = 1;
            } else {
                sndFXStart(0x18, 0x5f, 0x40);
                goto enter5;
            }
        }
        goto select;
    }
    case 4: {
        u8 back = !(RE_GLOBAL(0x00648150, f32) >= 0.0f) && !(RE_GLOBAL(0x006484D8, f32) < 0.0f || RE_GLOBAL(0x006484D8, f32) > 0.0f);
        f32* camTarget = back ? (f32*)RE_ADDR(0x00648310) : (f32*)RE_ADDR(0x006484A0);
        f32* camPos = back ? (f32*)RE_ADDR(0x006484E8) : (f32*)RE_ADDR(0x006485F0);
        if (!(Hangar_UpdateCamera(camPos, camTarget, (f32)(HD_F(g_HangarDt) * HD_F(3.5f))) & 0xff))
            goto after;
        {
            f32 ld0 = Math_SmoothStep(RE_GLOBAL(0x006484D8, f32));
            hal_SplineEval(&HD_ROUTE(4)->spline, (HalVec3*)RE_ADDR(0x006485F0), ld0);
            Hangar_AddOffset(RE_ADDR(0x006485F0), HD_ROUTE(4));
            hal_SplineEval(&HD_ROUTE(5)->spline, (HalVec3*)RE_ADDR(0x006484A0), ld0);
            Hangar_AddOffset(RE_ADDR(0x006484A0), HD_ROUTE(5));
        }
        if (RE_GLOBAL(0x00648150, f32) > 0.0f) {
            if (!(RE_GLOBAL(0x006484D8, f32) >= 1.0f)) {
                double v = HD_F(g_HangarDt) / HD_F(5.0f) + HD_F(RE_GLOBAL(0x006484D8, f32));
                RE_GLOBAL(0x006484D8, f32) = (f32)v;
                if (v > 1.0) {
                    RE_GLOBAL(0x006484D8, f32) = 1.0f;
                    FontFade_SetText(g_HangarLabelFade, TextRes_GetString(0x1e));
                    HD_PLAYER = 7;
                    HD_BITS(RE_ADDR(0x006485FC)) = HD_PLAYER_Y;
                    HD_BITS(RE_ADDR(0x00648698)) = 0x40800000;   // 4.0
                }
            } else if (HD_KEYS & MENUKEYS_SELECT) {
                sndFXStart(0x18, 0x5f, 0x40);
                goto enter5;
            } else if (HD_KEYS & MENUKEYS_DOWN) {
                sndFXStart(0x17, 0x64, 0x40);
                HD_BITS(RE_ADDR(0x00648150)) = 0xbf800000;   // -1.0
            }
        } else if (RE_GLOBAL(0x006484D8, f32) < 0.0f || RE_GLOBAL(0x006484D8, f32) > 0.0f) {
            double v = HD_F(RE_GLOBAL(0x006484D8, f32)) - HD_F(g_HangarDt) / HD_F(5.0f);
            RE_GLOBAL(0x006484D8, f32) = (f32)v;
            if (!(v >= 0.0)) {
                RE_GLOBAL(0x006484D8, f32) = 0;
                Hangar_SetCamera((u32*)RE_ADDR(0x006484B8), (u32*)RE_ADDR(0x006486A0));
            }
        } else {
            HD_SEL = RE_GLOBAL(0x00648300, u8);
            RE_GLOBAL(0x00648404, u8) = HD_SEL;
            goto newcraft;
        }
        goto after;
    }
    case 5:
        if (!(HD_KEYS & MENUKEYS_SELECT))
            goto walk5;
    leave:
        if (!(Fade_IsActive() & 0xff)) {
            RE_GLOBAL(0x006482F4, u32) = HD_KINDS[HD_PLAYER];
            Fade_Begin(g_HangarPool, &g_HangarView, 24.0f);
            sndSeqVolume(0, 0x15e, RE_GLOBAL(0x00648490, u32), 1);
            sndVolume(0, 0x15e, 0xfe);
            HD_STATE = 8;
            goto after;
        }
    walk5: {
        HangarEntry* ent;
        if (RE_GLOBAL(0x0064820C, f32) > 0.0f) {
            double v = HD_F(RE_GLOBAL(0x0064820C, f32)) - HD_F(g_HangarDt) * HD_F(200.0f) / HD_F(255.0f);
            RE_GLOBAL(0x0064820C, f32) = (f32)v;
            if (!(v > 0.0))
                RE_GLOBAL(0x0064820C, f32) = 0;
        }
        ent = HD_ENT(HD_PLAYER);
        if (HD_KINDS[HD_PLAYER] == 6) {
            f32 l84 = (f32)(HD_F(ent->routePos) / HD_F(ent->routeTime));
            Vec3_Lerp((f32*)RE_ADDR(0x00648320), (f32*)(RE_ADDR(0x00648330) + ((u32)HD_PLAYER - 1) * 0xc), (f32*)RE_ADDR(0x00648390), Math_SmoothStep(l84));
        } else {
            u32* w = (u32*)(RE_ADDR(0x00648330) + ((u32)HD_PLAYER - 1) * 0xc);
            HD_BITS(RE_ADDR(0x00648320)) = w[0];
            HD_BITS(RE_ADDR(0x00648324)) = w[1];
            HD_BITS(RE_ADDR(0x00648328)) = w[2];
        }
        Hangar_UpdateCamera((f32*)RE_ADDR(0x00648320), &ent->pos.x, g_HangarDt);
        {
            double v = HD_F(g_HangarDt) / HD_F(3.4953814f) + HD_F(RE_GLOBAL(0x0064840C, f32));
            RE_GLOBAL(0x0064840C, f32) = (f32)v;
            if (v > 1.0)
                RE_GLOBAL(0x0064840C, f32) = 1.0f;
        }
        {
            f32 ay = ent->actor->hdr.pos.y;
            if (ay < 26.0f || ay > 26.0f) {
                f32 s = Math_SmoothStep((f32)(1.0 - HD_F(RE_GLOBAL(0x0064840C, f32))));
                ent->actor->hdr.pos.y = (f32)((double)s * (HD_F(RE_GLOBAL(0x006485FC, f32)) - HD_F(26.0f)) + HD_F(26.0f));
                ent->pitch = (u16)(s32)(long long)(HD_F(RE_GLOBAL(0x0064840C, f32)) * HD_F(12032.0f) + HD_F(256.0f));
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
        HD_BITS(RE_ADDR(0x0064840C)) = 0;
        {
            u16 r = (u16)(RE_ARRAY(0x005F1C60, u8)[index] + 2);
            HangarRoute* rt = HD_ROUTE(r);
            ent->route = rt->spline;
            ent->actor->hdr.pos = *rt->origin;
        }
        HD_BITS(RE_ADDR(0x00648200)) = *(u32*)&ent->pos.x;
        HD_BITS(RE_ADDR(0x00648204)) = *(u32*)&ent->pos.y;
        HD_BITS(RE_ADDR(0x00648208)) = *(u32*)&ent->pos.z;
        HD_BITS(RE_ADDR(0x006481C8)) = *(u32*)&ent->rot.x;
        HD_BITS(RE_ADDR(0x006481CC)) = *(u32*)&ent->rot.y;
        HD_BITS(RE_ADDR(0x006481D0)) = *(u32*)&ent->rot.z;
        if (!(RE_GLOBAL(0x006481CC, f32) >= -180.0f))
            RE_GLOBAL(0x006481CC, f32) = (f32)(HD_F(RE_GLOBAL(0x006481CC, f32)) + HD_F(360.0f));
        if (RE_GLOBAL(0x006481CC, f32) > 180.0f)
            RE_GLOBAL(0x006481CC, f32) = (f32)(HD_F(RE_GLOBAL(0x006481CC, f32)) - HD_F(360.0f));
        HD_STATE = 6;
        goto after;
    }
    case 6: {
        HangarEntry* ent;
        double v;
        if (HD_KEYS & MENUKEYS_SELECT)
            goto leave;
        v = HD_F(g_HangarDt) * HD_F(RE_ARRAY(0x005F1AB4, f32)[HD_PLAYER]) + HD_F(RE_GLOBAL(0x0064840C, f32));
        RE_GLOBAL(0x0064840C, f32) = (f32)v;
        if (v > 1.0)
            RE_GLOBAL(0x0064840C, f32) = 1.0f;
        ent = HD_ENT(HD_PLAYER);
        Camera_SplineLookAt(&ent->route, &ent->actor->hdr.pos.x, posOut, anglesOut, 0.0f);
        Vec3_Lerp(&ent->pos.x, (f32*)RE_ADDR(0x00648200), posOut, Math_SmoothStep(RE_GLOBAL(0x0064840C, f32)));
        Vec3_Lerp(&ent->rot.x, (f32*)RE_ADDR(0x006481C8), anglesOut, Math_SmoothStep(RE_GLOBAL(0x0064840C, f32)));
        if (HD_BITS(RE_ADDR(0x0064840C)) == 0x3f800000) {
            HD_BITS(RE_ADDR(0x0064840C)) = 0;
            HD_STATE = 7;
        }
        HD_BITS(RE_ADDR(0x006486A0)) = *(u32*)&ent->pos.x;
        HD_BITS(RE_ADDR(0x006486A4)) = *(u32*)&ent->pos.y;
        HD_BITS(RE_ADDR(0x006486A8)) = *(u32*)&ent->pos.z;
        goto after;
    }
    case 7: {
        HangarEntry* ent;
        double v;
        if (HD_KEYS & MENUKEYS_SELECT)
            goto leave;
        v = HD_F(g_HangarDt) / HD_F(4.2129f) + HD_F(RE_GLOBAL(0x0064840C, f32));
        RE_GLOBAL(0x0064840C, f32) = (f32)v;
        if (v > 1.0)
            RE_GLOBAL(0x0064840C, f32) = 1.0f;
        if (RE_GLOBAL(0x0064840C, f32) > 0.95f && !(Fade_IsActive() & 0xff)) {
            RE_GLOBAL(0x006482F4, u32) = HD_KINDS[HD_PLAYER];
            Fade_Begin(g_HangarPool, &g_HangarView, 24.0f);
            sndSeqVolume(0, 0x190, RE_GLOBAL(0x00648490, u32), 1);
            sndVolume(0, 0x190, 0xfe);
        }
        if (!(RE_GLOBAL(0x005F1A44, f32) >= 3.0f))
            RE_GLOBAL(0x005F1A44, f32) = (f32)(HD_F(g_HangarDt) / HD_F(3.0f) + HD_F(RE_GLOBAL(0x005F1A44, f32)));
        HD_BITS(RE_ADDR(0x006481F8)) = 0x41000000;   // 8.0
        HD_BITS(RE_ADDR(0x006484B8)) = HD_BITS(RE_ADDR(0x00648320));
        RE_GLOBAL(0x006484BC, f32) = (f32)(HD_F(Math_SmoothStep(RE_GLOBAL(0x0064840C, f32))) + HD_F(RE_GLOBAL(0x00648324, f32)));
        RE_GLOBAL(0x006484C0, f32) = (f32)(HD_F(Math_SmoothStep(RE_GLOBAL(0x0064840C, f32))) + HD_F(RE_GLOBAL(0x00648328, f32)));
        ent = HD_ENT(HD_PLAYER);
        HD_BITS(RE_ADDR(0x006486A0)) = *(u32*)&ent->pos.x;
        HD_BITS(RE_ADDR(0x006486A4)) = *(u32*)&ent->pos.y;
        HD_BITS(RE_ADDR(0x006486A8)) = *(u32*)&ent->pos.z;
        Camera_SplineLookAtEx(&ent->route, &ent->actor->hdr.pos.x, &ent->pos.x, &ent->rot.x,
                              ent->routeLean, ent->scale,
                              (f32)(HD_F(Math_SmoothStep((f32)(HD_F(RE_GLOBAL(0x0064840C, f32)) / HD_F(2.0f)))) * HD_F(2.0f)));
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
    Hangar_SetCamera((u32*)RE_ADDR(0x006484B8), (u32*)RE_ADDR(0x006486A0));
    HD_BITS(RE_ADDR(0x0064840C)) = 0;
    Model_SetDrawFlags(HD_ENT(RE_GLOBAL(0x006481F4, u16))->inst, NULL, 0x10000000, 0x20000000);
    HD_STATE = 5;
    if (g_HangarSpeech != NULL)
        Scroller_RequestStop(g_HangarSpeech);
    g_HangarCrossFade.seqId1 = RE_GLOBAL(0x00648408, u32);
    g_HangarCrossFade.songData2 = Audio_GetSongData(4);
    sndSeqCrossFade(&g_HangarCrossFade, (u32*)RE_ADDR(0x00648490));
    if (RE_GLOBAL(0x00704250, u8) > 0x6e)
        sndFXKeyOff(RE_GLOBAL(0x00648128, u32));
    for (u16 i = 1; i <= 8; i++) {
        if (HD_ENT(i)->sound.flags != 0 && i != HD_PLAYER)
            sndRemoveEmitter(&HD_ENT(i)->sound);
    }
select:   // 00443d2c: left / right / the falcon detour key
    if (RE_GLOBAL(0x006482E4, u8) != 0)
        goto after;
    if (HD_KEYS & MENUKEYS_LEFT) {
        do {
            HD_SEL = HD_SEL != 6 ? HD_SEL + 1 : 0;
        } while ((HD_LABELS[HD_SEL] == 5 && RE_GLOBAL(0x00648308, u8) == 0) || (HD_LABELS[HD_SEL] == 8 && g_HangarOptionB == 0));
        goto pick;
    }
    if (HD_KEYS & MENUKEYS_RIGHT) {
        do {
            HD_SEL = HD_SEL != 0 ? HD_SEL - 1 : 6;
        } while ((HD_LABELS[HD_SEL] == 5 && RE_GLOBAL(0x00648308, u8) == 0) || (HD_LABELS[HD_SEL] == 8 && g_HangarOptionB == 0));
        goto pick;
    }
    if ((HD_KEYS & MENUKEYS_UP) && HD_LABELS[RE_GLOBAL(0x00648404, u8)] == 5 && g_HangarOptionA != 0) {
        HD_BITS(RE_ADDR(0x006484E8)) = HD_BITS(RE_ADDR(0x006484B8));
        HD_BITS(RE_ADDR(0x006484EC)) = HD_BITS(RE_ADDR(0x006484BC));
        HD_BITS(RE_ADDR(0x006484F0)) = HD_BITS(RE_ADDR(0x006484C0));
        HD_BITS(RE_ADDR(0x00648310)) = HD_BITS(RE_ADDR(0x006486A0));
        HD_BITS(RE_ADDR(0x00648314)) = HD_BITS(RE_ADDR(0x006486A4));
        HD_BITS(RE_ADDR(0x00648318)) = HD_BITS(RE_ADDR(0x006486A8));
        RE_GLOBAL(0x00648300, u8) = RE_GLOBAL(0x00648404, u8);
        hal_SplineEval(&HD_ROUTE(4)->spline, (HalVec3*)RE_ADDR(0x006485F0), 0.0f);
        Hangar_AddOffset(RE_ADDR(0x006485F0), HD_ROUTE(4));
        hal_SplineEval(&HD_ROUTE(5)->spline, (HalVec3*)RE_ADDR(0x006484A0), 0.0f);
        Hangar_AddOffset(RE_ADDR(0x006484A0), HD_ROUTE(5));
        sndFXStart(0x17, 0x64, 0x40);
        HD_SEL = 7;
        RE_GLOBAL(0x00648404, u8) = HD_SEL;
        HD_BITS(RE_ADDR(0x006484D8)) = 0;
        HD_BITS(RE_ADDR(0x00648150)) = 0x3f800000;
        Hangar_SetCamera((u32*)RE_ADDR(0x006484B8), (u32*)RE_ADDR(0x006486A0));
        if (g_HangarSpeech != NULL) {
            RE_GLOBAL(0x00648690, u8) = RE_ARRAY(0x005F1A6E, u8)[0];
            Scroller_RequestStop(g_HangarSpeech);
        }
        HD_BITS(RE_ADDR(0x00648698)) = 0x41100000;   // 9.0
        HD_STATE = 4;
    }
    goto after;
pick:
    sndFXStart(0x17, 0x64, 0x40);
newcraft:   // 00443e97: back to the free spin with the new craft's name
    HD_STATE = 2;
    HD_BITS(RE_ADDR(0x00648698)) = 0;
    FontFade_SetText(g_HangarLabelFade, TextRes_GetString(HD_LABELS[HD_SEL] + 0x18));
after:   // 00443cf1: aim the camera: yaw and pitch from the position/target difference, then the listener
    yawOld = RE_GLOBAL(0x006484CC, f32);
    diff[0] = (f32)(HD_F(RE_GLOBAL(0x006486A0, f32)) - HD_F(RE_GLOBAL(0x006484B8, f32)));
    diff[1] = (f32)(HD_F(RE_GLOBAL(0x006486A4, f32)) - HD_F(RE_GLOBAL(0x006484BC, f32)));
    diff[2] = (f32)(HD_F(RE_GLOBAL(0x006486A8, f32)) - HD_F(RE_GLOBAL(0x006484C0, f32)));
    dir[0] = diff[0];
    dir[1] = diff[1];
    dir[2] = diff[2];
    dir[1] = 0;
    hal_VecNormalize((HalVec3*)dir);
    // yaw (0x6484cc) from the horizontal direction; the four quadrant tests run one after the other
    if (!(dir[0] >= 0.0f) && !(dir[2] >= 0.0f))
        RE_GLOBAL(0x006484CC, f32) = (f32)(crt_fabs(HD_F(Math_Asin(-dir[0])) * HD_F(57.29578f)) - 180.0);
    if (dir[0] >= 0.0f && !(dir[2] >= 0.0f))
        RE_GLOBAL(0x006484CC, f32) = (f32)(-crt_fabs(HD_F(Math_Asin(dir[0])) * HD_F(57.29578f)) - 180.0);
    if (!(dir[0] >= 0.0f) && dir[2] >= 0.0f)
        RE_GLOBAL(0x006484CC, f32) = (f32)(-crt_fabs(HD_F(Math_Asin(-dir[0])) * HD_F(57.29578f)));
    if (dir[0] >= 0.0f && dir[2] >= 0.0f)
        RE_GLOBAL(0x006484CC, f32) = (f32)crt_fabs(HD_F(Math_Asin(dir[0])) * HD_F(57.29578f));
    if (!(RE_GLOBAL(0x006484CC, f32) >= 0.0f))
        RE_GLOBAL(0x006484CC, f32) = (f32)(HD_F(RE_GLOBAL(0x006484CC, f32)) + HD_F(360.0f));
    hal_MtxSetRotY(&mRotY, -RE_GLOBAL(0x006484CC, f32));
    hal_MtxTransformPoint(&mRotY, (HalVec3*)diff, (HalVec3*)dir);
    dir[0] = 0;
    hal_VecNormalize((HalVec3*)dir);
    // pitch (0x6484c8) from the rotated direction
    if (!(dir[1] >= 0.0f) && !(dir[2] >= 0.0f))
        RE_GLOBAL(0x006484C8, f32) = (f32)(crt_fabs(HD_F(Math_Asin(-dir[2])) * HD_F(57.29578f)) - 270.0);
    if (dir[1] >= 0.0f && !(dir[2] >= 0.0f))
        RE_GLOBAL(0x006484C8, f32) = (f32)(-crt_fabs(HD_F(Math_Asin(-dir[2])) * HD_F(57.29578f)) - 90.0);
    if (!(dir[1] >= 0.0f) && dir[2] >= 0.0f)
        RE_GLOBAL(0x006484C8, f32) = (f32)(-crt_fabs(HD_F(Math_Asin(dir[2])) * HD_F(57.29578f)) - 270.0);
    if (dir[1] >= 0.0f && dir[2] >= 0.0f)
        RE_GLOBAL(0x006484C8, f32) = (f32)(crt_fabs(HD_F(Math_Asin(dir[2])) * HD_F(57.29578f)) - 90.0);
    {
        double d = HD_F(RE_GLOBAL(0x006484CC, f32)) - HD_F(yawOld);
        yawDelta = (f32)d;
        if (d > HD_F(180.0f))
            yawDelta = (f32)(HD_F(yawDelta) - HD_F(360.0f));
        if (!(yawDelta >= -180.0f))
            yawDelta = (f32)(HD_F(yawDelta) + HD_F(360.0f));
        yawDelta = HD_STATE == 1 ? 0.0f : (f32)(HD_F(yawDelta) * HD_F(0.5f) + HD_F(RE_GLOBAL(0x006484D0, f32)));
        RE_GLOBAL(0x006484D0, f32) = first != 0 ? 0.0f : (f32)(HD_F(yawDelta) * HD_F(337.5f) / HD_F(360.0f));
    }
    hal_MtxIdentity(&mCam);
    hal_MtxRotateZ(&mCam, RE_GLOBAL(0x006484D0, f32));
    hal_MtxRotateX(&mCam, RE_GLOBAL(0x006484C8, f32));
    hal_MtxRotateY(&mCam, RE_GLOBAL(0x006484CC, f32));
    {
        double x0 = HD_F(RE_GLOBAL(0x006484B8, f32));
        RE_GLOBAL(0x005F1A48, f32) = (f32)(crt_sin(HD_F(g_HangarClock) / HD_F(21.0f)) * 0.10999999940395355 + x0);
        HD_BITS(RE_ADDR(0x005F1A4C)) = HD_BITS(RE_ADDR(0x006484BC));
        double z0 = HD_F(RE_GLOBAL(0x006484C0, f32));
        RE_GLOBAL(0x005F1A50, f32) = (f32)(crt_sin(HD_F(g_HangarClock) / HD_F(27.0f)) * 0.09000000357627869 + z0);
    }
    hal_MtxAddTranslation(&mCam, RE_GLOBAL(0x005F1A48, f32), RE_GLOBAL(0x005F1A4C, f32), RE_GLOBAL(0x005F1A50, f32));
    HD_BITS(RE_ADDR(0x006486B8)) = HD_BITS(RE_ADDR(0x005F1A48));
    HD_BITS(RE_ADDR(0x006486BC)) = HD_BITS(RE_ADDR(0x005F1A4C));
    HD_BITS(RE_ADDR(0x006486C0)) = HD_BITS(RE_ADDR(0x005F1A50));
    HD_BITS(RE_ADDR(0x005F1B10)) = ((u32*)&mCam)[2];
    HD_BITS(RE_ADDR(0x005F1B14)) = ((u32*)&mCam)[5];
    HD_BITS(RE_ADDR(0x005F1B18)) = ((u32*)&mCam)[8];
    RE_GLOBAL(0x005F1B00, f32) = -((f32*)&mCam)[1];
    RE_GLOBAL(0x005F1B04, f32) = -((f32*)&mCam)[4];
    RE_GLOBAL(0x005F1B08, f32) = -((f32*)&mCam)[7];
    if (RE_GLOBAL(0x00648304, u8) == 0) {
        sndAddListener(&g_HangarListener, (HalVec3*)RE_ADDR(0x006486B8), (HalVec3*)RE_ADDR(0x005F1B10), (HalVec3*)RE_ADDR(0x005F1B10), (HalVec3*)RE_ADDR(0x005F1B00), 2.0f, 2.0f, 200.0f, 0, 0x7f);
        RE_GLOBAL(0x00648304, u8) = 1;
    }
    sndUpdateListener(&g_HangarListener, (HalVec3*)RE_ADDR(0x006486B8), (HalVec3*)RE_ADDR(0x005F1B10), (HalVec3*)RE_ADDR(0x005F1B10), (HalVec3*)RE_ADDR(0x005F1B00), 0x7f);
    hal_MtxInverse(&g_HangarView.matrix, &mCam);
    // wing animation of the x-wing (flag 0x10000000 on its nodes "wngrot_a/b") while a craft rests
    if (!(HD_POSVEL < 0.0f || HD_POSVEL > 0.0f) && !(HD_TARGETVEL < 0.0f || HD_TARGETVEL > 0.0f) && HD_STATE == 3) {
        if (RE_GLOBAL(0x00648160, u8) != HD_PLAYER) {
            if (HD_KINDS[HD_PLAYER] != 0) {
                Model_SetDrawFlags(HD_ENT(HD_PLAYER)->inst, NULL, 0x20000000, 0x10000000);
                Particle_UncacheModel(HD_ENT(HD_PLAYER)->inst);
                RE_GLOBAL(0x00648160, u8) = HD_PLAYER;
            } else {
                ModelNode* n = Model_FindNode(HD_ENT(RE_GLOBAL(0x006481F4, u16))->inst, "wngrot_a", NULL);
                Model_SetDrawFlags(NULL, n->objects->source, 0x20000000, 0x10000000);
                n = Model_FindNode(HD_ENT(RE_GLOBAL(0x006481F4, u16))->inst, "wngrot_b", NULL);
                Model_SetDrawFlags(NULL, n->objects->source, 0x20000000, 0x10000000);
                Particle_UncacheModel(HD_ENT(RE_GLOBAL(0x006481F4, u16))->inst);
            }
        }
    } else if (RE_GLOBAL(0x00648160, u8) != 0) {
        if (HD_KINDS[RE_GLOBAL(0x00648160, u8)] != 0) {
            Model_SetDrawFlags(HD_ENT(RE_GLOBAL(0x00648160, u8))->inst, NULL, 0x10000000, 0x20000000);
            Particle_UncacheModel(HD_ENT(RE_GLOBAL(0x00648160, u8))->inst);
            RE_GLOBAL(0x00648160, u8) = 0;
        } else {
            ModelNode* n = Model_FindNode(HD_ENT(RE_GLOBAL(0x006481F4, u16))->inst, "wngrot_a", NULL);
            Model_SetDrawFlags(NULL, n->objects->source, 0x10000000, 0x20000000);
            n = Model_FindNode(HD_ENT(RE_GLOBAL(0x006481F4, u16))->inst, "wngrot_b", NULL);
            Model_SetDrawFlags(NULL, n->objects->source, 0x10000000, 0x20000000);
            Particle_UncacheModel(HD_ENT(RE_GLOBAL(0x006481F4, u16))->inst);
            RE_GLOBAL(0x00648160, u8) = 0;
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
    g_HangarView.root = NULL;
    g_HangarView.bitmaps = NULL;
    Hangar_UpdateLights();
    Hangar_UpdateVisible(RE_GLOBAL(0x006481F0, u16));
    Hangar_UpdateVisible(RE_GLOBAL(0x006484B0, u16));
    if (RE_GLOBAL(0x006484DC, u16) == 0x30)
        Hangar_UpdateVisible(RE_GLOBAL(0x0064869C, u16));
    hal_SetBorderFlagA(1);
    hal_SetBorderFlagC(0);
    hal_SetBorderFlagB(1);
    for (s32 i = 0; i < (s32)RE_GLOBAL(0x006484DC, u16); i++) {
        u16 f = g_HangarEntries[i].flags;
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
    for (s32 i = 0; i < (s32)RE_GLOBAL(0x006484DC, u16); i++) {
        u16 f = g_HangarEntries[i].flags;
        if (!(f & HANGARF_NOT_DRAWN) && (f & HANGARF_STATIC) && !(f & HANGARF_FIRST))
            Hangar_UpdateVisible((u16)i);
    }
    HANGAR_SUN();
    hal_RenderView(&g_HangarView);
    hal_TerminateFrameDL();
    hal_EndFrame();
    if ((Input_GetMenuKeys(RE_GLOBAL(0x006482F0, u8)) & MENUKEY_CANCEL) && !Fade_IsActive()) {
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
RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol));
RE_FUNC(0x004339A3, void, __cdecl, Font_LoadEffectMaterials, (s8 skipSolid));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059ED00, size_t, __cdecl, crt_strlen, (const char* s));

#define HI_FILE "D:\\Scoundrel\\Code\\RoguePC\\src\\frontend\\select_craft.c"
#define HI_ENT(i)       (&g_HangarEntries[i])
#define HI_TABLE_KIND   RE_ARRAY(0x005F1A58, u8)       // per entry: craft (0..8), see the emitter switch
#define HI_TABLE_LEVEL  RE_ARRAY(0x005F1A59, u8)       // the same table one byte on (compared with the level)
RE_VAR(0x005F1C10, const char*[20], HI_PLANET_NAME);  // per level: planet entry name ("+e_tatooine"...)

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
    StaticActor* g;
    StaticActor* spl;
    u32 lastOne;

    if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_CAR)) {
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
    RE_GLOBAL(0x00648308, u8) = (Level_GetCraftMask(index) & CRAFTBIT_FALCON) != 0;
    g_HangarOptionA = (Level_GetCraftMask(index) & CRAFTBIT_TIE) != 0;
#ifdef RE_V10
    g_HangarOptionB = g_NabooKey != 0;
    if (g_HangarOptionB != 0 && RE_ARRAY(0x005F8498, u32)[index] != 4)   // g_LevelDefaultCraft
        RE_GLOBAL(0x00648600, u32) |= 0x100;
    g_HangarOptionB = 0;                        // 1.0 always takes the Naboo starfighter out again
    RE_GLOBAL(0x00648600, u32) &= ~0x100u;
#else
    g_HangarOptionB = 1;
#endif
    RE_GLOBAL(0x00704FE4, u32) = 0;    // g_RenderFrameCount
    g_HangarClock = 0.0f;
    RE_GLOBAL(0x006485E8, u32) = 0x3f800000;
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
    g_HangarLights[0].type = 0;
    g_HangarLights[0].color[0] = 3.9f;
    g_HangarLights[0].color[1] = 3.5f;
    g_HangarLights[0].color[2] = 3.1f;
    g_HangarLevel = L3d_Load("frontend/hangar");
    if (g_HangarLevel == NULL)
        gsys_AssertFail("hangar_level != NULL", HI_FILE, 0x211);
    g_HangarEntryCount = 0;
    g_HangarEntries = gsys_malloc(HANGAR_ENTRIES * sizeof(HangarEntry), 0);
    if (g_HangarEntries == NULL)
        gsys_AssertFail("hangar_objs", HI_FILE, 0x216);
    g_HangarObjCount = 0x30;
    Hangar_AddEntry((u16*)RE_ADDR(0x006486AC), "+hangar_pc", HANGARF_STATIC | HANGARF_FIRST | HANGARF_ALWAYS);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "+snowspeeder", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry((u16*)RE_ADDR(0x006481F4), "+xwing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "+awing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "+ywing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "+vwing", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "+falcon", 0x20 | HANGARF_CRAFT | HANGARF_GLOW);
    Hangar_AddEntry((u16*)RE_ADDR(0x006485DC), "+tie_inter", 0x20 | HANGARF_CRAFT | HANGARF_WOBBLE);
    Hangar_AddEntry((u16*)RE_ADDR(0x006485E0), "+koelsch", 0x20 | HANGARF_CRAFT | HANGARF_GLOW | HANGARF_WOBBLE);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-r2d2*1", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_BIG);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-r2d2*2", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_BIG);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-gt_rprun*1", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-gt_rprun*2", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-gt_rprun*3", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-gt_rprun*4", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-gt_rprun*5", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-gt_rprun*6", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-gt_rprun*7", HANGARF_SHADOW_OVAL | HANGARF_SHADOW_SMALL);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-platform#1", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-platform#2", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-platform#3", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-platform#4", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-platform#6", HANGARF_STATIC | HANGARF_SHADOW);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-redbox#1", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-redbox#2", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-redbox#3", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-redbox#4", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-redbox#5", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-redbox#6", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-container#1", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-container#2", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-container#3", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-container#4", HANGARF_STATIC);
    Hangar_AddEntry((u16*)RE_ADDR(0x006485E4), "-roof", 0);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-floor_fl", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-floor_fr", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-floor_bl", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-floor_br", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-ceiling", HANGARF_STATIC | HANGARF_FIRST | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-int_ceiling", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-int_front", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-int_west", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-int_east", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484D4), "-int_south", HANGARF_STATIC | HANGARF_NO_NEAR);
    Hangar_AddEntry((u16*)RE_ADDR(0x006481F0), "-transport*1", 0x20 | HANGARF_NOT_DRAWN);
    Hangar_AddEntry((u16*)RE_ADDR(0x006484B0), "-transport*2", 0x20 | HANGARF_NOT_DRAWN);
    Hangar_AddEntry((u16*)RE_ADDR(0x006482E8), "-stars", 0x20 | HANGARF_STATIC | HANGARF_FIRST);
    Hangar_AddEntry((u16*)RE_ADDR(0x0064869C), HI_PLANET_NAME[index], 0x20 | HANGARF_STATIC | HANGARF_NOT_DRAWN);
    if (g_HangarEntryCount != 0x30)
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
    RE_GLOBAL(0x00648498, u16) = TexAnim_Load("rp_run", "reb_stuff/r_pilot_anm");
    TexAnim_Play(RE_GLOBAL(0x00648498, u16), 12.0f, 0);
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
        else
            model = Hangar_ParseLabel(name);
        e->inst = Model_CreateInst(model);
        if (e->inst == NULL)
            gsys_AssertFail("hangar_objs[i].Inst != NULL", HI_FILE, 0x28e);
        e->inst->lodDist = (void*)RE_ADDR(0x005F1A40);
        const char* actorName;
        if (i == RE_GLOBAL(0x0064869C, u16))
            actorName = "planet";
        else
            actorName = name + 1;
        g = (StaticActor*)Actor_FindIn(g_HangarLevel, actorName);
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
        if (i == RE_GLOBAL(0x0064869C, u16)) {   // the planet: placed by the level's table
            s32 px = (RE_ARRAY(0x005F1C60, u8)[index] != 0 ? 0x24 : 0) - 0x12;
            e->pos.x = (f32)px;
            e->pos.y = 22.0f;
            e->pos.z = 55.0f;
            *(u32*)&e->scale = RE_ARRAY(0x005F1C78, u32)[index];
        }
        e->slideBack = 0;
        crt_sprintf(buf, "%s_route", name + 1);
        spl = (StaticActor*)Actor_GetPosition(g_HangarLevel, &e->route, buf);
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
            Model_SetDrawFlags(e->inst, NULL, 0x40000, 0);
        if (e->flags & HANGARF_STATIC) {
            HalMatrix* m = &e->inst->nodes[0].local;
            hal_MtxSetScale(m, e->scale, e->scale, e->scale);
            hal_MtxRotateX(m, e->rot.x);
            hal_MtxRotateY(m, e->rot.y);
            hal_MtxRotateZ(m, e->rot.z);
            hal_MtxAddTranslation(m, e->pos.x, e->pos.y, e->pos.z);
        }
        if (e->flags & (HANGARF_SHADOW | HANGARF_SHADOW_OVAL))
            Hangar_InitList(&e->shadow, (u16)g_ShadowMaterials[((e->flags & HANGARF_SHADOW_OVAL) != 0 ? 0xa : 0xb)], (const u8*)RE_ADDR(0x005F1C08));
    }
    Model_SetDrawFlags(g_HangarEntries[g_HangarDriftA].inst, NULL, 0x60000, 0);
    Model_SetDrawFlags(g_HangarEntries[g_HangarDriftB].inst, NULL, 0x60000, 0);
    if (g_HangarObjCount == 0x30)
        Model_SetDrawFlags(g_HangarEntries[RE_GLOBAL(0x0064869C, u16)].inst, NULL, 0x60000, 0);
    for (u32 i = 0; i < 6; i++) {
        HangarRoute* r = &g_HangarRoutes[i];
        crt_sprintf(buf, "camroute_%ld", i);
        spl = (StaticActor*)Actor_GetPosition(g_HangarLevel, &r->spline, buf);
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
            loc = (StaticActor*)Actor_FindIn(g_HangarLevel, buf);
            if (loc == NULL)
                gsys_AssertFail("loc", HI_FILE, 0x2e2);
            *(u32*)(RE_ADDR(0x006483A0) + i * 0xc) = *(u32*)&loc->hdr.pos.x;
            *(u32*)(RE_ADDR(0x006483A4) + i * 0xc) = *(u32*)&loc->hdr.pos.y;
            *(u32*)(RE_ADDR(0x006483A8) + i * 0xc) = *(u32*)&loc->hdr.pos.z;
        }
        if (i < 9) {
            crt_sprintf(buf, "camwatch_%ld", i);
            loc = (StaticActor*)Actor_FindIn(g_HangarLevel, buf);
            if (loc == NULL)
                gsys_AssertFail("loc", HI_FILE, 0x2e9);
            *(u32*)(RE_ADDR(0x00648330) + i * 0xc) = *(u32*)&loc->hdr.pos.x;
            *(u32*)(RE_ADDR(0x00648334) + i * 0xc) = *(u32*)&loc->hdr.pos.y;
            *(u32*)(RE_ADDR(0x00648338) + i * 0xc) = *(u32*)&loc->hdr.pos.z;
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
        HangarEntry* e = HI_ENT(i);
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
            e->sound.flags = 0;
            e->pitch = 0x100;
            continue;
        }
        sndAddEmitter(&e->sound, &e->pos, &e->vel, 10.0f, 0.7f, 0xf, fx, 0x5a, 0);
        e->volume = 0x5a;
        e->pitch = 0x100;
    }
    RE_GLOBAL(0x00648304, u8) = 0;
    RE_GLOBAL(0x006486B0, u8) = 0;
    Hangar_Draw(index);
    for (u32 i = 1; i <= 8; i++) {
        HangarEntry* e = HI_ENT(i);
        if (e->flags & HANGARF_GLOW)
            e->glow = Glow_Create(e->inst);
        Hangar_InitList(&e->shadow, (u16)g_ShadowMaterials[RE_ARRAY(0x005F1B90, u8)[i]], (const u8*)RE_ADDR(0x005F1C08));
        RE_ARRAY(0x0064840C, u32)[i] = 0;
    }
    Font_LoadEffectMaterials(0);
    Font_Load(g_HangarPool, 0, 3, 0x80);
    Font_Load(g_HangarPool, 2, 3, 0x80);
    Font_AddLayersToPool(0, 0xa);
    Font_AddLayersToPool(2, 0xa);
    Font_SetLayoutMode(2, 0x280, 0);
    Font_SetLayerColour(0, 0, (u8*)RE_ADDR(0x005F1C00));
    Font_SetLayerColour(0, 1, g_LabelColour);
    Font_SetLayerColour(0, 2, g_LabelColour);
    Font_SetText(0, TextRes_GetString(0x38), 0, -0x140, -0xa3);
    g_HangarLabelFade = FontFade_Create(0, TextRes_GetString(HI_TABLE_KIND[g_HangarPlayerEntry] + 0x18), 0x10, 1, -0x140, 0x75);
    Font_SetLayerColour(2, 0, g_LabelColour);
    Font_SetText(2, TextRes_GetString(0x35), 0, -0x140, -0x82);
    Hangar_CreateLabel(index, HI_TABLE_KIND[g_HangarPlayerEntry]);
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
