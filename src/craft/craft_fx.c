// Player craft damage feedback (src/craft/craft_fx.c per the funcmap, medium confidence;
// 0x00413e8e..0x00414510): hit sound, shield damage, pilot hit speech, kill, explosion rumble.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include "craft/craft_fn.h"
#include "craft/craft_fire.h"
#include "main/renderfx.h"   // BitmapRes


#define g_HitLines        RE_ARRAY(0x005E9350, s32)    // [6] pilot hit lines
#define g_HitLines15      RE_ARRAY(0x005E9368, s32)    // [6] the same for level 15's pilot
RE_VAR(0x00645F78, CraftVars *, g_RumbleCraft);  // CraftFx_ExplosionRumble listener
RE_VAR_DEF(0x00645F78, 0x4, CraftVars *, g_RumbleCraft);

// Level 15 has its own pilot: its speech ids replace the usual ones (0x28c is its "none").
static inline s32 Pilot_Line(s32 usual, s32 level15)
{
    return g_GameInfo.level != LEVEL_CALAMARI ? usual : level15;
}

// 0x00413e8e: hit sound (fx 0x1b) at the craft.
void __cdecl CraftFx_PlayHitSound(CraftVars* cv)
{
    sndAddEmitter(NULL, &cv->body.frame.pos, &cv->body.vel, 24.0f, 0.6f, 0, 0x1b, 0x7f, 0x5a);
}
RE_HOOK(0x00413E8E, CraftFx_PlayHitSound);

// Random 0 .. 63/64.
static inline f32 CraftFx_Rand64(void)
{
    return (f32)(crt_rand() & 0x3f) / 64.0f;
}

// 0x0041416d: pilot comment on a hit, at most every 5 s (g_WarningTimer) and on half of the
// hits: a random hit line other than the last one. The X-wing, Y-wing and Naboo pilots, while
// g_RegenEnabled is set, may instead say line 0x112 (above 25 % shields, 20 %), or a warning
// pair (10 %), or line 0x102 (10 % of the rest). Quirk: in that case the plain hit line is not
// remembered as the last line.
void __cdecl CraftFx_DamageSpeech(CraftVars* cv)
{
    s32 line = g_LastPilotLine;
    if (g_WarningTimer > 0.0f)
        return;
    if (!(CraftFx_Rand64() < 0.5f))
        return;
    while (line == g_LastPilotLine) {
        if (g_GameInfo.level != LEVEL_CALAMARI)
            line = g_HitLines[(s32)((f32)(crt_rand() & 0x3f) / 10.666667f)];
        else
            line = g_HitLines15[(s32)((f32)(crt_rand() & 0x3f) / 10.666667f)];
    }
    s32 type = cv->craftType;
#ifdef RE_SLAVE1
    if (type == CRAFT_NABOO && g_Slave1Selected)
        type = CRAFT_TIE;       // no R2 on board
#endif
#ifdef RE_V10
    if (type >= 0 && type <= 1) {
#else
    if (type >= 0 && (type <= 1 || type == 8)) {
#endif
        if (g_RegenEnabled == 1) {
            if (CraftFx_Rand64() < 0.2f && g_LastPilotLine != 0x112 && cv->health / cv->maxHealth > 0.25f) {
                line = 0x112;
                g_LastPilotLine = line;
            } else if (CraftFx_Rand64() < 0.1f) {
                do {
                    line = (s32)((f32)(crt_rand() & 0x3f) / 32.0f + (f32)Pilot_Line(0x109, 0x28c));
                } while (line == g_LastPilotLine);
                Craft_SayWarning(line, 0);
                g_LastPilotLine = line;
                line = (s32)((f32)(crt_rand() & 0x3f) / 32.0f + (f32)Pilot_Line(0x26c, 0x28c));
            } else if (CraftFx_Rand64() < 0.1f) {
                line = Pilot_Line(0x102, 0x28c);
                g_LastPilotLine = line;
            }
        } else {
            g_LastPilotLine = line;
        }
    } else {
        g_LastPilotLine = line;
    }
    Speech_Queue(line, 0x73, 0.0f, SPEECH_F_SUBTITLE);
    g_WarningTimer = 5.0f;
}
RE_HOOK(0x0041416D, CraftFx_DamageSpeech);

// X-wing / Naboo: the first time shields drop below 25 % (while g_RegenEnabled) the pilot says
// the low-shields pair once and g_RegenEnabled is cleared; otherwise the hit comment.
static inline void CraftFx_LowShieldSpeech(CraftVars* cv)
{
#ifdef RE_SLAVE1
    if (cv->craftType == CRAFT_NABOO && g_Slave1Selected) {     // the shields stop recharging as the fighter's do, without a lost R2
        if (!(cv->health / cv->maxHealth >= 0.25f))
            g_RegenEnabled = 0;
        CraftFx_DamageSpeech(cv);
        return;
    }
#endif
    if (g_RegenEnabled && !(cv->health / cv->maxHealth >= 0.25f)) {
        Craft_SayOnce(Pilot_Line(0x272, 0x28c), 0);
        Craft_SayOnce(Pilot_Line(0x104, 0x28c), SPEECH_F_SUBTITLE);
        g_RegenEnabled = 0;
    } else {
        CraftFx_DamageSpeech(cv);
    }
}

// 0x00413eb9: shield damage (none during the crash grace). At 0 or below the craft dies
// (Craft_Die, player trails off) and 1 is returned; otherwise the pilot speech by craft type
// and 0. The Y-wing, A-wing and Falcon pilots first say a once-per-mission line.
u8 __cdecl CraftFx_ApplyDamage(CraftVars* cv, f32 damage)
{
    f32 d = Craft_InCrashGrace(cv) ? 0.0f : damage;
    cv->health = cv->health - d;
    if (!(cv->health > 0.0f)) {
        Craft_Die(cv);
        Trails_KillPlayer(0);
        return 1;
    }
    switch (cv->craftType) {
#ifdef RE_V10
    case CRAFT_XWING:
        CraftFx_LowShieldSpeech(cv);
#else
    case CRAFT_XWING: case CRAFT_NABOO:
        CraftFx_LowShieldSpeech(cv);
#endif
        break;
    case CRAFT_YWING:
        if (!(u8)Craft_SayOnce(Pilot_Line(0x122, 0x206), SPEECH_F_SUBTITLE) && !(u8)Craft_SayOnce(Pilot_Line(0x123, 0x207), SPEECH_F_SUBTITLE))
            CraftFx_LowShieldSpeech(cv);
        break;
    case CRAFT_AWING:
        if (!(u8)Craft_SayOnce(Pilot_Line(0x124, 0x208), SPEECH_F_SUBTITLE))
            CraftFx_DamageSpeech(cv);
        break;
    case CRAFT_FALCON:
        if (!(u8)Craft_SayOnce(Pilot_Line(0x132, 0x28c), SPEECH_F_SUBTITLE))
            CraftFx_DamageSpeech(cv);
        break;
    default:
        CraftFx_DamageSpeech(cv);
        break;
    }
    return 0;
}
RE_HOOK(0x00413EB9, CraftFx_ApplyDamage);

// 0x004143ff: instant kill (shields -1, speech 0xf9 urgent).
void __cdecl CraftFx_Kill(CraftVars* cv)
{
    cv->health = -1.0f;
    Speech_Queue(0xf9, 0x73, 0.0f, SPEECH_F_SUBTITLE | SPEECH_F_INTERRUPT);
    g_HitCommentUrgent = 1;
    Craft_Die(cv);
}
RE_HOOK(0x004143FF, CraftFx_Kill);

// 0x00414437: with a craft, remembers it as the rumble listener and returns 1. Without one,
// rumbles (force effect 0x10) and returns 1 when pos lies within radius * 5 (* 7 with option
// bits 0x2 / 0x4) of the listener; 0 otherwise. `a` and `b` are not read.
u8 __cdecl CraftFx_ExplosionRumble(CraftVars* listener, f32* pos, f32 a, f32 radius, f32 b)
{
    (void)a;
    (void)b;
    if (listener) {
        g_RumbleCraft = listener;
        return 1;
    }
    if (!g_RumbleCraft || g_FFDisabled)
        return 0;
    HalVec3 d;
    d.x = g_RumbleCraft->body.frame.pos.x - pos[0];
    d.y = g_RumbleCraft->body.frame.pos.y - pos[1];
    d.z = g_RumbleCraft->body.frame.pos.z - pos[2];
    f32 dist = hal_VecLength(&d);
    f32 k = ((g_GameInfo.progressFlags2 & CHEAT_BIT(CHEAT_FF_ENGINE)) || (g_GameInfo.progressFlags2 & CHEAT_BIT(CHEAT_FF_THROTTLE))) ? 7.0f : 5.0f;
    if (!(radius * k >= dist))
        return 0;
    FF_PlayEffect(0x10, -1, -1, -1, 0);
    return 1;
}
RE_HOOK(0x00414437, CraftFx_ExplosionRumble);

// ---------------------------------------------------------------------------------------------
// Engine sound object and model effects (0x00414510..0x0041574f), types in src/craft/glow.h.

#include "craft/glow.h"
#include "craft/slave1.h"
#include "craft/mod_ships.h"
#include "main/camera.h"
#include "main/game.h"

RE_FUNC(0x0058F4A0, u32, __fastcall, sndFXPitchBend, (u32 vid, u16 pitch));
RE_FUNC(0x0059E570, int, __cdecl, crt_strcmp, (const char* a, const char* b));
RE_FUNC(0x0059E470, int, __cdecl, crt_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x005873F0, u32, __stdcall, gsys_GetResourceLength, (int group, char* name));
RE_FUNC(0x00586E60, int, __stdcall, gsys_LoadResource, (u32 thread, u16* asyncStatus, int group, char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, gsys_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, gsys_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x005698B0, u32, __fastcall, hal_MaterialCreateAuto, (void* tmpl, void* tex, u32 reset));
RE_FUNC(0x00568AC0, f32, __fastcall, hal_VecNormalizeTo, (HalVec3* out, HalVec3* in));   // returns the length
void __cdecl Bitmap_Relocate(void* header, s32 base);                 // src/main/main.c
ModelNamedObj* __cdecl Model_FindNamed2C(ModelInst* inst, char* name);         // src/main/object.c
void __cdecl Model_RemapMaterial(void* obj, u16 from, s32 to);       // src/main/object.c

#define g_GlowLodDist     ((f32*)RE_ADDR(0x005E95D0))   // LOD distances of a craft model with effects
// Per-call caches of transformed normals / view directions, 16 slots keyed by index & 15.
#define g_GlowNormals     RE_ARRAY(0x00645F80, HalVec3)
#define g_GlowNormalKey   RE_ARRAY(0x00646040, u16)
#define g_GlowDirKey      RE_ARRAY(0x00646060, u16)
#define g_GlowDirs        RE_ARRAY(0x00646080, HalVec3)

static const char k_craftFxFile[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\craft\\craft_fx.c";

// 0x00414510: a 3D engine sound that follows a craft (created by the craft's MSG_CREATE with
// EngineSoundParams). The pitch rises with speed and with diving.
s32 __cdecl EngineSound_Handler(GameObj* obj, s16 msg, void* data)
{
    EngineSound* v = (EngineSound*)obj->data;
    EngineSoundDef* def = v->def;
    switch ((u16)msg) {
    case MSG_CREATE: {
        EngineSoundParams* p = (EngineSoundParams*)data;
        v->craftId = p->craftId;
#ifdef RE_ENHANCEMENTS
        const u16 lower = p->craftType & SND_EMITTER_LOWER;     // craft_obj.h: the TIE Advanced
        v->craftType = p->craftType & 0xff;
#else
        const u16 lower = 0;
        v->craftType = p->craftType;
#endif
        def = &g_EngineSoundDefs[v->craftType];
#ifdef RE_ENHANCEMENTS
        if (p->craftType & ENGINE_SOUND_CLOUD_CAR) {
            static EngineSoundDef cloudCar;
            cloudCar = *def;
            cloudCar.maxVol = CLOUD_CAR_ENGINE_VOL;
            cloudCar.minSpeed = 1.875f;
            cloudCar.maxSpeed = 3.9375f;
            def = &cloudCar;
        }
#endif
#ifdef RE_SLAVE1
        if (p->craftType & ENGINE_SOUND_SLAVE1) {
            static EngineSoundDef own;
            own = *def;
            own.maxVol = SLAVE1_ENGINE_VOL;
            own.minSpeed = 2.0f;
            own.maxSpeed = 4.125f;
            def = &own;
        }
#endif
        v->def = def;
        v->unk_06 = 0;
        ObjBody* body = (ObjBody*)Obj_GetFrame(v->craftId);
        if (body == NULL) {
            Obj_Delete(obj->id);
            return 1;
        }
        v->craftRef = Obj_MakeRef(obj->id, v->craftId);
        // Progress/cheat bit 2 swaps craft type 3 for the "rmobil" model (GameLoop.c): own sound.
        u16 fx;
        if ((g_GameInfo.progressFlags & CHEAT_BIT(CHEAT_CAR)) && v->craftType == CRAFT_VWING && v->craftId == Player_GetObjId(0))
            fx = 0x78;
        else
            fx = def->fx;
#ifdef RE_SLAVE1
        if (p->craftType & ENGINE_SOUND_SLAVE1)
            Slave1_AddEngine(&v->emitter, &body->frame.pos, &body->vel, def->maxVol);
        else
#endif
#ifdef RE_ENHANCEMENTS
        if (p->craftType & ENGINE_SOUND_CLOUD_CAR)
            tie_AddCloudCarEngine(&v->emitter, &body->frame.pos, &body->vel, def->maxVol);
        else
#endif
        sndAddEmitter(&v->emitter, &body->frame.pos, &body->vel, def->maxDis, def->comp, 0xfu | lower, fx,
                      def->maxVol, def->minVol);
        List_Insert(g_ObjListIds[OBJLIST_ENGINE_SOUNDS], obj);
        break;
    }
    case MSG_DESTROY:
        List_Free(v->craftRef);
        sndRemoveEmitter(&v->emitter);
        break;
    case MSG_UPDATE: {
        u16 id = Ref_GetId(v->craftRef);
        ObjBody* body;
        if (id == NODE_NIL || (body = (ObjBody*)Obj_GetFrame(id)) == NULL) {
            Obj_Delete(obj->id);
            return 1;
        }
        if (id == Player_GetObjId(0) && (Player_Craft(0)->statusFlags & CRAFTST_HIDDEN)) {
            snd3d_SetEmitter(&v->emitter, &body->frame.pos, &body->vel, 0);   // silent
            break;
        }
        snd3d_SetEmitter(&v->emitter, &body->frame.pos, &body->vel, def->maxVol);
        s32 pitch = (s32)(-body->frame.fwd.y * (f32)def->climbPitch + 8192.0f);
        f32 speed = (f32)crt_sqrt(body->vel.x * body->vel.x + body->vel.y * body->vel.y +
                                  body->vel.z * body->vel.z);
        f32 t = (0.5f + speed - def->minSpeed) / (def->maxSpeed - def->minSpeed);
        pitch = (s32)((f32)pitch + (f32)def->pitchRange * t);
        if (pitch < 0)
            pitch = 0;
        else if (pitch > 0x3fff)
            pitch = 0x3fff;
        sndFXPitchBend(sndCheckEmitter(&v->emitter), (u16)pitch);
        break;
    }
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x00414510, EngineSound_Handler);

// 0x00414850: load the canopy reflection texture `name` from the data archive as a material
// (U scale 0.2, wrapping) and return its id (also kept in g_GlowMaterial). Also called by the
// frontend.
u16 __cdecl Glow_LoadTexture(char* name)
{
#ifdef RE_FIXES
    HalMaterial tmpl = {};   // RE_FIXES: zeroed; the original leaves the name (and unk_11) uninitialised
#else
    HalMaterial tmpl;        // name is left uninitialised, as in the original (see select_craft.c: strlen assert)
    tmpl.name[0] = 0;
#endif
    u32 size = gsys_GetResourceLength(g_LevelResGroup, name);
    BitmapRes* data = gsys_malloc(size, 0);
    if (data == NULL)
        Assert_Fail("data != NULL", k_craftFxFile, 0x49);
    int slot = gsys_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, name, 0);
    gsys_GetData(g_GameThreadId, NULL, slot, 0, size, data);
    gsys_UnloadResource(g_GameThreadId, slot);
    HalTexInfo info;
    HalTexInfo* tex = BITMAP_OPEN(&data->tex, &info);
    tmpl.flags = HALMATF_TEXTURED;
    tmpl.scaleU = 0.2f;
    tmpl.scaleV = 1.0f;
    tmpl.unk_0c = 0;
    tmpl.unk_10 = 1;
    tex->flags |= HALTEXF_CLAMP_S | HALTEXF_CLAMP_T;
    g_GlowMaterial = (u16)hal_MaterialCreateAuto(&tmpl, tex, 1);
    gsys_free(data);
    return g_GlowMaterial;
}
RE_HOOK(0x00414850, Glow_LoadTexture);

// Polygon record helpers (HalMesh.polys): word 1 holds the byte offsets of the normal index list
// (bits 6..11, in dwords), the vertex index list (bits 18..23, in dwords), the UV list (bits 0..5,
// in dwords) and the record length (bits 24..29, in dwords). Word 0 bit 3: quad.
static inline u16* Poly_NormalIdx(u32* poly) { return (u16*)((u8*)poly + ((poly[1] & 0xfc0) >> 4)); }
static inline u16* Poly_VertIdx(u32* poly) { return (u16*)((u8*)poly + ((poly[1] & 0xfc0000) >> 16)); }
static inline s16* Poly_UV(u32* poly) { return (s16*)(poly + (poly[1] & 0x3f)); }
static inline u32* Poly_Next(u32* poly) { return (u32*)((u8*)poly + ((poly[1] & 0x3f000000) >> 22)); }

// Direction from eye to vertex `idx` of obj, transformed by m, normalised.
static void Glow_EyeDir(HalObject* obj, HalMatrix* m, HalVec3* eye, u16 idx, HalVec3* out)
{
    s16* p = (s16*)obj->verts + idx * 4;
    HalVec3 v;
    v.x = (f32)p[0] / 256.0f;
    v.y = (f32)p[1] / 256.0f;
    v.z = (f32)p[2] / 256.0f;
    hal_MtxTransformPoint(m, &v, out);
    out->x -= eye->x;
    out->y -= eye->y;
    out->z -= eye->z;
    hal_VecNormalize(out);
}

// 0x00414948 (was Glow_DrawSprite): canopy UVs from the view direction of each vertex:
// u = (1 - dir.x) * 4, v = (1 - dir.z) * 4 (4.12 fixed point). The normals are transformed and
// cached too, but not used.
void __cdecl Glow_MapCanopy(HalObject* obj, HalMatrix* m, HalVec3* eye)
{
    for (s32 i = 0; i < 16; i++) {
        g_GlowDirKey[i] = 0xffff;
        g_GlowNormalKey[i] = 0xffff;
    }
    HalMesh* mesh = (HalMesh*)obj->prims;
    u32* poly = mesh->polys;
    for (s32 n = mesh->numPolys; n > 0; n--) {
        u16* nIdx = Poly_NormalIdx(poly);
        u16* vIdx = Poly_VertIdx(poly);
        s16* uv = Poly_UV(poly);
        for (s32 k = ((poly[0] & HALPOLY_QUAD) != 0) + 2; k >= 0; k--) {
            u16 ni = *nIdx++;
            if (g_GlowNormalKey[ni & 0xf] != ni) {
                g_GlowNormalKey[ni & 0xf] = ni;
                s16* np = (s16*)obj->normals + ni * 4;
                HalVec3 nv = {(f32)np[0], (f32)np[1], (f32)np[2]};
                hal_MtxRotateVector(m, &nv, &g_GlowNormals[ni & 0xf]);
                hal_VecNormalize(&g_GlowNormals[ni & 0xf]);
            }
            u16 vi = *vIdx++;
            HalVec3* dir = &g_GlowDirs[vi & 0xf];
            if (g_GlowDirKey[vi & 0xf] != vi) {
                g_GlowDirKey[vi & 0xf] = vi;
                Glow_EyeDir(obj, m, eye, vi, dir);
            }
            uv[0] = (s16)(s32)((1.0f - dir->x) * 4.0f * 4096.0f);
            uv[1] = (s16)(s32)((1.0f - dir->z) * 4.0f * 4096.0f);
            uv += 2;
        }
        poly = Poly_Next(poly);
    }
}
RE_HOOK(0x00414948, Glow_MapCanopy);

// 0x00414c25 (was Glow_DrawBeam): chrome UVs from the view direction reflected about the vertex
// normal: u = r.x, v = r.z (4.12). Quirk: the normal stays in model space (not rotated by m).
// The caches are reset but not used.
void __cdecl Glow_MapChrome(HalObject* obj, HalMatrix* m, HalVec3* eye)
{
    for (s32 i = 0; i < 16; i++) {
        g_GlowDirKey[i] = 0xffff;
        g_GlowNormalKey[i] = 0xffff;
    }
    HalMesh* mesh = (HalMesh*)obj->prims;
    u32* poly = mesh->polys;
    for (s32 n = mesh->numPolys; n > 0; n--) {
        u16* nIdx = Poly_NormalIdx(poly);
        u16* vIdx = Poly_VertIdx(poly);
        s16* uv = Poly_UV(poly);
        for (s32 k = ((poly[0] & HALPOLY_QUAD) != 0) + 2; k >= 0; k--) {
            HalVec3 dir, nrm, r;
            Glow_EyeDir(obj, m, eye, *vIdx, &dir);
            s16* np = (s16*)obj->normals + *nIdx * 4;
            HalVec3 nv = {(f32)np[0], (f32)np[1], (f32)np[2]};
            hal_VecNormalizeTo(&nrm, &nv);
            f32 d2 = (nrm.x * dir.x + nrm.y * dir.y + nrm.z * dir.z) * 2.0f;
            r.x = dir.x - d2 * nrm.x;
            r.y = dir.y - d2 * nrm.y;
            r.z = dir.z - d2 * nrm.z;
            hal_VecNormalize(&r);
            uv[0] = (s16)(s32)(r.x * 4096.0f);
            uv[1] = (s16)(s32)(r.z * 4096.0f);
            vIdx++;
            nIdx++;
            uv += 2;
        }
        poly = Poly_Next(poly);
    }
}
RE_HOOK(0x00414C25, Glow_MapChrome);

// 0x00414ea1: jitter the z of the flame's back vertices: every vertex from the first one on, while
// its rest z is within 16 of vertex 0's, moves back by rand() % amount. Quirk: stops only at the
// first vertex that is 16 or more beyond vertex 0 (no count check).
void __cdecl Glow_Flicker(TrailGlowVert* verts, TrailGlowVert* rest, u16 amount)
{
    for (s32 i = 0;; i++) {
        s16 z = rest[i].pos[2];
        if (z - rest[0].pos[2] >= 16)
            break;
        verts[i].pos[2] = (s16)(z - crt_rand() % (s32)amount);
    }
}
RE_HOOK(0x00414EA1, Glow_Flicker);

// 0x00414f04: find the effect meshes of a craft model. The model is identified by its name;
// other models get kind -1 and nothing else is set. `unused` is the craft object id.
void __cdecl Glow_Setup(ModelInst* inst, CraftGlow* var, u16 unused)
{
    static const char* const kinds[] = {"awing", "vwing", "xwing", "ywing", "snowspeeder",
                                        "falcon", "tie_inter", "koelsch", "t16"};
    static const s16 kindIds[] = {0, 1, 2, 3, 4, 5, 6, 8, 7};
    static const f32 speeds[9][2] = {
        {3.0f, 5.625f}, {3.0f, 4.5f}, {1.875f, 3.75f}, {2.25f, 3.375f}, {2.625f, 3.5625f},
        {2.25f, 5.625f}, {2.625f, 4.5f}, {2.25f, 6.0f}, {2.25f, 6.0f},
    };
    (void)unused;
    const char* name = ((ModelDef*)inst->def)->name;
    var->kind = -1;
    for (u32 i = 0; i < 9; i++) {
        if (crt_strcmp(name, kinds[i]) == 0) {
            var->kind = kindIds[i];
            break;
        }
    }
#ifdef RE_SLAVE1
    if (crt_strcmp(name, SLAVE1_MODEL) == 0)
        var->kind = 8;   // its own speeds, below; the flames are drawn by Slave1_SetThrust
#endif
#ifdef RE_ENHANCEMENTS
    // the player's other TIEs and the cloud car (tie_variants.h) have no such parts, like the interceptor
    if (var->kind < 0 && (crt_strcmp(name, "tie_fighter") == 0 || crt_strcmp(name, "tie_bomber") == 0 || crt_strcmp(name, "v_tcc_hi") == 0 ||
                          modship_ByModel(name) != NULL))
        var->kind = 6;
#endif
    if (var->kind < 0)
        return;

    var->inst = inst;
    var->wnd = Model_FindNamed2C(inst, (char*)"wnd_a");
    if (var->wnd != NULL) {
        var->wnd->fn->flags &= ~HALOBJ_CACHE;    // UVs change every frame
        Model_RemapMaterial(var->wnd->fn, 0xffff, g_GlowMaterial);
    }
    var->crm[0] = NULL;
    var->crm[1] = NULL;
    for (s32 i = 0; i < 2; i++) {
        var->eng_vert[i] = (TrailGlowVert*)gsys_malloc(0x80, 0);
        if (var->eng_vert[i] == NULL)
            Assert_Fail("var->eng_vert[i] != NULL", k_craftFxFile, 0x112);
        char nodeName[16];
        crt_sprintf(nodeName, "eng_%c", i + 'a');
        var->eng[i] = Model_FindNamed2C(inst, nodeName);
        if (var->eng[i] != NULL) {
            var->eng[i]->fn->flags &= ~HALOBJ_CACHE;
            hal_MemCopy(var->eng_vert[i], var->eng[i]->fn->verts, 0x80);
        }
        var->unk_24[i] = 0;
    }
    if (var->kind == 8) {
        var->crm[0] = Model_FindNamed2C(inst, (char*)"crm_a");
        if (var->crm[0] != NULL)
            var->crm[0]->fn->flags &= ~HALOBJ_CACHE;
        var->crm[1] = Model_FindNamed2C(inst, (char*)"crm_b");
        if (var->crm[1] != NULL)
            var->crm[1]->fn->flags &= ~HALOBJ_CACHE;
    }
    var->minSpeed = speeds[var->kind][0];
    var->maxSpeed = speeds[var->kind][1];
#ifdef RE_SLAVE1
    if (crt_strcmp(name, SLAVE1_MODEL) == 0) {
        var->minSpeed = 2.0f;
        var->maxSpeed = 4.625f;     // full flames at 4.125, its top speed (Glow_Draw adds 0.5)
    }
#endif
}
RE_HOOK(0x00414F04, Glow_Setup);

// 0x004153ae. Quirk: a model without effects (kind -1) never set eng_vert.
void __cdecl Glow_Free(CraftGlow* g)
{
    for (s32 i = 0; i < 2; i++)
        gsys_free(g->eng_vert[i]);
}
RE_HOOK(0x004153AE, Glow_Free);

// 0x004153e0: map the canopy and chrome for the eye position, then flicker one flame per frame
// (eng_a on odd frames, eng_b on even ones) by up to 1 + 1024 * (speed + 0.5 - min) / (max - min).
// In the frontend the chrome is mapped for an eye 70 % of the way from the model to the camera.
#ifdef RE_V10
#define GLOW_MAP_CHROME Glow_MapCanopy   // 1.0 has no Glow_MapChrome
#else
#define GLOW_MAP_CHROME Glow_MapChrome
#endif
void __cdecl Glow_Draw(CraftGlow* g, HalVec3* eye, f32 speed)
{
    f32 t = (speed + 0.5 - g->minSpeed) / (g->maxSpeed - g->minSpeed);
    if (!(t >= 0.0f))   // x87: NaN counts as below 0
        t = 0.0f;
    u16 amount = (u16)(s32)(1024.0f * t + 1.0f);
    HalMatrix* m = &((ModelInst*)g->inst)->nodes[0].local;   // root node matrix
    if (g->wnd != NULL)
        Glow_MapCanopy(g->wnd->fn, m, eye);
#ifdef RE_SLAVE1
    if (crt_strcmp(((ModelDef*)((ModelInst*)g->inst)->def)->name, SLAVE1_MODEL) == 0) {
        Slave1_SetThrust(g->inst, 0.25f + 0.75f * (t < 1.0f ? t : 1.0f));
        return;
    }
#endif
    if (g->crm[0] != NULL) {
        HalVec3 e;
        if (g_FrontendActive) {
            e.x = (eye->x - m->t.x) * 0.7f + m->t.x;
            e.y = (eye->y - m->t.y) * 0.7f + m->t.y;
            e.z = (eye->z - m->t.z) * 0.7f + m->t.z;
        } else {
            e = *eye;
        }
        GLOW_MAP_CHROME(g->crm[0]->fn, m, &e);
        if (g->crm[1] != NULL)
            GLOW_MAP_CHROME(g->crm[1]->fn, m, &e);
    }
    if (g_RenderFrameCount & 1) {
        if (g->eng[0] != NULL)
            Glow_Flicker((TrailGlowVert*)g->eng[0]->fn->verts, g->eng_vert[0], amount);
    } else if (g->eng[1] != NULL) {
        Glow_Flicker((TrailGlowVert*)g->eng[1]->fn->verts, g->eng_vert[1], amount);
    }
}
RE_HOOK(0x004153E0, Glow_Draw);

// 0x004155ad: effects of a frontend model.
CraftGlow* __cdecl Glow_Create(ModelInst* inst)
{
    CraftGlow* g = (CraftGlow*)gsys_malloc(sizeof(CraftGlow), 0);
    if (g != NULL)
        Glow_Setup(inst, g, NODE_NIL);
    return g;
}
RE_HOOK(0x004155AD, Glow_Create);

// 0x004155df: the effects object of a craft (MSG_CREATE data: the craft object id).
s32 __cdecl Glow_Handler(GameObj* obj, s16 msg, void* data)
{
    CraftGlow* g = (CraftGlow*)obj->data;
    ModelInst* inst;
    switch ((u16)msg) {
    case MSG_CREATE:
        g->objId = *(u16*)data;
        inst = (ModelInst*)Obj_Get(g->objId)->inst;
        if (inst == NULL) {
            Obj_Delete(obj->id);
            return 1;
        }
        Glow_Setup(inst, g, g->objId);
        inst->lodDist = g_GlowLodDist;
        List_Insert(g_ObjListIds[OBJLIST_DRAW_ONLY], obj);
        break;
    case MSG_DESTROY:
        Glow_Free(g);
        break;
    case MSG_DRAW: {
        inst = (ModelInst*)Obj_Get(g->objId)->inst;
        if (inst == NULL)
            break;
        ObjBody* body = (ObjBody*)Obj_GetFrame(g->objId);
        f32 speed = (f32)crt_sqrt(body->vel.x * body->vel.x + body->vel.y * body->vel.y +
                                  body->vel.z * body->vel.z);
        HalVec3 eye = Viewport_ActiveCamera(0)->view.t;
        Glow_Draw(g, &eye, speed);
        break;
    }
    default:
        break;
    }
    return 1;
}
RE_HOOK(0x004155DF, Glow_Handler);
