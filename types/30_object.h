/* game object system (src/main/message.c) and model instances (src/main/object.c).
 * See decomp/docs/sim.md. Partial structs: unknown bytes are unk_XXX (hex offset).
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
    MSG_DRAW        = 4,    /* data = DrawMsgArgs * (types/12_game.h) */
    MSG_HIT         = 5,    /* data = ObjHitMsg * (damage from a projectile/collision) */
    MSG_CONTACT     = 6,    /* data = u16 * id of an object that touches or passes this one; the player's crash test
                             * appends a byte that the receiver sets when it needs no MSG_HIT */
    MSG_FORWARD_HIT = 7,    /* a hit for the objects of a script's list: Ai_ForwardHit; nothing found that sends it */
    MSG_CREATE_ALT  = 8,    /* creation through Obj_CreateAlt (004c1145, WorldObjects) */
    MSG_NOTE        = 9,    /* data = ActorNote *: orders of the scripts and between the parts of an actor */
    MSG_MODIFY_SHOT = 10,   /* data = LaserModifyMsg * or MissileModifyMsg *: change one parameter of a shot */
    MSG_QUERY       = 0xb,  /* data = ActorQuery *: the receiver writes its actor type or SHOTCLASS_* */
    MSG_RESET       = 0xc,  /* respawn / restart at checkpoint */
    MSG_DRAW_CHILD  = 0xe,  /* draw request forwarded to attached objects (data = DrawMsgArgs *) */
    MSG_PIECE_LANDED = 0xf  /* data = SfxLanded *: a detached part of the receiver has come down (SfxDetach_Handler) */
} ObjMsg;

/* Object handler: returns 0 to stop a list broadcast (msg_SendToList), else 1.
 * typedef s32 (*ObjHandlerFn)(GameObj *obj, s16 msg, void *data);  (stored as void *) */

/* Object flags (GameObj.flags). Bits 0..3 are used by message.c; the rest are per object type. */
typedef enum ObjFlag {
    OBJF_SMALL_MEM  = 0x0001,   /* obj->data is a 0x80-byte block (else 0x100) */
    OBJF_EXT_MEM    = 0x0002,   /* cleared by Obj_FreeMem */
    OBJF_NO_MEM     = 0x0004,   /* no per-object memory block */
    OBJF_DELETED    = 0x0008,   /* delete requested while locked; deleted when lock reaches 0 */
    OBJF_DRAW_A     = 0x0040,   /* player sets 0xc0 [I] */
    OBJF_DRAW_B     = 0x0080
} ObjFlag;

/* Game object, 0x3c bytes, allocated from obj_pool (192 entries). */
typedef struct GameObj {
    void   *handler;    /* +0x00 ObjHandlerFn */
    void   *data;       /* +0x04 per-object variables (0x100 or 0x80 bytes from an ObjMemPage) */
    void   *frame;      /* +0x08 ObjFrame * position/orientation (usually inside mem or the player record) */
    void   *inst;       /* +0x0c ModelInst * */
    u32     unk_10;     /* +0x10 cleared at creation */
    u16     flags;      /* +0x14 ObjFlag */
    u16     id;         /* +0x16 self node id (index into nodes_pool) */
    s8      memSlot;    /* +0x18 slot index of mem inside its ObjMemPage */
    s8      priority;   /* +0x19 list order: higher first (List_Insert) */
    u8      lock;       /* +0x1a >0 while a message is being delivered */
    u8      num_groups_member; /* +0x1b number of nodes in groups[] */
    u16     groups[16]; /* +0x1c every node that refers to this object (self node first) */
} GameObj;

/* nodes_pool entry, 8 bytes, 2048 entries. Node 0 and 1 are reserved. */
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
    u16  shooterId;     /* +2 object that fired it (0xffff none): the player's own hits are told by it */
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

/* One model in a package (0x74 bytes in the .HOB file). */
typedef struct ModelDef {
    char   name[16];    /* +0x00 */
    HalNode *root;      /* +0x10 tree */
    u16   *skeleton;    /* +0x14 [0] = node count, [1] = object count, then node table (8 bytes each) */
    void  *lod[4];      /* +0x18 per-LOD object lists ([0] = full detail) */
    void  *nodeNames;   /* +0x28 10-byte entries {char name[9], u8 node} */
    void  *names2C;     /* +0x2c 12-byte entries {ptr, char name[8]} */
    char  *locators;    /* +0x30 locator groups {char name[6], u8 node, u8 count, ModelLocator[count]} */
    f32    radius;      /* +0x34 */
    u16    flags;       /* +0x38 bit0 use simple block pool, bit1 keep cached, bit4 blink state */
    u16    refCount;    /* +0x3a */
    u32    blinkFrame;  /* +0x3c */
    u8     unk_40[4];
    f32    sphereScale; /* +0x44 */
    f32    radiusSq;    /* +0x48 [?] the cutscenes take its root for the size of a wreck's smoke */
    u8     unk_4c[0xc];
    void  *shapes;      /* +0x58 collision shapes (NULL = bounding sphere only) */
    HalVec3 boxMin;     /* +0x5c bounding box */
    HalVec3 boxMax;     /* +0x68 */
} ModelDef;

/* Model instance header (followed by node records of 0x4c bytes and HalObject copies of 0x44). */
typedef struct ModelInst {
    ModelDef *def;      /* +0x00 */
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
    HalObject *objects;     /* +0x10 list for the current LOD */
    u32       unk_14;
    u32       glowFlags;    /* +0x18 as in HalNode */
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
