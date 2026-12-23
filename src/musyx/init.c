// lib/musyx/init: library start-up and shutdown (00593801-00593dba), vid pool init (00593a7d).
// sndInit opens DirectSound (hwInit, which may change the rate) and then resets every module.
#include <string.h>
#include "musyx/lib.h"

#define g_sndActive          RE_GLOBAL(0x006E1940, u8)
#define g_voiceAllocDisabled RE_GLOBAL(0x006E1924, u8)
#define g_sndMonoOutput      RE_GLOBAL(0x007D1660, u8)
#define g_synthFlags         RE_ARRAY(0x007D1F60, u8)
#define g_synthVolGroups     ((SYNTH_VOLGROUP*)RE_ADDR(0x007D7E80))
#define g_synthUnk2800       RE_GLOBAL(0x007DE908, u32)
#define g_synthOutputRate    RE_GLOBAL(0x007DE90C, u32)
#define g_synthMaxMusicVoices RE_GLOBAL(0x007DE910, u8)
#define g_synthMaxSFXVoices  RE_GLOBAL(0x007CCBC8, u8)
RE_VAR_DEF(0x007D1F80, 0x5f00, SYNTH_VOICE[64], g_synthVoice);
RE_VAR(0x006E1480, VID_LIST *, g_vidRoot);
RE_VAR(0x006E14A4, VID_LIST *, g_vidFreeList);
#define g_vidCurrentId       RE_GLOBAL(0x006E14AC, u32)
RE_VAR(0x006E14D0, VID_LIST[64], g_vidNodes);
RE_VAR_DEF(0x006E14D0, 0x400, VID_LIST[64], g_vidNodes);
#define g_hwInfo             RE_GLOBAL(0x007DE700, HW_OUTPUT_INFO)
RE_VAR(0x006E19C4, f32 *, g_salFpuReverbBuf);
RE_VAR_DEF(0x006E19C4, 0x4, f32 *, g_salFpuReverbBuf);
#define g_dataNumSDirs       RE_GLOBAL(0x007CD7E0, s32)
#define g_dataNumLayers      RE_GLOBAL(0x007CD7E4, s32)
#define g_dataNumCurves      RE_GLOBAL(0x007D0E40, s32)
#define g_dataNumKeymaps     RE_GLOBAL(0x007D1740, s32)
#define g_dataNumMacros      RE_GLOBAL(0x007D8380, s32)
#define g_dataMacroHash      ((u16(*)[2])RE_ADDR(0x007DE920))    // 512 buckets {count, start}

RE_FUNC(0x00596A60, void, __cdecl, sndResetGroupStack, (void));
void __cdecl streamInit(void);
void __fastcall salFree(void* p);
u8 __fastcall hwInit(void* hwnd, u32* rate, u16 voices, u8 flag, u16 numStudios, u32 outputMode);
u8 __fastcall hwReinit(u32* rate, u16 voices, u16 numStudios, u32 outputMode);
void __cdecl hwExit(void);
void __cdecl hwSuspend(void);
void __fastcall hw_SetOutputPaused(u8 paused);
void __fastcall hw_NopParam(void* a);
void __cdecl hw_Nop(void);
void __cdecl seqInit(void);

void __cdecl s3dInit(void);
void __cdecl s3dExit(void);

// 00593a7d: link the 64 vid nodes (16 bytes) into the free list
void __cdecl vidInit(void)
{
    VID_LIST* prev = NULL;
    g_vidCurrentId = 0;
    g_vidRoot = NULL;
    g_vidFreeList = &g_vidNodes[0];
    for (s32 i = 0; i < 0x40; i++) {
        g_vidNodes[i].prev = prev;
        if (prev) prev->next = &g_vidNodes[i];
        prev = &g_vidNodes[i];
    }
    prev->next = NULL;
}
RE_HOOK(0x00593A7D, vidInit);

// 00593801: output rate, all 64 voices, all 32 volume groups (master 0x15/0x16 full, 0x17..0x1e music groups)
void __fastcall synthInit(u32 rate)
{
    g_synthUnk2800 = 0x2800;
    g_synthOutputRate = rate;
    synthSetBpm(0x78, 0xff);
    g_sndMonoOutput = 0;
    for (s32 i = 0; i < 0x40; i++) {
        SYNTH_VOICE* v = &g_synthVoice[i];
        v->vid = 0xffffffff;
        v->macStart = NULL;
        v->flags = 0;
        v->age = 0;
        v->prio = 0;
        v->loopCnt = 0;
        v->midiChan = 0xff;
        v->volume = 0;
        v->pan = 0x3f0000;
        v->sweepCur[0] = 0;
        v->sweepCur[1] = 0;
        v->sweepCnt[0] = 0;
        v->sweepCnt[1] = 0;
        v->blocked = 0;
        v->vGroup = 0x17;
        v->lfo[0].period = 0;
        v->lfo[0].value = 0;
        v->lfo[1].period = 0;
        v->lfo[1].value = 0;
        v->portTime = 500;      // sic: portTime, not portDuration
        v->portType = 0;
    }
    for (s32 i = 0; i < 0x20; i++) {
        g_synthVolGroups[i].volume = 0;
        g_synthVolGroups[i].target = 0;
        g_synthVolGroups[i].time = 0;
        g_synthVolGroups[i].type = 4;
        g_synthVolGroups[i].volume2 = 0x7f0000;
    }
    g_synthVolGroups[0x1f].type = 1;
    for (s32 i = 0; i < 8; i++) g_synthVolGroups[i + 0x17].type = 0;
    g_synthVolGroups[0x15].volume = 0x7f0000;
    g_synthVolGroups[0x16].volume = 0x7f0000;
    vidInit();
}
RE_HOOK(0x00593801, synthInit);

// 00593b03: empty the data tables
void __cdecl dataInit(void)
{
    g_dataNumSDirs = 0;
    g_dataNumCurves = 0;
    g_dataNumKeymaps = 0;
    g_dataNumLayers = 0;
    g_dataNumMacros = 0;
    for (s32 i = 0; i < 0x200; i++) {
        g_dataMacroHash[i][0] = 0;
        g_dataMacroHash[i][1] = 0;
    }
}
RE_HOOK(0x00593B03, dataInit);

// 00593b74: hardware info (rate, stereo, bits, driver string), NULL when the library is not running
void* __cdecl sndGetHwInfo(void) { return g_sndActive ? (void*)&g_hwInfo : NULL; }
RE_HOOK(0x00593B74, sndGetHwInfo);

// 00593b8d / 00593bab: forwarders to empty hw hooks
void __fastcall snd_HwCallIfActive(void* param) { if (g_sndActive) hw_NopParam(param); }
RE_HOOK(0x00593B8D, snd_HwCallIfActive);
void __cdecl snd_HwCallLocked(void)
{
    if (!g_sndActive) return;
    hwDisableIrq();
    hw_Nop();
    hwEnableIrq();
}
RE_HOOK(0x00593BAB, snd_HwCallLocked);

// 00593bca: reset every module and mark the library active
s32 __fastcall synthInitAll(u32 rate)
{
    sndResetGroupStack();
    for (s32 i = 0; i < 0x10; i++) g_synthFlags[i] = 0;
    dataInit();
    seqInit();
    g_voiceAllocDisabled = 0;
    synthInit(rate);
    streamInit();
    s3dInit();
    g_sndActive = 1;
    return 0;
}
RE_HOOK(0x00593BCA, synthInitAll);

// 00593c34: voices clamped to 64; opens DirectSound (may change the rate), then synthInitAll. 0 = ok.
s32 __fastcall sndInit(u32 rate, u8 voices, u8 musicVoices, u8 sfxVoices, u8 hwFlags, u16 hwParam, u32 hwParam2,
                       void* hwnd)
{
    g_sndActive = 0;
    g_synthNumVoices = voices < 0x41 ? voices : 0x40;
    g_synthMaxMusicVoices = musicVoices;
    g_synthMaxSFXVoices = sfxVoices;
    u32 r = rate;
    s32 err = hwInit(hwnd, &r, g_synthNumVoices, hwFlags, hwParam, hwParam2);
    if (err == 0) err = synthInitAll(r);
    return err;
}
RE_HOOK(0x00593C34, sndInit);

// 00593cc1: as sndInit, re-using the open DirectSound device
s32 __fastcall sndInitEx(u32 rate, u8 voices, u8 musicVoices, u8 sfxVoices, u16 hwParam, u32 hwParam2)
{
    g_sndActive = 0;
    g_synthNumVoices = voices < 0x41 ? voices : 0x40;
    g_synthMaxMusicVoices = musicVoices;
    g_synthMaxSFXVoices = sfxVoices;
    u32 r = rate;
    s32 err = hwReinit(&r, g_synthNumVoices, hwParam, hwParam2);
    if (err == 0) err = synthInitAll(r);
    return err;
}
RE_HOOK(0x00593CC1, sndInitEx);

// 00593d46 / 00593d7b
void __cdecl sndQuit(void)
{
    if (!g_sndActive) return;
    hwExit();
    if (g_salFpuReverbBuf) salFree(g_salFpuReverbBuf);
    s3dExit();
    g_sndActive = 0;
}
RE_HOOK(0x00593D46, sndQuit);
void __cdecl sndQuitEx(void)
{
    if (!g_sndActive) return;
    hwSuspend();
    if (g_salFpuReverbBuf) salFree(g_salFpuReverbBuf);
    s3dExit();
    g_sndActive = 0;
}
RE_HOOK(0x00593D7B, sndQuitEx);

// 00593db0 / 00593dba
u8 __cdecl sndIsInstalled(void) { return g_sndActive; }
RE_HOOK(0x00593DB0, sndIsInstalled);
void __fastcall snd_SetHwFlag(u8 value) { if (g_sndActive) hw_SetOutputPaused(value); }
RE_HOOK(0x00593DBA, snd_SetHwFlag);
