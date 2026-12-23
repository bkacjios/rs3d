// frontend/scroller.c: Star Wars opening crawl / planet scroller. Helpers only; Scroller_Run
// (0043ec30) is still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\scroller.c.
#include "frontend/common.h"
#include "frontend/fonts.h"
#include "frontend/scroller.h"
#include "frontend/title.h"
#include <stddef.h>
RE_VAR(0x005F14E0, const char*[16], g_ScrollerCraftPackages);
RE_VAR(0x005F14A0, const char*[16], g_ScrollerCraftModels);

RE_VAR(0x00648034, void *, scroller_level);
RE_VAR_DEF(0x00648034, 0x4, void *, scroller_level);
RE_VAR(0x00647D20, LayerPool *, g_ScrollerBufB);
RE_VAR_DEF(0x00647D20, 0x4, LayerPool *, g_ScrollerBufB);
RE_VAR(0x00647D24, LayerPool *, g_ScrollerBufC);
RE_VAR_DEF(0x00647D24, 0x4, LayerPool *, g_ScrollerBufC);
#define g_ScrollerMatrix RE_GLOBAL(0x00647D28, HalMatrix)
RE_VAR(0x006480C8, HalView, g_ScrollerView);
RE_VAR_DEF(0x006480C8, 0x5c, HalView, g_ScrollerView);
RE_VAR(0x00648038, ScrollerLetter *, Letters);
RE_VAR_DEF(0x00648038, 0x4, ScrollerLetter *, Letters);
#define g_ScrollerTextIds      RE_ARRAY(0x005F1498, u8)   // [4] string of each chapter's text
#define g_ScrollerTextColour     RE_ARRAY(0x005F1520, u8)   // rgba of the letters; rgb of the logo model
#define g_ScrollerLodDist      RE_ARRAY(0x005F1528, f32)   // 32000.0: level of detail distances of the crafts (ModelInst.lodDist)
#define k_strPkgXwing          RE_ARRAY(0x005F195C, const char)   // "pl_crafts/xwing"
#define k_strModelXwing        RE_ARRAY(0x005F196C, const char)   // "xwing"
#define k_strPkgYwing          RE_ARRAY(0x005F1974, const char)   // "pl_crafts/ywing"
#define k_strModelYwing        RE_ARRAY(0x005F1984, const char)   // "ywing"
#define k_strPkgAwing          RE_ARRAY(0x005F198C, const char)   // "pl_crafts/awing"
#define k_strModelAwing        RE_ARRAY(0x005F199C, const char)   // "awing"
#define k_strPkgVwing          RE_ARRAY(0x005F19A4, const char)   // "pl_crafts/vwing"
#define k_strModelVwing        RE_ARRAY(0x005F19B4, const char)   // "vwing"
#define k_strPkgSnowspeeder    RE_ARRAY(0x005F19BC, const char)   // "pl_crafts/snowspeeder"
#define k_strModelSnowspeeder  RE_ARRAY(0x005F19D4, const char)   // "snowspeeder"
#define k_strPkgFalcon         RE_ARRAY(0x005F19E0, const char)   // "pl_crafts/falcon"
#define k_strModelFalcon       RE_ARRAY(0x005F19F4, const char)   // "falcon"
#define k_strPkgTie            RE_ARRAY(0x005F19FC, const char)   // "imp_stuff/tieinter"
#define k_strModelTie          RE_ARRAY(0x005F1A10, const char)   // "tie_inter"
#define k_strPkgT16            RE_ARRAY(0x005F1A1C, const char)   // "pl_crafts/t16"
#define k_strModelT16          RE_ARRAY(0x005F1A2C, const char)   // "t16"
#define k_strPkgKoelsch        RE_ARRAY(0x005F1A30, const char)   // "koelsch"
#define k_strModelKoelsch      RE_ARRAY(0x005F1A38, const char)   // "koelsch"
#define g_ScrollerReverb       RE_GLOBAL(0x00648008, ReverbParams)   // for snd_HwCallIfActive
// a field of it, each written on its own as in the original
#define SCROLLER_REVERB(field) (*(__typeof__(g_ScrollerReverb.field)*)(RE_ADDR(0x00648008) + offsetof(ReverbParams, field)))
#define g_ScrollerSong         RE_GLOBAL(0x00648030, u32)   // sequence of the text's music (group 2, song 2)

RE_FUNC(0x00593BAB, void, __cdecl, snd_HwCallLocked, (void));
RE_FUNC(0x0056E970, u8, __fastcall, hal_UncacheObject, (void* obj));
RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00568400, void, __fastcall, hal_MtxInverse, (HalMatrix* out, HalMatrix* in));

// 0043ec20: fade a speech queue out
void __cdecl Scroller_RequestStop(SpeechQueue* q)
{
    q->fadingOut = 1;
}
RE_HOOK(0x0043EC20, Scroller_RequestStop);

// 00440b36
void __cdecl Scroller_HwCallLocked(void)
{
    snd_HwCallLocked();
}
RE_HOOK(0x00440B36, Scroller_HwCallLocked);

// 0043f8ef: free the scroller's buffers and detach font 3
void __cdecl Scroller_Free(void)
{
    gsys_free(scroller_level);
    Font_Detach(3);
    gsys_free(g_ScrollerBufB);
    gsys_free(g_ScrollerBufC);
}
RE_HOOK(0x0043F8EF, Scroller_Free);

// 0043f921: scale 0.625 / 0.625 / 1, translate y by `y`, store the inverse in the view matrix
__attribute__((noinline)) HalMatrix* __cdecl Scroller_SetMatrix(f32 y)
{
    hal_MtxSetScale(&g_ScrollerMatrix, 0.625f, 0.625f, 1.0f);
    hal_MtxAddTranslation(&g_ScrollerMatrix, 0.0f, y, 0.0f);
    hal_MtxInverse(&g_ScrollerView.matrix, &g_ScrollerMatrix);
    return &g_ScrollerMatrix;
}
RE_HOOK(0x0043F921, Scroller_SetMatrix);

// 004402cb: queue every line's display list for freeing
void __cdecl Scroller_UncacheObjects(HalNode* node)
{
    for (HalObject* o = node->objects; o; o = o->next)
        hal_UncacheObject(o);
}
RE_HOOK(0x004402CB, Scroller_UncacheObjects);

// 004402f4: free all lines (each with its vertices) and the shared letter buffer
void __cdecl Scroller_FreeObjects(HalNode* node)
{
    ScrollerLine* o = (ScrollerLine*)node->objects;
    while (o) {
        ScrollerLine* next = (ScrollerLine*)o->obj.next;
        void* buf = o->Verts;
        if (buf)
            gsys_free(buf);
        gsys_free(o);
        o = next;
    }
    gsys_free(Letters);
}
RE_HOOK(0x004402F4, Scroller_FreeObjects);

// 00440346: append a letter to the meshes of a line
__attribute__((noinline)) void __cdecl Scroller_AddRow(ScrollerLine* line, HalMesh* mesh)
{
    HalMesh* last = line->obj.prims;
    if (!last) {
        line->obj.prims = mesh;
        return;
    }
    while (last->next)
        last = last->next;
    last->next = mesh;
    mesh->prev = last;
}
RE_HOOK(0x00440346, Scroller_AddRow);

// 0044038e: append a line to the objects of the node
__attribute__((noinline)) void __cdecl Scroller_AddObject(HalNode* node, HalObject* obj)
{
    HalObject* last = node->objects;
    if (!last) {
        node->objects = obj;
        return;
    }
    while (last->next)
        last = last->next;
    last->next = obj;
    obj->prev = last;
}
RE_HOOK(0x0044038E, Scroller_AddObject);

RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (void* inst));
RE_FUNC(0x0056E9C0, u32, __fastcall, hal_SetDefaultRenderMode, (u32 mode));
RE_FUNC(0x0056EA30, u32, __fastcall, hal_SetFogColor, (u32 r, u32 g, u32 b));
RE_FUNC(0x0056EA60, u8, __fastcall, hal_EnableFog, (u8 on));
RE_FUNC(0x004CAB56, void*, __cdecl, L3d_LoadScene, (const char* name));

// 0043f809: set up the crawl: view, render mode, fog, font 3 in its own pool and the "starwars" scene
void __cdecl Scroller_InitView(void)
{
    g_ScrollerView.lights = NULL;
    g_ScrollerView.bitmaps = NULL;
    g_ScrollerView.backBitmaps = NULL;
    g_ScrollerView.width = 0x280;
    g_ScrollerView.height = 0x12c;
    g_ScrollerView.centerX = 0x140;
    g_ScrollerView.centerY = 0x96;
    g_ScrollerView.fovDeg = 45.0f;
    g_ScrollerView.zNear = 0.1171875f;
    g_ScrollerView.zFar = 78.125f;
    hal_SetDefaultRenderMode(0);
    hal_SetFogColor(0, 0, 0);
    hal_EnableFog(1);
    g_ScrollerBufC = LayerPool_Create(8);
    g_ScrollerBufB = LayerPool_Create(8);
    Font_Load(g_ScrollerBufC, 3, 1, 0x10);
    scroller_level = L3d_LoadScene("frontend/starwars");
    FE_ASSERT(scroller_level != NULL, "scroller_level != NULL", "scroller.c", 0x1de);
}
RE_HOOK(0x0043F809, Scroller_InitView);

RE_VAR(0x00647D58, ScrollerModel[SCROLLER_MAX_OBJ], scroller_objs); // title, logo
RE_VAR_DEF(0x00647D58, 0x60, ScrollerModel[SCROLLER_MAX_OBJ], scroller_objs);
RE_VAR(0x00647DC8, ScrollerCraft[4], fly_objs);
RE_VAR_DEF(0x00647DC8, 0x240, ScrollerCraft[4], fly_objs);

// 0044112f: free the model instances of the two fly-by slots and of the first N craft rows
// (N from a per-fly-by table)
#define g_FlyByCraftCount ((const u8*)RE_ADDR(0x005F149C))   // [fly-by] craft count; row table at 0x5f14a0: 4 name pointers
void __cdecl Scroller_FreeFlyBy(u32 idx)
{
    for (u8 i = 0; i < SCROLLER_MAX_OBJ; i++) {
        ModelInst* inst = scroller_objs[i].Inst;
        if (inst)
            Model_FreeInst(inst);
    }
    for (u8 i = 0; i < g_FlyByCraftCount[idx & 0xff]; i++)
        Model_FreeInst(fly_objs[i].inst);
}
RE_HOOK(0x0044112F, Scroller_FreeFlyBy);

// 004411cf: remember the player's craft (GameInfo.craft at 0x704221, 0..8) for scroller row `row`.
// Each row (0x10 bytes at 0x5f14a0) keeps a name at +0 and, at +0x40 (0x5f14e0), up to four craft
// strings; the craft's string is appended unless it is already listed. The two strings per craft
// are 0x5f195c.. literals in the original's data.
void __cdecl Scroller_LoadPlayerCraft(u8 row)
{
    static const char* const listed[9] = {k_strPkgXwing, k_strPkgYwing, k_strPkgAwing, k_strPkgVwing, k_strPkgSnowspeeder, k_strPkgFalcon, k_strPkgTie, k_strPkgT16, k_strPkgKoelsch};
    static const char* const named[9] = {k_strModelXwing, k_strModelYwing, k_strModelAwing, k_strModelVwing, k_strModelSnowspeeder, k_strModelFalcon, k_strModelTie, k_strModelT16, k_strModelKoelsch};
    u8 craft = g_GameInfo.craft;
    if (craft > 8)
        return;
    const char* a = listed[craft];
    const char* b = named[craft];
    g_ScrollerCraftModels[(u32)row * 4] = b;
    for (u8 k = 0; k < 4; k++) {
        const char** slot = &g_ScrollerCraftPackages[(u32)row * 4 + k];
        if (*slot == NULL) {
            *slot = a;
            return;
        }
        if (strcmp(*slot, a) == 0)
            return;
    }
}
RE_HOOK(0x004411CF, Scroller_LoadPlayerCraft);

// 00440135: initialise one letter: a mesh of one quad with the whole material `tex` on it, vertices
// `base`..base + 3, and fill `verts` with the four corners ((i - 0.5) * sx + x0, (j - 0.5) * sy + y0, 0)
__attribute__((noinline)) void __cdecl Scroller_InitRow(ScrollerLetter* row, u16 tex, f32 x0, f32 y0, f32 sx, f32 sy, f32* verts, u16 base, const u32* flags)
{
    ShadowPoly* q = &row->quad;
    row->mesh.prev = NULL;
    row->mesh.next = NULL;
    row->mesh.polys = q;
    row->mesh.count = 1;
    q->flags = HALPOLY_TEXTURED | HALPOLY_QUAD;
    q->offsets = 0x0a0c9005;
    q->flags |= HALPOLY_TRANSLUCENT | HALPOLY_ONE_SIDED;
    q->pad08 = 0;
    q->material = tex;
    q->vtx[0] = base;
    q->vtx[1] = (u16)(base + 1);
    q->vtx[2] = (u16)(base + 3);
    q->vtx[3] = (u16)(base + 2);
    q->uv[3][0] = 0;
    q->uv[1][1] = 0;
    q->uv[0][1] = 0;
    q->uv[0][0] = 0;
    q->uv[3][1] = 0xfc0;
    q->uv[2][1] = 0xfc0;
    q->uv[2][0] = 0xfc0;
    q->uv[1][0] = 0xfc0;
    memcpy(q->rgba, flags, sizeof q->rgba);
    s32 k = 0;
    for (s32 j = 0; j < 2; j++) {
        for (s32 i = 0; i < 2; i++) {
            verts[k * 3] = ((f32)i + -0.5f) * sx + x0;
            verts[k * 3 + 1] = ((f32)j + -0.5f) * sy + y0;
            verts[k * 3 + 2] = 0.0f;
            k++;
        }
    }
}
RE_HOOK(0x00440135, Scroller_InitRow);

// ---------------------------------------------------------------------------------------------
// Scroller_Run (0043ec30): the opening crawl of chapter `chapter` ("planet_%d" backdrop, the starwars
// scene, letters, the planet model and the fly-by craft). `mode` is the player whose keys skip.
RE_FUNC(0x00568790, void, __thiscall, hal_MtxRotateY, (HalMatrix* m, f32 deg));
RE_FUNC(0x00568870, void, __thiscall, hal_MtxRotateZ, (HalMatrix* m, f32 deg));
RE_FUNC(0x005686B0, void, __thiscall, hal_MtxRotateX, (HalMatrix* m, f32 deg));
RE_FUNC(0x005685B0, void, __thiscall, hal_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x0056E9E0, u32, __fastcall, hal_SetFog, (u32 r, u32 g, u32 b, f32 start, f32 end));
RE_FUNC(0x0056EA90, u8, __fastcall, hal_SetBorderFlagA, (u8 on));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E330, u8, __cdecl, hal_FinishView, (void));
RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, u8, __cdecl, sndIsIdle, (void));
RE_FUNC(0x0058EE59, u32, __fastcall, sndFXStart, (u16 fxId, u8 vol, u8 pan));
RE_FUNC(0x00594EE1, void, __fastcall, sndSeqVolume, (u8 vol, u16 timeMs, u32 seqId, u8 endAction));
RE_FUNC(0x005933DA, void, __fastcall, sndVolume, (u8 vol, u16 timeMs, u8 group));
RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const HalView* view, f32 speed));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool, const HalView* view));
RE_FUNC(0x0042896B, u8, __cdecl, Fade_Update, (LayerPool* pool, const HalView* view, f32 dt));
RE_FUNC(0x0042895A, u8, __cdecl, Fade_IsActive, (void));
RE_FUNC(0x00475037, void, __cdecl, Debug_ScreenshotKey, (void));
RE_FUNC(0x0043E424, void, __cdecl, Input_PollMenu, (void));
RE_FUNC(0x0043E4BE, u32, __cdecl, Input_GetMenuKeys, (u32 player));
RE_FUNC(0x0043BC6F, u8, __cdecl, Settings_GetSeenBit, (u8 bit));
RE_FUNC(0x0043BCAA, void, __cdecl, Settings_SetSeenBit, (u8 bit));
RE_FUNC(0x0046F820, void, __cdecl, Model_InitSystem, (void));
RE_FUNC(0x0046FA6C, void, __cdecl, Model_LoadPackage, (const char* name, void* tint, u32 texFlags, u32 objFlags));
RE_FUNC(0x004715B2, s32, __cdecl, Model_Draw, (void* view, void* inst, void* frame, f32 scale));
RE_FUNC(0x0048C380, void, __cdecl, TexAnim_Init, (s32 count));
RE_FUNC(0x00414850, void, __cdecl, Glow_LoadTexture, (const char* name));
RE_FUNC(0x004153E0, void, __cdecl, Glow_Draw, (void* glow, f32* eye, f32 speed));
RE_FUNC(0x0043D62A, void, __cdecl, Camera_SplineLookAtEx, (void* spline, f32* offset, f32* outPos, f32* angles, f32 smooth, f32 unused, f32 t));
f32 __cdecl Frontend_GetFrameDelta(void);
f32 __cdecl Math_SmoothStep(f32 t);
FontLayer* __cdecl LayerPool_BuildDrawList(LayerPool* pool);
Backdrop* __cdecl Backdrop_Load(char* name, s32 mode, s16 tileW, s16 tileH, void* palette, u32 threadId);
void __cdecl Backdrop_Release(Backdrop* b);
void __cdecl Scroller_FreeFlyBy(u32 idx);
void __cdecl Scroller_LoadPlayerCraft(u8 row);
extern int sprintf(char*, const char*, ...);
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));

RE_FUNC(0x0048CD2A, const char*, __cdecl, TextRes_GetString, (s32 index));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x0056E960, u8, __thiscall, hal_ClearObjectViewFlags, (void* obj));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
u16 __cdecl Font_GetSolidMaterial(u16 font_id, s8 ch);   // fonts.c
u16 __cdecl Font_GetAlphaMaterial(u16 font_id, s8 ch);   // fonts.c

// The original keeps these values in stack floats: force the f32 rounding at each store.
static inline f32 SF(long double v)
{
    volatile f32 t = (f32)v;
    return t;
}

// 0043f965: lay out chapter `row`'s crawl text (string table index from the byte table at 0x5f1498)
// as quad rows in font 3. One ScrollerLine per text line is added to the objects of `node`;
// the letters live in Letters. Markup:
// '*' centres the line, '{' / '}' switch the letter scale (1.2 x 1.8 / 0.87 x 0.77), '\n' ends a line.
// A line is broken at x > 7.7 on the next space; when its width is over 8.7 + 0.1 it is thrown away
// and rebuilt up to the last space. Otherwise the spare width (8.7 - width) is spread over the spaces
// (or halved when centred) and the line moved by -4.35. Returns the height used (1.2 per line).
__attribute__((noinline)) f32 __cdecl Scroller_BuildLetters(u32 row, HalNode* node)
{
    f32 verts[SCROLLER_NUM_TEMP_VERTS * 3];
    u8 spaceIdx[16];
    const char* text = TextRes_GetString(g_ScrollerTextIds[row & 0xff]);
    u16 count = 0;
    for (u16 i = 0; i < strlen(text); i++) {
        if (text[i] != '\n' && text[i] != '*')
            count++;
    }
    Letters = gsys_malloc((u32)count * sizeof(ScrollerLetter), 0);
    FE_ASSERT(Letters != NULL, "Letters", "scroller.c", 0x238);
    const u8* p = (const u8*)text;
    f32 y = 0.0f;
    const u8* lineBreak = NULL;
    s32 rowIdx = 0;
    u8 ch;
    memset(node, 0, sizeof *node);
    for (;;) {
        ScrollerLine* trow = gsys_malloc(sizeof(ScrollerLine), 0);
        FE_ASSERT(trow != NULL, "trow", "scroller.c", 0x245);
    retry:
        trow->Verts = NULL;
        memset(&trow->obj, 0, sizeof trow->obj);
        trow->obj.flags = 0x60009;
        u32 vert_index = 0;
        u8 spaces = 0;
        f32 x = 0.0f;
        u8 centre = 0;
        f32 sx = 1.0f, sy = 1.0f;
        const u8* lineStart = p;
        s32 savedRow = rowIdx;
        u8 lastCh;
        for (;;) {
            lastCh = 0;
            ch = *p++;
            if (ch == '\n' || ch == 0 || lineBreak == p || (x > 7.7f && ch == ' '))
                break;
            switch (ch) {
            case ' ':
                spaceIdx[spaces] = (u8)vert_index;
                spaces++;
                x = SF(x + 0.28f);
                break;
            case '*':
                centre = 1;
                break;
            case '{':
                sx = 1.2f;
                sy = 1.8f;
                x = SF(sx / 2.0f - 0.5f);
                break;
            case '}':
                *(u32*)&sx = 0x3f5e9bd4;
                *(u32*)&sy = 0x3f44ec4f;
                x = SF(sx / 2.0f - 0.5f);
                break;
            default: {
                lastCh = ch;
                u16 alpha = Font_GetAlphaMaterial(3, (s8)ch);
                u16 solid = Font_GetSolidMaterial(3, (s8)ch);
                u16 mat = (alpha != HAL_MATERR) ? alpha : solid;
                Scroller_InitRow(&Letters[rowIdx], mat, x, y, sx, sy, verts + vert_index * 3,
                                 (u16)vert_index, (const u32*)g_ScrollerTextColour);
                vert_index += 4;
                FE_ASSERT(vert_index < SCROLLER_NUM_TEMP_VERTS, "vert_index < SCROLLER_NUM_TEMP_VERTS", "scroller.c", 0x2af);
                Scroller_AddRow(trow, (HalMesh*)&Letters[rowIdx].mesh);
                s16 w = (s16)Font_GetCharWidth(3, (s8)ch);
                x = SF((long double)w / 64.0f * sx + x);
                rowIdx++;
                break;
            }
            }
        }
        lineBreak = NULL;
        if (vert_index != 0) {
            trow->obj.verts = gsys_malloc(vert_index * 12, 0);
            trow->Verts = trow->obj.verts;
            FE_ASSERT(trow->Verts != NULL, "trow->Verts", "scroller.c", 0x260);
            hal_MemCopy(trow->Verts, verts, vert_index * 12);
        }
        trow->obj.numVerts = vert_index;
        hal_ClearObjectViewFlags(&trow->obj);
        if (vert_index != 0) {
            s16 w = (s16)Font_GetCharWidth(3, (s8)lastCh);
            f32 lastX = SF((long double)w / 64.0f * sx + trow->Verts[vert_index - 4].x);
            if (centre) {
                f32 off = SF(((long double)8.7f - lastX) / 2.0f);
                for (u16 i = 0; i < vert_index; i++)
                    trow->Verts[i].x += off;
            } else {
                f32 off;
                if (spaces != 0)
                    off = SF(((long double)8.7f - lastX) / (s32)spaces);
                else
                    off = SF(((long double)8.7f - lastX) / 2.0f);
                if (off < -0.1f) {
                    gsys_free(trow->Verts);
                    lineBreak = p - 2;
                    while (*lineBreak != ' ')
                        lineBreak--;
                    lineBreak++;
                    p = lineStart;
                    rowIdx = savedRow;
                    goto retry;
                }
                if (ch != '\n' && ch != 0) {
                    for (u16 k = 0; k < spaces; k++) {
                        for (u16 j = spaceIdx[k]; j < vert_index; j++)
                            trow->Verts[j].x += off;
                    }
                }
            }
            for (u16 i = 0; i < vert_index; i++)
                trow->Verts[i].x -= 4.35f;
        }
        Scroller_AddObject(node, &trow->obj);
        y = SF(y + 1.2f);
        if (ch == 0)
            break;
    }
    node->unk_14 = 0;
    hal_MtxIdentity(&node->local);
    return y;
}
RE_HOOK(0x0043F965, Scroller_BuildLetters);

#define g_FlySpeed    RE_GLOBAL(0x00648124, f32)
RE_VAR(0x00648040, SND_LISTENER, g_ScrollerListener);
RE_VAR_DEF(0x00648040, 0x88, SND_LISTENER, g_ScrollerListener);
#define g_ScrollerPrevEar RE_GLOBAL(0x00647DB8, HalVec3)       // position of the listener in the last frame

RE_FUNC(0x0058AEB7, u32, __fastcall, sndUpdateListener, (void* li, HalVec3* pos, HalVec3* vel, HalVec3* heading, HalVec3* up, u8 vol));
RE_FUNC(0x0058B021, u32, __fastcall, sndAddListener, (void* li, HalVec3* pos, HalVec3* dir, HalVec3* heading, HalVec3* up, f32 frontSurDis, f32 backSurDis, f32 soundSpeed, u32 flags, u8 vol));
RE_FUNC(0x0058A6E3, u32, __fastcall, sndAddEmitter, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp, u32 flags, u16 fxId, u8 maxVol, u8 minVol));
RE_FUNC(0x0058AD55, u32, __fastcall, sndAddEmitterEx, (void* em, HalVec3* pos, HalVec3* dir, f32 maxDis, f32 comp, u32 flags, u16 fxId, u32 groupId, u8 maxVol, u8 minVol));
RE_FUNC(0x0058A620, u8, __fastcall, snd3d_SetEmitter, (void* em, HalVec3* pos, HalVec3* vel, u8 volume));
RE_FUNC(0x00597258, u32, __fastcall, sndSeqPlay, (u16 groupId, u16 songId, void* data, void* para));
RE_FUNC(0x00593B8D, void, __fastcall, snd_HwCallIfActive, (void* params));
RE_FUNC(0x0045D488, s32, __cdecl, Audio_PushGroup, (s32 groupId));
RE_FUNC(0x0045D4B4, s32, __cdecl, Audio_LoadSong, (u32 thread, s32 songId));
RE_FUNC(0x0045D6C0, void*, __cdecl, Audio_GetSongData, (s32 songId));
RE_FUNC(0x004706D7, void*, __cdecl, Model_CreateInst, (const char* name));
RE_FUNC(0x004729D4, void, __cdecl, Model_TintObjects, (void* objList, f32* tint));
RE_FUNC(0x004CBA60, u8*, __cdecl, Actor_FindIn, (void* table, const char* name));
RE_FUNC(0x004CBB36, u8*, __cdecl, Actor_GetPosition, (void* table, void* out, const char* name));
RE_FUNC(0x004155AD, void*, __cdecl, Glow_Create, (void* inst));
RE_FUNC(0x00471D89, void, __cdecl, Model_SetDrawFlags, (void* inst, void* objList, u32 set, u32 clear));
char* __cdecl Hangar_ParseLabel(const char* s);   // select_craft.c
void __cdecl Camera_SplineLookAt(void* spline, f32* offset, f32* outPos, f32* angles, f32 t);   // math_utility.c

// 0044089d: per frame fly-by sound update. `a` is the frame time (0 = paused), `b` the crawl position
// (it moves the listener matrix, Scroller_SetMatrix). The volume factor g_FlySpeed (0x648124) ramps up
// by a/5 per second to 1 (and is reset when b == 0). The listener follows the matrix (velocity =
// distance / a); every fly-by craft emitter gets its velocity (distance since last frame, not divided
// by the time) and volume * g_FlySpeed.
__attribute__((noinline)) void __cdecl Scroller_PlayFlyBy(f32 a, f32 b, u32 idx)
{
    f32 speed;
    HalVec3 pos, vel, heading, up;
    if (b < 0.0f || b > 0.0f)
        speed = SF((long double)a / 5.0f + g_FlySpeed);
    else
        speed = 0.0f;
    g_FlySpeed = speed;
    if (!(g_FlySpeed < 1.0f))
        g_FlySpeed = 1.0f;
    f32* m = (f32*)Scroller_SetMatrix(b);
    pos.x = m[9];
    pos.y = m[10];
    pos.z = m[11];
    if (a > 0.0f) {
        vel.x = SF(((long double)pos.x - g_ScrollerPrevEar.x) / a);
        vel.y = SF(((long double)pos.y - g_ScrollerPrevEar.y) / a);
        vel.z = SF(((long double)pos.z - g_ScrollerPrevEar.z) / a);
    } else {
        vel.z = 0.0f;
        vel.y = vel.z;
        vel.x = vel.y;
    }
    g_ScrollerPrevEar.x = pos.x;
    g_ScrollerPrevEar.y = pos.y;
    g_ScrollerPrevEar.z = pos.z;
    heading.x = m[2];
    heading.y = m[5];
    heading.z = m[8];
    up.x = -m[1];
    up.y = -m[4];
    up.z = -m[7];
    sndUpdateListener(&g_ScrollerListener, &pos, &vel, &heading, &up, 0x7f);
    for (u16 i = 0; i < g_FlyByCraftCount[idx & 0xff]; i++) {
        HalVec3 d;
        d.x = SF((long double)fly_objs[i].pos.x - fly_objs[i].prevPos.x);
        d.y = SF((long double)fly_objs[i].pos.y - fly_objs[i].prevPos.y);
        d.z = SF((long double)fly_objs[i].pos.z - fly_objs[i].prevPos.z);
        fly_objs[i].prevPos = fly_objs[i].pos;
        snd3d_SetEmitter(&fly_objs[i].sound, &fly_objs[i].pos, &d, (u8)(s32)((long double)fly_objs[i].volume * g_FlySpeed));
    }
}
RE_HOOK(0x0044089D, Scroller_PlayFlyBy);

// 004403d6: start the crawl's sound: song group 2 / song 2 (volumes 0x7f / 0x78, the reverb block at
// 0x648008), one 3D emitter per fly-by craft whose first name letter picks the sound
// (a x s v y t f k), then the listener at the crawl matrix.
__attribute__((noinline)) void __cdecl Scroller_UpdateSound(u32 idx)
{
    f32* m = NULL;
    HalVec3 zero = {0.0f, 0.0f, 0.0f};
    HalVec3 pos, heading, up;
    Audio_PushGroup(2);
    Audio_LoadSong(g_GameThreadId, 2);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
    SCROLLER_REVERB(unk_00) = 0xa0;
    SCROLLER_REVERB(unk_1a) = 1;
    SCROLLER_REVERB(unk_02) = 0xa0;
    SCROLLER_REVERB(unk_12) = 0x78;
    SCROLLER_REVERB(unk_1b) = 0x32;
    SCROLLER_REVERB(unk_1c) = 1;
    SCROLLER_REVERB(unk_1e) = 0x51e;
    SCROLLER_REVERB(unk_20) = 0xf5c;
    SCROLLER_REVERB(unk_22) = 0x1999;
    SCROLLER_REVERB(unk_24) = 0x800;
    snd_HwCallIfActive(&g_ScrollerReverb);
    g_ScrollerSong = sndSeqPlay(2, 2, Audio_GetSongData(2), NULL);
    for (u8 i = 0; i < g_FlyByCraftCount[idx & 0xff]; i++) {
        HalVec3* epos = &fly_objs[i].pos;
        m = (f32*)Scroller_SetMatrix(0.0f);
        const char* name = g_ScrollerCraftModels[(idx & 0xff) * 4 + i];
        if (name == NULL)
            break;
        switch (*name) {
        case 'a':
            sndAddEmitter(&fly_objs[i].sound, epos, &zero, 10.0f, 0.3f, 0xf, 0xf, 0, 0);
            fly_objs[i].volume = 0x78;
            break;
        case 'x':
            sndAddEmitter(&fly_objs[i].sound, epos, &zero, 10.0f, 0.5f, 0xf, 0xe, 0, 0);
            fly_objs[i].volume = 0x78;
            break;
        case 's':
            sndAddEmitter(&fly_objs[i].sound, epos, &zero, 10.0f, 0.0f, 0xf, 0x13, 0x78, 0);
            fly_objs[i].volume = 0x5a;
            break;
        case 'v':
            sndAddEmitter(&fly_objs[i].sound, epos, &zero, 10.0f, 0.3f, 0xf, 0x12, 0x78, 0);
            fly_objs[i].volume = 0x64;
            break;
        case 'y':
            sndAddEmitter(&fly_objs[i].sound, epos, &zero, 10.0f, 0.3f, 0xf, 0x11, 0x78, 0);
            fly_objs[i].volume = 0x64;
            break;
        case 't':
            sndAddEmitterEx(&fly_objs[i].sound, epos, &zero, 21.0f, 0.6f, 0xf, 7, 1, 0x7f, 0x28);
            fly_objs[i].volume = 0x7f;
            break;
        case 'f':
            sndAddEmitter(&fly_objs[i].sound, epos, &zero, 12.0f, 0.6f, 0xf, 0x2e, 0x78, 0);
            fly_objs[i].volume = 0x78;
            break;
        case 'k':
            sndAddEmitter(&fly_objs[i].sound, epos, &zero, 10.0f, 0.7f, 0xf, 0x6f, 0x5a, 0);
            fly_objs[i].volume = 0x6e;
            break;
        default:
            break;
        }
    }
    pos.x = m[9];
    pos.y = m[10];
    pos.z = m[11];
    heading.x = m[2];
    heading.y = m[5];
    heading.z = m[8];
    up.x = -m[1];
    up.y = -m[4];
    up.z = -m[7];
    sndAddListener(&g_ScrollerListener, &pos, &heading, &heading, &up, 2.0f, 2.0f, 50.0f, 0, 0x7f);
}
RE_HOOK(0x004403D6, Scroller_UpdateSound);

// 00440b40: load the crawl's models and fly-by craft. scroller_objs: "+starwars" (the title text
// model) and "-starwars_logo" (tinted with the 3 bytes at 0x5f1520), each placed from its actor in
// the scene table (position, rotation, scale); then the row's extra model packages (up to 4) and one
// craft per name (with its Glow, and the route_%d spline `i % 3` from the scene: position, offset,
// start angles).
__attribute__((noinline)) void __cdecl Scroller_StartFlyBy(u32 idx)
{
    char name[0x18];
    u16 i = 0;
    scroller_objs[i].name = "+starwars";
    i++;
    scroller_objs[i].name = "-starwars_logo";
    i++;
    FE_ASSERT(i == SCROLLER_MAX_OBJ, "i == SCROLLER_MAX_OBJ", "scroller.c", 0x3e0);
    for (i = 0; i < SCROLLER_MAX_OBJ; i++) {
        ScrollerModel* o = &scroller_objs[i];
        o->Inst = Model_CreateInst(Hangar_ParseLabel(o->name));
        FE_ASSERT(o->Inst != NULL, "scroller_objs[i].Inst != NULL", "scroller.c", 0x3e5);
        if (i == 1) {
            f32 tint[3];
            tint[0] = SF((long double)g_ScrollerTextColour[0] / 256.0f);
            tint[1] = SF((long double)g_ScrollerTextColour[1] / 256.0f);
            tint[2] = SF((long double)g_ScrollerTextColour[2] / 256.0f);
            Model_TintObjects(o->Inst->def->root->objects, tint);
        }
        StaticActor* g = (StaticActor*)Actor_FindIn(scroller_level, o->name + 1);
        o->actor = g;
        FE_ASSERT(g != NULL, "g != NULL", "scroller.c", 0x3f5);
        o->pos = g->hdr.pos;
        o->rot = g->hdr.euler;
        memcpy(&o->scale, &g->scale, sizeof o->scale);
        HalMatrix* mtx = &o->Inst->nodes[0].local;
        hal_MtxSetScale(mtx, o->scale.x, o->scale.y, o->scale.z);
        hal_MtxRotateX(mtx, o->rot.x);
        hal_MtxRotateY(mtx, o->rot.y);
        hal_MtxRotateZ(mtx, o->rot.z);
        hal_MtxAddTranslation(mtx, o->pos.x, o->pos.y, o->pos.z);
    }
    Model_SetDrawFlags(scroller_objs[0].Inst, NULL, 0x60000, 0);
    Model_SetDrawFlags(scroller_objs[1].Inst, NULL, 0x60000, 0);
    for (i = 0; i < 4; i++) {
        const char* pkg = g_ScrollerCraftPackages[(idx & 0xff) * 4 + i];
        if (pkg == NULL)
            break;
        Model_LoadPackage(pkg, NULL, 1, 0x10000);
    }
    for (i = 0; i < g_FlyByCraftCount[idx & 0xff]; i++) {
        fly_objs[i].inst = Model_CreateInst(g_ScrollerCraftModels[(idx & 0xff) * 4 + i]);
        fly_objs[i].inst->lodDist = g_ScrollerLodDist;
        fly_objs[i].routePos = (f32)(s32)i * -0.05f;
        fly_objs[i].CraftFX = Glow_Create(fly_objs[i].inst);
        FE_ASSERT(fly_objs[i].CraftFX != NULL, "fly_objs[i].CraftFX", "scroller.c", 0x41a);
        crt_sprintf(name, "route_%d", (s32)i % 3);
        StaticActor* sp = (StaticActor*)Actor_GetPosition(scroller_level, &fly_objs[i].route, name);
        FE_ASSERT(sp != NULL, "sp", "scroller.c", 0x41f);
        fly_objs[i].origin = sp->hdr.pos;
        Camera_SplineLookAt(&fly_objs[i].route, (f32*)&fly_objs[i].origin, (f32*)&fly_objs[i].pos, (f32*)&fly_objs[i].rot, 0.0f);
        fly_objs[i].prevPos = (HalVec3){0.0f, 0.0f, 0.0f};
    }
}
RE_HOOK(0x00440B40, Scroller_StartFlyBy);

// Push `node` on the front of the view's node list.
static void SR_Push(HalNode* node)
{
    node->next = g_ScrollerView.root;
    if (g_ScrollerView.root != NULL)
        g_ScrollerView.root->prev = node;
    node->prev = NULL;
    g_ScrollerView.root = node;
}

void __cdecl Scroller_Run(u8 mode, u8 chapter)
{
    HalNode node;                                       // the text: its objects are the lines
    HalMatrix* nodeMtx = &node.local;
    char name[0x20];
    Scroller_InitView();
    crt_sprintf(name, "planet_%d", (s32)chapter);
    Backdrop* planet = Backdrop_Load(name, 2, 0x40, 0x20, NULL, g_GameThreadId);
    FE_ASSERT(planet != NULL, "planet", "scroller.c", 0xbd);
    Backdrop_SetPosition(planet, (s16)0xfec0, 0x96);
    LayerPool_Add(g_ScrollerBufC, Backdrop_GetLayer(planet), 0xa);
    Model_InitSystem();
    Model_LoadPackage("frontend/starwars/starwars", NULL, 0, 0);
    Scroller_LoadPlayerCraft(chapter);
    Scroller_StartFlyBy(chapter);
    TexAnim_Init(4);
    Glow_LoadTexture("frontend/ref_TM");
    f32 len = Scroller_BuildLetters(chapter, &node);
    f32 camY = -5.0f;                                   // -0x54
    f32 speed = (f32)((double)len / (double)28.8f * (double)1.05f);   // -0x60
    f32 fogEnd = 1.1f;                                  // -0x48
    f32 fogStart = 15.0f;                               // -0x18
    u8 planetOn = 1;                                    // -0x10
    f32 planetZ = 10.6f;                                // -0x50
    u32 frame = 0;                                      // -0x68
    f32 timer = 0.0f;                                   // -0xb8
    f32 flyT = 0.0f;                                    // -0x64
    f32 phase3 = 0.0f;                                  // -0x8
    f32 tail = 0.0f;                                    // -0x4c
    u8 sfxDone = 0;                                     // -0x5c
    u8 state = 0;                                       // -0xbc
    Scroller_UpdateSound(chapter);
    for (;;) {
        f32 dt = Frontend_GetFrameDelta();
        timer = timer + dt;
        gsys_PollInput();
        Input_PollMenu();
        u8 finished = 0;                                // -0xc
        hal_IsRenderReady();
        hal_BeginFrame();
        g_ScrollerView.root = NULL;
        g_ScrollerView.bitmaps = LayerPool_BuildDrawList(g_ScrollerBufC);
        Scroller_SetMatrix(flyT);
        Scroller_PlayFlyBy(dt, flyT, chapter);
        SR_Push((HalNode*)scroller_objs[0].Inst->nodes);
        hal_SetBorderFlagA(1);
        hal_RenderView(&g_ScrollerView);
        hal_FinishView();
        g_ScrollerView.root = NULL;
        g_ScrollerView.bitmaps = LayerPool_BuildDrawList(g_ScrollerBufB);
        switch (state) {
        case 0:
            hal_MtxSetTranslation(nodeMtx, 0.6f, camY, 4.2f);
            hal_MtxRotateX(nodeMtx, -72.0f);
            hal_MtxAddTranslation(nodeMtx, 0.0f, -0.12f, 0.0f);
            SR_Push(&node);
            state = 1;
            // fall through
        case 1: {
            double v = (double)dt * (double)10.0f + (double)planetZ;
            planetZ = (f32)v;
            if (!(v <= (double)140.0f)) {
                fogStart = 15.0f;
                fogEnd = 1.5f;
                planetOn = 0;
                state = 2;
            }
            if (!(planetZ <= 90.0f))
                camY = (f32)((double)camY - (double)dt * (double)speed / (double)1.65f);
            else
                goto done_switch;
            goto draw_crawl;
        }
        case 2: {
            camY = (f32)((double)camY - (double)dt * (double)speed / (double)1.65f);
            if (!(timer <= 82.5f)) {
                double v = (double)dt / (double)2.0f + (double)fogEnd;
                fogEnd = (f32)v;
                if (!(v < (double)2.5f)) {
                    state = 3;
                    goto done_switch;
                }
            }
        draw_crawl:
            hal_MtxSetTranslation(nodeMtx, 0.2f, camY, 4.2f);
            hal_MtxRotateX(nodeMtx, -72.0f);
            hal_MtxAddTranslation(nodeMtx, 0.0f, -0.12f, 0.0f);
            SR_Push(&node);
            break;
        }
        case 3: {
            double v = (double)dt / (double)4.0f + (double)phase3;
            phase3 = (f32)v;
            if (!(v <= 1.0))
                phase3 = 1.0f;
            double tv = (double)Math_SmoothStep(phase3) * (double)5.0f;
            f32 t = (f32)tv;
            flyT = t;
            f32 tmp;
            if (!(tv <= (double)2.1f))
                tmp = (f32)(((double)t - (double)2.1f) * (double)128.0f / (double)2.9f);
            else
                tmp = 0.0f;
            Backdrop_SetPosition(planet, (s16)0xfec0, (s16)(s32)((double)150.0f - (double)tmp));
            if (phase3 == 1.0f) {
                fogEnd = 1.5f;
                fogStart = 20.0f;
                Scroller_UncacheObjects(&node);
                state = 4;
            }
            break;
        }
        case 4: {
            double v = (double)tail + (double)dt;
            tail = (f32)v;
            if (!(v <= (double)0.3f) && !sfxDone) {
                sndFXStart(0x25, 0x73, 0x40);
                sfxDone = 1;
            }
            for (u8 n = 0; n < g_FlyByCraftCount[chapter]; n++) {
                ScrollerCraft* slot = &fly_objs[n];
                f32 s = 0.0125f;
                HalMatrix* m = &slot->inst->nodes[0].local;
                f32* prog = &slot->routePos;
                *prog = (f32)((double)dt / (double)7.0f + (double)*prog);
                if (*prog > 0.98f)
                    finished = 1;
                f32 t = *prog;
                if (t < 0.0f)
                    t = 0.0f;
                else if (!(t <= 1.0f))
                    t = 1.0f;
                hal_MtxSetScale(m, s, s, s);
                Camera_SplineLookAtEx(&slot->route, &slot->origin.x, &slot->pos.x, &slot->rot.x, 4.0f,
                                      s, t);
                hal_MtxRotateZ(m, slot->rot.z);
                hal_MtxRotateX(m, slot->rot.x);
                hal_MtxRotateY(m, slot->rot.y);
                slot->pos.x = slot->pos.x + 0.625f;
                slot->pos.y = slot->pos.y + 1.375f;
                hal_MtxAddTranslation(m, slot->pos.x, slot->pos.y, slot->pos.z);
                Model_Draw(&g_ScrollerView, slot->inst, &slot->pos, slot->inst->def->sphereScale * s);
                f32 eye[3] = {0.0f, flyT, 0.0f};
                Glow_Draw(slot->CraftFX, eye, 6.0f);
            }
            break;
        }
        default:
            break;
        }
    done_switch:
        if (planetOn == 1) {
            ScrollerModel* obj = &scroller_objs[1];
            HalMatrix* m = &obj->Inst->nodes[0].local;
            obj->pos.z = planetZ;
            hal_MtxSetScale(m, obj->scale.x * 0.2f, obj->scale.y * 0.2f, obj->scale.z * 0.2f);
            hal_MtxRotateX(m, obj->rot.x);
            hal_MtxRotateY(m, obj->rot.y);
            hal_MtxRotateZ(m, obj->rot.z);
            hal_MtxAddTranslation(m, obj->pos.x, obj->pos.y, obj->pos.z * 0.2f);
            SR_Push((HalNode*)obj->Inst->nodes);
        } else {
            frame++;
            if (frame == 4) {
                Model_FreeInst(scroller_objs[1].Inst);
                scroller_objs[1].Inst = NULL;
            }
            if (frame == 8)
                LayerPool_SetVisible(g_ScrollerBufC, Backdrop_GetLayer(planet), 1);
        }
        hal_SetFog(0, 0, 0, fogStart, fogEnd);
        hal_SetBorderFlagA(0);
        hal_RenderView(&g_ScrollerView);
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_ScreenshotKey();
        Settings_GetSeenBit(chapter + 1);
        u8 seen = 1;                                    // the original overwrites the result with 1
        seen = (seen && (Input_GetMenuKeys(mode) & MENUKEYS_SELECT) != 0) ? 1 : 0;
        if (Fade_Update(g_ScrollerBufB, &g_ScrollerView, dt))
            break;
        if ((seen || finished) && !Fade_IsActive()) {
            sndSeqVolume(0, 0x12c, g_ScrollerSong, 1);
            sndVolume(0, 0x12c, 0xfe);
            Fade_Begin(g_ScrollerBufB, &g_ScrollerView, 16.0f);
        }
    }
    sndSilence();
    while (!sndIsIdle())
        ;
    hal_BackendEndScene();
    Fade_End(g_ScrollerBufB, &g_ScrollerView);
    Backdrop_Release(planet);
    Scroller_HwCallLocked();
    Scroller_FreeFlyBy(chapter);
    Scroller_FreeObjects(&node);
    Scroller_Free();
    Settings_SetSeenBit(chapter + 1);
}
RE_HOOK(0x0043EC30, Scroller_Run);

RE_VAR_DATA(0x005F14A0, 0x40, const char*[16], g_ScrollerCraftModels,
{
    "xwing", "xwing", "xwing", NULL, "xwing", "xwing", "xwing", "xwing", "awing", "awing", "awing", "awing", "vwing",
    "vwing", "vwing", "vwing",
});

RE_VAR_DATA(0x005F14E0, 0x40, const char*[16], g_ScrollerCraftPackages,
{
    "pl_crafts/xwing", NULL, NULL, NULL, "pl_crafts/xwing", NULL, NULL, NULL, "pl_crafts/awing", NULL, NULL, NULL,
    "pl_crafts/vwing",
});
