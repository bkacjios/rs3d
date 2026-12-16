// Mission script: level 16 (Bonus1). Callbacks of the per-level table at 0x005E8738 (+0x100): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Bonus1_VarA8 RE_GLOBAL(0x00653BA8, s32)
#define g_Bonus1_VarAC RE_GLOBAL(0x00653BAC, s32)
#define g_Bonus1_VarB0 RE_GLOBAL(0x00653BB0, s32)
#define g_Bonus1_VarB4 RE_GLOBAL(0x00653BB4, s32)
#define g_Bonus1_VarB8 RE_GLOBAL(0x00653BB8, s32)
#define g_Bonus1_VarBC RE_GLOBAL(0x00653BBC, s32)
#define g_Bonus1_VarC0 RE_GLOBAL(0x00653BC0, s32)
#define g_Bonus1_VarC4 RE_GLOBAL(0x00653BC4, s32)

s32 __cdecl Mission_Bonus1_Init(void);
s32 __cdecl Mission_Bonus1_Start(void);
s32 __cdecl Mission_Bonus1_End(void);
s32 __cdecl Mission_Bonus1_Update(f32 dt);
void __cdecl Mission_Bonus1_Varc0(void);
void __cdecl Mission_Bonus1_Song_Jingle1_Jingle0_Etc(void);

// 0x004E4F40: mission table slot Init.
s32 __cdecl Mission_Bonus1_Init(void)
{
  g_Bonus1_VarAC = 0;
  g_Bonus1_VarB8 = 0;
  g_Bonus1_VarC0 = 0;
  g_Bonus1_VarB0 = 0;
  g_Bonus1_VarC4 = 0;
  g_Bonus1_VarB4 = 0;
  g_Bonus1_VarBC = 0;
  g_Bonus1_VarA8 = 0;
  return 0;
}
RE_HOOK(0x004E4F40, Mission_Bonus1_Init);

// 0x004E4F97: mission table slot Start.
s32 __cdecl Mission_Bonus1_Start(void)
{
  return 0;
}
RE_HOOK(0x004E4F97, Mission_Bonus1_Start);

// 0x004E4F9E: mission table slot End.
s32 __cdecl Mission_Bonus1_End(void)
{
  return 0;
}
RE_HOOK(0x004E4F9E, Mission_Bonus1_End);

// 0x004E4FA5: mission table slot Update.
s32 __cdecl Mission_Bonus1_Update(f32 dt)
{
  u8 flag1;
  s32 count2;
  f32 value3;

  flag1 = Script_IsRetry();
  if ((flag1 == 0) && (g_Bonus1_VarAC == 0)) {
    g_Bonus1_VarAC = 1;
    Script_SayDelayed(0x17e,0.0);
    Script_SayDelayed(0x17f,0.0);
    Script_SayDelayed(0x26a,0.0);
    Script_SayDelayed(0x39,0.0);
    Script_SayDelayed(0x180,0.0);
    Script_SayDelayed(0x252,0.0);
  }
  flag1 = Script_GetFlag(3);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(7);
    if ((flag1 == 1) && (g_Bonus1_VarB8 == 0)) {
      Script_WinMission();
      Script_PlayCutscene("Camera_Win");
      Script_SayDelayed(0x182,0.0);
      Script_SayDelayed(0x253,0.0);
      Script_SayDelayed(0x148,0.0);
      Script_SetFlag(0xb,1);
      Script_SetByte7041de(3);
      g_Bonus1_VarB8 = 1;
    }
  }
  flag1 = Script_GetFlag(3);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(8);
    if ((flag1 == 1) && (g_Bonus1_VarB8 == 0)) {
      Script_WinMission();
      Script_PlayCutscene("Camera_Win");
      Script_SayDelayed(0x181,0.0);
      Script_SetFlag(0xb,1);
      Script_SetByte7041de(2);
      g_Bonus1_VarB8 = 1;
    }
  }
  flag1 = Script_GetFlag(3);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(9);
    if ((flag1 == 1) && (g_Bonus1_VarB8 == 0)) {
      Script_WinMission();
      Script_PlayCutscene("Camera_Win");
      Script_SayDelayed(0x181,0.0);
      Script_SetFlag(0xb,1);
      Script_SetByte7041de(1);
      g_Bonus1_VarB8 = 1;
    }
  }
  flag1 = Script_GetFlag(5);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(7);
    if ((flag1 == 1) && (g_Bonus1_VarB8 == 0)) {
      Script_FailMission();
      Script_PlayCutscene("Camera_Lose");
      Script_SayDelayed(0x3a,0.0);
      Script_SetFlag(10,1);
      Script_SetByte7041de(0);
      g_Bonus1_VarB8 = 1;
    }
  }
  flag1 = Script_GetFlag(4);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(9);
    if ((flag1 == 1) && (g_Bonus1_VarB8 == 0)) {
      Script_FailMission();
      Script_PlayCutscene("Camera_Lose");
      Script_SayDelayed(0x3a,0.0);
      Script_SetFlag(10,1);
      Script_SetByte7041de(0);
      g_Bonus1_VarB8 = 1;
    }
  }
  flag1 = Script_GetFlag(6);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(8);
    if ((flag1 == 1) && (g_Bonus1_VarB8 == 0)) {
      Script_FailMission();
      Script_PlayCutscene("Camera_Lose");
      Script_SayDelayed(0x3a,0.0);
      Script_SayDelayed(0x143,0.0);
      Script_SetFlag(10,1);
      Script_SetByte7041de(0);
      g_Bonus1_VarB8 = 1;
    }
  }
  flag1 = Script_GetFlag(3);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(8);
    if (flag1 == 0) {
      flag1 = Script_GetFlag(9);
      if (flag1 == 0) {
        flag1 = Script_GetFlag(7);
        if ((flag1 == 0) && (g_Bonus1_VarB8 == 0)) {
          Script_FailMission();
          Script_PlayCutscene("Camera_Lose");
          Script_SayDelayed(0x26b,0.0);
          Script_SayDelayed(0x3a,0.0);
          g_Bonus1_VarB8 = 1;
          Script_SetFlag(10,1);
          Script_SetByte7041de(0);
        }
      }
    }
  }
  value3 = Script_GetPlayerHeight();
  if ((value3 < -24.0f) && (g_Bonus1_VarC0 == 0)) {
    g_Bonus1_VarC0 = 1;
    Script_Say(0x26b);
    Script_AddCounter(2,1);
    Script_AddDeferredCall((void *)Mission_Bonus1_Varc0, 1.5f);
  }
  count2 = Script_GetCounter(2);
  if (1 < count2) {
    Script_FailMission();
    Script_PlayCutscene("Camera_Lose");
    Script_SayDelayed(0x26b,0.0);
    Script_SayDelayed(0x3a,0.0);
    g_Bonus1_VarB8 = 1;
    Script_SetFlag(10,1);
    Script_SetByte7041de(0);
  }
  flag1 = Script_GetFlag(0x14);
  if ((flag1 == 1) && (g_Bonus1_VarB0 == 0)) {
    Script_FailMission();
    Script_SayDelayed(0x1f0,0.0);
    g_Bonus1_VarB0 = 1;
  }
  flag1 = Script_GetFlag(0x15);
  if ((flag1 == 1) && (g_Bonus1_VarC4 == 0)) {
    Script_FailMission();
    Script_SayDelayed(0x1f0,0.0);
    g_Bonus1_VarC4 = 1;
  }
  flag1 = Script_GetFlag(0x16);
  if ((flag1 == 1) && (g_Bonus1_VarB4 == 0)) {
    Script_FailMission();
    Script_SayDelayed(0x1f0,0.0);
    g_Bonus1_VarB4 = 1;
  }
  Mission_Bonus1_Song_Jingle1_Jingle0_Etc();
  return 0;
}
RE_HOOK(0x004E4FA5, Mission_Bonus1_Update);

// 0x004E54A0: scheduled by 0x004E4FA5 after 1.50 s.
void __cdecl Mission_Bonus1_Varc0(void)
{
  g_Bonus1_VarC0 = 0;
  return;
}
RE_HOOK(0x004E54A0, Mission_Bonus1_Varc0);

// 0x004E54AF
void __cdecl Mission_Bonus1_Song_Jingle1_Jingle0_Etc(void)
{
  u8 flag1;

  if (g_Bonus1_VarBC == 0) {
    flag1 = Script_GetFlag(9);
    if (flag1 == 0) {
      flag1 = Script_GetFlag(8);
      if (flag1 == 0) {
        flag1 = Script_GetFlag(7);
        if (flag1 != 0) {
          g_Bonus1_VarBC = 3;
        }
      }
      else {
        g_Bonus1_VarBC = 2;
      }
    }
    else {
      g_Bonus1_VarBC = 1;
    }
    Script_QueueBoxSong("MUSICRNG_LevelSettings",g_Bonus1_VarBC);
  }
  else if (g_Bonus1_VarA8 == 0) {
    flag1 = Script_GetFlag(3);
    if (flag1 == 0) {
      if (g_Bonus1_VarB8 != 0) {
        g_Bonus1_VarA8 = 1;
        Script_PlayJingle(1);
      }
    }
    else {
      g_Bonus1_VarA8 = 1;
      Script_PlayJingle(0);
    }
  }
  return;
}
RE_HOOK(0x004E54AF, Mission_Bonus1_Song_Jingle1_Jingle0_Etc);

