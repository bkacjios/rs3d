// Object type Shield (original src/Objects/Shield.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// See docs/objects.md for the handler/vars layout shared by all object types.
#include "Objects/Ground.h"
#include "main/viewport.h"
#include "main/frame_step.h"

// 0x004A5EC5: signed XZ angle
f32 __cdecl Shield_SignedAngleXZ(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAngleXZ(a, b);
}
RE_HOOK(0x004A5EC5, Shield_SignedAngleXZ);

// 0x004A5F6A: signed pitch angle
f32 __cdecl Shield_SignedAnglePitch(HalVec3* a, HalVec3* b)
{
    return Obj_SignedAnglePitch(a, b);
}
RE_HOOK(0x004A5F6A, Shield_SignedAnglePitch);

// ---- hand decompiled, checked against the disassembly ----------------------------------------------------------

// 0x004A5FCD: the radar dish turns
void __cdecl Shield_StartLoopSfx_4b(DishVars* vars)
{
    if (vars->turnSoundOn == 0) {
        vars->turnSoundOn = 1;
        Obj_StartLoopSfxAt(&vars->turnSound, &vars->body.frame.pos, 8.0f, 0.1f, 7, 0x4b, 0x64, 0x28);
    }
}
RE_HOOK(0x004A5FCD, Shield_StartLoopSfx_4b);

static const char kShieldFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\Shield.c";
RE_VAR(0x0064C3F4, void *, g_ShieldPalette);
RE_VAR_DEF(0x0064C3F4, 0x4, void *, g_ShieldPalette);

// 0x004A79E2: loads the shield colour palette "shield_PAL" (asserts it exists)
void __cdecl Shield_LoadPalette()
{
    g_ShieldPalette = Data_Load("shield_PAL");
    if (g_ShieldPalette == NULL)
        Assert_Fail("shield_col != NULL", kShieldFile, 0x358);
}
RE_HOOK(0x004A79E2, Shield_LoadPalette);

// 0x004A7181: frees the effect block 
void __cdecl Shield_FxFree(ShieldFx* fx) { gsys_free(fx->colors); }
RE_HOOK(0x004A7181, Shield_FxFree);

// 0x004A7191: finds an idle ripple slot (no flags); NULL if
// all are busy
ShieldRipple* __cdecl Shield_FxFindFreeRipple(ShieldFx* fx)
{
    for (int i = 0; i < SHIELD_RIPPLES; i++) {
        if (fx->ripples[i].flags == 0)
            return &fx->ripples[i];
    }
    return NULL;
}
RE_HOOK(0x004A7191, Shield_FxFindFreeRipple);

// 0x004A2B81 (PowerGen): resets the eight armour slots
// to the actor's hit points for the difficulty, the state and the AI.
__attribute__((noinline)) void __cdecl PowerGen_OnAiReset(GameObj* obj)
{
    PowerGenVars* vars = obj->mem;
    vars->state = PGEN_INTACT;
    for (int i = 0; i < PGEN_PLATES; i++)
        vars->plateHealth[i] = ByDifficulty(vars->actor->base.health);
    Ai_InitHealth(vars->ai, &vars->actor->base.health, vars->actor);
    Ai_SetMode(vars->ai, (s16)vars->actor->side);
}
RE_HOOK(0x004A2B81, PowerGen_OnAiReset);

// 0x004A2C13: a part of the generator that broke off (0 the middle, 1 the bottom) has come down: 12 sparks flying out of it (every second one with a small explosion), four flashes,
// then its object is deleted.
__attribute__((noinline)) void __cdecl PowerGen_SpawnEffects(PowerGenVars* vars, u32 arg2)
{
    HalVec3 up = {0.0f, 1.0f, 0.0f};
    u8 color[4] = {0xff, 0xff, 0xff, 0x80};
    u32 idx = arg2 & 0xff;
    HalVec3* at = &vars->landedAt[idx];
    for (u8 i = 0; i < 0xc; i++) {
        HalVec3 p, v;
        Sfx_RandomConeDir(&p, &v, 1.5f, 0x78, 0, 0);
        p.x = at->x + p.x;
        p.y = at->y + p.y;
        p.z = at->z + p.z;
        Sfx_RandomRange(&v.x, 2.0f, 4.0f);
        f32 scale = ((f32)((crt_fabs(Obj_RandSigned(320.0f)) + 0.6000000238418579) * 1.5));
        f32 life = ((f32)((crt_fabs(Obj_RandSigned(128.0f)) + 1.0) * 3.0 + 6.0));
        f32 spin = ((f32)(crt_fabs(Obj_RandSigned(12.800000190734863f)) + 12.0));
        Sfx_SpawnDebris(&p, &v, spin, life, scale);
        if ((i & 1) != 0) {
            Sfx_RandomConeDir(&p, &v, 5.0f, 0x78, 0, 0);
            Sfx_RandomRange(&p.x, 0.25f, 1.5f);
            p.x = at->x + p.x;
            p.y = at->y + p.y;
            p.z = at->z + p.z;
            Explosion_Spawn(&p, Obj_RandSigned(16.0f) + 10.0f);
        }
    }
    Sfx_SpawnExplosionFlash(0, at, &up, color, 0.5f, 15.0f, 1.5f, 0.5f);
    Sfx_SpawnExplosionFlash(0, at, &up, color, 0.5f, 14.0f, 1.5f, 1.0f);
    Sfx_SpawnExplosionFlash(0, at, &up, color, 0.5f, 13.0f, 1.5f, 1.5f);
    Sfx_SpawnExplosionFlash(2, at, &up, color, 0.5f, 12.0f, 0.75f, 0.25f);
    Obj_Delete(vars->landed[idx]);
    vars->landed[idx] = 0xffff;
    vars->flying[idx] = 0xffff;
    vars->numLanded = vars->numLanded + 1;
}
RE_HOOK(0x004A2C13, PowerGen_SpawnEffects);

// ---- PowerGen_Handler ---------------------------------------------------------------------------------------------

static const char kPowerGenFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\Objects\\PowerGenerator.c";
void __cdecl Model_SetDrawFlags(ModelInst* inst, void* objList, u32 set, u32 clear);   // src/main/object.c
RE_FUNC(0x0059EC10, char*, __cdecl, PowerGen_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059E470, int, __cdecl, PowerGen_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x0059E3D0, double, __cdecl, PowerGen_fmod, (double x, double y));
RE_FUNC(0x004876B9, u16, __cdecl, PowerGen_Detach, (void* params, GameObj* obj, const void* node));   // returns the new object id
f32 __cdecl Math_SmoothStep(f32 t);   // src/frontend/math_utility.c

// Rebuilds the matrix of one node of the generator from its info record. step 0: rotation about Y by angle, step 1:
// translation up by angle (the top part lifts off).
static inline void PowerGen_PoseNode(ModelNode* node, const void* info, int lift, f32 v)
{
    HalMatrix* m = &node->local;
    Obj_NodeMatrixBegin(m, info);
    if (lift)
        hal_MtxAddTranslation(m, 0.0f, v, 0.0f);
    else
        hal_MtxRotateY(m, v);
    Obj_NodeMatrixEnd(m, info);
}

// 0x004A10E0: message handler of the Imperial power generators (a tower with a spinning core, seven armour plates
// "cb_trns1".."cb_trns7" and the energy beam "engybeam" between its parts).
s32 __cdecl PowerGen_Handler(GameObj* obj, s16 msg, void* data)
{
    PowerGenVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        PowerGenActor* a = data;
        vars = gsys_malloc(sizeof *vars, 0);
        obj->mem = vars;
        obj->flags |= OBJF_NO_TARGET;
        vars->actor = a;
        vars->inst = Model_CreateInst(Actor_Model(&a->base));
        if (vars->inst == NULL)
            Assert_Fail("pgen->inst != NULL", kPowerGenFile, 0xca);
        vars->beam = Model_CreateInst("engybeam");
        if (vars->beam == NULL)
            Assert_Fail("pgen->binst != NULL", kPowerGenFile, 0xcc);
        Model_SetDrawFlags(vars->beam, NULL, 0x10000, 0);
        vars->body.frame.pos.x = a->base.hdr.pos.x;
        vars->body.frame.pos.y = a->base.hdr.pos.y;
        vars->body.frame.pos.z = a->base.hdr.pos.z;
        Frame_SetRotation(&vars->body.frame, a->base.hdr.euler.x, a->base.hdr.euler.y, a->base.hdr.euler.z);
        vars->body.vel.z = 0.0f;
        vars->body.vel.y = 0.0f;
        vars->body.vel.x = 0.0f;
        f32 inv = 1.0f / vars->inst->def->radius;
        vars->scale = inv * a->base.scale.x;
        HalMatrix* mtx = &vars->inst->nodes[0].local;
        hal_MtxSetScale(mtx, inv * a->base.scale.x, inv * a->base.scale.y, inv * a->base.scale.z);
        hal_MtxRotateX(mtx, a->base.hdr.euler.x);
        hal_MtxRotateY(mtx, a->base.hdr.euler.y);
        hal_MtxRotateZ(mtx, a->base.hdr.euler.z);
        hal_MtxAddTranslation(mtx, vars->body.frame.pos.x, vars->body.frame.pos.y, vars->body.frame.pos.z);
        obj->frame = &vars->body.frame;
        obj->inst = vars->inst;
        vars->bottom = Model_FindNode(vars->inst, "base", &vars->bottomInfo);
        vars->middle = Model_FindNode(vars->inst, "maintrns", &vars->middleInfo);
        vars->top = Model_FindNode(vars->inst, "top_top", &vars->topInfo);
        char name[12];
        PowerGen_strcpy(name, "cb_trns1");
        for (s32 i = 0; i < PGEN_PLATES; i++) {
            vars->plate[i] =
                Model_FindNode(vars->inst, name, &vars->plateInfo[i]);
            name[7]++;
        }
        PowerGen_strcpy(name, "cb1");
        for (s32 i = 0; i < PGEN_PLATES; i++) {
            vars->plateTarget[i] = Attach_CreateAtLocator(obj->id, name, NULL);
            name[2]++;
        }
        Model_GetLocator(vars->inst, "03", 0, &vars->beamBody.frame, NULL, 0);
        vars->beamBody.frame.up.x = -vars->beamBody.frame.up.x;
        vars->beamBody.frame.up.y = -vars->beamBody.frame.up.y;
        vars->beamBody.frame.up.z = -vars->beamBody.frame.up.z;
        vars->beamSize.x = 1.8f * vars->scale;
        vars->beamSize.y = 1.5f;
        vars->beamSize.z = 1.8f * vars->scale;
        u32 side = a->side;
        vars->sideNode = List_Insert(g_ObjLists[((side != 1) ? 2 : 0) + 7], obj);
        if (a->inRadarList != 0)
            vars->radarNode = List_Insert(g_ObjLists[0xd - (side != 1)], obj);
        else
            vars->radarNode = 0xffff;
        vars->objNode = List_Insert(g_ObjLists[14], obj);
        s32 list = side == 1 ? 0x13 : (side != 0) + 0x14;
        vars->targetNode = List_Insert(g_ObjLists[list], obj);
        vars->radius = vars->inst->def->sphereScale * vars->scale;
        vars->middleAngle = 0.0f;
        vars->bottomAngle = 0.0f;
        vars->plateAngle = 0.0f;
        vars->liftTime = 0.0f;
        vars->lift = 0.0f;
        vars->flying[1] = 0xffff;
        vars->flying[0] = 0xffff;
        vars->landed[1] = 0xffff;
        vars->landed[0] = 0xffff;
        vars->numLanded = 0;
        vars->platesGone = 0;
        vars->farTicks = 0;
        vars->humOn = 1;
        Obj_StartLoopSfxAt(&vars->hum, &vars->body.frame.pos, 14.0f, 0.6f, 7, 0x14, 0x7f, 0x3c);
        if (g_AudioDataStatic == 0) {
            AiSys_Create(&vars->ai, 0, obj, (void*)PowerGen_OnAiReset, NULL);
        } else {
            vars->state = PGEN_INTACT;
            if (RE_GLOBAL(0x00704200, u8) != 0) {           // cutscene: the plates are already gone
                for (s32 i = 0; i < 7; i++) {
                    vars->plateHealth[i] = -1;
                    SfxDetachParams p;
                    SfxObj_InitDetachParams((f32*)&p);
                    p.life = 0.0f;
                    char node[16];
                    PowerGen_sprintf(node, "cb_trns%d", i + 1);
                    PowerGen_Detach(&p, obj, node);
                    Obj_Delete(vars->plateTarget[i]);
                    vars->plateTarget[i] = 0xffff;
                }
                vars->plateHealth[7] = 1;
                vars->platesGone = 7;
            }
        }
        Sfx_AttachCraftGlows(&vars->glows, vars->inst);
        break;
    }
    case MSG_DESTROY:
        Obj_StopLoopSfxOf(&vars->humOn, &vars->hum);
        if (g_AudioDataStatic == 0) {
            PowerGenActor* a = vars->actor;
            Ai_OnDestroyed(vars->ai, vars->state == PGEN_COLLAPSING, a, 0, &a->base.destroyed.counter);
            AiSys_Destroy(&vars->ai);
        }
        Sfx_FreeGlows(&vars->glows);
        Model_FreeInst(vars->inst);
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        Sfx_UpdateLevelStrikes();
        u8 state = vars->state;
        if (state == PGEN_INTACT) {                                   // intact: the three parts spin against each other
            volatile f32 rot = vars->actor->spinSpeed * dt * 30.0f;
            vars->bottomAngle = (f32)PowerGen_fmod(vars->bottomAngle + rot, 360.0);
            vars->middleAngle = (f32)PowerGen_fmod(vars->middleAngle - rot, 360.0);
            vars->plateAngle = (f32)PowerGen_fmod(2.0f * rot + vars->plateAngle, 360.0);
        } else if (state == PGEN_COLLAPSING) {                            // the top lifts off, the spin runs down
            vars->liftTime = dt / 1.5f + vars->liftTime;
            if (vars->liftTime > 1.0f)
                vars->liftTime = 1.0f;
            vars->lift = Math_SmoothStep(vars->liftTime);
            volatile f32 rot = vars->actor->spinSpeed * dt * 30.0f * (1.0f - vars->lift);
            vars->bottomAngle = (f32)PowerGen_fmod(vars->bottomAngle + rot, 360.0);
            vars->middleAngle = (f32)PowerGen_fmod(vars->middleAngle - rot, 360.0);
            if (vars->landed[0] != 0xffff) {
                vars->landedAt[0].y = vars->landedAt[0].y - 6.0f;
                PowerGen_SpawnEffects(vars, 0);
            }
            if (vars->landed[1] != 0xffff)
                PowerGen_SpawnEffects(vars, 1);
            if (vars->numLanded == 2) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (vars->actor->removeWhenFar == 0 || L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
            vars->farTicks = 0;
        } else {
            vars->farTicks = vars->farTicks + g_FrameTicks;
            if (vars->farTicks > 0x14) {           // out of sight for 20 frames
                Obj_Delete(obj->id);
                return 1;
            }
        }
        if (vars->glows.type != SFXGLOW_NONE)
            Sfx_AnimateGlows(&vars->glows, vars->inst, *(f32*)data);
        if (g_AudioDataStatic == 0)
            Ai_DeleteIfOwned(vars->ai);
        break;
    }
    case MSG_DRAW: {
        DrawMsgArgs* args = data;
        PowerGen_PoseNode(vars->bottom, vars->bottomInfo, 0, vars->bottomAngle);
        PowerGen_PoseNode(vars->middle, vars->middleInfo, 0, vars->middleAngle);
        PowerGen_PoseNode(vars->top, vars->topInfo, 1, vars->lift * 2.0f);
        for (s32 i = 0; i < PGEN_PLATES; i++) {
            if (vars->plateHealth[i] > 0)
                PowerGen_PoseNode(vars->plate[i], vars->plateInfo[i], 0, vars->plateAngle);
        }
        Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame, vars->scale);
        if (Model_Draw(args->view, vars->inst, &vars->body.frame, vars->radius) != 0 &&
            vars->glows.type != SFXGLOW_NONE)
            Sfx_DrawGlows(&vars->glows, vars->inst, data);
        Model_GetLocator(vars->inst, "03", 0, &vars->beamBody.frame, NULL, 0);
        vars->beamBody.frame.up.x = -vars->beamBody.frame.up.x;
        vars->beamBody.frame.up.y = -vars->beamBody.frame.up.y;
        vars->beamBody.frame.up.z = -vars->beamBody.frame.up.z;
        HalVec3 beam;                                       // the energy beam shrinks while the top lifts off
        beam.x = (1.0f - vars->lift) * vars->beamSize.x;
        beam.y = (1.0f - vars->lift) * vars->beamSize.y;
        beam.z = (1.0f - vars->lift) * vars->beamSize.z;
        if (beam.y > 0.0f) {
            Frame_ToMatrixScaled(&vars->beam->nodes[0].local, &vars->beamBody.frame, &beam);
            Model_Draw(args->view, vars->beam, &vars->beamBody.frame, vars->radius);
        }
        for (s32 i = 0; i < 2; i++) {                       // the flying parts draw themselves
            if (vars->flying[i] != 0xffff)
                msg_SendToList(vars->flying[i], 0xe, data);
        }
        if (vars->humOn != 0)
            snd3d_SetEmitter(&vars->hum, &vars->body.frame.pos, &vars->body.vel, 0x7f);
        break;
    }
    case MSG_HIT: {
        ObjHitMsg* hit = (ObjHitMsg*)data;
        bool alive = g_AudioDataStatic == 0 ? Ai_GetHealth(vars->ai) > 0 : true;
        if (alive) {
            Sfx_SpawnImpactByType(data);
            const char* part = hit->pos != NULL ? (const char*)((const WorldHit*)hit->pos)->part : NULL;
            if (part != NULL && part[0] == 'c' && part[1] == 'b' && part[2] == '_') {   // an armour plate "cb_trnsN"
                s32 i = part[7] - '1';
                if (vars->plateHealth[i] > 0) {
                    Obj_PlaySfx3D(&vars->body.frame.pos, 24.0f, 0.4f, 0x2a, 0x78, 0x3c);
                    vars->plateHealth[i] = vars->plateHealth[i] - (u16)hit->damage;
                    if (vars->plateHealth[i] <= 0) {      // the plate blows off
                        char locator[4] = {'c', 'b', (char)(i + '1'), 0};
                        ObjFrame at;
                        Model_GetLocator(vars->inst, locator, 0, &at, NULL, 0);
                        f32 scale = vars->scale;
                        Sfx_SpawnExplosionFlash(2, &at.pos, NULL, NULL, scale * 1.3f, scale * 1.9f, 0.8f, 0.6f);
                        Sfx_SpawnExplosionFlash(2, &at.pos, NULL, NULL, scale * 1.1f, scale * 2.0f, 0.8f, 0.5f);
                        Sfx_SpawnExplosionFlash(3, &at.pos, NULL, NULL, scale * 0.9f, scale * 2.2f, 0.8f, 0.45f);
                        Explosion_Spawn(&at.pos, scale * 4.0f);
                        Obj_PlaySfx3D(&vars->body.frame.pos, 24.0f, 0.6f, 0x23, 0x7d, 0x50);
                        if (vars->plateTarget[i] != 0xffff)
                            Obj_Delete(vars->plateTarget[i]);
                        vars->plateTarget[i] = 0xffff;
                        SfxDetachParams p;
                        SfxObj_InitDetachParams((f32*)&p);
                        p.life = 0.0f;
                        PowerGen_Detach(&p, obj, part);
                        vars->platesGone = vars->platesGone + 1;
                        if (vars->platesGone == 8) {          // all plates down: the top and the base break off
                            vars->state = PGEN_COLLAPSING;
                            SfxObj_InitDetachParams((f32*)&p);
                            p.offset.z = 0.0f;
                            p.offset.y = 0.0f;
                            p.offset.x = 0.0f;
                            p.vel.x = -0.5f;
                            p.vel.y = -2.8f;
                            p.vel.z = 0.5f;
                            p.gravity = 2.4f;
                            p.spin = 5.0f;
                            p.life = 2.5f;
                            vars->flying[0] = PowerGen_Detach(&p, obj, "maintrns");
                            p.vel.x = 0.2f;
                            p.vel.y = 0.2f;
                            p.vel.z = 0.9f;
                            p.gravity = 1.3f;
                            p.spin = 45.0f;
                            p.life = 3.4f;
                            vars->flying[1] = PowerGen_Detach(&p, obj, "base");
                            if (g_AudioDataStatic == 0) {
                                PowerGenActor* ac = vars->actor;
                                Node_Remove(vars->targetNode, obj);
                                Node_Remove(vars->sideNode, obj);
                                if (vars->radarNode != 0xffff)
                                    Node_Remove(vars->radarNode, obj);
                                List_Insert(g_ObjLists[10], obj);
                                Actor_ApplyEvent(&ac->base.destroyed);
                                Ai_CountMode1(obj);
                                Obj_SetFlag10(obj);
                            }
                            Obj_StopLoopSfxOf(&vars->humOn, &vars->hum);
                        }
                    }
                }
            } else {
                Obj_PlaySfx3D(&vars->body.frame.pos, 18.0f, 0.4f, 0x2a, 0x78, 0x3c);
            }
        }
        if ((u16)hit->sourceId != 0xffff)
            Obj_Delete((u16)hit->sourceId);
        break;
    }
    case 7:
        if (g_AudioDataStatic == 0)
            Ai_ForwardHit(obj, data);
        break;
    case 0xf: {                                             // a flying part reports its position
        SfxLanded* landed = data;
        for (s32 i = 0; i < 2; i++) {
            if (vars->flying[i] == landed->objId) {
                vars->landed[i] = vars->flying[i];
                vars->landedAt[i] = landed->pos;
                landed->objId = 0xffff;
                return 1;
            }
        }
        break;
    }
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x004A10E0, PowerGen_Handler);

// ---- Shield effect block (ShieldFx): hand decompiled, checked against the disassembly ----------

// 0x004A69E5: allocates the colour pointer list (for every mesh vertex of the model the pointers to the vertex colours
// that belong to it) and clears the four ripple slots. The model gets flags 0x9010008.
void __cdecl Shield_FxInit(ShieldFx* fx, ModelInst* inst)
{
    HalObject* mesh = inst->nodes[0].objects->source;
    fx->mesh = mesh;
    HalMesh* prims = mesh->prims;
    u32 **list = gsys_malloc((mesh->numVerts + prims->numPolys * 4) * sizeof *list, 0);
    fx->colors = list;
    if (list == NULL)
        Assert_Fail("ilist != NULL", kShieldFile, 0x71);
    for (u32 i = 0; i < mesh->numVerts; i++) {
        u32* rec = prims->polys;
        for (s32 n = prims->numPolys; n > 0; n--) {
            if ((rec[0] & 8) != 0 && (rec[0] & 0x10) != 0) {
                u16* idx = (u16*)((u8*)rec + ((rec[1] & 0xfc0000) >> 0x10));
                for (s32 j = 0; j < 4; j++) {
                    if (idx[j] == i)
                        *list++ = (u32*)((u8*)rec + j * 4 + ((rec[1] & 0x3f000) >> 10));
                }
            }
            rec = (u32*)((u8*)rec + ((rec[1] & 0x3f000000) >> 0x16));
        }
        *list++ = NULL;
    }
    for (s32 i = 0; i < SHIELD_RIPPLES; i++)
        fx->ripples[i].flags = 0;
    mesh->flags |= 0x9010008;
}
RE_HOOK(0x004A69E5, Shield_FxInit);

// 0x004A6B8A: recolours the model: for every vertex the colours of the active ripples are summed up (each ripple weighs
// by how far the vertex normal lies past the ripple's threshold) and written to
// every colour slot of the vertex.
void __cdecl Shield_FxDraw(ShieldFx* fx)
{
    HalObject* mesh = fx->mesh;
    const s16* normal = mesh->verts;     // (the shield is a sphere)
    u32 **list = fx->colors;
    for (s32 n = mesh->numVerts; n > 0; n--, normal += 4, list++) {
        f32 r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
        ShieldRipple* rip = fx->ripples;
        for (s32 k = 0; k < SHIELD_RIPPLES; k++, rip++) {
            u16 flags = rip->flags;
            if (flags == 0)
                continue;
            s16* dir = rip->dir;
            f32 d;
            if (flags & RIPPLE_POINT) {
                d = (f32)crt_sqrt((double)(normal[0] * normal[0] + normal[2] * normal[2]));
                if (d > 0.0f)
                    d = (f32)(dir[0] * normal[0] + dir[2] * normal[2]) * 256.0f / d;
            } else if (flags & RIPPLE_BAND) {
                if (normal[1] < dir[1])
                    d = (256.0f - (f32)(dir[1] - normal[1])) * 256.0f;
                else
                    d = (256.0f - (f32)(normal[1] - dir[1])) * 256.0f;
            } else {
                d = (f32)(dir[0] * normal[0] + dir[1] * normal[1] + dir[2] * normal[2]);
            }
            d = d - rip->threshold;
            if (d <= 0.0f)
                continue;
            d = d / (65536.0f - rip->threshold);
            r = (f32)((double)rip->color[0] + rip->delta[0] * d + r);
            g = (f32)((double)rip->color[1] + rip->delta[1] * d + g);
            b = (f32)((double)rip->color[2] + rip->delta[2] * d + b);
            a = (f32)((double)rip->color[3] + rip->delta[3] * d + a);
        }
        r = r < 0.0f ? 0.0f : (r > 255.0f ? 255.0f : r);
        g = g < 0.0f ? 0.0f : (g > 255.0f ? 255.0f : g);
        b = b < 0.0f ? 0.0f : (b > 255.0f ? 255.0f : b);
        a = a < 0.0f ? 0.0f : (a > 255.0f ? 255.0f : a);
        u32 color = ((u32)(s32)a << 24) | ((u32)(s32)b << 16) | ((u32)(s32)g << 8) | (u32)(s32)r;
        for (; *list != NULL; list++)
            **list = color;
    }
    mesh->flags |= 0x20;
    mesh->flags &= 0xfffffe7f;
}
RE_HOOK(0x004A6B8A, Shield_FxDraw);

// 0x004A6FBE: ages the ripples (age += rate * dt). While a ripple is young its direction turns by the spin rates and the
// fade amplitude follows sin(pi * age); at age 1 the slot is released.
void __cdecl Shield_FxUpdate(ShieldFx* fx, f32 dt)
{
    ShieldRipple* rip = fx->ripples;
    for (s32 k = 0; k < SHIELD_RIPPLES; k++, rip++) {
        if (rip->flags == 0)
            continue;
        rip->age = rip->rate * dt + rip->age;
        if (rip->age < 1.0f) {
            HalMatrix m;
            hal_MtxSetRotX(&m, rip->spin.x * dt);
            if (rip->spin.y != 0.0f)
                hal_MtxRotateY(&m, rip->spin.y * dt);
            if (rip->spin.z != 0.0f)
                hal_MtxRotateZ(&m, rip->spin.z * dt);
            s16* dir = rip->dir;
            HalVec3 in = {(f32)dir[0], (f32)dir[1], (f32)dir[2]};
            HalVec3 out;
            hal_MtxRotateVector(&m, &in, &out);
            f32 len = (f32)(crt_sqrt((double)(out.x * out.x + out.y * out.y + out.z * out.z)) / 256.0);
            if (len > 0.0f) {
                dir[0] = (s16)(s32)(out.x / len);
                dir[1] = (s16)(s32)(out.y / len);
                dir[2] = (s16)(s32)(out.z / len);
            }
            rip->delta[3] = (f32)(crt_sin((double)(rip->age * 3.14159274f)) * (double)rip->fade);
        } else {
            rip->flags = 0;
        }
    }
}
RE_HOOK(0x004A6FBE, Shield_FxUpdate);

// 0x004A71D8: starts a ripple in a free slot. `colors` is a table of colour pairs (8 bytes: start rgba, end rgba), one
// of `count` pairs is chosen at random. Original bug: the random direction is written three times to the same s16
// instead of x, y, z, so y and z keep their old values; the callers overwrite the direction afterwards anyway
// (except the 4 band ripples that only use y, which stays stale).
void __cdecl Shield_FxStartRipple(ShieldRipple* rip, const u8* colors, s32 count)
{
    HalMatrix m;
    hal_MtxSetRotY(&m, (f32)crt_rand());
    colors += (crt_rand() % count) * 8;
    rip->dir[0] = (s16)(s32)(m.m[0] * 256.0f);
    rip->dir[0] = (s16)(s32)(m.m[3] * 256.0f);
    rip->dir[0] = (s16)(s32)(m.m[6] * 256.0f);
    rip->color[0] = colors[0];
    rip->color[1] = colors[1];
    rip->color[2] = colors[2];
    rip->color[3] = 0;
    rip->delta[0] = (f32)(colors[4] - colors[0]);
    rip->delta[1] = (f32)(colors[5] - colors[1]);
    rip->delta[2] = (f32)(colors[6] - colors[2]);
    rip->delta[3] = 255.0f;
    rip->threshold = 0.0f;
    rip->flags = RIPPLE_ACTIVE;
    rip->spin.x = 0.0f;
    rip->spin.y = 0.0f;
    rip->spin.z = 0.0f;
    rip->age = 0.0f;
    rip->rate = 1.0f;
    rip->fade = 128.0f;
}
RE_HOOK(0x004A71D8, Shield_FxStartRipple);

// Message 5 (hit) of both shield handlers: flash and sound at the impact, then a ripple that runs away from the hit.
// `hit` is the ObjHitMsg; the ripple (if requested) is started toward the impact direction in model space.
static inline void Shield_OnHit(ShieldVars* vars, ObjHitMsg* hit, bool ripple)
{
    ModelInst* inst = vars->inst;
    if (hit->type != 7 && hit->pos != NULL) {
        s32 palIdx = 0xc;
        const u8* color;
        switch (hit->type) {
        case 0: case 1: case 3: case 5: case 6: color = ((const u8*)(RE_ADDR(0x005FEBF8))); break;
        case 2: case 4: color = ((const u8*)(RE_ADDR(0x005FEBFC))); palIdx = 0xe; break;
        default: color = NULL; break;
        }
        Fireball_SpawnEx((HalVec3*)hit->pos, 0.2f, 1.4f, color);
        sndAddEmitter(NULL, &vars->body.frame.pos, &vars->body.vel, 16.0f, 0.8f, 0, 0xc,
                      0x7f, 0x50);
        if (ripple) {
            ShieldRipple* rip = Shield_FxFindFreeRipple(&vars->fx);
            if (rip != NULL) {
                HalMatrix inv;
                HalVec3 dir;
                hal_MtxInverse(&inv, &inst->nodes[0].local);
                hal_MtxRotateVector(&inv, &((WorldHit*)hit->pos)->normal, &dir);
                hal_VecNormalize(&dir);
                Shield_FxStartRipple(rip, (u8*)g_ShieldPalette + palIdx * 4, 1);
                rip->threshold = 60000.0f;
                rip->dir[0] = (s16)(s32)(dir.x * -256.0f);
                rip->dir[1] = (s16)(s32)(dir.y * -256.0f);
                rip->dir[2] = (s16)(s32)(dir.z * -256.0f);
            }
        }
    }
    if (hit->sourceId != -1)
        Obj_Delete((u16)hit->sourceId);
}

// Links the model at the head of the view's node list (data: DrawMsgArgs).
static inline void Shield_LinkDraw(ModelInst* inst, void* data)
{
    HalView* view = ((DrawMsgArgs*)data)->view;
    inst->drawNext = view->root;
    if (inst->drawNext != NULL)
        ((ModelNode*)inst->drawNext)->drawPrev = &inst->drawNext;
    inst->drawPrev = NULL;
    view->root = (HalNode*)&inst->drawNext;
}

// 0x004A7327: shield effect object that is attached to another object (data: ShieldFxParams). Always returns 1.
s32 __cdecl Shield_FxHandler(GameObj* obj, s16 msg, void* data)
{
    ShieldVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        ShieldFxParams* d = data;
        vars = gsys_malloc(sizeof *vars, 0);
        obj->mem = vars;
        if (vars == NULL)
            Assert_Fail("shield != NULL", kShieldFile, 0x28c);
        obj->frame = &vars->body.frame;
        vars->body = d->body;
        vars->state = SHIELD_UP;
        vars->inst = Model_CreateInst(d->model);
        obj->inst = vars->inst;
        if (vars->inst == NULL)
            Assert_Fail("shield->inst != NULL", kShieldFile, 0x294);
        Shield_FxInit(&vars->fx, vars->inst);
        ModelDef* def = vars->inst->def;
        def->shapes = NULL;
        f32 inv = 1.0f / def->radius;
        vars->scale.x = inv * d->scale.x;
        vars->scale.y = inv * d->scale.y;
        vars->scale.z = inv * d->scale.z;
        f32 big = vars->scale.x;
        if (vars->scale.y > big)
            big = vars->scale.y;
        if (vars->scale.z > big)
            big = vars->scale.z;
        vars->radius = def->sphereScale * big;
        List_Insert(g_ObjLists[6], obj);
        List_Insert(g_ObjLists[14], obj);
        vars->parent = d->parent;
        ObjFrame* parent = Obj_GetFrame(d->parent);
        HalMatrix pm, pinv;
        Frame_ToMatrix(&pm, parent, 1.0f);
        pm.t.x = 0.0f;
        pm.t.y = 0.0f;
        pm.t.z = 0.0f;
        hal_MtxInverse(&pinv, &pm);
        HalVec3 rel = {vars->body.frame.pos.x - parent->pos.x, vars->body.frame.pos.y - parent->pos.y,
                       vars->body.frame.pos.z - parent->pos.z};
        ObjFrame local;
        hal_MtxTransformPoint(&pinv, &rel, &local.pos);
        hal_MtxTransformPoint(&pinv, &vars->body.frame.fwd, &local.fwd);
        hal_MtxTransformPoint(&pinv, &vars->body.frame.up, &local.up);
        Frame_ToMatrix(&vars->attach, &local, 1.0f);
        break;
    }
    case MSG_DESTROY:
        Shield_FxFree(&vars->fx);
        Model_FreeInst(vars->inst);
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        ObjFrame* parent = Obj_GetFrame(vars->parent);
        HalMatrix pm, world;
        Frame_ToMatrix(&pm, parent, 1.0f);
        hal_MtxMul(&pm, &vars->attach, &world);
        Frame_FromMatrix(&vars->body.frame, &world);
        vars->body.vel = ((ObjBody*)parent)->vel;
        Shield_FxUpdate(&vars->fx, dt);
        break;
    }
    case MSG_DRAW: {
        s32 i;
        for (i = 0; i < SHIELD_RIPPLES; i++) {
            if (vars->fx.ripples[i].flags != 0)
                break;
        }
        if (i >= SHIELD_RIPPLES)
            break;
        ModelInst* inst = vars->inst;
        if (Model_IsVisible(((DrawMsgArgs*)data)->view, inst, &vars->body.frame, vars->radius)) {
            Frame_ToMatrixScaled(&inst->nodes[0].local, &vars->body.frame,
                                 &vars->scale);
            Shield_FxDraw(&vars->fx);
            Shield_LinkDraw(inst, data);
        }
        break;
    }
    case MSG_HIT:
        Shield_OnHit(vars, data, true);
        break;
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x004A7327, Shield_FxHandler);

// 0x004A6020: shield generator field. States: 0 intact (random ripples), 1 collapse triggered (a ripple
// band runs down), 2 band running, 3 fading until the last ripple is gone, then the object deletes itself.
s32 __cdecl Shield_Handler(GameObj* obj, s16 msg, void* data)
{
    ShieldVars* vars = obj->mem;
    switch ((u16)msg) {
    case MSG_CREATE: {
        ShieldActor* a = data;
        vars = gsys_malloc(sizeof *vars, 0);
        obj->mem = vars;
        if (vars == NULL)
            Assert_Fail("shield != NULL", kShieldFile, 0x152);
        obj->frame = &vars->body.frame;
        vars->actor = a;
        vars->body.frame.pos.x = a->hdr.pos.x;
        vars->body.frame.pos.y = a->hdr.pos.y;
        vars->body.frame.pos.z = a->hdr.pos.z;
        vars->body.frame.up.x = 0.0f;
        vars->body.frame.up.y = 1.0f;
        vars->body.frame.up.z = 0.0f;
        vars->body.frame.fwd.x = 0.0f;
        vars->body.frame.fwd.y = 0.0f;
        vars->body.frame.fwd.z = 1.0f;
        vars->body.vel.z = 0.0f;
        vars->body.vel.y = 0.0f;
        vars->body.vel.x = 0.0f;
        vars->farTicks = 0;
        vars->state = SHIELD_UP;
        vars->inst = Model_CreateInst("shield");
        obj->inst = vars->inst;
        if (vars->inst == NULL)
            Assert_Fail("shield->inst != NULL", kShieldFile, 0x165);
        Shield_FxInit(&vars->fx, vars->inst);
        ModelDef* def = vars->inst->def;
        def->shapes = NULL;
        def->radiusSq = 1.0f;
        def->center.z = 0.0f;
        def->center.y = 0.0f;
        def->center.x = 0.0f;
        ShieldRipple* rip = Shield_FxFindFreeRipple(&vars->fx);
        Shield_FxStartRipple(rip, (u8*)g_ShieldPalette + 0x18, 1);
        rip->threshold = 40000.0f;
        rip->dir[0] = 0x100;
        rip->dir[2] = 0;
        rip->dir[1] = 0;
        rip->spin.z = 180.0f;
        rip->spin.y = 0.0f;
        rip->spin.x = 0.0f;
        rip->flags |= RIPPLE_BAND;
        rip->rate = 0.0f;
        rip->age = 0.5f;
        vars->timer = 0.0f;
        vars->scale.x = (1.0f / def->radius) * a->scale.x;
        vars->radius = def->sphereScale * a->scale.x;
        Frame_ToMatrix(&vars->inst->nodes[0].local, &vars->body.frame,
                       vars->scale.x);
        List_Insert(g_ObjLists[6], obj);
        List_Insert(g_ObjLists[14], obj);
        break;
    }
    case MSG_DESTROY:
        Shield_FxFree(&vars->fx);
        vars->actor->hdr.objId = 0xffff;
        if (vars->state == SHIELD_UP)
            Map_AllocNode(vars->actor, (ObjFrame*)&vars->actor->hdr.pos);
        Model_FreeInst(vars->inst);
        break;
    case MSG_UPDATE: {
        f32 dt = *(f32*)data;
        ShieldActor* a = vars->actor;
        s32 i;
        u8 state = vars->state;
        if (state == SHIELD_UP) {
            if (a->removeWhenFar != 0) {
                if (L3d_IsNearViewer(&vars->body.frame.pos) != 0) {
                    vars->farTicks = 0;
                } else {
                    vars->farTicks = (u16)vars->farTicks + g_FrameTicks;
                    if (vars->farTicks > 0x14) {
                        Obj_Delete(obj->id);
                        return 1;
                    }
                }
            }
            if (a->flag != 0 && g_GameFlags[a->flag] == a->flagValue)
                vars->state = SHIELD_HIT;
            if (a->counter != 0 && g_GameCounters[a->counter] >= a->counterValue)
                vars->state = SHIELD_HIT;
            vars->timer = vars->timer - dt;
            if (vars->timer < 0.0f) {
                ShieldRipple* rip = Shield_FxFindFreeRipple(&vars->fx);
                if (rip != NULL) {
                    Shield_FxStartRipple(rip, g_ShieldPalette, 3);
                    rip->threshold = 40000.0f;
                    rip->spin.y = (f32)(0xb4 - crt_rand() % 0x168);
                    if (crt_fabs(rip->spin.y) < 90.0)
                        rip->spin.y = rip->spin.y + (rip->spin.y < 0.0f ? -90.0f : 90.0f);
                    rip->flags |= RIPPLE_POINT;
                    vars->timer = (f32)(crt_rand() & 0xff) * 1.0f / 255.0f + 1.0f;
                }
            }
        } else if (state == SHIELD_HIT) {
            for (i = 0; i < SHIELD_RIPPLES; i++) {
                if (vars->fx.ripples[i].flags != 0 && vars->fx.ripples[i].rate == 0.0f)
                    vars->fx.ripples[i].rate = 1.0f;
            }
            ShieldRipple* rip = Shield_FxFindFreeRipple(&vars->fx);
            if (rip != NULL) {
                Shield_FxStartRipple(rip, (u8*)g_ShieldPalette + 0x18, 1);
                rip->dir[2] = 0;
                rip->dir[0] = 0;
                rip->dir[1] = -256;
                rip->fade = 255.0f;
                rip->flags |= RIPPLE_BAND;
                rip->threshold = 50000.0f;
                rip->age = 0.5f;
                rip->rate = 0.0f;
                vars->timer = 1.0f;
                vars->state = SHIELD_SINKING;
            }
        } else if (state == SHIELD_SINKING) {
            for (i = 0; i < SHIELD_RIPPLES; i++) {
                if (vars->fx.ripples[i].flags != 0 && vars->fx.ripples[i].dir[1] == -256) {
                    vars->fx.ripples[i].threshold = vars->timer * 50000.0f;
                    break;
                }
            }
            vars->timer = vars->timer - dt;
            if (vars->timer < -1.0f) {
                // Original quirk: when no ripple matched, i == 4 and this writes past the ripples, into `attach`
                // (which only Shield_FxHandler uses).
                if (i < SHIELD_RIPPLES)
                    vars->fx.ripples[i].rate = 0.5f;
                else
                    vars->attach.m[7] = 0.5f;
                vars->state = SHIELD_FADING;
            }
        } else {
            for (i = 0; i < SHIELD_RIPPLES; i++) {
                if (vars->fx.ripples[i].flags != 0)
                    break;
            }
            if (i >= SHIELD_RIPPLES) {
                Obj_Delete(obj->id);
                return 1;
            }
        }
        Shield_FxUpdate(&vars->fx, dt);
        break;
    }
    case MSG_DRAW: {
        ModelInst* inst = vars->inst;
        if (Model_IsVisible(((DrawMsgArgs*)data)->view, inst, &vars->body.frame, vars->radius)) {
            Shield_FxDraw(&vars->fx);
            Shield_LinkDraw(inst, data);
        }
        break;
    }
    case MSG_HIT:
        Shield_OnHit(vars, data, vars->state == SHIELD_UP);
        break;
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x004A6020, Shield_Handler);
