/* missions object types. Every vehicle-like object keeps its variables in GameObj.mem, starting with this header. */
typedef struct ObjVarsHeader {
    ObjBody body;          /* +0x00 frame (pos, fwd, up) and velocity, 0x30 bytes of frame used by sound/emitters */
    ModelInst *inst;       /* +0x30 model instance */
    void *actor;           /* +0x34 level actor record (LevelActorHeader at +0) */
    void *ai;              /* +0x38 AiSys created by AiSys_Create */
} ObjVarsHeader;
