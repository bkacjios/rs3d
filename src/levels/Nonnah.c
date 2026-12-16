// Mission script: level 2 (Nonnah). Callbacks of the per-level table at 0x005E8738 (+0x20): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define kFlagList_609270 RE_ARRAY(0x00609270, u8)  // 0-terminated flag list passed to Script_SetFlags

#define g_Nonnah_Var80 RE_GLOBAL(0x00653A80, s32)
#define g_Nonnah_Var84 RE_GLOBAL(0x00653A84, s32)
#define g_Nonnah_Var88 RE_GLOBAL(0x00653A88, s32)

s32 __cdecl Mission_Nonnah_Init(void);
s32 __cdecl Mission_Nonnah_Start(void);
s32 __cdecl Mission_Nonnah_End(void);
s32 __cdecl Mission_Nonnah_Update(f32 dt);
void __cdecl Mission_Nonnah_Song(void);
void __cdecl Mission_Nonnah_Saya4(void);
void __cdecl Mission_Nonnah_Say139_dffdb(void);
void __cdecl Mission_Nonnah_Say139_dffef(void);
void __cdecl Mission_Nonnah_Say139_e0003(void);
void __cdecl Mission_Nonnah_Say1f5_e0017(void);
void __cdecl Mission_Nonnah_Say1f5_e002b(void);
void __cdecl Mission_Nonnah_Say1f5_e003f(void);
void __cdecl Mission_Nonnah_Say138_Say1ef_Say10d_e0053(void);
void __cdecl Mission_Nonnah_Say138_Say1ef_Say10d_e0088(void);
void __cdecl Mission_Nonnah_Say138_Say1ef_Say10d_e00bd(void);
void __cdecl Mission_Nonnah_Say53_Say25_Flag6e(void);
void __cdecl Mission_Nonnah_Say53_Say25_Flag6f(void);
void __cdecl Mission_Nonnah_Say53_Say25_Flag70(void);
void __cdecl Mission_Nonnah_Later_e0173(void);
void __cdecl Mission_Nonnah_Say11d_Say1e3_CutsceneCamera04_Etc(void);
void __cdecl Mission_Nonnah_Later_e01c7(void);
void __cdecl Mission_Nonnah_Say11d_Say1e3_CutsceneCamera05_Etc(void);
void __cdecl Mission_Nonnah_Later_e021b(void);
void __cdecl Mission_Nonnah_Say11d_Say1e3_CutsceneCamera06_Etc(void);

// 0x004DF6D0: mission table slot Init.
s32 __cdecl Mission_Nonnah_Init(void)
{
  g_Nonnah_Var80 = 0;
  g_Nonnah_Var84 = 0;
  g_Nonnah_Var88 = 0;
  Script_SetVar70406c(7.5f);
  Script_SetFlag(0x20,1);
  Script_AddEvent((void *)Mission_Nonnah_Saya4,0,0,61,1);
  Script_AddEvent((void *)Mission_Nonnah_Say139_dffdb,4,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say139_dffef,5,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say139_e0003,6,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say1f5_e0017,64,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say1f5_e002b,65,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say1f5_e003f,66,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say138_Say1ef_Say10d_e0053,1,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say138_Say1ef_Say10d_e0088,2,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say138_Say1ef_Say10d_e00bd,3,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say53_Say25_Flag6e,61,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say53_Say25_Flag6f,62,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Say53_Say25_Flag70,63,1,0,0);
  Script_AddEvent((void *)Mission_Nonnah_Later_e0173,0,0,11,4);
  Script_AddEvent((void *)Mission_Nonnah_Later_e01c7,0,0,12,4);
  Script_AddEvent((void *)Mission_Nonnah_Later_e021b,0,0,13,4);
  Script_SetObjectiveBit(1,3);
  return 0;
}
RE_HOOK(0x004DF6D0, Mission_Nonnah_Init);

// 0x004DF86A: mission table slot Start.
s32 __cdecl Mission_Nonnah_Start(void)
{
  return 0;
}
RE_HOOK(0x004DF86A, Mission_Nonnah_Start);

// 0x004DF871: mission table slot End.
s32 __cdecl Mission_Nonnah_End(void)
{
  s32 count1;

  count1 = Script_GetCounter(0x28);
  Script_SetByte7041de(1 - count1);
  return 0;
}
RE_HOOK(0x004DF871, Mission_Nonnah_End);

// 0x004DF899: mission table slot Update.
s32 __cdecl Mission_Nonnah_Update(f32 dt)
{
  u8 flag1;
  s16 tmp2;
  s32 count3;
  f32 value4;

  flag1 = Script_GetFlag(0x65);
  if ((flag1 == 1) && (value4 = Script_GetTimer(7), 6.0f <= value4)) {
    Script_SetFlag(0x65,0);
  }
  flag1 = Script_GetFlag(0x65);
  if (flag1 == 0) {
    flag1 = Script_GetFlag(1);
    if ((((flag1 == 1) &&
         (flag1 = Script_GetFlag(99), flag1 == 0)) &&
        (flag1 = Script_GetFlag(7), flag1 == 1)) &&
       (flag1 = Script_GetFlag(100), flag1 == 0)) {
      Script_SetFlag(100,1);
      Script_SetFlag(0x65,1);
      Script_SetTimer(7,0.0);
      Script_SayDelayed(0x55,0.0);
      return 0;
    }
    flag1 = Script_GetFlag(100);
    if (flag1 == 1) {
      Script_FailMission();
    }
    flag1 = Script_GetFlag(2);
    if (((flag1 == 1) &&
        (flag1 = Script_GetFlag(99), flag1 == 0)) &&
       ((flag1 = Script_GetFlag(8), flag1 == 1 &&
        (flag1 = Script_GetFlag(100), flag1 == 0)))) {
      Script_SetFlag(100,1);
      Script_SetFlag(0x65,1);
      Script_SetTimer(7,0.0);
      Script_SayDelayed(0x55,0.0);
      return 0;
    }
    flag1 = Script_GetFlag(100);
    if (flag1 == 1) {
      Script_FailMission();
    }
    else {
      flag1 = Script_GetFlag(3);
      if (((flag1 == 1) &&
          (flag1 = Script_GetFlag(99), flag1 == 0)) &&
         ((flag1 = Script_GetFlag(9), flag1 == 1 &&
          (flag1 = Script_GetFlag(100), flag1 == 0)))) {
        Script_SetFlag(100,1);
        Script_SetFlag(0x65,1);
        Script_SetTimer(7,0.0);
        Script_SayDelayed(0x55,0.0);
        return 0;
      }
    }
    flag1 = Script_GetFlag(100);
    if (flag1 == 1) {
      Script_FailMission();
    }
    count3 = Script_GetCounter(0x28);
    if ((0 < count3) && (flag1 = Script_GetFlag(0x6d), flag1 == 0)) {
      Script_SetFlag(0x6d,1);
      Script_SetFlag(0x65,1);
      Script_SetTimer(7,0.0);
      Script_SayDelayed(0x56,0.0);
      return 0;
    }
    flag1 = Script_GetFlag(0x6d);
    if (flag1 == 1) {
      Script_FailMission();
    }
  }
  flag1 = Script_GetFlag(0x80);
  if ((flag1 == 1) &&
     (flag1 = Script_GetFlag(0x7f), flag1 == 0)) {
    Script_SetFlag(0x7f,1);
    flag1 = 1;
    tmp2 = Script_Random(3);
    Script_SetFlag(tmp2 + 1,flag1);
  }
  flag1 = Script_GetFlag(0x3b);
  if ((flag1 == 0) && (value4 = Script_GetTimer(1), 100.0f <= value4)
     ) {
    flag1 = Script_GetFlag(1);
    if ((flag1 == 1) &&
       (flag1 = Script_GetFlag(7), flag1 == 0)) {
      Script_SetFlag(0x15,1);
      Script_SetFlag(0x3b,1);
      Script_SetObjectiveBit(0,3);
    }
    flag1 = Script_GetFlag(2);
    if ((flag1 == 1) &&
       (flag1 = Script_GetFlag(8), flag1 == 0)) {
      Script_SetFlag(0x16,1);
      Script_SetFlag(0x3b,1);
      Script_SetObjectiveBit(0,3);
    }
    flag1 = Script_GetFlag(3);
    if ((flag1 == 1) &&
       (flag1 = Script_GetFlag(9), flag1 == 0)) {
      Script_SetFlag(0x17,1);
      Script_SetFlag(0x3b,1);
      Script_SetObjectiveBit(0,3);
    }
  }
  flag1 = Script_GetFlag(0x3c);
  if ((flag1 == 0) && (value4 = Script_GetTimer(2), 60.0f <= value4)
     ) {
    flag1 = Script_GetFlag(1);
    if (flag1 == 1) {
      Script_SetFlag(0xb,1);
      Script_SetFlag(0x3c,1);
    }
    flag1 = Script_GetFlag(2);
    if (flag1 == 1) {
      Script_SetFlag(0xc,1);
      Script_SetFlag(0x3c,1);
    }
    flag1 = Script_GetFlag(3);
    if (flag1 == 1) {
      Script_SetFlag(0xd,1);
      Script_SetFlag(0x3c,1);
    }
  }
  flag1 = Script_GetFlag(99);
  if (((flag1 == 1) &&
      (flag1 = Script_GetFlag(1), flag1 == 1)) && (g_Nonnah_Var80 == 0)) {
    g_Nonnah_Var80 = 1;
    Script_PlayCutscene("Camera_01");
    Script_SetBonusBit(2);
    Mission_Nonnah_Song();
  }
  flag1 = Script_GetFlag(99);
  if (((flag1 == 1) &&
      (flag1 = Script_GetFlag(2), flag1 == 1)) && (g_Nonnah_Var84 == 0)) {
    g_Nonnah_Var84 = 1;
    Script_PlayCutscene("Camera_02");
    Script_SetBonusBit(2);
    Mission_Nonnah_Song();
  }
  flag1 = Script_GetFlag(99);
  if (((flag1 == 1) &&
      (flag1 = Script_GetFlag(3), flag1 == 1)) && (g_Nonnah_Var88 == 0)) {
    g_Nonnah_Var88 = 1;
    Script_PlayCutscene("Camera_03");
    Script_SetBonusBit(2);
    Mission_Nonnah_Song();
  }
  flag1 = Script_GetFlag(0x1f);
  if ((((flag1 == 0) &&
       (flag1 = Script_GetFlag(1), flag1 == 1)) &&
      (flag1 = Script_GetFlag(4), flag1 == 1)) &&
     (flag1 = Script_GetFlag(99), flag1 == 1)) {
    Script_SetTimer(1,0.0);
    Script_SetTimer(2,0.0);
    Script_SetFlag(0x1f,1);
  }
  flag1 = Script_GetFlag(4);
  if ((flag1 == 1) &&
     (flag1 = Script_GetFlag(0x66), flag1 == 0)) {
    Script_SetFlag(0x66,1);
    Script_SetBonusBit(1);
  }
  flag1 = Script_GetFlag(0x1f);
  if (((flag1 == 0) &&
      (flag1 = Script_GetFlag(2), flag1 == 1)) &&
     ((flag1 = Script_GetFlag(5), flag1 == 1 &&
      (flag1 = Script_GetFlag(99), flag1 == 1)))) {
    Script_SetTimer(1,0.0);
    Script_SetTimer(2,0.0);
    Script_SetFlag(0x1f,1);
  }
  flag1 = Script_GetFlag(5);
  if ((flag1 == 1) &&
     (flag1 = Script_GetFlag(0x66), flag1 == 0)) {
    Script_SetFlag(0x66,1);
    Script_SetBonusBit(1);
  }
  flag1 = Script_GetFlag(0x1f);
  if ((((flag1 == 0) &&
       (flag1 = Script_GetFlag(3), flag1 == 1)) &&
      (flag1 = Script_GetFlag(6), flag1 == 1)) &&
     (flag1 = Script_GetFlag(99), flag1 == 1)) {
    Script_SetTimer(1,0.0);
    Script_SetTimer(2,0.0);
    Script_SetFlag(0x1f,1);
  }
  flag1 = Script_GetFlag(6);
  if ((flag1 == 1) &&
     (flag1 = Script_GetFlag(0x66), flag1 == 0)) {
    Script_SetFlag(0x66,1);
    Script_SetBonusBit(1);
  }
  flag1 = Script_GetFlag(0x1f);
  if (((flag1 == 1) &&
      (flag1 = Script_GetFlag(0x20), flag1 == 1)) &&
     ((flag1 = Script_GetFlag(0x21), flag1 == 1 &&
      (flag1 = Script_GetFlag(99), flag1 == 1)))) {
    Script_WinMission();
  }
  return 0;
}
RE_HOOK(0x004DF899, Mission_Nonnah_Update);

// 0x004DFFA4
void __cdecl Mission_Nonnah_Song(void)
{
  Script_SetFlags(kFlagList_609270,0);
  Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
  return;
}
RE_HOOK(0x004DFFA4, Mission_Nonnah_Song);

// 0x004DFFC7: event from 0x004DF6D0, fires when flag 0==0 and counter 61 >= 1.
void __cdecl Mission_Nonnah_Saya4(void)
{
  Script_SayDelayed(0xa4,0.0);
  return;
}
RE_HOOK(0x004DFFC7, Mission_Nonnah_Saya4);

// 0x004DFFDB: event from 0x004DF6D0, fires when flag 4==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say139_dffdb(void)
{
  Script_SayDelayed(0x139,0.0);
  return;
}
RE_HOOK(0x004DFFDB, Mission_Nonnah_Say139_dffdb);

// 0x004DFFEF: event from 0x004DF6D0, fires when flag 5==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say139_dffef(void)
{
  Script_SayDelayed(0x139,0.0);
  return;
}
RE_HOOK(0x004DFFEF, Mission_Nonnah_Say139_dffef);

// 0x004E0003: event from 0x004DF6D0, fires when flag 6==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say139_e0003(void)
{
  Script_SayDelayed(0x139,0.0);
  return;
}
RE_HOOK(0x004E0003, Mission_Nonnah_Say139_e0003);

// 0x004E0017: event from 0x004DF6D0, fires when flag 64==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say1f5_e0017(void)
{
  Script_SayDelayed(0x1f5,0.0);
  return;
}
RE_HOOK(0x004E0017, Mission_Nonnah_Say1f5_e0017);

// 0x004E002B: event from 0x004DF6D0, fires when flag 65==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say1f5_e002b(void)
{
  Script_SayDelayed(0x1f5,0.0);
  return;
}
RE_HOOK(0x004E002B, Mission_Nonnah_Say1f5_e002b);

// 0x004E003F: event from 0x004DF6D0, fires when flag 66==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say1f5_e003f(void)
{
  Script_SayDelayed(0x1f5,0.0);
  return;
}
RE_HOOK(0x004E003F, Mission_Nonnah_Say1f5_e003f);

// 0x004E0053: event from 0x004DF6D0, fires when flag 1==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say138_Say1ef_Say10d_e0053(void)
{
  Script_SayDelayed(0x138,0.0);
  Script_SayDelayed(0x1ef,0.0);
  Script_SayDelayed(0x10d,1.0);
  return;
}
RE_HOOK(0x004E0053, Mission_Nonnah_Say138_Say1ef_Say10d_e0053);

// 0x004E0088: event from 0x004DF6D0, fires when flag 2==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say138_Say1ef_Say10d_e0088(void)
{
  Script_SayDelayed(0x138,0.0);
  Script_SayDelayed(0x1ef,0.0);
  Script_SayDelayed(0x10d,1.0);
  return;
}
RE_HOOK(0x004E0088, Mission_Nonnah_Say138_Say1ef_Say10d_e0088);

// 0x004E00BD: event from 0x004DF6D0, fires when flag 3==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say138_Say1ef_Say10d_e00bd(void)
{
  Script_SayDelayed(0x138,0.0);
  Script_SayDelayed(0x1ef,0.0);
  Script_SayDelayed(0x10d,1.0);
  return;
}
RE_HOOK(0x004E00BD, Mission_Nonnah_Say138_Say1ef_Say10d_e00bd);

// 0x004E00F2: event from 0x004DF6D0, fires when flag 61==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say53_Say25_Flag6e(void)
{
  Script_SayDelayed(0x53,3.0);
  Script_SayDelayed(0x25,0.5);
  Script_SetFlag(0x6e,1);
  return;
}
RE_HOOK(0x004E00F2, Mission_Nonnah_Say53_Say25_Flag6e);

// 0x004E0121: event from 0x004DF6D0, fires when flag 62==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say53_Say25_Flag6f(void)
{
  Script_SayDelayed(0x53,0.0);
  Script_SayDelayed(0x25,0.0);
  Script_SetFlag(0x6f,1);
  return;
}
RE_HOOK(0x004E0121, Mission_Nonnah_Say53_Say25_Flag6f);

// 0x004E014A: event from 0x004DF6D0, fires when flag 63==1 and counter 0 >= 0.
void __cdecl Mission_Nonnah_Say53_Say25_Flag70(void)
{
  Script_SayDelayed(0x53,0.0);
  Script_SayDelayed(0x25,0.0);
  Script_SetFlag(0x70,1);
  return;
}
RE_HOOK(0x004E014A, Mission_Nonnah_Say53_Say25_Flag70);

// 0x004E0173: event from 0x004DF6D0, fires when flag 0==0 and counter 11 >= 4.
void __cdecl Mission_Nonnah_Later_e0173(void)
{
  Script_AddDeferredCall((void *)Mission_Nonnah_Say11d_Say1e3_CutsceneCamera04_Etc, 1.5f);
  return;
}
RE_HOOK(0x004E0173, Mission_Nonnah_Later_e0173);

// 0x004E018A: scheduled by 0x004E0173 after 1.50 s.
void __cdecl Mission_Nonnah_Say11d_Say1e3_CutsceneCamera04_Etc(void)
{
  Script_SayDelayed(0x11d,0.0);
  Script_SayDelayed(0x1e3,0.5);
  Script_PlayCutscene("Camera_04");
  Script_PlayJingle(3);
  return;
}
RE_HOOK(0x004E018A, Mission_Nonnah_Say11d_Say1e3_CutsceneCamera04_Etc);

// 0x004E01C7: event from 0x004DF6D0, fires when flag 0==0 and counter 12 >= 4.
void __cdecl Mission_Nonnah_Later_e01c7(void)
{
  Script_AddDeferredCall((void *)Mission_Nonnah_Say11d_Say1e3_CutsceneCamera05_Etc, 1.5f);
  return;
}
RE_HOOK(0x004E01C7, Mission_Nonnah_Later_e01c7);

// 0x004E01DE: scheduled by 0x004E01C7 after 1.50 s.
void __cdecl Mission_Nonnah_Say11d_Say1e3_CutsceneCamera05_Etc(void)
{
  Script_SayDelayed(0x11d,0.0);
  Script_SayDelayed(0x1e3,0.5);
  Script_PlayCutscene("Camera_05");
  Script_PlayJingle(3);
  return;
}
RE_HOOK(0x004E01DE, Mission_Nonnah_Say11d_Say1e3_CutsceneCamera05_Etc);

// 0x004E021B: event from 0x004DF6D0, fires when flag 0==0 and counter 13 >= 4.
void __cdecl Mission_Nonnah_Later_e021b(void)
{
  Script_AddDeferredCall((void *)Mission_Nonnah_Say11d_Say1e3_CutsceneCamera06_Etc, 1.5f);
  return;
}
RE_HOOK(0x004E021B, Mission_Nonnah_Later_e021b);

// 0x004E0232: scheduled by 0x004E021B after 1.50 s.
void __cdecl Mission_Nonnah_Say11d_Say1e3_CutsceneCamera06_Etc(void)
{
  Script_SayDelayed(0x11d,0.0);
  Script_SayDelayed(0x1e3,0.5);
  Script_PlayCutscene("Camera_06");
  Script_PlayJingle(3);
  return;
}
RE_HOOK(0x004E0232, Mission_Nonnah_Say11d_Say1e3_CutsceneCamera06_Etc);

