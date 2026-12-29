// lib/musyx/snd3d: 3D sound emitters and listeners (0058a6e3-0058b98a) and the float vector helpers
// they use (005987a0-00598b3e). Emitters are kept in a list; s3dHandle runs once per frame, works out
// volume, pan, surround and doppler per emitter and starts, pauses or stops its voice. Emitters that
// share a group id compete for voices through the start/run lists.
#include <stdint.h>
#include "musyx/lib.h"

RE_VAR(0x006E0D98, S3D_EMITTER_GROUP[32], g_s3dGroups);
RE_VAR_DEF(0x006E0D98, 0x180, S3D_EMITTER_GROUP[32], g_s3dGroups);
RE_VAR(0x006E0F18, S3D_RUN_NODE[32], g_s3dRunNodes);
RE_VAR_DEF(0x006E0F18, 0x180, S3D_RUN_NODE[32], g_s3dRunNodes);
#define g_s3dNumGroups    RE_GLOBAL(0x006E1098, u8)
RE_VAR(0x006E10A0, SND_EMITTER, g_s3dTempEmitter);
RE_VAR_DEF(0x006E10A0, 0x44, SND_EMITTER, g_s3dTempEmitter);
RE_VAR(0x006E10E8, S3D_START_NODE[32], g_s3dStartNodes);
RE_VAR_DEF(0x006E10E8, 0x380, S3D_START_NODE[32], g_s3dStartNodes);
#define g_s3dNumRunNodes  RE_GLOBAL(0x006E1468, u8)
#define g_s3dNumStartNodes RE_GLOBAL(0x006E1469, u8)
RE_VAR(0x007DF120, SND_LISTENER *, g_s3dListenerRoot);
RE_VAR_DEF(0x007DF120, 0x4, SND_LISTENER *, g_s3dListenerRoot);
RE_VAR(0x007DF124, SND_EMITTER *, g_s3dEmitterRoot);
RE_VAR_DEF(0x007DF124, 0x4, SND_EMITTER *, g_s3dEmitterRoot);

u32 __fastcall synthFXStart(u16 fxId, u8 vol, u8 pan);
u32 __fastcall sndFXStart(u16 fxId, u8 vol, u8 pan);
u32 __fastcall synthFXSetVolume(u32 vid, u8 vol);
u32 __fastcall synthFXSetPanning(u32 vid, u8 pan);
u32 __fastcall synthFXSetSurPanning(u32 vid, u8 span);
u32 __fastcall synthFXSetDoppler(u32 vid, u16 doppler);

f32  __cdecl snd_sqrtf(f32 x);

// ---- vector helpers (005987a0-005988b8, 00598926) ----

// 005987a0: out = R * in + t
void __fastcall salApplyMatrix(SND_FMATRIX* m, SND_FVECTOR* in, SND_FVECTOR* out)
{
    out->x = m->m[0][2] * in->z + m->m[0][1] * in->y + m->m[0][0] * in->x + m->t[0];
    out->y = m->m[1][2] * in->z + m->m[1][1] * in->y + m->m[1][0] * in->x + m->t[1];
    out->z = m->m[2][2] * in->z + m->m[2][1] * in->y + m->m[2][0] * in->x + m->t[2];
}
RE_HOOK(0x005987A0, salApplyMatrix);

// 00598849: normalise in place, returns the old length (no zero check)
f32 __fastcall salNormalizeVector(SND_FVECTOR* v)
{
    f32 len = snd_sqrtf(v->z * v->z + v->y * v->y + v->x * v->x);
    v->x = v->x / len;
    v->y = v->y / len;
    v->z = v->z / len;
    return len;
}
RE_HOOK(0x00598849, salNormalizeVector);

// 005988b9: out = a x b
void __fastcall salCrossProduct(SND_FVECTOR* out, SND_FVECTOR* a, SND_FVECTOR* b)
{
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}
RE_HOOK(0x005988B9, salCrossProduct);

// 00598926: general 3x3 inverse by cofactors (1/det, no zero check) with inverted translation
void __fastcall salInvertMatrix(SND_FMATRIX* out, SND_FMATRIX* in)
{
    f32 c0 = in->m[1][1] * in->m[2][2] - in->m[2][1] * in->m[1][2];
    f32 c1 = -(in->m[1][0] * in->m[2][2] - in->m[2][0] * in->m[1][2]);
    f32 c2 = in->m[1][0] * in->m[2][1] - in->m[2][0] * in->m[1][1];
    f32 inv = 1.0f / (c2 * in->m[0][2] + c1 * in->m[0][1] + c0 * in->m[0][0]);
    out->m[0][0] = inv * c0;
    out->m[1][0] = inv * c1;
    out->m[2][0] = inv * c2;
    out->m[0][1] = (in->m[0][1] * in->m[2][2] - in->m[2][1] * in->m[0][2]) * -inv;
    out->m[1][1] = (in->m[0][0] * in->m[2][2] - in->m[2][0] * in->m[0][2]) * inv;
    out->m[2][1] = (in->m[0][0] * in->m[2][1] - in->m[2][0] * in->m[0][1]) * -inv;
    out->m[0][2] = (in->m[0][1] * in->m[1][2] - in->m[1][1] * in->m[0][2]) * inv;
    out->m[1][2] = (in->m[0][0] * in->m[1][2] - in->m[1][0] * in->m[0][2]) * -inv;
    out->m[2][2] = (in->m[0][0] * in->m[1][1] - in->m[1][0] * in->m[0][1]) * inv;
    out->t[0] = (-in->t[0] * out->m[0][0] - in->t[1] * out->m[0][1]) - in->t[2] * out->m[0][2];
    out->t[1] = (-in->t[0] * out->m[1][0] - in->t[1] * out->m[1][1]) - in->t[2] * out->m[1][2];
    out->t[2] = (-in->t[0] * out->m[2][0] - in->t[1] * out->m[2][1]) - in->t[2] * out->m[2][2];
}
RE_HOOK(0x00598926, salInvertMatrix);

// ---- emitters ----

// 0058ad18 / 0058ad37
u8 __fastcall s3dClamp127(u8 v) { return v > 0x7f ? 0x7f : v; }
RE_HOOK(0x0058AD18, s3dClamp127);
u16 __fastcall s3dClamp3FFF(u32 v) { return v < 0x4000 ? (u16)v : 0x3fff; }
RE_HOOK(0x0058AD37, s3dClamp3FFF);

// 0058a8f8: sum the emitter's volume over all listeners, and take pan/surround/doppler from the last
// listener in range. Stack args: doppler, pan, yUnused, span (all out pointers).
void __fastcall s3dCalcEmitter(SND_EMITTER* em, f32* vol, f32* doppler, f32* pan, f32* yUnused, f32* span)
{
    *vol = 0.0f;
    *doppler = 1.0f;
    for (SND_LISTENER* li = g_s3dListenerRoot; li != NULL; li = li->next) {
        f32 dx = em->pos.x - li->pos.x;
        f32 dy = em->pos.y - li->pos.y;
        f32 dz = em->pos.z - li->pos.z;
        f32 dist = snd_sqrtf(dz * dz + dy * dy + dx * dx);
        if (dist > em->maxDis) continue;
        f32 d = dist / em->maxDis;
        *vol = ((1.0f - (d * em->comp * d + (1.0f - em->comp) * d)) * (em->maxVol - em->minVol) + em->minVol) *
                   li->vol + *vol;
        if (em->flags & 0x80000) continue;
        if ((em->flags & 8) || (li->flags & 1)) {
            f32 rx = li->dir.x - em->dir.x;
            f32 ry = li->dir.y - em->dir.y;
            f32 rz = li->dir.z - em->dir.z;
            f32 rel = snd_sqrtf(rz * rz + ry * ry + rx * rx);
            if (rel > 0.0f) {
                f32 nx = (em->dir.x * 0.016666668f + em->pos.x) - (li->dir.x * 0.016666668f + li->pos.x);
                f32 ny = (em->dir.y * 0.016666668f + em->pos.y) - (li->dir.y * 0.016666668f + li->pos.y);
                f32 nz = (em->dir.z * 0.016666668f + em->pos.z) - (li->dir.z * 0.016666668f + li->pos.z);
                f32 next = snd_sqrtf(nz * nz + ny * ny + nx * nx);
                if (dist <= next) *doppler = li->soundSpeed / (rel + li->soundSpeed);
                else *doppler = li->soundSpeed / (li->soundSpeed - rel);
            }
        }
        SND_FVECTOR p;
        salApplyMatrix((SND_FMATRIX*)li->mat, &em->pos, &p);
        if (p.z < 0.0f) {
            *span = p.z <= -li->surroundDisBack ? -1.0f : p.z / li->surroundDisBack;
        } else {
            *span = li->surroundDisFront <= p.z ? 1.0f : p.z / li->surroundDisFront;
        }
        if (p.x != 0.0f || p.y != 0.0f || p.z != 0.0f) salNormalizeVector(&p);
        *pan = p.x;
        *yUnused = p.y;
    }
}
RE_HOOK(0x0058A8F8, s3dCalcEmitter);

// 0058ac42: push volume (127 scale, times fade-in while 0x100000), pan, surround and doppler to the voice
void __fastcall s3dSetFXParams(SND_EMITTER* em, f32 vol, f32 pan, f32 yUnused, f32 span, f32 doppler)
{
    u32 vid = em->vid;
    (void)yUnused;
    if (em->flags & 0x100000) synthFXSetVolume(vid, s3dClamp127((u8)(s32)(vol * em->fadeIn * 127.0f)));
    else synthFXSetVolume(vid, s3dClamp127((u8)(s32)(vol * 127.0f)));
    synthFXSetPanning(vid, s3dClamp127((u8)(s32)((1.0f + pan) * 64.0f)));
    synthFXSetSurPanning(vid, s3dClamp127((u8)(s32)((1.0f - span) * 64.0f)));
#ifdef RE_ENHANCEMENTS
    if (em->flags & SND_EMITTER_LOWER) doppler *= (em->flags & 1) ? 0.75f : 0.84f;  // engines (continuous) five semitones, shots three
#endif
    synthFXSetDoppler(vid, s3dClamp3FFF((u32)(s32)(doppler * 8192.0f)));
}
RE_HOOK(0x0058AC42, s3dSetFXParams);

// 0058a73b: fill an emitter. em == NULL: play a one-shot through the temp emitter and return its vid.
// Otherwise link it in with flags |= 0x30000 (has voice pending, start pending) and return -1.
u32 __fastcall s3dAddEmitter(SND_EMITTER* em, SND_FVECTOR* pos, SND_FVECTOR* dir, f32 maxDis, f32 comp, u32 flags,
                             u16 fxId, u32 groupId, u8 maxVol, u8 minVol)
{
    hwDisableIrq();
    SND_EMITTER* e = em ? em : &g_s3dTempEmitter;
    e->flags = flags;
    e->pos.x = pos->x;
    e->pos.y = pos->y;
    e->pos.z = pos->z;
    e->dir.x = dir->x;
    e->dir.y = dir->y;
    e->dir.z = dir->z;
    e->maxDis = maxDis;
    e->fxId = fxId;
    e->maxVol = (f32)maxVol / 127.0f;
    e->minVol = (f32)minVol / 127.0f;
    e->comp = comp;
    e->groupId = groupId;
    if (em == NULL) {
        f32 vol, doppler, pan, y, span;
        s3dCalcEmitter(e, &vol, &doppler, &pan, &y, &span);
        if (vol == 0.0f) {
            hwEnableIrq();
            return 0xffffffff;
        }
        e->vid = sndFXStart(e->fxId, 0x7f, 0x40);
        if (e->vid == 0xffffffff) {
            hwEnableIrq();
            return 0xffffffff;
        }
        s3dSetFXParams(e, vol, pan, y, span, doppler);
        hwEnableIrq();
        return e->vid;
    }
    e->next = g_s3dEmitterRoot;
    if (g_s3dEmitterRoot) g_s3dEmitterRoot->prev = e;
    e->prev = NULL;
    g_s3dEmitterRoot = e;
    e->vid = 0xffffffff;
    e->restartCnt = 0;
    e->flags |= 0x30000;
    hwEnableIrq();
    return 0xffffffff;
}
RE_HOOK(0x0058A73B, s3dAddEmitter);

// 0058a6e3: public; group id = fxId | 0x80000000
u32 __fastcall sndAddEmitter(SND_EMITTER* em, SND_FVECTOR* pos, SND_FVECTOR* dir, f32 maxDis, f32 comp, u32 flags,
                             u16 fxId, u8 maxVol, u8 minVol)
{
    if (!g_sndActive) return 0xffffffff;
    return s3dAddEmitter(em, pos, dir, maxDis, comp, flags, fxId, fxId | 0x80000000, maxVol, minVol);
}
RE_HOOK(0x0058A6E3, sndAddEmitter);

// 0058ad55: explicit group id (low 16 bits)
u32 __fastcall sndAddEmitterEx(SND_EMITTER* em, SND_FVECTOR* pos, SND_FVECTOR* dir, f32 maxDis, f32 comp, u32 flags,
                               u16 fxId, u32 groupId, u8 maxVol, u8 minVol)
{
    if (!g_sndActive) return 0xffffffff;
    return s3dAddEmitter(em, pos, dir, maxDis, comp, flags, fxId, groupId & 0xffff, maxVol, minVol);
}
RE_HOOK(0x0058AD55, sndAddEmitterEx);

// 0058add6: unlink, clear the internal flag bits, key off its voice
void __fastcall s3dRemoveEmitter(SND_EMITTER* em)
{
    if (em->next) em->next->prev = em->prev;
    if (em->prev == NULL) g_s3dEmitterRoot = em->next;
    else em->prev->next = em->next;
    em->flags &= 0xffff;
    if (em->vid != 0xffffffff) synthFXKeyOff(em->vid);
}
RE_HOOK(0x0058ADD6, s3dRemoveEmitter);

// 0058ada8
u32 __fastcall sndRemoveEmitter(SND_EMITTER* em)
{
    if (!g_sndActive) return 0;
    hwDisableIrq();
    s3dRemoveEmitter(em);
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058ADA8, sndRemoveEmitter);

// 0058ae40: voice id while the emitter has a voice (0x10000), else -1
u32 __fastcall sndCheckEmitter(SND_EMITTER* em)
{
    u32 r = 0xffffffff;
    if (g_sndActive) {
        hwDisableIrq();
        if (em->flags & 0x10000) r = em->vid;
        hwEnableIrq();
    }
    return r;
}
RE_HOOK(0x0058AE40, sndCheckEmitter);

// 0058ae85
void __cdecl s3dRemoveAllEmitters(void)
{
    SND_EMITTER* e = g_s3dEmitterRoot;
    while (e) {
        SND_EMITTER* next = e->next;
        sndRemoveEmitter(e);
        e = next;
    }
}
RE_HOOK(0x0058AE85, s3dRemoveAllEmitters);

// ---- listeners ----

// 0058af82: world -> listener matrix from the (negated) up and heading vectors
void __fastcall s3dCalcListenerMatrix(SND_LISTENER* li)
{
    SND_FMATRIX m;
    salCrossProduct(&li->right, &li->up, &li->heading);
    m.m[0][0] = li->right.x;
    m.m[1][0] = li->right.y;
    m.m[2][0] = li->right.z;
    m.m[0][1] = li->up.x;
    m.m[1][1] = li->up.y;
    m.m[2][1] = li->up.z;
    m.m[0][2] = li->heading.x;
    m.m[1][2] = li->heading.y;
    m.m[2][2] = li->heading.z;
    m.t[0] = li->pos.x;
    m.t[1] = li->pos.y;
    m.t[2] = li->pos.z;
    salInvertMatrix((SND_FMATRIX*)li->mat, &m);
}
RE_HOOK(0x0058AF82, s3dCalcListenerMatrix);

// 0058aeb7
u32 __fastcall sndUpdateListener(SND_LISTENER* li, SND_FVECTOR* pos, SND_FVECTOR* dir, SND_FVECTOR* heading,
                                 SND_FVECTOR* up, u8 vol)
{
    if (!g_sndActive) return 0;
    hwDisableIrq();
    li->pos = *pos;
    li->dir = *dir;
    li->heading = *heading;
    li->up.x = -up->x;
    li->up.y = -up->y;
    li->up.z = -up->z;
    s3dCalcListenerMatrix(li);
    li->vol = (f32)vol / 127.0f;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058AEB7, sndUpdateListener);

// 0058b021
u32 __fastcall sndAddListener(SND_LISTENER* li, SND_FVECTOR* pos, SND_FVECTOR* dir, SND_FVECTOR* heading,
                              SND_FVECTOR* up, f32 frontSurDis, f32 backSurDis, f32 soundSpeed, u32 flags, u8 vol)
{
    if (!g_sndActive) return 0;
    hwDisableIrq();
    li->next = g_s3dListenerRoot;
    if (g_s3dListenerRoot) g_s3dListenerRoot->prev = li;
    li->prev = NULL;
    g_s3dListenerRoot = li;
    li->pos = *pos;
    li->dir = *dir;
    li->heading = *heading;
    li->up.x = -up->x;
    li->up.y = -up->y;
    li->up.z = -up->z;
    li->surroundDisFront = frontSurDis;
    li->surroundDisBack = backSurDis;
    li->soundSpeed = soundSpeed;
    s3dCalcListenerMatrix(li);
    li->flags = flags;
    li->vol = (f32)vol / 127.0f;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058B021, sndAddListener);

// 0058b143
u32 __fastcall sndRemoveListener(SND_LISTENER* li)
{
    if (!g_sndActive) return 0;
    hwDisableIrq();
    if (li->next) li->next->prev = li->prev;
    if (li->prev == NULL) g_s3dListenerRoot = li->next;
    else li->prev->next = li->next;
    hwEnableIrq();
    return 1;
}
RE_HOOK(0x0058B143, sndRemoveListener);

// ---- per-frame update ----

// 0058b466
void __cdecl s3dClearGroupLists(void)
{
    g_s3dNumGroups = 0;
    g_s3dNumStartNodes = 0;
    g_s3dNumRunNodes = 0;
}
RE_HOOK(0x0058B466, s3dClearGroupLists);

// 0058b480: insert a playing emitter into its group's run list (ascending volume)
void __fastcall s3dAddRunning(SND_EMITTER* em, f32 vol)
{
    s32 g = 0;
    while (g < (s32)g_s3dNumGroups && em->groupId != g_s3dGroups[g].groupId) g++;
    if (g == g_s3dNumGroups) {
        g_s3dGroups[g].startList = NULL;
        g_s3dGroups[g].runList = NULL;
        g_s3dGroups[g].groupId = em->groupId;
        g_s3dNumGroups++;
    }
    S3D_RUN_NODE* prev = NULL;
    S3D_RUN_NODE* cur;
    for (cur = g_s3dGroups[g].runList; cur != NULL && cur->vol <= vol; cur = cur->next) prev = cur;
    S3D_RUN_NODE* n = &g_s3dRunNodes[g_s3dNumRunNodes];
    if (prev == NULL) g_s3dGroups[g].runList = n;
    else prev->next = n;
    n->next = cur;
    n->em = em;
    n->vol = vol;
    g_s3dNumRunNodes++;
}
RE_HOOK(0x0058B480, s3dAddRunning);

// 0058b5d7: queue a start request in the group's start list (descending volume); 0 when the tables are
// full (32 groups, 32 requests)
u8 __fastcall s3dAddStartRequest(SND_EMITTER* em, f32 vol, f32 pan, f32 yUnused, f32 span, f32 doppler)
{
    s32 g = 0;
    while (g < (s32)g_s3dNumGroups && em->groupId != g_s3dGroups[g].groupId) g++;
    if (g == g_s3dNumGroups) {
        if (g_s3dNumGroups == 0x20) return 0;
        g_s3dGroups[g].startList = NULL;
        g_s3dGroups[g].runList = NULL;
        g_s3dGroups[g].groupId = em->groupId;
        g_s3dNumGroups++;
    }
    if (g_s3dNumStartNodes == 0x20) return 0;
    S3D_START_NODE* n = &g_s3dStartNodes[g_s3dNumStartNodes];
    S3D_START_NODE* cur = g_s3dGroups[g].startList;
    if (cur == NULL) {
        n->next = g_s3dGroups[g].startList;
        g_s3dGroups[g].startList = n;
    } else {
        while (cur->next != NULL && vol <= cur->vol) cur = cur->next;
        n->next = cur->next;
        cur->next = n;
    }
    n->em = em;
    n->doppler = doppler;
    n->pan = pan;
    n->unused = yUnused;
    n->span = span;
    n->vol = vol;
    g_s3dNumStartNodes++;
    return 1;
}
RE_HOOK(0x0058B5D7, s3dAddStartRequest);

// 0058b7b6: start queued emitters when their group has room, or when they are louder than the quietest
// running one by more than 0.08 (more than 0.15 starts at once, else after 20 frames)
void __cdecl s3dStartPending(void)
{
    for (s32 g = 0; g < (s32)g_s3dNumGroups; g++) {
        for (S3D_START_NODE* n = g_s3dGroups[g].startList; n != NULL; n = n->next) {
            if (g_s3dGroups[g].runList != NULL) {
                f32 diff = n->vol - g_s3dGroups[g].runList->vol;
                if (!(diff > 0.08f)) continue;
                if (diff > 0.15f) {
                    n->em->restartCnt = 0;
                } else {
                    n->em->restartCnt++;
                    if (n->em->restartCnt < 0x14) continue;
                }
            }
            SND_EMITTER* em = n->em;
            em->vid = synthFXStart(em->fxId, 0x7f, 0x40);
            if (em->vid == 0xffffffff) {
                if (!(em->flags & 2)) {
                    em->flags |= 0x40000;
                    em->flags &= 0xfffdffff;
                }
            } else {
                em->flags |= 0x100000;
                em->fadeIn = 0.0f;
                s3dSetFXParams(em, n->vol, n->pan, n->unused, n->span, n->doppler);
                em->flags &= 0xfffdffff;
                if (g_s3dGroups[g].runList != NULL) g_s3dGroups[g].runList = g_s3dGroups[g].runList->next;
            }
        }
    }
}
RE_HOOK(0x0058B7B6, s3dStartPending);

// 0058b1a1: per-frame emitter update
void __cdecl s3dHandle(void)
{
    f32 vol, doppler, pan, y, span;
    s3dClearGroupLists();
    SND_EMITTER* next;
    for (SND_EMITTER* cur = g_s3dEmitterRoot; cur != NULL; cur = next) {
        next = cur->next;
        if (cur->flags & 0x40000) {
            s3dRemoveEmitter(cur);
            continue;
        }
        if (cur->flags & 0x20001) s3dCalcEmitter(cur, &vol, &doppler, &pan, &y, &span);
        if (cur->flags & 0x80000) {
            if (vol != 0.0f) {
                cur->flags &= 0xfff7ffff;
                cur->flags |= 0x20000;
            }
            continue;
        }
        if (!(cur->flags & 0x20000)) {
            cur->vid = sndFXCheck(cur->vid);
            if (cur->vid == 0xffffffff) {
                if (!(cur->flags & 2)) cur->flags |= 0x40000;
                else cur->flags |= 0x20000;
            }
        } else if (vol == 0.0f && (cur->flags & 4)) {
            cur->flags |= 0x80000;
            cur->flags &= 0xfffdffff;
        } else if (!(cur->flags & 1)) {
            cur->vid = synthFXStart(cur->fxId, 0x7f, 0x40);
            if (cur->vid == 0xffffffff) {
                if (cur->flags & 2) continue;
                cur->flags |= 0x40000;
                cur->flags &= 0xfffdffff;
            }
        } else {
            if (s3dAddStartRequest(cur, vol, pan, y, span, doppler)) continue;
        }
        if (cur->vid != 0xffffffff) {
            if (cur->flags & 1) s3dAddRunning(cur, vol);
            if (vol == 0.0f && (cur->flags & 4)) {
                cur->flags |= 0x80000;
                synthFXKeyOff(cur->vid);
                cur->vid = 0xffffffff;
            } else {
                s3dSetFXParams(cur, vol, pan, y, span, doppler);
            }
        }
        if ((cur->flags & 0x100000) && (cur->fadeIn += 0.3f, 1.0f <= cur->fadeIn)) cur->flags &= 0xffefffff;
    }
    s3dStartPending();
}
RE_HOOK(0x0058B1A1, s3dHandle);

// 0058b971 / 0058b98a
void __cdecl s3dInit(void)
{
    g_s3dEmitterRoot = NULL;
    g_s3dListenerRoot = NULL;
}
RE_HOOK(0x0058B971, s3dInit);
void __cdecl s3dExit(void) {}
RE_HOOK(0x0058B98A, s3dExit);
