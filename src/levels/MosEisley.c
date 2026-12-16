// Mission script: level 0 (MosEisley). Callbacks of the per-level table at 0x005E8738 (+0x0): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_MosEisley_Var58 RE_GLOBAL(0x00653A58, s32)
#define g_MosEisley_Var5C RE_GLOBAL(0x00653A5C, s32)
#define g_MosEisley_Var60 RE_GLOBAL(0x00653A60, s32)
#define g_MosEisley_Var64 RE_GLOBAL(0x00653A64, s32)
#define g_MosEisley_Var68 RE_GLOBAL(0x00653A68, s32)
#define g_MosEisley_Var6C RE_GLOBAL(0x00653A6C, s32)
#define g_MosEisley_Var70 RE_GLOBAL(0x00653A70, s32)

s32 __cdecl Mission_MosEisley_Init(void);
s32 __cdecl Mission_MosEisley_Start(void);
s32 __cdecl Mission_MosEisley_Update(f32 dt);
s32 __cdecl Mission_MosEisley_End(void);
void __cdecl Mission_MosEisley_Say26e_Say148_Say270(void);
void __cdecl Mission_MosEisley_SetCount73(void);

// 0x004DEC60: mission table slot Init.
s32 __cdecl Mission_MosEisley_Init(void)
{
  g_MosEisley_Var58 = 0;
  g_MosEisley_Var5C = 0;
  g_MosEisley_Var60 = 0;
  g_MosEisley_Var64 = 0;
  g_MosEisley_Var68 = 0;
  g_MosEisley_Var6C = 0;
  g_MosEisley_Var70 = 0;
  Script_SetFlag(0x61,1);
  Script_SetFlag(0x62,1);
  Script_SetFlag(5,1);
  Script_AddEvent((void *)Mission_MosEisley_SetCount73,0,0,1,0x15);
  Script_AddEvent((void *)Mission_MosEisley_Say26e_Say148_Say270,0,0,20,1);
  Script_SetVar70406c(7.5f);
  Script_SetFlag(0x3c,1);
  Script_SetTimer(2,0.0);
  Script_SetObjectiveBit(1,1);
  Script_SetObjectiveBit(1,2);
  Script_SetObjectiveBit(1,3);
  Script_SetObjectiveBit(1,4);
  return 0;
}
RE_HOOK(0x004DEC60, Mission_MosEisley_Init);

// 0x004DED52: mission table slot Start.
s32 __cdecl Mission_MosEisley_Start(void)
{
  return 0;
}
RE_HOOK(0x004DED52, Mission_MosEisley_Start);

// 0x004DED59: mission table slot Update.
s32 __cdecl Mission_MosEisley_Update(f32 dt)
{
  u8 flag1;
  s32 count2;
  f32 value3;

  count2 = Script_GetCounter(2);
  if (count2 < 3) {
    count2 = Script_GetCounter(3);
    if (count2 < 9) {
      count2 = Script_GetCounter(10);
      if (count2 < 6) {
        value3 = Script_GetTimer(2);
        if (((29.0f <= value3) &&
            (value3 = Script_DistanceToActor("ROGUE_10"), 32.0f <= value3)) &&
           (count2 = Script_GetActorHealth("ROGUE_10"), 0 < count2)) {
          Script_DamageActor("ROGUE_10",0x1e);
        }
        value3 = Script_GetTimer(6);
        if (((6.0f <= value3) &&
            (flag1 = Script_GetFlag(0x3c), flag1 == 1)) &&
           (g_MosEisley_Var6C == 1)) {
          Script_SetFlag(0x3c,0);
          Script_SetFlag(0x3d,1);
        }
        flag1 = Script_GetFlag(0x1f);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(0x18), flag1 == 1)) &&
           ((flag1 = Script_GetFlag(0x19), flag1 == 1 &&
            (flag1 = Script_GetFlag(0x33), flag1 == 0)))) {
          Script_SetFlag(0x33,1);
        }
        flag1 = Script_GetFlag(0x26);
        if (((((flag1 == 1) &&
              (flag1 = Script_GetFlag(0x27), flag1 == 1)) &&
             (flag1 = Script_GetFlag(0x1b), flag1 == 1)) &&
            ((flag1 = Script_GetFlag(0x1c), flag1 == 1 &&
             (flag1 = Script_GetFlag(0x1d), flag1 == 1)))) &&
           (flag1 = Script_GetFlag(0x34), flag1 == 0)) {
          Script_SetFlag(0x34,1);
        }
        flag1 = Script_GetFlag(0x20);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(0x21), flag1 == 1)) &&
           (((flag1 = Script_GetFlag(0x28), flag1 == 1 &&
             (((flag1 = Script_GetFlag(0x29), flag1 == 1 &&
               (flag1 = Script_GetFlag(0x2a), flag1 == 1)) &&
              (flag1 = Script_GetFlag(0x2b), flag1 == 1)))) &&
            (flag1 = Script_GetFlag(0x35), flag1 == 0)))) {
          Script_SetFlag(0x35,1);
        }
        flag1 = Script_GetFlag(0x22);
        if ((((flag1 == 1) &&
             (flag1 = Script_GetFlag(0x23), flag1 == 1)) &&
            ((flag1 = Script_GetFlag(0x2d), flag1 == 1 &&
             ((flag1 = Script_GetFlag(0x2e), flag1 == 1 &&
              (flag1 = Script_GetFlag(0x2f), flag1 == 1)))))) &&
           (flag1 = Script_GetFlag(0x36), flag1 == 0)) {
          Script_SetFlag(0x36,1);
        }
        flag1 = Script_GetFlag(0x24);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(0x25), flag1 == 1)) &&
           (flag1 = Script_GetFlag(0x37), flag1 == 0)) {
          Script_SetFlag(0x37,1);
        }
        flag1 = Script_GetFlag(0x18);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(0x19), flag1 == 1)) &&
           (flag1 = Script_GetFlag(0x1a), flag1 == 0)) {
          Script_SetFlag(0x1a,1);
        }
        flag1 = Script_GetFlag(0x1b);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(0x1c), flag1 == 1)) &&
           ((flag1 = Script_GetFlag(0x1d), flag1 == 1 &&
            (flag1 = Script_GetFlag(0x1e), flag1 == 0)))) {
          Script_SetFlag(0x1e,1);
        }
        flag1 = Script_GetFlag(0x28);
        if ((((flag1 == 1) &&
             (flag1 = Script_GetFlag(0x29), flag1 == 1)) &&
            (flag1 = Script_GetFlag(0x2a), flag1 == 1)) &&
           ((flag1 = Script_GetFlag(0x2b), flag1 == 1 &&
            (flag1 = Script_GetFlag(0x2c), flag1 == 0)))) {
          Script_SetFlag(0x2c,1);
        }
        flag1 = Script_GetFlag(0x2d);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(0x2e), flag1 == 1)) &&
           ((flag1 = Script_GetFlag(0x2f), flag1 == 1 &&
            (flag1 = Script_GetFlag(0x30), flag1 == 0)))) {
          Script_SetFlag(0x30,1);
        }
        if ((g_MosEisley_Var70 == 1) && (value3 = Script_GetTimer(7), 6.0f <= value3)) {
          g_MosEisley_Var70 = 0;
        }
        if (g_MosEisley_Var70 == 0) {
          if (g_MosEisley_Var58 == 0) {
            g_MosEisley_Var58 = 1;
            g_MosEisley_Var70 = 1;
            Script_SetTimer(7,5.0);
          }
          else if ((g_MosEisley_Var58 == 1) && (g_MosEisley_Var5C == 0)) {
            g_MosEisley_Var5C = 1;
            g_MosEisley_Var70 = 1;
            Script_SetTimer(7,0.0);
            Script_SayDelayed(0x224,0.3);
          }
          else if ((g_MosEisley_Var5C == 1) && (g_MosEisley_Var60 == 0)) {
            g_MosEisley_Var60 = 1;
            g_MosEisley_Var70 = 1;
            Script_SetTimer(7,5.0);
            Script_SetObjectiveBit(0,1);
            Script_SetObjectiveBit(0,2);
          }
          else {
            flag1 = Script_GetFlag(0x1f);
            if ((((flag1 == 0) &&
                 (flag1 = Script_GetFlag(5), flag1 == 0)) &&
                (flag1 = Script_GetFlag(0x1a), flag1 == 0)) &&
               (g_MosEisley_Var64 == 0)) {
              g_MosEisley_Var64 = 1;
              g_MosEisley_Var70 = 1;
              Script_SetTimer(7,1.0);
              Script_SayDelayed(0x225,0.3);
            }
            else {
              flag1 = Script_GetFlag(0x16);
              if ((flag1 == 1) && (g_MosEisley_Var68 == 0)) {
                g_MosEisley_Var68 = 1;
                g_MosEisley_Var70 = 1;
                Script_SetTimer(7,0.0);
                Script_SayDelayed(0x1f0,0.3);
              }
              else {
                count2 = Script_GetCounter(1);
                if ((0x14 < count2) && (g_MosEisley_Var6C == 0)) {
                  g_MosEisley_Var6C = 1;
                  g_MosEisley_Var70 = 1;
                  Script_SetBonusBit(1);
                  Script_SetBonusBit(2);
                  Script_PlayCutscene("CameraPosition_01");
                  Script_SetTimer(6,0.0);
                  Script_SetTimer(7,0.0);
                  Script_SayDelayed(0x228,2.0);
                  Script_SetObjectiveBit(0,3);
                  Script_SetObjectiveBit(0,4);
                  Script_PlayJingle(4);
                }
              }
            }
          }
        }
      }
      else {
        Script_SetBonusBit(3);
        Script_SetBonusBit(4);
        Script_WinMission();
      }
    }
    else {
      Script_FailMission();
      Script_SayDelayed(0x22a,0.3);
    }
  }
  else {
    Script_FailMission();
    Script_SayDelayed(0x229,0.3);
  }
  return 0;
}
RE_HOOK(0x004DED59, Mission_MosEisley_Update);

// 0x004DF3D7: mission table slot End.
s32 __cdecl Mission_MosEisley_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(2);
  count2 = Script_GetCounter(3);
  Script_SetByte7041de(0x33 - (count1 + count2));
  return 0;
}
RE_HOOK(0x004DF3D7, Mission_MosEisley_End);

// 0x004DF40F: event from 0x004DEC60, fires when flag 0==0 and counter 20 >= 1.
void __cdecl Mission_MosEisley_Say26e_Say148_Say270(void)
{
  Script_SayDelayed(0x26e,0.3);
  Script_SayDelayed(0x148,0.3);
  Script_SayDelayed(0x270,0.3);
  return;
}
RE_HOOK(0x004DF40F, Mission_MosEisley_Say26e_Say148_Say270);

// 0x004DF44A: event from 0x004DEC60, fires when flag 0==0 and counter 1 >= 21.
void __cdecl Mission_MosEisley_SetCount73(void)
{
  Script_SetCounter(0x73,6);
  return;
}
RE_HOOK(0x004DF44A, Mission_MosEisley_SetCount73);

