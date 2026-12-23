// PC_force/PC_cifr.c: Immersion IFC project wrapper (Cifr_*) and the game's force
// feedback effect table (FF_*). Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "gsys/base.h"
#include "gsys/input.h"
#include "main/game_flags.h"

#include <string.h>
#ifdef RE_SDL
#include "sdl/input.h"
#endif

#define g_FFDisabled     RE_GLOBAL(0x007ACFA8, u8)
RE_VAR(0x007ACFAC, GsysJoystick[4], g_Joysticks);
RE_VAR(0x00653130, void *, g_CifrDevice);  // IDirectInputDevice2 of joystick 0
RE_VAR_DEF(0x00653130, 0x4, void *, g_CifrDevice);
RE_VAR(0x00653134, void *, g_CifrDevice1);  // IDirectInputDevice of joystick 0
RE_VAR_DEF(0x00653134, 0x4, void *, g_CifrDevice1);
RE_VAR(0x00653158, CifrProject, g_CifrProject);
RE_VAR_DEF(0x00653158, 0x900, CifrProject, g_CifrProject);
#define g_FFEffectPlaying RE_ARRAY(0x00653140, u8)            // 19 effect ids
#define g_CifrLoadedSet  RE_GLOBAL(0x006090E0, u8)            // 9 = none
RE_VAR(0x00608F58, const char*[20], g_CifrEffectNames);  // 19 names
#define g_CifrGroupEnds  RE_ARRAY(0x00608FA8, s32)            // 6 entries
#define g_GameFlags      RE_GLOBAL(0x00704240, u32)
#define g_CtrlRumble     RE_ARRAY(0x007068C0, f32)            // [0] left/primary, [1] right/secondary
// IFC (IFORCE2.DLL) imports, called through the IAT.
typedef void** (__stdcall *IfCreateEffectsFn)(void* project, const char* name, void* effect);
typedef u8     (__stdcall *IfReleaseEffectsFn)(void* project, void** effects);
typedef void   (__stdcall *IfReleaseProjectFn)(void* project);
typedef void*  (__stdcall *IfLoadProjectFileFn)(const char* path, void* device);
#define IF_CreateEffects   RE_IMPORT(0x005BF04C, IfCreateEffectsFn, _IFCreateEffects, 12)
#define IF_ReleaseEffects  RE_IMPORT(0x005BF050, IfReleaseEffectsFn, _IFReleaseEffects, 8)
#define IF_ReleaseProject  RE_IMPORT(0x005BF054, IfReleaseProjectFn, _IFReleaseProject, 4)
#define IF_LoadProjectFile RE_IMPORT(0x005BF058, IfLoadProjectFileFn, _IFLoadProjectFile, 8)

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void,  __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x0059EC10, char*, __cdecl,   CRT_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059DCF0, void,  __cdecl,   CRT_assertfail, (const char* expr, const char* file, int line));

#define VT(obj, off) (*((void***)(obj)))[(off) / 4]
typedef int (__stdcall *EffGetParamsFn)(void* self, void* eff, u32 flags);
typedef int (__stdcall *EffSetParamsFn)(void* self, void* eff, u32 flags);
typedef int (__stdcall *EffStartFn)(void* self, u32 iterations, u32 flags);
typedef int (__stdcall *EffVoidFn)(void* self);
typedef int (__stdcall *EffStatusFn)(void* self, u32* status);
typedef int (__stdcall *EffGuidFn)(void* self, void* guid);

u8 __cdecl Cifr_ReleaseEffect(CifrEffect* e, void* project);
s32 __cdecl Cifr_ReleaseAllEffects(CifrProject* p);
void __cdecl Cifr_InitEffectParams(CifrEffect* e);
u8 __cdecl Cifr_IsEffectPlaying(CifrEffect* e);
s32 __cdecl Cifr_GetDirection(CifrEffect* e);
u32 __cdecl Cifr_GetGain(CifrEffect* e);
u32 __cdecl Cifr_GetDuration(CifrEffect* e);

// 004de035: reset the DIEFFECT header (size 0x34, flags 0x21, 32 axes) and free the type buffer.
void __cdecl Cifr_InitEffectParams(CifrEffect* e)
{
    memset(&e->diSize, 0, CIFR_DIEFFECT_SIZE);
    e->diSize = CIFR_DIEFFECT_SIZE;
    e->diFlags = 0x21;
    e->axisCount = 0x20;
    e->directionPtr = e->direction;
    e->axesPtr = e->axes;
    e->envelopePtr = e->envelope;
    memset(e->envelope, 0, 0x14);
    e->envelope[0] = 0x14;
    if (e->typeParams != NULL) {
        gsys_free(e->typeParams);
        e->typeParams = NULL;
    }
}
RE_HOOK(0x004DE035, Cifr_InitEffectParams);

// 004dd500: clear the project and its 6 slots; cache joystick 0's device pointers.
void __cdecl Cifr_ResetProject(CifrProject* p)
{
    if (g_FFDisabled != 0)
        return;
    p->unk_00[0] = 0;
    p->project = NULL;
    p->device = NULL;
    for (int i = 0; i < 6; i++) {
        CifrEffect* e = &p->slots[i];
        e->effectId = -1;
        e->name[0] = 0;
        e->lastId = 0xffffffff;
        e->count = 0;
        e->effects = NULL;
        e->typeParams = NULL;
        Cifr_InitEffectParams(e);
    }
    g_CifrDevice1 = g_Joysticks[0].device;
    g_CifrDevice = g_Joysticks[0].device2;
}
RE_HOOK(0x004DD500, Cifr_ResetProject);

// 004dd5ec
void __cdecl Cifr_ReleaseProject(CifrProject* p)
{
    if (g_FFDisabled != 0)
        return;
    Cifr_ReleaseAllEffects(p);
    if (p->project != NULL)
        IF_ReleaseProject(p->project);
    Cifr_ResetProject(p);
}
RE_HOOK(0x004DD5EC, Cifr_ReleaseProject);

// 004dd62f: load an IFR project; slot i serves effect ids groupEnds[i-1]+1 .. groupEnds[i]. Returns 6 or -1.
s32 __cdecl Cifr_LoadProjectFile(CifrProject* p, const char* path, const s32* groupEnds, const char** names)
{
    if (g_FFDisabled != 0)
        return 0;
    p->project = IF_LoadProjectFile(path, g_CifrDevice);
    if (p->project == NULL)
        return -1;
    for (int i = 0; i < 6; i++) {
        s32 first = 0;
        if (i > 0)
            first = groupEnds[i - 1] + 1;
        p->slots[i].effectId = first;
        CRT_strcpy(p->slots[i].name, names[first]);
        p->slots[i].lastId = (u32)groupEnds[i];
    }
    return 6;
}
RE_HOOK(0x004DD62F, Cifr_LoadProjectFile);

// 004dd82e: create the DI effects for `name` and fetch their parameters into the slot.
u8 __cdecl Cifr_CreateEffect(CifrEffect* e, const char* name, void* project)
{
    if (g_FFDisabled != 0 || e == NULL)
        return 0;
    if (e->effects != NULL)
        Cifr_ReleaseEffect(e, project);
    e->effects = IF_CreateEffects(project, name, e);
    if (e->effects == NULL)
        return 0;
    for (int i = 0; i < e->count; i++) {
        Cifr_InitEffectParams(e);
        void* fx = e->effects[i];
        int hr = ((EffGetParamsFn)(VT(fx, 0x14)))(fx, &e->diSize, 0x1ff);
        if (hr == (int)0x80040202) {                     // DIERR_MOREDATA: typeParamsSize now holds the needed size
            u32 size = e->typeParamsSize;
            Cifr_InitEffectParams(e);
            if ((s32)size < 1)
                CRT_assertfail(((const char*)(RE_ADDR(0x00608F08))), ((const char*)(RE_ADDR(0x00608ED4))), 0xcd);
            e->typeParams = gsys_malloc(size, 0);
            e->typeParamsSize = size;
            e->typeParamsPtr = e->typeParams;
            fx = e->effects[i];
            hr = ((EffGetParamsFn)(VT(fx, 0x14)))(fx, &e->diSize, 0x1ff);
        }
        if (hr != 0) {
            IF_ReleaseEffects(project, e->effects);
            e->effects = NULL;
            return 0;
        }
    }
    return 1;
}
RE_HOOK(0x004DD82E, Cifr_CreateEffect);

// 004dd70c: create the effects of all 6 slots; returns how many succeeded, -1 without device/project.
s32 __cdecl Cifr_CreateAllEffects(CifrProject* p)
{
    s32 n = 0;
    if (g_FFDisabled != 0)
        return 0;
    if (g_CifrDevice == NULL || p->project == NULL)
        return -1;
    for (int i = 0; i < 6; i++) {
        if (Cifr_CreateEffect(&p->slots[i], p->slots[i].name, p->project) != 0)
            n++;
    }
    return n;
}
RE_HOOK(0x004DD70C, Cifr_CreateAllEffects);

// 004dd9ae
u8 __cdecl Cifr_ReleaseEffect(CifrEffect* e, void* project)
{
    if (g_FFDisabled != 0)
        return 0;
    if (e->effects == NULL)
        return 0;
    u8 r = IF_ReleaseEffects(project, e->effects);
    e->effects = NULL;
    return r;
}
RE_HOOK(0x004DD9AE, Cifr_ReleaseEffect);

// 004dd7a2
s32 __cdecl Cifr_ReleaseAllEffects(CifrProject* p)
{
    s32 n = 0;
    if (g_FFDisabled != 0)
        return 0;
    if (g_CifrDevice == NULL || p->project == NULL)
        return -1;
    for (int i = 0; i < 6; i++) {
        if (Cifr_ReleaseEffect(&p->slots[i], p->project) != 0)
            n++;
    }
    return n;
}
RE_HOOK(0x004DD7A2, Cifr_ReleaseAllEffects);

// 004ddb17: any of the slot's DI effects still playing (DIEGES_PLAYING).
u8 __cdecl Cifr_IsEffectPlaying(CifrEffect* e)
{
    if (g_FFDisabled == 0 && g_CifrDevice != NULL && e->effects != NULL) {
        for (int i = 0; i < e->count; i++) {
            u32 status;
            void* fx = e->effects[i];
            if (((EffStatusFn)(VT(fx, 0x24)))(fx, &status) < 0)
                return 0;
            if (status & 1)
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x004DDB17, Cifr_IsEffectPlaying);

// 004dd9f3: Start(1, 0) every effect; returns 0 if already playing and !restart, -1 on failure.
s32 __cdecl Cifr_StartEffect(CifrEffect* e, u8 restart)
{
    if (g_FFDisabled != 0)
        return -1;
    if (g_CifrDevice == NULL || e->effects == NULL)
        return -1;
    if (restart == 0 && Cifr_IsEffectPlaying(e) != 0)
        return 0;
    for (int i = 0; i < e->count; i++) {
        void* fx = e->effects[i];
        if (((EffStartFn)(VT(fx, 0x1c)))(fx, 1, 0) < 0)
            return -1;
    }
    return 1;
}
RE_HOOK(0x004DD9F3, Cifr_StartEffect);

// 004ddaa0
u8 __cdecl Cifr_StopEffect(CifrEffect* e)
{
    if (g_FFDisabled != 0)
        return 0;
    if (e == NULL || e->effects == NULL)
        return 0;
    for (int i = 0; i < e->count; i++) {
        void* fx = e->effects[i];
        if (((EffVoidFn)(VT(fx, 0x20)))(fx) < 0)
            return 0;
    }
    return 1;
}
RE_HOOK(0x004DDAA0, Cifr_StopEffect);

// 004ddba3: direction in degrees, -1 if unavailable.
s32 __cdecl Cifr_GetDirection(CifrEffect* e)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return -1;
    return *e->directionPtr / 100;
}
RE_HOOK(0x004DDBA3, Cifr_GetDirection);

// Apply the changed DIEFFECT fields (`flag` = DIEP_*) to every DI effect of the slot.
static bool ApplyParams(CifrEffect* e, u32 start, u32 flag)
{
    for (int i = 0; i < e->count; i++) {
        void* fx = e->effects[i];
        if (((EffSetParamsFn)(VT(fx, 0x18)))(fx, &e->diSize, start | flag) < 0)
            return false;
    }
    return true;
}

// 004ddbd6: 0..360 degrees; returns 2 when unchanged.
u8 __cdecl Cifr_SetDirection(CifrEffect* e, s32 degrees, u8 noRestart)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return 0;
    if (degrees < 0 || degrees > 0x168)
        return 0;
    if (Cifr_GetDirection(e) == degrees)
        return 2;
    u32 start = noRestart == 0 ? 0x40000000 : 0x20000000;
    *e->directionPtr = degrees * 100;
    return ApplyParams(e, start, 0x40) ? 1 : 0;
}
RE_HOOK(0x004DDBD6, Cifr_SetDirection);

// 004ddcb9: gain in percent, -1 if unavailable.
u32 __cdecl Cifr_GetGain(CifrEffect* e)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return 0xffffffff;
    return e->gain / 100;
}
RE_HOOK(0x004DDCB9, Cifr_GetGain);

// 004ddceb: 0..100 percent; returns 2 when unchanged.
u8 __cdecl Cifr_SetGain(CifrEffect* e, s32 percent, u8 noRestart)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return 0;
    if (percent < 0 || percent > 100)
        return 0;
    if (Cifr_GetGain(e) == (u32)percent)
        return 2;
    u32 start = noRestart == 0 ? 0x40000000 : 0x20000000;
    e->gain = (u32)percent * 100;
    return ApplyParams(e, start, 4) ? 1 : 0;
}
RE_HOOK(0x004DDCEB, Cifr_SetGain);

// 004dddc8: duration in ms, -1 if unavailable.
u32 __cdecl Cifr_GetDuration(CifrEffect* e)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return 0xffffffff;
    return e->duration / 1000;
}
RE_HOOK(0x004DDDC8, Cifr_GetDuration);

// 004dddfa: returns 2 when unchanged.
u8 __cdecl Cifr_SetDuration(CifrEffect* e, s32 ms, u8 noRestart)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return 0;
    if (Cifr_GetDuration(e) == (u32)ms)
        return 2;
    u32 start = noRestart == 0 ? 0x40000000 : 0x20000000;
    e->duration = (u32)ms * 1000;
    return ApplyParams(e, start, 1) ? 1 : 0;
}
RE_HOOK(0x004DDDFA, Cifr_SetDuration);

// 004dded0
void* __cdecl Cifr_GetTypeParams(CifrEffect* e)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return NULL;
    return e->typeParams;
}
RE_HOOK(0x004DDED0, Cifr_GetTypeParams);

// 004ddefa: replace the type specific parameter block (only the first DI effect is updated).
u8 __cdecl Cifr_SetTypeParams(CifrEffect* e, u32 size, const void* params, u8 noRestart)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return 0;
    u32 start = noRestart == 0 ? 0x40000000 : 0x20000000;
    gsys_free(e->typeParams);
    if (size == 0)
        CRT_assertfail(((const char*)(RE_ADDR(0x00608F48))), ((const char*)(RE_ADDR(0x00608F14))), 0x1f8);
    e->typeParams = gsys_malloc(size, 0);
    memcpy(e->typeParams, params, size);
    e->typeParamsSize = size;
    e->typeParamsPtr = e->typeParams;
    void* fx = *e->effects;
    return ((EffSetParamsFn)(VT(fx, 0x18)))(fx, &e->diSize, start | 0x100) < 0 ? 0 : 1;
}
RE_HOOK(0x004DDEFA, Cifr_SetTypeParams);

// 004ddfe8
u8 __cdecl Cifr_GetEffectGuid(CifrEffect* e, void* guid)
{
    if (g_FFDisabled != 0 || e->effects == NULL)
        return 0;
    void* fx = *e->effects;
    return ((EffGuidFn)(VT(fx, 0x10)))(fx, guid) < 0 ? 0 : 1;
}
RE_HOOK(0x004DDFE8, Cifr_GetEffectGuid);

// 004de45d: first slot whose lastId >= effectId, -1 if none.
s32 __cdecl Cifr_FindSlot(u32 effectId)
{
    int i = 0;
    while (i < 6 && g_CifrProject.slots[i].lastId < effectId)
        i++;
    return i > 5 ? -1 : i;
}
RE_HOOK(0x004DE45D, Cifr_FindSlot);

// 004de49f: 0 effect loaded, 1 same name loaded, 2 slot empty, 3/4 another effect (lower/higher id) loaded.
s32 __cdecl Cifr_GetSlotState(s32 slot, u32 effectId)
{
    if (slot < 0)
        return -1;
    CifrEffect* e = &g_CifrProject.slots[slot];
    if (e->effectId < 0)
        return 2;
    if ((u32)e->effectId == effectId)
        return 0;
    if (strcmp(e->name, g_CifrEffectNames[effectId]) == 0)
        return 1;
    if ((u32)e->effectId < effectId)
        return 3;
    if (effectId < (u32)e->effectId)
        return 4;
    return (s32)((intptr_t)(e));   // unreachable in the original as well
}
RE_HOOK(0x004DE49F, Cifr_GetSlotState);

// 004de53a: make sure the slot serving effectId has it loaded (creating the DI effects if needed).
u8 __cdecl Cifr_EnsureEffectLoaded(u32 effectId, u8 force)
{
    s32 slot = Cifr_FindSlot(effectId);
    s32 state = Cifr_GetSlotState(slot, effectId);
    if (state < 0)
        return 0;
    if (state > 3 && force == 0 && Cifr_IsEffectPlaying(&g_CifrProject.slots[slot]) != 0)
        return 0;
    g_CifrProject.slots[slot].effectId = (s32)effectId;
    if (state < 2)
        return 1;
    CRT_strcpy(g_CifrProject.slots[slot].name, g_CifrEffectNames[effectId]);
    return Cifr_CreateEffect(&g_CifrProject.slots[slot], g_CifrEffectNames[effectId], g_CifrProject.project);
}
RE_HOOK(0x004DE53A, Cifr_EnsureEffectLoaded);

// 004de0e0: select the effect set; set < 0 unloads (current = 9).
u8 __cdecl Cifr_LoadEffectSet(s32 set)
{
    if ((s32)g_CifrLoadedSet == set)
        return 1;
    if (set >= 9)
        return 0;
    if (g_CifrLoadedSet < 9)
        Cifr_ReleaseProject(&g_CifrProject);
    for (int i = 0; i < 0x13; i++)
        g_FFEffectPlaying[i] = 0;
    if (set < 0) {
        g_CifrLoadedSet = 9;
        return 1;
    }
    char path[64];
    CRT_strcpy(path, ((const char*)(RE_ADDR(0x00609210))));       // ".\bundle.003"
    Cifr_ResetProject(&g_CifrProject);
    if (Cifr_LoadProjectFile(&g_CifrProject, path, g_CifrGroupEnds, g_CifrEffectNames) < 0)
        return 0;
    if (Cifr_CreateAllEffects(&g_CifrProject) < 0)
        return 0;
    g_CifrLoadedSet = (u8)set;
    return 1;
}
RE_HOOK(0x004DE0E0, Cifr_LoadEffectSet);

// Joystick axis clamp windows set by FF_ApplyStickRumble (floats at 006090e4..00609100).
#define g_StickWin       RE_ARRAY(0x006090E4, f32)   // [0..3] x: A,B (hard), C,D (soft); [4..7] y: E,F,G,H
#define g_OptIdfEnabled  RE_GLOBAL(0x005F8874, u8)
#define g_SelectedJoystick RE_GLOBAL(0x0064AED4, u8)
#define g_JoystickStates RE_ARRAY(0x007048C0, GsysJoystickState)
#define g_RumbleLast     RE_ARRAY(0x00653138, f32)   // [0],[1] last rumble value seen per motor

// clamp(cur, lo, hi) exactly as the original: cur < lo ? lo : (cur <= hi ? cur : hi)
static f32 ClampWin(s16 cur, f32 lo, f32 hi)
{
    if ((f32)cur < lo)
        return lo;
    return (f32)cur <= hi ? (f32)cur : hi;
}

// 004de6de: push the stick axis into the per-effect window while a rumble timer is active.
// mode 1 = right-hand effect window, 2 = left-hand; mask bit0/bit1 = motor that just started.
void __cdecl FF_ApplyStickRumble(u32 mask, s32 mode)
{
    if (g_FFDisabled != 0 || g_OptIdfEnabled == 0 || (g_GameFlags & GAMEF_DEMO) || (g_GameFlags & 0x40))
        return;
    if (g_CifrLoadedSet < 9 && mode > -1) {
        const s32* t = ((const s32*)(RE_ADDR(0x00608FC0) + (u32)g_CifrLoadedSet * 0x20));
        g_StickWin[0] = (f32)t[0];
        g_StickWin[1] = (f32)t[1];
        g_StickWin[2] = (f32)t[2];
        g_StickWin[3] = (f32)t[3];
        if (mode == 2) {
            g_StickWin[5] = (f32)t[5];
            g_StickWin[7] = (f32)t[7];
            g_StickWin[6] = -1024.0f;
            g_StickWin[4] = -1024.0f;
        } else if (mode == 1) {
            g_StickWin[4] = (f32)t[4];
            g_StickWin[6] = (f32)t[6];
            g_StickWin[7] = 1024.0f;
            g_StickWin[5] = 1024.0f;
        }
    }
    for (int m = 0; m < 2; m++) {
        if (mask & (1u << m))
            g_RumbleLast[m] = g_CtrlRumble[m];
        f32 rumble = g_CtrlRumble[m];
        if (!(rumble > 0.0f))
            continue;
        f32 saved = g_RumbleLast[m];
        double scaled = (double)saved * 0.6;
        s16* axis = &(&g_JoystickStates[g_SelectedJoystick].x)[m];
        f32* w = &g_StickWin[m * 4];
        // m == 0 uses A,B / C,D (x); m == 1 uses E,F / G,H (y)
        if (scaled <= (double)rumble && !(rumble > saved)) {
            *axis = (s16)(s32)ClampWin(*axis, w[0], w[1]);
        } else if (rumble >= 0.0 && !(scaled < (double)rumble)) {
            *axis = (s16)(s32)ClampWin(*axis, w[2], w[3]);
        }
    }
}
RE_HOOK(0x004DE6DE, FF_ApplyStickRumble);

// 004de1dd: play effect `effectId` with optional gain/direction/duration overrides (< 0 = keep).
// rumbleMask bit0/bit1 start the controller rumble timers for the primary/secondary motor.
u8 __cdecl FF_PlayEffect(u32 effectId, s32 gain, s32 direction, s32 durationMs, u8 rumbleMask)
{
    CifrEffect* e = &g_CifrProject.slots[Cifr_FindSlot(effectId)];
    if (g_FFDisabled != 0 || (g_GameFlags & GAMEF_DEMO) || (g_GameFlags & 0x40))
        return 1;                                        // skipped during demo/attract
#ifdef RE_SDL
    (void)e, (void)direction, (void)rumbleMask;
    return sdl_FFPlay(effectId, gain, durationMs);       // rumble (sdl/rumble.c)
#endif
    u8 loaded = Cifr_EnsureEffectLoaded(effectId, 0);
    if (g_FFEffectPlaying[effectId] != 0 && Cifr_IsEffectPlaying(e) == 0) {
        Cifr_StopEffect(e);
        g_FFEffectPlaying[effectId] = 0;
    }
    if (loaded == 0)
        return 0;
    if (gain >= 0)
        Cifr_SetGain(e, gain, 0);
    u8 dirResult = 0;
    if (direction >= 0)
        dirResult = Cifr_SetDirection(e, direction, 1);
    if (durationMs >= 0)
        Cifr_SetDuration(e, durationMs, 0);
    s32 started = Cifr_StartEffect(e, 0);
    if (started < 0)
        return 0;
    if ((started != 0 || dirResult == 1) && rumbleMask != 0) {
        u32 dur = Cifr_GetDuration(e);
        f32 level;
        if (dur == 0x418937) {
            level = 3.0f;
        } else {
            level = (f32)(s32)dur / 1000.0f + 0.3f;
            if (level > 2.5)
                level = 2.5f;
        }
        if (rumbleMask & 1)
            g_CtrlRumble[0] = level;
        if (rumbleMask & 2)
            g_CtrlRumble[1] = level;
        FF_ApplyStickRumble(rumbleMask, (s32)effectId);
    }
    g_FFEffectPlaying[effectId] = 1;
    return 1;
}
RE_HOOK(0x004DE1DD, FF_PlayEffect);

// 004de3ae
u8 __cdecl FF_StopEffect(u32 effectId)
{
#ifdef RE_SDL
    sdl_FFStop(effectId);
#endif
    s32 slot = Cifr_FindSlot(effectId);
    if (g_FFEffectPlaying[effectId] != 0)
        g_FFEffectPlaying[effectId] = 0;
    CifrEffect* e = &g_CifrProject.slots[slot];
    if (e != NULL && e->effects != NULL) {
        if (Cifr_GetSlotState(slot, effectId) == 0)
            Cifr_StopEffect(e);
    }
    return 1;
}
RE_HOOK(0x004DE3AE, FF_StopEffect);

// 004de423
void __cdecl FF_StopAll()
{
#ifdef RE_SDL
    sdl_FFStopAll();
#endif
    for (int i = 0; i < 6; i++)
        FF_StopEffect((u32)g_CifrProject.slots[i].effectId);
}
RE_HOOK(0x004DE423, FF_StopAll);

// 004de601: set the magnitude fields (+4,+8,+0x1c,+0x20) of the effect's type parameters.
u8 __cdecl FF_SetEffectLevel(u32 effectId, s32 level)
{
#ifdef RE_SDL
    sdl_FFLevel(effectId, level);
    return 1;
#endif
    s32 slot = Cifr_FindSlot(effectId);
    if (slot < 0)
        return 0;
    CifrEffect* e = &g_CifrProject.slots[slot];
    u32 size = e->typeParamsSize;
    u8* params = ((u8*)(gsys_malloc(size, 0)));
    memcpy(params, e->typeParams, size);
    *((s32*)(params + 4)) = level;
    *((s32*)(params + 8)) = *((s32*)(params + 4));
    *((s32*)(params + 0x1c)) = level;
    *((s32*)(params + 0x20)) = *((s32*)(params + 0x1c));
    u8 playing = Cifr_IsEffectPlaying(e);
    u8 r = Cifr_SetTypeParams(e, size, params, playing == 0);
    gsys_free(params);
    return r;
}
RE_HOOK(0x004DE601, FF_SetEffectLevel);

RE_VAR_DATA(0x00608F58, 0x50, const char*[20], g_CifrEffectNames,
{
    "GForce", "Acceleration2", "Acceleration2", "StartSpecial", "EndSpecial", "Special_Y", "StartSpecial_V",
    "EndSpecial_V", "PrimaryWeapon", "SecondaryWeapon", "ActivateTow", "ReleaseTow", "EnemyFire2", "GndCollision",
    "ObjCollision", "DevSuck", "Shockwave", "Crashing", "Exploding",
});
