// simulation DLL-side mirror of types/30_simulation_object.h (Ghidra-only). Keep both in sync.
#pragma once
#include "platform/base.h"
#include "renderer/hal.h"

/* simulation: game object system (src/main/message.c) and model instances (src/main/object.c).
 * Owner: simulation. See decomp/docs/sim.md. Partial structs: unknown bytes are unk_XXX (hex offset).
 *
 * Terms used by the original asserts:
 *  - "obj"  : a game object (GameObj, 0x3c bytes, obj_pool of 192). Every entity in a mission
 *             (craft, AI ship, turret, projectile, explosion, camera, HUD element) is one GameObj
 *             with a handler function that receives messages (MSG_*).
 *  - "node" : an 8-byte entry in nodes_pool (2048). A list is a chain of nodes; its id is the
 *             id of the head node. A node either links an object into a list or is a list head.
 *             An object's own id (obj->id) is its "self" node.
 *  - "opkg" : model package (.HOB geometry + .HMT materials); ModelDef is one model in it,
 *             ModelInst one placed copy with its own node matrices ("inst"). */

/* ------------------------------------------------------------------ */
/* Messages (second argument of ObjHandlerFn and msg_SendToList). */
typedef enum ObjMsg {
    MSG_CREATE      = 1,    /* data = creation parameters (object specific) */
    MSG_DESTROY     = 2,    /* data = NULL; free what MSG_CREATE allocated */
    MSG_UPDATE      = 3,    /* data = f32 *dt (seconds) */
    MSG_DRAW        = 4,    /* data = DrawMsgArgs * (types/12_platform_game.h) */
    MSG_HIT         = 5,    /* data = ObjHitMsg * (damage from a projectile/collision) */
    MSG_CREATE_ALT  = 8,    /* creation through Obj_CreateAlt (004c1145, WorldObjects) */
    MSG_RESET       = 0xc,  /* respawn / restart at checkpoint */
    MSG_DRAW_CHILD  = 0xe,  /* draw request forwarded to attached objects (data = DrawMsgArgs *) */
    MSG_QUERY_0F    = 0xf   /* player: writes -1 to *data and raises loop event 4 [I] */
} ObjMsg;

/* Object handler: returns 0 to stop a list broadcast (msg_SendToList), else 1.
 * typedef s32 (*ObjHandlerFn)(GameObj *obj, s16 msg, void *data);  (stored as void *) */

/* Object flags (GameObj.flags). Bits 0..3 are used by message.c; the rest are per object type. */
typedef enum ObjFlag {
    OBJF_SMALL_MEM  = 0x0001,   /* obj->mem is a 0x80-byte block (else 0x100) */
    OBJF_EXT_MEM    = 0x0002,   /* cleared by Obj_FreeMem */
    OBJF_NO_MEM     = 0x0004,   /* no per-object memory block */
    OBJF_DELETED    = 0x0008,   /* delete requested while locked; deleted when lock reaches 0 */
    OBJF_DRAW_A     = 0x0040,   /* player sets 0xc0 [I] */
    OBJF_DRAW_B     = 0x0080
} ObjFlag;

/* Game object, 0x3c bytes, allocated from obj_pool (g_objPool, 192 entries). */
typedef struct GameObj {
    void   *handler;    /* +0x00 ObjHandlerFn */
    void   *mem;        /* +0x04 per-object variables (0x100 or 0x80 bytes from an ObjMemPage) */
    void   *frame;      /* +0x08 ObjFrame * position/orientation (usually inside mem or the player record) */
    void   *inst;       /* +0x0c ModelInst * */
    u32     unk_10;     /* +0x10 cleared at creation */
    u16     flags;      /* +0x14 ObjFlag */
    u16     id;         /* +0x16 self node id (index into nodes_pool) */
    s8      memSlot;    /* +0x18 slot index of mem inside its ObjMemPage */
    s8      priority;   /* +0x19 list order: higher first (List_Insert) */
    u8      lock;       /* +0x1a >0 while a message is being delivered */
    u8      numGroups;  /* +0x1b number of nodes in groups[] */
    u16     groups[16]; /* +0x1c every node that refers to this object (self node first) */
} GameObj;

/* nodes_pool entry, 8 bytes, 2048 entries (g_nodesPool). Node 0 and 1 are reserved. */
typedef struct ObjNode {
    GameObj *obj;       /* +0 NULL for a list head */
    u16      next;      /* +4 0xffff = end */
    u16      prev;      /* +6 */
} ObjNode;

/* List iterator used by List_First/List_Next (6 bytes): survives deletion of the current node. */
typedef struct ObjListIter {
    u16 cur;
    u16 next;
    u16 nextNext;
} ObjListIter;

/* Page of object memory blocks, 0x204c bytes (gsys_malloc). Two page lists: 0x100-byte blocks
 * (g_objMemPagesLarge, 32 per page) and 0x80-byte blocks (g_objMemPagesSmall, 64 per page).
 * Pages are kept sorted by free count, fullest first. */
typedef struct ObjMemPage {
    s8   freeCount;     /* +0x00 index of the last free slot in freeSlots (-1 = full) */
    s8   freeSlots[0x40]; /* +0x01 stack of free slot indices */
    u8   pad_41[3];
    struct ObjMemPage *prev; /* +0x44 */
    struct ObjMemPage *next; /* +0x48 */
    u8   data[0x2000];  /* +0x4c */
} ObjMemPage;

/* Position and orientation of an object (GameObj.frame). Matrix form (Frame_ToMatrix):
 * column 0 = up x fwd (right), column 1 = up, column 2 = fwd, translation = pos. */
typedef struct ObjFrame {
    HalVec3 pos;        /* +0x00 */
    HalVec3 fwd;        /* +0x0c unit forward (+z of the model) */
    HalVec3 up;         /* +0x18 unit up (+y of the model) */
} ObjFrame;

/* ObjFrame followed by a velocity, the layout most moving objects use at the start of mem. */
typedef struct ObjBody {
    ObjFrame frame;     /* +0x00 */
    HalVec3  vel;       /* +0x24 world units per second */
} ObjBody;

/* MSG_HIT data. */
typedef struct ObjHitMsg {
    s16  sourceId;      /* +0 object id of the projectile (deleted by the receiver when != -1) [I] */
    u16  unk_02;
    u16  type;          /* +4 hit kind: 10, 11, 13 explosive, 12 fire (Craft_OnHit effects) [I] */
    u16  damage;        /* +6 */
    f32 *pos;           /* +8 impact position (may be NULL) */
} ObjHitMsg;

/* ------------------------------------------------------------------ */
/* Attachment object (message.c 0046ebdd): follows a parent object. */
typedef enum AttachMode {
    ATTACH_RELATIVE = 0,    /* fixed transform relative to the parent frame */
    ATTACH_HARDPOINT = 1,   /* follows a named hardpoint of the parent's model instance */
    ATTACH_OFFSET   = 2     /* parent position + offset rotated by the parent frame */
} AttachMode;

typedef struct AttachParams {
    u16      mode;      /* +0x00 AttachMode */
    u16      parentId;  /* +0x02 */
    ObjFrame *frame;    /* +0x04 initial frame (copied when non-NULL) */
    HalVec3  *offset;   /* +0x08 */
    void     *inst;     /* +0x0c ModelInst * of the parent (hardpoint mode) */
    s16      hardpoint; /* +0x10 hardpoint index */
    u16      pad_12;
    u16      flags;     /* +0x14 bit0: add offset along the hardpoint forward axis */
    u16      pad_16;
} AttachParams;

typedef struct AttachVars {
    ObjFrame  frame;    /* +0x00 */
    HalVec3   vel;      /* +0x24 copied from the parent each update */
    HalMatrix rel;      /* +0x30 frame relative to the parent (mode 0) */
    HalVec3   offset;   /* +0x60 */
    u16       parentId; /* +0x6c */
    u16       parentRef;/* +0x6e weak reference list (Obj_MakeRef) to the parent */
    void     *inst;     /* +0x70 */
    s16       hardpoint;/* +0x74 */
    u16       mode;     /* +0x76 */
    u16       flags;    /* +0x78 */
} AttachVars;

/* ------------------------------------------------------------------ */
/* Model packages (object.c). Directory: 96 entries, 25 hash buckets (sum of name chars % 25). */
typedef struct ModelDirEntry {
    u16   next;         /* +0 next entry in the bucket / free list (0xffff = end) */
    u16   pad;
    void *def;          /* +4 ModelDef * */
    void *block;        /* +8 package memory to free (only set on the first model of a package) */
} ModelDirEntry;

/* Hardpoint ("tnode" / locator) table entry: name[6], node index, count, then count x 0x24 frames. */
typedef struct ModelLocator {
    HalVec3 pos;
    HalVec3 fwd;
    HalVec3 up;
} ModelLocator;

/* Level actor record, as Actor_Find (0x004cba48) returns it: the header common to all actor
   types. The type-specific data follows (docs/missions.md; most types keep their spawn gate at
   +0x60..+0x68). */
typedef struct LevelActor {
    u16     type;       /* +0x00 actor type (docs/missions.md) */
    u8      noHealth;   /* +0x02 Script_GetActorHealth: nonzero = an unspawned actor has no health value */
    u8      unk_03;
    u16     unk_04;
    u16     objId;      /* +0x06 spawned object (or list) id; 0xffff = not spawned */
    u32     unk_08;
    u32     unk_0c;
    HalVec3 pos;        /* +0x10 */
    HalVec3 euler;      /* +0x1c rotation about x, y, z (degrees) */
} LevelActor;

/* Cutscene camera actor (type 0x26): Camera_StartCutscene, Camera_Respawn. */
typedef struct CutsceneCamActor {
    LevelActor hdr;     /* pos = eye; euler = view rotation */
    u8      pad_28[0x38];
    f32     duration;   /* +0x60 seconds (the camera's respawnTimer) */
    s32     lookAtOfs;  /* +0x64 offset from the record of the name of the actor to look at ("-": none) */
    s32     nextOfs;    /* +0x68 offset from the record of the name of where the camera goes next
                           ("-" or "": the craft respawns) */
} CutsceneCamActor;
_Static_assert(sizeof(LevelActor) == 0x28, "LevelActor size");
_Static_assert(__builtin_offsetof(CutsceneCamActor, nextOfs) == 0x68, "CutsceneCamActor");

/* Named node of a model (ModelDef.nodeNames); the list ends at name[0] == 0. */
typedef struct ModelNodeName {
    char name[9];
    u8   node;      /* +9 node index */
} ModelNodeName;

/* Collision shape of a model (ModelDef.shapes, 0x1c bytes); the list ends at node == 0xff.
   Model_RayTestShapes tests the ray against these instead of the bounding sphere. */
enum { MODELSHAPE_BOX = 0, MODELSHAPE_CYLINDER = 1 };
typedef struct ModelShape {
    u8 type;        /* +0x00 MODELSHAPE_*; any other type ends the test as a miss */
    u8 node;        /* +0x01 node the shape moves with (0 = root); 0xff ends the list */
    u8 pad_02[2];
    union {
        struct {
            HalVec3 min;        /* +0x04 node-space corners */
            HalVec3 max;        /* +0x10 */
        } box;                  /* box along the node's axes */
        struct {
            HalVec3 base;       /* +0x04 node-space centre of the bottom */
            f32     height;     /* +0x10 along the node's y, scaled by the y column length */
            f32     radius2;    /* +0x14 radius squared, scaled by the x column's squared length */
            f32     unk_18;
        } cyl;                  /* cylinder along the world y axis */
    };
} ModelShape;

/* One model in a package (0x74 bytes in the .HOB file). */
typedef struct ModelDef {
    char   name[16];    /* +0x00 */
    void  *root;        /* +0x10 HalNode * tree */
    u16   *skeleton;    /* +0x14 [0] = node count, [1] = object count, then node table (8 bytes each) */
    void  *lod[4];      /* +0x18 per-LOD object lists ([0] = full detail) */
    ModelNodeName *nodeNames;   /* +0x28 */
    void  *names2C;     /* +0x2c 12-byte entries {ptr, char name[8]} */
    char  *locators;    /* +0x30 locator groups {char name[6], u8 node, u8 count, ModelLocator[count]} */
    f32    radius;      /* +0x34 */
    u16    flags;       /* +0x38 bit0 use simple block pool, bit1 keep cached, bit4 blink state */
    u16    refCount;    /* +0x3a */
    u32    blinkFrame;  /* +0x3c */
    u8     unk_40[4];
    f32    sphereScale; /* +0x44 */
    u8     unk_48[0x10];
    ModelShape *shapes; /* +0x58 collision shapes (NULL = bounding sphere only) */
    u8     unk_5c[0x18];
} ModelDef;

/* Model instance header (followed by node records of 0x4c bytes and HalObject copies of 0x44). */
typedef struct ModelInst {
    void  *def;         /* +0x00 ModelDef * */
    f32   *lodDist;     /* +0x04 4 LOD switch distances (NULL = default table 005f9570) */
    u16    flags;       /* +0x08 1 single object, 4 from simple pool, 0x20 keep sphere slot,
                           0x80/0x100 even/odd frame visibility test, 0x200 visible, 0x1000 copy */
    u8     lod;         /* +0x0a current LOD */
    u8     sphereSlot;  /* +0x0b slot in g_SphereCache (0 = none) */
    void  *drawNext;    /* +0x0c draw list link */
    void  *drawPrev;    /* +0x10 */
} ModelInst;

/* Node record inside a ModelInst (0x4c bytes, from +0x0c). */
typedef struct ModelNode {
    void     *drawNext;     /* +0x00 */
    void     *drawPrev;     /* +0x04 */
    struct ModelNode *parent;   /* +0x08 */
    struct ModelNode *child;    /* +0x0c */
    void     *objects;      /* +0x10 HalObject list for the current LOD */
    u32       unk_14;
    u32       unk_18;
    HalMatrix local;        /* +0x1c */
} ModelNode;

/* ------------------------------------------------------------------ */
/* GameEvents.c: deferred calls, 48 x 16 bytes at 0x0064af20 (g_DeferredCalls). */
typedef struct DeferredCall {
    void *fn;           /* +0x00 void (*)(void) */
    union {
        struct {
            u8 flag;        /* +0x04 game flag index (0 = none); fire when g_GameFlags[flag] == flagState */
            u8 flagState;   /* +0x05 0/1 */
            u8 counter;     /* +0x06 game counter index (0 = none) */
            u8 counterLT;   /* +0x07 1: fire when counter < value, 0: when counter >= value */
        } cond;
        f32 delay;          /* +0x04 seconds (kind 1) */
    } u;
    s32  counterValue;  /* +0x08 */
    u8   kind;          /* +0x0c 0 condition, 1 timer */
    u8   cancelled;     /* +0x0d fire without calling fn */
    u8   active;        /* +0x0e */
    u8   pad_0f;
} DeferredCall;

typedef s32 (__cdecl *ObjHandlerFn)(GameObj* obj, s16 msg, void* data);
