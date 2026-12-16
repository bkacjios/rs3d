// Mission script: level 15 (Calamari). Callbacks of the per-level table at 0x005E8738 (+0xF0): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Calamari_Var94 RE_GLOBAL(0x00653B94, s32)
#define g_Calamari_Var98 RE_GLOBAL(0x00653B98, s32)
#define g_Calamari_Timer9C RE_GLOBAL(0x00653B9C, f32)
#define g_Calamari_VarA0 RE_GLOBAL(0x00653BA0, s32)
#define g_Calamari_VarA4 RE_GLOBAL(0x00653BA4, s32)

s32 __cdecl Mission_Calamari_Init(void);
s32 __cdecl Mission_Calamari_Start(void);
s32 __cdecl Mission_Calamari_End(void);
s32 __cdecl Mission_Calamari_Update(f32 dt);
void __cdecl Mission_Calamari_Say1fc_Flag7(void);
void __cdecl Mission_Calamari_Say1eb_Flag6(void);
void __cdecl Mission_Calamari_Say230(void);
void __cdecl Mission_Calamari_Say2af_Say2b0(void);
void __cdecl Mission_Calamari_Say48(void);
void __cdecl Mission_Calamari_Say293(void);
void __cdecl Mission_Calamari_Sayba(void);
void __cdecl Mission_Calamari_Song_Vara0(f32 dt);
void __cdecl Mission_Calamari_Handler(void);

// 0x004E4A30: mission table slot Init.
s32 __cdecl Mission_Calamari_Init(void)
{
  g_Calamari_Var98 = 0;
  g_Calamari_VarA4 = 0;
  g_Calamari_Var94 = 0;
  g_Calamari_VarA0 = 0;
  g_Calamari_Timer9C = 0;
  Script_AddEvent((void *)Mission_Calamari_Say1fc_Flag7,0,0,2,1);
  Script_AddEvent((void *)Mission_Calamari_Say1eb_Flag6,0,0,2,2);
  Script_AddEvent((void *)Mission_Calamari_Say230,0,0,3,5);
  Script_AddEvent((void *)Mission_Calamari_Say2af_Say2b0,18,1,0,0);
  Script_AddEvent((void *)Mission_Calamari_Say48,0,0,1,8);
  Script_AddEvent((void *)Mission_Calamari_Say293,0,0,1,5);
  Script_AddEvent((void *)Mission_Calamari_Sayba,0,0,1,2);
  Script_AddEvent((void *)Mission_Calamari_Handler,0,0,120,1);
  Script_AddEvent((void *)Mission_Calamari_Handler,0,0,121,1);
  Script_AddEvent((void *)Mission_Calamari_Handler,0,0,122,1);
  return 0;
}
RE_HOOK(0x004E4A30, Mission_Calamari_Init);

// 0x004E4B3B: mission table slot Start.
s32 __cdecl Mission_Calamari_Start(void)
{
  return 0;
}
RE_HOOK(0x004E4B3B, Mission_Calamari_Start);

// 0x004E4B42: mission table slot End.
s32 __cdecl Mission_Calamari_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(1);
  count2 = Script_GetCounter(5);
  Script_SetByte7041de(0x5c - (count1 + count2));
  return 0;
}
RE_HOOK(0x004E4B42, Mission_Calamari_End);

// 0x004E4B7A: mission table slot Update.
s32 __cdecl Mission_Calamari_Update(f32 dt)
{
  s32 count1;
  s32 count2;
  s32 count3;
  u32 num4;
  s32 count5;
  f32 value6;

  count1 = Script_GetCounter(10);
  count2 = Script_GetCounter(0xb);
  count3 = Script_GetCounter(0xc);
  count5 = count1 + count2 + count3;
  if (g_Calamari_Var98 == 0) {
    count1 = Script_GetCounter(1);
    if (0x18 < count1) {
      num4 = Script_GetDifficulty();
      if (num4 == 0) {
        g_Calamari_Var98 = 1;
        Script_FailMission();
        Script_Say(0x250);
      }
    }
    count1 = Script_GetCounter(1);
    if (0x11 < count1) {
      num4 = Script_GetDifficulty();
      if (num4 == 1) {
        g_Calamari_Var98 = 1;
        Script_FailMission();
        Script_Say(0x250);
      }
    }
    count1 = Script_GetCounter(1);
    if (10 < count1) {
      num4 = Script_GetDifficulty();
      if (num4 == 2) {
        g_Calamari_Var98 = 1;
        Script_FailMission();
        Script_Say(0x250);
      }
    }
    count1 = Script_GetCounter(1);
    if (8 < count1) {
      num4 = Script_GetDifficulty();
      if (num4 == 3) {
        g_Calamari_Var98 = 1;
        Script_FailMission();
        Script_Say(0x250);
      }
    }
    count1 = Script_GetCounter(2);
    if ((2 < count1) && (count5 == 0x14)) {
      g_Calamari_Var98 = 1;
      Script_WinMission();
      Script_SetBonusBit(2);
    }
    if (g_Calamari_VarA4 == 0) {
      value6 = Script_DistanceToActor("Dev_South");
      if (value6 <= 15.0f) {
        g_Calamari_VarA4 = 1;
        Script_SayDelayed(0x270,0.0);
        Script_SayDelayed(0x2ae,1.0);
      }
    }
    if ((g_Calamari_Var94 == 0) && (count5 < 0x14)) {
      count1 = Script_GetCounter(2);
      if (count1 == 3) {
        g_Calamari_Var94 = 1;
        Script_SayDelayed(0x24f,2.0);
        Script_SayDelayed(0x2ad,2.0);
      }
    }
  }
  Mission_Calamari_Song_Vara0(dt);
  return 0;
}
RE_HOOK(0x004E4B7A, Mission_Calamari_Update);

// 0x004E4D61: event from 0x004E4A30, fires when flag 0==0 and counter 2 >= 1.
void __cdecl Mission_Calamari_Say1fc_Flag7(void)
{
  Script_Say(0x1fc);
  Script_SetFlag(7,1);
  return;
}
RE_HOOK(0x004E4D61, Mission_Calamari_Say1fc_Flag7);

// 0x004E4D7F: event from 0x004E4A30, fires when flag 0==0 and counter 2 >= 2.
void __cdecl Mission_Calamari_Say1eb_Flag6(void)
{
  Script_Say(0x1eb);
  Script_SetFlag(6,1);
  return;
}
RE_HOOK(0x004E4D7F, Mission_Calamari_Say1eb_Flag6);

// 0x004E4D9D: event from 0x004E4A30, fires when flag 0==0 and counter 3 >= 5.
void __cdecl Mission_Calamari_Say230(void)
{
  Script_Say(0x230);
  return;
}
RE_HOOK(0x004E4D9D, Mission_Calamari_Say230);

// 0x004E4DAF: event from 0x004E4A30, fires when flag 18==1 and counter 0 >= 0.
void __cdecl Mission_Calamari_Say2af_Say2b0(void)
{
  Script_SayDelayed(0x2af,0.0);
  Script_SayDelayed(0x2b0,0.0);
  return;
}
RE_HOOK(0x004E4DAF, Mission_Calamari_Say2af_Say2b0);

// 0x004E4DD2: event from 0x004E4A30, fires when flag 0==0 and counter 1 >= 8.
void __cdecl Mission_Calamari_Say48(void)
{
  Script_Say(0x48);
  return;
}
RE_HOOK(0x004E4DD2, Mission_Calamari_Say48);

// 0x004E4DE1: event from 0x004E4A30, fires when flag 0==0 and counter 1 >= 5.
void __cdecl Mission_Calamari_Say293(void)
{
  Script_SayDelayed(0x293,0.0);
  return;
}
RE_HOOK(0x004E4DE1, Mission_Calamari_Say293);

// 0x004E4DF5: event from 0x004E4A30, fires when flag 0==0 and counter 1 >= 2.
void __cdecl Mission_Calamari_Sayba(void)
{
  Script_SayDelayed(0xba,0.0);
  return;
}
RE_HOOK(0x004E4DF5, Mission_Calamari_Sayba);

// 0x004E4E09
void __cdecl Mission_Calamari_Song_Vara0(f32 dt)
{
  s32 count1;
  f32 distance;

  count1 = Script_GetCounter(0x78);
  if (count1 == 0) {
    distance = Script_DistanceToActor("Dev_South");
  }
  else {
    count1 = Script_GetCounter(0x79);
    if (count1 == 0) {
      distance = Script_DistanceToActor("Dev_North");
    }
    else {
      count1 = Script_GetCounter(0x7a);
      if (count1 != 0) {
        if (g_Calamari_VarA0 == 2) {
          return;
        }
        g_Calamari_VarA0 = 2;
        Script_QueueBoxSong("MUSICRNG_LevelSettings",2);
        return;
      }
      distance = Script_DistanceToActor("Dev_East");
    }
  }
  if (30.0f <= distance) {
    if ((g_Calamari_VarA0 == 1) &&
       (g_Calamari_Timer9C = g_Calamari_Timer9C - dt, g_Calamari_Timer9C <= 0.0f)) {
      g_Calamari_VarA0 = 0;
      Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
    }
  }
  else {
    if (g_Calamari_VarA0 != 1) {
      g_Calamari_VarA0 = 1;
      Script_QueueBoxSong("MUSICRNG_LevelSettings",1);
    }
    g_Calamari_Timer9C = 6.0;
  }
  return;
}
RE_HOOK(0x004E4E09, Mission_Calamari_Song_Vara0);

// 0x004E4F27: event from 0x004E4A30, fires when flag 0==0 and counter 122 >= 1.
void __cdecl Mission_Calamari_Handler(void)
{
  g_Calamari_Timer9C = 0;
  return;
}
RE_HOOK(0x004E4F27, Mission_Calamari_Handler);

