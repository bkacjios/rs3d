#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x48d0b2 0x48ee89 0x48f043 0x48f06b 0x48f093 0x48f0bb 0x48f0e3 0x48f110 0x48f230 0x48f258 0x48f280 0x48f39b 0x48f41e 0x48f8ec 0x48f991 0x48f9f4 0x48fa3e 0x48fb88 0x48fbb0 0x48fc2b 0x48fca1 0x48fdc1 0x4903d0 0x4903f8 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp|SfxObj_InitDetachParams)' \
  --ours Atat_OnAiReset,Atat_PlaySfx_2a,Atat_PlaySfx_61_A,Atat_PlaySfx_61_B,Atat_PlaySfx_77,Atat_StopLoopSfx,Atat_AdvanceAnim,Atat_PlaySfx_8,Atat_PlaySfx_9,Atat_AimGun,Atat_UpdateFollowLeader,Atat_UpdateMove,Atat_SignedAngleXZ,Atat_SignedAnglePitch,Atat_StartLoopSfx_49,Atat_SwitchAnim,Atat_PlaySfx_60,Atat_AttachEffects,Atat_DetachEffects,Atat_StompNearby,Atat_SpawnEffects_A,Atat_PlaySfx_21,Atat_SpawnEffects_B \
  --kinds Speech_Stub=i:v --kinds msg_SendToList=hhE:i --kinds AiSys_Create=pipFp:i --kinds SfxObj_Detach=Dps:v --thunks thunks_atat.inc > specs_atat.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_atat.inc
