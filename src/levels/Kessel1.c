// Mission script: level 8 (Kessel1). Callbacks of the per-level table at 0x005E8738 (+0x80): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Kessel1_VarD0 RE_GLOBAL(0x00653AD0, s32)
#define g_Kessel1_VarD4 RE_GLOBAL(0x00653AD4, s32)
#define g_Kessel1_VarD8 RE_GLOBAL(0x00653AD8, s32)
#define g_Kessel1_TimerDC RE_GLOBAL(0x00653ADC, f32)
#define g_Kessel1_VarE0 RE_GLOBAL(0x00653AE0, s32)
#define g_Kessel1_VarE4 RE_GLOBAL(0x00653AE4, s32)
#define g_Kessel1_VarE8 RE_GLOBAL(0x00653AE8, s32)

s32 __cdecl Mission_Kessel1_Init(void);
s32 __cdecl Mission_Kessel1_Start(void);
s32 __cdecl Mission_Kessel1_End(void);
s32 __cdecl Mission_Kessel1_Update(f32 dt);
void __cdecl Mission_Kessel1_Say107(void);
void __cdecl Mission_Kessel1_Saycc(void);
void __cdecl Mission_Kessel1_Saye4(void);
void __cdecl Mission_Kessel1_Say26c_Say15c(void);
void __cdecl Mission_Kessel1_Vare4_Vard8(void);
void __cdecl Mission_Kessel1_Song_Vare4(f32 dt);

// 0x004E1D90: mission table slot Init.
s32 __cdecl Mission_Kessel1_Init(void)
{
  g_Kessel1_VarD4 = 0;
  g_Kessel1_VarD0 = 0;
  g_Kessel1_VarE0 = 0;
  g_Kessel1_VarE8 = 0;
  g_Kessel1_VarE4 = 0;
  g_Kessel1_VarD8 = 0;
  g_Kessel1_TimerDC = 0;
  Script_AddEvent((void *)Mission_Kessel1_Say107,10,1,0,0);
  Script_AddEvent((void *)Mission_Kessel1_Saycc,12,1,0,0);
  Script_AddEvent((void *)Mission_Kessel1_Saye4,14,1,0,0);
  Script_AddEvent((void *)Mission_Kessel1_Say26c_Say15c,0,0,5,2);
  Script_SetObjectiveBit(1,1);
  Mission_Kessel1_Vare4_Vard8();
  return 0;
}
RE_HOOK(0x004E1D90, Mission_Kessel1_Init);

// 0x004E1E42: mission table slot Start.
s32 __cdecl Mission_Kessel1_Start(void)
{
  g_Kessel1_TimerDC = 0;
  g_Kessel1_VarE4 = 0;
  Script_ForceBoxSong("MUSICRNG_LevelSettings",0);
  return 0;
}
RE_HOOK(0x004E1E42, Mission_Kessel1_Start);

// 0x004E1E70: mission table slot End.
s32 __cdecl Mission_Kessel1_End(void)
{
  s32 count1;

  count1 = Script_GetCounter(6);
  Script_SetByte7041de(6 - count1);
  return 0;
}
RE_HOOK(0x004E1E70, Mission_Kessel1_End);

// 0x004E1E98: mission table slot Update.
s32 __cdecl Mission_Kessel1_Update(f32 dt)
{
  u8 flag1;
  s32 count2;
  f32 value3;

  value3 = Script_DistanceToActor("train_1_engine");
  if ((value3 <= 15.0f) && (g_Kessel1_VarD4 == 0)) {
    g_Kessel1_VarD4 = 1;
    Script_SetFlag(8,1);
    Script_SetObjectiveBit(0,1);
    Script_SayDelayed(0x15a,0.0);
    Script_SayDelayed(0x266,2.0);
    g_Kessel1_VarD8 = 1;
  }
  value3 = Script_DistanceToActor("imp_trans2");
  if ((value3 <= 10.0f) && (g_Kessel1_VarD0 == 0)) {
    g_Kessel1_VarD0 = 1;
    Script_SetFlag(6,1);
    Script_SayDelayed(0x158,0.0);
    Script_SayDelayed(0x265,2.0);
    Script_SayDelayed(0xe2,0.0);
  }
  flag1 = Script_GetFlag(5);
  if ((flag1 == 1) && (g_Kessel1_VarE0 == 0)) {
    g_Kessel1_VarE0 = 1;
    Script_FailMission();
    Script_PlayCutscene("camera1");
    Script_SayDelayed(0x267,0.0);
    Script_SendToActor("train_1_engine",0x3d4ccccd,0,0x40a00000);
    Script_PlayJingle(6);
  }
  count2 = Script_GetCounter(3);
  if ((count2 == 1) && (g_Kessel1_VarE0 == 0)) {
    g_Kessel1_VarE0 = 1;
    Script_FailMission();
    Script_SayDelayed(0x15f,0.0);
    Script_SayDelayed(0xfd,2.0);
  }
  count2 = Script_GetCounter(5);
  if ((count2 == 7) && (g_Kessel1_VarE8 == 0)) {
    g_Kessel1_VarE8 = 1;
    Script_WinMission();
    Script_SetBonusBit(1);
    Script_SetBonusBit(2);
    Script_SendToActor("train_1_engine",0x3ccccccd,0,0x40a00000);
    Script_SayDelayed(0x11e,1.0);
    Script_SayDelayed(0x277,0.0);
  }
  Mission_Kessel1_Song_Vare4(dt);
  return 0;
}
RE_HOOK(0x004E1E98, Mission_Kessel1_Update);

// 0x004E20A7: event from 0x004E1D90, fires when flag 10==1 and counter 0 >= 0.
void __cdecl Mission_Kessel1_Say107(void)
{
  Script_Say(0x107);
  return;
}
RE_HOOK(0x004E20A7, Mission_Kessel1_Say107);

// 0x004E20B9: event from 0x004E1D90, fires when flag 12==1 and counter 0 >= 0.
void __cdecl Mission_Kessel1_Saycc(void)
{
  Script_Say(0xcc);
  return;
}
RE_HOOK(0x004E20B9, Mission_Kessel1_Saycc);

// 0x004E20CB: event from 0x004E1D90, fires when flag 14==1 and counter 0 >= 0.
void __cdecl Mission_Kessel1_Saye4(void)
{
  Script_Say(0xe4);
  return;
}
RE_HOOK(0x004E20CB, Mission_Kessel1_Saye4);

// 0x004E20DD: event from 0x004E1D90, fires when flag 0==0 and counter 5 >= 2.
void __cdecl Mission_Kessel1_Say26c_Say15c(void)
{
  Script_SayDelayed(0x26c,0.0);
  Script_SayDelayed(0x15c,0.0);
  Script_SendToActor("train_1_engine",0x3f000000,0,0x40a00000);
  return;
}
RE_HOOK(0x004E20DD, Mission_Kessel1_Say26c_Say15c);

// 0x004E2119
void __cdecl Mission_Kessel1_Vare4_Vard8(void)
{
  g_Kessel1_VarE4 = 0;
  g_Kessel1_VarD8 = 0;
  return;
}
RE_HOOK(0x004E2119, Mission_Kessel1_Vare4_Vard8);

// 0x004E2132
void __cdecl Mission_Kessel1_Song_Vare4(f32 dt)
{
  f32 value1;

  if (g_Kessel1_VarD8 != 0) {
    value1 = Script_DistanceToActor("train_4_cargo");
    if (17.0f <= value1) {
      if ((g_Kessel1_VarE4 != 0) &&
         (g_Kessel1_TimerDC = g_Kessel1_TimerDC - dt, g_Kessel1_TimerDC <= 0.0f)) {
        g_Kessel1_VarE4 = 0;
        Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
      }
    }
    else {
      if (g_Kessel1_VarE4 == 0) {
        g_Kessel1_VarE4 = 1;
        Script_QueueBoxSong("MUSICRNG_LevelSettings",1);
      }
      g_Kessel1_TimerDC = 5.0;
    }
  }
  return;
}
RE_HOOK(0x004E2132, Mission_Kessel1_Song_Vare4);

