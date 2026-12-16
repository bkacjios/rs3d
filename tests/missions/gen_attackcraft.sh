#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x495570 0x496abc 0x496ae9 0x496d21 0x496e3e 0x497aed 0x497b92 0x497bf5 0x497022 0x4969ab 0x496a15 0x498252 0x49718c 0x497cff 0x498349 0x4966cd \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc)' \
  --ours AttackCraft_StopLoopSfx,AttackCraft_StartLoopSfx_4c,AttackCraft_PlaySfx_2a,AttackCraft_UpdateTimers,AttackCraft_UpdateFollowLeader,AttackCraft_UpdateSpin,AttackCraft_UpdateMove,AttackCraft_UpdateDrawFrames,AttackCraft_SpawnEffects,AttackCraft_OnAiReset,AttackCraft_AimGun_A,AttackCraft_AimGun_B,AttackCraft_AimGun_C,AttackCraft_SignedAngleXZ,AttackCraft_SignedAnglePitch \
  --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --kinds Shadow_Create=ffi:p --kinds Sfx_FreeGlows=pp:v --kinds Sfx_SpawnWake=hVfffffVf:v --thunks thunks_attackcraft.inc > specs_attackcraft.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_attackcraft.inc
