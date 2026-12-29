// Wing-tip trails and the engine speed glow (src/craft/trails.c). Decompiled from ROGUE SQUADRON.EXE v1.0.
// Wing trails (TRAILF_WING) follow the S-foil state that the craft Control code sets with Craft_SetSFoil;
// boost trails (TRAILF_BOOST) follow the speed or boost button. The glow meshes glw_a / glw_b are
// scaled about their centres by speed and tilted by the craft's bank (Trails_UpdateGlow).
#include "craft/trails.h"
#include "weapons/weapons.h"
#include "main/sfx.h"
#include "craft/mod_ships.h"
RE_VAR_DEF(0x00707FE0, 0x8, ModelNamedObj*[2], g_TrailGlowEntry);
RE_VAR_DEF(0x007080E0, 0x18, TrailSet[1], trail);
RE_VAR_DEF(0x00707FF4, 0x40, TrailGlowVert*[TRAIL_GLOW_QUADS][4], g_TrailGlowVerts);

static const char k_trailsFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\trails.c";

#define g_TrailColoursA   RE_ARRAY(0x005E9F80, u32)   // wing trails, sfoilSet 1, by colour index
#define g_TrailColoursB   RE_ARRAY(0x005E9F90, u32)   // wing trails, sfoilSet 2
#define g_TrailBoostColour ((void*)RE_ADDR(0x005E9F78))
#define g_TrailWorldUp    RE_GLOBAL(0x005EA0E8, HalVec3)   // (0, 1, 0)

ModelNamedObj* __cdecl Model_FindNamed2C(ModelInst* inst, char* name);   // src/main/object.c

// Delete every trail object of list `which` (0 wing, 1 boost).
static void Trails_DeleteList(TrailSet* t, u8 which)
{
    for (u8 i = 0; i < t->params->count; i++) {
        if (t->loc[which][i] != NODE_NIL) {
            Obj_Delete(t->loc[which][i]);
            t->loc[which][i] = NODE_NIL;
        }
    }
}

// 0x0041e640: delete every trail of the player (wing and boost); the wing state goes idle.
void __cdecl Trails_KillAll(u8 player)
{
    TrailSet* t = &trail[player];
    t->state = TRAILST_IDLE;
    for (u8 k = 0; k < 2; k++)
        Trails_DeleteList(t, k);
}
RE_HOOK(0x0041E640, Trails_KillAll);

// 0x0041e749: as Trails_KillAll, but the wing trails stay off until Trails_Reset (craft dying).
void __cdecl Trails_KillPlayer(u8 player)
{
    TrailSet* t = &trail[player];
    t->state = TRAILST_OFF;
    for (u8 k = 0; k < 2; k++)
        Trails_DeleteList(t, k);
}
RE_HOOK(0x0041E749, Trails_KillPlayer);

// 0x0041e852
void __cdecl Trails_Reset(u8 player)
{
    Trails_KillAll(player);
    TrailSet* t = &trail[player];
    t->state = TRAILST_IDLE;
    t->boostOn = 0;
    t->sfoilSet = 0;
    t->sfoil = 0;
    Trails_Clear(t->cv);
}
RE_HOOK(0x0041E852, Trails_Reset);

// 0x0041e8c9: restart the glow at scale 1.
void __cdecl Trails_Clear(CraftVars* cv)
{
    g_TrailPrevSpeed = cv->speed;
    g_TrailGlowScale = 1.0f;
}
RE_HOOK(0x0041E8C9, Trails_Clear);

// 0x0041e8e7
void __cdecl Trails_Create(CraftVars* cv, u8 tn, const TrailParams* params)
{
    TrailSet* t = &trail[tn];
    t->params = params;
    t->cv = cv;
    if (params->count != 0) {
        t->loc[0] = (u16*)gsys_malloc(params->count * 2, 0);
        t->loc[1] = (u16*)gsys_malloc(params->count * 2, 0);
        if (t->loc[0] == NULL)
            Assert_Fail("trail[tn].loc[0]!=NULL", k_trailsFile, 0x1a2);
        if (t->loc[1] == NULL)
            Assert_Fail("trail[tn].loc[1]!=NULL", k_trailsFile, 0x1a3);
        for (u8 k = 0; k < 2; k++)
            for (u8 i = 0; i < t->params->count; i++)
                t->loc[k][i] = NODE_NIL;
        Trails_Reset(tn);
    }
    Trails_SetupGlow(cv);
}
RE_HOOK(0x0041E8E7, Trails_Create);

// 0x0041ea5a: find the glow meshes of the craft and remember the rest position and centre of each
// quad. A-wing (type 0): glw_a and glw_b; types 1, 2, 3 and 7: glw_a; others: none.
void __cdecl Trails_SetupGlow(CraftVars* cv)
{
    switch (cv->craftType) {
    case CRAFT_XWING:
        g_TrailGlowEntry[0] = Model_FindNamed2C(cv->inst, (char*)"glw_a");
        g_TrailGlowEntry[1] = Model_FindNamed2C(cv->inst, (char*)"glw_b");
        g_TrailGlowCount = 2;
        break;
    case CRAFT_YWING: case CRAFT_AWING: case CRAFT_VWING: case CRAFT_T16:
        g_TrailGlowEntry[0] = Model_FindNamed2C(cv->inst, (char*)"glw_a");
        g_TrailGlowCount = 1;
        break;
    default:
        g_TrailGlowCount = 0;
        break;
    }
    g_TrailGlowQuads = 0;
    for (u8 g = 0; g < g_TrailGlowCount; g++) {
        HalObject* obj = g_TrailGlowEntry[g]->fn;
        obj->flags &= ~HALOBJ_CACHE;   // the vertices change every frame
        HalMesh* mesh = (HalMesh*)obj->prims;
        u32* poly = mesh->polys;
        TrailGlowVert* verts = (TrailGlowVert*)obj->verts;
        for (u32 p = 0; p < ((HalMesh*)obj->prims)->numPolys; p++) {
            u16* idx = (u16*)(poly + ((poly[1] & 0xfc0000) >> 18));
            u8 q = g_TrailGlowQuads;
            s32 sum[3] = {0, 0, 0};
            for (u32 v = 0; v < 4; v++) {
                g_TrailGlowVerts[q][v] = &verts[idx[v]];
                g_TrailGlowRest[q][v] = verts[idx[v]];
            }
            for (u32 c = 0; c < 3; c++) {
                for (u32 v = 0; v < 4; v++)
                    sum[c] += g_TrailGlowVerts[q][v]->pos[c];
                g_TrailGlowCenter[q][c] = (s16)((u32)sum[c] >> 2);   // shr: unsigned divide
            }
            poly += (poly[1] & 0x3f000000) >> 24;
            g_TrailGlowQuads++;
        }
    }
    Trails_Clear(cv);
}
RE_HOOK(0x0041EA5A, Trails_SetupGlow);

// 0x0041ee5a
void __cdecl Trails_Free(u8 player)
{
    TrailSet* t = &trail[player];
    if (t->params->count != 0) {
        Trails_KillAll(player);
        gsys_free(t->loc[0]);
        gsys_free(t->loc[1]);
    }
}
RE_HOOK(0x0041EE5A, Trails_Free);

// 0x0041eeb3: request wing state `state` (0 off; 1, 2 pick the trail colours). A nonzero time
// drops it back to 0 after that many seconds.
void __cdecl Craft_SetSFoil(u8 player, u8 state, f32 time)
{
    trail[player].sfoilSet = state;
    trail[player].sfoilTime = time;
}
RE_HOOK(0x0041EEB3, Craft_SetSFoil);

// 0x0041eee1: the wing state the current trails were made with.
u8 __cdecl Craft_GetSFoil(u8 player)
{
    return trail[player].sfoil;
}
RE_HOOK(0x0041EEE1, Craft_GetSFoil);

// 0x0041eef7
f32 __cdecl Craft_GetSFoilTime(u8 player)
{
    return trail[player].sfoilTime;
}
RE_HOOK(0x0041EEF7, Craft_GetSFoilTime);

// 0x0041ef0d: once per frame from the craft Update.
void __cdecl Craft_UpdateTrails(u8 player, f32 dt)
{
    u32 level = g_CurrentLevelId;
    u8 enabled = (level == LEVEL_JADE_MOON || level == LEVEL_BONUS_2) ? 0 : 1;   // no trails on these two levels
    TrailSet* t = &trail[player];

    if (t->params->count != 0) {
        const TrailDef* defs = Trail_Defs(t->params);
        switch (t->state) {
        case TRAILST_IDLE:
            if (t->sfoilSet == 0)
                break;
            for (u8 i = 0; i < t->params->count; i++) {
                const TrailDef* d = &defs[i];
                if ((d->flags & TRAILF_WING) == 0)
                    continue;
                // On levels 5 and 0x11 only trails with a colour index are made.
                if (!enabled && (d->flags & 0xf0) == 0)
                    continue;
                if (t->sfoilSet == 1)
                    t->loc[0][i] = (u16)Sfx_CreateTrailAtNode(t->cv->objId, d->width * 0.0035f,
                                                              (u8)(s32)(d->life * 6.0f), (char*)RE_IMAGE_PTR(d->node), d->sub,
                                                              &g_TrailColoursA[(d->flags & 0xf0) >> 4], 1);
                else
                    t->loc[0][i] = (u16)Sfx_CreateTrailAtNode(t->cv->objId, d->width * 0.0035f,
                                                              (u8)(s32)(d->life * 7.0f), (char*)RE_IMAGE_PTR(d->node), d->sub,
                                                              &g_TrailColoursB[(d->flags & 0xf0) >> 4], 1);
            }
            t->state = TRAILST_ON;
            t->sfoil = t->sfoilSet;
            break;
        case TRAILST_ON:
            // x87: a NaN time counts as 0 (hold), and a NaN after the subtraction as expired.
            if (t->sfoilTime < 0.0f || t->sfoilTime > 0.0f) {
                t->sfoilTime -= dt;
                if (!(t->sfoilTime > 0.0f)) {
                    t->sfoilSet = 0;
                    goto kill;
                }
            }
            if (t->sfoilSet == t->sfoil)
                break;
        kill:
            for (u8 i = 0; i < t->params->count; i++) {
                if ((defs[i].flags & TRAILF_WING) != 0 && t->loc[0][i] != NODE_NIL) {
                    Sfx_KillTrail((s16)t->loc[0][i]);
                    t->loc[0][i] = NODE_NIL;
                }
            }
            t->sfoil = 0;
            t->state = TRAILST_IDLE;
            break;
        default:
            break;
        }

        if (enabled) {
            u8 boost;
            CraftVars* cv = t->cv;
            switch (cv->craftType) {
            case CRAFT_XWING: boost = Craft_IsBoosting(0) == 0; break;   // as written: set while NOT boosting
            case CRAFT_AWING: boost = cv->speed > 4.5f; break;
            case CRAFT_VWING: boost = cv->speed > 3.6000001f; break;
            case CRAFT_T16: boost = cv->speed > 3.8999999f; break;
#ifndef RE_V10
            case CRAFT_NABOO:
                boost = cv->speed > 4.8f;
#ifdef RE_ENHANCEMENTS
                if (modship_Flown(CRAFT_NABOO)) {       // this too is 60 % of the way from cruise to top speed
                    const ScaledThrottle* k = tie_Variant()->throttle;
                    boost = cv->speed > k->cruise + 0.6f * (k->maxSpeed - k->cruise);
                }
#endif
                break;
#endif
#ifdef RE_ENHANCEMENTS
            case CRAFT_TIE: boost = cv->boostTimer > 6.0f; break;      // Tie_Burst
#endif
            default: boost = 0; break;
            }
            if (boost) {
                if (!t->boostOn) {
                    for (u8 i = 0; i < t->params->count; i++) {
                        const TrailDef* d = &Trail_Defs(t->params)[i];
                        if ((d->flags & TRAILF_BOOST) != 0)
                            t->loc[1][i] = (u16)Sfx_CreateTrailAtNode(t->cv->objId, d->width * 0.008f,
                                                                      (u8)(s32)(d->life * 3.0f), (char*)RE_IMAGE_PTR(d->node),
                                                                      d->sub, g_TrailBoostColour, 1);
                    }
                    t->boostOn = 1;
                }
            } else if (t->boostOn) {
                for (u8 i = 0; i < t->params->count; i++) {
                    if ((Trail_Defs(t->params)[i].flags & TRAILF_BOOST) != 0 && t->loc[1][i] != NODE_NIL) {
                        Sfx_KillTrail((s16)t->loc[1][i]);
                        t->loc[1][i] = NODE_NIL;
                    }
                }
                t->boostOn = 0;
            }
        }
    }
    Trails_UpdateGlow(t->cv, dt);
}
RE_HOOK(0x0041EF0D, Craft_UpdateTrails);

// 0x0041f617 (was Craft_TrailWidth): scale the glow quads with speed and acceleration, then turn
// them about their normal by dot(world up, craft up) * 90 degrees.
void __cdecl Trails_UpdateGlow(CraftVars* cv, f32 dt)
{
    if (g_TrailGlowQuads == 0)
        return;
    TrailGlowTuning* k = &g_TrailGlowTuning[cv->craftType];
    f32 base = (cv->speed - k->minSpeed) * k->scaleRange / (k->maxSpeed - k->minSpeed) + k->baseScale;
    f32 target;
    if (!(g_TrailPrevSpeed >= cv->speed)) {   // speeding up (x87: also when unordered)
        f32 accel = (cv->speed - g_TrailPrevSpeed) / dt;
        if (accel > k->maxAccel)
            accel = k->maxAccel;
        target = k->accelGain / k->maxAccel * accel + base;
    } else if (g_TrailPrevSpeed > cv->speed) {
        f32 decel = (g_TrailPrevSpeed - cv->speed) / dt;
        if (decel > k->maxAccel)
            decel = k->maxAccel;
        target = base - k->decelGain / k->maxAccel * decel;
    } else {
        target = base;
    }
    if (target > g_TrailGlowScale) {
        g_TrailGlowScale = k->growRate * dt + g_TrailGlowScale;
        if (g_TrailGlowScale > target)
            g_TrailGlowScale = target;
    } else {
        g_TrailGlowScale = g_TrailGlowScale - k->shrinkRate * dt;
        if (!(g_TrailGlowScale >= target))
            g_TrailGlowScale = target;
    }
    f32 scale = !(g_TrailGlowScale >= 2.2f) ? g_TrailGlowScale : 2.2f;

    for (u32 q = 0; q < g_TrailGlowQuads; q++) {
        s16* c = g_TrailGlowCenter[q];
        HalVec3 off[4];
        for (u32 v = 0; v < 4; v++) {
            off[v].x = (f32)(g_TrailGlowRest[q][v].pos[0] - c[0]) * scale;
            off[v].y = (f32)(g_TrailGlowRest[q][v].pos[1] - c[1]) * scale;
            off[v].z = (f32)(g_TrailGlowRest[q][v].pos[2] - c[2]) * scale;
        }
        f32 angle = hal_VecDot(&g_TrailWorldUp, &cv->body.frame.up) * 90.0f;
        HalVec3 tmp;
        HalQuat rot;
        hal_VecCross(&tmp, &off[0], &off[1]);
        hal_QuatFromAxisAngle(&rot, &tmp, angle);
        for (u32 v = 0; v < 4; v++) {
            hal_QuatRotateVector(&rot, &off[v], &tmp);
            g_TrailGlowVerts[q][v]->pos[0] = (s16)(c[0] + (u16)(s32)tmp.x);
            g_TrailGlowVerts[q][v]->pos[1] = (s16)(c[1] + (u16)(s32)tmp.y);
            g_TrailGlowVerts[q][v]->pos[2] = (s16)(c[2] + (u16)(s32)tmp.z);
        }
    }
    g_TrailPrevSpeed = cv->speed;
}
RE_HOOK(0x0041F617, Trails_UpdateGlow);
