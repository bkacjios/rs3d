// frontend/layer_util.c: LayerPool, a priority-sorted list of FontLayers that are drawn together.
// (The JPEG block decoder shares this address range in the EXE and is not decompiled yet.)
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\layer_util.c.
#include "frontend/common.h"

// 0043a5b0: asserts maxLayers < 256 (the draw-list builder uses a 256-entry temp array).
LayerPool* __cdecl LayerPool_Create(u16 maxLayers)
{
    FRONTEND_ASSERT(maxLayers < 256, "num_layers < 256", "layer_util.c", 0x29);
    LayerPool* pool = (LayerPool*)gsys_malloc(8, 0);
    FRONTEND_ASSERT(pool != nullptr, "p", "layer_util.c", 0x2b);
    pool->items = (LayerPoolItem*)gsys_malloc((u32)maxLayers << 3, 0);
    FRONTEND_ASSERT(pool->items != nullptr, "p->Items", "layer_util.c", 0x2d);
    pool->count = 0;
    pool->capacity = maxLayers;
    return pool;
}
RE_HOOK(0x0043A5B0, LayerPool_Create);

// 0043a64c
void __cdecl LayerPool_Destroy(LayerPool* pool)
{
    gsys_free(pool->items);
    gsys_free(pool);
}
RE_HOOK(0x0043A64C, LayerPool_Destroy);

// 0043a665: sorted insert (stable: after equal priorities). A layer already in the pool is ignored.
// Indices are u8 in the original, so a pool cannot be searched past 255 entries.
void __cdecl LayerPool_Add(LayerPool* pool, FontLayer* layer, u8 priority)
{
    FRONTEND_ASSERT(pool->count < pool->capacity, "pool->NumLayers < pool->MaxNumLayers", "layer_util.c", 0x46);
    for (u8 i = 0; i < pool->count; i++)
        if (pool->items[i].layer == layer)
            return;
    u8 at = 0;
    while (at < pool->count && pool->items[at].priority < priority)
        at++;
    for (u8 i = (u8)pool->count; at < i; i--) {
        pool->items[i].layer = pool->items[i - 1].layer;
        pool->items[i].priority = pool->items[i - 1].priority;
        pool->items[i].visible = pool->items[i - 1].visible;
    }
    pool->items[at].layer = layer;
    pool->items[at].priority = priority;
    pool->items[at].visible = 0;
    pool->count++;
}
RE_HOOK(0x0043A665, LayerPool_Add);

// 0043a806. Quirk kept: the count is decremented even when the layer is not in the pool.
void __cdecl LayerPool_Remove(LayerPool* pool, FontLayer* layer)
{
    if (pool->count == 0)
        return;
    u8 i = 0;
    while (i < pool->count && pool->items[i].layer != layer)
        i++;
    if (i != pool->count) {
        for (; (int)i < (int)pool->count - 1; i++) {
            pool->items[i].layer = pool->items[i + 1].layer;
            pool->items[i].priority = pool->items[i + 1].priority;
            pool->items[i].visible = pool->items[i + 1].visible;
        }
    }
    pool->count--;
}
RE_HOOK(0x0043A806, LayerPool_Remove);

static LayerPoolItem* FindItem(LayerPool* pool, FontLayer* layer)
{
    for (u8 i = 0; i < pool->count; i++)
        if (pool->items[i].layer == layer)
            return &pool->items[i];
    return nullptr;
}

// 0043a922
void __cdecl LayerPool_SetVisible(LayerPool* pool, FontLayer* layer, u8 visible)
{
    if (LayerPoolItem* item = FindItem(pool, layer))
        item->visible = visible;
}
RE_HOOK(0x0043A922, LayerPool_SetVisible);

// 0043a97d
u8 __cdecl LayerPool_GetVisible(LayerPool* pool, FontLayer* layer)
{
    LayerPoolItem* item = FindItem(pool, layer);
    return item ? item->visible : 0;
}
RE_HOOK(0x0043A97D, LayerPool_GetVisible);

// 0043a9d7: re-sorts a layer (remove + add), keeping its visibility.
void __cdecl LayerPool_SetPriority(LayerPool* pool, FontLayer* layer, u8 priority)
{
    LayerPoolItem* item = FindItem(pool, layer);
    if (!item)
        return;
    u8 visible = item->visible;
    LayerPool_Remove(pool, layer);
    LayerPool_Add(pool, layer, priority);
    LayerPool_SetVisible(pool, layer, visible);
}
RE_HOOK(0x0043A9D7, LayerPool_SetPriority);

// 0043aa6f: collects the layers to draw (visible, non-empty, not fully transparent when blended)
// and links them through FontLayer::next/prev in pool order. Returns the first one or NULL.
FontLayer* __cdecl LayerPool_BuildDrawList(LayerPool* pool)
{
    FontLayer** list = (FontLayer**)gsys_malloc(0x400, 0);
    FRONTEND_ASSERT(list != nullptr, "layers", "layer_util.c", 0xbc);
    u8 n = 0;
    list[0] = nullptr;
    for (u8 i = 0; i < pool->count; i++) {
        const LayerPoolItem& item = pool->items[i];
        FontLayer* l = item.layer;
        if (item.visible != 0 && ((l->flags & 1) == 0 || l->rgba[3] != 0) && l->numChars != 0 &&
            l->unk_0a != 0)
            list[n++] = l;
    }
    for (u8 i = 0; i < n; i++) {
        list[i]->prev = (i == 0) ? nullptr : list[i - 1];
        list[i]->next = (i == n - 1) ? nullptr : list[i + 1];
    }
    FontLayer* head = list[0];
    gsys_free(list);
    return head;
}
RE_HOOK(0x0043AA6F, LayerPool_BuildDrawList);
