// Mission script: level 13 (Sullust). Callbacks of the per-level table at 0x005E8738 (+0xD0): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Sullust_Var54 RE_GLOBAL(0x00653B54, s32)

s32 __cdecl Mission_Sullust_Init(void);
s32 __cdecl Mission_Sullust_Start(void);
s32 __cdecl Mission_Sullust_End(void);
s32 __cdecl Mission_Sullust_Update(f32 dt);
void __cdecl Mission_Sullust_Say171(void);
void __cdecl Mission_Sullust_Say2f2(void);

// 0x004E3DD0: mission table slot Init.
s32 __cdecl Mission_Sullust_Init(void)
{
  g_Sullust_Var54 = 0;
  Script_SetVar70406c(7.5f);
  Script_AddEvent((void *)Mission_Sullust_Say171,0,0,50,1);
  Script_AddEvent((void *)Mission_Sullust_Say2f2,0,0,100,1);
  return 0;
}
RE_HOOK(0x004E3DD0, Mission_Sullust_Init);

// 0x004E3E18: mission table slot Start.
s32 __cdecl Mission_Sullust_Start(void)
{
  return 0;
}
RE_HOOK(0x004E3E18, Mission_Sullust_Start);

// 0x004E3E1F: mission table slot End.
s32 __cdecl Mission_Sullust_End(void)
{
  return 0;
}
RE_HOOK(0x004E3E1F, Mission_Sullust_End);

// 0x004E3E26: mission table slot Update.
s32 __cdecl Mission_Sullust_Update(f32 dt)
{
  s32 count1;

  count1 = Script_GetCounter(0x3c);
  if (0 < count1) {
    Script_FailMission();
  }
  count1 = Script_GetCounter(0x32);
  if ((count1 == 0xc) && (g_Sullust_Var54 == 0)) {
    g_Sullust_Var54 = 1;
    Script_PlayCutscene("Camera_01");
    Script_SetBonusBit(1);
    Script_SayDelayed(0xf5,0.0);
    Script_SayDelayed(0x172,0.5);
    Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
    Script_PlayJingle(3);
  }
  return 0;
}
RE_HOOK(0x004E3E26, Mission_Sullust_Update);

// 0x004E3EB4: event from 0x004E3DD0, fires when flag 0==0 and counter 50 >= 1.
void __cdecl Mission_Sullust_Say171(void)
{
  Script_Say(0x171);
  return;
}
RE_HOOK(0x004E3EB4, Mission_Sullust_Say171);

// 0x004E3EC6: event from 0x004E3DD0, fires when flag 0==0 and counter 100 >= 1.
void __cdecl Mission_Sullust_Say2f2(void)
{
  Script_Say(0x2f2);
  return;
}
RE_HOOK(0x004E3EC6, Mission_Sullust_Say2f2);

