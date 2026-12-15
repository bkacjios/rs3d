// gsys/gsys_ff.c (platform): force feedback effect slots on top of DirectInput 5 effects.
// 16 slots at 007acee0 (12 bytes: persistent, id, data); ids are increasing serials.
// Decompiled from ROGUE SQUADRON.EXE v1.0.
#include "re/hook.h"
#include "platform/base.h"
#include "platform/input.h"

#include <windows.h>

#define g_FFDisabled     RE_GLOBAL(0x007ACFA8, u8)
#define g_JoystickCount  RE_GLOBAL(0x007ACFA9, u8)
#define g_Joysticks      RE_ARRAY(0x007ACFAC, GsysJoystick)
#define g_FFEffects      RE_ARRAY(0x007ACEE0, GsysFFEffectSlot)   // 16
#define g_FFEffectSerial RE_GLOBAL(0x006DE5C8, s32)
#define FF_SLOTS 16
static_assert(sizeof(GsysJoystick) == 0x4774, "joystick stride");
static_assert(sizeof(GsysFFEffectSlot) == 12, "ff slot");

RE_FUNC(0x005846F0, void*, __stdcall, gsys_malloc, (u32 size, u32 flags));
RE_FUNC(0x00584960, void,  __stdcall, gsys_free, (void* ptr));
RE_FUNC(0x00584EB0, void,  __cdecl,   gsys_ResetInputTable, ());

// DirectInput DIEFFECT (DX5 layout, 0x34 bytes) and DIPERIODIC.
struct FFDiEffect {
    u32 size, flags, duration, samplePeriod, gain, triggerButton, triggerRepeat;
    u32 axisCount;
    const void* axes;
    const void* direction;
    const void* envelope;
    u32 typeParamsSize;
    void* typeParams;
};
struct FFDiPeriodic { u32 magnitude; s32 offset; u32 phase; u32 period; };

// IDirectInputDevice2 / IDirectInputEffect vtable slots.
typedef int (__stdcall *CreateEffectFn)(void* self, const void* guid, const FFDiEffect* eff, void** out, void* outer);
typedef int (__stdcall *SetParametersFn)(void* self, const FFDiEffect* eff, u32 flags);
typedef int (__stdcall *StatusFn)(void* self, u32* status);
typedef int (__stdcall *VoidFn)(void* self);
#define VT(obj, off) (*reinterpret_cast<void***>(obj))[(off) / 4]

// 00584b20: first free slot (assigns a new serial id), -1 if full.
int __cdecl gsys_FFAllocEffectSlot()
{
    for (int i = 0; i < FF_SLOTS; i++) {
        if (g_FFEffects[i].id == -1) {
            g_FFEffectSerial++;
            if (g_FFEffectSerial == -1)
                g_FFEffectSerial = 0;
            g_FFEffects[i].id = g_FFEffectSerial;
            return i;
        }
    }
    return -1;
}
RE_HOOK(0x00584B20, gsys_FFAllocEffectSlot);

// 00584b70: free every slot with this id.
void __fastcall gsys_FFFreeEffectSlot(int id)
{
    for (int i = 0; i < FF_SLOTS; i++) {
        if (g_FFEffects[i].id == id) {
            if (g_FFEffects[i].data != nullptr)
                gsys_free(g_FFEffects[i].data);
            g_FFEffects[i].id = -1;
        }
    }
}
RE_HOOK(0x00584B70, gsys_FFFreeEffectSlot);

// 00584ba0: create the default periodic effect on a device (ecx = IDirectInputDevice2*).
u8 __fastcall gsys_FFCreateDefaultEffect(void* device2, void** outEffect)
{
    if (device2 == nullptr)
        return 0;
    FFDiPeriodic periodic = { 4000, 0, 0, 50000 };
    FFDiEffect eff = {};
    eff.size = 0x34;
    eff.flags = 0x22;
    eff.duration = 20000;
    eff.samplePeriod = 0;
    eff.gain = 10000;
    eff.triggerButton = 0xffffffff;
    eff.axisCount = 2;
    eff.axes = reinterpret_cast<const void*>(0x0063D834);
    eff.direction = reinterpret_cast<const void*>(0x0063D83C);
    eff.envelope = nullptr;
    eff.typeParamsSize = 0x10;
    eff.typeParams = &periodic;
    int hr = reinterpret_cast<CreateEffectFn>(VT(device2, 0x48))(device2, reinterpret_cast<const void*>(0x005E5958),
                                                                 &eff, outEffect, nullptr);
    return hr == 0 ? 1 : 0;
}
RE_HOOK(0x00584BA0, gsys_FFCreateDefaultEffect);

// 00584c50: start the joystick's default effect for params[0] ms; returns an effect id or -1.
// (Quirk kept: the 12 byte data block leaks when no slot is free.)
int __fastcall gsys_FFPlayEffect(u8 joystick, u16* params)
{
    if (joystick < g_JoystickCount && g_Joysticks[joystick].ffAvailable != 0 && g_FFDisabled == 0) {
        GsysFFEffectData* data = static_cast<GsysFFEffectData*>(gsys_malloc(0xc, 0));
        if (data != nullptr) {
            int slot = gsys_FFAllocEffectSlot();
            if (slot != -1) {
                g_FFEffects[slot].persistent = 0;
                g_FFEffects[slot].data = data;
                data->params = params;
                data->device2 = g_Joysticks[joystick].device2;
                data->joystick = joystick;
                FFDiEffect eff = {};
                eff.size = 0x34;
                eff.flags = 0x22;
                eff.duration = (u32)data->params[0] * 1000;
                void* fx = g_Joysticks[joystick].ffEffect;
                if (reinterpret_cast<SetParametersFn>(VT(fx, 0x18))(fx, &eff, 0x20000001) == 0)
                    return g_FFEffects[slot].id;
                gsys_FFFreeEffectSlot(g_FFEffects[slot].id);
            }
        }
    }
    return -1;
}
RE_HOOK(0x00584C50, gsys_FFPlayEffect);

// Stop the DI effect behind a slot if it is still playing.
static void StopSlotEffect(GsysFFEffectData* data)
{
    void* fx = g_Joysticks[data->joystick].ffEffect;
    u32 status;
    if (reinterpret_cast<StatusFn>(VT(fx, 0x24))(fx, &status) == 0 && (status & 1)) {
        fx = g_Joysticks[data->joystick].ffEffect;
        reinterpret_cast<VoidFn>(VT(fx, 0x20))(fx);
    }
}

// 00584d50
u8 __fastcall gsys_FFStopEffect(int id)
{
    if (id != -1 && g_FFDisabled == 0) {
        for (int i = 0; i < FF_SLOTS; i++) {
            if (g_FFEffects[i].id == id) {
                StopSlotEffect(g_FFEffects[i].data);
                gsys_FFFreeEffectSlot(id);
                return 1;
            }
        }
    }
    return 0;
}
RE_HOOK(0x00584D50, gsys_FFStopEffect);

// 00584df0
u8 __fastcall gsys_FFIsEffectValid(int id)
{
    if (g_FFDisabled == 0) {
        for (int i = 0; i < FF_SLOTS; i++) {
            if (g_FFEffects[i].id == id)
                return 1;
        }
    }
    return 0;
}
RE_HOOK(0x00584DF0, gsys_FFIsEffectValid);

// 00584e20: stop and free every non-persistent effect.
void __fastcall gsys_FFStopAll(u32 unused)
{
    (void)unused;
    if (g_FFDisabled != 0)
        return;
    for (int i = 0; i < FF_SLOTS; i++) {
        if (g_FFEffects[i].id != -1 && g_FFEffects[i].persistent == 0) {
            StopSlotEffect(g_FFEffects[i].data);
            gsys_FFFreeEffectSlot(g_FFEffects[i].id);
        }
    }
}
RE_HOOK(0x00584E20, gsys_FFStopAll);

// 00584ed0: free non-persistent effects that finished playing.
void __fastcall gsys_FFReapFinished(u32 unused)
{
    (void)unused;
    for (int i = 0; i < FF_SLOTS; i++) {
        if (g_FFEffects[i].id != -1 && g_FFEffects[i].persistent == 0) {
            void* fx = g_Joysticks[g_FFEffects[i].data->joystick].ffEffect;
            u32 status;
            if (reinterpret_cast<StatusFn>(VT(fx, 0x24))(fx, &status) == 0 && (status & 1) == 0)
                gsys_FFFreeEffectSlot(g_FFEffects[i].id);
        }
    }
}
RE_HOOK(0x00584ED0, gsys_FFReapFinished);

// 005852a0: Release() the default effect. `p` points at GsysJoystick.objectCount (+0x264),
// so p+0x4504 = ffAvailable and p+0x4508 = ffEffect.
void __fastcall gsys_FFReleaseDefaultEffect(u32 unused, u8* p)
{
    (void)unused;
    if (p[0x4504] != 0) {
        void* fx = *reinterpret_cast<void**>(p + 0x4508);
        reinterpret_cast<VoidFn>(VT(fx, 0x8))(fx);
    }
}
RE_HOOK(0x005852A0, gsys_FFReleaseDefaultEffect);

// 005852c0: clear the slot table and the input table.
void __cdecl gsys_InitFFEffects()
{
    g_FFEffectSerial = 0;
    for (int i = 0; i < FF_SLOTS; i++)
        g_FFEffects[i].id = -1;
    gsys_ResetInputTable();
}
RE_HOOK(0x005852C0, gsys_InitFFEffects);

// 005852f0: stop everything that is not persistent.
void __cdecl gsys_FFShutdown()
{
    for (int i = 0; i < FF_SLOTS; i++) {
        if (g_FFEffects[i].id != -1 && g_FFEffects[i].persistent == 0)
            gsys_FFStopEffect(g_FFEffects[i].id);
    }
}
RE_HOOK(0x005852F0, gsys_FFShutdown);
