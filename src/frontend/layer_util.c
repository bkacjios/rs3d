// frontend/layer_util.c: LayerPool, a priority-sorted list of FontLayers that are drawn together.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\layer_util.c.
#include "frontend/common.h"

// 0043a5b0: asserts num_layers < 256 (the draw-list builder uses a 256-entry temp array).
LayerPool* __cdecl LayerPool_Create(u16 num_layers)
{
    FE_ASSERT(num_layers < 256, "num_layers < 256", "layer_util.c", 0x29);
    LayerPool* p = (LayerPool*)gsys_malloc(sizeof(LayerPool), 0);
    FE_ASSERT(p != NULL, "p", "layer_util.c", 0x2b);
    p->Items = (LayerPoolItem*)gsys_malloc(num_layers * sizeof(LayerPoolItem), 0);
    FE_ASSERT(p->Items != NULL, "p->Items", "layer_util.c", 0x2d);
    p->NumLayers = 0;
    p->MaxNumLayers = num_layers;
    return p;
}
RE_HOOK(0x0043A5B0, LayerPool_Create);

// 0043a64c
void __cdecl LayerPool_Destroy(LayerPool* pool)
{
    gsys_free(pool->Items);
    gsys_free(pool);
}
RE_HOOK(0x0043A64C, LayerPool_Destroy);

// 0043a665: sorted insert (stable: after equal priorities). A layer already in the pool is ignored.
// Indices are u8 in the original, so a pool cannot be searched past 255 entries.
void __cdecl LayerPool_Add(LayerPool* pool, FontLayer* layer, u8 priority)
{
    FE_ASSERT(pool->NumLayers < pool->MaxNumLayers, "pool->NumLayers < pool->MaxNumLayers", "layer_util.c", 0x46);
    for (u8 i = 0; i < pool->NumLayers; i++)
        if (pool->Items[i].layer == layer)
            return;
    u8 at = 0;
    while (at < pool->NumLayers && pool->Items[at].priority < priority)
        at++;
    for (u8 i = (u8)pool->NumLayers; at < i; i--) {
        pool->Items[i].layer = pool->Items[i - 1].layer;
        pool->Items[i].priority = pool->Items[i - 1].priority;
        pool->Items[i].visible = pool->Items[i - 1].visible;
    }
    pool->Items[at].layer = layer;
    pool->Items[at].priority = priority;
    pool->Items[at].visible = 0;
    pool->NumLayers++;
}
RE_HOOK(0x0043A665, LayerPool_Add);

// 0043a806. Quirk kept: the count is decremented even when the layer is not in the pool.
void __cdecl LayerPool_Remove(LayerPool* pool, FontLayer* layer)
{
    if (pool->NumLayers == 0)
        return;
    u8 i = 0;
    while (i < pool->NumLayers && pool->Items[i].layer != layer)
        i++;
    if (i != pool->NumLayers) {
        for (; (int)i < (int)pool->NumLayers - 1; i++) {
            pool->Items[i].layer = pool->Items[i + 1].layer;
            pool->Items[i].priority = pool->Items[i + 1].priority;
            pool->Items[i].visible = pool->Items[i + 1].visible;
        }
    }
    pool->NumLayers--;
}
RE_HOOK(0x0043A806, LayerPool_Remove);

static LayerPoolItem* FindItem(LayerPool* pool, FontLayer* layer)
{
    for (u8 i = 0; i < pool->NumLayers; i++)
        if (pool->Items[i].layer == layer)
            return &pool->Items[i];
    return NULL;
}

// 0043a922
void __cdecl LayerPool_SetVisible(LayerPool* pool, FontLayer* layer, u8 visible)
{
    LayerPoolItem* item = FindItem(pool, layer);
    if (item)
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
    FontLayer** layers = (FontLayer**)gsys_malloc(256 * sizeof(FontLayer*), 0);
    FE_ASSERT(layers != NULL, "layers", "layer_util.c", 0xbc);
    u8 n = 0;
    layers[0] = NULL;
    for (u8 i = 0; i < pool->NumLayers; i++) {
        const LayerPoolItem* item = &pool->Items[i];
        FontLayer* l = (*item).layer;
        if ((*item).visible != 0 && ((l->flags & HALBMP_TRANSLUCENT) == 0 || l->rgba[3] != 0) && l->cols != 0 &&
            l->rows != 0)
            layers[n++] = l;
    }
    for (u8 i = 0; i < n; i++) {
        layers[i]->prev = (i == 0) ? NULL : layers[i - 1];
        layers[i]->next = (i == n - 1) ? NULL : layers[i + 1];
    }
    FontLayer* head = layers[0];
    gsys_free(layers);
    return head;
}
RE_HOOK(0x0043AA6F, LayerPool_BuildDrawList);
