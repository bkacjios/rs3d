// Game object system: object pool, node lists and message delivery (src/main/message.c,
// 0x0046d250..0x0046f18b). Decompiled from ROGUE SQUADRON.EXE v1.0. See docs/sim.md.
//
// Every entity of a mission is a GameObj with a handler function. Objects are grouped in lists of
// 8-byte nodes (nodes_pool, 2048 entries). A list is named by the id of its head node; the
// game's broadcast lists live in g_ObjLists (0x7071a0). msg_SendToList walks a list and calls each
// object's handler. Deleting an object while a message is being delivered to it (lock > 0) only
// marks it; the last unlock deletes it.
#include "main/object.h"
#include "main/extern.h"
#include "main/sim.h"

#define g_nodeFreeHead      RE_GLOBAL(0x0064B228, u16)
RE_VAR(0x0064B22C, GameObj**, g_objFreeStack);
RE_VAR_DEF(0x0064B22C, 0x4, GameObj**, g_objFreeStack);
RE_VAR(0x0064B230, ObjMemPage *, g_objMemPagesLarge);
RE_VAR_DEF(0x0064B230, 0x4, ObjMemPage *, g_objMemPagesLarge);
RE_VAR(0x0064B234, ObjNode *, g_nodesPool);
RE_VAR_DEF(0x0064B234, 0x4, ObjNode *, g_nodesPool);
RE_VAR(0x0064B238, GameObj *, g_objPool);
RE_VAR_DEF(0x0064B238, 0x4, GameObj *, g_objPool);
RE_VAR(0x0064B23C, ObjMemPage *, g_objMemPagesSmall);
RE_VAR_DEF(0x0064B23C, 0x4, ObjMemPage *, g_objMemPagesSmall);
#define g_objFreeTop        RE_GLOBAL(0x00704CD0, s32)
#define g_ObjLists          RE_ARRAY(0x007071A0, u16)

// Not decompiled yet (object.c)



static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\message.c";

static const u16 NODE_NIL = 0xffff;
static const int NUM_NODES = 0x800;
static const int NUM_OBJS = 0xc0;
static const int MAX_GROUPS_MEMBER = 16;

static inline ObjNode* Node(u16 id) { return &g_nodesPool[id]; }

// Puts node at the head of the free list (it must already be unlinked).
static inline void Node_PushFree(u16 node)
{
    Node(node)->next = g_nodeFreeHead;
    if (g_nodeFreeHead != NODE_NIL)
        Node(g_nodeFreeHead)->prev = node;
    Node(node)->prev = NODE_NIL;
    g_nodeFreeHead = node;
}

static inline void Node_Unlink(u16 node)
{
    if (Node(node)->next != NODE_NIL)
        Node(Node(node)->next)->prev = Node(node)->prev;
    if (Node(node)->prev != NODE_NIL)
        Node(Node(node)->prev)->next = Node(node)->next;
}

// 0046d250
void __cdecl Node_InitPool()
{
    g_nodesPool = (ObjNode*)gsys_malloc(NUM_NODES * sizeof(ObjNode), 0);
    if (g_nodesPool == NULL)
        Assert_Fail("nodes_pool != NULL", kFile, 100);
    for (int i = 0; i < NUM_NODES; i++) {
        g_nodesPool[i].obj = NULL;
        g_nodesPool[i].prev = (u16)(i - 1);
        g_nodesPool[i].next = (u16)(i + 1);
    }
    // Node 0: head of the all-objects list, node 1: its tail sentinel.
    Node(0)->prev = NODE_NIL;
    Node(0)->next = 1;
    Node(1)->prev = 0; // overwritten below: the original stores both
    Node(1)->next = NODE_NIL;
    Node(1)->next = NODE_NIL;
    Node(1)->prev = NODE_NIL;
    // Free list: 2 .. 2047
    Node(2)->prev = NODE_NIL;
    Node(NUM_NODES - 1)->next = NODE_NIL;
    g_nodeFreeHead = 2;
}
RE_HOOK(0x0046D250, Node_InitPool);

// 0046d342
void __cdecl Node_ShutdownPool()
{
    gsys_free(g_nodesPool);
    g_nodesPool = NULL;
}
RE_HOOK(0x0046D342, Node_ShutdownPool);

// Takes the first free node.
static inline u16 Node_PopFree()
{
    u16 node = g_nodeFreeHead;
    g_nodeFreeHead = Node(node)->next;
    if (g_nodeFreeHead != NODE_NIL)
        Node(g_nodeFreeHead)->prev = NODE_NIL;
    return node;
}

// 0046d35c: a new empty list (a lone head node). The owner, if any, remembers the node so that
// deleting the owner frees it.
u16 __cdecl List_Create(GameObj* owner)
{
    if (g_nodeFreeHead == NODE_NIL)
        return NODE_NIL;
    u16 node = Node_PopFree();
    Node(node)->prev = NODE_NIL;
    Node(node)->next = NODE_NIL;
    Node(node)->obj = NULL;
    if (owner != NULL) {
        if (owner->numGroups >= MAX_GROUPS_MEMBER)
            Assert_Fail("obj->num_groups_member < MAX_GROUPS_MEMBER", kFile, 0x99);
        owner->groups[owner->numGroups] = node;
        owner->numGroups++;
    }
    return node;
}
RE_HOOK(0x0046D35C, List_Create);

// 0046d459: links obj into the list, behind every member of higher priority. obj may be NULL
// (inserts an empty node at the end of the high-priority run, i.e. right after the head).
u16 __cdecl List_Insert(u16 list, GameObj* obj)
{
    if (obj != NULL && obj->numGroups >= MAX_GROUPS_MEMBER)
        return NODE_NIL;
    s8 priority = obj != NULL ? obj->priority : 0;
    if (list == NODE_NIL)
        Assert_Fail("group_id != NODE_NIL", kFile, 0xad);
    if (g_nodeFreeHead == NODE_NIL)
        return NODE_NIL;
    u16 node = Node_PopFree();

    u16 after = list;
    for (u16 cur = list; cur != NODE_NIL; cur = Node(cur)->next) {
        if (Node(cur)->obj != NULL) {
            if (Node(cur)->obj->priority <= priority)
                break;
            after = cur;
        }
    }
    Node(node)->next = Node(after)->next;
    if (Node(node)->next != NODE_NIL)
        Node(Node(node)->next)->prev = node;
    Node(node)->prev = after;
    Node(after)->next = node;
    Node(node)->obj = obj;
    if (obj != NULL) {
        obj->groups[obj->numGroups] = node;
        obj->numGroups++;
    }
    return node;
}
RE_HOOK(0x0046D459, List_Insert);

// 0046d679: takes one membership node away from obj and frees it. No-op if obj does not own it.
void __cdecl Node_Remove(u16 node, GameObj* obj)
{
    int i = obj->numGroups;
    do {
        i--;
        if (i < 0)
            return;
    } while (obj->groups[i] != node);
    obj->numGroups--;
    for (; i < obj->numGroups; i++)
        obj->groups[i] = obj->groups[i + 1];
    Node_Unlink(node);
    Node_PushFree(node);
}
RE_HOOK(0x0046D679, Node_Remove);

// 0046d80a: delivers msg to every object in the chain starting at node `list` (the head itself
// included). A handler returning 0 stops the broadcast. The handler may delete objects or change
// the list: the walk continues at the saved next node only if the list around the current node is
// unchanged, otherwise it stops.
s32 __cdecl msg_SendToList(u16 list, s16 msg, void* data)
{
    u16 node = list;
    while (node != NODE_NIL) {
        u16 next;
        GameObj* obj = Node(node)->obj;
        if (obj == NULL) {
            next = Node(node)->next;
        } else {
            obj->lock++;
            if ((obj->flags & OBJF_DELETED) == 0) {
                u16 prev = Node(node)->prev;
                next = Node(node)->next;
                s32 keepGoing = ((ObjHandlerFn)obj->handler)(obj, msg, data);
                if (keepGoing == 0)
                    next = NODE_NIL;
                else if (Node(node)->prev == prev)
                    next = Node(node)->next;          // current node still in place
                else if (next != NODE_NIL && Node(next)->prev != prev)
                    next = NODE_NIL;                 // list changed around us
            } else {
                next = Node(node)->next;
            }
            obj->lock--;
            if (obj->lock == 0 && (obj->flags & OBJF_DELETED) != 0)
                Obj_Delete(node);
        }
        node = next;
    }
    return 1;
}
RE_HOOK(0x0046D80A, msg_SendToList);

// 0046d9c8
void __cdecl Obj_InitPool()
{
    g_objPool = (GameObj*)gsys_malloc(NUM_OBJS * sizeof(GameObj), 0);
    if (g_objPool == NULL)
        Assert_Fail("obj_pool != NULL", kFile, 0x162);
    g_objFreeStack = (GameObj**)gsys_malloc(NUM_OBJS * sizeof(GameObj*), 0);
    if (g_objFreeStack == NULL)
        Assert_Fail("free_obj != NULL", kFile, 0x164);
    for (int i = 0; i < NUM_OBJS; i++)
        g_objFreeStack[i] = &g_objPool[i];
    g_objFreeTop = NUM_OBJS - 1;
    g_objMemPagesLarge = NULL;
    g_objMemPagesSmall = NULL;
}
RE_HOOK(0x0046D9C8, Obj_InitPool);

// 0046da88: deletes every object (spins until all are unlocked), then frees all memory.
void __cdecl Obj_ShutdownPool()
{
    while (g_objFreeTop < NUM_OBJS - 1)
        Obj_DeleteLowestPriority();
    while (g_objMemPagesSmall != NULL) {
        ObjMemPage* page = g_objMemPagesSmall;
        g_objMemPagesSmall = page->next;
        gsys_free(page);
    }
    while (g_objMemPagesLarge != NULL) {
        ObjMemPage* page = g_objMemPagesLarge;
        g_objMemPagesLarge = page->next;
        gsys_free(page);
    }
    gsys_free(g_objFreeStack);
    gsys_free(g_objPool);
    g_objFreeStack = NULL;
    g_objPool = NULL;
}
RE_HOOK(0x0046DA88, Obj_ShutdownPool);

// 0046db18: frees one object slot: walks the all-objects list backwards from its tail sentinel
// (lowest priority first) and deletes the first object that is not locked.
void __cdecl Obj_DeleteLowestPriority()
{
    u16 node = Node(1)->prev;
    while (true) {
        if (node == NODE_NIL)
            return;
        if (Node(node)->obj != NULL && Node(node)->obj->lock == 0)
            break;
        node = Node(node)->prev;
    }
    Obj_Delete(node);
}
RE_HOOK(0x0046DB18, Obj_DeleteLowestPriority);

// Common part of Obj_Create / Obj_CreateAlt.
static u16 Obj_CreateWith(void* handler, void* params, u16 flags, s8 priority, s16 createMsg,
                          int lineFree, int lineId)
{
    if (g_objFreeTop < 0) {
        Obj_DeleteLowestPriority();
        if (g_objFreeTop < 0)
            Assert_Fail("next_free_obj >= 0", kFile, lineFree);
    }
    GameObj* obj = g_objFreeStack[g_objFreeTop];
    g_objFreeTop--;
    obj->mem = NULL;
    obj->frame = NULL;
    obj->inst = NULL;
    obj->handler = handler;
    obj->ai = NULL;
    obj->flags = flags;
    obj->numGroups = 0;
    obj->lock = 0;
    obj->priority = priority;
    obj->id = List_Create(obj);
    if (obj->id == NODE_NIL)
        Assert_Fail("obj->id != NODE_NIL", kFile, lineId);
    Node(obj->id)->obj = obj;
    List_Insert(0, obj);
    Obj_AllocMem(obj);
    msg_SendToList(obj->id, createMsg, params);
    return obj->id;
}

// 0046db96: creates an object and sends it MSG_CREATE(params). Returns its id.
u16 __cdecl Obj_Create(void* handler, void* params, u16 flags, s8 priority)
{
    return Obj_CreateWith(handler, params, flags, priority, MSG_CREATE, 0x26e, 0x27f);
}
RE_HOOK(0x0046DB96, Obj_Create);

// 0046df1c: same, with message 8.
u16 __cdecl Obj_CreateAlt(void* handler, void* params, u16 flags, s8 priority)
{
    return Obj_CreateWith(handler, params, flags, priority, MSG_CREATE_ALT, 0x29e, 0x2af);
}
RE_HOOK(0x0046DF1C, Obj_CreateAlt);

static inline ObjMemPage** Obj_PageList(const GameObj* obj)
{
    return (obj->flags & OBJF_SMALL_MEM) ? &g_objMemPagesSmall : &g_objMemPagesLarge;
}

static inline int Obj_BlockSize(const GameObj* obj)
{
    return (obj->flags & OBJF_SMALL_MEM) ? OBJMEM_SMALL : OBJMEM_LARGE;
}

// 0046dccb: takes a memory block from the first page of the matching list. The list is kept
// roughly sorted by free count, fullest first: a page moves one place forward when it becomes
// fuller than its predecessor, and leaves the list when full.
void __cdecl Obj_AllocMem(GameObj* obj)
{
    if (obj->flags & OBJF_NO_MEM)
        return;
    ObjMemPage** head = Obj_PageList(obj);
    ObjMemPage* page = *head;
    if (page == NULL) {
        page = (ObjMemPage*)gsys_malloc(sizeof(ObjMemPage), 0);
        if (page == NULL)
            Assert_Fail("omem != NULL", kFile, 0x1a7);
        page->prev = NULL;
        page->next = NULL;
        for (int i = 0; i < 0x40; i++)
            page->freeSlots[i] = (s8)i;
        page->freeCount = (obj->flags & OBJF_SMALL_MEM) ? 0x3f : 0x1f;
        *head = page;
    }
    obj->memSlot = page->freeSlots[page->freeCount];
    int offset = page->freeSlots[page->freeCount] * Obj_BlockSize(obj);
    page->freeCount--;
    obj->mem = page->data + offset;

    if (page->freeCount < 0) {
        // Full: take it out of the list.
        if (page->prev == NULL)
            *head = page->next;
        else
            page->prev->next = page->next;
        if (page->next != NULL)
            page->next->prev = page->prev;
        page->prev = NULL;
        page->next = NULL;
    } else if (page->prev != NULL && page->freeCount < page->prev->freeCount) {
        // Swap with the previous page.
        if (page->next != NULL)
            page->next->prev = page->prev;
        page->prev->next = page->next;
        page->next = page->prev;
        if (page->prev->prev == NULL)
            *head = page;
        else
            page->prev->prev->next = page;
        page->prev = page->prev->prev;
        page->next->prev = page;
    }
}
RE_HOOK(0x0046DCCB, Obj_AllocMem);

// 0046e051: deletes the object that node `id` refers to (any of its nodes works). Locked objects
// are only marked; msg_SendToList deletes them when the last lock is released.
void __cdecl Obj_Delete(u16 id)
{
    GameObj* obj = Node(id)->obj;
    if (obj == NULL)
        return;
    if (obj->lock != 0) {
        obj->flags |= OBJF_DELETED;
        return;
    }
    obj->frame = NULL;
    obj->lock++;
    if (obj->handler != NULL)
        ((ObjHandlerFn)obj->handler)(obj, MSG_DESTROY, NULL);
    obj->lock--;
    Obj_FreeMem(obj);
    // Free every node that refers to the object (its self node and list memberships).
    // Quirk kept: the nodes keep their stale obj pointer until reused.
    for (int i = obj->numGroups - 1; i >= 0; i--) {
        u16 node = obj->groups[i];
        Node_Unlink(node);
        Node_PushFree(node);
    }
    g_objFreeTop++;
    g_objFreeStack[g_objFreeTop] = obj;
}
RE_HOOK(0x0046E051, Obj_Delete);

// 0046e263: returns the object's memory block to its page. Without a page (OBJF_NO_MEM) the
// handler may have put a gsys block in obj->mem; that one is freed (and mem left as is).
void __cdecl Obj_FreeMem(GameObj* obj)
{
    if (obj->flags & OBJF_NO_MEM) {
        if (obj->mem != NULL)
            gsys_free(obj->mem);
        return;
    }
    ObjMemPage** head = Obj_PageList(obj);
    ObjMemPage* page = (ObjMemPage*)((u8*)obj->mem - (obj->memSlot * Obj_BlockSize(obj) + offsetof(ObjMemPage, data)));
    page->freeCount++;
    page->freeSlots[page->freeCount] = obj->memSlot;
    if (page->next == NULL && page->prev == NULL && page->freeCount == 0) {
        // Was full (not listed): put it back at the head.
        page->next = *head;
        if (page->next != NULL)
            page->next->prev = page;
        *head = page;
    } else if (page->next != NULL && page->next->freeCount < page->freeCount) {
        // Swap with the next page.
        if (page->prev == NULL)
            *head = page->next;
        else
            page->prev->next = page->next;
        page->next->prev = page->prev;
        if (page->next->next != NULL)
            page->next->next->prev = page;
        page->prev = page->next;
        page->next = page->prev->next;
        page->prev->next = page;
    }
    obj->mem = NULL;
    obj->flags &= ~(OBJF_SMALL_MEM | OBJF_EXT_MEM);
}
RE_HOOK(0x0046E263, Obj_FreeMem);

// 0046e422
GameObj* __cdecl Obj_Get(u16 id)
{
    return Node(id)->obj;
}
RE_HOOK(0x0046E422, Obj_Get);

// 0046e438
ObjFrame* __cdecl Obj_GetFrame(u16 id)
{
    GameObj* obj = Node(id)->obj;
    return obj != NULL ? (ObjFrame*)obj->frame : NULL;
}
RE_HOOK(0x0046E438, Obj_GetFrame);

static inline void Iter_Set(ObjListIter* it, u16 node)
{
    it->cur = node;
    it->next = Node(node)->next;
    it->nextNext = it->next == NODE_NIL ? NODE_NIL : Node(it->next)->next;
}

// The iterator is still valid if the next node is where it was when the iterator was filled.
static inline bool Iter_Valid(const ObjListIter* it)
{
    u16 next = it->next;
    if (next == Node(it->cur)->next)
        return true;
    return next != NODE_NIL && it->nextNext == Node(next)->next &&
           (it->nextNext == NODE_NIL || next == Node(it->nextNext)->prev);
}

// 0046e464: id of the first object at or after node `list`.
u16 __cdecl List_First(u16 list, ObjListIter* it)
{
    u16 node = list;
    while (true) {
        if (node == NODE_NIL)
            return NODE_NIL;
        if (Node(node)->obj != NULL)
            break;
        node = Node(node)->next;
    }
    if (it != NULL)
        Iter_Set(it, node);
    return Node(node)->obj->id;
}
RE_HOOK(0x0046E464, List_First);

// 0046e537
u16 __cdecl List_Next(ObjListIter* it)
{
    if (!Iter_Valid(it))
        return NODE_NIL;
    for (u16 node = it->next; node != NODE_NIL; node = Node(node)->next) {
        if (Node(node)->obj != NULL) {
            Iter_Set(it, node);
            return Node(node)->obj->id;
        }
    }
    return NODE_NIL;
}
RE_HOOK(0x0046E537, List_Next);

// 0046e69a: like List_First, but returns the frame and skips objects without one.
ObjFrame* __cdecl List_FirstFrame(u16 list, ObjListIter* it)
{
    u16 node = list;
    GameObj* obj;
    while (true) {
        if (node == NODE_NIL)
            return NULL;
        obj = Node(node)->obj;
        if (obj != NULL && obj->frame != NULL)
            break;
        node = Node(node)->next;
    }
    if (it != NULL)
        Iter_Set(it, node);
    return (ObjFrame*)obj->frame;
}
RE_HOOK(0x0046E69A, List_FirstFrame);

// 0046e76f
ObjFrame* __cdecl List_NextFrame(ObjListIter* it)
{
    if (!Iter_Valid(it))
        return NULL;
    for (u16 node = it->next; node != NODE_NIL; node = Node(node)->next) {
        GameObj* obj = Node(node)->obj;
        if (obj != NULL && obj->frame != NULL) {
            Iter_Set(it, node);
            return (ObjFrame*)obj->frame;
        }
    }
    return NULL;
}
RE_HOOK(0x0046E76F, List_NextFrame);

// 0046e8d2: weak reference to targetId: a new list holding only the target. When the target is
// deleted its node disappears, so Ref_GetId(ref) no longer returns targetId.
u16 __cdecl Obj_MakeRef(u16 ownerId, u16 targetId)
{
    (void)ownerId;
    s16 ref = -1;
    if (targetId != NODE_NIL && Node(targetId)->obj != NULL) {
        ref = (s16)List_Create(NULL);
        if (ref != -1)
            List_Insert((u16)ref, Node(targetId)->obj);
    }
    return (u16)ref;
}
RE_HOOK(0x0046E8D2, Obj_MakeRef);

// 0046e945: frees a whole list: empty nodes go back to the free list, object nodes are removed
// from their object.
void __cdecl List_Free(u16 list)
{
    u16 node = list;
    while (node != NODE_NIL) {
        u16 next = Node(node)->next;
        if (Node(node)->obj == NULL) {
            Node_Unlink(node);
            Node_PushFree(node);
        } else {
            Node_Remove(node, Node(node)->obj);
        }
        node = next;
    }
}
RE_HOOK(0x0046E945, List_Free);

// 0046eacf: id of the object in the first node after the head.
u16 __cdecl Ref_GetId(u16 list)
{
    if (list == NODE_NIL || Node(list)->next == NODE_NIL)
        return NODE_NIL;
    return Node(Node(list)->next)->obj->id;
}
RE_HOOK(0x0046EACF, Ref_GetId);

// 0046eb29
u16 __cdecl Node_Next(u16 node)
{
    if (node == NODE_NIL)
        return NODE_NIL;
    return Node(node)->next;
}
RE_HOOK(0x0046EB29, Node_Next);

// ---------------------------------------------------------------------------------------------
// Attachment objects: follow a parent object (smoke emitters on a burning craft, turrets, ...).

static const f32 kAttachFirstDt = 1.0f / 30.0f; // 0x3d088889: one update right after creation

static u16 Attach_Create(AttachParams* params, u16 parentId)
{
    GameObj* parent = Obj_Get(parentId);
    s16 id = (s16)Obj_Create((void*)&Attach_Handler, params, OBJF_SMALL_MEM, (s8)(parent->priority + 1));
    if (id != -1) {
        f32 dt = kAttachFirstDt;
        msg_SendToList((u16)id, MSG_UPDATE, &dt);
    }
    return (u16)id;
}

// 0046eb57
u16 __cdecl Attach_CreateOffset(u16 parentId, HalVec3* offset)
{
    AttachParams p;
    p.mode = ATTACH_OFFSET;
    p.offset = offset;
    p.parentId = parentId;
    p.flags = 0;
    p.frame = NULL;
    return Attach_Create(&p, parentId);
}
RE_HOOK(0x0046EB57, Attach_CreateOffset);

// 0046f10c
u16 __cdecl Attach_CreateRelative(u16 parentId, ObjFrame* frame)
{
    AttachParams p;
    p.mode = ATTACH_RELATIVE;
    p.frame = frame;
    p.parentId = parentId;
    p.flags = 0;
    return Attach_Create(&p, parentId);
}
RE_HOOK(0x0046F10C, Attach_CreateRelative);

// 0046f18b: follows the locator `name` of the parent's model. With an offset, the object also
// moves by offset (component-wise) along the locator's forward axis each update.
u16 __cdecl Attach_CreateAtLocator(u16 parentId, char* name, HalVec3* offset)
{
    GameObj* parent = Obj_Get(parentId);
    s32 index;
    u8 frame[0x30];
    Model_GetLocatorEx((ModelInst*)parent->inst, name, 0, &index, (ObjFrame*)frame, NULL, 0);
    AttachParams p;
    p.mode = ATTACH_HARDPOINT;
    p.parentId = parentId;
    p.inst = parent->inst;
    p.hardpoint = (s16)index;
    p.frame = (ObjFrame*)frame;
    if (offset != NULL)
        p.offset = offset;
    p.flags = offset != NULL;
    return Attach_Create(&p, parentId);
}
RE_HOOK(0x0046F18B, Attach_CreateAtLocator);

// 0046ebdd
s32 __cdecl Attach_Handler(GameObj* obj, s16 msg, void* data)
{
    AttachVars* v = (AttachVars*)obj->mem;
    if (msg == MSG_CREATE) {
        AttachParams* p = (AttachParams*)data;
        if (p->frame != NULL)
            hal_MemCopy(v, p->frame, 0x30);
        v->vel.x = v->vel.y = v->vel.z = 0.0f;   // quirk: zeroes the 4th vector after the copy
        obj->frame = v;
        obj->inst = NULL;
        List_Insert(g_ObjLists[0x1f], obj);
        v->flags = p->flags;
        v->mode = p->mode;
        v->inst = p->inst;
        v->hardpoint = p->hardpoint;
        v->parentId = p->parentId;
        if (v->mode == ATTACH_RELATIVE) {
            // Store the frame relative to the parent: rel = inverse(parent rotation) * (frame - parent pos).
            ObjFrame* parent = Obj_GetFrame(p->parentId);
            HalMatrix parentRot, inv;
            HalVec3 local[3], d;
            Frame_ToMatrix(&parentRot, parent, 1.0f);
            parentRot.t.x = parentRot.t.y = parentRot.t.z = 0.0f;
            hal_MtxInverse(&inv, &parentRot);
            d.x = v->frame.pos.x - parent->pos.x;
            d.y = v->frame.pos.y - parent->pos.y;
            d.z = v->frame.pos.z - parent->pos.z;
            hal_MtxTransformPoint(&inv, &d, &local[0]);
            hal_MtxTransformPoint(&inv, &v->frame.fwd, &local[1]);
            hal_MtxTransformPoint(&inv, &v->frame.up, &local[2]);
            Frame_ToMatrix(&v->rel, (ObjFrame*)local, 1.0f);
        } else if (v->mode == ATTACH_HARDPOINT) {
            if (v->flags & 1)
                v->offset = *p->offset;
        } else if (v->mode == ATTACH_OFFSET) {
            hal_MemCopy(v, Obj_GetFrame(p->parentId), 0x30);
            v->offset = *p->offset;
        }
        v->parentRef = Obj_MakeRef(obj->id, v->parentId);
    } else if (msg == MSG_DESTROY) {
        if (v->parentRef != NODE_NIL)
            List_Free(v->parentRef);
    } else if (msg == MSG_UPDATE) {
        if (v->parentRef == NODE_NIL || Ref_GetId(v->parentRef) != v->parentId) {
            Obj_Delete(obj->id);    // parent is gone
        } else if (v->mode == ATTACH_RELATIVE) {
            ObjBody* parent = (ObjBody*)Obj_GetFrame(v->parentId);
            HalMatrix parentMtx, world;
            Frame_ToMatrix(&parentMtx, &parent->frame, 1.0f);
            hal_MtxMul(&parentMtx, &v->rel, &world);
            Frame_FromMatrix(&v->frame, &world);
            v->vel = parent->vel;
        } else if (v->mode == ATTACH_HARDPOINT) {
            s32 index = v->hardpoint;
            Model_GetLocatorEx((ModelInst*)v->inst, NULL, 0, &index, &v->frame, NULL, 0);
            if (v->flags & 1) {
                v->frame.pos.x = v->frame.fwd.x * v->offset.x + v->frame.pos.x;
                v->frame.pos.y = v->frame.fwd.y * v->offset.y + v->frame.pos.y;
                v->frame.pos.z = v->frame.fwd.z * v->offset.z + v->frame.pos.z;
            }
            ObjBody* parent = (ObjBody*)Obj_GetFrame(v->parentId);
            v->vel = parent->vel;
        } else if (v->mode == ATTACH_OFFSET) {
            ObjBody* parent = (ObjBody*)Obj_GetFrame(v->parentId);
            HalMatrix parentMtx;
            Frame_ToMatrix(&parentMtx, &parent->frame, 1.0f);
            hal_MtxTransformPoint(&parentMtx, &v->offset, &v->frame.pos);
            v->frame.fwd = parent->frame.fwd;
            v->frame.up = parent->frame.up;
            v->vel = parent->vel;
        }
    }
    return 1;
}
RE_HOOK(0x0046EBDD, Attach_Handler);
