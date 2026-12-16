// Mission script: level 6 (ConstructionYards). Callbacks of the per-level table at 0x005E8738 (+0x60): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"


s32 __cdecl Mission_ConstructionYards_Init(void);
s32 __cdecl Mission_ConstructionYards_Start(void);
s32 __cdecl Mission_ConstructionYards_End(void);
s32 __cdecl Mission_ConstructionYards_Update(f32 dt);
void __cdecl Mission_ConstructionYards_Say63_Say101(void);
void __cdecl Mission_ConstructionYards_Say150(void);
void __cdecl Mission_ConstructionYards_Say296(void);
void __cdecl Mission_ConstructionYards_Song(void);

// 0x004E1530: mission table slot Init.
s32 __cdecl Mission_ConstructionYards_Init(void)
{
  Script_SetVar70406c(15.0f);
  Script_AddEvent((void *)Mission_ConstructionYards_Say63_Say101,0,0,20,1);
  Script_AddEvent((void *)Mission_ConstructionYards_Say150,0,0,21,1);
  Script_AddEvent((void *)Mission_ConstructionYards_Say296,0,0,13,1);
  Script_AddEvent((void *)Mission_ConstructionYards_Song,127,1,0,0);
  return 0;
}
RE_HOOK(0x004E1530, Mission_ConstructionYards_Init);

// 0x004E1598: mission table slot Start.
s32 __cdecl Mission_ConstructionYards_Start(void)
{
  return 0;
}
RE_HOOK(0x004E1598, Mission_ConstructionYards_Start);

// 0x004E159F: mission table slot End.
s32 __cdecl Mission_ConstructionYards_End(void)
{
  return 0;
}
RE_HOOK(0x004E159F, Mission_ConstructionYards_End);

// 0x004E15A6: mission table slot Update.
s32 __cdecl Mission_ConstructionYards_Update(f32 dt)
{
  u8 flag1;
  s32 count2;

  count2 = Script_GetCounter(0x22);
  if (count2 == 1) {
    Script_FailMission();
    Script_Say(0x65);
  }
  else {
    count2 = Script_GetCounter(0x23);
    if (count2 == 1) {
      Script_FailMission();
      Script_Say(0x65);
    }
    else {
      count2 = Script_GetCounter(0x24);
      if (count2 == 1) {
        Script_FailMission();
        Script_Say(0x65);
      }
      else {
        count2 = Script_GetCounter(0x25);
        if (count2 == 1) {
          Script_FailMission();
          Script_Say(0x65);
        }
        else {
          count2 = Script_GetCounter(0x26);
          if (count2 == 1) {
            Script_FailMission();
            Script_Say(0x65);
          }
          else {
            count2 = Script_GetCounter(0x27);
            if (count2 == 1) {
              Script_FailMission();
              Script_Say(0x65);
            }
            else {
              count2 = Script_GetCounter(0x62);
              if ((count2 == 6) && (flag1 = Script_GetFlag(0x62), flag1 == 0))
              {
                Script_SetFlag(0x62,1);
                Script_AddCounter(99,1);
                Script_SayDelayed(100,0.0);
                Script_SetBonusBit(1);
              }
              count2 = Script_GetCounter(0x32);
              if ((count2 == 4) && (flag1 = Script_GetFlag(99), flag1 == 0)
                 ) {
                Script_SetFlag(99,1);
                Script_AddCounter(99,1);
              }
              flag1 = Script_GetFlag(0x28);
              if (flag1 == 1) {
                Script_SetBonusBit(2);
              }
              flag1 = Script_GetFlag(0x7d);
              if (flag1 == 1) {
                Script_SetBonusBit(3);
              }
              count2 = Script_GetCounter(99);
              if ((count2 == 2) &&
                 (flag1 = Script_GetFlag(0xb), flag1 == 0)) {
                Script_SetFlag(0xb,1);
                Script_WinMission();
              }
            }
          }
        }
      }
    }
  }
  return 0;
}
RE_HOOK(0x004E15A6, Mission_ConstructionYards_Update);

// 0x004E176B: event from 0x004E1530, fires when flag 0==0 and counter 20 >= 1.
void __cdecl Mission_ConstructionYards_Say63_Say101(void)
{
  Script_SayDelayed(99,1.0);
  Script_SayDelayed(0x101,1.6);
  return;
}
RE_HOOK(0x004E176B, Mission_ConstructionYards_Say63_Say101);

// 0x004E1791: event from 0x004E1530, fires when flag 0==0 and counter 21 >= 1.
void __cdecl Mission_ConstructionYards_Say150(void)
{
  Script_Say(0x150);
  return;
}
RE_HOOK(0x004E1791, Mission_ConstructionYards_Say150);

// 0x004E17A3: event from 0x004E1530, fires when flag 0==0 and counter 13 >= 1.
void __cdecl Mission_ConstructionYards_Say296(void)
{
  Script_Say(0x296);
  return;
}
RE_HOOK(0x004E17A3, Mission_ConstructionYards_Say296);

// 0x004E17B5: event from 0x004E1530, fires when flag 127==1 and counter 0 >= 0.
void __cdecl Mission_ConstructionYards_Song(void)
{
  Script_QueueBoxSong("MUSICRNG_LevelSettings",0);
  return;
}
RE_HOOK(0x004E17B5, Mission_ConstructionYards_Song);

