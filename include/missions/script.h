// missions: mission-script API (src/craft/awing.c start and src/ai/ai_sys.c, owned by simulation). Bound by address;
// calls reach the simulation replacement when one exists. Level scripts (src/levels/*.cpp) call only these.
#pragma once
#include "re/hook.h"
#include "platform/base.h"

RE_FUNC(0x0040B838, s32, __cdecl, Script_GetActorHealth, (const char *name));
RE_FUNC(0x0040B8EE, f32, __cdecl, Script_GetActorAiValue, (const char *name));
RE_FUNC(0x0040B94E, s32, __cdecl, Script_DamageActor, (const char *name, s32 damage));
RE_FUNC(0x0040BADD, void, __cdecl, Script_SetActorMode, (const char *name, s32 mode));
RE_FUNC(0x0040BB39, void, __cdecl, Script_SetVar70406c, (f32 value));
RE_FUNC(0x0040BB46, void, __cdecl, Script_Say, (s32 line));
RE_FUNC(0x0040BB5D, void, __cdecl, Script_SayDelayed, (s32 line, f32 delay));
RE_FUNC(0x0040BB76, void, __cdecl, Script_StopSpeech, (void));
RE_FUNC(0x0040BB80, void, __cdecl, Script_QueueBoxSong, (const char *song, s32 arg));
RE_FUNC(0x0040BB95, void, __cdecl, Script_ForceBoxSong, (const char *song, s32 arg));
RE_FUNC(0x0040BBAA, void, __cdecl, Script_PlayJingle, (s32 jingle));
RE_FUNC(0x0040B280, u32, __cdecl, Script_GetLevel, (void));
RE_FUNC(0x0040B28A, u32, __cdecl, Script_GetDifficulty, (void));
RE_FUNC(0x0040B294, void, __cdecl, Script_GetCraftType, (void));
RE_FUNC(0x0040B2A3, u8, __cdecl, Script_SetFlag, (s32 flag, u8 value));
RE_FUNC(0x0040B2D5, void, __cdecl, Script_SetFlags, (u8 *flags, u8 value));
RE_FUNC(0x0040B312, u8, __cdecl, Script_GetFlag, (s32 flag));
RE_FUNC(0x0040B331, s32, __cdecl, Script_SetCounter, (s32 i, s32 value));
RE_FUNC(0x0040B360, s32, __cdecl, Script_AddCounter, (s32 i, s32 delta));
RE_FUNC(0x0040B390, s32, __cdecl, Script_GetCounter, (s32 i));
RE_FUNC(0x0040B3A9, u8, __cdecl, Script_SetByte7041c0, (s32 i, u8 v));
RE_FUNC(0x0040B3CE, void, __cdecl, Script_SetObjectiveBit, (s32 set, s32 bit));
RE_FUNC(0x0040B426, void, __cdecl, Script_SetBonusBit, (s32 bit));
RE_FUNC(0x0040B452, f32, __cdecl, Script_GetTimer, (s32 i));
RE_FUNC(0x0040B461, f32, __cdecl, Script_SetTimer, (s32 i, f32 v));
RE_FUNC(0x0040B486, f32, __cdecl, Script_GetMissionTime, (void));
RE_FUNC(0x0040B491, f32, __cdecl, Script_GetMissionTime2, (void));
RE_FUNC(0x0040B49C, s16, __cdecl, Script_Random, (s32 n));
RE_FUNC(0x0040B4AD, void, __cdecl, Script_FailMission, (void));
RE_FUNC(0x0040B4CC, void, __cdecl, Script_WinMission, (void));
RE_FUNC(0x0040B4EB, u8, __cdecl, Script_IsRetry, (void));
RE_FUNC(0x0040B4FC, void, __cdecl, Script_SetByte7041de, (s32 v));
RE_FUNC(0x0040B526, u32, __cdecl, Script_AddEvent, (void *fn, u8 a, u8 b, u8 c, s32 d));
RE_FUNC(0x0040B557, u8, __cdecl, Script_AddDeferredCall, (void *fn, f32 delay));
RE_FUNC(0x0040B57A, void, __cdecl, Script_PlayCutscene, (const char *camera));
RE_FUNC(0x0040B596, f32, __cdecl, Script_DistanceToActor, (const char *name));
RE_FUNC(0x0040B64D, f32, __cdecl, Script_GetPlayerHeight, (void));
RE_FUNC(0x0040B665, void, __cdecl, Script_SendToActor, (const char *name, s32 a, u8 b, s32 c));
RE_FUNC(0x0040B6C8, u8, __cdecl, Script_ActorFollowPathA, (const char *actor, const char *path));
RE_FUNC(0x0040B78A, u8, __cdecl, Script_ActorFollowPathB, (const char *actor, const char *path));
