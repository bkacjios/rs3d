// Music boxes (original src/Objects/SoundBoxes.c, actor type 0x10): 0x004AA290..0x004AAA7E.
// Decompiled from ROGUE SQUADRON.EXE v1.0, verified against the disassembly.
//
// A sound box is an invisible XZ rectangle placed in the level. While the first object of OBJLIST_PLAYER (the player's
// craft) is inside the rectangle the box asks the song manager to play its "enter" song, and when it leaves it
// plays the "leave" song. An optional inner rectangle (a second box actor linked from the first, or the outer
// one shrunk by `innerScale`) is the area where the enter song actually starts; the outer one is where the
// player has to leave to trigger the leave song (hysteresis). A cooldown and a leave countdown can retire
// the box (the handler then deletes the object).
#include "Objects/objects.h"

static const char kFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\SoundBoxes.c";

_Static_assert(__builtin_offsetof(SoundBoxActor, flag) == 0x84, "SoundBoxActor");
_Static_assert(__builtin_offsetof(SoundBoxActor, links) == 0xa4, "SoundBoxActor");

// Object variables (GameObj.data, 0x80 block).
typedef struct SoundBoxVars SoundBoxVars;
struct SoundBoxVars {
    u32 field_00;        // +0x00 cleared
    SoundBoxActor* actor;// +0x04
    f32 pos[3];          // +0x08 box origin (obj->frame points here)
    u8  pad_14[0x24];
    f32 InnerLeft;       // +0x38 inner rectangle (valid when hasInner)
    f32 InnerBottom;     // +0x3c
    f32 InnerRight;      // +0x40
    f32 InnerTop;        // +0x44
    f32 timer;           // +0x48 cooldown timer
    u8  timerActive;     // +0x4c
    u8  inside;          // +0x4d the player is inside the box
    u8  hasInner;        // +0x4e inner rectangle comes from a linked box
};
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(SoundBoxVars, InnerLeft) == 0x38), "SoundBoxVars");
_Static_assert(sizeof(void*) != 4 || (__builtin_offsetof(SoundBoxVars, timer) == 0x48), "SoundBoxVars");

// Parameter block of SongMgr_EnterBox (0x3c bytes, same layout as MusicBoxParams).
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
    u16 unk26;           // +0x26 always 1; not read
    u16 fadeIn;          // +0x28 ms
    u16 fadeOut;         // +0x2a ms
    u16 boxId;           // +0x2c
    u8  pushCurrent;     // +0x2e 1 = entering, 0 = leaving
    u8  stopOld;         // +0x2f
    u8  unk30;           // +0x30 1 for entering, 0 for leaving; not read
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
void __cdecl SoundBox_InitLinks(SoundBoxVars* soundbox)
{
    SoundBoxActor* param = soundbox->actor;
    if (param->links.count == 0) {
        soundbox->hasInner = 0;
        return;
    }
    if (param->links.count != 1)
        Assert_Fail("param->num_lnk_InnerBoxLinks == 1", kFile, 0x110);
    const ActorLink* lnk = ActorLinks_First(&soundbox->actor->links);
    if (lnk->Cat != L3D_CAT_TYPE_BOX)
        Assert_Fail("lnk->Cat == L3D_CAT_TYPE_BOX", kFile, 0x112);
    const SoundBoxActor* inner = ((const SoundBoxActor*)(g_LevelActors->areas[lnk->actor]));

    soundbox->InnerLeft = inner->head.position.x;
    if (soundbox->InnerLeft < param->head.position.x)
        Assert_Fail("soundbox->InnerLeft >= param->position.x", kFile, 0x115);
    soundbox->InnerBottom = inner->head.position.z;
    if (soundbox->InnerBottom < param->head.position.z)
        Assert_Fail("soundbox->InnerBottom >= param->position.z", kFile, 0x117);
    soundbox->InnerRight = soundbox->InnerLeft + inner->scaling[0];
    if (param->head.position.x + param->scaling[0] < soundbox->InnerRight)
        Assert_Fail("soundbox->InnerRight <= param->position.x + param->scaling.x", kFile, 0x119);
    soundbox->InnerTop = soundbox->InnerBottom + inner->scaling[2];
    if (param->head.position.z + param->scaling[2] < soundbox->InnerTop)
        Assert_Fail("soundbox->InnerTop <= param->position.z + param->scaling.z", kFile, 0x11b);
    soundbox->hasInner = 1;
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
    f32 maxX = box[0] + a->scaling[0];
    f32 maxZ = box[2] + a->scaling[2];

    ObjListIter it;
    u16 id = List_First(g_ObjListIds[OBJLIST_PLAYER], &it);    // the player's craft
    if (id == NODE_NIL)
        return remove;
    ObjFrame* player = Obj_GetFrame(id);
    // The original also computes the position one step ahead (pos + vel * dt) but never uses it.
    const HalVec3* pos = &player->pos;

    if ((*pos).x < box[0] || (*pos).x > maxX || (*pos).z < box[2] || (*pos).z > maxZ) {
        // Outside the outer rectangle: leaving.
        if (v->inside == 1) {
            v->inside = 0;
            if (a->cooldown != 0.0f) {
                v->timerActive = 1;
                v->timer = 0.0f;
            }
            SoundBoxSongParams p;
            p.enterSong = (u16)a->LeaveMusic;
            p.choiceSong = (u16)a->Choice1;
            p.unk26 = 1;
            p.fallbackSong = (u16)a->Fallback;
            p.fadeIn = (u16)(s32)(a->leaveFadeIn * 1000.0f);
            p.fadeOut = (u16)(s32)(a->leaveFadeOut * 1000.0f);
            p.enterDelay = 0.0f;
            p.loops = 1;
            p.maxLoops = 1;
            p.interruptLoops = 0;
            p.startMuted = 0;
            p.stopOld = 0;
            p.pushCurrent = 0;
            p.boxId = a->head.index;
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
        minX = (a->scaling[0] - a->scaling[0] * s) / 2.0f + box[0];
        minZ = (a->scaling[0] - a->scaling[0] * s) / 2.0f + box[2];   // original uses the x extent for both
        innerMaxX = a->scaling[0] * s + box[0];
        innerMaxZ = a->scaling[2] * s + box[2];
    } else {
        minX = v->InnerLeft;
        minZ = v->InnerBottom;
        innerMaxX = v->InnerRight;
        innerMaxZ = v->InnerTop;
    }
    if (minX <= (*pos).x && (*pos).x <= innerMaxX && minZ <= (*pos).z && (*pos).z <= innerMaxZ && v->inside == 0) {
        v->inside = 1;
        SoundBoxSongParams p;
        p.enterSong = (u16)a->EnterMusic;
        p.choiceSong = (u16)a->Choice1;
        p.unk26 = 1;
        p.fallbackSong = (u16)a->Fallback;
        p.fadeIn = (u16)(s32)(a->enterFadeIn * 1000.0f);
        p.fadeOut = (u16)(s32)(a->enterFadeOut * 1000.0f);
        p.enterDelay = a->enterDelay;
        p.loops = a->loops;
        p.maxLoops = a->maxLoops;
        p.interruptLoops = a->interruptLoops;
        p.startMuted = 0;
        p.stopOld = 0;
        p.pushCurrent = 1;
        p.boxId = a->head.index;
        FillCondition(&p, a);
        p.unk30 = 1;
        if ((SongMgr_EnterBox(&p) & 0xff) == 1)
            remove = 1;
    }
    return remove;
}
RE_HOOK(0x004AA410, SoundBox_UpdateTrigger);

// 0x004AA290: handler of actor type 0x10. Registered in OBJLIST_SOUND_BOXES (updated every frame).
s32 __cdecl SoundBox_Handler(GameObj* obj, s16 msg, void* data)
{
    SoundBoxVars* v = ((SoundBoxVars*)(obj->data));
    switch ((u16)msg) {
    case MSG_CREATE: {   // data = the actor record
        SoundBoxActor* a = ((SoundBoxActor*)(data));
        obj->frame = v->pos;
        v->actor = a;
        v->pos[0] = a->head.position.x;
        v->pos[1] = a->head.position.y;
        v->pos[2] = a->head.position.z;
        v->inside = 0;
        v->timer = 0.0f;
        v->timerActive = 0;
        v->field_00 = 0;
        SoundBox_InitLinks(v);
        List_Insert(g_ObjListIds[OBJLIST_SOUND_BOXES], obj);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *((f32*)(data));
        const SoundBoxActor* a = v->actor;
        if (a->flag != 0 && g_ScriptFlags[a->flag] != a->flagState)
            return 1;
        if (a->counter != 0 && g_GameCounters[a->counter] < a->counterMin)
            return 1;
        if ((SoundBox_UpdateTrigger(v, dt) & 0xff) == 1) {
            Obj_Delete(obj->id);
            return 1;
        }
        break;
    }
    case MSG_RESET: 
        v->inside = 0;
        v->timer = 0.0f;
        v->timerActive = 0;
        break;
    }
    return 1;
}
RE_HOOK(0x004AA290, SoundBox_Handler);
