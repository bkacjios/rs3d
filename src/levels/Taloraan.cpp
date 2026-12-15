// Mission script: level 10 (Taloraan). Callbacks of the per-level table at 0x005E8738 (+0xA0): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"


s32 __cdecl Mission_Taloraan_Init(void);
s32 __cdecl Mission_Taloraan_Start(void);
s32 __cdecl Mission_Taloraan_End(void);
s32 __cdecl Mission_Taloraan_Update(f32 dt);
void __cdecl Mission_Taloraan_Say11f(void);
void __cdecl Mission_Taloraan_Say217(void);
void __cdecl Mission_Taloraan_Sayaa_e2d4f(void);
void __cdecl Mission_Taloraan_Sayb6(void);
void __cdecl Mission_Taloraan_Sayc4_e2d73(void);
void __cdecl Mission_Taloraan_Sayaa_e2d85(void);
void __cdecl Mission_Taloraan_Say21e_Count63_e2d97(void);
void __cdecl Mission_Taloraan_Say21d_Count63_e2db5(void);
void __cdecl Mission_Taloraan_Saye5_Count63(void);
void __cdecl Mission_Taloraan_Say21e_Count63_e2df1(void);
void __cdecl Mission_Taloraan_Sayb1_Count63(void);
void __cdecl Mission_Taloraan_Say21d_Count63_e2e2d(void);
void __cdecl Mission_Taloraan_Say21c(void);
void __cdecl Mission_Taloraan_Say259(void);
void __cdecl Mission_Taloraan_Sayec(void);
void __cdecl Mission_Taloraan_Sayee(void);
void __cdecl Mission_Taloraan_Say167(void);
void __cdecl Mission_Taloraan_Sayc4_e2eaa(void);
void __cdecl Mission_Taloraan_Sayea(void);
void __cdecl Mission_Taloraan_Say244_Sayeb(void);
void __cdecl Mission_Taloraan_Say246_Sayed(void);
void __cdecl Mission_Taloraan_Say159(void);

// 0x004E2AD0: mission table slot Init.
s32 __cdecl Mission_Taloraan_Init(void)
{
  Script_SetVar70406c(7.5f);
  Script_AddEvent((void *)Mission_Taloraan_Say21e_Count63_e2d97,0,0,50,9);
  Script_AddEvent((void *)Mission_Taloraan_Say21d_Count63_e2db5,0,0,49,7);
  Script_AddEvent((void *)Mission_Taloraan_Saye5_Count63,0,0,53,10);
  Script_AddEvent((void *)Mission_Taloraan_Say21e_Count63_e2df1,0,0,54,0xc);
  Script_AddEvent((void *)Mission_Taloraan_Sayb1_Count63,0,0,55,9);
  Script_AddEvent((void *)Mission_Taloraan_Say21d_Count63_e2e2d,0,0,56,6);
  Script_AddEvent((void *)Mission_Taloraan_Say21c,0,0,50,3);
  Script_AddEvent((void *)Mission_Taloraan_Say259,0,0,55,0x18);
  Script_AddEvent((void *)Mission_Taloraan_Sayec,0,0,51,4);
  Script_AddEvent((void *)Mission_Taloraan_Sayc4_e2eaa,0,0,51,7);
  Script_AddEvent((void *)Mission_Taloraan_Say167,0,0,51,1);
  Script_AddEvent((void *)Mission_Taloraan_Say244_Sayeb,0,0,40,1);
  Script_AddEvent((void *)Mission_Taloraan_Sayea,0,0,41,1);
  Script_AddEvent((void *)Mission_Taloraan_Say246_Sayed,0,0,45,1);
  Script_AddEvent((void *)Mission_Taloraan_Sayee,0,0,54,0xc);
  Script_AddEvent((void *)Mission_Taloraan_Say11f,0,0,100,1);
  Script_AddEvent((void *)Mission_Taloraan_Say217,0,0,101,1);
  Script_AddEvent((void *)Mission_Taloraan_Sayaa_e2d4f,0,0,102,1);
  Script_AddEvent((void *)Mission_Taloraan_Sayb6,0,0,103,1);
  Script_AddEvent((void *)Mission_Taloraan_Sayc4_e2d73,0,0,104,1);
  Script_AddEvent((void *)Mission_Taloraan_Sayaa_e2d85,0,0,105,1);
  Script_AddEvent((void *)Mission_Taloraan_Say159,0,0,116,1);
  return 0;
}
RE_HOOK(0x004E2AD0, Mission_Taloraan_Init);

// 0x004E2CB2: mission table slot Start.
s32 __cdecl Mission_Taloraan_Start(void)
{
  return 0;
}
RE_HOOK(0x004E2CB2, Mission_Taloraan_Start);

// 0x004E2CB9: mission table slot End.
s32 __cdecl Mission_Taloraan_End(void)
{
  s32 count1;

  count1 = Script_GetCounter(0x73);
  Script_SetByte7041de(1 - count1);
  return 0;
}
RE_HOOK(0x004E2CB9, Mission_Taloraan_End);

// 0x004E2CE1: mission table slot Update.
s32 __cdecl Mission_Taloraan_Update(f32 dt)
{
  s32 count1;

  count1 = Script_GetCounter(99);
  if (5 < count1) {
    Script_FailMission();
    Script_SayDelayed(0x21d,0.0);
  }
  count1 = Script_GetCounter(0x33);
  if (9 < count1) {
    Script_WinMission();
    Script_SayDelayed(0x55,0.0);
  }
  return 0;
}
RE_HOOK(0x004E2CE1, Mission_Taloraan_Update);

// 0x004E2D2B: event from 0x004E2AD0, fires when flag 0==0 and counter 100 >= 1.
void __cdecl Mission_Taloraan_Say11f(void)
{
  Script_Say(0x11f);
  return;
}
RE_HOOK(0x004E2D2B, Mission_Taloraan_Say11f);

// 0x004E2D3D: event from 0x004E2AD0, fires when flag 0==0 and counter 101 >= 1.
void __cdecl Mission_Taloraan_Say217(void)
{
  Script_Say(0x217);
  return;
}
RE_HOOK(0x004E2D3D, Mission_Taloraan_Say217);

// 0x004E2D4F: event from 0x004E2AD0, fires when flag 0==0 and counter 102 >= 1.
void __cdecl Mission_Taloraan_Sayaa_e2d4f(void)
{
  Script_Say(0xaa);
  return;
}
RE_HOOK(0x004E2D4F, Mission_Taloraan_Sayaa_e2d4f);

// 0x004E2D61: event from 0x004E2AD0, fires when flag 0==0 and counter 103 >= 1.
void __cdecl Mission_Taloraan_Sayb6(void)
{
  Script_Say(0xb6);
  return;
}
RE_HOOK(0x004E2D61, Mission_Taloraan_Sayb6);

// 0x004E2D73: event from 0x004E2AD0, fires when flag 0==0 and counter 104 >= 1.
void __cdecl Mission_Taloraan_Sayc4_e2d73(void)
{
  Script_Say(0xc4);
  return;
}
RE_HOOK(0x004E2D73, Mission_Taloraan_Sayc4_e2d73);

// 0x004E2D85: event from 0x004E2AD0, fires when flag 0==0 and counter 105 >= 1.
void __cdecl Mission_Taloraan_Sayaa_e2d85(void)
{
  Script_Say(0xaa);
  return;
}
RE_HOOK(0x004E2D85, Mission_Taloraan_Sayaa_e2d85);

// 0x004E2D97: event from 0x004E2AD0, fires when flag 0==0 and counter 50 >= 9.
void __cdecl Mission_Taloraan_Say21e_Count63_e2d97(void)
{
  Script_Say(0x21e);
  Script_AddCounter(99,1);
  return;
}
RE_HOOK(0x004E2D97, Mission_Taloraan_Say21e_Count63_e2d97);

// 0x004E2DB5: event from 0x004E2AD0, fires when flag 0==0 and counter 49 >= 7.
void __cdecl Mission_Taloraan_Say21d_Count63_e2db5(void)
{
  Script_Say(0x21d);
  Script_AddCounter(99,1);
  return;
}
RE_HOOK(0x004E2DB5, Mission_Taloraan_Say21d_Count63_e2db5);

// 0x004E2DD3: event from 0x004E2AD0, fires when flag 0==0 and counter 53 >= 10.
void __cdecl Mission_Taloraan_Saye5_Count63(void)
{
  Script_Say(0xe5);
  Script_AddCounter(99,1);
  return;
}
RE_HOOK(0x004E2DD3, Mission_Taloraan_Saye5_Count63);

// 0x004E2DF1: event from 0x004E2AD0, fires when flag 0==0 and counter 54 >= 12.
void __cdecl Mission_Taloraan_Say21e_Count63_e2df1(void)
{
  Script_Say(0x21e);
  Script_AddCounter(99,1);
  return;
}
RE_HOOK(0x004E2DF1, Mission_Taloraan_Say21e_Count63_e2df1);

// 0x004E2E0F: event from 0x004E2AD0, fires when flag 0==0 and counter 55 >= 9.
void __cdecl Mission_Taloraan_Sayb1_Count63(void)
{
  Script_Say(0xb1);
  Script_AddCounter(99,1);
  return;
}
RE_HOOK(0x004E2E0F, Mission_Taloraan_Sayb1_Count63);

// 0x004E2E2D: event from 0x004E2AD0, fires when flag 0==0 and counter 56 >= 6.
void __cdecl Mission_Taloraan_Say21d_Count63_e2e2d(void)
{
  Script_Say(0x21d);
  Script_AddCounter(99,1);
  return;
}
RE_HOOK(0x004E2E2D, Mission_Taloraan_Say21d_Count63_e2e2d);

// 0x004E2E4B: event from 0x004E2AD0, fires when flag 0==0 and counter 50 >= 3.
void __cdecl Mission_Taloraan_Say21c(void)
{
  Script_Say(0x21c);
  return;
}
RE_HOOK(0x004E2E4B, Mission_Taloraan_Say21c);

// 0x004E2E5D: event from 0x004E2AD0, fires when flag 0==0 and counter 55 >= 24.
void __cdecl Mission_Taloraan_Say259(void)
{
  Script_Say(0x259);
  return;
}
RE_HOOK(0x004E2E5D, Mission_Taloraan_Say259);

// 0x004E2E6F: event from 0x004E2AD0, fires when flag 0==0 and counter 51 >= 4.
void __cdecl Mission_Taloraan_Sayec(void)
{
  Script_Say(0xec);
  return;
}
RE_HOOK(0x004E2E6F, Mission_Taloraan_Sayec);

// 0x004E2E81: event from 0x004E2AD0, fires when flag 0==0 and counter 54 >= 12.
void __cdecl Mission_Taloraan_Sayee(void)
{
  Script_SayDelayed(0xee,1.5);
  return;
}
RE_HOOK(0x004E2E81, Mission_Taloraan_Sayee);

// 0x004E2E98: event from 0x004E2AD0, fires when flag 0==0 and counter 51 >= 1.
void __cdecl Mission_Taloraan_Say167(void)
{
  Script_Say(0x167);
  return;
}
RE_HOOK(0x004E2E98, Mission_Taloraan_Say167);

// 0x004E2EAA: event from 0x004E2AD0, fires when flag 0==0 and counter 51 >= 7.
void __cdecl Mission_Taloraan_Sayc4_e2eaa(void)
{
  Script_Say(0xc4);
  return;
}
RE_HOOK(0x004E2EAA, Mission_Taloraan_Sayc4_e2eaa);

// 0x004E2EBC: event from 0x004E2AD0, fires when flag 0==0 and counter 41 >= 1.
void __cdecl Mission_Taloraan_Sayea(void)
{
  Script_Say(0xea);
  return;
}
RE_HOOK(0x004E2EBC, Mission_Taloraan_Sayea);

// 0x004E2ECE: event from 0x004E2AD0, fires when flag 0==0 and counter 40 >= 1.
void __cdecl Mission_Taloraan_Say244_Sayeb(void)
{
  Script_SayDelayed(0x244,0.0);
  Script_SayDelayed(0xeb,0.5);
  return;
}
RE_HOOK(0x004E2ECE, Mission_Taloraan_Say244_Sayeb);

// 0x004E2EF4: event from 0x004E2AD0, fires when flag 0==0 and counter 45 >= 1.
void __cdecl Mission_Taloraan_Say246_Sayed(void)
{
  Script_SayDelayed(0x246,0.0);
  Script_SayDelayed(0xed,0.5);
  return;
}
RE_HOOK(0x004E2EF4, Mission_Taloraan_Say246_Sayed);

// 0x004E2F1A: event from 0x004E2AD0, fires when flag 0==0 and counter 116 >= 1.
void __cdecl Mission_Taloraan_Say159(void)
{
  Script_SayDelayed(0x159,0.0);
  return;
}
RE_HOOK(0x004E2F1A, Mission_Taloraan_Say159);

