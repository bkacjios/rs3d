// Mission script: level 12 (Chandrila). Callbacks of the per-level table at 0x005E8738 (+0xC0): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Chandrila_Timer48 RE_GLOBAL(0x00653B48, f32)
#define g_Chandrila_Var4C RE_GLOBAL(0x00653B4C, s32)
#define g_Chandrila_Var50 RE_GLOBAL(0x00653B50, s32)

s32 __cdecl Mission_Chandrila_Init(void);
s32 __cdecl Mission_Chandrila_Start(void);
s32 __cdecl Mission_Chandrila_End(void);
s32 __cdecl Mission_Chandrila_Update(f32 dt);
void __cdecl Mission_Chandrila_Say37_Say11a_Saybf(void);
void __cdecl Mission_Chandrila_Say38_Say11a(void);
void __cdecl Mission_Chandrila_Later_e3b81(void);
void __cdecl Mission_Chandrila_CutsceneCityCam01_Say1d1_Jingle4_Etc(void);
void __cdecl Mission_Chandrila_Later_e3be8(void);
void __cdecl Mission_Chandrila_CutsceneCameraATST_Say2ca_Jingle3(void);
void __cdecl Mission_Chandrila_Later_e3c2d(void);
void __cdecl Mission_Chandrila_CutsceneCityCam02_Say2a5_Jingle4(void);
void __cdecl Mission_Chandrila_Say1e6_Say256(void);
void __cdecl Mission_Chandrila_Bonus1(void);
void __cdecl Mission_Chandrila_Sayab_Say11b(void);
void __cdecl Mission_Chandrila_Say296(void);
void __cdecl Mission_Chandrila_Song_Var50(f32 dt);

// 0x004E3910: mission table slot Init.
s32 __cdecl Mission_Chandrila_Init(void)
{
  g_Chandrila_Timer48 = 0;
  g_Chandrila_Var50 = 0;
  g_Chandrila_Var4C = 1;
  Script_SetVar70406c(7.5f);
  Script_AddEvent((void *)Mission_Chandrila_Say37_Say11a_Saybf,11,1,0,0);
  Script_AddEvent((void *)Mission_Chandrila_Say38_Say11a,0,0,10,2);
  Script_AddEvent((void *)Mission_Chandrila_Later_e3b81,61,1,0,0);
  Script_AddEvent((void *)Mission_Chandrila_Bonus1,97,1,0,0);
  Script_AddEvent((void *)Mission_Chandrila_Say1e6_Say256,12,1,0,0);
  Script_AddEvent((void *)Mission_Chandrila_Later_e3c2d,0,0,32,1);
  Script_AddEvent((void *)Mission_Chandrila_Later_e3be8,0,0,40,3);
  Script_AddEvent((void *)Mission_Chandrila_Sayab_Say11b,77,1,0,0);
  Script_AddEvent((void *)Mission_Chandrila_Say296,92,1,0,0);
  return 0;
}
RE_HOOK(0x004E3910, Mission_Chandrila_Init);

// 0x004E39FF: mission table slot Start.
s32 __cdecl Mission_Chandrila_Start(void)
{
  return 0;
}
RE_HOOK(0x004E39FF, Mission_Chandrila_Start);

// 0x004E3A06: mission table slot End.
s32 __cdecl Mission_Chandrila_End(void)
{
  s32 count1;

  count1 = Script_GetCounter(10);
  Script_SetByte7041de(4 - count1);
  return 0;
}
RE_HOOK(0x004E3A06, Mission_Chandrila_End);

// 0x004E3A2E: mission table slot Update.
s32 __cdecl Mission_Chandrila_Update(f32 dt)
{
  u8 flag1;
  s32 count2;

  flag1 = Script_GetFlag(0x51);
  if (flag1 == 1) {
    Script_FailMission();
    Script_SayDelayed(0x5d,0.0);
    Script_SayDelayed(0x14b,0.0);
  }
  count2 = Script_GetCounter(0x14);
  if (6 < count2) {
    Script_FailMission();
    Script_SayDelayed(0x5d,0.0);
    Script_SayDelayed(0x14b,0.0);
  }
  count2 = Script_GetCounter(0x1f);
  if (2 < count2) {
    Script_FailMission();
    Script_SayDelayed(0x5d,0.0);
    Script_SayDelayed(0x14b,0.0);
  }
  count2 = Script_GetCounter(10);
  if (3 < count2) {
    Script_FailMission();
    Script_SayDelayed(0x1d0,0.0);
  }
  count2 = Script_GetCounter(0x20);
  if (0 < count2) {
    count2 = Script_GetCounter(0x1e);
    if (2 < count2) {
      flag1 = Script_GetFlag(0x61);
      if (flag1 == 1) {
        Script_WinMission();
      }
    }
  }
  if (g_Chandrila_Var4C != 0) {
    Mission_Chandrila_Song_Var50(dt);
  }
  return 0;
}
RE_HOOK(0x004E3A2E, Mission_Chandrila_Update);

// 0x004E3B2C: event from 0x004E3910, fires when flag 11==1 and counter 0 >= 0.
void __cdecl Mission_Chandrila_Say37_Say11a_Saybf(void)
{
  Script_SayDelayed(0x37,0.0);
  Script_SayDelayed(0x11a,0.0);
  Script_SayDelayed(0xbf,1.5);
  return;
}
RE_HOOK(0x004E3B2C, Mission_Chandrila_Say37_Say11a_Saybf);

// 0x004E3B5E: event from 0x004E3910, fires when flag 0==0 and counter 10 >= 2.
void __cdecl Mission_Chandrila_Say38_Say11a(void)
{
  Script_SayDelayed(0x38,0.0);
  Script_SayDelayed(0x11a,0.2);
  return;
}
RE_HOOK(0x004E3B5E, Mission_Chandrila_Say38_Say11a);

// 0x004E3B81: event from 0x004E3910, fires when flag 61==1 and counter 0 >= 0.
void __cdecl Mission_Chandrila_Later_e3b81(void)
{
  Script_AddDeferredCall((void *)Mission_Chandrila_CutsceneCityCam01_Say1d1_Jingle4_Etc, 1.5f);
  return;
}
RE_HOOK(0x004E3B81, Mission_Chandrila_Later_e3b81);

// 0x004E3B98: scheduled by 0x004E3B81 after 1.50 s.
void __cdecl Mission_Chandrila_CutsceneCityCam01_Say1d1_Jingle4_Etc(void)
{
  Script_PlayCutscene("City_Cam_01");
  Script_SayDelayed(0x1d1,0.0);
  Script_PlayJingle(4);
  Script_SetFlag(0x78,1);
  g_Chandrila_Var4C = 0;
  Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
  return;
}
RE_HOOK(0x004E3B98, Mission_Chandrila_CutsceneCityCam01_Say1d1_Jingle4_Etc);

// 0x004E3BE8: event from 0x004E3910, fires when flag 0==0 and counter 40 >= 3.
void __cdecl Mission_Chandrila_Later_e3be8(void)
{
  Script_AddDeferredCall((void *)Mission_Chandrila_CutsceneCameraATST_Say2ca_Jingle3, 1.5f);
  return;
}
RE_HOOK(0x004E3BE8, Mission_Chandrila_Later_e3be8);

// 0x004E3BFF: scheduled by 0x004E3BE8 after 1.50 s.
void __cdecl Mission_Chandrila_CutsceneCameraATST_Say2ca_Jingle3(void)
{
  Script_PlayCutscene("Camera_AT_ST");
  Script_SayDelayed(0x2ca,5.0);
  Script_PlayJingle(3);
  return;
}
RE_HOOK(0x004E3BFF, Mission_Chandrila_CutsceneCameraATST_Say2ca_Jingle3);

// 0x004E3C2D: event from 0x004E3910, fires when flag 0==0 and counter 32 >= 1.
void __cdecl Mission_Chandrila_Later_e3c2d(void)
{
  Script_AddDeferredCall((void *)Mission_Chandrila_CutsceneCityCam02_Say2a5_Jingle4, 0.200000003f);
  return;
}
RE_HOOK(0x004E3C2D, Mission_Chandrila_Later_e3c2d);

// 0x004E3C44: scheduled by 0x004E3C2D after 0.20 s.
void __cdecl Mission_Chandrila_CutsceneCityCam02_Say2a5_Jingle4(void)
{
  Script_PlayCutscene("City_Cam_02");
  Script_SayDelayed(0x2a5,0.0);
  Script_PlayJingle(4);
  return;
}
RE_HOOK(0x004E3C44, Mission_Chandrila_CutsceneCityCam02_Say2a5_Jingle4);

// 0x004E3C6F: event from 0x004E3910, fires when flag 12==1 and counter 0 >= 0.
void __cdecl Mission_Chandrila_Say1e6_Say256(void)
{
  Script_SayDelayed(0x1e6,0.0);
  Script_SayDelayed(0x256,0.0);
  return;
}
RE_HOOK(0x004E3C6F, Mission_Chandrila_Say1e6_Say256);

// 0x004E3C92: event from 0x004E3910, fires when flag 97==1 and counter 0 >= 0.
void __cdecl Mission_Chandrila_Bonus1(void)
{
  Script_SendToActor("Train_Engine",0,0,0x40000000);
  Script_SetBonusBit(1);
  return;
}
RE_HOOK(0x004E3C92, Mission_Chandrila_Bonus1);

// 0x004E3CB7: event from 0x004E3910, fires when flag 77==1 and counter 0 >= 0.
void __cdecl Mission_Chandrila_Sayab_Say11b(void)
{
  Script_SayDelayed(0xab,0.0);
  Script_SayDelayed(0x11b,0.0);
  return;
}
RE_HOOK(0x004E3CB7, Mission_Chandrila_Sayab_Say11b);

// 0x004E3CDA: event from 0x004E3910, fires when flag 92==1 and counter 0 >= 0.
void __cdecl Mission_Chandrila_Say296(void)
{
  Script_SayDelayed(0x296,0.0);
  return;
}
RE_HOOK(0x004E3CDA, Mission_Chandrila_Say296);

// 0x004E3CEE
void __cdecl Mission_Chandrila_Song_Var50(f32 dt)
{
  s32 count1;
  f32 distance;

  count1 = Script_GetCounter(0x78);
  if (count1 == 0) {
    distance = Script_DistanceToActor("Train_Cargo_02");
  }
  else {
    count1 = Script_GetCounter(0x79);
    if (count1 == 0) {
      distance = Script_DistanceToActor("Train_Cargo_01");
    }
    else {
      distance = Script_DistanceToActor("Train_Engine");
    }
  }
  if (20.0f <= distance) {
    if ((g_Chandrila_Var50 != 0) &&
       (g_Chandrila_Timer48 = g_Chandrila_Timer48 - dt, g_Chandrila_Timer48 <= 0.0f)) {
      g_Chandrila_Var50 = 0;
      Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
    }
  }
  else {
    if (g_Chandrila_Var50 == 0) {
      g_Chandrila_Var50 = 1;
      Script_QueueBoxSong("MUSICRNG_LevelSettings",1);
    }
    g_Chandrila_Timer48 = 10.0;
  }
  return;
}
RE_HOOK(0x004E3CEE, Mission_Chandrila_Song_Var50);

