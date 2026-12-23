// Animation library "asys" (0x00583920..0x00583f5d): hierarchical node animation used by the walkers
// (ATAT/ATST/...). A clip (AsysData) holds tracks; a track animates one node of a model's node
// tree. A handle (1..32) names an instance (AsysSlot) that binds a clip to the matrices of a node tree.
#include "re/hook.h"
#include "hal/hal.h"

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void, __stdcall, gsys_free, (void* ptr));
void __fastcall asys_Sample(u32 handle, u32 track, f32 u);
RE_FUNC(0x00568F60, void, __fastcall, hal_QuatSlerp, (HalQuat* a, HalQuat* b, f32 t, HalQuat* out));
RE_FUNC(0x00568E40, void, __fastcall, hal_QuatToMtx, (HalQuat* q, HalMatrix* m));

// Clip file. In a 32-bit build asys_Relocate makes its offsets pointers, as in the original; others keep the offsets.
// asys_Ref is what one points to, NULL for 0.
typedef u32 AsysRef;
enum { ASYSKEY_POSITION = 1, ASYSKEY_SCALE = 2, ASYSKEY_ROTATION = 4, ASYSKEY_OFFSET = 8 };
typedef struct AsysNodeAnim {       // 0x1c bytes
    u32  numKeys;                   // +0x00
    u8   keyFlags;                  // +0x04 which value arrays are per key: ASYSKEY_*
    u8   pad_05[3];
    AsysRef keyTimes;               // +0x08 s16 each
    AsysRef positions;              // +0x0c key value arrays: s16 x, y, z
    AsysRef scales;                 // +0x10 s16 x, y, z
    AsysRef rotations;              // +0x14 s16 x, y, z, w
    AsysRef offsets;                // +0x18 s16 x, y, z
} AsysNodeAnim;

typedef struct AsysTrack {          // 0x10 bytes: one animation (e.g. "walk") of the clip
    AsysRef nodes;                  // +0x00 AsysNodeAnim, one per animated node
    u32  unk_04, unk_08;
    u16  unk_0c;
    u16  numNodes;                  // +0x0e
} AsysTrack;

typedef struct AsysData {
    u32  numTracks;                 // +0x00
    AsysRef tracks;                 // +0x04 AsysTrack
} AsysData;
RE_LAYOUT(AsysNodeAnim, 0x1c);
RE_LAYOUT(AsysTrack, 0x10);
RE_LAYOUT(AsysData, 8);

static inline void* asys_Ref(const AsysData* data, AsysRef ref)
{
    if (sizeof(void*) == 4)
        return (void*)(uintptr_t)ref;
    return ref != 0 ? (u8*)data + ref : NULL;
}

// Per-track playback state of an instance.
typedef struct AsysNodeState {      // 8 bytes per node
    s32  key;
    f32  frac;
} AsysNodeState;

typedef struct AsysTrackState {     // 0x10 bytes
    f32  time;                      // +0x00 written by asys_SetTime
    f32  length;                    // +0x04 seconds (default 1.0)
    u8   enabled;                   // +0x08
    u8   pad[3];
    AsysNodeState *nodes;               // +0x0c
} AsysTrackState;
RE_LAYOUT32(AsysTrackState, 0x10);

typedef struct AsysSlot {           // 0x14 bytes
    HalMatrix **targets;            // +0x00 per-node matrix pointers (flattened node tree)
    u32  numTargets;                // +0x04
    AsysData *data;                     // +0x08
    AsysTrackState *state;              // +0x0c
    u8   inUse;                     // +0x10
    u8   ownsTargets;               // +0x11 targets array allocated by asys_Create
    u8   pad[2];
} AsysSlot;
RE_LAYOUT32(AsysSlot, 0x14);

#define ASYS_MAX 32
RE_VAR(0x006DE2E8, AsysSlot[32], g_asysSlots);  // handle h -> g_asysSlots[h - 1]
RE_VAR_DEF(0x006DE2E8, 0x280, AsysSlot[32], g_asysSlots);
RE_VAR(0x006DE568, HalMatrix**, g_asysFlatPtr);
RE_VAR_DEF(0x006DE568, 0x4, HalMatrix**, g_asysFlatPtr);

// 00583920
u32 asys_Init(void)
{
    for (u16 i = 0; i < ASYS_MAX; i++) {
        g_asysSlots[i].targets = NULL;
        g_asysSlots[i].numTargets = 0;
        g_asysSlots[i].data = NULL;
        g_asysSlots[i].inUse = 0;
    }
    return 1;
}
RE_HOOK(0x00583920, asys_Init);

// 00583cc0
u32 __fastcall asys_IsValid(u32 handle)
{
    return handle != 0 && handle <= ASYS_MAX && g_asysSlots[handle - 1].inUse == 1;
}
RE_HOOK(0x00583CC0, asys_IsValid);

// 00583960: find a free slot and set up per-track state. `numTargets` is a stack argument. Returns the handle or 0.
s32 __fastcall asys_Alloc(HalMatrix** targets, AsysData* data, u32 numTargets)
{
    u32 i;
    for (i = 0; i < ASYS_MAX; i++) {
        if (!g_asysSlots[i].inUse)
            break;
    }
    if (i >= ASYS_MAX)
        return 0;
    AsysSlot* s = &g_asysSlots[i];
    s->targets = targets;
    s->numTargets = numTargets;
    s->data = data;
    s->state = gsys_malloc(data->numTracks * sizeof(AsysTrackState), 0);
    s->inUse = 1;
    s->ownsTargets = 0;
    for (u32 t = 0; t < s->data->numTracks; t++) {
        AsysTrackState* ts = &s->state[t];
        ts->time = 0.0f;
        ts->length = 1.0f;
        ts->enabled = 0;
        ts->nodes = gsys_malloc(numTargets * sizeof(AsysNodeState), 0);
        ts->nodes[0].key = 0;
        ts->nodes[0].frac = 0.0f;
    }
    return (s32)(i + 1);
}
RE_HOOK(0x00583960, asys_Alloc);

// 00583ac0: collect the local matrix (+0x1c) of every node of the tree (depth first: node, children, siblings).
void __fastcall asys_FlattenNodes(HalNode* node)
{
    do {
        *g_asysFlatPtr++ = &node->local;
        if (node->children)
            asys_FlattenNodes(node->children);
        node = node->next;
    } while (node);
}
RE_HOOK(0x00583AC0, asys_FlattenNodes);

// 00583a70: instance a clip on the model's node tree `root`. Returns the handle (0 if no slot is free).
s32 __fastcall asys_Create(HalNode* root, AsysData* data)
{
    u32 n = ((AsysTrack*)asys_Ref(data, data->tracks))->numNodes;
    HalMatrix** flat = gsys_malloc(n * sizeof(HalMatrix*), 0);
    g_asysFlatPtr = flat;
    asys_FlattenNodes(root);
    s32 h = asys_Alloc(flat, data, n);
    if (h)
        g_asysSlots[h - 1].ownsTargets = 1;
    return h;
}
RE_HOOK(0x00583A70, asys_Create);

// 00583b00: turn the file offsets of a clip into pointers (only if not done yet).
void __fastcall asys_Relocate(AsysData* data)
{
    if (sizeof(void*) != 4)
        return;                     // asys_Ref adds the start of the file
    u32 base = (u32)(uintptr_t)data;
    if (!data->tracks)
        return;
    data->tracks += base;
    for (u32 t = 0; t < data->numTracks; t++) {
        AsysTrack* tr = &((AsysTrack*)asys_Ref(data, data->tracks))[t];
        if (!tr->nodes)
            continue;
        tr->nodes += base;
        for (u32 j = 0; j < tr->numNodes; j++) {
            AsysNodeAnim* n = &((AsysNodeAnim*)asys_Ref(data, tr->nodes))[j];
            AsysRef* fields[5] = {&n->keyTimes, &n->positions, &n->scales, &n->rotations, &n->offsets};
            for (int k = 0; k < 5; k++) {
                if (*fields[k])
                    *fields[k] += base;
            }
        }
    }
}
RE_HOOK(0x00583B00, asys_Relocate);

// 00583c00
void __fastcall asys_Free(s32 handle)
{
    AsysSlot* s = &g_asysSlots[handle - 1];
    for (u32 t = 0; t < s->data->numTracks; t++)
        gsys_free(s->state[t].nodes);
    gsys_free(s->state);
    if (s->ownsTargets)
        gsys_free(s->targets);
    s->targets = NULL;
    s->numTargets = 0;
    s->data = NULL;
    s->inUse = 0;
}
RE_HOOK(0x00583C00, asys_Free);

// 00583c80: start playing a track; returns a track handle (handle << 16 | track), 0 if invalid.
s32 __fastcall asys_EnableTrack(s32 handle, s32 track)
{
    if (!asys_IsValid(handle))
        return 0;
    g_asysSlots[handle - 1].state[track].enabled |= 1;
    return (handle << 16) + track;
}
RE_HOOK(0x00583C80, asys_EnableTrack);

// 00583ce0: `trackHandle` as returned by asys_EnableTrack.
void __fastcall asys_DisableTrack(u32 trackHandle)
{
    u32 h = trackHandle >> 16;
    if (asys_IsValid(h))
        g_asysSlots[h - 1].state[trackHandle & 0xffff].enabled = 0;
}
RE_HOOK(0x00583CE0, asys_DisableTrack);

// 00583f20: set the length (seconds) of every track.
void __fastcall asys_SetLength(s32 handle, f32 len)
{
    if (!asys_IsValid(handle))
        return;
    AsysSlot* s = &g_asysSlots[handle - 1];
    for (u32 t = 0; t < s->data->numTracks; t++)
        s->state[t].length = len;
}
RE_HOOK(0x00583F20, asys_SetLength);

// 00583d10 (fastcall, ecx handle, edx track, stack u; ret 4): position every node of `track` on its key list for the
// normalised time u (0..1, scaled by 4096 into the s16 key time domain). Per node the state receives the index of the key
// at or before the time and the fraction towards the next key; a node without keys, or the last key, gets fraction 0.
// A time before the first key gives key -1 and reads the time array one entry early, as in the original.
void __fastcall asys_Sample(u32 handle, u32 track, f32 u)
{
    s16 t = (s16)(s32)(u * 4096.0f);
    AsysSlot* slot = &g_asysSlots[handle - 1];
    AsysData* data = slot->data;
    AsysTrack* tr = &((AsysTrack*)asys_Ref(data, data->tracks))[track];
    AsysNodeState* ns = slot->state[track].nodes;
    for (u32 n = 0; n < tr->numNodes; n++) {
        AsysNodeAnim* node = &((AsysNodeAnim*)asys_Ref(data, tr->nodes))[n];
        s32 numKeys = (s32)node->numKeys;
        if (numKeys == 0) {
            ns[n].key = 0;
            ns[n].frac = 0.0f;
            continue;
        }
        const s16* kt = asys_Ref(data, node->keyTimes);
        // binary search over 1-based positions; kt[pos - 1] is the time of key pos - 1 (zero based)
        s32 pos = (numKeys + 1) >> 1;
        s32 lo = 1, hi = numKeys;
        if (t != kt[pos - 1]) {
            for (;;) {
                if (t >= kt[pos - 1])
                    lo = pos + 1;
                else
                    hi = pos - 1;
                if (lo >= hi) {
                    pos = lo;
                    if (kt[lo - 1] > t)
                        pos = lo - 1;
                    break;
                }
                pos = (hi + lo) >> 1;
                if (t == kt[pos - 1])
                    break;
            }
        }
        s32 key = pos - 1;
        ns[n].key = key;
        if (key == numKeys - 1) {
            ns[n].frac = 0.0f;
        } else {
            s32 a = (s32)t - kt[key];
            s32 b = (s32)kt[key + 1] - kt[key];
            ns[n].frac = (f32)((long double)a / (long double)b);
        }
    }
    slot->state[track].time = u;
}
RE_HOOK(0x00583D10, asys_Sample);

// 00583f70 (fastcall, ecx handle): for every enabled track of the clip, build each node's matrix from the sampled keys.
// A node has a position, a scale, a rotation quaternion and a second offset, each either constant (key 0) or interpolated
// between the sampled key and the next one (keyFlags bit set). Positions and offsets are in 1/256 units, scales and
// quaternion components in 1/4096. The matrix is the rotation with its columns scaled, and the translation is
// offset + position - R * position, so the node rotates about its position.
// Forces a value through a 32-bit store so that x87 excess precision cannot leak into later arithmetic.
static f32 asys_Round(f32 v)
{
    volatile f32 r = v;
    return r;
}

// Returns the x component unrounded (the original keeps it on the x87 stack for the offset).
static long double asys_Vec3s(const s16* v, s32 a, s32 b, f32 f0, f32 f1, bool lerp, f32 k, f32 out[3])
{
    if (!lerp) {
        out[0] = (f32)v[0] * k;
        out[1] = (f32)v[1] * k;
        out[2] = (f32)v[2] * k;
        return (long double)v[0] * k;
    }
    const s16* pa = v + a * 3;
    const s16* pb = v + b * 3;
    long double x = ((long double)pa[0] * f0 + (long double)pb[0] * f1) * k;
    out[0] = (f32)x;
    out[1] = (f32)(((long double)pb[1] * f1 + (long double)pa[1] * f0) * k);
    out[2] = (f32)(((long double)pb[2] * f1 + (long double)pa[2] * f0) * k);
    return x;
}

void __fastcall asys_Apply(s32 handle)
{
    if (!asys_IsValid(handle))
        return;
    AsysSlot* slot = &g_asysSlots[handle - 1];
    for (u32 t = 0; t < slot->data->numTracks; t++) {
        if (slot->state[t].enabled != 1)
            continue;
        AsysData* data = slot->data;
        AsysTrack* tr = &((AsysTrack*)asys_Ref(data, data->tracks))[t];
        for (u32 n = 0; n < tr->numNodes; n++) {
            AsysNodeAnim* node = &((AsysNodeAnim*)asys_Ref(data, tr->nodes))[n];
            AsysNodeState* ns = &slot->state[t].nodes[n];
            f32* out = (f32*)slot->targets[n];
            s32 k0 = ns->key;
            s32 k1 = (k0 == (s32)node->numKeys - 1) ? k0 : k0 + 1;
            f32 f1 = ns->frac;
            f32 f0 = 1.0f - f1;
            u8 fl = node->keyFlags;
            f32 pos[3], scl[3], off[3];
            long double offX;
            asys_Vec3s(asys_Ref(data, node->positions), k0, k1, f0, f1, fl & ASYSKEY_POSITION, 1.0f / 256.0f, pos);
            asys_Vec3s(asys_Ref(data, node->scales), k0, k1, f0, f1, fl & ASYSKEY_SCALE, 1.0f / 4096.0f, scl);
            const s16* qk = asys_Ref(data, node->rotations);
            HalQuat qa, qb, qr;
            HalQuat* q = &qa;
            if (!(fl & ASYSKEY_ROTATION)) {
                qa.x = (f32)qk[0] * (1.0f / 4096.0f);
                qa.y = (f32)qk[1] * (1.0f / 4096.0f);
                qa.z = (f32)qk[2] * (1.0f / 4096.0f);
                qa.w = (f32)qk[3] * (1.0f / 4096.0f);
            } else {
                qa.x = (f32)qk[k0 * 4] * (1.0f / 4096.0f);
                qa.y = (f32)qk[k0 * 4 + 1] * (1.0f / 4096.0f);
                qa.z = (f32)qk[k0 * 4 + 2] * (1.0f / 4096.0f);
                qa.w = (f32)qk[k0 * 4 + 3] * (1.0f / 4096.0f);
                qb.x = (f32)qk[k1 * 4] * (1.0f / 4096.0f);
                qb.y = (f32)qk[k1 * 4 + 1] * (1.0f / 4096.0f);
                qb.z = (f32)qk[k1 * 4 + 2] * (1.0f / 4096.0f);
                qb.w = (f32)qk[k1 * 4 + 3] * (1.0f / 4096.0f);
                hal_QuatSlerp(&qa, &qb, f1, &qr);
                q = &qr;
            }
            HalMatrix rot;
            hal_QuatToMtx(q, &rot);
            offX = asys_Vec3s(asys_Ref(data, node->offsets), k0, k1, f0, f1, fl & ASYSKEY_OFFSET, 1.0f / 256.0f, off);
            // The translation is accumulated at x87 precision, with the z product left unrounded, as the original does.
            for (int r = 0; r < 3; r++) {
                out[r * 3] = asys_Round(rot.m[r * 3] * scl[0]);
                out[r * 3 + 1] = asys_Round(rot.m[r * 3 + 1] * scl[1]);
                volatile long double zProd = (long double)rot.m[r * 3 + 2] * scl[2];
                out[r * 3 + 2] = (f32)zProd;
                long double sum = (r == 0 ? offX : (long double)off[r]) + pos[r];
                sum -= (long double)out[r * 3] * pos[0];
                sum -= (long double)out[r * 3 + 1] * pos[1];
                sum -= zProd * pos[2];
                out[9 + r] = (f32)sum;
            }
        }
    }
}
RE_HOOK(0x00583F70, asys_Apply);

// 00583e90: sample every track at time `t` (clamped to 0..length, normalised by the length).
void __fastcall asys_SetTime(s32 handle, f32 t)
{
    if (!asys_IsValid(handle))
        return;
    AsysSlot* s = &g_asysSlots[handle - 1];
    for (u32 i = 0; i < s->data->numTracks; i++) {
        f32 len = s->state[i].length;
        f32 x;
        if (t < 0.0f)
            x = 0.0f;
        else if (t <= len)
            x = t;
        else
            x = len;
        asys_Sample(handle, i, x / len);
    }
}
RE_HOOK(0x00583E90, asys_SetTime);
