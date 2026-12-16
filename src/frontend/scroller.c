// frontend/scroller.c: Star Wars opening crawl / planet scroller. Helpers only; Scroller_Run
// (0043ec30) is still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\scroller.c.
#include "frontend/common.h"
#include "frontend/fonts.h"

#define g_ScrollerBufA   RE_GLOBAL(0x00648034, void*)
#define g_ScrollerBufB   RE_GLOBAL(0x00647D20, void*)
#define g_ScrollerBufC   RE_GLOBAL(0x00647D24, void*)
#define g_ScrollerMatrix RE_GLOBAL(0x00647D28, HalMatrix)
#define g_ScrollerViewMatrix RE_GLOBAL(0x006480F4, HalMatrix)
#define g_ScrollerRowBuf RE_GLOBAL(0x00648038, void*)

RE_FUNC(0x00593BAB, void, __cdecl, snd_HwCallLocked, (void));
RE_FUNC(0x0056E970, u8, __fastcall, hal_UncacheObject, (void* obj));
RE_FUNC(0x00568670, void, __thiscall, hal_MtxSetScale, (HalMatrix* m, f32 sx, f32 sy, f32 sz));
RE_FUNC(0x00568580, void, __thiscall, hal_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00568400, void, __fastcall, hal_MtxInverse, (HalMatrix* out, HalMatrix* in));

// Scroller object/row nodes start with {next, prev}. A Scroller keeps objects at +0x10 and rows
// at +0x20, as singly linked lists headed there.
typedef struct ScrollerNode { struct ScrollerNode *next, *prev; } ScrollerNode;

// 0043ec20: ask the running crawl to stop (byte +0x1e)
void __cdecl Scroller_RequestStop(Scroller* s)
{
    s->unk_00[0x1e] = 1;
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
    gsys_free(g_ScrollerBufA);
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
    hal_MtxInverse(&g_ScrollerViewMatrix, &g_ScrollerMatrix);
    return &g_ScrollerMatrix;
}
RE_HOOK(0x0043F921, Scroller_SetMatrix);

// 004402cb: queue every object's display list for freeing
void __cdecl Scroller_UncacheObjects(u8* s)
{
    for (ScrollerNode* o = *(ScrollerNode**)(s + 0x10); o; o = o->next)
        hal_UncacheObject(o);
}
RE_HOOK(0x004402CB, Scroller_UncacheObjects);

// 004402f4: free all objects (each with its +0x44 buffer) and the shared row buffer
void __cdecl Scroller_FreeObjects(u8* s)
{
    ScrollerNode* o = *(ScrollerNode**)(s + 0x10);
    while (o) {
        ScrollerNode* next = o->next;
        void* buf = ((void**)o)[0x11];
        if (buf)
            gsys_free(buf);
        gsys_free(o);
        o = next;
    }
    gsys_free(g_ScrollerRowBuf);
}
RE_HOOK(0x004402F4, Scroller_FreeObjects);

static void Scroller_Append(ScrollerNode** head, ScrollerNode* n)
{
    if (!*head) {
        *head = n;
        return;
    }
    ScrollerNode* last = *head;
    while (last->next)
        last = last->next;
    last->next = n;
    n->prev = last;
}

// 00440346: append a row to the list at +0x20
__attribute__((noinline)) void __cdecl Scroller_AddRow(u8* s, ScrollerNode* row)
{
    Scroller_Append((ScrollerNode**)(s + 0x20), row);
}
RE_HOOK(0x00440346, Scroller_AddRow);

// 0044038e: append an object to the list at +0x10
__attribute__((noinline)) void __cdecl Scroller_AddObject(u8* s, ScrollerNode* obj)
{
    Scroller_Append((ScrollerNode**)(s + 0x10), obj);
}
RE_HOOK(0x0044038E, Scroller_AddObject);

RE_FUNC(0x004710E0, void, __cdecl, Model_FreeInst, (void* inst));
RE_FUNC(0x0056E9C0, u32, __fastcall, hal_SetDefaultRenderMode, (u32 mode));
RE_FUNC(0x0056EA30, u32, __fastcall, hal_SetFogColor, (u32 r, u32 g, u32 b));
RE_FUNC(0x0056EA60, u8, __fastcall, hal_EnableFog, (u8 on));
RE_FUNC(0x004CAB56, void*, __cdecl, L3d_LoadScene, (const char* name));

// The 0x28 byte view description the crawl hands to the renderer (0x006480cc).
typedef struct ScrollerView {
    u32 org[3];
    u32 width, height;      // 640 x 300
    u32 centreX, centreY;   // 320, 150
    f32 fov;                // 45.0
    f32 nearZ;              // 0.1171875
    f32 farZ;               // 78.125
} ScrollerView;
#define g_ScrollerView RE_GLOBAL(0x006480CC, ScrollerView)

// 0043f809: set up the crawl: view, render mode, fog, font 3 in its own pool and the "starwars" scene
void __cdecl Scroller_InitView(void)
{
    g_ScrollerView.org[0] = 0;
    g_ScrollerView.org[1] = 0;
    g_ScrollerView.org[2] = 0;
    g_ScrollerView.width = 0x280;
    g_ScrollerView.height = 0x12c;
    g_ScrollerView.centreX = 0x140;
    g_ScrollerView.centreY = 0x96;
    g_ScrollerView.fov = 45.0f;
    g_ScrollerView.nearZ = 0.1171875f;
    g_ScrollerView.farZ = 78.125f;
    hal_SetDefaultRenderMode(0);
    hal_SetFogColor(0, 0, 0);
    hal_EnableFog(1);
    g_ScrollerBufC = LayerPool_Create(8);
    g_ScrollerBufB = LayerPool_Create(8);
    Font_Load((LayerPool*)g_ScrollerBufC, 3, 1, 0x10);
    g_ScrollerBufA = L3d_LoadScene("frontend/starwars");
    FRONTEND_ASSERT(g_ScrollerBufA != NULL, "scroller_level != NULL", "scroller.c", 0x1de);
}
RE_HOOK(0x0043F809, Scroller_InitView);

// 0044112f: free the model instances of the two fly-by slots and of the first N craft rows
// (N from a per-fly-by table)
#define g_FlyByCraftCount ((const u8*)RE_ADDR(0x005F149C))
void __cdecl Scroller_FreeFlyBy(u32 idx)
{
    for (u8 i = 0; i < 2; i++) {
        void* inst = *(void**)((u8*)RE_ADDR(0x00647D5C) + i * 0x30);
        if (inst)
            Model_FreeInst(inst);
    }
    for (u8 i = 0; i < g_FlyByCraftCount[idx & 0xff]; i++)
        Model_FreeInst(*(void**)((u8*)RE_ADDR(0x00647DC8) + i * 0x90));
}
RE_HOOK(0x0044112F, Scroller_FreeFlyBy);

// 004411cf: remember the player's craft (GameInfo.craft at 0x704221, 0..8) for scroller row `row`.
// Each row (0x10 bytes at 0x5f14a0) keeps a name at +0 and, at +0x40 (0x5f14e0), up to four craft
// strings; the craft's string is appended unless it is already listed. The two strings per craft
// are 0x5f195c.. literals in the original's data.
void __cdecl Scroller_LoadPlayerCraft(u8 row)
{
    static const u32 listed[9] = {RE_ADDR(0x005F195C), RE_ADDR(0x005F1974), RE_ADDR(0x005F198C), RE_ADDR(0x005F19A4), RE_ADDR(0x005F19BC), RE_ADDR(0x005F19E0), RE_ADDR(0x005F19FC), RE_ADDR(0x005F1A1C), RE_ADDR(0x005F1A30)};
    static const u32 named[9] = {RE_ADDR(0x005F196C), RE_ADDR(0x005F1984), RE_ADDR(0x005F199C), RE_ADDR(0x005F19B4), RE_ADDR(0x005F19D4), RE_ADDR(0x005F19F4), RE_ADDR(0x005F1A10), RE_ADDR(0x005F1A2C), RE_ADDR(0x005F1A38)};
    u8 craft = RE_GLOBAL(0x00704221, u8);
    if (craft > 8)
        return;
    const char* a = (const char*)listed[craft];
    const char* b = (const char*)named[craft];
    RE_ARRAY(0x005F14A0, u32)[(u32)row * 4] = (u32)b;
    for (u8 k = 0; k < 4; k++) {
        u32* slot = &RE_ARRAY(0x005F14E0, u32)[(u32)row * 4 + k];
        if (*slot == 0) {
            *slot = (u32)a;
            return;
        }
        if (strcmp((const char*)*slot, a) == 0)
            return;
    }
}
RE_HOOK(0x004411CF, Scroller_LoadPlayerCraft);

// 00440135: initialise one scroller quad row: `row` (+8 points at its display-list node at +0x10; word
// +8 = texture << 16, +0xc..+0x12 the quad indices base, base+1, base+3, base+2, the rest the 0xfc0
// colour words) and fill `verts` with the four corners ((i - 0.5) * sx + x0, (j - 0.5) * sy + y0, 0)
__attribute__((noinline)) void __cdecl Scroller_InitRow(u8* row, u16 tex, f32 x0, f32 y0, f32 sx, f32 sy, f32* verts, u16 base, const u32* flags)
{
    u8* q = row + 0x10;
    *(u32*)(row + 4) = 0;
    *(u32*)row = 0;
    *(u8**)(row + 8) = q;
    *(u32*)(row + 0xc) = 1;
    *(u32*)q = 0xc;
    *(u32*)(q + 4) = 0x0a0c9005;
    *(u32*)(q + 8) = 0;
    *(u32*)q |= 0x82;
    *(u32*)(q + 8) = (u32)tex << 16;
    *(u16*)(q + 0xc) = base;
    *(u16*)(q + 0xe) = (u16)(base + 1);
    *(u16*)(q + 0x10) = (u16)(base + 3);
    *(u16*)(q + 0x12) = (u16)(base + 2);
    *(u16*)(q + 0x20) = 0;
    *(u16*)(q + 0x1a) = 0;
    *(u16*)(q + 0x16) = 0;
    *(u16*)(q + 0x14) = 0;
    *(u16*)(q + 0x22) = 0xfc0;
    *(u16*)(q + 0x1e) = 0xfc0;
    *(u16*)(q + 0x1c) = 0xfc0;
    *(u16*)(q + 0x18) = 0xfc0;
    *(u32*)(q + 0x24) = *flags;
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
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (void* view));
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
RE_FUNC(0x00428856, void, __cdecl, Fade_Begin, (LayerPool* pool, const s32* screen, f32 speed));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool, const s32* screen));
RE_FUNC(0x0042896B, u8, __cdecl, Fade_Update, (LayerPool* pool, const s32* screen, f32 dt));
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
RE_FUNC(0x0043D62A, void, __cdecl, Camera_SplineLookAtEx, (void* spline, f32* offset, f32* outPos, f32* angles, f32 smooth, u32 unused, f32 t));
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
u16 __cdecl Font_GetSolidMaterial(u16 fontId, s8 ch);   // fonts.c
u16 __cdecl Font_GetAlphaMaterial(u16 fontId, s8 ch);   // fonts.c

// The original keeps these values in stack floats: force the f32 rounding at each store.
static inline f32 SF(long double v)
{
    volatile f32 t = (f32)v;
    return t;
}

// 0043f965: lay out chapter `row`'s crawl text (string table index from the byte table at 0x5f1498)
// as quad rows in font 3. One object per text line is added to `rows` (a Scroller, objects at +0x10);
// the row nodes live in g_ScrollerRowBuf (one 0x38 byte node per printed letter). Markup:
// '*' centres the line, '{' / '}' switch the letter scale (1.2 x 1.8 / 0.87 x 0.77), '\n' ends a line.
// A line is broken at x > 7.7 on the next space; when its width is over 8.7 + 0.1 it is thrown away
// and rebuilt up to the last space. Otherwise the spare width (8.7 - width) is spread over the spaces
// (or halved when centred) and the line moved by -4.35. Returns the height used (1.2 per line).
__attribute__((noinline)) f32 __cdecl Scroller_BuildLetters(u32 row, void* rows)
{
    f32 verts[0x200 * 3];
    u8 spaceIdx[16];
    const char* text = TextRes_GetString(RE_ARRAY(0x005F1498, u8)[row & 0xff]);
    u16 count = 0;
    for (u16 i = 0; i < strlen(text); i++) {
        if (text[i] != '\n' && text[i] != '*')
            count++;
    }
    g_ScrollerRowBuf = gsys_malloc((u32)count * 0x38, 0);
    FRONTEND_ASSERT(g_ScrollerRowBuf != NULL, "Letters", "scroller.c", 0x238);
    const u8* p = (const u8*)text;
    f32 y = 0.0f;
    const u8* lineBreak = NULL;
    s32 rowIdx = 0;
    u8 ch;
    memset(rows, 0, 0x4c);
    for (;;) {
        u8* obj = gsys_malloc(0x48, 0);
        FRONTEND_ASSERT(obj != NULL, "trow", "scroller.c", 0x245);
    retry:
        *(u32*)(obj + 0x44) = 0;
        memset(obj, 0, 0x44);
        *(u32*)(obj + 0xc) = 0x60009;
        u32 nverts = 0;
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
                spaceIdx[spaces] = (u8)nverts;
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
                u16 mat = (alpha != 0xffff) ? alpha : solid;
                Scroller_InitRow((u8*)g_ScrollerRowBuf + rowIdx * 0x38, mat, x, y, sx, sy, verts + nverts * 3,
                                 (u16)nverts, (const u32*)RE_ADDR(0x005F1520));
                nverts += 4;
                FRONTEND_ASSERT(nverts < 0x200, "vert_index < SCROLLER_NUM_TEMP_VERTS", "scroller.c", 0x2af);
                Scroller_AddRow(obj, (ScrollerNode*)((u8*)g_ScrollerRowBuf + rowIdx * 0x38));
                s16 w = (s16)Font_GetCharWidth(3, (s8)ch);
                x = SF((long double)w / 64.0f * sx + x);
                rowIdx++;
                break;
            }
            }
        }
        lineBreak = NULL;
        if (nverts != 0) {
            *(void**)(obj + 0x24) = gsys_malloc(nverts * 12, 0);
            *(void**)(obj + 0x44) = *(void**)(obj + 0x24);
            FRONTEND_ASSERT(*(void**)(obj + 0x44) != NULL, "trow->Verts", "scroller.c", 0x260);
            hal_MemCopy(*(void**)(obj + 0x44), verts, nverts * 12);
        }
        *(u32*)(obj + 0x14) = nverts;
        hal_ClearObjectViewFlags(obj);
        if (nverts != 0) {
            f32* ov = *(f32**)(obj + 0x44);
            s16 w = (s16)Font_GetCharWidth(3, (s8)lastCh);
            f32 lastX = SF((long double)w / 64.0f * sx + ov[(nverts - 4) * 3]);
            if (centre) {
                f32 off = SF(((long double)8.7f - lastX) / 2.0f);
                for (u16 i = 0; i < nverts; i++)
                    (*(f32**)(obj + 0x44))[i * 3] += off;
            } else {
                f32 off;
                if (spaces != 0)
                    off = SF(((long double)8.7f - lastX) / (s32)spaces);
                else
                    off = SF(((long double)8.7f - lastX) / 2.0f);
                if (off < -0.1f) {
                    gsys_free(*(void**)(obj + 0x44));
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
                        for (u16 j = spaceIdx[k]; j < nverts; j++)
                            (*(f32**)(obj + 0x44))[j * 3] += off;
                    }
                }
            }
            for (u16 i = 0; i < nverts; i++)
                (*(f32**)(obj + 0x44))[i * 3] -= 4.35f;
        }
        Scroller_AddObject((u8*)rows, (ScrollerNode*)obj);
        y = SF(y + 1.2f);
        if (ch == 0)
            break;
    }
    *(u32*)((u8*)rows + 0x14) = 0;
    hal_MtxIdentity((HalMatrix*)((u8*)rows + 0x1c));
    return y;
}
RE_HOOK(0x0043F965, Scroller_BuildLetters);

#define g_FlyByNames  ((const u8*)RE_ADDR(0x005F149C))   // [row] craft count; row table at 0x5f14a0: 4 name pointers
#define g_FlySpeed    RE_GLOBAL(0x00648124, f32)
#define g_ScrollerListener ((void*)RE_ADDR(0x00648040))
// fly_objs (0x90 bytes each from 0x647dc8): +0 craft instance, +4 delay (-0.05 * i), +8 sound emitter
// (0x44 bytes), +0x4c volume, +0x50 position, +0x5c angles, +0x68 previous position, +0x74 route spline
// (0xc), +0x80 route offset, +0x8c craft effect (Glow)
#define FB(i, off, type) (*(type*)((u8*)RE_ADDR(0x00647DC8) + (u32)(i) * 0x90 + (off)))
// scroller_objs (0x30 bytes each from 0x647d58): +0 name, +4 instance, +8 actor, +0xc position,
// +0x18 rotation, +0x24 scale
#define SO(i, off, type) (*(type*)((u8*)RE_ADDR(0x00647D58) + (u32)(i) * 0x30 + (off)))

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
        vel.x = SF(((long double)pos.x - RE_GLOBAL(0x00647DB8, f32)) / a);
        vel.y = SF(((long double)pos.y - RE_GLOBAL(0x00647DBC, f32)) / a);
        vel.z = SF(((long double)pos.z - RE_GLOBAL(0x00647DC0, f32)) / a);
    } else {
        vel.z = 0.0f;
        vel.y = vel.z;
        vel.x = vel.y;
    }
    RE_GLOBAL(0x00647DB8, f32) = pos.x;
    RE_GLOBAL(0x00647DBC, f32) = pos.y;
    RE_GLOBAL(0x00647DC0, f32) = pos.z;
    heading.x = m[2];
    heading.y = m[5];
    heading.z = m[8];
    up.x = -m[1];
    up.y = -m[4];
    up.z = -m[7];
    sndUpdateListener(g_ScrollerListener, &pos, &vel, &heading, &up, 0x7f);
    for (u16 i = 0; i < g_FlyByNames[idx & 0xff]; i++) {
        HalVec3 d;
        d.x = SF((long double)FB(i, 0x50, f32) - FB(i, 0x68, f32));
        d.y = SF((long double)FB(i, 0x54, f32) - FB(i, 0x6c, f32));
        d.z = SF((long double)FB(i, 0x58, f32) - FB(i, 0x70, f32));
        FB(i, 0x68, u32) = FB(i, 0x50, u32);
        FB(i, 0x6c, u32) = FB(i, 0x54, u32);
        FB(i, 0x70, u32) = FB(i, 0x58, u32);
        snd3d_SetEmitter(&FB(i, 8, u8), (HalVec3*)&FB(i, 0x50, f32), &d, (u8)(s32)((long double)FB(i, 0x4c, u8) * g_FlySpeed));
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
    Audio_LoadSong(RE_GLOBAL(0x00704FF0, u32), 2);
    sndVolume(0x7f, 0x32, 0xfe);
    sndVolume(0x78, 0x32, 0xfd);
    RE_GLOBAL(0x00648008, u16) = 0xa0;
    RE_GLOBAL(0x00648022, u8) = 1;
    RE_GLOBAL(0x0064800A, u16) = 0xa0;
    RE_GLOBAL(0x0064801A, u8) = 0x78;
    RE_GLOBAL(0x00648023, u8) = 0x32;
    RE_GLOBAL(0x00648024, u8) = 1;
    RE_GLOBAL(0x00648026, u16) = 0x51e;
    RE_GLOBAL(0x00648028, u16) = 0xf5c;
    RE_GLOBAL(0x0064802A, u16) = 0x1999;
    RE_GLOBAL(0x0064802C, u16) = 0x800;
    snd_HwCallIfActive((void*)RE_ADDR(0x00648008));
    RE_GLOBAL(0x00648030, u32) = sndSeqPlay(2, 2, Audio_GetSongData(2), NULL);
    for (u8 i = 0; i < g_FlyByNames[idx & 0xff]; i++) {
        HalVec3* epos = (HalVec3*)&FB(i, 0x50, f32);
        m = (f32*)Scroller_SetMatrix(0.0f);
        const char* name = RE_ARRAY(0x005F14A0, const char*)[(idx & 0xff) * 4 + i];
        if (name == NULL)
            break;
        switch (*name) {
        case 'a':
            sndAddEmitter(&FB(i, 8, u8), epos, &zero, 10.0f, 0.3f, 0xf, 0xf, 0, 0);
            FB(i, 0x4c, u8) = 0x78;
            break;
        case 'x':
            sndAddEmitter(&FB(i, 8, u8), epos, &zero, 10.0f, 0.5f, 0xf, 0xe, 0, 0);
            FB(i, 0x4c, u8) = 0x78;
            break;
        case 's':
            sndAddEmitter(&FB(i, 8, u8), epos, &zero, 10.0f, 0.0f, 0xf, 0x13, 0x78, 0);
            FB(i, 0x4c, u8) = 0x5a;
            break;
        case 'v':
            sndAddEmitter(&FB(i, 8, u8), epos, &zero, 10.0f, 0.3f, 0xf, 0x12, 0x78, 0);
            FB(i, 0x4c, u8) = 0x64;
            break;
        case 'y':
            sndAddEmitter(&FB(i, 8, u8), epos, &zero, 10.0f, 0.3f, 0xf, 0x11, 0x78, 0);
            FB(i, 0x4c, u8) = 0x64;
            break;
        case 't':
            sndAddEmitterEx(&FB(i, 8, u8), epos, &zero, 21.0f, 0.6f, 0xf, 7, 1, 0x7f, 0x28);
            FB(i, 0x4c, u8) = 0x7f;
            break;
        case 'f':
            sndAddEmitter(&FB(i, 8, u8), epos, &zero, 12.0f, 0.6f, 0xf, 0x2e, 0x78, 0);
            FB(i, 0x4c, u8) = 0x78;
            break;
        case 'k':
            sndAddEmitter(&FB(i, 8, u8), epos, &zero, 10.0f, 0.7f, 0xf, 0x6f, 0x5a, 0);
            FB(i, 0x4c, u8) = 0x6e;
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
    sndAddListener(g_ScrollerListener, &pos, &heading, &heading, &up, 2.0f, 2.0f, 50.0f, 0, 0x7f);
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
    SO(i, 0, const char*) = "+starwars";
    i++;
    SO(i, 0, const char*) = "-starwars_logo";
    i++;
    FRONTEND_ASSERT(i == 2, "i == SCROLLER_MAX_OBJ", "scroller.c", 0x3e0);
    for (i = 0; i < 2; i++) {
        SO(i, 4, void*) = Model_CreateInst(Hangar_ParseLabel(SO(i, 0, const char*)));
        FRONTEND_ASSERT(SO(i, 4, void*) != NULL, "scroller_objs[i].Inst != NULL", "scroller.c", 0x3e5);
        if (i == 1) {
            f32 tint[3];
            tint[0] = SF((long double)RE_ARRAY(0x005F1520, u8)[0] / 256.0f);
            tint[1] = SF((long double)RE_ARRAY(0x005F1520, u8)[1] / 256.0f);
            tint[2] = SF((long double)RE_ARRAY(0x005F1520, u8)[2] / 256.0f);
            Model_TintObjects(*(void**)(*(u8**)(*(u8**)SO(i, 4, u8*) + 0x10) + 0x10), tint);
        }
        u8* g = Actor_FindIn(RE_GLOBAL(0x00648034, void*), SO(i, 0, const char*) + 1);
        SO(i, 8, u8*) = g;
        FRONTEND_ASSERT(g != NULL, "g != NULL", "scroller.c", 0x3f5);
        memcpy(&SO(i, 0xc, u8), g + 0x10, 12);
        memcpy(&SO(i, 0x18, u8), g + 0x1c, 12);
        memcpy(&SO(i, 0x24, u8), g + 0x28, 12);
        HalMatrix* mtx = (HalMatrix*)(SO(i, 4, u8*) + 0x28);
        hal_MtxSetScale(mtx, SO(i, 0x24, f32), SO(i, 0x28, f32), SO(i, 0x2c, f32));
        hal_MtxRotateX(mtx, SO(i, 0x18, f32));
        hal_MtxRotateY(mtx, SO(i, 0x1c, f32));
        hal_MtxRotateZ(mtx, SO(i, 0x20, f32));
        hal_MtxAddTranslation(mtx, SO(i, 0xc, f32), SO(i, 0x10, f32), SO(i, 0x14, f32));
    }
    Model_SetDrawFlags(SO(0, 4, void*), NULL, 0x60000, 0);
    Model_SetDrawFlags(SO(1, 4, void*), NULL, 0x60000, 0);
    for (i = 0; i < 4; i++) {
        const char* pkg = RE_ARRAY(0x005F14E0, const char*)[(idx & 0xff) * 4 + i];
        if (pkg == NULL)
            break;
        Model_LoadPackage(pkg, NULL, 1, 0x10000);
    }
    for (i = 0; i < g_FlyByNames[idx & 0xff]; i++) {
        FB(i, 0, void*) = Model_CreateInst(RE_ARRAY(0x005F14A0, const char*)[(idx & 0xff) * 4 + i]);
        *(u32*)(FB(i, 0, u8*) + 4) = RE_ADDR(0x005F1528);
        FB(i, 4, f32) = (f32)(s32)i * -0.05f;
        FB(i, 0x8c, void*) = Glow_Create(FB(i, 0, void*));
        FRONTEND_ASSERT(FB(i, 0x8c, void*) != NULL, "fly_objs[i].CraftFX", "scroller.c", 0x41a);
        crt_sprintf(name, "route_%d", (s32)i % 3);
        u8* sp = Actor_GetPosition(RE_GLOBAL(0x00648034, void*), &FB(i, 0x74, u8), name);
        FRONTEND_ASSERT(sp != NULL, "sp", "scroller.c", 0x41f);
        memcpy(&FB(i, 0x80, u8), sp + 0x10, 12);
        Camera_SplineLookAt(&FB(i, 0x74, u8), (f32*)&FB(i, 0x80, u8), (f32*)&FB(i, 0x50, u8), (f32*)&FB(i, 0x5c, u8), 0.0f);
        FB(i, 0x68, u32) = 0;
        FB(i, 0x6c, u32) = 0;
        FB(i, 0x70, u32) = 0;
    }
}
RE_HOOK(0x00440B40, Scroller_StartFlyBy);

#define SR_HEAD RE_GLOBAL(0x006480C8, u32)

// Push `node` (next at +0, prev at +4) on the front of the view's node list.
static void SR_Push(u8* node)
{
    *(u32*)node = SR_HEAD;
    if (SR_HEAD != 0)
        ((u32*)SR_HEAD)[1] = (u32)node;
    ((u32*)node)[1] = 0;
    SR_HEAD = (u32)node;
}

void __cdecl Scroller_Run(u8 mode, u8 chapter)
{
    // `node` doubles as the Scroller (objects at +0x10, rows at +0x20) and as the matrix node
    // pushed on the view list (matrix at +0x1c); the original keeps both in one 0x4c byte local.
    u8 node[0x80] __attribute__((aligned(4)));
    HalMatrix* nodeMtx = (HalMatrix*)(node + 0x1c);
    char name[0x20];
    Scroller_InitView();
    crt_sprintf(name, "planet_%d", (s32)chapter);
    Backdrop* planet = Backdrop_Load(name, 2, 0x40, 0x20, NULL, RE_GLOBAL(0x00704FF0, u32));
    FRONTEND_ASSERT(planet != NULL, "planet", "scroller.c", 0xbd);
    Backdrop_SetPosition(planet, (s16)0xfec0, 0x96);
    LayerPool_Add(RE_GLOBAL(0x00647D24, LayerPool*), Backdrop_GetLayer(planet), 0xa);
    Model_InitSystem();
    Model_LoadPackage("frontend/starwars/starwars", NULL, 0, 0);
    Scroller_LoadPlayerCraft(chapter);
    Scroller_StartFlyBy(chapter);
    TexAnim_Init(4);
    Glow_LoadTexture("frontend/ref_TM");
    f32 len = Scroller_BuildLetters(chapter, node);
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
        SR_HEAD = 0;
        RE_GLOBAL(0x006480D0, FontLayer*) = LayerPool_BuildDrawList(RE_GLOBAL(0x00647D24, LayerPool*));
        Scroller_SetMatrix(flyT);
        Scroller_PlayFlyBy(dt, flyT, chapter);
        SR_Push(*(u8**)RE_ADDR(0x00647D5C) + 0xc);
        hal_SetBorderFlagA(1);
        hal_RenderView((void*)RE_ADDR(0x006480C8));
        hal_FinishView();
        SR_HEAD = 0;
        RE_GLOBAL(0x006480D0, FontLayer*) = LayerPool_BuildDrawList(RE_GLOBAL(0x00647D20, LayerPool*));
        switch (state) {
        case 0:
            hal_MtxSetTranslation(nodeMtx, 0.6f, camY, 4.2f);
            hal_MtxRotateX(nodeMtx, -72.0f);
            hal_MtxAddTranslation(nodeMtx, 0.0f, -0.12f, 0.0f);
            SR_Push(node);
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
            SR_Push(node);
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
                Scroller_UncacheObjects(node);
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
                u8* slot = (u8*)RE_ADDR(0x00647DC8) + (u32)n * 0x90;
                f32 s = 0.0125f;
                HalMatrix* m = (HalMatrix*)(*(u8**)slot + 0x28);
                f32* prog = (f32*)(slot + 4);
                *prog = (f32)((double)dt / (double)7.0f + (double)*prog);
                if (*prog > 0.98f)
                    finished = 1;
                f32 t = *prog;
                if (t < 0.0f)
                    t = 0.0f;
                else if (!(t <= 1.0f))
                    t = 1.0f;
                hal_MtxSetScale(m, s, s, s);
                Camera_SplineLookAtEx(slot + 0x74, (f32*)(slot + 0x80), (f32*)(slot + 0x50), (f32*)(slot + 0x5c), 4.0f,
                                      *(u32*)&s, t);
                hal_MtxRotateZ(m, *(f32*)(slot + 0x64));
                hal_MtxRotateX(m, *(f32*)(slot + 0x5c));
                hal_MtxRotateY(m, *(f32*)(slot + 0x60));
                *(f32*)(slot + 0x50) = *(f32*)(slot + 0x50) + 0.625f;
                *(f32*)(slot + 0x54) = *(f32*)(slot + 0x54) + 1.375f;
                hal_MtxAddTranslation(m, *(f32*)(slot + 0x50), *(f32*)(slot + 0x54), *(f32*)(slot + 0x58));
                Model_Draw((void*)RE_ADDR(0x006480C8), *(void**)slot, slot + 0x50, *(f32*)(**(u8***)slot + 0x44) * s);
                f32 eye[3] = {0.0f, flyT, 0.0f};
                Glow_Draw(*(void**)(slot + 0x8c), eye, 6.0f);
            }
            break;
        }
        default:
            break;
        }
    done_switch:
        if (planetOn == 1) {
            u8* inst = RE_GLOBAL(0x00647D8C, u8*);
            HalMatrix* m = (HalMatrix*)(inst + 0x28);
            u8* obj = (u8*)RE_ADDR(0x00647D88);
            *(f32*)(obj + 0x14) = planetZ;
            hal_MtxSetScale(m, *(f32*)(obj + 0x24) * 0.2f, *(f32*)(obj + 0x28) * 0.2f, *(f32*)(obj + 0x2c) * 0.2f);
            hal_MtxRotateX(m, *(f32*)(obj + 0x18));
            hal_MtxRotateY(m, *(f32*)(obj + 0x1c));
            hal_MtxRotateZ(m, *(f32*)(obj + 0x20));
            hal_MtxAddTranslation(m, *(f32*)(obj + 0xc), *(f32*)(obj + 0x10), *(f32*)(obj + 0x14) * 0.2f);
            SR_Push(inst + 0xc);
        } else {
            frame++;
            if (frame == 4) {
                Model_FreeInst(RE_GLOBAL(0x00647D8C, void*));
                RE_GLOBAL(0x00647D8C, u32) = 0;
            }
            if (frame == 8)
                LayerPool_SetVisible(RE_GLOBAL(0x00647D24, LayerPool*), Backdrop_GetLayer(planet), 1);
        }
        hal_SetFog(0, 0, 0, fogStart, fogEnd);
        hal_SetBorderFlagA(0);
        hal_RenderView((void*)RE_ADDR(0x006480C8));
        hal_TerminateFrameDL();
        hal_EndFrame();
        Debug_ScreenshotKey();
        Settings_GetSeenBit(chapter + 1);
        u8 seen = 1;                                    // the original overwrites the result with 1
        seen = (seen && (Input_GetMenuKeys(mode) & 0x9000) != 0) ? 1 : 0;
        if (Fade_Update(RE_GLOBAL(0x00647D20, LayerPool*), (const s32*)RE_ADDR(0x006480C8), dt))
            break;
        if ((seen || finished) && !Fade_IsActive()) {
            sndSeqVolume(0, 0x12c, RE_GLOBAL(0x00648030, u32), 1);
            sndVolume(0, 0x12c, 0xfe);
            Fade_Begin(RE_GLOBAL(0x00647D20, LayerPool*), (const s32*)RE_ADDR(0x006480C8), 16.0f);
        }
    }
    sndSilence();
    while (!sndIsIdle())
        ;
    hal_BackendEndScene();
    Fade_End(RE_GLOBAL(0x00647D20, LayerPool*), (const s32*)RE_ADDR(0x006480C8));
    Backdrop_Release(planet);
    Scroller_HwCallLocked();
    Scroller_FreeFlyBy(chapter);
    Scroller_FreeObjects(node);
    Scroller_Free();
    Settings_SetSeenBit(chapter + 1);
}
RE_HOOK(0x0043EC30, Scroller_Run);
