// Mission script: level 3 (Corellia). Callbacks of the per-level table at 0x005E8738 (+0x30): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Corellia_Var8C RE_GLOBAL(0x00653A8C, s32)
#define g_Corellia_Var90 RE_GLOBAL(0x00653A90, s32)

s32 __cdecl Mission_Corellia_Init(void);
s32 __cdecl Mission_Corellia_Start(void);
s32 __cdecl Mission_Corellia_End(void);
s32 __cdecl Mission_Corellia_Update(f32 dt);
void __cdecl Mission_Corellia_Later_e05b3(void);
void __cdecl Mission_Corellia_Count1_Flag6_Flag27_Etc(void);
void __cdecl Mission_Corellia_ClearFlag6(void);
void __cdecl Mission_Corellia_Say101_Later_Flag21(void);
void __cdecl Mission_Corellia_Objective0_1_Say28d_Say11a_Etc(void);
void __cdecl Mission_Corellia_Say275_Say234(void);
void __cdecl Mission_Corellia_Say233(void);
void __cdecl Mission_Corellia_Say13c_Say5b(void);
void __cdecl Mission_Corellia_Later_e0757(void);
void __cdecl Mission_Corellia_Later_Say4_Say236_Etc(void);
void __cdecl Mission_Corellia_CutsceneCameraCM1_Countf_Flag8_Etc(void);
void __cdecl Mission_Corellia_Flag9_ClearFlag8(void);
void __cdecl Mission_Corellia_Say5c_Count11_Later(void);
void __cdecl Mission_Corellia_Flagb_Flagc_CutsceneCameraSoloNew_Etc(void);
void __cdecl Mission_Corellia_Jingle5(void);
void __cdecl Mission_Corellia_Flag1f(void);
void __cdecl Mission_Corellia_Flag10(void);
void __cdecl Mission_Corellia_Say3_Say2_Say8f_Etc(void);
void __cdecl Mission_Corellia_Flag11(void);
void __cdecl Mission_Corellia_Later_e09c9(void);
void __cdecl Mission_Corellia_Flag13_Flag14_Count17_Etc(void);
void __cdecl Mission_Corellia_Count18_Say29e_Objective0_4(void);
void __cdecl Mission_Corellia_Say2f3(void);
void __cdecl Mission_Corellia_Say29f(void);
void __cdecl Mission_Corellia_Say126_Say127(void);
void __cdecl Mission_Corellia_DamageGVTBLDGmain_e0ab4(void);
void __cdecl Mission_Corellia_DamageTechCenterMain(void);
void __cdecl Mission_Corellia_DamageGVTBLDGmain_e0ae2(void);
void __cdecl Mission_Corellia_ClearFlag6f(void);

// 0x004E0270: mission table slot Init.
s32 __cdecl Mission_Corellia_Init(void)
{
  g_Corellia_Var8C = 0;
  g_Corellia_Var90 = 0;
  Script_SetVar70406c(7.5f);
  Script_AddEvent((void *)Mission_Corellia_Later_e09c9,0,0,25,2);
  Script_AddEvent((void *)Mission_Corellia_Say2f3,26,1,0,0);
  Script_AddEvent((void *)Mission_Corellia_Say126_Say127,28,1,0,0);
  Script_AddEvent((void *)Mission_Corellia_Flag11,0,0,18,2);
  Script_AddEvent((void *)Mission_Corellia_Say13c_Say5b,0,0,5,1);
  Script_AddEvent((void *)Mission_Corellia_Later_e05b3,0,0,29,6);
  Script_AddEvent((void *)Mission_Corellia_Say101_Later_Flag21,0,0,3,1);
  Script_AddEvent((void *)Mission_Corellia_Say275_Say234,0,0,4,1);
  Script_AddEvent((void *)Mission_Corellia_Say233,0,0,10,1);
  Script_AddEvent((void *)Mission_Corellia_Say5c_Count11_Later,0,0,14,4);
  Script_AddEvent((void *)Mission_Corellia_Say3_Say2_Say8f_Etc,17,1,0,0);
  Script_AddEvent((void *)Mission_Corellia_Later_e0757,0,0,19,8);
  Script_AddEvent((void *)Mission_Corellia_Count18_Say29e_Objective0_4,0,0,21,2);
  Script_AddEvent((void *)Mission_Corellia_DamageGVTBLDGmain_e0ab4,36,1,0,0);
  Script_AddEvent((void *)Mission_Corellia_DamageTechCenterMain,37,1,0,0);
  Script_AddEvent((void *)Mission_Corellia_DamageGVTBLDGmain_e0ae2,38,1,0,0);
  Script_SetObjectiveBit(1,1);
  Script_SetObjectiveBit(1,2);
  Script_SetObjectiveBit(1,3);
  Script_SetObjectiveBit(1,4);
  Script_AddEvent((void *)Mission_Corellia_ClearFlag6f,0,0,111,3);
  return 0;
}
RE_HOOK(0x004E0270, Mission_Corellia_Init);

// 0x004E042D: mission table slot Start.
s32 __cdecl Mission_Corellia_Start(void)
{
  return 0;
}
RE_HOOK(0x004E042D, Mission_Corellia_Start);

// 0x004E0434: mission table slot End.
s32 __cdecl Mission_Corellia_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x1b);
  count2 = Script_GetCounter(0x1c);
  g_Corellia_Var90 = count1 + count2;
  Script_SetByte7041de(100 - g_Corellia_Var90);
  return 0;
}
RE_HOOK(0x004E0434, Mission_Corellia_End);

// 0x004E046F: mission table slot Update.
s32 __cdecl Mission_Corellia_Update(f32 dt)
{
  u8 flag1;
  s32 count2;

  flag1 = Script_GetFlag(4);
  if ((0 < flag1) && (g_Corellia_Var8C == 0)) {
    g_Corellia_Var8C = 1;
    Script_FailMission();
    Script_DamageActor("Han_Solo_Stationary",99999);
    Script_DamageActor("Rieekan_Shuttle_Stationary",99999);
    Script_SayDelayed(0x140,0.0);
    Script_SayDelayed(0x14b,0.5);
  }
  flag1 = Script_GetFlag(0x12);
  if ((0 < flag1) && (g_Corellia_Var8C == 0)) {
    g_Corellia_Var8C = 1;
    Script_FailMission();
    Script_SayDelayed(0x237,0.0);
    Script_SayDelayed(6,0.0);
    Script_SayDelayed(0x5d,0.5);
  }
  count2 = Script_GetCounter(0x16);
  if (0 < count2) {
    Script_SetBonusBit(2);
    Script_SetBonusBit(3);
    Script_SetBonusBit(4);
    Script_WinMission();
    Script_SayDelayed(7,0.0);
  }
  flag1 = Script_GetFlag(0x15);
  if ((0 < flag1) && (g_Corellia_Var8C == 0)) {
    g_Corellia_Var8C = 1;
    Script_FailMission();
    Script_SayDelayed(0x56,0.0);
    Script_SayDelayed(0x5d,0.5);
  }
  return 0;
}
RE_HOOK(0x004E046F, Mission_Corellia_Update);

// 0x004E05B3: event from 0x004E0270, fires when flag 0==0 and counter 29 >= 6.
void __cdecl Mission_Corellia_Later_e05b3(void)
{
  Script_AddDeferredCall((void *)Mission_Corellia_Count1_Flag6_Flag27_Etc, 3.0f);
  return;
}
RE_HOOK(0x004E05B3, Mission_Corellia_Later_e05b3);

// 0x004E05CA: scheduled by 0x004E05B3 after 3.00 s.
void __cdecl Mission_Corellia_Count1_Flag6_Flag27_Etc(void)
{
  Script_AddCounter(1,6);
  Script_SetFlag(6,1);
  Script_SetFlag(0x27,1);
  Script_PlayCutscene("Camera_Gvt_Bldg");
  Script_SayDelayed(0x5a,0.5);
  Script_SayDelayed(0x235,0.0);
  Script_AddCounter(0xd,1);
  Script_AddDeferredCall((void *)Mission_Corellia_ClearFlag6, 2.0f);
  Script_SetBonusBit(1);
  Script_SetObjectiveBit(0,2);
  Script_SetFlag(0x6e,1);
  return;
}
RE_HOOK(0x004E05CA, Mission_Corellia_Count1_Flag6_Flag27_Etc);

// 0x004E065E: scheduled by 0x004E05CA after 2.00 s.
void __cdecl Mission_Corellia_ClearFlag6(void)
{
  Script_SetFlag(6,0);
  return;
}
RE_HOOK(0x004E065E, Mission_Corellia_ClearFlag6);

// 0x004E066F: event from 0x004E0270, fires when flag 0==0 and counter 3 >= 1.
void __cdecl Mission_Corellia_Say101_Later_Flag21(void)
{
  Script_SayDelayed(0x101,0.0);
  Script_AddDeferredCall((void *)Mission_Corellia_Objective0_1_Say28d_Say11a_Etc, 6.0f);
  Script_SetFlag(0x21,1);
  return;
}
RE_HOOK(0x004E066F, Mission_Corellia_Say101_Later_Flag21);

// 0x004E06A1: scheduled by 0x004E066F after 6.00 s.
void __cdecl Mission_Corellia_Objective0_1_Say28d_Say11a_Etc(void)
{
  Script_SetObjectiveBit(0,1);
  Script_SayDelayed(0x28d,0.0);
  Script_SayDelayed(0x11a,0.2);
  Script_SayDelayed(0x103,0.0);
  Script_SayDelayed(0x1ef,0.0);
  Script_AddCounter(0xc,1);
  return;
}
RE_HOOK(0x004E06A1, Mission_Corellia_Objective0_1_Say28d_Say11a_Etc);

// 0x004E06FD: event from 0x004E0270, fires when flag 0==0 and counter 4 >= 1.
void __cdecl Mission_Corellia_Say275_Say234(void)
{
  Script_SayDelayed(0x275,0.0);
  Script_SayDelayed(0x234,0.0);
  return;
}
RE_HOOK(0x004E06FD, Mission_Corellia_Say275_Say234);

// 0x004E0720: event from 0x004E0270, fires when flag 0==0 and counter 10 >= 1.
void __cdecl Mission_Corellia_Say233(void)
{
  Script_SayDelayed(0x233,0.0);
  return;
}
RE_HOOK(0x004E0720, Mission_Corellia_Say233);

// 0x004E0734: event from 0x004E0270, fires when flag 0==0 and counter 5 >= 1.
void __cdecl Mission_Corellia_Say13c_Say5b(void)
{
  Script_SayDelayed(0x13c,0.0);
  Script_SayDelayed(0x5b,2.5);
  return;
}
RE_HOOK(0x004E0734, Mission_Corellia_Say13c_Say5b);

// 0x004E0757: event from 0x004E0270, fires when flag 0==0 and counter 19 >= 8.
void __cdecl Mission_Corellia_Later_e0757(void)
{
  Script_AddDeferredCall((void *)Mission_Corellia_Later_Say4_Say236_Etc, 3.0f);
  return;
}
RE_HOOK(0x004E0757, Mission_Corellia_Later_e0757);

// 0x004E076E: scheduled by 0x004E0757 after 3.00 s.
void __cdecl Mission_Corellia_Later_Say4_Say236_Etc(void)
{
  Script_AddDeferredCall((void *)Mission_Corellia_CutsceneCameraCM1_Countf_Flag8_Etc, 5.0f);
  Script_SayDelayed(4,0.5);
  Script_SayDelayed(0x236,0.5);
  Script_SetObjectiveBit(0,3);
  Script_SetFlag(0x28,1);
  return;
}
RE_HOOK(0x004E076E, Mission_Corellia_Later_Say4_Say236_Etc);

// 0x004E07BE: scheduled by 0x004E076E after 5.00 s.
void __cdecl Mission_Corellia_CutsceneCameraCM1_Countf_Flag8_Etc(void)
{
  Script_PlayCutscene("Camera_CM_1");
  Script_AddCounter(0xf,1);
  Script_SetFlag(8,1);
  Script_AddDeferredCall((void *)Mission_Corellia_Flag9_ClearFlag8, 8.0f);
  Script_SetFlag(0x6e,0);
  Script_SetFlag(0x6f,1);
  Script_PlayJingle(3);
  return;
}
RE_HOOK(0x004E07BE, Mission_Corellia_CutsceneCameraCM1_Countf_Flag8_Etc);

// 0x004E081C: scheduled by 0x004E07BE after 8.00 s.
void __cdecl Mission_Corellia_Flag9_ClearFlag8(void)
{
  Script_SetFlag(9,1);
  Script_SetFlag(8,0);
  return;
}
RE_HOOK(0x004E081C, Mission_Corellia_Flag9_ClearFlag8);

// 0x004E0839: event from 0x004E0270, fires when flag 0==0 and counter 14 >= 4.
void __cdecl Mission_Corellia_Say5c_Count11_Later(void)
{
  Script_SayDelayed(0x5c,0.0);
  Script_AddCounter(0x11,1);
  Script_AddDeferredCall((void *)Mission_Corellia_Flagb_Flagc_CutsceneCameraSoloNew_Etc, 5.0f);
  return;
}
RE_HOOK(0x004E0839, Mission_Corellia_Say5c_Count11_Later);

// 0x004E0868: scheduled by 0x004E0839 after 5.00 s.
void __cdecl Mission_Corellia_Flagb_Flagc_CutsceneCameraSoloNew_Etc(void)
{
  Script_SetFlag(0xb,1);
  Script_SetFlag(0xc,1);
  Script_PlayCutscene("Camera_Solo_New");
  Script_SayDelayed(0x1e8,0.0);
  Script_SayDelayed(0x1e6,0.0);
  Script_SayDelayed(0x156,0.0);
  Script_SayDelayed(0x8d,1.0);
  Script_SayDelayed(1,0.0);
  Script_SayDelayed(0x13d,0.0);
  Script_SayDelayed(0x8e,0.0);
  Script_AddDeferredCall((void *)Mission_Corellia_Flag10, 15.0f);
  Script_AddDeferredCall((void *)Mission_Corellia_Flag1f, 16.0f);
  Script_AddDeferredCall((void *)Mission_Corellia_Say29f, 20.0f);
  Script_SetFlag(0x6f,0);
  Script_AddDeferredCall((void *)Mission_Corellia_Jingle5, 6.0f);
  return;
}
RE_HOOK(0x004E0868, Mission_Corellia_Flagb_Flagc_CutsceneCameraSoloNew_Etc);

// 0x004E094F: scheduled by 0x004E0868 after 6.00 s.
void __cdecl Mission_Corellia_Jingle5(void)
{
  Script_PlayJingle(5);
  return;
}
RE_HOOK(0x004E094F, Mission_Corellia_Jingle5);

// 0x004E095E: scheduled by 0x004E0868 after 16.00 s.
void __cdecl Mission_Corellia_Flag1f(void)
{
  Script_SetFlag(0x1f,1);
  return;
}
RE_HOOK(0x004E095E, Mission_Corellia_Flag1f);

// 0x004E096F: scheduled by 0x004E0868 after 15.00 s.
void __cdecl Mission_Corellia_Flag10(void)
{
  Script_SetFlag(0x10,1);
  return;
}
RE_HOOK(0x004E096F, Mission_Corellia_Flag10);

// 0x004E0980: event from 0x004E0270, fires when flag 17==1 and counter 0 >= 0.
void __cdecl Mission_Corellia_Say3_Say2_Say8f_Etc(void)
{
  Script_SayDelayed(3,0.0);
  Script_SayDelayed(2,0.0);
  Script_SayDelayed(0x8f,0.0);
  Script_AddCounter(0x14,1);
  return;
}
RE_HOOK(0x004E0980, Mission_Corellia_Say3_Say2_Say8f_Etc);

// 0x004E09B8: event from 0x004E0270, fires when flag 0==0 and counter 18 >= 2.
void __cdecl Mission_Corellia_Flag11(void)
{
  Script_SetFlag(0x11,1);
  return;
}
RE_HOOK(0x004E09B8, Mission_Corellia_Flag11);

// 0x004E09C9: event from 0x004E0270, fires when flag 0==0 and counter 25 >= 2.
void __cdecl Mission_Corellia_Later_e09c9(void)
{
  Script_AddDeferredCall((void *)Mission_Corellia_Flag13_Flag14_Count17_Etc, 3.0f);
  return;
}
RE_HOOK(0x004E09C9, Mission_Corellia_Later_e09c9);

// 0x004E09E0: scheduled by 0x004E09C9 after 3.00 s.
void __cdecl Mission_Corellia_Flag13_Flag14_Count17_Etc(void)
{
  Script_SetFlag(0x13,1);
  Script_SetFlag(0x14,1);
  Script_AddCounter(0x17,1);
  Script_PlayCutscene("Camera_HL_Shuttle");
  Script_SayDelayed(5,0.0);
  Script_AddCounter(6,1);
  Script_SetFlag(0x6f,1);
  return;
}
RE_HOOK(0x004E09E0, Mission_Corellia_Flag13_Flag14_Count17_Etc);

// 0x004E0A3A: event from 0x004E0270, fires when flag 0==0 and counter 21 >= 2.
void __cdecl Mission_Corellia_Count18_Say29e_Objective0_4(void)
{
  Script_AddCounter(0x18,1);
  Script_SayDelayed(0x29e,0.0);
  Script_SetObjectiveBit(0,4);
  return;
}
RE_HOOK(0x004E0A3A, Mission_Corellia_Count18_Say29e_Objective0_4);

// 0x004E0A66: event from 0x004E0270, fires when flag 26==1 and counter 0 >= 0.
void __cdecl Mission_Corellia_Say2f3(void)
{
  Script_SayDelayed(0x2f3,2.0);
  return;
}
RE_HOOK(0x004E0A66, Mission_Corellia_Say2f3);

// 0x004E0A7D: scheduled by 0x004E0868 after 20.00 s.
void __cdecl Mission_Corellia_Say29f(void)
{
  Script_SayDelayed(0x29f,0.0);
  return;
}
RE_HOOK(0x004E0A7D, Mission_Corellia_Say29f);

// 0x004E0A91: event from 0x004E0270, fires when flag 28==1 and counter 0 >= 0.
void __cdecl Mission_Corellia_Say126_Say127(void)
{
  Script_SayDelayed(0x126,0.0);
  Script_SayDelayed(0x127,0.0);
  return;
}
RE_HOOK(0x004E0A91, Mission_Corellia_Say126_Say127);

// 0x004E0AB4: event from 0x004E0270, fires when flag 36==1 and counter 0 >= 0.
void __cdecl Mission_Corellia_DamageGVTBLDGmain_e0ab4(void)
{
  Script_DamageActor("GVT_BLDG_main",15000);
  return;
}
RE_HOOK(0x004E0AB4, Mission_Corellia_DamageGVTBLDGmain_e0ab4);

// 0x004E0ACB: event from 0x004E0270, fires when flag 37==1 and counter 0 >= 0.
void __cdecl Mission_Corellia_DamageTechCenterMain(void)
{
  Script_DamageActor("Tech_Center_Main",13000);
  return;
}
RE_HOOK(0x004E0ACB, Mission_Corellia_DamageTechCenterMain);

// 0x004E0AE2: event from 0x004E0270, fires when flag 38==1 and counter 0 >= 0.
void __cdecl Mission_Corellia_DamageGVTBLDGmain_e0ae2(void)
{
  Script_DamageActor("GVT_BLDG_main",15000);
  return;
}
RE_HOOK(0x004E0AE2, Mission_Corellia_DamageGVTBLDGmain_e0ae2);

// 0x004E0AF9: event from 0x004E0270, fires when flag 0==0 and counter 111 >= 3.
void __cdecl Mission_Corellia_ClearFlag6f(void)
{
  Script_SetFlag(0x6f,0);
  return;
}
RE_HOOK(0x004E0AF9, Mission_Corellia_ClearFlag6f);

