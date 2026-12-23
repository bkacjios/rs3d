// Explosion sprites (src/weapons/explosions.c, 0x004c2d50..0x004c3a70): animated camera-facing
// sprites for explosions, ion-style fireballs and smoke puffs. Decompiled from ROGUE SQUADRON.EXE
// v1.0 and checked against the disassembly. See docs/sim.md "Weapons".
#include "weapons/weapons.h"
#include "main/frame_step.h"

static const char kExplosionsFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\weapons\\explosions.c";

// Owned by the texture code; cdecl (callers clean the stack).
RE_FUNC(0x0046C416, u16*, __cdecl, Texture_LoadSet,
        (const char* resName, const char* nameFmt, u16* ids, u16 flags, s32 shareEvery));

RE_FUNC(0x00469116, void*, __cdecl, Data_Load, (const char* name));

// Texture frames (Explosion_LoadTextures).
#define g_ExplosionTexHi  RE_ARRAY(0x00704160, u16)   // "explo2hi_IMGS": in-between frames
#define g_FlashTex        RE_GLOBAL(0x007041A0, u16)  // "smkexp_IMGS"
// 16 RGBA entries each, one colour per level fading out (alpha 255 - 16 i).
#define g_sfxHitColor     RE_ARRAY(0x007040E0, u8)
#define g_sfxRingColor    RE_ARRAY(0x00704080, u8)

// Creation record of Explosion_Handler and Fireball_Handler (0x14 bytes).
enum { FIREBALL_SLOW = 0, FIREBALL_FAST = 1 };  // kind of a fireball; fast: twice the speed, the second set of textures
typedef struct EffectParams EffectParams;
struct EffectParams {
    HalVec3* pos;       // +0x00
    const u8* colour;   // +0x04 fireball: RGB or NULL (white)
    f32 size;           // +0x08
    f32 growth;         // +0x0c fireball: target size (* 0.875); Explosion_Spawn copies size here
    u8 kind;            // +0x10 fireball: FIREBALL_*
    u8 pad_11[3];
};

// Creation record of Flash_Handler (0x0c bytes).
typedef struct FlashParams FlashParams;
struct FlashParams {
    HalVec3* pos;       // +0x00
    f32 size;           // +0x04
    const u8* rgba;     // +0x08 colour and start alpha
};

// obj->data of the three effects; Explosion_Handler uses the fields up to frame.
typedef struct EffectVars EffectVars;
struct EffectVars {
    ViewSprite sprite;  // +0x00
    HalVec3 pos;        // +0x30
    f32 frame;          // +0x3c animation frame (20 per second)
    f32 age;            // +0x40 seconds
    f32 alpha;          // +0x44 255 fading to 0
    f32 size;           // +0x48
    f32 growth;         // +0x4c size per second
    u8 kind;            // +0x50 fireball: FIREBALL_*
};

// Random explosion sprite size: size * 0.25 * (2.5 .. 3.5).
static inline f32 Effect_RandomSize(f32 size)
{
    f32 r = (f32)(crt_rand() & 0xff) / 255.0f + 2.5f;
    return 0.25f * size * r;
}

// ---------------------------------------------------------------------------------------------
// Explosion: 20 frames at 20 per second, then the object deletes itself.

s32 __cdecl Explosion_Handler(GameObj* obj, s16 msg, void* data);

// 0x004c2d50: explosion of size 1 at pos.
void __cdecl Explosion_SpawnSmall(HalVec3* pos)
{
    EffectParams p;
    p.pos = pos;
    p.size = 1.0f;
    if (Obj_Create(((void*)(Explosion_Handler)), &p, OBJF_SMALL_MEM, 10) == NODE_NIL)
        Assert_Fail("tmp_id != NODE_NIL", kExplosionsFile, 0x1d9);
}
RE_HOOK(0x004C2D50, Explosion_SpawnSmall);

// 0x004c300b
void __cdecl Explosion_Spawn(HalVec3* pos, f32 scale)
{
    EffectParams p;
    p.pos = pos;
    p.size = scale;
    p.growth = scale;
    if (Obj_Create(((void*)(Explosion_Handler)), &p, OBJF_SMALL_MEM, 10) == NODE_NIL)
        Assert_Fail("tmp_id != NODE_NIL", kExplosionsFile, 0x1e8);
}
RE_HOOK(0x004C300B, Explosion_Spawn);

// 0x004c2da8
s32 __cdecl Explosion_Handler(GameObj* obj, s16 msg, void* data)
{
    EffectVars* v = (EffectVars*)obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        EffectParams* p = (EffectParams*)data;
        v->sprite.flags = HALSPR_TRANSLUCENT;
        v->sprite.flags |= (u16)(crt_rand() & HALSPR_RANDOM_FLIP);
        f32 r = Effect_RandomSize(p->size);
        v->sprite.height = r;
        v->sprite.width = r;
        v->pos = *p->pos;
        v->frame = 0.0f;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        break;
    }
    case MSG_UPDATE:
        v->frame = *(f32*)data * 20.0f + v->frame;
        if ((s32)v->frame >= 20) {
            Obj_Delete(obj->id);
            return 1;
        }
        break;
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (!(u8)hal_SphereInView(args->view, NULL, &v->pos, 1.0f, NULL))
            break;
        v->sprite.sprite = g_ExplosionTex[(s32)v->frame];
        // Past the middle of a frame (but not in the last one) the in-between frame is shown.
        if ((s32)v->frame < 19 && v->frame - (f32)(s32)v->frame > 0.5f)
            v->sprite.sprite = g_ExplosionTexHi[(s32)v->frame];
        View_PushSprite(&v->sprite, &v->pos, args);
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004C2DA8, Explosion_Handler);

// ---------------------------------------------------------------------------------------------
// Fireball (ion explosion textures). Kind 0 grows by `growth` per second, animates at 20 frames
// per second through 6 frames and fades from 0.5 s at 512 alpha per second; kind 1 runs twice as
// fast through 8 frames and is gone after 0.5 s.

s32 __cdecl Fireball_Handler(GameObj* obj, s16 msg, void* data);

// 0x004c3068: kind 0, start size 0.4 * size growing toward 0.85 * size.
void __cdecl Fireball_Spawn(HalVec3* pos, f32 size)
{
    EffectParams p;
    p.pos = pos;
    p.size = size * 0.4f;
    p.growth = size * 0.85f;
    p.kind = FIREBALL_SLOW;
    p.colour = NULL;
    if (Obj_Create(((void*)(Fireball_Handler)), &p, OBJF_SMALL_MEM, 10) == NODE_NIL)
        Assert_Fail("tmp_id != NODE_NIL", kExplosionsFile, 0x1f8);
}
RE_HOOK(0x004C3068, Fireball_Spawn);

// 0x004c3534: kind 1 with a colour.
void __cdecl Fireball_SpawnEx(HalVec3* pos, f32 size, f32 growth, const u8* colour)
{
    EffectParams p;
    p.pos = pos;
    p.size = size;
    p.growth = growth;
    p.kind = FIREBALL_FAST;
    p.colour = colour;
    if (Obj_Create(((void*)(Fireball_Handler)), &p, OBJF_SMALL_MEM, 10) == NODE_NIL)
        Assert_Fail("tmp_id != NODE_NIL", kExplosionsFile, 0x208);
}
RE_HOOK(0x004C3534, Fireball_SpawnEx);

// 0x004c30dc
s32 __cdecl Fireball_Handler(GameObj* obj, s16 msg, void* data)
{
    EffectVars* v = (EffectVars*)obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        EffectParams* p = (EffectParams*)data;
        v->sprite.flags = HALSPR_TRANSLUCENT | HALSPR_OWN_COLOUR;
        v->sprite.flags |= (u16)(crt_rand() & HALSPR_RANDOM_FLIP);
        v->sprite.rgba[2] = 0xff;
        v->sprite.rgba[1] = 0xff;
        v->sprite.rgba[0] = 0xff;
        v->sprite.rgba[3] = 0xff;
        v->alpha = 255.0f;
        v->kind = p->kind;
        if (v->kind == FIREBALL_FAST)
            v->sprite.sprite = g_FireballTex2[0];
        else
            v->sprite.sprite = g_FireballTex[0];
        // size * (0.625 + |rand 0..127 - 64| / 256), then grows toward 0.875 * growth.
        v->size = (f32)((crt_fabs((double)(((f32)(crt_rand() & 0x7f) - 64.0f) / 256.0f)) + 0.625) * p->size);
        v->growth = 0.875f * p->growth - v->size;
        v->sprite.height = v->size;
        v->sprite.width = v->sprite.height;
        if (p->colour) {
            v->sprite.rgba[0] = p->colour[0];
            v->sprite.rgba[1] = p->colour[1];
            v->sprite.rgba[2] = p->colour[2];
        }
        v->pos = *p->pos;
        v->frame = 0.0f;
        v->age = 0.0f;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        v->age = v->age + dt;
        if (v->kind != FIREBALL_FAST) {
            v->frame = dt * 20.0f + v->frame;
            v->size = v->growth * dt + v->size;
            v->sprite.height = v->size;
            v->sprite.width = v->sprite.height;
            if (v->age >= 0.5f) {
                v->alpha = v->alpha - 512.0f * dt;
                if (!(v->alpha > 0.0f)) {
                    Obj_Delete(obj->id);
                    return 1;
                }
                v->sprite.rgba[3] = (u8)(s32)v->alpha;
            }
        } else {
            v->frame = v->age * 8.0f * 2.0f;
            v->alpha = 255.0f - v->age * 255.0f * 2.0f;
            v->size = v->growth * dt * 2.0f + v->size;
            v->sprite.height = v->size;
            v->sprite.width = v->sprite.height;
            if (v->age > 0.5f) {
                Obj_Delete(obj->id);
                return 1;
            }
            v->sprite.rgba[3] = (u8)(s32)v->alpha;
        }
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if (!(u8)hal_SphereInView(args->view, NULL, &v->pos, 1.0f, NULL))
            break;
        if (v->kind != FIREBALL_FAST)
            v->sprite.sprite = g_FireballTex[(s32)v->frame % 6];
        else
            v->sprite.sprite = g_FireballTex2[(s32)v->frame % 8];
        View_PushSprite(&v->sprite, &v->pos, args);
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004C30DC, Fireball_Handler);

// ---------------------------------------------------------------------------------------------
// Flash (smoke explosion texture): grows 10 % per frame, rises 1 unit per second (y points
// down) and fades at 512 alpha per second.

s32 __cdecl Flash_Handler(GameObj* obj, s16 msg, void* data);

// 0x004c359b
void __cdecl Flash_Spawn(HalVec3* pos, f32 size, const u8* rgba)
{
    FlashParams p;
    p.pos = pos;
    p.size = size;
    p.rgba = rgba;
    if (Obj_Create(((void*)(Flash_Handler)), &p, OBJF_SMALL_MEM, 10) == NODE_NIL)
        Assert_Fail("tmp_id != NODE_NIL", kExplosionsFile, 0x216);
}
RE_HOOK(0x004C359B, Flash_Spawn);

// 0x004c35f8
s32 __cdecl Flash_Handler(GameObj* obj, s16 msg, void* data)
{
    EffectVars* v = (EffectVars*)obj->data;
    switch ((u16)msg) {
    case MSG_CREATE: {
        FlashParams* p = (FlashParams*)data;
        v->sprite.flags = HALSPR_TRANSLUCENT | HALSPR_OWN_COLOUR;
        v->sprite.flags |= (u16)(crt_rand() & HALSPR_RANDOM_FLIP);
        *(u32*)&v->sprite.unk_14[8] = 0;   // +0x1c
        v->sprite.rgba[0] = p->rgba[0];
        v->sprite.rgba[1] = p->rgba[1];
        v->sprite.rgba[2] = p->rgba[2];
        v->alpha = (f32)p->rgba[3];
        v->sprite.rgba[3] = (u8)(s32)v->alpha;
        v->sprite.sprite = g_FlashTex;
        f32 r = Effect_RandomSize(p->size);
        v->sprite.height = r;
        v->sprite.width = r;
        v->pos = *p->pos;
        v->frame = 0.0f;
        v->age = 0.0f;
        List_Insert(g_ObjListIds[OBJLIST_MISC], obj);
        break;
    }
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        v->age = v->age + dt;
        v->alpha = v->alpha - 512.0f * dt;
        f32 grow = Frame_Factor(1.1f, Frame_Steps(dt));
        v->sprite.width = v->sprite.width * grow;
        v->sprite.height = v->sprite.height * grow;
        v->pos.y = v->pos.y - 1.0f * dt;
        if (!(v->alpha > 0.0f)) {
            Obj_Delete(obj->id);
            return 1;
        }
        v->sprite.rgba[3] = (u8)(s32)v->alpha;
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        if ((u8)hal_SphereInView(args->view, NULL, &v->pos, 1.0f, NULL))
            View_PushSprite(&v->sprite, &v->pos, args);
        break;
    }
    }
    return 1;
}
RE_HOOK(0x004C35F8, Flash_Handler);

// ---------------------------------------------------------------------------------------------

// 0x004c38ca: texture sets and the two per-level colour ramps (from "smkexp_PAL": entry
// g_CurrentLevelId of the table at +0 and of the one at +0x80), 16 steps fading alpha by 16.
void __cdecl Explosion_LoadTextures(void)
{
    Texture_LoadSet("explo2_IMGS", "explo_tex", g_ExplosionTex, 0, 0);
    Texture_LoadSet("explo2hi_IMGS", "explh_tex", g_ExplosionTexHi, 0, 0);
    Texture_LoadSet("ionexp_IMGS", "iexplo_tx", g_FireballTex, 0, 0);
    Texture_LoadSet("ionex2_IMGS", "iexpl2_tx", g_FireballTex2, 0, 0);
    Texture_LoadSet("smkexp_IMGS", "sexplo_tx", &g_FlashTex, 0, 0);
    u8* smkexplo_pal = (u8*)Data_Load("smkexp_PAL");
    if (!smkexplo_pal)
        Assert_Fail("smkexplo_pal != NULL", kExplosionsFile, 0x237);
    for (s32 i = 0; i < 16; i++) {
        g_sfxHitColor[i * 4 + 0] = smkexplo_pal[g_CurrentLevelId * 4 + 0];
        g_sfxHitColor[i * 4 + 1] = smkexplo_pal[g_CurrentLevelId * 4 + 1];
        g_sfxHitColor[i * 4 + 2] = smkexplo_pal[g_CurrentLevelId * 4 + 2];
        g_sfxHitColor[i * 4 + 3] = (u8)(0xff - (i << 4));
        g_sfxRingColor[i * 4 + 0] = smkexplo_pal[g_CurrentLevelId * 4 + 0x80];
        g_sfxRingColor[i * 4 + 1] = smkexplo_pal[g_CurrentLevelId * 4 + 0x81];
        g_sfxRingColor[i * 4 + 2] = smkexplo_pal[g_CurrentLevelId * 4 + 0x82];
        g_sfxRingColor[i * 4 + 3] = (u8)(0xff - (i << 4));
    }
    gsys_free(smkexplo_pal);
}
RE_HOOK(0x004C38CA, Explosion_LoadTextures);
