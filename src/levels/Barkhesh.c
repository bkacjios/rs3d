// Mission script: level 1 (Barkhesh). Callbacks of the per-level table at 0x005E8738 (+0x10): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_Barkhesh_Var74 RE_GLOBAL(0x00653A74, s32)
#define g_Barkhesh_Var78 RE_GLOBAL(0x00653A78, s32)
#define g_Barkhesh_Var7C RE_GLOBAL(0x00653A7C, s32)

s32 __cdecl Mission_Barkhesh_Init(void);
s32 __cdecl Mission_Barkhesh_Start(void);
s32 __cdecl Mission_Barkhesh_End(void);
s32 __cdecl Mission_Barkhesh_Update(f32 dt);
void __cdecl Mission_Barkhesh_Sayb(void);
void __cdecl Mission_Barkhesh_Say4c_Say29c_Song(void);
void __cdecl Mission_Barkhesh_Say21c(void);
void __cdecl Mission_Barkhesh_Say4d(void);
void __cdecl Mission_Barkhesh_Say1f8(void);
void __cdecl Mission_Barkhesh_Say22c(void);
void __cdecl Mission_Barkhesh_Say21c_Say4d(void);

// 0x004DF460: mission table slot Init.
s32 __cdecl Mission_Barkhesh_Init(void)
{
  g_Barkhesh_Var74 = 0;
  g_Barkhesh_Var78 = 0;
  g_Barkhesh_Var7C = 1;
  Script_SayDelayed(0x2f,2.0);
  Script_SayDelayed(0x100,0.0);
  Script_AddEvent((void *)Mission_Barkhesh_Sayb,0,0,13,2);
  Script_AddEvent((void *)Mission_Barkhesh_Say22c,0,0,13,3);
  Script_AddEvent((void *)Mission_Barkhesh_Say4c_Say29c_Song,7,1,0,0);
  Script_AddEvent((void *)Mission_Barkhesh_Say21c,0,0,10,1);
  Script_AddEvent((void *)Mission_Barkhesh_Say4d,0,0,50,1);
  Script_AddEvent((void *)Mission_Barkhesh_Say1f8,5,1,0,0);
  Script_AddEvent((void *)Mission_Barkhesh_Say21c_Say4d,14,1,0,0);
  g_Barkhesh_Var74 = 0;
  g_Barkhesh_Var78 = 0;
  return 0;
}
RE_HOOK(0x004DF460, Mission_Barkhesh_Init);

// 0x004DF55D: mission table slot Start.
s32 __cdecl Mission_Barkhesh_Start(void)
{
  return 0;
}
RE_HOOK(0x004DF55D, Mission_Barkhesh_Start);

// 0x004DF564: mission table slot End.
s32 __cdecl Mission_Barkhesh_End(void)
{
  s32 count1;
  s32 count2;
  s32 count3;

  count1 = Script_GetCounter(0x28);
  count2 = Script_GetCounter(0xd);
  count3 = Script_GetCounter(0x29);
  Script_SetByte7041de(0x13 - (count1 + count2 + count3));
  return 0;
}
RE_HOOK(0x004DF564, Mission_Barkhesh_End);

// 0x004DF5A8: mission table slot Update.
s32 __cdecl Mission_Barkhesh_Update(f32 dt)
{
  u8 flag1;
  s32 count2;

  if (g_Barkhesh_Var74 == 0) {
    count2 = Script_GetCounter(0xd);
    if (4 < count2) {
      Script_FailMission();
      Script_SayDelayed(0x50,1.0);
      g_Barkhesh_Var74 = 1;
    }
    flag1 = Script_GetFlag(6);
    if (flag1 == 1) {
      g_Barkhesh_Var74 = 1;
      Script_WinMission();
      Script_SetBonusBit(1);
    }
  }
  return 0;
}
RE_HOOK(0x004DF5A8, Mission_Barkhesh_Update);

// 0x004DF60D: event from 0x004DF460, fires when flag 0==0 and counter 13 >= 2.
void __cdecl Mission_Barkhesh_Sayb(void)
{
  Script_SayDelayed(0xb,0.0);
  return;
}
RE_HOOK(0x004DF60D, Mission_Barkhesh_Sayb);

// 0x004DF61E: event from 0x004DF460, fires when flag 7==1 and counter 0 >= 0.
void __cdecl Mission_Barkhesh_Say4c_Say29c_Song(void)
{
  Script_SayDelayed(0x4c,0.0);
  Script_SayDelayed(0x29c,3.0);
  Script_QueueBoxSong("MUSICRNG_ConvoyStart",0);
  return;
}
RE_HOOK(0x004DF61E, Mission_Barkhesh_Say4c_Say29c_Song);

// 0x004DF650: event from 0x004DF460, fires when flag 0==0 and counter 10 >= 1.
void __cdecl Mission_Barkhesh_Say21c(void)
{
  Script_SayDelayed(0x21c,1.0);
  return;
}
RE_HOOK(0x004DF650, Mission_Barkhesh_Say21c);

// 0x004DF667: event from 0x004DF460, fires when flag 0==0 and counter 50 >= 1.
void __cdecl Mission_Barkhesh_Say4d(void)
{
  Script_SayDelayed(0x4d,0.5);
  return;
}
RE_HOOK(0x004DF667, Mission_Barkhesh_Say4d);

// 0x004DF67B: event from 0x004DF460, fires when flag 5==1 and counter 0 >= 0.
void __cdecl Mission_Barkhesh_Say1f8(void)
{
  Script_SayDelayed(0x1f8,0.3);
  return;
}
RE_HOOK(0x004DF67B, Mission_Barkhesh_Say1f8);

// 0x004DF692: event from 0x004DF460, fires when flag 0==0 and counter 13 >= 3.
void __cdecl Mission_Barkhesh_Say22c(void)
{
  Script_SayDelayed(0x22c,0.5);
  return;
}
RE_HOOK(0x004DF692, Mission_Barkhesh_Say22c);

// 0x004DF6A9: event from 0x004DF460, fires when flag 14==1 and counter 0 >= 0.
void __cdecl Mission_Barkhesh_Say21c_Say4d(void)
{
  Script_SayDelayed(0x21c,0.0);
  Script_SayDelayed(0x4d,2.0);
  return;
}
RE_HOOK(0x004DF6A9, Mission_Barkhesh_Say21c_Say4d);

