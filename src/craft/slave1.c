// Slave I: see slave1.h. The model comes from assets/slave1 (export.py writes the two package files from the .blend).
#ifdef RE_SLAVE1
#include "craft/slave1.h"
#include "craft/craft_anim.h"
#include "main/camera.h"
#include "craft/craft_tuning.h"
#include "main/sim.h"
#include <string.h>

ModelNamedObj* __cdecl Model_FindNamed2C(ModelInst* inst, char* name);     // main/object.c

bool g_Slave1Selected;

void sndFXAtLeastVoices(u16 fxId, u8 n);     // musyx/fx.c

void Slave1_AddEngine(void* emitter, void* pos, void* vel, u8 volume)
{
    enum { FX_SHUTTLE = 0x39, GROUP = 0x139 };      // the game plays this one once at a time, and the loudest of a group
    sndFXAtLeastVoices(FX_SHUTTLE, 3);
    sndAddEmitterEx((SND_EMITTER*)emitter, pos, vel, 14.0f, 0.4f, 0xf, FX_SHUTTLE, GROUP, volume, 0);
}

// .incbin with the files' folder from CMake
#define EMBED(name, file)                                                                                       \
    __asm__(".section .rdata_slave1,\"" EMBED_FLAGS "\"\n.balign 4\n" EMBED_SYM(name) ":\n.incbin \"" RE_SLAVE1_DIR "/" file "\"\n" \
            EMBED_SYM(name) "_end:\n.text\n");                                                                   \
    extern const u8 name[] __asm__(EMBED_SYM(name));                                                             \
    extern const u8 name##_end[] __asm__(EMBED_SYM(name) "_end")
#define EMBED_SYM(name) "re_" #name
#ifdef _WIN32
#define EMBED_FLAGS "dr"
#else
#define EMBED_FLAGS "a"
#endif
EMBED(slave1_hmt, "slave1.hmt");
EMBED(slave1_hob, "slave1.hob");

const void* Slave1_File(const char* file, u32* size)
{
    if (strcmp(file, SLAVE1_MODEL "_HMT") == 0) {
        *size = (u32)(slave1_hmt_end - slave1_hmt);
        return slave1_hmt;
    }
    if (strcmp(file, SLAVE1_MODEL "_HOB") == 0) {
        *size = (u32)(slave1_hob_end - slave1_hob);
        return slave1_hob;
    }
    return NULL;
}

// A texture of a .HMT file by name; its record has offsets to pixels (+0), palette (+0x20) and name (+0x24), and the size
// (+0x28), format and transparent colour from +0x2c on.
static u8* Hmt_FindTexture(const u8* hmt, const char* name)
{
    const u8* table = hmt + *(const u32*)(hmt + 4);
    for (u32 i = 0; i < *(const u16*)table; i++) {
        const u8* t = table + 4 + i * 0x34;
        if (strncmp((const char*)hmt + *(const u32*)(t + 0x24), name, 15) == 0)
            return (u8*)t;
    }
    return NULL;
}

void Slave1_TakePilot(u8* hmt, const u8* xwing)
{
    static const char* const names[2][2] = {{"s1_pilot_frnt", "pilot_frnt"}, {"s1_pilot_sd", "pilot_sd"}};
    for (s32 i = 0; i < 2; i++) {
        const u8* to = Hmt_FindTexture(hmt, names[i][0]);
        const u8* from = Hmt_FindTexture(xwing, names[i][1]);
        // the same size, format (16 colours) and transparent colour
        if (to == NULL || from == NULL || memcmp(to + 0x28, from + 0x28, 12) != 0)
            continue;
        memcpy(hmt + *(const u32*)(to + 0x20), xwing + *(const u32*)(from + 0x20), 16 * 3);
        memcpy(hmt + *(const u32*)to, xwing + *(const u32*)from, *(const u16*)(to + 0x28) / 2 * *(const u16*)(to + 0x2a));
    }
}

void Slave1_SetWings(void* inst, f32 left, f32 right)
{
    void* info;
    void* node = Model_FindNode(inst, "f_trns_l", &info);
    if (node != NULL)
        Naboo_AnimFlap(node, info, -left);
    node = Model_FindNode(inst, "f_trns_r", &info);
    if (node != NULL)
        Naboo_AnimFlap(node, info, -right);
}

#define WING_PITCH 28.0f   // degrees at full stick
#define WING_ROLL  32.0f
#define WING_RATE  160.0f  // degrees per second

static f32 Wing_Step(f32 now, f32 want, f32 step)
{
    if (want > now + step)
        return now + step;
    if (want < now - step)
        return now - step;
    return want;
}

void Slave1_FlyWings(void* inst, s32 player, bool controlled, f32 dt)
{
    static f32 left, right;
    f32 pitch = 0.0f, roll = 0.0f;
    if (controlled) {
        pitch = -g_CtrlAxes[player][0] * WING_PITCH;   // axis 0 > 0: nose down
        if (g_PlayerCtrlFlags[player] & CTRLF_INVERT_PITCH)
            pitch = -pitch;
        roll = g_CtrlAxes[player][1] * WING_ROLL;      // axis 1 > 0: right
    }
    left = Wing_Step(left, pitch - roll, WING_RATE * dt);
    right = Wing_Step(right, pitch + roll, WING_RATE * dt);
    Slave1_SetWings(inst, left, right);
}

// How far the engines burn, 0..1: the halos grow and the flames get longer. The meshes are eng_a and eng_b of the model
// (glow_quads in export.py: quads, of the flames' the last two corners are the tip).
void Slave1_SetThrust(void* inst, f32 thrust)
{
    static u32 noise = 1;
    for (s32 k = 0; k < 2; k++) {
        ModelNamedObj* named = Model_FindNamed2C((ModelInst*)inst, (char*)(k == 0 ? "eng_a" : "eng_b"));
        if (named == NULL)
            continue;
        HalObject* obj = named->fn;
        s16* v = (s16*)obj->verts;
        // The rest positions are in the embedded file, at the same place.
        const u8* def = slave1_hob + 8;
        const u32 at = *(const u32*)(slave1_hob + *(const u32*)(def + 0x2c) + (u32)k * 12);
        const s16* rest = (const s16*)(slave1_hob + *(const u32*)(slave1_hob + at + 0x24));
        obj->flags &= ~HALOBJ_CACHE;   // the vertices change every frame
        for (u32 q = 0; q + 4 <= obj->numVerts; q += 4) {
            noise = noise * 1103515245u + 12345u;
            const f32 flicker = 1.0f - (f32)(noise >> 16 & 0xff) / 255.0f * (k == 0 ? 0.08f : 0.16f);
            const f32 size = thrust <= 0.0f ? 0.0f : (k == 0 ? 0.6f + 0.4f * thrust : thrust) * flicker;
            for (s32 c = 0; c < 3; c++) {
                const f32 base = k == 0 ? (rest[q * 4 + c] + rest[(q + 2) * 4 + c]) * 0.5f : 0.0f;   // the halo's centre
                for (u32 i = 0; i < 4; i++) {
                    const f32 from = k == 0 ? base : rest[(q + (i == 3 ? 0 : i == 2 ? 1 : i)) * 4 + c];   // the flame's root
                    v[(q + i) * 4 + c] = (s16)(from + (rest[(q + i) * 4 + c] - from) * size);
                }
            }
        }
    }
}

CameraDef* Slave1_Cameras(const CameraDef* naboo)
{
    static CameraDef cams[16];
    memcpy(cams, naboo, sizeof(cams));
    cams[1].offset.y = -4.6f;         // just over the top of the ship
    cams[2].offset.y = -5.1f;         // behind and above, the ship below the middle of the screen
    cams[2].offset.z = -6.1f;
    cams[2].targetOffset.y = -1.6f;
    cams[3].offset.y = -7.0f;         // the same from farther away
    cams[3].offset.z = -8.6f;
    cams[3].targetOffset.y = -1.8f;
    cams[4].offset.y = -5.1f;
    for (s32 i = 1; i <= 4; i++) {
        // Start where the camera will settle. A chase camera must not start nearer to its point than the distance it keeps
        // (0.375): it would fly into the point instead of backing off. `pos` is in other units, see Camera_SetupForCraft.
        cams[i].pos.x = 0.0f;
        cams[i].pos.y = cams[i].offset.y * 0.046875f * 4.0f;
        cams[i].pos.z = (cams[i].offset.z * 0.046875f - 0.6f) * 4.0f;
    }
    cams[5].offset.z = 13.0f;         // the looks back and to the sides, from outside the hull
    cams[9].offset.z = 10.0f;
    cams[12].offset.y = -14.0f;
    return cams;
}
#endif
