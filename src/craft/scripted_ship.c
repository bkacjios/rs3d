// Not original: see scripted_ship.h.
#ifdef RE_ENHANCEMENTS
#include "craft/scripted_ship.h"
#include "craft/craft_anim.h"
#include "craft/craft_tuning.h"
#include "main/camera.h"
#include "main/object.h"
#include "main/sim.h"
#ifdef RE_STANDALONE
#include "re/mods.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ModelNamedObj* __cdecl Model_FindNamed2C(ModelInst* inst, char* name);     // main/object.c

static const ModelInst* s_posed;        // the last one that OnHangar posed

static ShipState State(const ModShip* m, f32 speed)
{
    const ScaledThrottle* k = &m->throttle;
    return (ShipState){.speed = speed, .speedMin = k->minSpeed, .speedCruise = k->cruise, .speedMax = k->maxSpeed, .shields = 1.0f,
        .bottom = m->below};
}

static void NoPart(const ModShip* m, const char* name)
{
#ifdef RE_STANDALONE
    char text[80];
    snprintf(text, sizeof text, "ship.lua: the model has no part %s", name);
    mods_Problem(m->file, text);            // each text once
#endif
}

void scripted_TurnParts(const ModShip* m, ModelInst* inst, const ShipPose* p)
{
    for (u32 i = 0; i < p->numParts; i++) {
        void* found = NULL;
        void* node = Model_FindNode(inst, p->parts[i].name, &found);
        if (node == NULL) {
            if (m != NULL)
                NoPart(m, p->parts[i].name);
            continue;
        }
        NodeAnimInfo* info = found;
        HalMatrix* mtx = NodeAnim_Matrix(node);
        NodeAnim_Begin(mtx, info);
        hal_MtxRotateX(mtx, p->parts[i].x);
        if (p->parts[i].y != 0.0f)
            hal_MtxRotateY(mtx, p->parts[i].y);
        if (p->parts[i].z != 0.0f)
            hal_MtxRotateZ(mtx, p->parts[i].z);
        NodeAnim_Rest(mtx, info);
        NodeAnim_End(mtx, info);
    }
}

// How far the engines burn, 0..1: the halos grow and the flames get longer. They are the model's objects eng_a and eng_b, of quads; the
// first two corners of a flame's are at the engine, the others are its tip.
void scripted_SetThrust(EngineRest rests[2], ModelInst* inst, f32 thrust)
{
    static u32 noise = 1;
    if (thrust < 0.0f)
        return;
    for (u32 k = 0; k < 2; k++) {
        ModelNamedObj* named = Model_FindNamed2C(inst, (char*)(k == 0 ? "eng_a" : "eng_b"));
        if (named == NULL)
            continue;
        HalObject* obj = named->fn;
        s16* v = (s16*)obj->verts;
        EngineRest* r = &rests[k];
        if (r->v == NULL) {             // nothing else changes them, so the first time they are still what the file has
            r->v = malloc(obj->numVerts * 4 * sizeof *r->v);
            if (r->v == NULL)
                return;
            memcpy(r->v, v, obj->numVerts * 4 * sizeof *r->v);
            r->count = obj->numVerts;
        }
        const s16* rest = r->v;
        obj->flags &= ~HALOBJ_CACHE;    // the vertices change every frame
        for (u32 q = 0; q + 4 <= r->count && q + 4 <= obj->numVerts; q += 4) {
            noise = noise * 1103515245u + 12345u;
            const f32 flicker = 1.0f - (f32)(noise >> 16 & 0xff) / 255.0f * (k == 0 ? 0.08f : 0.16f);
            const f32 size = thrust <= 0.0f ? 0.0f : (k == 0 ? 0.6f + 0.4f * thrust : thrust) * flicker;
            for (u32 c = 0; c < 3; c++) {
                const f32 middle = (rest[q * 4 + c] + rest[(q + 2) * 4 + c]) * 0.5f;    // of the halo
                for (u32 i = 0; i < 4; i++) {
                    const f32 from = k == 0 ? middle : rest[(q + (i == 3 ? 0 : i == 2 ? 1 : i)) * 4 + c];   // the flame's root
                    v[(q + i) * 4 + c] = (s16)(from + (rest[(q + i) * 4 + c] - from) * size);
                }
            }
        }
    }
}

static void SetThrust(const ModShip* m, ModelInst* inst, f32 thrust)
{
    static EngineRest rests[MOD_SHIPS_MAX][2];
    scripted_SetThrust(rests[m - modship_Get(0)], inst, thrust);
}

void scripted_Begin(const ModShip* m) { shipscript_Begin(m->script); }

void scripted_Fly(CraftVars* cv, f32 dt)
{
    const ModShip* m = modship_Flown((u32)cv->craftType);
    if (m == NULL || !shipscript_Works(m->script))
        return;
    ShipState st = State(m, cv->speed);
    ShipPose p;
    st.dt = dt;
    st.shields = cv->maxHealth > 0.0f && cv->health > 0.0f ? cv->health / cv->maxHealth : 0.0f;
    if (cv->statusFlags & CRAFTST_PLAYER) {
        st.pitch = -g_CtrlAxes[cv->player][0];      // axis 0 > 0: nose down
        if (g_PlayerCtrlFlags[cv->player] & CTRLF_INVERT_PITCH)
            st.pitch = -st.pitch;
        st.roll = g_CtrlAxes[cv->player][1];        // axis 1 > 0: right
    }
    shipscript_Call(m->script, SHIPCALL_FLY, &st, &p);
    scripted_TurnParts(m, cv->inst, &p);
}

bool scripted_Engines(const char* model, ModelInst* inst, f32 speed)
{
    const ModShip* m = modship_ByModel(model);
    if (m == NULL || !m->hasScript)
        return false;
    if (inst == s_posed) {              // in the hangar: OnHangar has said it all
        s_posed = NULL;
        return true;
    }
    const ShipState st = State(m, speed);
    ShipPose p;
    shipscript_Call(m->script, SHIPCALL_ENGINES, &st, &p);
    scripted_TurnParts(m, inst, &p);
    SetThrust(m, inst, p.thrust);
    return true;
}

void scripted_Hangar(const ModShip* m, ModelInst* inst, f32 t, f32 scale, f32 y, ShipPose* out)
{
    ShipState st = State(m, 0.0f);
    st.t = t;
    st.scale = scale;
    st.floor = 29.35f - y;
    shipscript_Call(m->script, SHIPCALL_HANGAR, &st, out);
    scripted_TurnParts(m, inst, out);
    SetThrust(m, inst, out->thrust);
    s_posed = inst;
}

const CameraDef* scripted_Cameras(const ModShip* m, const CameraDef* cameras)
{
    static CameraDef own[SHIP_CAMERAS];
    if (!shipscript_Works(m->script))
        return cameras;
    const ShipCamera* set = shipscript_Cameras(m->script);
    memcpy(own, cameras, sizeof own);
    for (u32 i = 0; i < SHIP_CAMERAS; i++) {
        f32* const to[6] = {&own[i].offset.x, &own[i].offset.y, &own[i].offset.z, &own[i].targetOffset.x, &own[i].targetOffset.y,
            &own[i].targetOffset.z};
        for (u32 k = 0; k < 6; k++)
            if (set[i].set & 1u << k)
                *to[k] = set[i].at[k];
        if (i >= 1 && i <= 4 && set[i].set) {
            // Start where the camera will settle. A chase camera must not start nearer to its point than the distance it keeps
            // (0.375): it would fly into the point instead of backing off. `pos` is in other units, see Camera_SetupForCraft.
            own[i].pos.x = own[i].offset.x * 0.046875f * 4.0f;
            own[i].pos.y = own[i].offset.y * 0.046875f * 4.0f;
            own[i].pos.z = (own[i].offset.z * 0.046875f - 0.6f) * 4.0f;
        }
    }
    return own;
}
#endif
