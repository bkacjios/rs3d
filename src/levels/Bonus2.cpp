// Mission script: level 17 (Bonus2). Callbacks of the per-level table at 0x005E8738 (+0x110): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"


s32 __cdecl Mission_Bonus2_Init(void);
s32 __cdecl Mission_Bonus2_Start(void);
s32 __cdecl Mission_Bonus2_End(void);
s32 __cdecl Mission_Bonus2_Update(f32 dt);
void __cdecl Mission_Bonus2_CutsceneCam01_Say8d_Say13d_Etc(void);
void __cdecl Mission_Bonus2_Say2b4_Say142_Say1e6_Etc(void);
void __cdecl Mission_Bonus2_Say93_Say96(void);
void __cdecl Mission_Bonus2_Say1eb_Say1ac(void);
void __cdecl Mission_Bonus2_Say246_Say11a(void);
void __cdecl Mission_Bonus2_Say22e(void);
void __cdecl Mission_Bonus2_Say1f7_Say1f3(void);
void __cdecl Mission_Bonus2_Say219(void);

// 0x004E5570: mission table slot Init.
s32 __cdecl Mission_Bonus2_Init(void)
{
  Script_SetVar70406c(7.5f);
  Script_AddEvent((void *)Mission_Bonus2_CutsceneCam01_Say8d_Say13d_Etc,7,1,0,0);
  Script_AddEvent((void *)Mission_Bonus2_Say2b4_Say142_Say1e6_Etc,15,1,0,0);
  Script_AddEvent((void *)Mission_Bonus2_Say93_Say96,16,1,0,0);
  Script_AddEvent((void *)Mission_Bonus2_Say1eb_Say1ac,17,1,0,0);
  Script_AddEvent((void *)Mission_Bonus2_Say22e,21,1,0,0);
  Script_AddEvent((void *)Mission_Bonus2_Say1f7_Say1f3,22,1,0,0);
  Script_AddEvent((void *)Mission_Bonus2_Say246_Say11a,23,1,0,0);
  Script_AddEvent((void *)Mission_Bonus2_Say219,24,1,0,0);
  return 0;
}
RE_HOOK(0x004E5570, Mission_Bonus2_Init);

// 0x004E562C: mission table slot Start.
s32 __cdecl Mission_Bonus2_Start(void)
{
  return 0;
}
RE_HOOK(0x004E562C, Mission_Bonus2_Start);

// 0x004E5633: mission table slot End.
s32 __cdecl Mission_Bonus2_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x80);
  count2 = Script_GetCounter(0x80);
  Script_SetByte7041de(-(count1 + count2));
  return 0;
}
RE_HOOK(0x004E5633, Mission_Bonus2_End);

// 0x004E566E: mission table slot Update.
s32 __cdecl Mission_Bonus2_Update(f32 dt)
{
  u8 flag1;
  f32 value2;

  value2 = Script_GetPlayerHeight();
  if (((float)4.17232506e-08f <= value2) ||
     (flag1 = Script_GetFlag(100), flag1 != 0)) {
    flag1 = Script_GetFlag(10);
    if (flag1 == 1) {
      Script_FailMission();
    }
  }
  else {
    Script_SetFlag(100,1);
    Script_AddCounter(0x65,1);
    Script_WinMission();
    Script_SayDelayed(0x2b8,0.0);
    Script_SayDelayed(0x1f0,0.0);
  }
  return 0;
}
RE_HOOK(0x004E566E, Mission_Bonus2_Update);

// 0x004E56E8: event from 0x004E5570, fires when flag 7==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_CutsceneCam01_Say8d_Say13d_Etc(void)
{
  Script_PlayCutscene("Cam_01");
  Script_SayDelayed(0x8d,0.0);
  Script_SayDelayed(0x13d,0.5);
  Script_SayDelayed(1,0.0);
  Script_SayDelayed(2,0.0);
  Script_SayDelayed(3,0.0);
  Script_SayDelayed(0x13f,0.0);
  Script_QueueBoxSong("MUSICRNG_LevelSettings",1);
  return;
}
RE_HOOK(0x004E56E8, Mission_Bonus2_CutsceneCam01_Say8d_Say13d_Etc);

// 0x004E575D: event from 0x004E5570, fires when flag 15==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_Say2b4_Say142_Say1e6_Etc(void)
{
  Script_SayDelayed(0x2b4,0.0);
  Script_SayDelayed(0x142,0.0);
  Script_SayDelayed(0x1e6,0.0);
  Script_SayDelayed(0x11a,0.5);
  return;
}
RE_HOOK(0x004E575D, Mission_Bonus2_Say2b4_Say142_Say1e6_Etc);

// 0x004E57A1: event from 0x004E5570, fires when flag 16==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_Say93_Say96(void)
{
  Script_SayDelayed(0x93,0.0);
  Script_SayDelayed(0x96,3.5);
  return;
}
RE_HOOK(0x004E57A1, Mission_Bonus2_Say93_Say96);

// 0x004E57C7: event from 0x004E5570, fires when flag 17==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_Say1eb_Say1ac(void)
{
  Script_SayDelayed(0x1eb,0.0);
  Script_SayDelayed(0x1ac,2.5);
  return;
}
RE_HOOK(0x004E57C7, Mission_Bonus2_Say1eb_Say1ac);

// 0x004E57ED: event from 0x004E5570, fires when flag 23==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_Say246_Say11a(void)
{
  Script_SayDelayed(0x246,0.0);
  Script_SayDelayed(0x11a,0.5);
  return;
}
RE_HOOK(0x004E57ED, Mission_Bonus2_Say246_Say11a);

// 0x004E5813: event from 0x004E5570, fires when flag 21==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_Say22e(void)
{
  Script_SayDelayed(0x22e,8.0);
  return;
}
RE_HOOK(0x004E5813, Mission_Bonus2_Say22e);

// 0x004E582A: event from 0x004E5570, fires when flag 22==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_Say1f7_Say1f3(void)
{
  Script_SayDelayed(0x1f7,0.0);
  Script_SayDelayed(499,0.0);
  return;
}
RE_HOOK(0x004E582A, Mission_Bonus2_Say1f7_Say1f3);

// 0x004E584D: event from 0x004E5570, fires when flag 24==1 and counter 0 >= 0.
void __cdecl Mission_Bonus2_Say219(void)
{
  Script_SayDelayed(0x219,8.0);
  return;
}
RE_HOOK(0x004E584D, Mission_Bonus2_Say219);

