// Mission script: level 9 (Kessel2). Callbacks of the per-level table at 0x005E8738 (+0x90): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Kessel2_VarEC RE_GLOBAL(0x00653AEC, s32)
#define g_Kessel2_VarF0 RE_GLOBAL(0x00653AF0, s32)
#define g_Kessel2_VarF4 RE_GLOBAL(0x00653AF4, s32)
#define g_Kessel2_VarF8 RE_GLOBAL(0x00653AF8, s32)
#define g_Kessel2_VarFC RE_GLOBAL(0x00653AFC, s32)

s32 __cdecl Mission_Kessel2_Init(void);
s32 __cdecl Mission_Kessel2_Start(void);
s32 __cdecl Mission_Kessel2_End(void);
s32 __cdecl Mission_Kessel2_Update(f32 dt);
void __cdecl Mission_Kessel2_Say10e_Flagf_Flag18_Etc(void);
void __cdecl Mission_Kessel2_Say26d_Say12(void);
void __cdecl Mission_Kessel2_Later_e258e(void);
void __cdecl Mission_Kessel2_Say13_Say252_Later_Etc(void);
void __cdecl Mission_Kessel2_Flag20_CutsceneCameraGen_Flage(void);
void __cdecl Mission_Kessel2_Later_e2639(void);
void __cdecl Mission_Kessel2_Say14_Count6_Bonus2_Etc(void);
void __cdecl Mission_Kessel2_Say16_Say2eb_Flag79_Etc(void);
void __cdecl Mission_Kessel2_Say16_Say2eb_Flag7a_Etc(void);
void __cdecl Mission_Kessel2_Say16_Flag7b_Jingle5(void);
void __cdecl Mission_Kessel2_Say17(void);
void __cdecl Mission_Kessel2_Say18_Flag7c_Jingle7(void);
void __cdecl Mission_Kessel2_Say7(void);
void __cdecl Mission_Kessel2_Sayb_Say1b(void);
void __cdecl Mission_Kessel2_Later_e27ac(void);
void __cdecl Mission_Kessel2_Count10_Later(void);
void __cdecl Mission_Kessel2_Count13_Later(void);
void __cdecl Mission_Kessel2_Count11_Later(void);
void __cdecl Mission_Kessel2_Count12_Later(void);
void __cdecl Mission_Kessel2_Flag14(void);
void __cdecl Mission_Kessel2_Later_Say274(void);
void __cdecl Mission_Kessel2_Count14_Later(void);
void __cdecl Mission_Kessel2_Count17_Later(void);
void __cdecl Mission_Kessel2_Count15_Later(void);
void __cdecl Mission_Kessel2_Count16_Later(void);
void __cdecl Mission_Kessel2_Flag15(void);
void __cdecl Mission_Kessel2_Later_Say7_e2923(void);
void __cdecl Mission_Kessel2_Count18_Later(void);
void __cdecl Mission_Kessel2_Count1b_Later(void);
void __cdecl Mission_Kessel2_Count19_Later(void);
void __cdecl Mission_Kessel2_Count1a_Later(void);
void __cdecl Mission_Kessel2_Flag16(void);
void __cdecl Mission_Kessel2_Later_Say7_e29e3(void);
void __cdecl Mission_Kessel2_Count1c_Later(void);
void __cdecl Mission_Kessel2_Count1f_Later(void);
void __cdecl Mission_Kessel2_Count1d_Later(void);
void __cdecl Mission_Kessel2_Count1e_Later(void);
void __cdecl Mission_Kessel2_Flag17(void);
void __cdecl Mission_Kessel2_Say299(void);
void __cdecl Mission_Kessel2_Flag78(void);

// 0x004E21E0: mission table slot Init.
s32 __cdecl Mission_Kessel2_Init(void)
{
  g_Kessel2_VarF4 = 0;
  g_Kessel2_VarF0 = 0;
  g_Kessel2_VarF8 = 0;
  g_Kessel2_VarEC = 0;
  g_Kessel2_VarFC = 0;
  Script_SetVar70406c(7.5f);
  Script_AddEvent((void *)Mission_Kessel2_Say10e_Flagf_Flag18_Etc,0,0,1,1);
  Script_AddEvent((void *)Mission_Kessel2_Say26d_Say12,0,0,2,1);
  Script_AddEvent((void *)Mission_Kessel2_Later_e258e,0,0,3,1);
  Script_AddEvent((void *)Mission_Kessel2_Later_e2639,0,0,4,1);
  Script_AddEvent((void *)Mission_Kessel2_Say16_Say2eb_Flag79_Etc,7,1,0,0);
  Script_AddEvent((void *)Mission_Kessel2_Say16_Say2eb_Flag7a_Etc,8,1,0,0);
  Script_AddEvent((void *)Mission_Kessel2_Say16_Flag7b_Jingle5,9,1,0,0);
  Script_AddEvent((void *)Mission_Kessel2_Say17,10,1,0,0);
  Script_AddEvent((void *)Mission_Kessel2_Say18_Flag7c_Jingle7,11,1,0,0);
  Script_AddEvent((void *)Mission_Kessel2_Sayb_Say1b,0,0,8,1);
  Script_AddEvent((void *)Mission_Kessel2_Say7,0,0,7,3);
  Script_AddEvent((void *)Mission_Kessel2_Later_e27ac,0,0,7,3);
  Script_AddEvent((void *)Mission_Kessel2_Later_Say274,0,0,32,1);
  Script_AddEvent((void *)Mission_Kessel2_Later_Say7_e2923,0,0,11,3);
  Script_AddEvent((void *)Mission_Kessel2_Later_Say7_e29e3,0,0,14,3);
  Script_AddEvent((void *)Mission_Kessel2_Say299,35,1,0,0);
  Script_SetObjectiveBit(1,2);
  Script_AddEvent((void *)Mission_Kessel2_Flag78,2,1,0,0);
  return 0;
}
RE_HOOK(0x004E21E0, Mission_Kessel2_Init);

// 0x004E2397: mission table slot Start.
s32 __cdecl Mission_Kessel2_Start(void)
{
  return 0;
}
RE_HOOK(0x004E2397, Mission_Kessel2_Start);

// 0x004E239E: mission table slot End.
s32 __cdecl Mission_Kessel2_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x25);
  count2 = Script_GetCounter(0x26);
  g_Kessel2_VarFC = count1 + count2;
  Script_SetByte7041de(0x26 - g_Kessel2_VarFC);
  return 0;
}
RE_HOOK(0x004E239E, Mission_Kessel2_End);

// 0x004E23D9: mission table slot Update.
s32 __cdecl Mission_Kessel2_Update(f32 dt)
{
  u8 flag1;
  s32 count2;
  f32 value3;

  if (g_Kessel2_VarF4 == 0) {
    count2 = Script_GetCounter(5);
    if (0 < count2) {
      g_Kessel2_VarF4 = 1;
      Script_WinMission();
      Script_SayDelayed(0x164,0.0);
    }
  }
  flag1 = Script_GetFlag(0xd);
  if (0 < flag1) {
    Script_FailMission();
    Script_SetBonusBit(1);
  }
  value3 = Script_GetActorAiValue("Evac_Shuttle");
  if ((value3 < 35.0f) && (g_Kessel2_VarF0 == 0)) {
    g_Kessel2_VarF0 = 1;
    Script_SayDelayed(0xb,0.0);
  }
  value3 = Script_GetActorAiValue("Evac_Shuttle");
  if ((value3 < 15.0f) && (g_Kessel2_VarF8 == 0)) {
    g_Kessel2_VarF8 = 1;
    Script_SayDelayed(0x1a,0.0);
  }
  value3 = Script_GetActorAiValue("Evac_Shuttle");
  if ((value3 < 2.0f) && (g_Kessel2_VarEC == 0)) {
    g_Kessel2_VarEC = 1;
    Script_SayDelayed(0x1c,0.0);
  }
  return 0;
}
RE_HOOK(0x004E23D9, Mission_Kessel2_Update);

// 0x004E24DF: event from 0x004E21E0, fires when flag 0==0 and counter 1 >= 1.
void __cdecl Mission_Kessel2_Say10e_Flagf_Flag18_Etc(void)
{
  Script_SayDelayed(0x10e,0.0);
  Script_SetFlag(0xf,1);
  Script_SetFlag(0x18,1);
  Script_SetFlag(0x19,1);
  Script_SetFlag(0x1a,1);
  Script_SetFlag(0x1b,1);
  Script_SetFlag(0x1c,1);
  Script_SetFlag(0x1d,1);
  Script_SetFlag(0x1e,1);
  Script_SetFlag(0x1f,1);
  Script_SetFlag(0x21,1);
  return;
}
RE_HOOK(0x004E24DF, Mission_Kessel2_Say10e_Flagf_Flag18_Etc);

// 0x004E256B: event from 0x004E21E0, fires when flag 0==0 and counter 2 >= 1.
void __cdecl Mission_Kessel2_Say26d_Say12(void)
{
  Script_SayDelayed(0x26d,1.5);
  Script_SayDelayed(0x12,0.0);
  return;
}
RE_HOOK(0x004E256B, Mission_Kessel2_Say26d_Say12);

// 0x004E258E: event from 0x004E21E0, fires when flag 0==0 and counter 3 >= 1.
void __cdecl Mission_Kessel2_Later_e258e(void)
{
  Script_AddDeferredCall((void *)Mission_Kessel2_Say13_Say252_Later_Etc, 1.0f);
  return;
}
RE_HOOK(0x004E258E, Mission_Kessel2_Later_e258e);

// 0x004E25A5: scheduled by 0x004E258E after 1.00 s.
void __cdecl Mission_Kessel2_Say13_Say252_Later_Etc(void)
{
  u8 flag1;

  flag1 = Script_GetFlag(2);
  if (flag1 == 0) {
    flag1 = Script_GetFlag(6);
    if (flag1 == 1) {
      Script_SayDelayed(0x13,0.5);
      Script_SayDelayed(0x252,0.0);
      Script_AddDeferredCall((void *)Mission_Kessel2_Flag20_CutsceneCameraGen_Flage, 5.0f);
      Script_SetFlag(0x21,0);
      Script_SetObjectiveBit(0,2);
    }
  }
  return;
}
RE_HOOK(0x004E25A5, Mission_Kessel2_Say13_Say252_Later_Etc);

// 0x004E260F: scheduled by 0x004E25A5 after 5.00 s.
void __cdecl Mission_Kessel2_Flag20_CutsceneCameraGen_Flage(void)
{
  Script_SetFlag(0x20,1);
  Script_PlayCutscene("Camera_Gen");
  Script_SetFlag(0xe,1);
  return;
}
RE_HOOK(0x004E260F, Mission_Kessel2_Flag20_CutsceneCameraGen_Flage);

// 0x004E2639: event from 0x004E21E0, fires when flag 0==0 and counter 4 >= 1.
void __cdecl Mission_Kessel2_Later_e2639(void)
{
  Script_AddDeferredCall((void *)Mission_Kessel2_Say14_Count6_Bonus2_Etc, 4.0f);
  return;
}
RE_HOOK(0x004E2639, Mission_Kessel2_Later_e2639);

// 0x004E2650: scheduled by 0x004E2639 after 4.00 s.
void __cdecl Mission_Kessel2_Say14_Count6_Bonus2_Etc(void)
{
  u8 flag1;

  flag1 = Script_GetFlag(2);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(6);
    if (flag1 == 1) {
      Script_SayDelayed(0x14,0.0);
      Script_AddCounter(6,1);
      Script_SetBonusBit(2);
      Script_SetFlag(0x21,0);
    }
  }
  return;
}
RE_HOOK(0x004E2650, Mission_Kessel2_Say14_Count6_Bonus2_Etc);

// 0x004E26A1: event from 0x004E21E0, fires when flag 7==1 and counter 0 >= 0.
void __cdecl Mission_Kessel2_Say16_Say2eb_Flag79_Etc(void)
{
  Script_SayDelayed(0x16,0.0);
  Script_SayDelayed(0x2eb,2.0);
  Script_SetFlag(0x79,1);
  Script_PlayJingle(5);
  return;
}
RE_HOOK(0x004E26A1, Mission_Kessel2_Say16_Say2eb_Flag79_Etc);

// 0x004E26DA: event from 0x004E21E0, fires when flag 8==1 and counter 0 >= 0.
void __cdecl Mission_Kessel2_Say16_Say2eb_Flag7a_Etc(void)
{
  Script_SayDelayed(0x16,0.0);
  Script_SayDelayed(0x2eb,2.0);
  Script_SetFlag(0x7a,1);
  Script_PlayJingle(5);
  return;
}
RE_HOOK(0x004E26DA, Mission_Kessel2_Say16_Say2eb_Flag7a_Etc);

// 0x004E2713: event from 0x004E21E0, fires when flag 9==1 and counter 0 >= 0.
void __cdecl Mission_Kessel2_Say16_Flag7b_Jingle5(void)
{
  Script_SayDelayed(0x16,0.0);
  Script_SetFlag(0x7b,1);
  Script_PlayJingle(5);
  return;
}
RE_HOOK(0x004E2713, Mission_Kessel2_Say16_Flag7b_Jingle5);

// 0x004E273A: event from 0x004E21E0, fires when flag 10==1 and counter 0 >= 0.
void __cdecl Mission_Kessel2_Say17(void)
{
  Script_SayDelayed(0x17,0.0);
  return;
}
RE_HOOK(0x004E273A, Mission_Kessel2_Say17);

// 0x004E274B: event from 0x004E21E0, fires when flag 11==1 and counter 0 >= 0.
void __cdecl Mission_Kessel2_Say18_Flag7c_Jingle7(void)
{
  Script_SayDelayed(0x18,0.0);
  Script_SetFlag(0x7c,1);
  Script_PlayJingle(7);
  return;
}
RE_HOOK(0x004E274B, Mission_Kessel2_Say18_Flag7c_Jingle7);

// 0x004E2772: event from 0x004E21E0, fires when flag 0==0 and counter 7 >= 3.
void __cdecl Mission_Kessel2_Say7(void)
{
  if (g_Kessel2_VarF4 == 0) {
    Script_SayDelayed(7,0.0);
  }
  return;
}
RE_HOOK(0x004E2772, Mission_Kessel2_Say7);

// 0x004E278C: event from 0x004E21E0, fires when flag 0==0 and counter 8 >= 1.
void __cdecl Mission_Kessel2_Sayb_Say1b(void)
{
  Script_SayDelayed(0xb,0.0);
  Script_SayDelayed(0x1b,1.0);
  return;
}
RE_HOOK(0x004E278C, Mission_Kessel2_Sayb_Say1b);

// 0x004E27AC: event from 0x004E21E0, fires when flag 0==0 and counter 7 >= 3.
void __cdecl Mission_Kessel2_Later_e27ac(void)
{
  Script_AddDeferredCall((void *)Mission_Kessel2_Count10_Later, 1.0f);
  return;
}
RE_HOOK(0x004E27AC, Mission_Kessel2_Later_e27ac);

// 0x004E27C3: scheduled by 0x004E27AC after 1.00 s.
void __cdecl Mission_Kessel2_Count10_Later(void)
{
  Script_AddCounter(0x10,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count13_Later, 1.0f);
  return;
}
RE_HOOK(0x004E27C3, Mission_Kessel2_Count10_Later);

// 0x004E27E6: scheduled by 0x004E27C3 after 1.00 s.
void __cdecl Mission_Kessel2_Count13_Later(void)
{
  Script_AddCounter(0x13,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count11_Later, 13.0f);
  return;
}
RE_HOOK(0x004E27E6, Mission_Kessel2_Count13_Later);

// 0x004E2809: scheduled by 0x004E27E6 after 13.00 s.
void __cdecl Mission_Kessel2_Count11_Later(void)
{
  Script_AddCounter(0x11,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count12_Later, 1.0f);
  return;
}
RE_HOOK(0x004E2809, Mission_Kessel2_Count11_Later);

// 0x004E282C: scheduled by 0x004E2809 after 1.00 s.
void __cdecl Mission_Kessel2_Count12_Later(void)
{
  Script_AddCounter(0x12,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Flag14, 15.0f);
  return;
}
RE_HOOK(0x004E282C, Mission_Kessel2_Count12_Later);

// 0x004E284F: scheduled by 0x004E282C after 15.00 s.
void __cdecl Mission_Kessel2_Flag14(void)
{
  Script_SetFlag(0x14,1);
  return;
}
RE_HOOK(0x004E284F, Mission_Kessel2_Flag14);

// 0x004E2860: event from 0x004E21E0, fires when flag 0==0 and counter 32 >= 1.
void __cdecl Mission_Kessel2_Later_Say274(void)
{
  Script_AddDeferredCall((void *)Mission_Kessel2_Count14_Later, 1.0f);
  Script_SayDelayed(0x274,0.0);
  return;
}
RE_HOOK(0x004E2860, Mission_Kessel2_Later_Say274);

// 0x004E2886: scheduled by 0x004E2860 after 1.00 s.
void __cdecl Mission_Kessel2_Count14_Later(void)
{
  Script_AddCounter(0x14,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count17_Later, 1.0f);
  return;
}
RE_HOOK(0x004E2886, Mission_Kessel2_Count14_Later);

// 0x004E28A9: scheduled by 0x004E2886 after 1.00 s.
void __cdecl Mission_Kessel2_Count17_Later(void)
{
  Script_AddCounter(0x17,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count15_Later, 15.0f);
  return;
}
RE_HOOK(0x004E28A9, Mission_Kessel2_Count17_Later);

// 0x004E28CC: scheduled by 0x004E28A9 after 15.00 s.
void __cdecl Mission_Kessel2_Count15_Later(void)
{
  Script_AddCounter(0x15,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count16_Later, 1.0f);
  return;
}
RE_HOOK(0x004E28CC, Mission_Kessel2_Count15_Later);

// 0x004E28EF: scheduled by 0x004E28CC after 1.00 s.
void __cdecl Mission_Kessel2_Count16_Later(void)
{
  Script_AddCounter(0x16,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Flag15, 22.0f);
  return;
}
RE_HOOK(0x004E28EF, Mission_Kessel2_Count16_Later);

// 0x004E2912: scheduled by 0x004E28EF after 22.00 s.
void __cdecl Mission_Kessel2_Flag15(void)
{
  Script_SetFlag(0x15,1);
  return;
}
RE_HOOK(0x004E2912, Mission_Kessel2_Flag15);

// 0x004E2923: event from 0x004E21E0, fires when flag 0==0 and counter 11 >= 3.
void __cdecl Mission_Kessel2_Later_Say7_e2923(void)
{
  Script_AddDeferredCall((void *)Mission_Kessel2_Count18_Later, 1.0f);
  Script_SayDelayed(7,0.0);
  return;
}
RE_HOOK(0x004E2923, Mission_Kessel2_Later_Say7_e2923);

// 0x004E2946: scheduled by 0x004E2923 after 1.00 s.
void __cdecl Mission_Kessel2_Count18_Later(void)
{
  Script_AddCounter(0x18,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count1b_Later, 1.0f);
  return;
}
RE_HOOK(0x004E2946, Mission_Kessel2_Count18_Later);

// 0x004E2969: scheduled by 0x004E2946 after 1.00 s.
void __cdecl Mission_Kessel2_Count1b_Later(void)
{
  Script_AddCounter(0x1b,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count19_Later, 15.0f);
  return;
}
RE_HOOK(0x004E2969, Mission_Kessel2_Count1b_Later);

// 0x004E298C: scheduled by 0x004E2969 after 15.00 s.
void __cdecl Mission_Kessel2_Count19_Later(void)
{
  Script_AddCounter(0x19,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count1a_Later, 1.0f);
  return;
}
RE_HOOK(0x004E298C, Mission_Kessel2_Count19_Later);

// 0x004E29AF: scheduled by 0x004E298C after 1.00 s.
void __cdecl Mission_Kessel2_Count1a_Later(void)
{
  Script_AddCounter(0x1a,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Flag16, 19.0f);
  return;
}
RE_HOOK(0x004E29AF, Mission_Kessel2_Count1a_Later);

// 0x004E29D2: scheduled by 0x004E29AF after 19.00 s.
void __cdecl Mission_Kessel2_Flag16(void)
{
  Script_SetFlag(0x16,1);
  return;
}
RE_HOOK(0x004E29D2, Mission_Kessel2_Flag16);

// 0x004E29E3: event from 0x004E21E0, fires when flag 0==0 and counter 14 >= 3.
void __cdecl Mission_Kessel2_Later_Say7_e29e3(void)
{
  Script_AddDeferredCall((void *)Mission_Kessel2_Count1c_Later, 1.0f);
  Script_SayDelayed(7,0.0);
  return;
}
RE_HOOK(0x004E29E3, Mission_Kessel2_Later_Say7_e29e3);

// 0x004E2A06: scheduled by 0x004E29E3 after 1.00 s.
void __cdecl Mission_Kessel2_Count1c_Later(void)
{
  Script_AddCounter(0x1c,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count1f_Later, 1.0f);
  return;
}
RE_HOOK(0x004E2A06, Mission_Kessel2_Count1c_Later);

// 0x004E2A29: scheduled by 0x004E2A06 after 1.00 s.
void __cdecl Mission_Kessel2_Count1f_Later(void)
{
  Script_AddCounter(0x1f,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count1d_Later, 30.0f);
  return;
}
RE_HOOK(0x004E2A29, Mission_Kessel2_Count1f_Later);

// 0x004E2A4C: scheduled by 0x004E2A29 after 30.00 s.
void __cdecl Mission_Kessel2_Count1d_Later(void)
{
  Script_AddCounter(0x1d,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Count1e_Later, 1.0f);
  return;
}
RE_HOOK(0x004E2A4C, Mission_Kessel2_Count1d_Later);

// 0x004E2A6F: scheduled by 0x004E2A4C after 1.00 s.
void __cdecl Mission_Kessel2_Count1e_Later(void)
{
  Script_AddCounter(0x1e,1);
  Script_AddDeferredCall((void *)Mission_Kessel2_Flag17, 38.0f);
  return;
}
RE_HOOK(0x004E2A6F, Mission_Kessel2_Count1e_Later);

// 0x004E2A92: scheduled by 0x004E2A6F after 38.00 s.
void __cdecl Mission_Kessel2_Flag17(void)
{
  Script_SetFlag(0x17,1);
  return;
}
RE_HOOK(0x004E2A92, Mission_Kessel2_Flag17);

// 0x004E2AA3: event from 0x004E21E0, fires when flag 35==1 and counter 0 >= 0.
void __cdecl Mission_Kessel2_Say299(void)
{
  Script_SayDelayed(0x299,0.0);
  return;
}
RE_HOOK(0x004E2AA3, Mission_Kessel2_Say299);

// 0x004E2AB7: event from 0x004E21E0, fires when flag 2==1 and counter 0 >= 0.
void __cdecl Mission_Kessel2_Flag78(void)
{
  Script_SetFlag(0x78,1);
  return;
}
RE_HOOK(0x004E2AB7, Mission_Kessel2_Flag78);

