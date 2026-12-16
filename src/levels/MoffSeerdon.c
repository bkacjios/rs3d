// Mission script: level 14 (MoffSeerdon). Callbacks of the per-level table at 0x005E8738 (+0xE0): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_MoffSeerdon_Var58 RE_GLOBAL(0x00653B58, s32)
#define g_MoffSeerdon_Var5C RE_GLOBAL(0x00653B5C, s32)
#define g_MoffSeerdon_Var60 RE_GLOBAL(0x00653B60, s32)
#define g_MoffSeerdon_Var64 RE_GLOBAL(0x00653B64, s32)
#define g_MoffSeerdon_Var68 RE_GLOBAL(0x00653B68, s32)
#define g_MoffSeerdon_Var6C RE_GLOBAL(0x00653B6C, s32)
#define g_MoffSeerdon_Var70 RE_GLOBAL(0x00653B70, s32)
#define g_MoffSeerdon_Var74 RE_GLOBAL(0x00653B74, s32)
#define g_MoffSeerdon_Var78 RE_GLOBAL(0x00653B78, s32)
#define g_MoffSeerdon_Var7C RE_GLOBAL(0x00653B7C, s32)
#define g_MoffSeerdon_Var80 RE_GLOBAL(0x00653B80, s32)
#define g_MoffSeerdon_Var84 RE_GLOBAL(0x00653B84, s32)
#define g_MoffSeerdon_Var88 RE_GLOBAL(0x00653B88, s32)
#define g_MoffSeerdon_Var8C RE_GLOBAL(0x00653B8C, s32)
#define g_MoffSeerdon_Var90 RE_GLOBAL(0x00653B90, s32)

s32 __cdecl Mission_MoffSeerdon_Init(void);
s32 __cdecl Mission_MoffSeerdon_Start(void);
s32 __cdecl Mission_MoffSeerdon_Update(f32 dt);
s32 __cdecl Mission_MoffSeerdon_End(void);

// 0x004E3EE0: mission table slot Init.
s32 __cdecl Mission_MoffSeerdon_Init(void)
{
  g_MoffSeerdon_Var6C = 0;
  g_MoffSeerdon_Var78 = 0;
  g_MoffSeerdon_Var70 = 0;
  g_MoffSeerdon_Var74 = 0;
  g_MoffSeerdon_Var88 = 0;
  g_MoffSeerdon_Var8C = 0;
  g_MoffSeerdon_Var80 = 0;
  g_MoffSeerdon_Var84 = 0;
  g_MoffSeerdon_Var7C = 0;
  g_MoffSeerdon_Var68 = 0;
  g_MoffSeerdon_Var64 = 0;
  g_MoffSeerdon_Var60 = 0;
  g_MoffSeerdon_Var5C = 0;
  g_MoffSeerdon_Var58 = 0;
  g_MoffSeerdon_Var90 = 0;
  Script_SetFlag(0x15,1);
  Script_SetFlag(0x16,1);
  Script_SetFlag(0x17,1);
  Script_SetFlag(0x18,1);
  Script_SetFlag(0x1c,1);
  Script_SetFlag(0x1d,1);
  Script_SetFlag(0x20,1);
  Script_SetFlag(0x21,1);
  Script_SetFlag(0x23,1);
  Script_SetFlag(0x24,1);
  Script_SetFlag(0x25,1);
  Script_SetFlag(0x28,1);
  Script_SetFlag(0x29,1);
  Script_SetFlag(0x2a,1);
  Script_SetFlag(0x2c,1);
  Script_SetFlag(0x2d,1);
  Script_SetFlag(0x2e,1);
  Script_SetFlag(0x2f,1);
  Script_SetFlag(0x30,1);
  Script_SetFlag(0x31,1);
  Script_SetFlag(0x32,1);
  Script_SetFlag(0x56,1);
  Script_SetFlag(0x57,1);
  Script_SetFlag(0x58,1);
  Script_SetFlag(0x59,1);
  Script_SetFlag(0x5a,1);
  Script_SetFlag(0x5b,1);
  Script_SetFlag(0x5c,1);
  Script_SetFlag(0x5d,1);
  Script_SetTimer(7,4.0);
  Script_SetVar70406c(7.5f);
  return 0;
}
RE_HOOK(0x004E3EE0, Mission_MoffSeerdon_Init);

// 0x004E40F7: mission table slot Start.
s32 __cdecl Mission_MoffSeerdon_Start(void)
{
  return 0;
}
RE_HOOK(0x004E40F7, Mission_MoffSeerdon_Start);

// 0x004E40FE: mission table slot Update.
s32 __cdecl Mission_MoffSeerdon_Update(f32 dt)
{
  u8 flag1;
  s32 count2;
  f32 value3;

  count2 = Script_GetCounter(0x1f);
  if (count2 < 5) {
    count2 = Script_GetCounter(0x1e);
    if (count2 < 0xd) {
      flag1 = Script_GetFlag(0x66);
      if (flag1 == 1) {
        Script_SetBonusBit(4);
        Script_WinMission();
        Script_SayDelayed(0x1e1,0.3);
      }
      else {
        count2 = Script_GetCounter(10);
        if (((0x19 < count2) && (count2 = Script_GetCounter(0x1d), 0xd < count2)) &&
           (g_MoffSeerdon_Var90 == 0)) {
          g_MoffSeerdon_Var90 = 1;
          Script_SetBonusBit(3);
        }
        count2 = Script_GetCounter(10);
        if ((0x19 < count2) && (flag1 = Script_GetFlag(0x1a), flag1 == 0))
        {
          Script_SetFlag(0x1a,1);
        }
        flag1 = Script_GetFlag(0x1a);
        if (flag1 == 1) {
          flag1 = Script_GetFlag(0x6c);
          if ((flag1 == 1) &&
             (flag1 = Script_GetFlag(0x33), flag1 == 0)) {
            Script_SetFlag(0x33,1);
          }
          flag1 = Script_GetFlag(0xd);
          if ((flag1 == 1) &&
             (flag1 = Script_GetFlag(0x34), flag1 == 0)) {
            Script_SetFlag(0x34,1);
          }
          flag1 = Script_GetFlag(0x10);
          if ((flag1 == 1) &&
             (flag1 = Script_GetFlag(0x35), flag1 == 0)) {
            Script_SetFlag(0x35,1);
          }
          flag1 = Script_GetFlag(0x13);
          if ((flag1 == 1) &&
             (flag1 = Script_GetFlag(0x36), flag1 == 0)) {
            Script_SetFlag(0x36,1);
          }
        }
        flag1 = Script_GetFlag(1);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(2), flag1 == 1)) &&
           (flag1 = Script_GetFlag(0x43), flag1 == 0)) {
          Script_SetFlag(0x43,1);
        }
        flag1 = Script_GetFlag(3);
        if (((flag1 == 1) &&
            (flag1 = Script_GetFlag(0x55), flag1 == 1)) &&
           (flag1 = Script_GetFlag(0x44), flag1 == 0)) {
          Script_SetFlag(0x44,1);
        }
        flag1 = Script_GetFlag(4);
        if ((flag1 == 1) &&
           (flag1 = Script_GetFlag(0x45), flag1 == 0)) {
          Script_SetFlag(0x45,1);
        }
        count2 = Script_GetCounter(4);
        if ((count2 == 2) && (flag1 = Script_GetFlag(0x46), flag1 == 0)) {
          Script_SetFlag(0x46,1);
        }
        count2 = Script_GetCounter(5);
        if ((count2 == 2) && (flag1 = Script_GetFlag(0x47), flag1 == 0)) {
          Script_SetFlag(0x47,1);
        }
        count2 = Script_GetCounter(6);
        if ((count2 == 1) && (flag1 = Script_GetFlag(0x48), flag1 == 0)) {
          Script_SetFlag(0x48,1);
        }
        count2 = Script_GetCounter(7);
        if ((count2 == 5) && (flag1 = Script_GetFlag(0x49), flag1 == 0)) {
          Script_SetFlag(0x49,1);
        }
        count2 = Script_GetCounter(8);
        if ((count2 == 1) && (flag1 = Script_GetFlag(0x4a), flag1 == 0)) {
          Script_SetFlag(0x4a,1);
        }
        count2 = Script_GetCounter(9);
        if ((count2 == 1) && (flag1 = Script_GetFlag(0x4b), flag1 == 0)) {
          Script_SetFlag(0x4b,1);
        }
        count2 = Script_GetCounter(0xb);
        if ((count2 == 6) && (flag1 = Script_GetFlag(0x4c), flag1 == 0)) {
          Script_SetFlag(0x4c,1);
        }
        count2 = Script_GetCounter(0xc);
        if ((count2 == 2) && (flag1 = Script_GetFlag(0x4d), flag1 == 0)) {
          Script_SetFlag(0x4d,1);
        }
        count2 = Script_GetCounter(0xd);
        if ((count2 == 1) && (flag1 = Script_GetFlag(0x4e), flag1 == 0)) {
          Script_SetFlag(0x4e,1);
        }
        count2 = Script_GetCounter(0xe);
        if ((count2 == 3) && (flag1 = Script_GetFlag(0x4f), flag1 == 0)) {
          Script_SetFlag(0x4f,1);
        }
        if ((g_MoffSeerdon_Var6C == 1) && (value3 = Script_GetTimer(7), 6.0f <= value3)) {
          g_MoffSeerdon_Var6C = 0;
        }
        if (g_MoffSeerdon_Var6C == 0) {
          if (g_MoffSeerdon_Var78 == 0) {
            g_MoffSeerdon_Var78 = 1;
            g_MoffSeerdon_Var6C = 1;
            Script_SetTimer(7,4.0);
            Script_SayDelayed(0x100,0.3);
          }
          else {
            flag1 = Script_GetFlag(0xf);
            if ((flag1 == 1) && (g_MoffSeerdon_Var70 == 0)) {
              g_MoffSeerdon_Var70 = 1;
              g_MoffSeerdon_Var6C = 1;
              Script_SetTimer(7,3.0);
              Script_SayDelayed(0x29b,0.3);
            }
            else {
              count2 = Script_GetCounter(0x1e);
              if ((count2 == 2) && (g_MoffSeerdon_Var74 == 0)) {
                g_MoffSeerdon_Var74 = 1;
                g_MoffSeerdon_Var6C = 1;
                Script_SetTimer(7,0.0);
                Script_SayDelayed(0x2aa,0.3);
              }
              else {
                count2 = Script_GetCounter(0x1e);
                if ((count2 == 7) && (g_MoffSeerdon_Var88 == 0)) {
                  g_MoffSeerdon_Var88 = 1;
                  g_MoffSeerdon_Var6C = 1;
                  Script_SetTimer(7,0.0);
                  Script_SayDelayed(0x2a9,0.3);
                }
                else {
                  count2 = Script_GetCounter(0x1e);
                  if ((count2 == 10) && (g_MoffSeerdon_Var8C == 0)) {
                    g_MoffSeerdon_Var8C = 1;
                    g_MoffSeerdon_Var6C = 1;
                    Script_SetTimer(7,0.0);
                    Script_SayDelayed(0x2a8,0.3);
                  }
                  else {
                    count2 = Script_GetCounter(0x1f);
                    if ((count2 < 2) || (g_MoffSeerdon_Var80 != 0)) {
                      count2 = Script_GetCounter(10);
                      if ((((count2 < 0x1a) || (count2 = Script_GetCounter(0x1d), count2 < 0xe)) ||
                          (count2 = Script_GetCounter(0x14), count2 < 4)) ||
                         ((flag1 = Script_GetFlag(0x65), flag1 != 0 ||
                          (g_MoffSeerdon_Var84 != 0)))) {
                        flag1 = Script_GetFlag(0x65);
                        if ((flag1 == 1) && (g_MoffSeerdon_Var7C == 0)) {
                          g_MoffSeerdon_Var7C = 1;
                          g_MoffSeerdon_Var6C = 1;
                          Script_SetTimer(7,0.0);
                          Script_SayDelayed(0x17a,0.3);
                          Script_SayDelayed(0x1d8,0.3);
                        }
                        else {
                          count2 = Script_GetActorHealth("MOFF_SEERDON");
                          if ((count2 < 0x3ea) && (g_MoffSeerdon_Var68 == 0)) {
                            g_MoffSeerdon_Var68 = 1;
                            g_MoffSeerdon_Var6C = 1;
                            Script_SetTimer(7,0.0);
                            Script_SayDelayed(0x1d9,0.3);
                          }
                          else {
                            count2 = Script_GetActorHealth("MOFF_SEERDON");
                            if ((count2 < 0x322) && (g_MoffSeerdon_Var64 == 0)) {
                              g_MoffSeerdon_Var64 = 1;
                              g_MoffSeerdon_Var6C = 1;
                              Script_SetTimer(7,0.0);
                              Script_SayDelayed(0x1da,0.3);
                            }
                            else {
                              count2 = Script_GetActorHealth("MOFF_SEERDON");
                              if ((count2 < 0x25a) && (g_MoffSeerdon_Var60 == 0)) {
                                g_MoffSeerdon_Var60 = 1;
                                g_MoffSeerdon_Var6C = 1;
                                Script_SetTimer(7,0.0);
                                Script_SayDelayed(0x1dc,0.3);
                              }
                              else {
                                count2 = Script_GetActorHealth("MOFF_SEERDON");
                                if ((count2 < 0x192) && (g_MoffSeerdon_Var5C == 0)) {
                                  g_MoffSeerdon_Var5C = 1;
                                  g_MoffSeerdon_Var6C = 1;
                                  Script_SetTimer(7,0.0);
                                  Script_SayDelayed(0x1de,0.3);
                                }
                                else {
                                  count2 = Script_GetActorHealth("MOFF_SEERDON");
                                  if ((count2 < 0xca) && (g_MoffSeerdon_Var58 == 0)) {
                                    g_MoffSeerdon_Var58 = 1;
                                    g_MoffSeerdon_Var6C = 1;
                                    Script_SetTimer(7,0.0);
                                    Script_SayDelayed(0x1dd,0.3);
                                  }
                                }
                              }
                            }
                          }
                        }
                      }
                      else {
                        g_MoffSeerdon_Var84 = 1;
                        g_MoffSeerdon_Var6C = 1;
                        Script_SetBonusBit(1);
                        Script_SetBonusBit(2);
                        Script_SetFlag(0x65,1);
                        Script_PlayCutscene("MOFF_SEERDON_CAMERA");
                        Script_SetTimer(7,0.0);
                        Script_SayDelayed(0x1d7,0.3);
                        Script_PlayJingle(4);
                        Script_QueueBoxSong("MUSICRNG_LevelSettings",1);
                      }
                    }
                    else {
                      g_MoffSeerdon_Var80 = 1;
                      g_MoffSeerdon_Var6C = 1;
                      Script_SetTimer(7,0.0);
                      Script_SayDelayed(0x179,0.3);
                    }
                  }
                }
              }
            }
          }
        }
      }
    }
    else {
      Script_FailMission();
      Script_SayDelayed(0x17d,0.3);
    }
  }
  else {
    Script_FailMission();
    Script_SayDelayed(0x17c,0.3);
  }
  return 0;
}
RE_HOOK(0x004E40FE, Mission_MoffSeerdon_Update);

// 0x004E49F4: mission table slot End.
s32 __cdecl Mission_MoffSeerdon_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x1e);
  count2 = Script_GetCounter(0x1f);
  Script_SetByte7041de(0x3b - (count1 + count2));
  return 0;
}
RE_HOOK(0x004E49F4, Mission_MoffSeerdon_End);

