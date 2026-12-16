// score.c (funcmap: 0x0047a310..0x0047f124): the HUD object (Hud_*) and small helpers.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
// Not decompiled yet: Hud_SetupFace, Hud_Handler, Hud_Layout, Hud_DrawHealth, Hud_UpdateTimers,
// Hud_PauseInput, Hud_UpdateMenu and Hud_Draw (bound by address below where needed).
#include "re/hook.h"
#include "simulation/object.h"
#include "simulation/sim.h"            // Obj_Create, msg_SendToList
#include "renderer/renderfx.h"       // ParticleEmitterParams

RE_FUNC(0x0059EC10, char*, __cdecl, score_strcpy, (char* dst, const char* src));
RE_FUNC(0x00587390, s32, __stdcall, gsys_ResourceExists, (s32 group, char* name));
RE_FUNC(0x0047A6B5, s32, __cdecl, Hud_Handler, (GameObj* obj, s16 msg, void* data));
RE_FUNC(0x00474B52, void, __cdecl, Particle_InitParams, (ParticleEmitterParams* p, void* frame, s32 unused));
RE_FUNC(0x00473344, u16, __cdecl, Particle_CreateEmitter, (ParticleEmitterParams* params));
RE_FUNC(0x00473404, void, __cdecl, Particle_AttachEmitter, (u16 id, u16 objId, f32* offset, f32 velInherit));
RE_FUNC(0x004778B0, void, __cdecl, Radar_Reset, (void));

#define g_LevelResGroup     RE_GLOBAL(0x007051F0, s32)
#define g_CurrentLevel      RE_GLOBAL(0x00704264, u32)
#define g_HudObj            RE_GLOBAL(0x0064BA60, u16)   // the HUD object's id
#define g_HudNumGoals       RE_GLOBAL(0x00704947, u8)    // set goal slots of the level
#define g_HudMessage        RE_GLOBAL(0x00704CBC, s32)   // text passed with Hud_ShowMessage
#define g_LevelGoalSlots    ((u8*)0x005FA218)            // 4 bytes per level
#define g_ExplosionTex      ((u16*)0x00704120)           // "explo2_IMGS" frames
#define g_particleColors    RE_GLOBAL(0x00704CC8, u32*)
#define g_PlayerHealth(p)   (*(f32*)(0x00704D40 + (p) * 0x2A0 + 0xC4))
#define g_PlayerMaxHealth(p) (*(f32*)(0x00704D40 + (p) * 0x2A0 + 0xC8))

// 0x0047a310: copies src (if any) to out, then replaces the first character of the file name
// (after the last '/') with the digit '0' + n. Returns 1 if that resource exists in the level
// group; otherwise restores the character and returns 0.
u8 __cdecl Hud_ResolveName(char* out, char* src, s8 n)
{
    if (src != NULL)
        score_strcpy(out, src);
    char* name = out;
    for (s32 i = 0; out[i] != 0; i++) {
        if (out[i] == '/')
            name = &out[i + 1];
    }
    char saved = *name;
    *name = (char)(n + '0');
    if (gsys_ResourceExists(g_LevelResGroup, out) != 1) {
        *name = saved;
        return 0;
    }
    return 1;
}
RE_HOOK(0x0047A310, Hud_ResolveName);

// 0x0047a664: sets the material of a HUD sprite polygon (hidden with flag 0x100 when id is
// 0xffff) and copies its 4-byte colour.
void __cdecl Hud_SetText(void* item, u16 id, void* arg)
{
    u8* p = item;
    if (id != 0xffff) {
        *(u32*)(p + 0x28) = (u32)id << 16;
        *(u32*)(p + 0x20) &= ~0x100u;
        *(u32*)(p + 0x44) = *(u32*)arg;
    } else {
        *(u32*)(p + 0x20) |= 0x100;
    }
}
RE_HOOK(0x0047A664, Hud_SetText);

// 0x0047eecc: counts the level's goal slots and creates the HUD object.
void __cdecl Hud_Create(void)
{
    s32 n = 0;
    for (s32 i = 0; i < 4; i++) {
        if (g_LevelGoalSlots[g_CurrentLevel * 4 + i] != 0)
            n++;
    }
    g_HudNumGoals = (u8)n;
    g_HudObj = Obj_Create(Hud_Handler, NULL, 4, 100);
}
RE_HOOK(0x0047EECC, Hud_Create);

// 0x0047ef36
void __cdecl Hud_Reset(void)
{
    msg_SendToList(g_HudObj, 0xc, NULL);
    Radar_Reset();
}
RE_HOOK(0x0047EF36, Hud_Reset);

// 0x0047ef53: message 5 to the HUD with &a; the text goes through g_HudMessage.
void __cdecl Hud_ShowMessage(s32* text, u8 a)
{
    g_HudMessage = *text;
    msg_SendToList(g_HudObj, 5, &a);
}
RE_HOOK(0x0047EF53, Hud_ShowMessage);

// 0x0047ef78: health / max health, 0 when dead.
f32 __cdecl Player_GetHealthFraction(s32 player)
{
    if (g_PlayerHealth(player) <= 0.0f)
        return 0.0f;
    return g_PlayerHealth(player) / g_PlayerMaxHealth(player);
}
RE_HOOK(0x0047EF78, Player_GetHealthFraction);

// 0x0047efc0: damage smoke emitter at `at`, attached to objId unless 0xffff. life < 0 makes
// plain fire sprites (20 explosion frames, no colours) with life -life. Particle size grows from
// size/8 to size/6.
u16 __cdecl Craft_SpawnSmoke(u16 objId, ObjBody* at, f32 life, f32 rate, f32 size)
{
    ParticleEmitterParams p;
    Particle_InitParams(&p, at, 0);
    p.frames = g_ExplosionTex;
    p.numFrames = 0xb;
    p.pad6e = 0x1e00;
    p.colors = g_particleColors + 0x10;
    p.numColors = 0x10;
    p.flags |= 0x18;
    if (life < 0.0f) {
        p.numFrames = 0x14;
        p.pad6e = 0;
        p.colors = NULL;
        p.numColors = 0;
        p.flags &= 0xffef;
        life = -life;
    }
    p.sizeStart = (u16)(s32)(size / 8.0f * 256.0f);
    p.sizeEnd = (u16)(s32)(size / 6.0f * 256.0f);
    p.unk58 = 1.0f;
    p.vel[2] = 0.0f;
    p.vel[0] = p.vel[2];
    p.vel[1] = 0.0f;
    p.spreadDir = 0;
    p.spreadSide = 0;
    p.spawnRadius = 0.0f;
    p.drag = 0.8f;
    p.meshFlags |= 0x9000000;
    p.rate = rate;
    p.life = life;
    u16 id = Particle_CreateEmitter(&p);
    if (objId != 0xffff) {
        f32 offset[3] = { 0.0f, 0.0f, 0.0f };
        Particle_AttachEmitter(id, objId, offset, 0.0f);
    }
    return id;
}
RE_HOOK(0x0047EFC0, Craft_SpawnSmoke);
