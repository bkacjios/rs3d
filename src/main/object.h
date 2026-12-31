// DLL-side mirror of types/30_object.h (Ghidra-only). Keep both in sync.
#pragma once
#include "gsys/base.h"
#include "hal/hal.h"
#include "weapons/shot_types.h"

#define NODE_NIL 0xffff            /* no object, list, group or node (u16 ids) */
#define ODIR_END 0xffff            /* end of a chain of model directory entries */
#define MAX_GROUPS_MEMBER 16       /* lists that an object can be in */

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

/* ActorNote.kind (MSG_NOTE, Objects/objects.h): from the script, a path event, or another object */
typedef enum ActorNoteKind {
    NOTE_USER       = 0,        /* path event with free values */
    NOTE_PATH_WAIT  = 1,        /* new wait of a path (AiMove_SetPathParams) */
    NOTE_CLIP_SPEED = 2,        /* the path's speed changed (MOVEF_NOTE_SPEED) */
    NOTE_WALK       = 3,        /* a wait is over (MOVEF_NOTE_WAITED) */
    NOTE_WEAPON     = 4,
    NOTE_SPEED      = 5,        /* AiMove_SetSpeed */
    NOTE_RELAY_HIT  = 6,        /* damage without a shot; crashed */
    NOTE_FOLLOW     = 7,        /* fly in a formation */
    NOTE_SIDE       = 8,        /* change the side */
    NOTE_STOMP      = 9,        /* an AT-AT steps on it */
    NOTE_WRECK      = 10,
    NOTE_PLAYER_HIT = 0xb,      /* to the wingmen: the player's craft was hit */
    NOTE_HALT       = 0xc,      /* to a walker: the tow cable holds a leg */
    NOTE_GO_ON      = 0xd,      /* the cable is off */
    NOTE_KILL       = 0xe,      /* the cable is wound up; also script */
    NOTE_CHILD_GONE = 0xf,
    NOTE_FADE       = 0x10
} ActorNoteKind;

/* Object handler: returns 0 to stop a list broadcast (msg_SendToList), else 1.
 * typedef s32 (*ObjHandlerFn)(GameObj *obj, s16 msg, void *data);  (stored as void *) */

/* Object flags (GameObj.flags). Bits 0..3 are used by message.c. */
typedef enum ObjFlag {
    OBJF_SMALL_MEM  = 0x0001,   /* obj->data is a 0x80-byte block (else 0x100) */
    OBJF_EXT_MEM    = 0x0002,   /* obj->data is a 0x100-byte block; only cleared (Obj_FreeMem), never tested */
    OBJF_NO_MEM     = 0x0004,   /* no per-object memory block */
    OBJF_DELETED    = 0x0008,   /* delete requested while locked; deleted when lock reaches 0 */
    OBJF_AI_IGNORE  = 0x0010,   /* the AI's target selection skips it: destroyed objects, tech items (Obj_SetFlag10) */
    OBJF_CLONE      = 0x0020,   /* made with Obj_CreateAlt: a further copy of another actor */
    OBJF_MODE_MASK  = 0x00c0,   /* 3 - AiRec.mode, for objects without an AiRec (Obj_GetAiMode) */
    OBJF_NO_TARGET  = 0x0100,   /* the player's aim and lock-on skip it (the actors' noTarget) */
    OBJF_PROBE_1    = 0x0200,   /* laser bolts: frame of three in which the bolt tests for hits; neither: frame 0 */
    OBJF_PROBE_2    = 0x0400
} ObjFlag;

/* Game object, 0x3c bytes, allocated from obj_pool (192 entries). */
typedef struct GameObj {
    void   *handler;    /* +0x00 ObjHandlerFn */
    void   *data;       /* +0x04 per-object variables (0x100 or 0x80 bytes from an ObjMemPage) */
    void   *frame;      /* +0x08 ObjFrame * position/orientation (usually inside mem or the player record) */
    void   *inst;       /* +0x0c ModelInst * */
    struct AiRec *ai;   /* +0x10 NULL without one (AiSys_Create) */
    u16     flags;      /* +0x14 ObjFlag */
    u16     id;         /* +0x16 self node id (index into nodes_pool) */
    s8      memSlot;    /* +0x18 slot index of mem inside its ObjMemPage */
    s8      priority;   /* +0x19 list order: higher first (List_Insert) */
    u8      lock;       /* +0x1a >0 while a message is being delivered */
    u8      num_groups_member; /* +0x1b number of nodes in groups[] */
    u16     groups[MAX_GROUPS_MEMBER]; /* +0x1c every node that refers to this object (self node first) */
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
enum { OBJMEM_LARGE = 0x100 * sizeof(void*) / 4, OBJMEM_SMALL = 0x80 * sizeof(void*) / 4 };   /* the blocks grow with the pointers in them */
typedef struct ObjMemPage {
    s8   freeCount;     /* +0x00 index of the last free slot in freeSlots (-1 = full) */
    s8   freeSlots[0x40]; /* +0x01 stack of free slot indices */
    u8   pad_41[3];
    struct ObjMemPage *prev; /* +0x44 */
    struct ObjMemPage *next; /* +0x48 */
    u8   data[32 * OBJMEM_LARGE];  /* +0x4c */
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
    u16  type;          /* +4 SHOT_*: what hit */
    u16  damage;        /* +6 */
    f32 *pos;           /* +8 impact position (may be NULL) */
} ObjHitMsg;

/* ------------------------------------------------------------------ */
/* texFlags of Model_LoadPackage. The callers also pass 1, which nothing reads. */
enum { LOADTEX_HALF = 2, LOADTEX_QUARTER = 4 };    /* textures of half the size; with both, of a quarter */

/* Attachment object (message.c 0046ebdd): follows a parent object. */
typedef enum AttachMode {
    ATTACH_RELATIVE = 0,    /* fixed transform relative to the parent frame */
    ATTACH_HARDPOINT = 1,   /* follows a named hardpoint of the parent's model instance */
    ATTACH_OFFSET   = 2     /* parent position + offset rotated by the parent frame */
} AttachMode;
enum { ATTACHF_OFFSET = 1 };    /* AttachParams.flags, ATTACH_HARDPOINT: has an offset */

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
    u16     BaseType;   /* +0x00 ACTORTYPE_* (world/level_actors.h) */
    u8      noHealth;   /* +0x02 Script_GetActorHealth: nonzero = an unspawned actor has no health value */
    u8      unk_03;
    u16     index;      /* +0x04 place in its table (world/level_actors.h) */
    u16     objId;      /* +0x06 spawned object (or list) id; 0xffff = not spawned */
    u32     unk_08;
    u32     unk_0c;
    HalVec3 pos;        /* +0x10 */
    HalVec3 euler;      /* +0x1c rotation about x, y, z (degrees) */
} LevelActor;

/* An actor that only shows a model, or that moves along a path. */
typedef struct StaticActor {
    LevelActor hdr;
    f32     scale;      /* +0x28 */
    u8      unk_2c[0x14];
    f32     pathTime;   /* +0x40 seconds for the whole path */
    f32     pathLean;   /* +0x44 how much a craft leans into the path's bends (Camera_SplineLookAtEx) */
} StaticActor;

/* Cutscene camera actor (type 0x26): Camera_StartCutscene, Camera_Respawn. */
typedef struct CutsceneCamActor {
    LevelActor hdr;     /* pos = eye; euler = view rotation */
    u8      pad_28[0x38];
    f32     duration;   /* +0x60 seconds (the camera's respawnTimer) */
    s32     lookAtOfs;  /* +0x64 offset from the record of the name of the actor to look at ("-": none) */
    s32     nextOfs;    /* +0x68 offset from the record of the name of where the camera goes next
                           ("-" or "": the craft respawns) */
} CutsceneCamActor;
RE_CHECK_LAYOUT(sizeof(LevelActor) == 0x28, "LevelActor size");
RE_CHECK_LAYOUT(__builtin_offsetof(CutsceneCamActor, nextOfs) == 0x68, "CutsceneCamActor");

// What Model_FindNode returns besides the node: the node in the package, with its rest position
enum { NODE_PIVOT = 1, NODE_SCALE = 2, NODE_ROT = 4, NODE_OFFSET = 8 };
typedef struct ModelNodeInfo {
    HalNode node;           // +0x00
    u32     flags;          // +0x4c NODE_*: which of these count
    HalVec3 pivot;          // +0x50
    HalVec3 scale;          // +0x5c
    HalQuat rot;            // +0x68
    HalVec3 offset;         // +0x78
} ModelNodeInfo;
RE_CHECK_LAYOUT(sizeof(ModelNodeInfo) == 0x84 || sizeof(void*) != 4, "ModelNodeInfo");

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

/* The nodes of a model (ModelDef.skeleton). links: the node's number in the four links of a ModelNode, 6 bits each and 1-based (0 =
   none): next << 24 | prev << 18 | parent << 12 | child << 6. */
typedef struct ModelSkeleton {
    u16 numNodes;
    u16 numObjects;             /* +0x02 of LOD 0 */
    struct {
        u32      links;
        HalNode *node;
    } entry[];                  /* +0x04 */
} ModelSkeleton;

/* The objects of a level of detail (ModelDef.lod): per node those it has, then a NULL. */
typedef struct ModelLodList {
    u16        numNodes;
    u16        numObjects;
    HalObject *obj[];           /* +0x04 */
} ModelLodList;

/* An object that the code finds by name (ModelDef.names2C); the list ends at obj == NULL. */
typedef struct ModelNamedObj {
    HalObject *fn;
    char       name[8];         /* +0x04 */
} ModelNamedObj;
RE_LAYOUT32(ModelNamedObj, 0xc);

/* One model in a package. In the .HOB file it has this layout with 32-bit offsets for the pointers (main/object.c). */
typedef struct ModelDef {
    char   name[16];    /* +0x00 */
    HalNode *root;      /* +0x10 tree */
    ModelSkeleton *skeleton;    /* +0x14 */
    ModelLodList *lod[4];       /* +0x18 the objects of each level of detail ([0] = full detail) */
    ModelNodeName *nodeNames;   /* +0x28 */
    ModelNamedObj *names2C;     /* +0x2c */
    char  *locators;    /* +0x30 locator groups {char name[6], u8 node, u8 count, ModelLocator[count]} */
    f32    radius;      /* +0x34 */
    u16    flags;       /* +0x38 bit0 use simple block pool, bit1 keep cached, bit4 blink state */
    u16    refCount;    /* +0x3a */
    u32    blinkFrame;  /* +0x3c */
    u8     unk_40[4];
    f32    sphereScale; /* +0x44 */
    f32    radiusSq;    /* +0x48 [?] the cutscenes take its root for the size of a wreck's smoke */
    HalVec3 center;     /* +0x4c of the bounding sphere (radiusSq); cleared for the shield */
    ModelShape *shapes; /* +0x58 collision shapes (NULL = bounding sphere only) */
    HalVec3 boxMin;     /* +0x5c bounding box */
    HalVec3 boxMax;     /* +0x68 */
} ModelDef;

/* ModelDef.flags */
enum {
    MDEFF_SINGLE     = 0x01,    /* one node with one object: instances may come from the simple pool */
    MDEFF_KEEP       = 0x02,    /* compiled at loading: Model_Uncache(NULL) leaves it cached */
    MDEFF_BLINK_ON   = 0x10     /* state of the blinking (INSTF_BLINK) */
};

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

/* Model instance header (followed by node records of 0x4c bytes and HalObject copies of 0x44). */
typedef struct ModelInst {
    ModelDef *def;      /* +0x00 */
    f32   *lodDist;     /* +0x04 4 LOD switch distances (NULL = default table 005f9570) */
    u16    flags;       /* +0x08 1 single object, 4 from simple pool, 0x20 keep sphere slot,
                           0x80/0x100 even/odd frame visibility test, 0x200 visible, 0x1000 copy */
    u8     lod;         /* +0x0a current LOD */
    u8     sphereSlot;  /* +0x0b slot in g_SphereCache (0 = none) */
    union {
        struct {
            void *drawNext; /* +0x0c draw list link (the first node's) */
            void *drawPrev; /* +0x10 */
        };
        ModelNode nodes[1];     /* +0x0c node 0 = root; the model's others follow */
    };
} ModelInst;

/* ModelInst.flags */
enum {
    INSTF_SINGLE      = 0x0001,    /* a SingleInst (Model_CreateSingleInst, Model_CloneSingleInst) */
    INSTF_POOLED      = 0x0004,    /* from the simple pool */
    INSTF_BLINK       = 0x0008,    /* the model blinks */
    INSTF_KEEP_SPHERE = 0x0020,    /* keeps its sphere slot */
    INSTF_BIG_SPHERE  = 0x0040,    /* the bounding sphere has twice the model's radius */
    INSTF_TEST_EVEN   = 0x0080,    /* visibility tested on even frames */
    INSTF_TEST_ODD    = 0x0100,    /* visibility tested on odd frames */
    INSTF_VISIBLE     = 0x0200,    /* result of the last test */
    INSTF_SCALE_Y     = 0x0400,    /* the actor's largest scale is that of y */
    INSTF_SCALE_Z     = 0x0800,    /* ... of z; neither: x */
    INSTF_CLONE       = 0x1000     /* owns a copy of the model's object; not counted in ModelDef.refCount */
};

/* Single-object instance (Model_CreateSingleInst): one node and one object, which shares the model's first object (source) */
typedef struct SingleInst {
    ModelInst inst;
    HalObject obj;
} SingleInst;
RE_LAYOUT32(SingleInst, 0x9c);

/* The matrix that places the model in the world: its root node's */
static inline HalMatrix* ModelInst_Matrix(ModelInst* inst) { return &inst->nodes[0].local; }

#ifdef RE_EDITOR
// Not original: a package from memory for the editor's Hangar screen (editor/hangar_gpu.c), apart from the models of the level: its names
// may be the same ones, and the directory has no room for more.
typedef struct EdPackage {
    const void *hmt, *hob;      // the files; not needed after loading
    u32       hmtSize, hobSize;
    int       metal;            // it takes reflections (modern_NotePackage)
    void     *block;            // made of them
    ModelDef *models;
    u32       numModels;
    u16      *materials;
    u32       numMaterials;
} EdPackage;
int  ed_LoadPackage(EdPackage* p, const char* name);    // 0: it cannot be had
void ed_DropLists(EdPackage* p);                        // the display lists of its objects, before its instances are freed
void ed_FreePackage(EdPackage* p);                      // after them
ModelInst* ed_ModelCreateFrom(ModelDef* def);
#endif

/* ------------------------------------------------------------------ */
/* GameEvents.c: deferred calls, 48 x 16 bytes at 0x0064af20 (g_DeferredCalls). */
typedef struct DeferredCall {
    void *fn;           /* +0x00 void (*)(void) */
    union {
        struct {
            u8 flag;        /* +0x04 game flag index (0 = none); fire when g_ScriptFlags[flag] == flagState */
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
