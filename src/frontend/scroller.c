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
HalMatrix* __cdecl Scroller_SetMatrix(f32 y)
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
void __cdecl Scroller_AddRow(u8* s, ScrollerNode* row)
{
    Scroller_Append((ScrollerNode**)(s + 0x20), row);
}
RE_HOOK(0x00440346, Scroller_AddRow);

// 0044038e: append an object to the list at +0x10
void __cdecl Scroller_AddObject(u8* s, ScrollerNode* obj)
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
#define g_FlyByCraftCount ((const u8*)0x005F149C)
void __cdecl Scroller_FreeFlyBy(u32 idx)
{
    for (u8 i = 0; i < 2; i++) {
        void* inst = *(void**)((u8*)0x00647D5C + i * 0x30);
        if (inst)
            Model_FreeInst(inst);
    }
    for (u8 i = 0; i < g_FlyByCraftCount[idx & 0xff]; i++)
        Model_FreeInst(*(void**)((u8*)0x00647DC8 + i * 0x90));
}
RE_HOOK(0x0044112F, Scroller_FreeFlyBy);

// 004411cf: remember the player's craft (GameInfo.craft at 0x704221, 0..8) for scroller row `row`.
// Each row (0x10 bytes at 0x5f14a0) keeps a name at +0 and, at +0x40 (0x5f14e0), up to four craft
// strings; the craft's string is appended unless it is already listed. The two strings per craft
// are 0x5f195c.. literals in the original's data.
void __cdecl Scroller_LoadPlayerCraft(u8 row)
{
    static const u32 listed[9] = {0x5f195c, 0x5f1974, 0x5f198c, 0x5f19a4, 0x5f19bc, 0x5f19e0, 0x5f19fc, 0x5f1a1c, 0x5f1a30};
    static const u32 named[9] = {0x5f196c, 0x5f1984, 0x5f199c, 0x5f19b4, 0x5f19d4, 0x5f19f4, 0x5f1a10, 0x5f1a2c, 0x5f1a38};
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
void __cdecl Scroller_InitRow(u8* row, u16 tex, f32 x0, f32 y0, f32 sx, f32 sy, f32* verts, u16 base, const u32* flags)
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
