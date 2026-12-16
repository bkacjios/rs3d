#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x49882f 0x49acae 0x49ad53 0x49ae85 0x49a571 0x499f77 0x49adb6 0x499f44 0x49a040 0x4987ab 0x499e1a 0x499eaf 0x49b336 0x49a06d 0x49a199 0x49a445 0x49a2c5 0x499ae0 0x49a67e 0x49afa0 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc)' \
  --ours Convoy_SignedAngleXZ,Convoy_SignedAnglePitch,Convoy_UpdateTimers,Convoy_UpdateFollowLeader,Convoy_StartLoopSfx_4c,Convoy_StartLoopSfx_4b,Convoy_StopLoopSfx_A,Convoy_StopLoopSfx_B,Convoy_PlaySfx_21,Convoy_PlaySfx_21_22,Convoy_PlaySfx_2a,Convoy_UpdateSpin,Convoy_AimGun_A,Convoy_AimGun_B,Convoy_AimGun_C,Convoy_AimGun_D,Convoy_OnAiReset,Convoy_UpdateMove,Convoy_UpdateDrawFrames \
  --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --kinds Shadow_Create=ffh:p --kinds Sfx_FreeGlows=pp:v --kinds Sfx_SpawnSmokeEmitter=phffff:i --kinds Speech_Queue=ibfh:v --kinds Sfx_SpawnShockwave=iWpfff:v --thunks thunks_convoy.inc > specs_convoy.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_convoy.inc
