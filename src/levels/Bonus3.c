// Mission script: level 18 (Bonus3). Callbacks of the per-level table at 0x005E8738 (+0x120): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Bonus3_VarC8 RE_GLOBAL(0x00653BC8, s32)
#define g_Bonus3_VarCC RE_GLOBAL(0x00653BCC, s32)
#define g_Bonus3_VarD0 RE_GLOBAL(0x00653BD0, s32)
#define g_Bonus3_VarD4 RE_GLOBAL(0x00653BD4, s32)
#define g_Bonus3_VarD8 RE_GLOBAL(0x00653BD8, s32)

s32 __cdecl Mission_Bonus3_Init(void);
s32 __cdecl Mission_Bonus3_Start(void);
s32 __cdecl Mission_Bonus3_End(void);
s32 __cdecl Mission_Bonus3_Update(f32 dt);
void __cdecl Mission_Bonus3_Later(void);
void __cdecl Mission_Bonus3_CutsceneCameraonATAT_Say126_Say127_Etc(void);
void __cdecl Mission_Bonus3_Later_Song_Vard0(void);
void __cdecl Mission_Bonus3_CutsceneCameraonRogue_Say2bd_Say11a_Etc(void);
void __cdecl Mission_Bonus3_Say21c_Say13e(void);
void __cdecl Mission_Bonus3_Say230_Say13a(void);
void __cdecl Mission_Bonus3_Say226_Varcc(void);
void __cdecl Mission_Bonus3_Damagerebgenerator_e5c27(void);
void __cdecl Mission_Bonus3_Damagerebgenerator_e5c3b(void);
s32 __cdecl Mission_Bonus3_Vard8(void);
void __cdecl Mission_Bonus3_Flagff(void);
s32 __cdecl Mission_Bonus3_Handler_e5cb6(void);
s32 __cdecl Mission_Bonus3_Handler_e5cbd(void);
s32 __cdecl Mission_Bonus3_Song_Jingle0_Later_Etc(void);
void __cdecl Mission_Bonus3_Fail(void);
void __cdecl Mission_Bonus3_Win(void);

// 0x004E5870: mission table slot Init.
s32 __cdecl Mission_Bonus3_Init(void)
{
  g_Bonus3_VarC8 = 0;
  g_Bonus3_VarCC = 0;
  g_Bonus3_VarD4 = 0;
  g_Bonus3_VarD0 = 0;
  Script_AddEvent((void *)Mission_Bonus3_Later,0,0,2,3);
  Script_AddEvent((void *)Mission_Bonus3_Say21c_Say13e,0,0,3,4);
  Script_AddEvent((void *)Mission_Bonus3_Later_Song_Vard0,0,0,3,6);
  Script_AddEvent((void *)Mission_Bonus3_Say226_Varcc,6,1,0,0);
  Script_AddEvent((void *)Mission_Bonus3_Say230_Say13a,0,0,4,4);
  Script_SayDelayed(700,0.0);
  return 0;
}
RE_HOOK(0x004E5870, Mission_Bonus3_Init);

// 0x004E5917: mission table slot Start.
s32 __cdecl Mission_Bonus3_Start(void)
{
  return 0;
}
RE_HOOK(0x004E5917, Mission_Bonus3_Start);

// 0x004E591E: mission table slot End.
s32 __cdecl Mission_Bonus3_End(void)
{
  return 0;
}
RE_HOOK(0x004E591E, Mission_Bonus3_End);

// 0x004E5925: mission table slot Update.
s32 __cdecl Mission_Bonus3_Update(f32 dt)
{
  u8 flag1;
  s32 count2;

  count2 = Script_GetActorHealth("reb_generator");
  if ((count2 < 0x41) && (g_Bonus3_VarC8 == 0)) {
    Script_FailMission();
    g_Bonus3_VarC8 = 1;
    Script_PlayCutscene("camera_fail");
    Script_SayDelayed(0x11,0.0);
    Script_SayDelayed(6,0.0);
    Script_AddDeferredCall((void *)Mission_Bonus3_Damagerebgenerator_e5c27, 5.0f);
  }
  flag1 = Script_GetFlag(7);
  if ((flag1 == 1) && (g_Bonus3_VarC8 == 0)) {
    Script_FailMission();
    g_Bonus3_VarC8 = 1;
    Script_PlayCutscene("camera_fail");
    Script_SayDelayed(0x11,0.0);
    Script_SayDelayed(6,0.0);
    Script_AddDeferredCall((void *)Mission_Bonus3_Damagerebgenerator_e5c3b, 5.0f);
  }
  count2 = Script_GetCounter(4);
  if ((count2 == 8) && (g_Bonus3_VarD4 == 0)) {
    Script_WinMission();
    Script_PlayCutscene("camera_win_cut_1");
    Script_SayDelayed(0x2be,0.0);
    Script_SayDelayed(0x2bf,1.0);
    Script_SetBonusBit(3);
    Script_PlayJingle(7);
    g_Bonus3_VarD4 = 1;
  }
  return 0;
}
RE_HOOK(0x004E5925, Mission_Bonus3_Update);

// 0x004E5A54: event from 0x004E5870, fires when flag 0==0 and counter 2 >= 3.
void __cdecl Mission_Bonus3_Later(void)
{
  Script_AddDeferredCall((void *)Mission_Bonus3_CutsceneCameraonATAT_Say126_Say127_Etc, 3.0f);
  return;
}
RE_HOOK(0x004E5A54, Mission_Bonus3_Later);

// 0x004E5A6B: scheduled by 0x004E5A54 after 3.00 s.
void __cdecl Mission_Bonus3_CutsceneCameraonATAT_Say126_Say127_Etc(void)
{
  Script_PlayCutscene("Camera_on_ATAT");
  Script_SayDelayed(0x126,1.5);
  Script_SayDelayed(0x127,0.0);
  Script_SayDelayed(0x137,2.0);
  Script_SetBonusBit(2);
  Script_ActorFollowPathB("wingman_speeder1","wingman_to_big_battle");
  Script_ActorFollowPathB("wingman_speeder2","wingman_to_big_battle");
  g_Bonus3_VarCC = 1;
  Script_SetFlag(0x78,1);
  g_Bonus3_VarD0 = 2;
  Script_QueueBoxSong("MUSICRNG_LevelSettings",2);
  Script_PlayJingle(4);
  return;
}
RE_HOOK(0x004E5A6B, Mission_Bonus3_CutsceneCameraonATAT_Say126_Say127_Etc);

// 0x004E5B1B: event from 0x004E5870, fires when flag 0==0 and counter 3 >= 6.
void __cdecl Mission_Bonus3_Later_Song_Vard0(void)
{
  Script_AddDeferredCall((void *)Mission_Bonus3_CutsceneCameraonRogue_Say2bd_Say11a_Etc, 5.0f);
  g_Bonus3_VarD0 = 1;
  Script_QueueBoxSong("MUSICRNG_LevelSettings",1);
  return;
}
RE_HOOK(0x004E5B1B, Mission_Bonus3_Later_Song_Vard0);

// 0x004E5B4F: scheduled by 0x004E5B1B after 5.00 s.
void __cdecl Mission_Bonus3_CutsceneCameraonRogue_Say2bd_Say11a_Etc(void)
{
  Script_PlayCutscene("Camera_on_Rogue");
  Script_SayDelayed(0x2bd,1.0);
  Script_SayDelayed(0x11a,0.0);
  Script_SayDelayed(0x11b,0.0);
  Script_SetBonusBit(1);
  Script_PlayJingle(3);
  return;
}
RE_HOOK(0x004E5B4F, Mission_Bonus3_CutsceneCameraonRogue_Say2bd_Say11a_Etc);

// 0x004E5BA5: event from 0x004E5870, fires when flag 0==0 and counter 3 >= 4.
void __cdecl Mission_Bonus3_Say21c_Say13e(void)
{
  Script_SayDelayed(0x21c,0.5);
  Script_SayDelayed(0x13e,0.0);
  return;
}
RE_HOOK(0x004E5BA5, Mission_Bonus3_Say21c_Say13e);

// 0x004E5BCB: event from 0x004E5870, fires when flag 0==0 and counter 4 >= 4.
void __cdecl Mission_Bonus3_Say230_Say13a(void)
{
  Script_SayDelayed(0x230,0.5);
  Script_SayDelayed(0x13a,0.0);
  return;
}
RE_HOOK(0x004E5BCB, Mission_Bonus3_Say230_Say13a);

// 0x004E5BF1: event from 0x004E5870, fires when flag 6==1 and counter 0 >= 0.
void __cdecl Mission_Bonus3_Say226_Varcc(void)
{
  s32 count1;

  if (g_Bonus3_VarCC == 0) {
    count1 = Script_GetCounter(3);
    if (count1 == 6) {
      g_Bonus3_VarCC = 1;
      Script_SayDelayed(0x226,0.0);
    }
  }
  return;
}
RE_HOOK(0x004E5BF1, Mission_Bonus3_Say226_Varcc);

// 0x004E5C27: scheduled by 0x004E5925 after 5.00 s.
void __cdecl Mission_Bonus3_Damagerebgenerator_e5c27(void)
{
  Script_DamageActor("reb_generator",0x42);
  return;
}
RE_HOOK(0x004E5C27, Mission_Bonus3_Damagerebgenerator_e5c27);

// 0x004E5C3B: scheduled by 0x004E5925 after 5.00 s.
void __cdecl Mission_Bonus3_Damagerebgenerator_e5c3b(void)
{
  Script_DamageActor("reb_generator",0x321);
  return;
}
RE_HOOK(0x004E5C3B, Mission_Bonus3_Damagerebgenerator_e5c3b);

// 0x004E5C60
s32 __cdecl Mission_Bonus3_Vard8(void)
{
  Script_AddEvent((void *)Mission_Bonus3_Flagff,1,1,0,0);
  g_Bonus3_VarD8 = 0;
  return 0;
}
RE_HOOK(0x004E5C60, Mission_Bonus3_Vard8);

// 0x004E5C86: event from 0x004E5C60, fires when flag 1==1 and counter 0 >= 0.
void __cdecl Mission_Bonus3_Flagff(void)
{
  s32 count8;

  for (count8 = 10; count8 < 0x19; count8 = count8 + 1) {
    Script_SetFlag(count8,1);
  }
  return;
}
RE_HOOK(0x004E5C86, Mission_Bonus3_Flagff);

// 0x004E5CB6
s32 __cdecl Mission_Bonus3_Handler_e5cb6(void)
{
  return 0;
}
RE_HOOK(0x004E5CB6, Mission_Bonus3_Handler_e5cb6);

// 0x004E5CBD
s32 __cdecl Mission_Bonus3_Handler_e5cbd(void)
{
  return 0;
}
RE_HOOK(0x004E5CBD, Mission_Bonus3_Handler_e5cbd);

// 0x004E5CC4
s32 __cdecl Mission_Bonus3_Song_Jingle0_Later_Etc(void)
{
  u8 flag1;
  s32 count2;
  s32 count3;

  if (g_Bonus3_VarD8 != 0) {
    return 0;
  }
  count2 = Script_GetCounter(1);
  if ((count2 == 0x25) && (count2 = Script_GetCounter(2), count2 == 0xf)) {
    g_Bonus3_VarD8 = 1;
    Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
    Script_PlayJingle(0);
    Script_AddDeferredCall((void *)Mission_Bonus3_Fail, 5.5f);
  }
  else {
    count2 = Script_GetCounter(1);
    if ((count2 == 0x25) && (flag1 = Script_GetFlag(4), flag1 == 1)) {
      g_Bonus3_VarD8 = 1;
      Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
      Script_PlayJingle(1);
      Script_AddDeferredCall((void *)Mission_Bonus3_Win, 4.5f);
    }
  }
  flag1 = Script_GetFlag(3);
  if ((flag1 == 0) && (count2 = Script_GetCounter(3), 0 < count2)) {
    count2 = Script_GetCounter(3);
    count3 = Script_GetCounter(2);
    if (count2 == 0xf - count3) {
      Script_SetFlag(3,1);
    }
  }
  return 0;
}
RE_HOOK(0x004E5CC4, Mission_Bonus3_Song_Jingle0_Later_Etc);

// 0x004E5DCB: scheduled by 0x004E5CC4 after 5.50 s.
void __cdecl Mission_Bonus3_Fail(void)
{
  Script_WinMission();
  return;
}
RE_HOOK(0x004E5DCB, Mission_Bonus3_Fail);

// 0x004E5DD5: scheduled by 0x004E5CC4 after 4.50 s.
void __cdecl Mission_Bonus3_Win(void)
{
  Script_FailMission();
  return;
}
RE_HOOK(0x004E5DD5, Mission_Bonus3_Win);

