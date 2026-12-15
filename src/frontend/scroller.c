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
