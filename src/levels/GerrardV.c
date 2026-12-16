// Mission script: level 4 (GerrardV). Callbacks of the per-level table at 0x005E8738 (+0x40): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"

#define g_GerrardV_Var94 RE_GLOBAL(0x00653A94, s32)
#define g_GerrardV_Var98 RE_GLOBAL(0x00653A98, s32)
#define g_GerrardV_Var9C RE_GLOBAL(0x00653A9C, s32)
#define g_GerrardV_VarA0 RE_GLOBAL(0x00653AA0, s32)
#define g_GerrardV_VarA4 RE_GLOBAL(0x00653AA4, s32)
#define g_GerrardV_VarA8 RE_GLOBAL(0x00653AA8, s32)
#define g_GerrardV_VarAC RE_GLOBAL(0x00653AAC, s32)
#define g_GerrardV_VarB0 RE_GLOBAL(0x00653AB0, s32)

s32 __cdecl Mission_GerrardV_Init(void);
s32 __cdecl Mission_GerrardV_Start(void);
s32 __cdecl Mission_GerrardV_End(void);
s32 __cdecl Mission_GerrardV_Update(f32 dt);
void __cdecl Mission_GerrardV_Saya(void);
void __cdecl Mission_GerrardV_Sayb_Say2a1(void);
void __cdecl Mission_GerrardV_Say33_Say2a1(void);
void __cdecl Mission_GerrardV_Say34(void);
void __cdecl Mission_GerrardV_Say28(void);
void __cdecl Mission_GerrardV_Say27(void);
void __cdecl Mission_GerrardV_CutsceneCutCamera_Say238_Say30_Etc(void);
void __cdecl Mission_GerrardV_PathYWinguno_PathYWingdos_PathYWingtres(void);
void __cdecl Mission_GerrardV_Damagecuttieint1_Damagecuttieint2(void);
void __cdecl Mission_GerrardV_Say27_Bonus3_Vara8(void);
void __cdecl Mission_GerrardV_Say32(void);
void __cdecl Mission_GerrardV_Sayfe(void);
void __cdecl Mission_GerrardV_Vara4(void);
void __cdecl Mission_GerrardV_Var98(void);
void __cdecl Mission_GerrardV_DamageYWinguno(void);
void __cdecl Mission_GerrardV_DamageYWingdos(void);
void __cdecl Mission_GerrardV_DamageYWingtres(void);

// 0x004E0B10: mission table slot Init.
s32 __cdecl Mission_GerrardV_Init(void)
{
  g_GerrardV_VarA8 = 0;
  g_GerrardV_VarA0 = 0;
  g_GerrardV_Var94 = 0;
  g_GerrardV_Var98 = 0;
  g_GerrardV_VarA4 = 0;
  g_GerrardV_VarAC = 0;
  g_GerrardV_VarB0 = 0;
  g_GerrardV_Var9C = 0;
  Script_AddEvent((void *)Mission_GerrardV_Saya,10,1,0,0);
  Script_AddEvent((void *)Mission_GerrardV_Say27,30,1,0,0);
  Script_AddEvent((void *)Mission_GerrardV_Sayfe,2,1,0,0);
  Script_AddEvent((void *)Mission_GerrardV_CutsceneCutCamera_Say238_Say30_Etc,12,1,0,0);
  Script_AddEvent((void *)Mission_GerrardV_Sayb_Say2a1,0,0,15,1);
  Script_AddEvent((void *)Mission_GerrardV_Say33_Say2a1,0,0,15,2);
  Script_AddEvent((void *)Mission_GerrardV_Say34,0,0,15,3);
  Script_AddEvent((void *)Mission_GerrardV_Say28,0,0,29,2);
  Script_AddEvent((void *)Mission_GerrardV_Say27_Bonus3_Vara8,3,1,0,0);
  Script_AddEvent((void *)Mission_GerrardV_Say32,4,1,0,0);
  Script_AddDeferredCall((void *)Mission_GerrardV_Var98, 7.0f);
  Script_SayDelayed(0x2a2,2.0);
  return 0;
}
RE_HOOK(0x004E0B10, Mission_GerrardV_Init);

// 0x004E0C5D: mission table slot Start.
s32 __cdecl Mission_GerrardV_Start(void)
{
  return 0;
}
RE_HOOK(0x004E0C5D, Mission_GerrardV_Start);

// 0x004E0C64: mission table slot End.
s32 __cdecl Mission_GerrardV_End(void)
{
  s32 count1;
  s32 count2;

  count1 = Script_GetCounter(0x28);
  count2 = Script_GetCounter(0xf);
  Script_SetByte7041de(6 - (count1 + count2));
  return 0;
}
RE_HOOK(0x004E0C64, Mission_GerrardV_End);

// 0x004E0C9C: mission table slot Update.
s32 __cdecl Mission_GerrardV_Update(f32 dt)
{
  u8 flag1;
  s32 count2;

  count2 = Script_GetCounter(0x10);
  if (2 < count2) {
    Script_FailMission();
  }
  count2 = Script_GetCounter(0xf);
  if (2 < count2) {
    Script_FailMission();
  }
  count2 = Script_GetCounter(0x1c);
  if ((0 < count2) && (g_GerrardV_VarA8 == 1)) {
    Script_WinMission();
    Script_SetBonusBit(1);
    Script_SetBonusBit(2);
  }
  flag1 = Script_GetFlag(0xc);
  if (flag1 == 1) {
    flag1 = Script_GetFlag(0x20);
    if ((flag1 == 1) && (g_GerrardV_VarA0 == 0)) {
      g_GerrardV_VarA0 = 1;
      Script_SayDelayed(0x31,2.0);
      Script_SayDelayed(0x143,0.5);
    }
  }
  count2 = Script_GetCounter(0x1d);
  if (2 < count2) {
    count2 = Script_GetCounter(0x1e);
    if ((2 < count2) && (g_GerrardV_Var94 == 0)) {
      g_GerrardV_Var94 = 1;
      Script_Say(7);
    }
  }
  flag1 = Script_GetFlag(0x1a);
  if ((flag1 == 1) && (g_GerrardV_VarAC == 0)) {
    g_GerrardV_VarAC = 1;
    Script_FailMission();
    Script_Say(0xc);
  }
  flag1 = Script_GetFlag(0xc);
  if (flag1 == 0) {
    count2 = Script_GetCounter(0x1f);
    if ((count2 == 1) && (g_GerrardV_Var98 == 1)) {
      Script_SayDelayed(0xb,1.0);
      Script_AddDeferredCall((void *)Mission_GerrardV_Vara4, 5.0f);
      g_GerrardV_Var98 = 0;
    }
  }
  flag1 = Script_GetFlag(0xc);
  if (flag1 == 0) {
    count2 = Script_GetCounter(0x1f);
    if ((count2 == 2) && (g_GerrardV_VarA4 == 1)) {
      g_GerrardV_VarA4 = 0;
      Script_AddDeferredCall((void *)Mission_GerrardV_DamageYWinguno, 2.0f);
    }
  }
  flag1 = Script_GetFlag(0xc);
  if (flag1 == 0) {
    count2 = Script_GetCounter(0x1f);
    if ((count2 == 3) && (g_GerrardV_VarB0 == 0)) {
      g_GerrardV_VarB0 = 1;
      Script_AddDeferredCall((void *)Mission_GerrardV_DamageYWingdos, 2.0f);
    }
  }
  flag1 = Script_GetFlag(0xc);
  if (flag1 == 0) {
    count2 = Script_GetCounter(0x1f);
    if ((count2 == 5) && (g_GerrardV_Var9C == 0)) {
      g_GerrardV_Var9C = 1;
      Script_AddDeferredCall((void *)Mission_GerrardV_DamageYWingtres, 2.0f);
    }
  }
  return 0;
}
RE_HOOK(0x004E0C9C, Mission_GerrardV_Update);

// 0x004E0ED1: event from 0x004E0B10, fires when flag 10==1 and counter 0 >= 0.
void __cdecl Mission_GerrardV_Saya(void)
{
  Script_Say(10);
  return;
}
RE_HOOK(0x004E0ED1, Mission_GerrardV_Saya);

// 0x004E0EE0: event from 0x004E0B10, fires when flag 0==0 and counter 15 >= 1.
void __cdecl Mission_GerrardV_Sayb_Say2a1(void)
{
  s32 count1;

  count1 = Script_GetCounter(0x1e);
  if (count1 < 3) {
    Script_SayDelayed(0xb,1.0);
    Script_SayDelayed(0x2a1,0.0);
  }
  else {
    Script_SayDelayed(0xb,1.0);
  }
  return;
}
RE_HOOK(0x004E0EE0, Mission_GerrardV_Sayb_Say2a1);

// 0x004E0F23: event from 0x004E0B10, fires when flag 0==0 and counter 15 >= 2.
void __cdecl Mission_GerrardV_Say33_Say2a1(void)
{
  s32 count1;

  count1 = Script_GetCounter(0x1e);
  if (count1 < 3) {
    Script_SayDelayed(0x33,0.5);
    Script_SayDelayed(0x2a1,0.0);
  }
  else {
    Script_SayDelayed(0x33,0.5);
  }
  return;
}
RE_HOOK(0x004E0F23, Mission_GerrardV_Say33_Say2a1);

// 0x004E0F66: event from 0x004E0B10, fires when flag 0==0 and counter 15 >= 3.
void __cdecl Mission_GerrardV_Say34(void)
{
  Script_SayDelayed(0x34,1.0);
  return;
}
RE_HOOK(0x004E0F66, Mission_GerrardV_Say34);

// 0x004E0F7A: event from 0x004E0B10, fires when flag 0==0 and counter 29 >= 2.
void __cdecl Mission_GerrardV_Say28(void)
{
  Script_SayDelayed(0x28,0.75);
  return;
}
RE_HOOK(0x004E0F7A, Mission_GerrardV_Say28);

// 0x004E0F8E: event from 0x004E0B10, fires when flag 30==1 and counter 0 >= 0.
void __cdecl Mission_GerrardV_Say27(void)
{
  Script_SayDelayed(0x27,1.0);
  return;
}
RE_HOOK(0x004E0F8E, Mission_GerrardV_Say27);

// 0x004E0FA2: event from 0x004E0B10, fires when flag 12==1 and counter 0 >= 0.
void __cdecl Mission_GerrardV_CutsceneCutCamera_Say238_Say30_Etc(void)
{
  Script_PlayCutscene("Cut_Camera");
  Script_SayDelayed(0x238,0.0);
  Script_SayDelayed(0x30,0.0);
  Script_SayDelayed(0x142,0.0);
  Script_AddDeferredCall((void *)Mission_GerrardV_PathYWinguno_PathYWingdos_PathYWingtres, 2.0f);
  Script_AddDeferredCall((void *)Mission_GerrardV_Damagecuttieint1_Damagecuttieint2, 7.0f);
  Script_PlayJingle(3);
  Script_SetFlag(0x6f,1);
  return;
}
RE_HOOK(0x004E0FA2, Mission_GerrardV_CutsceneCutCamera_Say238_Say30_Etc);

// 0x004E1018: scheduled by 0x004E0FA2 after 2.00 s.
void __cdecl Mission_GerrardV_PathYWinguno_PathYWingdos_PathYWingtres(void)
{
  Script_ActorFollowPathB("Y_Wing_uno","y_wing_intercity");
  Script_ActorFollowPathB("Y_Wing_dos","y_wing_intercity");
  Script_ActorFollowPathB("Y_Wing_tres","y_wing_intercity");
  return;
}
RE_HOOK(0x004E1018, Mission_GerrardV_PathYWinguno_PathYWingdos_PathYWingtres);

// 0x004E1053: scheduled by 0x004E0FA2 after 7.00 s.
void __cdecl Mission_GerrardV_Damagecuttieint1_Damagecuttieint2(void)
{
  Script_DamageActor("cut_tie_int1",2);
  Script_DamageActor("cut_tie_int2",2);
  return;
}
RE_HOOK(0x004E1053, Mission_GerrardV_Damagecuttieint1_Damagecuttieint2);

// 0x004E1076: event from 0x004E0B10, fires when flag 3==1 and counter 0 >= 0.
void __cdecl Mission_GerrardV_Say27_Bonus3_Vara8(void)
{
  g_GerrardV_VarA8 = 1;
  Script_SayDelayed(0x27,2.0);
  Script_SetBonusBit(3);
  return;
}
RE_HOOK(0x004E1076, Mission_GerrardV_Say27_Bonus3_Vara8);

// 0x004E109E: event from 0x004E0B10, fires when flag 4==1 and counter 0 >= 0.
void __cdecl Mission_GerrardV_Say32(void)
{
  Script_SayDelayed(0x32,2.0);
  return;
}
RE_HOOK(0x004E109E, Mission_GerrardV_Say32);

// 0x004E10B2: event from 0x004E0B10, fires when flag 2==1 and counter 0 >= 0.
void __cdecl Mission_GerrardV_Sayfe(void)
{
  Script_SayDelayed(0xfe,1.0);
  return;
}
RE_HOOK(0x004E10B2, Mission_GerrardV_Sayfe);

// 0x004E10C9: scheduled by 0x004E0C9C after 5.00 s.
void __cdecl Mission_GerrardV_Vara4(void)
{
  g_GerrardV_VarA4 = 1;
  return;
}
RE_HOOK(0x004E10C9, Mission_GerrardV_Vara4);

// 0x004E10D8: scheduled by 0x004E0B10 after 7.00 s.
void __cdecl Mission_GerrardV_Var98(void)
{
  g_GerrardV_Var98 = 1;
  return;
}
RE_HOOK(0x004E10D8, Mission_GerrardV_Var98);

// 0x004E10E7: scheduled by 0x004E0C9C after 2.00 s.
void __cdecl Mission_GerrardV_DamageYWinguno(void)
{
  Script_DamageActor("Y_Wing_uno",0xd3);
  return;
}
RE_HOOK(0x004E10E7, Mission_GerrardV_DamageYWinguno);

// 0x004E10FE: scheduled by 0x004E0C9C after 2.00 s.
void __cdecl Mission_GerrardV_DamageYWingdos(void)
{
  Script_DamageActor("Y_Wing_dos",0xd3);
  return;
}
RE_HOOK(0x004E10FE, Mission_GerrardV_DamageYWingdos);

// 0x004E1115: scheduled by 0x004E0C9C after 2.00 s.
void __cdecl Mission_GerrardV_DamageYWingtres(void)
{
  Script_DamageActor("Y_Wing_tres",0xd3);
  return;
}
RE_HOOK(0x004E1115, Mission_GerrardV_DamageYWingtres);

