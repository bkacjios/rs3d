// Mission script: level 11 (Fest). Callbacks of the per-level table at 0x005E8738 (+0xB0): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Fest_Var00 RE_GLOBAL(0x00653B00, s32)
#define g_Fest_Var04 RE_GLOBAL(0x00653B04, s32)
#define g_Fest_Var08 RE_GLOBAL(0x00653B08, s32)
#define g_Fest_Var0C RE_GLOBAL(0x00653B0C, s32)
#define g_Fest_Var10 RE_GLOBAL(0x00653B10, s32)
#define g_Fest_Timer14 RE_GLOBAL(0x00653B14, f32)
#define g_Fest_Var18 RE_GLOBAL(0x00653B18, s32)
#define g_Fest_Var1C RE_GLOBAL(0x00653B1C, s32)
#define g_Fest_Var20 RE_GLOBAL(0x00653B20, s32)
#define g_Fest_Var24 RE_GLOBAL(0x00653B24, s32)
#define g_Fest_Var28 RE_GLOBAL(0x00653B28, s32)
#define g_Fest_Var2C RE_GLOBAL(0x00653B2C, s32)
#define g_Fest_Var30 RE_GLOBAL(0x00653B30, s32)
#define g_Fest_Var34 RE_GLOBAL(0x00653B34, s32)
#define g_Fest_Var38 RE_GLOBAL(0x00653B38, s32)
#define g_Fest_Var3C RE_GLOBAL(0x00653B3C, s32)
#define g_Fest_Var40 RE_GLOBAL(0x00653B40, s32)
#define g_Fest_Var44 RE_GLOBAL(0x00653B44, s32)

s32 __cdecl Mission_Fest_Init(void);
s32 __cdecl Mission_Fest_Start(void);
s32 __cdecl Mission_Fest_Update(f32 dt);
s32 __cdecl Mission_Fest_End(void);
void __cdecl Mission_Fest_Sayad_Say11a(void);
void __cdecl Mission_Fest_Say1f8_Say11b(void);
void __cdecl Mission_Fest_Say2f2(void);
void __cdecl Mission_Fest_Song_Var10_Var24_Etc(f32 dt);

// 0x004E2F30: mission table slot Init.
s32 __cdecl Mission_Fest_Init(void)
{
  g_Fest_Var00 = 0;
  g_Fest_Var44 = 0;
  g_Fest_Var04 = 0;
  g_Fest_Var34 = 0;
  g_Fest_Var2C = 0;
  g_Fest_Var30 = 0;
  g_Fest_Var3C = 0;
  g_Fest_Var40 = 0;
  g_Fest_Var38 = 0;
  g_Fest_Var1C = 0;
  g_Fest_Var28 = 0;
  g_Fest_Var0C = 0;
  g_Fest_Var18 = 0;
  g_Fest_Var10 = 0;
  g_Fest_Var20 = 0;
  g_Fest_Var24 = 3;
  g_Fest_Var08 = 3;
  g_Fest_Timer14 = 0;
  Script_SetObjectiveBit(1,2);
  Script_SetByte7041c0(0,0);
  Script_SetByte7041c0(1,0);
  Script_SetFlag(0xc,1);
  Script_SetVar70406c(7.5f);
  Script_AddEvent((void *)Mission_Fest_Sayad_Say11a,55,1,0,0);
  Script_AddEvent((void *)Mission_Fest_Say1f8_Say11b,0,0,11,4);
  Script_AddEvent((void *)Mission_Fest_Say2f2,92,1,0,0);
  return 0;
}
RE_HOOK(0x004E2F30, Mission_Fest_Init);

// 0x004E3067: mission table slot Start.
s32 __cdecl Mission_Fest_Start(void)
{
  return 0;
}
RE_HOOK(0x004E3067, Mission_Fest_Start);

// 0x004E306E: mission table slot Update.
s32 __cdecl Mission_Fest_Update(f32 dt)
{
  u8 flag1;
  s32 count2;
  f32 value3;

  count2 = Script_GetCounter(0x56);
  if (2 < count2) {
    Script_FailMission();
    Script_SayDelayed(0x16b,1.0);
    return 0;
  }
  count2 = Script_GetCounter(0x57);
  if (count2 == 1) {
    Script_FailMission();
    Script_SayDelayed(0x5d,1.0);
    Script_SayDelayed(0x55,0.3);
    return 0;
  }
  flag1 = Script_GetFlag(0x16);
  if (((flag1 == 1) && (g_Fest_Var04 == 1)) && (g_Fest_Var44 == 1)) {
    Script_WinMission();
    Script_PlayJingle(0);
    g_Fest_Var20 = 1;
    Script_SetBonusBit(1);
    Script_SetBonusBit(4);
    Script_SetObjectiveBit(0,2);
    Script_PlayCutscene("HeavyLifterShuttleCamera");
    Script_SayDelayed(0x24a,1.0);
    return 0;
  }
  flag1 = Script_GetFlag(0x7c);
  if (((flag1 == 1) && (g_Fest_Var04 == 1)) && (g_Fest_Var00 == 1)) {
    Script_WinMission();
    Script_SetObjectiveBit(0,2);
    Script_SetBonusBit(2);
    Script_SayDelayed(0x21e,1.0);
    return 0;
  }
  flag1 = Script_GetFlag(0x16);
  if ((flag1 == 1) &&
     (flag1 = Script_GetFlag(0x46), flag1 == 0)) {
    Script_SetFlag(0x46,1);
    Script_SetFlag(0x57,1);
    Script_SetFlag(0x58,1);
    Script_SetFlag(0x59,1);
  }
  flag1 = Script_GetFlag(0x3d);
  if (flag1 == 0) {
    Script_SetFlag(0x3e,0);
  }
  flag1 = Script_GetFlag(0x7b);
  if ((flag1 == 1) && (g_Fest_Var28 == 0)) {
    g_Fest_Var28 = 1;
    Script_SetByte7041c0(0,1);
  }
  flag1 = Script_GetFlag(0x7d);
  if ((flag1 == 1) && (g_Fest_Var0C == 0)) {
    g_Fest_Var0C = 1;
    Script_SetByte7041c0(1,1);
  }
  value3 = Script_DistanceToActor("AT_PT_01");
  if ((((value3 <= 16.0f) ||
       (value3 = Script_DistanceToActor("AT_PT_02"), value3 <= 16.0f)) ||
      (value3 = Script_DistanceToActor("AT_PT_03"), value3 <= 16.0f)) &&
     (g_Fest_Var1C == 0)) {
    g_Fest_Var1C = 1;
    Script_SetBonusBit(1);
  }
  if ((g_Fest_Var18 == 1) && (value3 = Script_GetTimer(7), 12.0f <= value3)) {
    g_Fest_Var18 = 0;
  }
  if (g_Fest_Var18 == 0) {
    flag1 = Script_GetFlag(0x16);
    if ((flag1 == 1) && (g_Fest_Var04 == 0)) {
      g_Fest_Var04 = 1;
      g_Fest_Var00 = 1;
      g_Fest_Var18 = 1;
      Script_PlayJingle(0);
      g_Fest_Var20 = 1;
      Script_SetBonusBit(1);
      Script_SetBonusBit(4);
      Script_SetObjectiveBit(0,2);
      Script_PlayCutscene("HeavyLifterShuttleCamera");
      Script_SetTimer(7,0.0);
      Script_SayDelayed(0x24a,1.0);
      Script_SayDelayed(0x16c,0.3);
      Script_SetFlag(0x74,1);
      return 0;
    }
    flag1 = Script_GetFlag(0x7c);
    if ((flag1 == 1) && (g_Fest_Var04 == 0)) {
      g_Fest_Var04 = 1;
      g_Fest_Var44 = 1;
      g_Fest_Var18 = 1;
      Script_SetObjectiveBit(0,2);
      Script_SetBonusBit(2);
      Script_SetTimer(7,9.0);
      Script_SayDelayed(0x21e,1.0);
      return 0;
    }
    flag1 = Script_GetFlag(0x7d);
    if ((flag1 == 1) && (g_Fest_Var34 == 0)) {
      g_Fest_Var34 = 1;
      g_Fest_Var18 = 1;
      Script_PlayJingle(3);
      Script_SetTimer(7,9.0);
      Script_PlayCutscene("FacilityCamera");
      Script_StopSpeech();
      Script_SayDelayed(0x21d,1.0);
      return 0;
    }
    if (g_Fest_Var2C == 0) {
      g_Fest_Var2C = 1;
      g_Fest_Var18 = 1;
      Script_SetTimer(7,6.0);
      Script_SayDelayed(0x108,0.3);
      Script_SayDelayed(0x42,0.3);
      Script_SayDelayed(0x9b,0.3);
      Script_SayDelayed(0x25d,0.3);
      Script_SayDelayed(0x2d,0.3);
      return 0;
    }
    flag1 = Script_GetFlag(1);
    if (((flag1 == 0) &&
        (flag1 = Script_GetFlag(2), flag1 == 1)) && (g_Fest_Var30 == 0)) {
      g_Fest_Var30 = 1;
      g_Fest_Var18 = 1;
      Script_SetBonusBit(1);
      Script_SetTimer(7,3.0);
      Script_SayDelayed(0x169,1.0);
      return 0;
    }
    flag1 = Script_GetFlag(1);
    if ((flag1 == 1) && (g_Fest_Var3C == 0)) {
      g_Fest_Var3C = 1;
      g_Fest_Var18 = 1;
      Script_SetBonusBit(3);
      Script_SetTimer(7,8.0);
      Script_SayDelayed(0x248,0.5);
      Script_AddCounter(0x2c,2);
      return 0;
    }
    count2 = Script_GetCounter(0x2c);
    if ((count2 == 2) && (g_Fest_Var40 == 0)) {
      g_Fest_Var40 = 1;
      g_Fest_Var18 = 1;
      Script_SetTimer(7,7.0);
      Script_SayDelayed(0x16a,0.0);
      return 0;
    }
    if ((g_Fest_Var30 == 1) && (g_Fest_Var38 == 0)) {
      g_Fest_Var38 = 1;
      g_Fest_Var18 = 1;
      Script_SetTimer(7,0.0);
      Script_SayDelayed(0x92,7.0);
      Script_SayDelayed(0x247,1.0);
      return 0;
    }
  }
  Mission_Fest_Song_Var10_Var24_Etc(dt);
  return 0;
}
RE_HOOK(0x004E306E, Mission_Fest_Update);

// 0x004E36E0: mission table slot End.
s32 __cdecl Mission_Fest_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x56);
  count2 = Script_GetCounter(0x58);
  Script_SetByte7041de(7 - (count1 + count2));
  return 0;
}
RE_HOOK(0x004E36E0, Mission_Fest_End);

// 0x004E3718: event from 0x004E2F30, fires when flag 55==1 and counter 0 >= 0.
void __cdecl Mission_Fest_Sayad_Say11a(void)
{
  Script_SayDelayed(0xad,0.0);
  Script_SayDelayed(0x11a,0.0);
  return;
}
RE_HOOK(0x004E3718, Mission_Fest_Sayad_Say11a);

// 0x004E373B: event from 0x004E2F30, fires when flag 0==0 and counter 11 >= 4.
void __cdecl Mission_Fest_Say1f8_Say11b(void)
{
  Script_SayDelayed(0x1f8,0.0);
  Script_SayDelayed(0x11b,0.0);
  return;
}
RE_HOOK(0x004E373B, Mission_Fest_Say1f8_Say11b);

// 0x004E375E: event from 0x004E2F30, fires when flag 92==1 and counter 0 >= 0.
void __cdecl Mission_Fest_Say2f2(void)
{
  Script_SayDelayed(0x2f2,2.0);
  return;
}
RE_HOOK(0x004E375E, Mission_Fest_Say2f2);

// 0x004E3775
void __cdecl Mission_Fest_Song_Var10_Var24_Etc(f32 dt)
{
  u8 flag1;

  if (((g_Fest_Var10 == 0) && (flag1 = Script_GetFlag(1), flag1 == 1)) &&
     ((flag1 = Script_GetFlag(100), flag1 == 0 ||
      (flag1 = Script_GetFlag(0x7d), flag1 == 1)))) {
    g_Fest_Var10 = 1;
    g_Fest_Var24 = 0;
    if (g_Fest_Var08 != 2) {
      g_Fest_Var08 = 0;
      Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
    }
  }
  if (g_Fest_Var20 == 1) {
    g_Fest_Var20 = 2;
    g_Fest_Var24 = 1;
    if (g_Fest_Var08 != 2) {
      g_Fest_Var08 = 1;
      Script_QueueBoxSong("MUSICRNG_LevelSettings",1);
    }
  }
  flag1 = Script_GetFlag(0x7c);
  if ((flag1 == 0) &&
     (flag1 = Script_GetFlag(0x7d), flag1 == 1)) {
    flag1 = Script_GetFlag(0x6f);
    if (flag1 == 0) {
      if ((g_Fest_Var08 == 2) &&
         (g_Fest_Timer14 = g_Fest_Timer14 - dt, g_Fest_Timer14 <= 0.0f)) {
        g_Fest_Var08 = g_Fest_Var24;
        Script_QueueBoxSong("MUSICRNG_LevelSettings",g_Fest_Var24);
      }
    }
    else {
      if (g_Fest_Var08 != 2) {
        g_Fest_Var08 = 2;
        Script_QueueBoxSong("MUSICRNG_LevelSettings",2);
      }
      g_Fest_Timer14 = 6.0;
    }
  }
  else if (g_Fest_Var08 == 2) {
    g_Fest_Var08 = g_Fest_Var24;
    Script_QueueBoxSong("MUSICRNG_LevelSettings",g_Fest_Var24);
  }
  return;
}
RE_HOOK(0x004E3775, Mission_Fest_Song_Var10_Var24_Etc);

