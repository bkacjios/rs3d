// Music boxes (original src/Objects/SoundBoxes.c, actor type 0x10): 0x004AA290..0x004AAA7E.
// Decompiled from ROGUE SQUADRON.EXE v1.0, verified against the disassembly.
//
// A sound box is an invisible XZ rectangle placed in the level. While the first object of list 1 (the player's
// craft) is inside the rectangle the box asks the song manager to play its "enter" song, and when it leaves it
// plays the "leave" song. An optional inner rectangle (a second box actor linked from the first, or the outer
// one shrunk by `innerScale`) is the area where the enter song actually starts; the outer one is where the
// player has to leave to trigger the leave song (hysteresis). A cooldown and a leave countdown can retire
// the box (the handler then deletes the object).
#include "missions/objects.h"

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";

// Level actor record of type 0x10 (names from the asserts: position / scaling are the box origin and extent).
typedef struct SoundBoxActor SoundBoxActor;
struct SoundBoxActor {
    u16 type;            // +0x00 = 0x10
    u16 field_02;
    u16 boxId;           // +0x04 copied into the song parameters (+0x2c)
    u16 objId;           // +0x06 written by Actor_Spawn
    u8  pad_08[8];
    f32 pos[3];          // +0x10 x, y, z of the lower corner
    u8  pad_1c[0xc];
    f32 scale[3];        // +0x28 extent along x, y, z
    u8  pad_34[8];
    s32 enterSong;       // +0x3c song table index + 2 (0 stop, 1 keep) played on entering
    s32 choiceSong;      // +0x40
    s32 fallbackSong;    // +0x44
    s32 leaveSong;       // +0x48 played on leaving
    f32 innerScale;      // +0x4c fraction of the box that forms the inner rectangle (when no inner link)
    f32 enterFadeIn;     // +0x50 seconds
    f32 enterFadeOut;    // +0x54
    f32 leaveFadeIn;     // +0x58
    f32 leaveFadeOut;    // +0x5c
    f32 enterDelay;      // +0x60
    s32 loops;           // +0x64
    s32 maxLoops;        // +0x68
    s32 leaveCountdown;  // +0x6c leaves left before the box is deleted (0 = unlimited)
    f32 cooldown;        // +0x70 seconds before the box can trigger again (0 = none)
    u8  interruptLoops;  // +0x74
    u8  pad_75[3];
    f32 choiceDelay;     // +0x78
    u8  pad_7c[8];
    s32 flag;            // +0x84 spawn/trigger gate: game flag index (0 = none)
    s32 flagState;       // +0x88
    s32 counter;         // +0x8c gate counter index (0 = none)
    s32 counterMin;      // +0x90
    s32 condFlag;        // +0x94 song condition passed on to the song manager
    s32 condFlagValue;   // +0x98
    s32 condCounter;     // +0x9c
    s32 condCounterValue;// +0xa0
    s32 numLinks;        // +0xa4 number of inner box links (0 or 1)
    s32 linkOffset;      // +0xa8 offset of the link record from +0xa4
};
_Static_assert(__builtin_offsetof(SoundBoxActor, scale) == 0x28, "SoundBoxActor");
_Static_assert(__builtin_offsetof(SoundBoxActor, leaveSong) == 0x48, "SoundBoxActor");
_Static_assert(__builtin_offsetof(SoundBoxActor, flag) == 0x84, "SoundBoxActor");
_Static_assert(__builtin_offsetof(SoundBoxActor, numLinks) == 0xa4, "SoundBoxActor");

// Object variables (GameObj.mem, 0x80 block).
typedef struct SoundBoxVars SoundBoxVars;
struct SoundBoxVars {
    u32 field_00;        // +0x00 cleared
    SoundBoxActor* actor;// +0x04
    f32 pos[3];          // +0x08 box origin (obj->frame points here)
    u8  pad_14[0x24];
    f32 innerMinX;       // +0x38 inner rectangle (valid when hasInner)
    f32 innerMinZ;       // +0x3c
    f32 innerMaxX;       // +0x40
    f32 innerMaxZ;       // +0x44
    f32 timer;           // +0x48 cooldown timer
    u8  timerActive;     // +0x4c
    u8  inside;          // +0x4d the player is inside the box
    u8  hasInner;        // +0x4e inner rectangle comes from a linked box
};
_Static_assert(__builtin_offsetof(SoundBoxVars, innerMinX) == 0x38, "SoundBoxVars");
_Static_assert(__builtin_offsetof(SoundBoxVars, timer) == 0x48, "SoundBoxVars");

// Parameter block of SongMgr_EnterBox (0x3c bytes, same layout as audio's MusicBoxParams).
typedef struct SoundBoxSongParams SoundBoxSongParams;
struct SoundBoxSongParams {
    f32 enterDelay;      // +0x00
    f32 choiceDelay;     // +0x04
    s32 loops;           // +0x08
    s32 maxLoops;        // +0x0c
    u32 unused10[4];     // +0x10 only set when leaving (0x7fffffff each)
    u16 enterSong;       // +0x20
    u16 fallbackSong;    // +0x22
    u16 choiceSong;      // +0x24
    u16 unk26;           // +0x26
    u16 fadeIn;          // +0x28 ms
    u16 fadeOut;         // +0x2a ms
    u16 boxId;           // +0x2c
    u8  pushCurrent;     // +0x2e 1 = entering, 0 = leaving
    u8  stopOld;         // +0x2f
    u8  unk30;           // +0x30
    u8  interruptLoops;  // +0x31
    u8  startMuted;      // +0x32
    u8  condFlag;        // +0x33
    u8  condFlagValue;   // +0x34
    u8  condCounter;     // +0x35
    u8  pad_36[2];
    s32 condCounterValue;// +0x38
};
_Static_assert(sizeof(SoundBoxSongParams) == 0x3c, "SoundBoxSongParams");
RE_FUNC(0x0048A790, u32, __cdecl, SongMgr_EnterBox, (SoundBoxSongParams* box));

// 0x004AA8E0: reads the inner rectangle from the linked box actor, with the original's sanity asserts.
void __cdecl SoundBox_InitLinks(SoundBoxVars* v)
{
    SoundBoxActor* param = v->actor;
    if (param->numLinks == 0) {
        v->hasInner = 0;
        return;
    }
    if (param->numLinks != 1)
        Assert_Fail("param->num_lnk_InnerBoxLinks == 1", kFile, 0x110);
    // The link record is {u16 category, u16 actor index} at actor + 0xa4 + linkOffset.
    const u16* lnk = ((const u16*)(((const u8*)(v->actor)) + v->actor->linkOffset + 0xa4));
    if (lnk[0] != 6)   // L3D_CAT_TYPE_BOX
        Assert_Fail("lnk->Cat == L3D_CAT_TYPE_BOX", kFile, 0x112);
    const SoundBoxActor* inner = ((const SoundBoxActor*)(g_LevelActors->actors[lnk[1]]));

    v->innerMinX = inner->pos[0];
    if (v->innerMinX < param->pos[0])
        Assert_Fail("soundbox->InnerLeft >= param->position.x", kFile, 0x115);
    v->innerMinZ = inner->pos[2];
    if (v->innerMinZ < param->pos[2])
        Assert_Fail("soundbox->InnerBottom >= param->position.z", kFile, 0x117);
    v->innerMaxX = v->innerMinX + inner->scale[0];
    if (param->pos[0] + param->scale[0] < v->innerMaxX)
        Assert_Fail("soundbox->InnerRight <= param->position.x + param->scaling.x", kFile, 0x119);
    v->innerMaxZ = v->innerMinZ + inner->scale[2];
    if (param->pos[2] + param->scale[2] < v->innerMaxZ)
        Assert_Fail("soundbox->InnerTop <= param->position.z + param->scaling.z", kFile, 0x11b);
    v->hasInner = 1;
}
RE_HOOK(0x004AA8E0, SoundBox_InitLinks);

// Fills the parameters shared by entering and leaving.
static void FillCondition(SoundBoxSongParams* p, const SoundBoxActor* a)
{
    p->choiceDelay = a->choiceDelay;
    p->condFlag = (u8)a->condFlag;
    p->condFlagValue = (u8)a->condFlagValue;
    p->condCounter = (u8)a->condCounter;
    p->condCounterValue = a->condCounterValue;
}

// 0x004AA410: checks the player against the box and triggers the songs. Returns 1 when the box has used up
// its leave countdown (or the song manager asked for it) and should be deleted.
u8 __cdecl SoundBox_UpdateTrigger(SoundBoxVars* v, f32 dt)
{
    u8 remove = 0;
    SoundBoxActor* a = v->actor;

    if (v->timerActive) {                       // cooling down after a trigger
        v->timer += dt;
        if (v->timer < a->cooldown)
            return 0;
        v->timer = 0.0f;
        v->timerActive = 0;
    }

    f32* box = v->pos;
    f32 maxX = box[0] + a->scale[0];
    f32 maxZ = box[2] + a->scale[2];

    ObjListIter it;
    u16 id = List_First(g_ObjLists[1], &it);    // the player's craft
    if (id == 0xffff)
        return remove;
    ObjFrame* player = Obj_GetFrame(id);
    // The original also computes the position one step ahead (pos + vel * dt) but never uses it.
    const HalVec3* pos = &player->pos;

    if ((*pos).x < box[0] || !((*pos).x <= maxX) || (*pos).z < box[2] || !((*pos).z <= maxZ)) {
        // Outside the outer rectangle: leaving.
        if (v->inside == 1) {
            v->inside = 0;
            if (a->cooldown != 0.0f) {
                v->timerActive = 1;
                v->timer = 0.0f;
            }
            SoundBoxSongParams p;
            p.enterSong = (u16)a->leaveSong;
            p.choiceSong = (u16)a->choiceSong;
            p.unk26 = 1;
            p.fallbackSong = (u16)a->fallbackSong;
            p.fadeIn = (u16)(s32)(a->leaveFadeIn * 1000.0f);
            p.fadeOut = (u16)(s32)(a->leaveFadeOut * 1000.0f);
            p.enterDelay = 0.0f;
            p.loops = 1;
            p.maxLoops = 1;
            p.interruptLoops = 0;
            p.startMuted = 0;
            p.stopOld = 0;
            p.pushCurrent = 0;
            p.boxId = a->boxId;
            p.unused10[0] = p.unused10[1] = p.unused10[2] = p.unused10[3] = 0x7fffffff;
            FillCondition(&p, a);
            p.unk30 = 0;
            if (a->leaveCountdown != 0) {
                a->leaveCountdown = a->leaveCountdown - 1;
                if (a->leaveCountdown == 0) {   // last allowed leave: stop the old song and retire the box
                    remove = 1;
                    p.stopOld = 1;
                }
            }
            if ((SongMgr_EnterBox(&p) & 0xff) == 1)
                remove = 1;
        }
        return remove;
    }

    // Inside the outer rectangle: entering needs the player in the inner rectangle.
    f32 minX, minZ, innerMaxX, innerMaxZ;
    if (v->hasInner == 0) {
        f32 s = a->innerScale;
        minX = (a->scale[0] - a->scale[0] * s) / 2.0f + box[0];
        minZ = (a->scale[0] - a->scale[0] * s) / 2.0f + box[2];   // original uses the x extent for both
        innerMaxX = a->scale[0] * s + box[0];
        innerMaxZ = a->scale[2] * s + box[2];
    } else {
        minX = v->innerMinX;
        minZ = v->innerMinZ;
        innerMaxX = v->innerMaxX;
        innerMaxZ = v->innerMaxZ;
    }
    if (minX <= (*pos).x && (*pos).x <= innerMaxX && minZ <= (*pos).z && (*pos).z <= innerMaxZ && v->inside == 0) {
        v->inside = 1;
        SoundBoxSongParams p;
        p.enterSong = (u16)a->enterSong;
        p.choiceSong = (u16)a->choiceSong;
        p.unk26 = 1;
        p.fallbackSong = (u16)a->fallbackSong;
        p.fadeIn = (u16)(s32)(a->enterFadeIn * 1000.0f);
        p.fadeOut = (u16)(s32)(a->enterFadeOut * 1000.0f);
        p.enterDelay = a->enterDelay;
        p.loops = a->loops;
        p.maxLoops = a->maxLoops;
        p.interruptLoops = a->interruptLoops;
        p.startMuted = 0;
        p.stopOld = 0;
        p.pushCurrent = 1;
        p.boxId = a->boxId;
        FillCondition(&p, a);
        p.unk30 = 1;
        if ((SongMgr_EnterBox(&p) & 0xff) == 1)
            remove = 1;
    }
    return remove;
}
RE_HOOK(0x004AA410, SoundBox_UpdateTrigger);

// 0x004AA290: handler of actor type 0x10. Registered in object list 0x1e (updated every frame).
s32 __cdecl SoundBox_Handler(GameObj* obj, s16 msg, void* data)
{
    SoundBoxVars* v = ((SoundBoxVars*)(obj->mem));
    switch ((u16)msg) {
    case 1: {   // MSG_CREATE: data = the actor record
        SoundBoxActor* a = ((SoundBoxActor*)(data));
        obj->frame = v->pos;
        v->actor = a;
        v->pos[0] = a->pos[0];
        v->pos[1] = a->pos[1];
        v->pos[2] = a->pos[2];
        v->inside = 0;
        v->timer = 0.0f;
        v->timerActive = 0;
        v->field_00 = 0;
        SoundBox_InitLinks(v);
        List_Insert(g_ObjLists[0x1e], obj);
        break;
    }
    case 3: {   // MSG_UPDATE
        f32 dt = *((f32*)(data));
        const SoundBoxActor* a = v->actor;
        if (a->flag != 0 && g_GameFlags[a->flag] != a->flagState)
            return 1;
        if (a->counter != 0 && g_GameCounters[a->counter] < a->counterMin)
            return 1;
        if ((SoundBox_UpdateTrigger(v, dt) & 0xff) == 1) {
            Obj_Delete(obj->id);
            return 1;
        }
        break;
    }
    case 0xc:   // MSG_RESET
        v->inside = 0;
        v->timer = 0.0f;
        v->timerActive = 0;
        break;
    }
    return 1;
}
RE_HOOK(0x004AA290, SoundBox_Handler);
