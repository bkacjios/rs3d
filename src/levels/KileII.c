// Mission script: level 7 (KileII). Callbacks of the per-level table at 0x005E8738 (+0x70): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_KileII_VarBC RE_GLOBAL(0x00653ABC, s32)
#define g_KileII_VarC0 RE_GLOBAL(0x00653AC0, s32)
#define g_KileII_VarC4 RE_GLOBAL(0x00653AC4, s32)
#define g_KileII_VarC8 RE_GLOBAL(0x00653AC8, s32)
#define g_KileII_VarCC RE_GLOBAL(0x00653ACC, s32)

s32 __cdecl Mission_KileII_Init(void);
s32 __cdecl Mission_KileII_Start(void);
s32 __cdecl Mission_KileII_End(void);
s32 __cdecl Mission_KileII_Update(f32 dt);

// 0x004E17D0: mission table slot Init.
s32 __cdecl Mission_KileII_Init(void)
{
  g_KileII_VarC8 = 0;
  g_KileII_VarC0 = 0;
  g_KileII_VarCC = 0;
  g_KileII_VarBC = 0;
  g_KileII_VarC4 = 0;
  Script_SetVar70406c(7.5f);
  return 0;
}
RE_HOOK(0x004E17D0, Mission_KileII_Init);

// 0x004E1816: mission table slot Start.
s32 __cdecl Mission_KileII_Start(void)
{
  return 0;
}
RE_HOOK(0x004E1816, Mission_KileII_Start);

// 0x004E181D: mission table slot End.
s32 __cdecl Mission_KileII_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x80);
  count2 = Script_GetCounter(0x80);
  Script_SetByte7041de(-(count1 + count2));
  return 0;
}
RE_HOOK(0x004E181D, Mission_KileII_End);

// 0x004E1858: mission table slot Update.
s32 __cdecl Mission_KileII_Update(f32 dt)
{
  u8 flag1;
  s32 count2;

  flag1 = Script_GetFlag(0x61);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(0x62);
    if (flag1 == 0) {
      flag1 = Script_GetFlag(99);
      if ((flag1 == 0) && (g_KileII_VarCC == 0)) {
        g_KileII_VarCC = 1;
        Script_PlayCutscene("cam_2");
        Script_SetFlag(0x3d,1);
        Script_SayDelayed(0x8a,0.5);
        Script_SayDelayed(0x11a,0.5);
      }
    }
  }
  flag1 = Script_GetFlag(0x61);
  if (flag1 == 0) {
    flag1 = Script_GetFlag(0x62);
    if (flag1 == 1) {
      flag1 = Script_GetFlag(99);
      if ((flag1 == 0) && (g_KileII_VarC8 == 0)) {
        g_KileII_VarC8 = 1;
        Script_PlayCutscene("cam_1");
        Script_SetFlag(0x40,1);
        Script_SayDelayed(0x2a6,0.5);
        Script_SayDelayed(0x8b,3.0);
      }
    }
  }
  flag1 = Script_GetFlag(0x61);
  if (flag1 == 0) {
    flag1 = Script_GetFlag(0x62);
    if (flag1 == 0) {
      flag1 = Script_GetFlag(99);
      if ((flag1 == 1) && (g_KileII_VarC0 == 0)) {
        g_KileII_VarC0 = 1;
        Script_PlayCutscene("cam_1c");
        Script_SetFlag(0x43,1);
        Script_SayDelayed(0x2a6,0.5);
        Script_SayDelayed(0x8a,3.0);
      }
    }
  }
  count2 = Script_GetCounter(0x14);
  if (0x14 < count2) {
    flag1 = Script_GetFlag(0x61);
    if (flag1 == 0) {
      Script_SetFlag(0x61,1);
      Script_AddCounter(99,1);
      Script_SetBonusBit(2);
      Script_SetFlag(0x78,1);
    }
  }
  count2 = Script_GetCounter(0x1e);
  if (9 < count2) {
    flag1 = Script_GetFlag(0x62);
    if (flag1 == 0) {
      Script_SetFlag(0x62,1);
      Script_AddCounter(99,1);
      Script_SetBonusBit(1);
      Script_SetFlag(0x79,1);
    }
  }
  count2 = Script_GetCounter(0x28);
  if (5 < count2) {
    flag1 = Script_GetFlag(99);
    if (flag1 == 0) {
      Script_SetFlag(99,1);
      Script_AddCounter(99,1);
      Script_SetBonusBit(3);
      Script_SetFlag(0x7a,1);
    }
  }
  count2 = Script_GetCounter(0x28);
  if (5 < count2) {
    count2 = Script_GetCounter(0x1e);
    if (9 < count2) {
      flag1 = Script_GetFlag(0x6a);
      if ((flag1 == 0) && (g_KileII_VarBC == 0)) {
        g_KileII_VarBC = 1;
        Script_SetFlag(0x29,1);
        Script_PlayCutscene("Camera_Shuttle_01");
        Script_PlayJingle(3);
      }
    }
  }
  count2 = Script_GetCounter(0x14);
  if (count2 == 0x13) {
    flag1 = Script_GetFlag(0x62);
    if (flag1 == 1) {
      flag1 = Script_GetFlag(99);
      if ((flag1 == 1) && (g_KileII_VarC4 == 0)) {
        g_KileII_VarC4 = 1;
        Script_SetFlag(0x32,1);
        Script_PlayCutscene("Wedge_Cam_1");
        Script_SayDelayed(0x23d,0.0);
        Script_SayDelayed(0x155,0.5);
        Script_SayDelayed(0x89,0.0);
        Script_SayDelayed(0x103,0.0);
        Script_SayDelayed(0x156,0.5);
        Script_SayDelayed(0x149,0.5);
      }
    }
  }
  flag1 = Script_GetFlag(0x61);
  if (flag1 == 1) {
    count2 = Script_GetCounter(0x1e);
    if (count2 == 8) {
      flag1 = Script_GetFlag(99);
      if ((flag1 == 1) && (g_KileII_VarC4 == 0)) {
        g_KileII_VarC4 = 1;
        Script_SetFlag(0x32,1);
        Script_PlayCutscene("Wedge_Cam_1");
        Script_SayDelayed(0x23d,0.0);
        Script_SayDelayed(0x155,0.5);
        Script_SayDelayed(0x89,0.0);
        Script_SayDelayed(0x103,0.0);
        Script_SayDelayed(0x156,0.5);
        Script_SayDelayed(0x149,0.5);
      }
    }
  }
  flag1 = Script_GetFlag(0x61);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(0x62);
    if (flag1 == 1) {
      count2 = Script_GetCounter(0x28);
      if ((count2 == 4) && (g_KileII_VarC4 == 0)) {
        g_KileII_VarC4 = 1;
        Script_SetFlag(0x32,1);
        Script_PlayCutscene("Wedge_Cam_1");
        Script_SayDelayed(0x23d,0.0);
        Script_SayDelayed(0x155,0.5);
        Script_SayDelayed(0x89,0.0);
        Script_SayDelayed(0x103,0.0);
        Script_SayDelayed(0x156,0.5);
        Script_SayDelayed(0x149,0.5);
      }
    }
  }
  count2 = Script_GetCounter(99);
  if (2 < count2) {
    Script_FailMission();
  }
  return 0;
}
RE_HOOK(0x004E1858, Mission_KileII_Update);

