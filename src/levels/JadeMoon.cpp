// Mission script: level 5 (JadeMoon). Callbacks of the per-level table at 0x005E8738 (+0x50): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_JadeMoon_VarB4 RE_GLOBAL(0x00653AB4, s32)
#define g_JadeMoon_VarB8 RE_GLOBAL(0x00653AB8, s32)

s32 __cdecl Mission_JadeMoon_Init(void);
s32 __cdecl Mission_JadeMoon_Start(void);
s32 __cdecl Mission_JadeMoon_End(void);
s32 __cdecl Mission_JadeMoon_Update(f32 dt);
void __cdecl Mission_JadeMoon_Flag32_Bonus2_CutsceneCamera1_Etc(void);
void __cdecl Mission_JadeMoon_Sayb_e13e1(void);
void __cdecl Mission_JadeMoon_Sayb_e13f0(void);
void __cdecl Mission_JadeMoon_Say15d(void);
void __cdecl Mission_JadeMoon_Sayaf(void);
void __cdecl Mission_JadeMoon_Saydb_Say23b_Say146(void);
void __cdecl Mission_JadeMoon_Say239_Say144_Say23a_Etc(void);
void __cdecl Mission_JadeMoon_Sayd(void);
void __cdecl Mission_JadeMoon_Say163(void);
void __cdecl Mission_JadeMoon_Say2a4(void);
void __cdecl Mission_JadeMoon_Handler(void);

// 0x004E1130: mission table slot Init.
s32 __cdecl Mission_JadeMoon_Init(void)
{
  g_JadeMoon_VarB8 = 0;
  g_JadeMoon_VarB4 = 0;
  Script_AddEvent((void *)Mission_JadeMoon_Flag32_Bonus2_CutsceneCamera1_Etc,35,1,0,0);
  Script_AddEvent((void *)Mission_JadeMoon_Sayb_e13e1,0,0,2,1);
  Script_AddEvent((void *)Mission_JadeMoon_Sayb_e13f0,0,0,2,2);
  Script_AddEvent((void *)Mission_JadeMoon_Say15d,0,0,2,3);
  Script_AddEvent((void *)Mission_JadeMoon_Sayaf,32,1,0,0);
  Script_AddEvent((void *)Mission_JadeMoon_Saydb_Say23b_Say146,4,1,0,0);
  Script_AddEvent((void *)Mission_JadeMoon_Say239_Say144_Say23a_Etc,2,1,0,0);
  Script_AddEvent((void *)Mission_JadeMoon_Sayd,40,1,0,0);
  Script_AddEvent((void *)Mission_JadeMoon_Say163,31,1,0,0);
  Script_AddEvent((void *)Mission_JadeMoon_Say2a4,51,1,0,0);
  return 0;
}
RE_HOOK(0x004E1130, Mission_JadeMoon_Init);

// 0x004E121D: mission table slot Start.
s32 __cdecl Mission_JadeMoon_Start(void)
{
  return 0;
}
RE_HOOK(0x004E121D, Mission_JadeMoon_Start);

// 0x004E1224: mission table slot End.
s32 __cdecl Mission_JadeMoon_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x28);
  count2 = Script_GetCounter(2);
  Script_SetByte7041de(7 - (count1 + count2));
  return 0;
}
RE_HOOK(0x004E1224, Mission_JadeMoon_End);

// 0x004E125C: mission table slot Update.
s32 __cdecl Mission_JadeMoon_Update(f32 dt)
{
  s32 count1;

  count1 = Script_GetCounter(2);
  if ((3 < count1) && (g_JadeMoon_VarB8 == 0)) {
    g_JadeMoon_VarB8 = 1;
    Script_WinMission();
    Script_SayDelayed(0x11,1.0);
    Script_SayDelayed(0xdd,1.0);
    Script_SayDelayed(0x14b,0.5);
  }
  count1 = Script_GetCounter(4);
  if ((8 < count1) && (g_JadeMoon_VarB4 == 0)) {
    g_JadeMoon_VarB4 = 1;
    Script_FailMission();
    Script_SetBonusBit(1);
    Script_SetBonusBit(3);
  }
  return 0;
}
RE_HOOK(0x004E125C, Mission_JadeMoon_Update);

// 0x004E12F8: event from 0x004E1130, fires when flag 35==1 and counter 0 >= 0.
void __cdecl Mission_JadeMoon_Flag32_Bonus2_CutsceneCamera1_Etc(void)
{
  Script_SetFlag(0x32,1);
  Script_SetBonusBit(2);
  Script_PlayCutscene("Camera1");
  Script_SayDelayed(0xe,1.5);
  Script_SayDelayed(0xf,1.0);
  Script_SayDelayed(0x147,0.0);
  Script_SayDelayed(0x23e,0.0);
  Script_SayDelayed(0x148,0.0);
  Script_SayDelayed(0xdc,0.0);
  Script_SayDelayed(0x149,1.0);
  Script_SayDelayed(0x2a3,8.0);
  Script_SetFlag(0x6e,1);
  Script_PlayJingle(0);
  Script_QueueBoxSong("MUSICRNG_LevelDefaults",0);
  Script_SetByte7041c0(0,0);
  Script_AddDeferredCall((void *)Mission_JadeMoon_Handler, 10.0f);
  return;
}
RE_HOOK(0x004E12F8, Mission_JadeMoon_Flag32_Bonus2_CutsceneCamera1_Etc);

// 0x004E13E1: event from 0x004E1130, fires when flag 0==0 and counter 2 >= 1.
void __cdecl Mission_JadeMoon_Sayb_e13e1(void)
{
  Script_Say(0xb);
  return;
}
RE_HOOK(0x004E13E1, Mission_JadeMoon_Sayb_e13e1);

// 0x004E13F0: event from 0x004E1130, fires when flag 0==0 and counter 2 >= 2.
void __cdecl Mission_JadeMoon_Sayb_e13f0(void)
{
  Script_SayDelayed(0xb,1.0);
  return;
}
RE_HOOK(0x004E13F0, Mission_JadeMoon_Sayb_e13f0);

// 0x004E1404: event from 0x004E1130, fires when flag 0==0 and counter 2 >= 3.
void __cdecl Mission_JadeMoon_Say15d(void)
{
  Script_SayDelayed(0x15d,1.0);
  return;
}
RE_HOOK(0x004E1404, Mission_JadeMoon_Say15d);

// 0x004E141B: event from 0x004E1130, fires when flag 32==1 and counter 0 >= 0.
void __cdecl Mission_JadeMoon_Sayaf(void)
{
  Script_SayDelayed(0xaf,1.0);
  return;
}
RE_HOOK(0x004E141B, Mission_JadeMoon_Sayaf);

// 0x004E1432: event from 0x004E1130, fires when flag 4==1 and counter 0 >= 0.
void __cdecl Mission_JadeMoon_Saydb_Say23b_Say146(void)
{
  u8 flag1;

  flag1 = Script_GetFlag(0x28);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(0x23);
    if (flag1 == 0) {
      Script_SayDelayed(0xdb,0.0);
      Script_SayDelayed(0x23b,0.0);
      Script_SayDelayed(0x146,0.0);
    }
  }
  return;
}
RE_HOOK(0x004E1432, Mission_JadeMoon_Saydb_Say23b_Say146);

// 0x004E1481: event from 0x004E1130, fires when flag 2==1 and counter 0 >= 0.
void __cdecl Mission_JadeMoon_Say239_Say144_Say23a_Etc(void)
{
  Script_SayDelayed(0x239,0.0);
  Script_SayDelayed(0x144,1.0);
  Script_SayDelayed(0x23a,0.0);
  Script_SayDelayed(0x145,0.0);
  return;
}
RE_HOOK(0x004E1481, Mission_JadeMoon_Say239_Say144_Say23a_Etc);

// 0x004E14C5: event from 0x004E1130, fires when flag 40==1 and counter 0 >= 0.
void __cdecl Mission_JadeMoon_Sayd(void)
{
  u8 flag1;

  flag1 = Script_GetFlag(0x23);
  if (flag1 == 0) {
    Script_SayDelayed(0xd,1.0);
  }
  return;
}
RE_HOOK(0x004E14C5, Mission_JadeMoon_Sayd);

// 0x004E14E7: event from 0x004E1130, fires when flag 31==1 and counter 0 >= 0.
void __cdecl Mission_JadeMoon_Say163(void)
{
  Script_SayDelayed(0x163,1.0);
  return;
}
RE_HOOK(0x004E14E7, Mission_JadeMoon_Say163);

// 0x004E14FE: event from 0x004E1130, fires when flag 51==1 and counter 0 >= 0.
void __cdecl Mission_JadeMoon_Say2a4(void)
{
  Script_SayDelayed(0x2a4,1.0);
  return;
}
RE_HOOK(0x004E14FE, Mission_JadeMoon_Say2a4);

// 0x004E1515: scheduled by 0x004E12F8 after 10.00 s.
void __cdecl Mission_JadeMoon_Handler(void)
{
  Script_SetByte7041c0(0,1);
  return;
}
RE_HOOK(0x004E1515, Mission_JadeMoon_Handler);

