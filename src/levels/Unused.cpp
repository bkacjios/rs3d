// Mission script: level 19 (Unused). Callbacks of the per-level table at 0x005E8738 (+0x130): Init,
// Start, End (result score) and Update, plus the trigger callbacks they register.
// Decompiled from ROGUE SQUADRON.EXE v1.0 (src/?levels/?mission_scripts.c). See docs/missions.md.
#include "missions/script.h"


s32 __cdecl Mission_Unused_Init(void);
s32 __cdecl Mission_Unused_Start(void);
s32 __cdecl Mission_Unused_End(void);
s32 __cdecl Mission_Unused_Update(f32 dt);

// 0x004E5DE0: mission table slot Init.
s32 __cdecl Mission_Unused_Init(void)
{
  return 0;
}
RE_HOOK(0x004E5DE0, Mission_Unused_Init);

// 0x004E5DE7: mission table slot Start.
s32 __cdecl Mission_Unused_Start(void)
{
  return 0;
}
RE_HOOK(0x004E5DE7, Mission_Unused_Start);

// 0x004E5DEE: mission table slot End.
s32 __cdecl Mission_Unused_End(void)
{
  return 0;
}
RE_HOOK(0x004E5DEE, Mission_Unused_End);

// 0x004E5DF5: mission table slot Update.
s32 __cdecl Mission_Unused_Update(f32 dt)
{
  return 0;
}
RE_HOOK(0x004E5DF5, Mission_Unused_Update);

